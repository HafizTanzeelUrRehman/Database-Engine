#include "Auth/AuthManager.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <filesystem>
#include <ctime>
#include <iomanip>

namespace Auth {

AuthManager::AuthManager(std::string file_path) : auth_file_path(std::move(file_path)) {
    load_from_disk();
}

int64_t AuthManager::current_timestamp() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

std::string AuthManager::current_datetime_string() {
    auto now = std::chrono::system_clock::now();
    std::time_t now_c = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf;
#ifdef _WIN32
    localtime_s(&tm_buf, &now_c);
#else
    localtime_r(&now_c, &tm_buf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

void AuthManager::load_from_disk() {
    std::lock_guard<std::mutex> lock(auth_mutex);
    users.clear();

    if (!std::filesystem::exists(auth_file_path)) {
        return;
    }

    std::ifstream file(auth_file_path);
    if (!file.is_open()) return;

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();

    // Parse JSON users array
    size_t users_pos = content.find("\"users\"");
    if (users_pos == std::string::npos) return;

    size_t array_start = content.find('[', users_pos);
    size_t array_end = content.rfind(']');
    if (array_start == std::string::npos || array_end == std::string::npos || array_end <= array_start) return;

    std::string users_json = content.substr(array_start + 1, array_end - array_start - 1);
    
    // Parse each user object: { ... }
    size_t pos = 0;
    while ((pos = users_json.find('{', pos)) != std::string::npos) {
        size_t obj_end = users_json.find('}', pos);
        if (obj_end == std::string::npos) break;

        std::string obj_str = users_json.substr(pos + 1, obj_end - pos - 1);
        pos = obj_end + 1;

        auto extract_field = [&](const std::string& key) -> std::string {
            std::string search = "\"" + key + "\"";
            size_t kpos = obj_str.find(search);
            if (kpos == std::string::npos) return "";
            size_t colon = obj_str.find(':', kpos + search.size());
            if (colon == std::string::npos) return "";
            size_t val_start = obj_str.find('"', colon);
            if (val_start == std::string::npos) return "";
            size_t val_end = obj_str.find('"', val_start + 1);
            if (val_end == std::string::npos) return "";
            return obj_str.substr(val_start + 1, val_end - val_start - 1);
        };

        UserRecord u;
        u.username = extract_field("username");
        u.salt = extract_field("salt");
        u.password_hash = extract_field("password_hash");
        u.role = extract_field("role");
        u.created_at = extract_field("created_at");

        if (u.role.empty()) u.role = "read_write";
        if (!u.username.empty() && !u.password_hash.empty()) {
            users[u.username] = u;
        }
    }
}

void AuthManager::save_to_disk() {
    std::filesystem::path p(auth_file_path);
    if (p.has_parent_path() && !std::filesystem::exists(p.parent_path())) {
        std::filesystem::create_directories(p.parent_path());
    }

    std::ofstream file(auth_file_path, std::ios::trunc);
    if (!file.is_open()) return;

    file << "{\n";
    file << "  \"users\": [\n";

    bool first = true;
    for (const auto& pair : users) {
        const auto& u = pair.second;
        if (!first) file << ",\n";
        first = false;
        file << "    {\n";
        file << "      \"username\": \"" << u.username << "\",\n";
        file << "      \"salt\": \"" << u.salt << "\",\n";
        file << "      \"password_hash\": \"" << u.password_hash << "\",\n";
        file << "      \"role\": \"" << u.role << "\",\n";
        file << "      \"created_at\": \"" << u.created_at << "\"\n";
        file << "    }";
    }

    file << "\n  ]\n";
    file << "}\n";
}

bool AuthManager::is_setup_required() const {
    std::lock_guard<std::mutex> lock(auth_mutex);
    return users.empty();
}

bool AuthManager::setup_initial_root(const std::string& username, const std::string& password) {
    std::lock_guard<std::mutex> lock(auth_mutex);
    if (!users.empty()) {
        return false; // Setup already done
    }
    if (username.empty() || password.empty()) {
        return false;
    }

    UserRecord root_user;
    root_user.username = username;
    root_user.salt = generate_salt(16);
    root_user.password_hash = compute_sha256(password + root_user.salt);
    root_user.role = "admin";
    root_user.created_at = current_datetime_string();

    users[username] = root_user;
    save_to_disk();
    return true;
}

bool AuthManager::authenticate(const std::string& username, const std::string& password, SessionRecord& out_session) {
    std::lock_guard<std::mutex> lock(auth_mutex);
    auto it = users.find(username);
    if (it == users.end()) {
        return false;
    }

    const UserRecord& u = it->second;
    std::string test_hash = compute_sha256(password + u.salt);
    if (test_hash != u.password_hash) {
        return false;
    }

    // Generate active session (24 hours expiry)
    SessionRecord sess;
    sess.token = generate_session_token(32);
    sess.username = u.username;
    sess.role = u.role;
    sess.expires_at = current_timestamp() + 86400; // 24 hours

    active_sessions[sess.token] = sess;
    out_session = sess;
    return true;
}

bool AuthManager::validate_session(const std::string& token, SessionRecord& out_session) {
    if (token.empty()) return false;
    std::lock_guard<std::mutex> lock(auth_mutex);

    auto it = active_sessions.find(token);
    if (it == active_sessions.end()) {
        return false;
    }

    if (current_timestamp() > it->second.expires_at) {
        active_sessions.erase(it);
        return false;
    }

    out_session = it->second;
    return true;
}

void AuthManager::invalidate_session(const std::string& token) {
    std::lock_guard<std::mutex> lock(auth_mutex);
    active_sessions.erase(token);
}

bool AuthManager::create_user(const std::string& username, const std::string& password, const std::string& role) {
    std::lock_guard<std::mutex> lock(auth_mutex);
    if (username.empty() || password.empty()) return false;
    if (users.find(username) != users.end()) return false; // already exists

    UserRecord u;
    u.username = username;
    u.salt = generate_salt(16);
    u.password_hash = compute_sha256(password + u.salt);
    u.role = role.empty() ? "read_write" : role;
    u.created_at = current_datetime_string();

    users[username] = u;
    save_to_disk();
    return true;
}

bool AuthManager::delete_user(const std::string& username) {
    std::lock_guard<std::mutex> lock(auth_mutex);
    if (users.size() <= 1) return false; // Cannot delete the only user
    if (username == "root") return false; // Protect default root

    auto it = users.find(username);
    if (it == users.end()) return false;

    users.erase(it);
    save_to_disk();
    return true;
}

bool AuthManager::change_password(const std::string& username, const std::string& old_password, const std::string& new_password) {
    std::lock_guard<std::mutex> lock(auth_mutex);
    auto it = users.find(username);
    if (it == users.end()) return false;

    if (!old_password.empty()) {
        std::string test_hash = compute_sha256(old_password + it->second.salt);
        if (test_hash != it->second.password_hash) return false;
    }

    it->second.salt = generate_salt(16);
    it->second.password_hash = compute_sha256(new_password + it->second.salt);
    save_to_disk();
    return true;
}

std::vector<UserRecord> AuthManager::list_users() const {
    std::lock_guard<std::mutex> lock(auth_mutex);
    std::vector<UserRecord> result;
    result.reserve(users.size());
    for (const auto& pair : users) {
        UserRecord safe_copy = pair.second;
        safe_copy.password_hash = "********";
        safe_copy.salt = "********";
        result.push_back(safe_copy);
    }
    return result;
}

size_t AuthManager::user_count() const {
    std::lock_guard<std::mutex> lock(auth_mutex);
    return users.size();
}

} // namespace Auth
