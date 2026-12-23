#include "Server/HttpServer.h"
#include <iostream>
#include <sstream>
#include <fstream>
#include <algorithm>
#include <exception>
#include <filesystem>
#include <cstring>
#include <chrono>
#include <iomanip>

using namespace std;

static string url_decode(const string& in) {
    string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '%') {
            if (i + 2 < in.size()) {
                int hex_val = 0;
                istringstream hex_stream(in.substr(i + 1, 2));
                if (hex_stream >> hex >> hex_val) {
                    out += static_cast<char>(hex_val);
                    i += 2;
                } else {
                    out += '%';
                }
            } else {
                out += '%';
            }
        } else if (in[i] == '+') {
            out += ' ';
        } else {
            out += in[i];
        }
    }
    return out;
}

HttpServer::HttpServer(int p, DatabaseManager* db_mgr, string static_folder, Auth::AuthManager* auth_mgr)
    : port(p), db_manager(db_mgr), auth_manager(auth_mgr), static_dir(std::move(static_folder)) {
    catalog = db_manager ? db_manager->get_active_catalog() : nullptr;
    if (db_manager) {
        transaction_manager = make_unique<TransactionManager>(
            db_manager->get_base_dir() + "/transactions.wal", db_manager->is_wal_enabled());
    }
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
}

HttpServer::HttpServer(int p, Catalog* cat, string static_folder, Auth::AuthManager* auth_mgr)
    : port(p), catalog(cat), auth_manager(auth_mgr), static_dir(std::move(static_folder)) {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
}

HttpServer::~HttpServer() {
    stop();
#ifdef _WIN32
    WSACleanup();
#endif
}

void HttpServer::stop() {
    is_running = false;
    {
        std::lock_guard<std::mutex> guard(clients_mutex);
        if (server_socket != INVALID_SOCKET) {
            closesocket(server_socket);
            server_socket = INVALID_SOCKET;
        }
    }
    std::unique_lock<std::mutex> guard(clients_mutex);
    clients_finished.wait(guard, [this] { return active_clients.load() == 0; });
}

HttpRequest HttpServer::parse_request(const string& raw_request) {
    HttpRequest req;
    istringstream stream(raw_request);
    string line;

    // Request line: METHOD PATH HTTP/1.1
    if (getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        istringstream line_stream(line);
        line_stream >> req.method;
        string full_path;
        line_stream >> full_path;

        size_t query_pos = full_path.find('?');
        if (query_pos != string::npos) {
            req.path = full_path.substr(0, query_pos);
            req.query_string = full_path.substr(query_pos + 1);

            // Parse query params
            istringstream qs_stream(req.query_string);
            string pair_str;
            while (getline(qs_stream, pair_str, '&')) {
                size_t eq_pos = pair_str.find('=');
                if (eq_pos != string::npos) {
                    string key = url_decode(pair_str.substr(0, eq_pos));
                    string val = url_decode(pair_str.substr(eq_pos + 1));
                    req.query_params[key] = val;
                }
            }
        } else {
            req.path = full_path;
        }

        // Clean up path: strip trailing whitespace, CR, and trailing slashes
        while (!req.path.empty() && (req.path.back() == ' ' || req.path.back() == '\t' || req.path.back() == '\r')) {
            req.path.pop_back();
        }
        while (req.path.size() > 1 && req.path.back() == '/') {
            req.path.pop_back();
        }
    }

    // Headers
    while (getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break; // empty line separates headers and body

        size_t colon_pos = line.find(':');
        if (colon_pos != string::npos) {
            string header_name = line.substr(0, colon_pos);
            string header_val = line.substr(colon_pos + 1);
            size_t first = header_val.find_first_not_of(" \t");
            if (first != string::npos) header_val = header_val.substr(first);
            // Lowercase header name
            transform(header_name.begin(), header_name.end(), header_name.begin(), ::tolower);
            req.headers[header_name] = header_val;
        }
    }

    // Body
    size_t header_end = raw_request.find("\r\n\r\n");
    if (header_end != string::npos) {
        req.body = raw_request.substr(header_end + 4);
    } else {
        size_t alt_end = raw_request.find("\n\n");
        if (alt_end != string::npos) req.body = raw_request.substr(alt_end + 2);
    }

    return req;
}

string HttpServer::extract_token(const HttpRequest& req) {
    auto it = req.headers.find("authorization");
    if (it != req.headers.end()) {
        string auth_header = it->second;
        if (auth_header.rfind("Bearer ", 0) == 0) {
            return auth_header.substr(7);
        }
        return auth_header;
    }
    auto it2 = req.headers.find("x-session-token");
    if (it2 != req.headers.end()) {
        return it2->second;
    }
    auto it3 = req.query_params.find("token");
    if (it3 != req.query_params.end()) {
        return it3->second;
    }
    return "";
}

bool HttpServer::check_auth(const HttpRequest& req, Auth::SessionRecord& out_sess) {
    if (!auth_manager) return true; // Auth disabled
    if (auth_manager->is_setup_required()) return false; // Must complete setup

    string token = extract_token(req);
    return auth_manager->validate_session(token, out_sess);
}

