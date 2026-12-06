#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define _HAS_STD_BYTE 0
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
typedef int SOCKET;
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
#define closesocket close
#endif

#include "Catalog/Catalog.h"
#include "Catalog/DatabaseManager.h"
#include "Query/QueryParser.h"
#include "Auth/AuthManager.h"
#include "Transaction/TransactionManager.h"
#include <string>
#include <functional>
#include <unordered_map>
#include <memory>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

struct HttpRequest {
    std::string method;
    std::string path;
    std::string query_string;
    std::unordered_map<std::string, std::string> headers;
    std::unordered_map<std::string, std::string> query_params;
    std::string body;
};

struct HttpResponse {
    int status_code{200};
    std::string status_text{"OK"};
    std::string content_type{"application/json"};
    std::string body;
};

class HttpServer {
private:
    int port{8080};
    std::atomic<Catalog*> catalog{nullptr};
    DatabaseManager* db_manager{nullptr};
    std::unique_ptr<TransactionManager> transaction_manager;
    Auth::AuthManager* auth_manager{nullptr};
    std::string static_dir{"public"};
    std::atomic<bool> is_running{false};
    SOCKET server_socket{INVALID_SOCKET};
    std::atomic<size_t> active_clients{0};
    std::mutex clients_mutex;
    std::condition_variable clients_finished;

    void handle_client(SOCKET client_socket);
    HttpRequest parse_request(const std::string& raw_request);
    HttpResponse route_request(const HttpRequest& req);

    // Auth Utilities & Handlers
    std::string extract_token(const HttpRequest& req);
    bool check_auth(const HttpRequest& req, Auth::SessionRecord& out_sess);
    HttpResponse handle_auth_status(const HttpRequest& req);
    HttpResponse handle_auth_setup(const HttpRequest& req);
    HttpResponse handle_auth_login(const HttpRequest& req);
    HttpResponse handle_auth_logout(const HttpRequest& req);
    HttpResponse handle_auth_me(const HttpRequest& req);
    HttpResponse handle_auth_list_users(const HttpRequest& req);
    HttpResponse handle_auth_create_user(const HttpRequest& req);
    HttpResponse handle_auth_delete_user(const std::string& username, const HttpRequest& req);

    // Schema / Database Handlers
    HttpResponse handle_get_schemas(const HttpRequest& req);
    HttpResponse handle_create_schema(const HttpRequest& req);
    HttpResponse handle_use_schema(const HttpRequest& req);
    HttpResponse handle_drop_schema(const std::string& schema_name);

    // API Handlers
    HttpResponse handle_get_tables(const HttpRequest& req);
    HttpResponse handle_create_table(const HttpRequest& req);
    HttpResponse handle_drop_table(const std::string& table_name);
    HttpResponse handle_get_records(const std::string& table_name, size_t offset = 0, size_t limit = 0);
    HttpResponse handle_insert_record(const std::string& table_name, const std::string& body);
    HttpResponse handle_get_record_by_key(const std::string& table_name, int key);
    HttpResponse handle_update_record(const std::string& table_name, int key, const std::string& body);
    HttpResponse handle_delete_record(const std::string& table_name, int key);
    HttpResponse handle_range_search(const std::string& table_name, int low, int high, size_t limit = 0);
    HttpResponse handle_get_tree(const std::string& table_name, const HttpRequest& req);
    HttpResponse handle_import_json(const std::string& table_name, const std::string& body);
    HttpResponse handle_export_json(const std::string& table_name);
    HttpResponse handle_benchmark(const std::string& table_name);
    HttpResponse handle_query(const HttpRequest& req);
    HttpResponse handle_static_file(const std::string& path);

    void send_response(SOCKET client_socket, const HttpResponse& res);

public:
    HttpServer(int port, DatabaseManager* db_mgr, std::string static_folder = "public", Auth::AuthManager* auth_mgr = nullptr);
    HttpServer(int port, Catalog* cat, std::string static_folder = "public", Auth::AuthManager* auth_mgr = nullptr);
    ~HttpServer();

    void start();
    void stop();
};
