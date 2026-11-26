#pragma once

#include "Auth/SHA256.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <chrono>

namespace Auth {

struct UserRecord {
    std::string username;
    std::string salt;
    std::string password_hash;
    std::string role; // "admin", "read_write", "read_only"
    std::string created_at;
};

struct SessionRecord {
    std::string token;
    std::string username;
    std::string role;
    int64_t expires_at{0};
};

class AuthManager {
private:
    std::string auth_file_path;
    std::unordered_map<std::string, UserRecord> users;
    std::unordered_map<std::string, SessionRecord> active_sessions;
    mutable std::mutex auth_mutex;

    void load_from_disk();
    void save_to_disk();
    static int64_t current_timestamp();
    static std::string current_datetime_string();

public:
    explicit AuthManager(std::string file_path = "data/auth.json");

    bool is_setup_required() const;
    bool setup_initial_root(const std::string& username, const std::string& password);
    bool authenticate(const std::string& username, const std::string& password, SessionRecord& out_session);
    bool validate_session(const std::string& token, SessionRecord& out_session);
    void invalidate_session(const std::string& token);
    bool create_user(const std::string& username, const std::string& password, const std::string& role = "read_write");
    bool delete_user(const std::string& username);
    bool change_password(const std::string& username, const std::string& old_password, const std::string& new_password);
    std::vector<UserRecord> list_users() const;
    size_t user_count() const;
};

} // namespace Auth