HttpResponse HttpServer::route_request(const HttpRequest& req) {
    HttpResponse res;

    // Handle CORS preflight
    if (req.method == "OPTIONS") {
        res.status_code = 204;
        res.status_text = "No Content";
        res.content_type = "text/plain";
        return res;
    }

    // Authentication Routes
    if (req.method == "GET" && req.path == "/api/auth/status") {
        return handle_auth_status(req);
    }
    if (req.method == "POST" && req.path == "/api/auth/setup") {
        return handle_auth_setup(req);
    }
    if (req.method == "POST" && req.path == "/api/auth/login") {
        return handle_auth_login(req);
    }
    if (req.method == "POST" && req.path == "/api/auth/logout") {
        return handle_auth_logout(req);
    }
    if (req.method == "GET" && req.path == "/api/auth/me") {
        return handle_auth_me(req);
    }
    if (req.method == "GET" && req.path == "/api/auth/users") {
        return handle_auth_list_users(req);
    }
    if (req.method == "POST" && req.path == "/api/auth/users") {
        return handle_auth_create_user(req);
    }
    if (req.method == "DELETE" && req.path.rfind("/api/auth/users/", 0) == 0) {
        string target_user = req.path.substr(16);
        return handle_auth_delete_user(target_user, req);
    }

    // Authentication Gate for all database /api/ endpoints
    if (req.path.rfind("/api/", 0) == 0) {
        if (auth_manager) {
            if (auth_manager->is_setup_required()) {
                res.status_code = 401;
                res.status_text = "Unauthorized";
                res.body = "{\"error\": \"Database setup required. Please configure the root administrator first.\", \"setup_required\": true}";
                return res;
            }
            Auth::SessionRecord sess;
            if (!check_auth(req, sess)) {
                res.status_code = 401;
                res.status_text = "Unauthorized";
                res.body = "{\"error\": \"Unauthorized. Please log in to access the database.\", \"authenticated\": false}";
                return res;
            }
        }
    }

    std::unique_lock<std::mutex> session_guard;
    std::shared_lock<std::shared_mutex> data_guard;
    std::unique_lock<std::shared_mutex> catalog_guard;
    if (transaction_manager && req.path.rfind("/api/", 0) == 0) {
        session_guard = transaction_manager->lock_session(extract_token(req));
        bool catalog_change = req.method == "POST" &&
                              (req.path == "/api/schemas" || req.path == "/api/tables" ||
                               req.path == "/api/schemas/use");
        if (req.method == "PUT" && req.path == "/api/settings/wal") catalog_change = true;
        if (req.method == "DELETE" && req.path.rfind("/api/schemas/", 0) == 0) {
            catalog_change = true;
        }
        if (req.method == "DELETE" && req.path.rfind("/api/tables/", 0) == 0 &&
            req.path.find('/', 12) == string::npos) {
            catalog_change = true;
        }
        if (req.path == "/api/query") {
            string upper_body = req.body;
            transform(upper_body.begin(), upper_body.end(), upper_body.begin(), ::toupper);
            catalog_change = upper_body.find("CREATE TABLE") != string::npos ||
                             upper_body.find("DROP TABLE") != string::npos ||
                             upper_body.find("CREATE INDEX") != string::npos ||
                             upper_body.find("DROP INDEX") != string::npos ||
                             upper_body.find("CREATE DATABASE") != string::npos ||
                             upper_body.find("DROP DATABASE") != string::npos ||
                             upper_body.find("CREATE SCHEMA") != string::npos ||
                             upper_body.find("DROP SCHEMA") != string::npos ||
                             upper_body.find("USE ") != string::npos;
        }
        if (catalog_change) {
            catalog_guard = transaction_manager->lock_catalog_change();
            if (transaction_manager->has_active_transactions()) {
                res.status_code = 409;
                res.body = "{\"error\":\"Finish active transactions before changing database or table structure\"}";
                return res;
            }
        } else {
            data_guard = transaction_manager->lock_data_request();
        }
    }

    if (db_manager) catalog = db_manager->get_active_catalog();

    // API Routes:
    if (req.path == "/api/settings/wal" && (req.method == "GET" || req.method == "PUT")) {
        if (!transaction_manager || !db_manager) {
            res.status_code = 503;
            res.body = "{\"error\":\"Database settings are unavailable\"}";
            return res;
        }
        if (req.method == "PUT") {
            size_t key = req.body.find("\"enabled\"");
            size_t colon = key == string::npos ? string::npos : req.body.find(':', key + 9);
            size_t value = colon == string::npos ? string::npos : req.body.find_first_not_of(" \t\r\n", colon + 1);
            bool enabled = value != string::npos && req.body.compare(value, 4, "true") == 0;
            bool disabled = value != string::npos && req.body.compare(value, 5, "false") == 0;
            if (!enabled && !disabled) {
                res.status_code = 400;
                res.body = "{\"error\":\"Expected a boolean enabled setting\"}";
                return res;
            }
            string error;
            if (!transaction_manager->configure_wal(enabled, *db_manager, error)) {
                res.status_code = 409;
                res.body = "{\"error\":\"" + error + "\"}";
                return res;
            }
        }
        res.body = string("{\"enabled\":") + (transaction_manager->is_wal_enabled() ? "true}" : "false}");
        return res;
    }
    // GET /api/schemas
    if (req.method == "GET" && req.path == "/api/schemas") {
        return handle_get_schemas(req);
    }

    // POST /api/schemas
    if (req.method == "POST" && req.path == "/api/schemas") {
        return handle_create_schema(req);
    }

    // POST /api/schemas/use or PUT /api/schemas/active
    if ((req.method == "POST" || req.method == "PUT") &&
        (req.path == "/api/schemas/use" || req.path == "/api/schemas/active")) {
        return handle_use_schema(req);
    }

    // DELETE /api/schemas/{name}
    string schema_prefix = "/api/schemas/";
    if (req.method == "DELETE" && req.path.rfind(schema_prefix, 0) == 0) {
        string schema_name = req.path.substr(schema_prefix.size());
        return handle_drop_schema(schema_name);
    }

    // GET /api/tables
    if (req.method == "GET" && req.path == "/api/tables") {
        return handle_get_tables(req);
    }

    // POST /api/tables
    if (req.method == "POST" && req.path == "/api/tables") {
        return handle_create_table(req);
    }

    // POST /api/query
    if (req.method == "POST" && req.path == "/api/query") {
        return handle_query(req);
    }

    // /api/tables/{name}/...
    string prefix = "/api/tables/";
    if (req.path.rfind(prefix, 0) == 0) {
        string sub = req.path.substr(prefix.size());
        size_t slash_pos = sub.find('/');
        string table_name = (slash_pos == string::npos) ? sub : sub.substr(0, slash_pos);
        string rest = (slash_pos == string::npos) ? "" : sub.substr(slash_pos);

        bool drop_table = req.method == "DELETE" && rest.empty();
        bool row_request = rest == "/records" || rest.rfind("/records/", 0) == 0;
        bool range_request = rest == "/range";
        bool tree_request = rest == "/tree";
        bool import_request = req.method == "POST" && rest == "/import";
        bool export_request = req.method == "GET" && rest == "/export";
        bool benchmark_request = req.method == "GET" && rest == "/benchmark";
        bool buffer_pool_request = req.method == "GET" && rest == "/buffer-pool";
        bool known_table_request = drop_table || row_request || range_request || tree_request ||
                                   import_request || export_request || benchmark_request || buffer_pool_request;
        if (known_table_request) {
            if (drop_table) return handle_drop_table(table_name);

            bool write = import_request || req.method == "PUT" ||
                         (req.method == "POST" && rest == "/records") ||
                         (req.method == "DELETE" && rest.rfind("/records/", 0) == 0);
            Catalog* request_catalog = catalog.load();
            Table* table = request_catalog ? request_catalog->get_table(table_name) : nullptr;
            string client_id = extract_token(req);
            bool owns_transaction = false;
            string transaction_error;
            if (transaction_manager && table &&
                !transaction_manager->begin_statement(client_id,
                    db_manager ? db_manager->get_active_schema() : "default",
                    table_name, table, write, owns_transaction, transaction_error)) {
                if (transaction_manager->is_active(client_id)) {
                    string rollback_error;
                    transaction_manager->finish_statement(client_id, false, false, rollback_error);
                }
                res.status_code = 409;
                res.body = "{\"error\":\"" + transaction_error + "\"}";
                return res;
            }

            if (req.method == "GET" && rest == "/records") {
                size_t offset = req.query_params.count("offset") ? static_cast<size_t>(stoull(req.query_params.at("offset"))) : 0;
                size_t limit = req.query_params.count("limit") ? static_cast<size_t>(stoull(req.query_params.at("limit"))) : 0;
                res = handle_get_records(table_name, offset, limit);
            } else if (req.method == "POST" && rest == "/records") {
                res = handle_insert_record(table_name, req.body);
            } else if (req.method == "GET" && rest.rfind("/records/", 0) == 0) {
                res = handle_get_record_by_key(table_name, stoi(rest.substr(9)));
            } else if (req.method == "PUT" && rest.rfind("/records/", 0) == 0) {
                res = handle_update_record(table_name, stoi(rest.substr(9)), req.body);
            } else if (req.method == "DELETE" && rest.rfind("/records/", 0) == 0) {
                res = handle_delete_record(table_name, stoi(rest.substr(9)));
            } else if (req.method == "GET" && rest == "/range") {
                int low = req.query_params.count("low") ? stoi(req.query_params.at("low")) : 0;
                int high = req.query_params.count("high") ? stoi(req.query_params.at("high")) : 1000000;
                size_t limit = req.query_params.count("limit") ? static_cast<size_t>(stoull(req.query_params.at("limit"))) : 0;
                res = handle_range_search(table_name, low, high, limit);
            } else if (req.method == "GET" && rest == "/tree") {
                res = handle_get_tree(table_name, req);
            } else if (import_request) {
                res = handle_import_json(table_name, req.body);
            } else if (export_request) {
                res = handle_export_json(table_name);
            } else if (benchmark_request) {
                res = handle_benchmark(table_name);
            } else if (buffer_pool_request) {
                BufferPoolManager* pool = table ? table->get_buffer_pool() : nullptr;
                if (!pool) {
                    res.status_code = 404;
                    res.body = "{\"error\":\"Table or buffer pool not found\"}";
                } else {
                    auto snapshot = pool->get_snapshot();
                    ostringstream json;
                    json << "{\"pool_size\":" << snapshot.pool_size
                         << ",\"cached_pages\":" << snapshot.cached_pages
                         << ",\"hits\":" << snapshot.hits
                         << ",\"misses\":" << snapshot.misses
                         << ",\"hit_rate_pct\":" << fixed << setprecision(2) << snapshot.hit_rate_pct
                         << ",\"eviction_policy\":\"LRU\",\"frames\":[";
                    for (size_t i = 0; i < snapshot.frames.size(); ++i) {
                        if (i) json << ",";
                        const auto& frame = snapshot.frames[i];
                        json << "{\"frame_id\":" << frame.frame_id << ",\"page_id\":" << frame.page_id
                             << ",\"pin_count\":" << frame.pin_count << ",\"dirty\":"
                             << (frame.dirty ? "true" : "false") << ",\"occupied\":"
                             << (frame.occupied ? "true" : "false") << "}";
                    }
                    json << "]}";
                    res.body = json.str();
                }
            }

            if (transaction_manager && table) {
                string finish_error;
                bool statement_ok = res.status_code < 400;
                if (!transaction_manager->finish_statement(client_id, owns_transaction,
                                                           statement_ok, finish_error)) {
                    res.status_code = statement_ok ? 500 : res.status_code;
                    if (statement_ok) res.body = "{\"error\":\"" + finish_error + "\"}";
                }
            }
            return res;
        }
    }

    // Static files (frontend)
    if (req.method == "GET") {
        return handle_static_file(req.path);
    }

    res.status_code = 404;
    res.status_text = "Not Found";
    res.body = "{\"error\":\"Endpoint not found\"}";
    return res;
}

