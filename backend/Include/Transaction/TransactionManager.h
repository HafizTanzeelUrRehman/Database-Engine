#pragma once

#include "Catalog\Schema.h"
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class DatabaseManager;
class Table;

enum class IsolationLevel {
    READ_COMMITTED,
    REPEATABLE_READ,
    SERIALIZABLE
};

class TransactionManager {
private:
    enum class LockMode { SHARED, EXCLUSIVE };

    struct TableSnapshot {
        std::string schema_name;
        std::string table_name;
        std::vector<ColumnDef> columns;
        std::string records_json;
        Table* table{nullptr};
    };

    struct Transaction {
        uint64_t id{0};
        IsolationLevel isolation{IsolationLevel::READ_COMMITTED};
        bool implicit{false};
        bool failed{false};
        std::unordered_map<std::string, TableSnapshot> before_images;
        std::unordered_map<std::string, LockMode> held_locks;
        std::unordered_set<std::string> statement_reads;
    };

    struct LockHolder {
        uint64_t transaction_id;
        LockMode mode;
    };

    std::string wal_path;
    bool wal_enabled{true};
    mutable std::mutex state_mutex;
    std::unordered_map<std::string, std::shared_ptr<Transaction>> sessions;
    std::unordered_map<std::string, IsolationLevel> session_defaults;
    uint64_t next_transaction_id{1};

    std::mutex lock_mutex;
    std::condition_variable lock_changed;
    std::unordered_map<std::string, std::vector<LockHolder>> lock_table;
    std::unordered_map<uint64_t, std::unordered_set<uint64_t>> wait_for;
    std::mutex wal_mutex;
    std::mutex session_gate_mutex;
    std::unordered_map<std::string, std::shared_ptr<std::mutex>> session_gates;
    std::shared_mutex database_guard;

    std::shared_ptr<Transaction> find_transaction(const std::string& client_id) const;
    bool acquire_lock(const std::shared_ptr<Transaction>& transaction,
                      const std::string& resource, LockMode mode, std::string& error);
    void release_one(uint64_t transaction_id, const std::string& resource);
    void release_all(const std::shared_ptr<Transaction>& transaction);
    bool append_snapshot(uint8_t type, const TableSnapshot& snapshot, uint64_t transaction_id);
    bool append_marker(uint8_t type, uint64_t transaction_id);
    bool restore_snapshot(const TableSnapshot& snapshot);
    static bool has_path(uint64_t from, uint64_t to,
                         const std::unordered_map<uint64_t, std::unordered_set<uint64_t>>& graph);

public:
    explicit TransactionManager(std::string wal_file_path, bool enabled = true);
    bool is_wal_enabled() const { return wal_enabled; }
    // Caller must hold the exclusive database guard and have no active transactions.
    bool configure_wal(bool enabled, DatabaseManager& database, std::string& error);
    std::unique_lock<std::mutex> lock_session(const std::string& client_id);
    std::shared_lock<std::shared_mutex> lock_data_request();
    std::unique_lock<std::shared_mutex> lock_catalog_change();

    bool set_default_isolation(const std::string& client_id, IsolationLevel isolation);
    bool begin(const std::string& client_id, bool implicit, std::string& error);
    bool is_active(const std::string& client_id) const;
    bool has_active_transactions() const;
    bool is_implicit(const std::string& client_id) const;
    IsolationLevel default_isolation(const std::string& client_id) const;
    IsolationLevel active_isolation(const std::string& client_id) const;

    bool begin_statement(const std::string& client_id, const std::string& schema_name,
                         const std::string& table_name, Table* table, bool write,
                         bool& owns_transaction, std::string& error);
    bool finish_statement(const std::string& client_id, bool owns_transaction,
                          bool success, std::string& error);
    bool commit(const std::string& client_id, std::string& error);
    bool rollback(const std::string& client_id, std::string& error);
    bool record_table_drop(const std::string& schema_name, const std::string& table_name);

    static bool recover(const std::string& wal_file_path, DatabaseManager& database);
};