static string extract_json_field(const string& json, const string& key) {
    string search = "\"" + key + "\"";
    size_t kpos = json.find(search);
    if (kpos == string::npos) return "";
    size_t colon = json.find(':', kpos + search.size());
    if (colon == string::npos) return "";
    size_t val_start = json.find('"', colon);
    if (val_start == string::npos) return "";
    size_t val_end = json.find('"', val_start + 1);
    if (val_end == string::npos) return "";
    return json.substr(val_start + 1, val_end - val_start - 1);
}

HttpResponse HttpServer::handle_auth_status(const HttpRequest& req) {
    HttpResponse res;
    bool setup_req = auth_manager ? auth_manager->is_setup_required() : false;
    Auth::SessionRecord sess;
    bool authenticated = check_auth(req, sess);

    ostringstream oss;
    oss << "{\n";
    oss << "  \"setup_required\": " << (setup_req ? "true" : "false") << ",\n";
    oss << "  \"authenticated\": " << (authenticated ? "true" : "false");
    if (authenticated) {
        oss << ",\n  \"user\": {\n";
        oss << "    \"username\": \"" << sess.username << "\",\n";
        oss << "    \"role\": \"" << sess.role << "\"\n";
        oss << "  }\n";
    } else {
        oss << "\n";
    }
    oss << "}";
    res.body = oss.str();
    return res;
}

HttpResponse HttpServer::handle_auth_setup(const HttpRequest& req) {
    HttpResponse res;
    if (!auth_manager) {
        res.status_code = 500;
        res.body = "{\"error\": \"AuthManager is not configured on this server.\"}";
        return res;
    }
    if (!auth_manager->is_setup_required()) {
        res.status_code = 400;
        res.body = "{\"error\": \"First-time setup is already completed. Please log in.\"}";
        return res;
    }

    string username = extract_json_field(req.body, "username");
    string password = extract_json_field(req.body, "password");
    if (username.empty()) username = "root";
    if (password.empty() || password.size() < 4) {
        res.status_code = 400;
        res.body = "{\"error\": \"Password must be at least 4 characters long.\"}";
        return res;
    }

    bool ok = auth_manager->setup_initial_root(username, password);
    if (!ok) {
        res.status_code = 500;
        res.body = "{\"error\": \"Failed to configure root administrator account.\"}";
        return res;
    }

    // Automatically authenticate the new root user
    Auth::SessionRecord sess;
    auth_manager->authenticate(username, password, sess);

    ostringstream oss;
    oss << "{\n";
    oss << "  \"success\": true,\n";
    oss << "  \"message\": \"Root administrator configured successfully.\",\n";
    oss << "  \"token\": \"" << sess.token << "\",\n";
    oss << "  \"user\": {\n";
    oss << "    \"username\": \"" << sess.username << "\",\n";
    oss << "    \"role\": \"" << sess.role << "\"\n";
    oss << "  }\n";
    oss << "}";
    res.body = oss.str();
    return res;
}

HttpResponse HttpServer::handle_auth_login(const HttpRequest& req) {
    HttpResponse res;
    if (!auth_manager) {
        res.status_code = 500;
        res.body = "{\"error\": \"AuthManager not initialized\"}";
        return res;
    }
    if (auth_manager->is_setup_required()) {
        res.status_code = 400;
        res.body = "{\"error\": \"Initial setup required. Please create the root administrator first.\", \"setup_required\": true}";
        return res;
    }

    string username = extract_json_field(req.body, "username");
    string password = extract_json_field(req.body, "password");

    if (username.empty() || password.empty()) {
        res.status_code = 400;
        res.body = "{\"error\": \"Username and password are required.\"}";
        return res;
    }

    Auth::SessionRecord sess;
    if (!auth_manager->authenticate(username, password, sess)) {
        res.status_code = 401;
        res.body = "{\"error\": \"Invalid username or password.\"}";
        return res;
    }

    ostringstream oss;
    oss << "{\n";
    oss << "  \"success\": true,\n";
    oss << "  \"token\": \"" << sess.token << "\",\n";
    oss << "  \"user\": {\n";
    oss << "    \"username\": \"" << sess.username << "\",\n";
    oss << "    \"role\": \"" << sess.role << "\"\n";
    oss << "  }\n";
    oss << "}";
    res.body = oss.str();
    return res;
}

HttpResponse HttpServer::handle_auth_logout(const HttpRequest& req) {
    HttpResponse res;
    string token = extract_token(req);
    if (transaction_manager) {
        auto session_guard = transaction_manager->lock_session(token);
        if (transaction_manager->is_active(token)) {
            string error;
            if (!transaction_manager->rollback(token, error)) {
                res.status_code = 500;
                res.body = "{\"error\":\"Could not roll back the active transaction before logout\"}";
                return res;
            }
        }
    }
    if (auth_manager) {
        auth_manager->invalidate_session(token);
    }
    res.body = "{\"success\": true, \"message\": \"Logged out successfully.\"}";
    return res;
}

HttpResponse HttpServer::handle_auth_me(const HttpRequest& req) {
    HttpResponse res;
    Auth::SessionRecord sess;
    if (!check_auth(req, sess)) {
        res.status_code = 401;
        res.body = "{\"authenticated\": false, \"error\": \"Not authenticated or session expired.\"}";
        return res;
    }

    ostringstream oss;
    oss << "{\n";
    oss << "  \"authenticated\": true,\n";
    oss << "  \"user\": {\n";
    oss << "    \"username\": \"" << sess.username << "\",\n";
    oss << "    \"role\": \"" << sess.role << "\"\n";
    oss << "  }\n";
    oss << "}";
    res.body = oss.str();
    return res;
}

HttpResponse HttpServer::handle_auth_list_users(const HttpRequest& req) {
    HttpResponse res;
    Auth::SessionRecord sess;
    if (!check_auth(req, sess)) {
        res.status_code = 401;
        res.body = "{\"error\": \"Unauthorized\"}";
        return res;
    }
    if (sess.role != "admin") {
        res.status_code = 403;
        res.body = "{\"error\": \"Forbidden: Admin privileges required to manage users.\"}";
        return res;
    }

    auto user_list = auth_manager->list_users();
    ostringstream oss;
    oss << "{\n  \"users\": [\n";
    bool first = true;
    for (const auto& u : user_list) {
        if (!first) oss << ",\n";
        first = false;
        oss << "    {\n";
        oss << "      \"username\": \"" << u.username << "\",\n";
        oss << "      \"role\": \"" << u.role << "\",\n";
        oss << "      \"created_at\": \"" << u.created_at << "\"\n";
        oss << "    }";
    }
    oss << "\n  ]\n}";
    res.body = oss.str();
    return res;
}

HttpResponse HttpServer::handle_auth_create_user(const HttpRequest& req) {
    HttpResponse res;
    Auth::SessionRecord sess;
    if (!check_auth(req, sess)) {
        res.status_code = 401;
        res.body = "{\"error\": \"Unauthorized\"}";
        return res;
    }
    if (sess.role != "admin") {
        res.status_code = 403;
        res.body = "{\"error\": \"Forbidden: Admin privileges required to create users.\"}";
        return res;
    }

    string username = extract_json_field(req.body, "username");
    string password = extract_json_field(req.body, "password");
    string role = extract_json_field(req.body, "role");
    if (role.empty()) role = "read_write";

    if (username.empty() || password.empty()) {
        res.status_code = 400;
        res.body = "{\"error\": \"Username and password are required.\"}";
        return res;
    }

    if (!auth_manager->create_user(username, password, role)) {
        res.status_code = 400;
        res.body = "{\"error\": \"User already exists or creation failed.\"}";
        return res;
    }

    res.body = "{\"success\": true, \"message\": \"User created successfully.\"}";
    return res;
}

HttpResponse HttpServer::handle_auth_delete_user(const string& username, const HttpRequest& req) {
    HttpResponse res;
    Auth::SessionRecord sess;
    if (!check_auth(req, sess)) {
        res.status_code = 401;
        res.body = "{\"error\": \"Unauthorized\"}";
        return res;
    }
    if (sess.role != "admin") {
        res.status_code = 403;
        res.body = "{\"error\": \"Forbidden: Admin privileges required to delete users.\"}";
        return res;
    }

    if (username == "root") {
        res.status_code = 400;
        res.body = "{\"error\": \"Cannot delete root administrator.\"}";
        return res;
    }

    if (!auth_manager->delete_user(username)) {
        res.status_code = 400;
        res.body = "{\"error\": \"Failed to delete user or user not found.\"}";
        return res;
    }

    res.body = "{\"success\": true, \"message\": \"User deleted successfully.\"}";
    return res;
}

HttpResponse HttpServer::handle_get_schemas(const HttpRequest& req) {
    HttpResponse res;
    if (db_manager) {
        res.body = db_manager->to_json();
    } else {
        res.body = "{\"active_schema\":\"default\",\"schemas\":[{\"schema_name\":\"default\",\"is_active\":true,\"table_count\":" + 
                   to_string(catalog.load() ? catalog.load()->get_table_count() : 0) + ",\"tables\":[]}]}";
    }
    return res;
}

static string extract_schema_name(const HttpRequest& req) {
    string schema_name;
    // 1. Check query parameters ?name=... or ?schema=... or ?schema_name=...
    if (req.query_params.count("name")) {
        schema_name = req.query_params.at("name");
    } else if (req.query_params.count("schema")) {
        schema_name = req.query_params.at("schema");
    } else if (req.query_params.count("schema_name")) {
        schema_name = req.query_params.at("schema_name");
    }

    // 2. If not in query params, parse from JSON body
    if (schema_name.empty() && !req.body.empty()) {
        const string& body = req.body;
        // Search for "name", "schema_name", "schema" keys
        vector<string> keys = {"\"name\"", "\"schema_name\"", "\"schema\""};
        for (const auto& key : keys) {
            size_t pos = body.find(key);
            if (pos != string::npos) {
                size_t colon = body.find(':', pos);
                if (colon != string::npos) {
                    size_t q1 = body.find('"', colon);
                    if (q1 != string::npos) {
                        size_t q2 = body.find('"', q1 + 1);
                        if (q2 != string::npos) {
                            schema_name = body.substr(q1 + 1, q2 - q1 - 1);
                            break;
                        }
                    }
                }
            }
        }
    }

    // Trim whitespace
    size_t s = schema_name.find_first_not_of(" \t\r\n");
    if (s != string::npos) schema_name = schema_name.substr(s);
    size_t e = schema_name.find_last_not_of(" \t\r\n");
    if (e != string::npos) schema_name = schema_name.substr(0, e + 1);

    return schema_name;
}

HttpResponse HttpServer::handle_create_schema(const HttpRequest& req) {
    HttpResponse res;
    if (!db_manager) {
        res.status_code = 400;
        res.body = "{\"error\":\"Multi-schema manager not initialized\"}";
        return res;
    }
    string schema_name = extract_schema_name(req);
    if (schema_name.empty()) {
        res.status_code = 400;
        res.body = "{\"error\":\"Missing or empty schema name\"}";
        return res;
    }

    if (db_manager->create_schema(schema_name)) {
        db_manager->set_active_schema(schema_name);
        catalog = db_manager->get_active_catalog();
        cout << "[CREATE SCHEMA] Schema '" << schema_name << "' created and activated!" << endl;
        res.body = "{\"success\":true,\"message\":\"Schema '" + schema_name + "' created successfully\",\"active_schema\":\"" + schema_name + "\",\"table_count\":0,\"tables\":{\"tables\":[]}}";
    } else {
        res.status_code = 400;
        res.body = "{\"error\":\"Schema '" + schema_name + "' already exists or invalid name\"}";
    }
    return res;
}

HttpResponse HttpServer::handle_use_schema(const HttpRequest& req) {
    HttpResponse res;
    if (!db_manager) {
        res.status_code = 400;
        res.body = "{\"error\":\"Multi-schema manager not initialized\"}";
        return res;
    }
    string schema_name = extract_schema_name(req);
    if (schema_name.empty()) {
        res.status_code = 400;
        res.body = "{\"error\":\"Missing schema name\"}";
        return res;
    }

    if (db_manager->set_active_schema(schema_name)) {
        catalog = db_manager->get_active_catalog();
        
        // Return the tables for the switched schema so frontend can update in one round-trip
        int table_count = catalog.load() ? catalog.load()->get_table_count() : 0;
        string tables_json = catalog.load() ? catalog.load()->to_json() : "{\"tables\":[]}";
        
        cout << "[USE SCHEMA] Switched to '" << schema_name << "' — " << table_count << " tables" << endl;
        
        res.body = "{\"success\":true,\"message\":\"Active schema changed to '" + schema_name + "'\",\"active_schema\":\"" + schema_name + "\",\"table_count\":" + to_string(table_count) + ",\"tables\":" + tables_json + "}";
    } else {
        res.status_code = 404;
        res.body = "{\"error\":\"Schema '" + schema_name + "' not found\"}";
    }
    return res;
}

HttpResponse HttpServer::handle_drop_schema(const string& schema_name) {
    HttpResponse res;
    if (!db_manager) {
        res.status_code = 400;
        res.body = "{\"error\":\"Multi-schema manager not initialized\"}";
        return res;
    }
    if (db_manager->drop_schema(schema_name)) {
        catalog = db_manager->get_active_catalog();
        res.body = "{\"success\":true,\"message\":\"Schema '" + schema_name + "' dropped successfully\",\"active_schema\":\"" + db_manager->get_active_schema() + "\"}";
    } else {
        res.status_code = 400;
        res.body = "{\"error\":\"Cannot drop schema '" + schema_name + "' (not found or last remaining schema)\"}";
    }
    return res;
}

HttpResponse HttpServer::handle_get_tables(const HttpRequest& req) {
    HttpResponse res;
    Catalog* target_cat = nullptr;
    string schema_used = db_manager ? db_manager->get_active_schema() : "default";
    if (db_manager) {
        if (req.query_params.count("schema")) {
            schema_used = req.query_params.at("schema");
            target_cat = db_manager->get_catalog(schema_used);
        } else {
            target_cat = db_manager->get_active_catalog();
        }
    } else {
        target_cat = catalog.load();
    }
    int count = target_cat ? target_cat->get_table_count() : 0;
    cout << "[GET TABLES] schema='" << schema_used << "' table_count=" << count << endl;
    res.body = target_cat ? target_cat->to_json() : "{\"tables\":[]}";
    return res;
}

HttpResponse HttpServer::handle_create_table(const HttpRequest& req) {
    HttpResponse res;
    // Simple parser for table creation: {"name": "tableName", "columns": [{"name":"id", "type":"INT", "is_primary_key":true}, ...]}
    const string& body = req.body;
    size_t name_pos = body.find("\"name\"");
    if (name_pos == string::npos) {
        res.status_code = 400;
        res.body = "{\"error\":\"Missing table name\"}";
        return res;
    }

    size_t name_val_start = body.find('"', name_pos + 6);
    if (name_val_start == string::npos) {
        res.status_code = 400;
        res.body = "{\"error\":\"Invalid table name format\"}";
        return res;
    }
    size_t name_val_end = body.find('"', name_val_start + 1);
    string table_name = body.substr(name_val_start + 1, name_val_end - name_val_start - 1);

    // Extract columns
    vector<ColumnDef> columns;
    size_t col_array_start = body.find("\"columns\"");
    if (col_array_start != string::npos) {
        size_t pos = col_array_start;
        while ((pos = body.find('{', pos)) != string::npos) {
            size_t end_pos = body.find('}', pos);
            if (end_pos == string::npos) break;
            string col_obj = body.substr(pos + 1, end_pos - pos - 1);
            pos = end_pos + 1;

            // Name
            size_t cname_pos = col_obj.find("\"name\"");
            if (cname_pos == string::npos) continue;
            size_t cn_start = col_obj.find('"', cname_pos + 6);
            size_t cn_end = col_obj.find('"', cn_start + 1);
            string col_name = col_obj.substr(cn_start + 1, cn_end - cn_start - 1);

            // Type
            FieldType type = FieldType::TYPE_STRING;
            if (col_obj.find("\"INT\"") != string::npos || col_obj.find("\"int\"") != string::npos) {
                type = FieldType::TYPE_INT;
            } else if (col_obj.find("\"DOUBLE\"") != string::npos || col_obj.find("\"double\"") != string::npos) {
                type = FieldType::TYPE_DOUBLE;
            } else if (col_obj.find("\"BOOL\"") != string::npos || col_obj.find("\"bool\"") != string::npos) {
                type = FieldType::TYPE_BOOL;
            }

            // Primary Key
            bool is_pk = (col_obj.find("\"is_primary_key\":true") != string::npos ||
                          col_obj.find("\"is_primary_key\": true") != string::npos);

            // Nullable
            bool is_null = (col_obj.find("\"is_nullable\":true") != string::npos ||
                            col_obj.find("\"is_nullable\": true") != string::npos);

            columns.push_back({col_name, type, is_pk, is_null});
        }
    }

    if (columns.empty()) {
        res.status_code = 400;
        res.body = "{\"error\":\"Table must have at least one column\"}";
        return res;
    }

    Catalog* target_cat = nullptr;
    if (db_manager) {
        if (req.query_params.count("schema")) {
            target_cat = db_manager->get_catalog(req.query_params.at("schema"));
        } else {
            target_cat = db_manager->get_active_catalog();
        }
    } else {
        target_cat = catalog.load();
    }

    if (!target_cat) {
        res.status_code = 400;
        res.body = "{\"error\":\"No active catalog/schema found\"}";
        return res;
    }

    vector<ForeignKeyDef> foreign_keys;
    size_t fk_pos = body.find("\"foreign_keys\"");
    if (fk_pos != string::npos) {
        size_t array_start = body.find('[', fk_pos);
        size_t array_end = array_start == string::npos ? string::npos : body.find(']', array_start);
        if (array_start != string::npos && array_end != string::npos) {
            auto read_json_string = [](const string& object, const string& key) -> string {
                size_t pos = object.find("\"" + key + "\"");
                if (pos == string::npos) return "";
                size_t start = object.find('"', pos + key.size() + 2);
                if (start == string::npos) return "";
                size_t end = object.find('"', start + 1);
                return end == string::npos ? "" : object.substr(start + 1, end - start - 1);
            };
            size_t pos = array_start;
            while ((pos = body.find('{', pos)) != string::npos && pos < array_end) {
                size_t end = body.find('}', pos);
                if (end == string::npos || end > array_end) break;
                string object = body.substr(pos, end - pos + 1);
                string column = read_json_string(object, "column");
                if (column.empty()) column = read_json_string(object, "column_name");
                string referenced_table = read_json_string(object, "referenced_table");
                string referenced_column = read_json_string(object, "referenced_column");
                if (column.empty() || referenced_table.empty() || referenced_column.empty()) {
                    res.status_code = 400;
                    res.body = "{\"error\":\"Each foreign key needs column, referenced_table, and referenced_column\"}";
                    return res;
                }
                foreign_keys.push_back({column, referenced_table, referenced_column});
                pos = end + 1;
            }
        }
    }

    if (target_cat->create_table(table_name, columns, foreign_keys)) {
        res.body = "{\"status\":\"success\",\"message\":\"Table created successfully\",\"table\":\"" + table_name + "\"}";
    } else {
        res.status_code = 400;
        res.body = "{\"error\":\"Table already exists or creation failed\"}";
    }

    return res;
}

HttpResponse HttpServer::handle_drop_table(const string& table_name) {
    HttpResponse res;
    Catalog* active_catalog = catalog.load();
    if (!active_catalog || !active_catalog->get_table(table_name)) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }
    if (transaction_manager &&
        !transaction_manager->record_table_drop(db_manager ? db_manager->get_active_schema() : "default",
                                                table_name)) {
        res.status_code = 500;
        res.body = "{\"error\":\"Could not record the table drop in the write ahead log\"}";
        return res;
    }
    if (active_catalog->drop_table(table_name)) {
        res.body = "{\"status\":\"success\",\"message\":\"Table dropped successfully\"}";
    } else {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
    }
    return res;
}

HttpResponse HttpServer::handle_get_records(const string& table_name, size_t offset, size_t limit) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    const size_t count = static_cast<size_t>(max(0, t->get_record_count()));
    // Record browsing always returns a bounded page. Export uses its own endpoint.
    const size_t page_limit = limit ? min(limit, static_cast<size_t>(500)) : 50;
    const string records = t->records_to_json(offset, page_limit);
    res.body = "{\"status\":\"success\",\"table\":\"" + table_name + "\",\"count\":" +
               to_string(count) + ",\"offset\":" + to_string(offset) + ",\"records\":" + records + "}";
    return res;
}

HttpResponse HttpServer::handle_insert_record(const string& table_name, const string& body) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    string json_payload = body;
    size_t first_char = json_payload.find_first_not_of(" \t\r\n");
    if (first_char != string::npos && json_payload[first_char] == '{') {
        json_payload = "[" + json_payload + "]";
    }

    int count = t->import_json(json_payload);
    if (count > 0) {
        res.body = "{\"status\":\"success\",\"message\":\"Record inserted successfully\",\"count\":" + to_string(count) + "}";
    } else {
        res.status_code = 400;
        res.body = "{\"error\":\"Failed to insert record. Ensure types match schema and primary key is unique.\"}";
    }
    return res;
}

HttpResponse HttpServer::handle_get_record_by_key(const string& table_name, int key) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    Tuple found({});
    const auto search_start = chrono::steady_clock::now();
    const bool found_record = t->search_by_key(key, found);
    const auto elapsed_us = chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now() - search_start).count();
    if (found_record) {
        vector<Field> fields = found.get_tuple_fields();
        vector<ColumnDef> cols = t->get_schema().get_columns();
        ostringstream oss;
        oss << "{\"status\":\"success\",\"record\":{";
        for (size_t c = 0; c < cols.size() && c < fields.size(); c++) {
            if (c > 0) oss << ",";
            oss << "\"" << cols[c].name << "\":";
            if (fields[c].get_is_null()) oss << "null";
            else if (fields[c].get_field_type() == FieldType::TYPE_INT) oss << fields[c].get_value_int();
            else if (fields[c].get_field_type() == FieldType::TYPE_DOUBLE) oss << fields[c].get_value_double();
            else if (fields[c].get_field_type() == FieldType::TYPE_BOOL) oss << (fields[c].get_value_bool() ? "true" : "false");
            else oss << "\"" << fields[c].get_value_string() << "\"";
        }
        oss << "},\"elapsed_us\":" << elapsed_us << "}";
        res.body = oss.str();
    } else {
        res.status_code = 404;
        res.body = "{\"error\":\"Record with key " + to_string(key) + " not found\",\"elapsed_us\":" + to_string(elapsed_us) + "}";
    }
    return res;
}

HttpResponse HttpServer::handle_update_record(const string& table_name, int key, const string& body) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    // Try deleting and re-inserting
    if (t->delete_record(key)) {
        int count = t->import_json("[" + body + "]");
        if (count > 0) {
            res.body = "{\"status\":\"success\",\"message\":\"Record updated successfully\"}";
            return res;
        }
    }

    res.status_code = 400;
    res.body = "{\"error\":\"Failed to update record\"}";
    return res;
}

HttpResponse HttpServer::handle_delete_record(const string& table_name, int key) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    if (t->delete_record(key)) {
        res.body = "{\"status\":\"success\",\"message\":\"Record deleted successfully\"}";
    } else {
        res.status_code = 404;
        res.body = "{\"error\":\"Record with key " + to_string(key) + " not found\"}";
    }
    return res;
}

HttpResponse HttpServer::handle_range_search(const string& table_name, int low, int high, size_t limit) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    const auto search_start = chrono::steady_clock::now();
    size_t total_count = 0;
    vector<Tuple> matches = limit ? t->range_search(low, high, limit, total_count) : t->range_search(low, high);
    const auto elapsed_us = chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now() - search_start).count();
    if (!limit) total_count = matches.size();
    vector<ColumnDef> cols = t->get_schema().get_columns();

    ostringstream oss;
    oss << "{\"status\":\"success\",\"table\":\"" << table_name << "\",\"range\":{\"low\":" << low << ",\"high\":" << high << "},\"count\":" << total_count << ",\"truncated\":" << (total_count > matches.size() ? "true" : "false") << ",\"records\":[";
    for (size_t i = 0; i < matches.size(); i++) {
        if (i > 0) oss << ",";
        oss << "{";
        vector<Field> fields = matches[i].get_tuple_fields();
        for (size_t c = 0; c < cols.size() && c < fields.size(); c++) {
            if (c > 0) oss << ",";
            oss << "\"" << cols[c].name << "\":";
            if (fields[c].get_is_null()) oss << "null";
            else if (fields[c].get_field_type() == FieldType::TYPE_INT) oss << fields[c].get_value_int();
            else if (fields[c].get_field_type() == FieldType::TYPE_DOUBLE) oss << fields[c].get_value_double();
            else if (fields[c].get_field_type() == FieldType::TYPE_BOOL) oss << (fields[c].get_value_bool() ? "true" : "false");
            else oss << "\"" << fields[c].get_value_string() << "\"";
        }
        oss << "}";
    }
    oss << "],\"elapsed_us\":" << elapsed_us << ",\"rows_scanned\":" << matches.size() << "}";
    res.body = oss.str();
    return res;
}

HttpResponse HttpServer::handle_get_tree(const string& table_name, const HttpRequest& req) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    string tree_json;
    if (req.query_params.count("range")) {
        try {
            const int low = req.query_params.count("low") ? stoi(req.query_params.at("low")) : 0;
            const int high = req.query_params.count("high") ? stoi(req.query_params.at("high")) : 1000000;
            tree_json = t->get_tree_range_json(low, high);
        } catch (const exception&) {
            res.status_code = 400;
            res.body = "{\"error\":\"Invalid B+ tree range\"}";
            return res;
        }
    } else if (req.query_params.count("key")) {
        try {
            tree_json = t->get_tree_path_json(stoi(req.query_params.at("key")));
        } catch (const exception&) {
            res.status_code = 400;
            res.body = "{\"error\":\"Invalid B+ tree search key\"}";
            return res;
        }
    } else {
    try {
        if (req.query_params.count("path")) {
            vector<int> path;
            const string encoded_path = req.query_params.at("path");
            stringstream path_stream(encoded_path);
            string segment;
            while (getline(path_stream, segment, '.')) {
                if (segment.empty()) throw invalid_argument("empty path segment");
                const int child = stoi(segment);
                if (child < 0 || child >= BPLUS_TREE_ORDER) throw invalid_argument("invalid child index");
                path.push_back(child);
            }
            int depth = req.query_params.count("depth") ? stoi(req.query_params.at("depth")) : 2;
            depth = max(0, min(depth, 4));
            tree_json = t->get_tree_subtree_json(path, depth);
        } else {
            int depth = req.query_params.count("depth") ? stoi(req.query_params.at("depth")) : 2;
            depth = max(0, min(depth, 4));
            tree_json = t->get_tree_json(depth);
        }
    } catch (const exception&) {
        res.status_code = 400;
        res.body = "{\"error\":\"Invalid B+ tree path, key, or depth\"}";
        return res;
    }
    }
    res.body = "{\"status\":\"success\",\"table\":\"" + table_name + "\",\"tree\":" + tree_json + "}";
    return res;
}

HttpResponse HttpServer::handle_import_json(const string& table_name, const string& body) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    int count = t->import_json(body);
    res.body = "{\"status\":\"success\",\"message\":\"Imported " + to_string(count) + " records\",\"count\":" + to_string(count) + "}";
    return res;
}

HttpResponse HttpServer::handle_export_json(const string& table_name) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    res.body = t->records_to_json();
    return res;
}

HttpResponse HttpServer::handle_benchmark(const string& table_name) {
    HttpResponse res;
    Table* t = catalog.load() ? catalog.load()->get_table(table_name) : nullptr;
    if (!t) {
        res.status_code = 404;
        res.body = "{\"error\":\"Table not found\"}";
        return res;
    }

    int count = t->get_record_count();
    if (count == 0) {
        res.body = "{\"status\":\"empty\",\"table\":\"" + table_name + "\",\"message\":\"Insert records first to run benchmarks.\"}";
        return res;
    }

    // Sample actual keys directly from the index, including sparse key ranges.
    const bool skip_scan = count > 10000;
    const int primary_key_index = t->get_schema().get_primary_key_index();
    auto* leaf = t->get_index().get_root();
    while (leaf && !leaf->is_leaf) leaf = leaf->children[0];
    vector<int> test_keys;
    const int stride = max(1, count / 100);
    int position = 0;
    for (; leaf && test_keys.size() < 100; leaf = leaf->next_leaf)
        for (int i = 0; i < leaf->num_keys && test_keys.size() < 100; ++i, ++position)
            if (position % stride == 0) test_keys.push_back(leaf->keys[i]);
    if (test_keys.empty() || primary_key_index < 0)
        return {400, "Bad Request", "application/json", R"({"error":"No indexed keys available"})"};
    const int num_queries = static_cast<int>(test_keys.size());

    // 1. Measure B+ Tree Point Query Lookup
    auto start_btr = chrono::high_resolution_clock::now();
    for (int k : test_keys) {
        Tuple result({});
        t->search_by_key(k, result);
    }
    auto end_btr = chrono::high_resolution_clock::now();
    double btr_avg_us = chrono::duration_cast<chrono::nanoseconds>(end_btr - start_btr).count() / (num_queries * 1000.0);

    double scan_avg_us = 0;
    if (!skip_scan) {
        auto start_scan = chrono::steady_clock::now();
        for (int k : test_keys) {
            bool found = false;
            t->visit_records([&](Tuple& row) {
                if (row.get_field(primary_key_index).get_value_int() == k) found = true;
                return true;
            });
            if (!found) throw runtime_error("Benchmark key missing");
        }
        scan_avg_us = chrono::duration<double, micro>(chrono::steady_clock::now() - start_scan).count() / num_queries;
    }
    double speedup = btr_avg_us > 0 ? scan_avg_us / btr_avg_us : 0;

    BufferPoolManager* bpm = t->get_buffer_pool();
    size_t hits = bpm ? bpm->get_hit_count() : 0;
    size_t misses = bpm ? bpm->get_miss_count() : 0;
    double hit_rate = bpm ? bpm->get_hit_rate() : 0.0;
    size_t pool_size = bpm ? bpm->get_pool_size() : 0;
    size_t capacity_kb = pool_size * PAGE_SIZE / 1024;
    int btree_height = t->get_index().get_height();
    size_t table_page_count = t->get_page_ids().size();

    ostringstream oss;
    oss << fixed << setprecision(2);
    oss << "{"
        << "\"status\":\"success\","
        << "\"table\":\"" << table_name << "\","
        << "\"record_count\":" << count << ","
        << "\"sample_queries\":" << num_queries << ","
        << "\"btree_avg_us\":" << btr_avg_us << ","
        << "\"table_scan_avg_us\":" << (skip_scan ? "null" : to_string(scan_avg_us)) << ","
        << "\"speedup_factor\":" << (skip_scan ? "null" : to_string(speedup)) << ","
        << "\"scan_skipped\":" << (skip_scan ? "true," : "false,")
        << "\"btree_height\":" << btree_height << ","
        << "\"table_page_count\":" << table_page_count << ","
        << "\"buffer_pool\":{"
        << "\"pool_size\":" << pool_size << ","
        << "\"capacity_kb\":" << capacity_kb << ","
        << "\"hits\":" << hits << ","
        << "\"misses\":" << misses << ","
        << "\"hit_rate_pct\":" << hit_rate
        << "}"
        << "}";

    res.body = oss.str();
    return res;
}

HttpResponse HttpServer::handle_query(const HttpRequest& req) {
    HttpResponse res;
    string sql;
    string body = req.body;

    size_t s = body.find_first_not_of(" \t\r\n");
    if (s != string::npos) body = body.substr(s);
    size_t e = body.find_last_not_of(" \t\r\n");
    if (e != string::npos) body = body.substr(0, e + 1);

    if (body.empty()) {
        res.status_code = 400;
        res.body = "{\"success\":false,\"message\":\"Empty query body\"}";
        return res;
    }

    if (body.front() == '{') {
        size_t key_pos = body.find("\"sql\"");
        if (key_pos == string::npos) {
            key_pos = body.find("\"query\"");
        }
        if (key_pos != string::npos) {
            size_t colon_pos = body.find(':', key_pos);
            if (colon_pos != string::npos) {
                size_t val_start = body.find('"', colon_pos);
                if (val_start != string::npos) {
                    val_start++; // skip quote
                    string extracted;
                    bool escape = false;
                    for (size_t i = val_start; i < body.size(); ++i) {
                        char c = body[i];
                        if (escape) {
                            if (c == 'n') extracted += '\n';
                            else if (c == 't') extracted += '\t';
                            else if (c == 'r') extracted += '\r';
                            else if (c == '"') extracted += '"';
                            else if (c == '\\') extracted += '\\';
                            else extracted += c;
                            escape = false;
                        } else if (c == '\\') {
                            escape = true;
                        } else if (c == '"') {
                            break;
                        } else {
                            extracted += c;
                        }
                    }
                    sql = extracted;
                }
            }
        }
    }

    if (sql.empty()) {
        sql = body;
    }

    Catalog* request_catalog = db_manager ? db_manager->get_active_catalog() : catalog.load();
    QueryParser parser(request_catalog, db_manager, transaction_manager.get());
    if (req.query_params.count("result_offset")) {
        try {
            parser.set_result_page(stoull(req.query_params.at("result_offset")));
        } catch (...) {
            return {400, "Bad Request", "application/json", R"({"success":false,"message":"Invalid result offset"})"};
        }
    }
    const auto query_start = chrono::steady_clock::now();
    QueryResult qr = parser.execute(sql, extract_token(req));
    if (qr.success && !qr.query_table.empty()) {
        qr.elapsed_us = chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now() - query_start).count();
    }
    res.status_code = qr.success ? 200 : 400;
    res.body = parser.result_to_json(qr);
    return res;
}

HttpResponse HttpServer::handle_static_file(const string& req_path) {
    HttpResponse res;
    // CRITICAL: Any unhandled /api route MUST return JSON 404, NEVER HTML!
    if (req_path.rfind("/api", 0) == 0) {
        res.status_code = 404;
        res.status_text = "Not Found";
        res.content_type = "application/json";
        res.body = "{\"error\":\"Endpoint not found: " + req_path + "\"}";
        return res;
    }

    string file_path = req_path;
    if (file_path == "/" || file_path.empty()) file_path = "/index.html";

    string full_path = static_dir + file_path;
    if (!filesystem::exists(full_path)) {
        full_path = static_dir + "/index.html"; // SPA fallback
    }

    if (filesystem::exists(full_path)) {
        ifstream file(full_path, ios::binary);
        if (file) {
            ostringstream ss;
            ss << file.rdbuf();
            res.body = ss.str();

            if (full_path.rfind(".html") != string::npos) res.content_type = "text/html; charset=utf-8";
            else if (full_path.rfind(".js") != string::npos) res.content_type = "application/javascript";
            else if (full_path.rfind(".css") != string::npos) res.content_type = "text/css";
            else if (full_path.rfind(".json") != string::npos) res.content_type = "application/json";
            else if (full_path.rfind(".svg") != string::npos) res.content_type = "image/svg+xml";
            else if (full_path.rfind(".ico") != string::npos) res.content_type = "image/x-icon";
            else if (full_path.rfind(".png") != string::npos) res.content_type = "image/png";
            else if (full_path.rfind(".woff2") != string::npos) res.content_type = "font/woff2";
            else res.content_type = "text/plain";
            return res;
        }
    }

    res.status_code = 404;
    res.status_text = "Not Found";
    res.body = "Not found";
    res.content_type = "text/plain";
    return res;
}

void HttpServer::send_response(SOCKET client_socket, const HttpResponse& res) {
    ostringstream oss;
    oss << "HTTP/1.1 " << res.status_code << " " << res.status_text << "\r\n";
    oss << "Content-Type: " << res.content_type << "\r\n";
    oss << "Content-Length: " << res.body.size() << "\r\n";
    oss << "Access-Control-Allow-Origin: *\r\n";
    oss << "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n";
    oss << "Access-Control-Allow-Headers: Content-Type, Authorization, X-Session-Token\r\n";
    oss << "Connection: close\r\n\r\n";
    oss << res.body;

    string response_str = oss.str();
    const char* ptr = response_str.c_str();
    int remaining = (int)response_str.size();
    while (remaining > 0) {
        int sent = send(client_socket, ptr, remaining, 0);
        if (sent <= 0) break;
        ptr += sent;
        remaining -= sent;
    }
}

void HttpServer::handle_client(SOCKET client_socket) {
    string raw_request;
    char buffer[4096];

    while (true) {
        int bytes = recv(client_socket, buffer, sizeof(buffer), 0);
        if (bytes <= 0) break;
        raw_request.append(buffer, bytes);

        size_t header_end = raw_request.find("\r\n\r\n");
        if (header_end != string::npos) {
            size_t cl_pos = raw_request.find("Content-Length:");
            if (cl_pos == string::npos) cl_pos = raw_request.find("content-length:");
            if (cl_pos != string::npos && cl_pos < header_end) {
                size_t val_start = cl_pos + 15;
                size_t line_end = raw_request.find("\r\n", val_start);
                int content_len = stoi(raw_request.substr(val_start, line_end - val_start));
                size_t body_len = raw_request.size() - (header_end + 4);
                if (body_len >= (size_t)content_len) {
                    break;
                }
            } else {
                break;
            }
        }
    }

    if (!raw_request.empty()) {
        HttpRequest req = parse_request(raw_request);
        HttpResponse res;
        try {
            res = route_request(req);
        } catch (const std::exception&) {
            string token = extract_token(req);
            if (transaction_manager && transaction_manager->is_active(token)) {
                auto session_guard = transaction_manager->lock_session(token);
                string rollback_error;
                transaction_manager->rollback(token, rollback_error);
            }
            res.status_code = 500;
            res.body = "{\"error\":\"The request failed and its active transaction was rolled back\"}";
        }
        send_response(client_socket, res);
    }
    closesocket(client_socket);
}

void HttpServer::start() {
    server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server_socket == INVALID_SOCKET) {
        cerr << "Failed to create socket." << endl;
        return;
    }

    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons((u_short)port);

    if (bind(server_socket, (sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        cerr << "Failed to bind socket to port " << port << "." << endl;
        closesocket(server_socket);
        return;
    }

    if (listen(server_socket, 10) == SOCKET_ERROR) {
        cerr << "Failed to listen on socket." << endl;
        closesocket(server_socket);
        return;
    }

    is_running = true;
    cout << "=====================================================" << endl;
    cout << " Relational Database Engine Server is RUNNING!      " << endl;
    cout << " Listening on: http://localhost:" << port << endl;
    cout << " Web UI:        http://localhost:" << port << "/" << endl;
    cout << " API Base:      http://localhost:" << port << "/api/tables" << endl;
    cout << "=====================================================" << endl;

    while (is_running) {
        sockaddr_in client_addr{};
        int client_size = sizeof(client_addr);
        SOCKET client_socket = accept(server_socket, (sockaddr*)&client_addr, &client_size);
        if (client_socket != INVALID_SOCKET) {
            {
                std::lock_guard<std::mutex> guard(clients_mutex);
                if (!is_running) {
                    closesocket(client_socket);
                    continue;
                }
                active_clients.fetch_add(1);
            }
            std::thread([this, client_socket] {
                try {
                    handle_client(client_socket);
                } catch (...) {
                    closesocket(client_socket);
                }
                if (active_clients.fetch_sub(1) == 1) clients_finished.notify_all();
            }).detach();
        }
    }
}
