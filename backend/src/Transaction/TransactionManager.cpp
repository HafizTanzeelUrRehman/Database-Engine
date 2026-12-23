#ifdef _WIN32
#ifndef _HAS_STD_BYTE
#define _HAS_STD_BYTE 0
#endif
#endif

#include "Transaction/TransactionManager.h"
#include "Catalog/DatabaseManager.h"
#include "Catalog/Table.h"
#include "Storage/Page/Page.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace {
constexpr uint32_t WAL_MAGIC = 0x4442574C;
constexpr uint8_t WAL_BEFORE = 1;
constexpr uint8_t WAL_AFTER = 2;
constexpr uint8_t WAL_COMMIT = 3;
constexpr uint8_t WAL_ABORT = 4;
constexpr uint8_t WAL_DROP_TABLE = 5;
constexpr uint64_t MAX_WAL_RECORD_BYTES = 1024ull * 1024ull * 1024ull;

bool sync_file(const std::string& path) {
#ifdef _WIN32
    int file = _open(path.c_str(), _O_RDWR | _O_BINARY);
    if (file < 0) return false;
    bool ok = _commit(file) == 0;
    _close(file);
    return ok;
#else
    int file = open(path.c_str(), O_RDWR);
    if (file < 0) return false;
    bool ok = fsync(file) == 0;
    close(file);
    return ok;
#endif
}

template <typename T>
bool read_value(std::istream& input, T& value) {
    input.read(reinterpret_cast<char*>(&value), sizeof(T));
    return input.good();
}

template <typename T>
void write_value(std::ostream& output, const T& value) {
    output.write(reinterpret_cast<const char*>(&value), sizeof(T));
}

std::string table_key(const std::string& schema_name, const std::string& table_name) {
    return schema_name + "\n" + table_name;
}
}

TransactionManager::TransactionManager(std::string path, bool enabled)
    : wal_path(std::move(path)), wal_enabled(enabled) {
    std::filesystem::path parent = std::filesystem::path(wal_path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent);

    std::ifstream input(wal_path, std::ios::binary);
    uint64_t largest_id = 0;
    for (;;) {
        uint32_t magic = 0;
        input.read(reinterpret_cast<char*>(&magic), sizeof(magic));
        if (!input.good() || magic != WAL_MAGIC) break;

        uint8_t type = 0;
        uint64_t transaction_id = 0, json_size = 0;
        uint32_t schema_size = 0, table_size = 0, column_count = 0;
        if (!read_value(input, type) || !read_value(input, transaction_id) ||
            !read_value(input, schema_size) || !read_value(input, table_size) ||
            !read_value(input, column_count) || !read_value(input, json_size)) break;
        largest_id = std::max(largest_id, transaction_id);
        input.seekg(static_cast<std::streamoff>(schema_size) + table_size, std::ios::cur);
        bool complete = input.good();
        for (uint32_t column = 0; complete && column < column_count; ++column) {
            uint32_t name_size = 0;
            if (!read_value(input, name_size)) {
                complete = false;
                break;
            }
            input.seekg(name_size, std::ios::cur);
            int32_t field_type = 0;
            uint8_t primary_key = 0, nullable = 0;
            complete = input.good() && read_value(input, field_type) &&
                       read_value(input, primary_key) && read_value(input, nullable);
        }
        if (!complete || json_size > MAX_WAL_RECORD_BYTES) break;
        input.seekg(static_cast<std::streamoff>(json_size), std::ios::cur);
        if (!input.good()) break;
    }
    next_transaction_id = largest_id + 1;
}

bool TransactionManager::configure_wal(bool enabled, DatabaseManager& database, std::string& error) {
    if (enabled == wal_enabled) return true;
    if (has_active_transactions()) {
        error = "Finish active transactions before changing WAL mode";
        return false;
    }
    // Flush the current committed pages before retiring the old recovery log.
    for (const auto& schema_name : database.list_schemas()) {
        Catalog* catalog = database.get_catalog(schema_name);
        if (!catalog) continue;
        for (const auto& table_name : catalog->list_tables()) {
            Table* table = catalog->get_table(table_name);
            if (!table || !table->flush_storage()) {
                error = "Could not flush database pages; WAL mode was unchanged";
                return false;
            }
        }
    }
    {
        std::ofstream log(wal_path, std::ios::binary | std::ios::trunc);
        log.flush();
        if (!log.good()) {
            error = "Could not checkpoint the transaction log";
            return false;
        }
    }
    if (!sync_file(wal_path)) {
        error = "Could not flush the checkpointed log";
        return false;
    }
    if (!database.persist_wal_enabled(enabled)) {
        error = "Could not save the WAL setting";
        return false;
    }
    wal_enabled = enabled;
    return true;
}

std::unique_lock<std::mutex> TransactionManager::lock_session(const std::string& client_id) {
    std::shared_ptr<std::mutex> gate;
    {
        std::lock_guard<std::mutex> guard(session_gate_mutex);
        auto& stored_gate = session_gates[client_id];
        if (!stored_gate) stored_gate = std::make_shared<std::mutex>();
        gate = stored_gate;
    }
    return std::unique_lock<std::mutex>(*gate);
}

std::shared_lock<std::shared_mutex> TransactionManager::lock_data_request() {
    return std::shared_lock<std::shared_mutex>(database_guard);
}

std::unique_lock<std::shared_mutex> TransactionManager::lock_catalog_change() {
    return std::unique_lock<std::shared_mutex>(database_guard);
}

std::shared_ptr<TransactionManager::Transaction> TransactionManager::find_transaction(
    const std::string& client_id) const {
    std::lock_guard<std::mutex> guard(state_mutex);
    auto found = sessions.find(client_id);
    return found == sessions.end() ? nullptr : found->second;
}

bool TransactionManager::set_default_isolation(const std::string& client_id,
                                                IsolationLevel isolation) {
    std::lock_guard<std::mutex> guard(state_mutex);
    if (sessions.find(client_id) != sessions.end()) return false;
    session_defaults[client_id] = isolation;
    return true;
}

IsolationLevel TransactionManager::default_isolation(const std::string& client_id) const {
    std::lock_guard<std::mutex> guard(state_mutex);
    auto found = session_defaults.find(client_id);
    return found == session_defaults.end() ? IsolationLevel::READ_COMMITTED : found->second;
}

IsolationLevel TransactionManager::active_isolation(const std::string& client_id) const {
    auto transaction = find_transaction(client_id);
    return transaction ? transaction->isolation : default_isolation(client_id);
}

bool TransactionManager::begin(const std::string& client_id, bool implicit, std::string& error) {
    std::lock_guard<std::mutex> guard(state_mutex);
    if (sessions.find(client_id) != sessions.end()) {
        error = "A transaction is already active for this session";
        return false;
    }

    auto transaction = std::make_shared<Transaction>();
    transaction->id = next_transaction_id++;
    auto configured = session_defaults.find(client_id);
    transaction->isolation = configured == session_defaults.end()
        ? IsolationLevel::READ_COMMITTED : configured->second;
    transaction->implicit = implicit;
    sessions[client_id] = std::move(transaction);
    return true;
}

bool TransactionManager::is_active(const std::string& client_id) const {
    return find_transaction(client_id) != nullptr;
}

bool TransactionManager::has_active_transactions() const {
    std::lock_guard<std::mutex> guard(state_mutex);
    return !sessions.empty();
}

bool TransactionManager::is_implicit(const std::string& client_id) const {
    auto transaction = find_transaction(client_id);
    return transaction && transaction->implicit;
}

bool TransactionManager::has_path(
    uint64_t from, uint64_t to,
    const std::unordered_map<uint64_t, std::unordered_set<uint64_t>>& graph) {
    std::vector<uint64_t> pending{from};
    std::unordered_set<uint64_t> visited;
    while (!pending.empty()) {
        uint64_t current = pending.back();
        pending.pop_back();
        if (current == to) return true;
        if (!visited.insert(current).second) continue;
        auto edges = graph.find(current);
        if (edges != graph.end()) {
            pending.insert(pending.end(), edges->second.begin(), edges->second.end());
        }
    }
    return false;
}

bool TransactionManager::acquire_lock(const std::shared_ptr<Transaction>& transaction,
                                     const std::string& resource, LockMode mode,
                                     std::string& error) {
    std::unique_lock<std::mutex> guard(lock_mutex);
    for (;;) {
        auto already_held = transaction->held_locks.find(resource);
        if (already_held != transaction->held_locks.end() &&
            (already_held->second == LockMode::EXCLUSIVE || mode == LockMode::SHARED)) {
            return true;
        }

        std::unordered_set<uint64_t> blockers;
        auto holders = lock_table.find(resource);
        if (holders != lock_table.end()) {
            for (const LockHolder& holder : holders->second) {
                if (holder.transaction_id == transaction->id) continue;
                if (mode == LockMode::EXCLUSIVE || holder.mode == LockMode::EXCLUSIVE) {
                    blockers.insert(holder.transaction_id);
                }
            }
        }

        if (blockers.empty()) {
            auto& resource_holders = lock_table[resource];
            auto own = std::find_if(resource_holders.begin(), resource_holders.end(),
                [&](const LockHolder& holder) { return holder.transaction_id == transaction->id; });
            if (own == resource_holders.end()) {
                resource_holders.push_back({transaction->id, mode});
            } else {
                own->mode = mode;
            }
            transaction->held_locks[resource] = mode;
            wait_for.erase(transaction->id);
            for (auto& edge : wait_for) edge.second.erase(transaction->id);
            return true;
        }

        wait_for[transaction->id] = blockers;
        for (uint64_t blocker : blockers) {
            if (has_path(blocker, transaction->id, wait_for)) {
                wait_for.erase(transaction->id);
                // A wait cycle means one transaction must roll back to let the other continue
                error = "Deadlock detected and transaction must be rolled back";
                return false;
            }
        }
        lock_changed.wait(guard);
    }
}

void TransactionManager::release_one(uint64_t transaction_id, const std::string& resource) {
    std::lock_guard<std::mutex> guard(lock_mutex);
    auto found = lock_table.find(resource);
    if (found != lock_table.end()) {
        auto& holders = found->second;
        holders.erase(std::remove_if(holders.begin(), holders.end(),
            [&](const LockHolder& holder) { return holder.transaction_id == transaction_id; }),
            holders.end());
        if (holders.empty()) lock_table.erase(found);
    }
    wait_for.erase(transaction_id);
    for (auto& edge : wait_for) edge.second.erase(transaction_id);
    lock_changed.notify_all();
}

void TransactionManager::release_all(const std::shared_ptr<Transaction>& transaction) {
    std::vector<std::string> resources;
    resources.reserve(transaction->held_locks.size());
    for (const auto& entry : transaction->held_locks) resources.push_back(entry.first);
    for (const auto& resource : resources) release_one(transaction->id, resource);
    transaction->held_locks.clear();
}

bool TransactionManager::append_snapshot(uint8_t type, const TableSnapshot& snapshot,
                                         uint64_t transaction_id) {
    if (!wal_enabled) return true;
    std::lock_guard<std::mutex> guard(wal_mutex);
    std::ofstream output(wal_path, std::ios::binary | std::ios::app);
    if (!output) return false;

    uint32_t magic = WAL_MAGIC;
    uint32_t schema_size = static_cast<uint32_t>(snapshot.schema_name.size());
    uint32_t table_size = static_cast<uint32_t>(snapshot.table_name.size());
    uint32_t column_count = static_cast<uint32_t>(snapshot.columns.size());
    uint64_t json_size = static_cast<uint64_t>(snapshot.records_json.size());
    write_value(output, magic);
    write_value(output, type);
    write_value(output, transaction_id);
    write_value(output, schema_size);
    write_value(output, table_size);
    write_value(output, column_count);
    write_value(output, json_size);
    output.write(snapshot.schema_name.data(), schema_size);
    output.write(snapshot.table_name.data(), table_size);
    for (const ColumnDef& column : snapshot.columns) {
        uint32_t name_size = static_cast<uint32_t>(column.name.size());
        int32_t field_type = static_cast<int32_t>(column.type);
        uint8_t primary_key = column.is_primary_key ? 1 : 0;
        uint8_t nullable = column.is_nullable ? 1 : 0;
        write_value(output, name_size);
        output.write(column.name.data(), name_size);
        write_value(output, field_type);
        write_value(output, primary_key);
        write_value(output, nullable);
    }
    output.write(snapshot.records_json.data(), static_cast<std::streamsize>(json_size));
    output.flush();
    if (!output.good()) return false;
    output.close();
    return sync_file(wal_path);
}

bool TransactionManager::append_marker(uint8_t type, uint64_t transaction_id) {
    if (!wal_enabled) return true;
    std::lock_guard<std::mutex> guard(wal_mutex);
    std::ofstream output(wal_path, std::ios::binary | std::ios::app);
    if (!output) return false;
    uint32_t magic = WAL_MAGIC;
    uint32_t zero32 = 0;
    uint64_t zero64 = 0;
    write_value(output, magic);
    write_value(output, type);
    write_value(output, transaction_id);
    write_value(output, zero32);
    write_value(output, zero32);
    write_value(output, zero32);
    write_value(output, zero64);
    output.flush();
    if (!output.good()) return false;
    output.close();
    return sync_file(wal_path);
}

bool TransactionManager::begin_statement(const std::string& client_id,
                                        const std::string& schema_name,
                                        const std::string& table_name, Table* table,
                                        bool write, bool& owns_transaction,
                                        std::string& error) {
    owns_transaction = false;
    if (!table) {
        error = "Table was not found";
        return false;
    }
    auto transaction = find_transaction(client_id);
    if (!transaction) {
        if (!begin(client_id, true, error)) return false;
        owns_transaction = true;
        transaction = find_transaction(client_id);
    }

    std::string resource = table_key(schema_name, table_name);
    if (!acquire_lock(transaction, resource, write ? LockMode::EXCLUSIVE : LockMode::SHARED, error)) {
        return false;
    }

    if (!write) {
        transaction->statement_reads.insert(resource);
        return true;
    }

    if (transaction->before_images.find(resource) == transaction->before_images.end()) {
        // Save the table before its first change so rollback has a complete copy
        TableSnapshot snapshot;
        snapshot.schema_name = schema_name;
        snapshot.table_name = table_name;
        snapshot.columns = table->get_schema().get_columns();
        snapshot.records_json = table->records_to_json();
        snapshot.table = table;
        if (!append_snapshot(WAL_BEFORE, snapshot, transaction->id)) {
            error = "Could not force the transaction before image to the write-ahead log";
            return false;
        }
        transaction->before_images.emplace(resource, std::move(snapshot));
    }
    return true;
}

bool TransactionManager::finish_statement(const std::string& client_id, bool owns_transaction,
                                         bool success, std::string& error) {
    auto transaction = find_transaction(client_id);
    if (!transaction) return success;
    if (!success) {
        std::string rollback_error;
        rollback(client_id, rollback_error);
        if (!rollback_error.empty()) error = rollback_error;
        return false;
    }

    if (transaction->isolation == IsolationLevel::READ_COMMITTED) {
        std::vector<std::string> read_resources(transaction->statement_reads.begin(),
                                                transaction->statement_reads.end());
        transaction->statement_reads.clear();
        for (const auto& resource : read_resources) {
            auto held = transaction->held_locks.find(resource);
            if (held != transaction->held_locks.end() && held->second == LockMode::SHARED) {
                release_one(transaction->id, resource);
                transaction->held_locks.erase(held);
            }
        }
    }

    return owns_transaction ? commit(client_id, error) : true;
}

bool TransactionManager::restore_snapshot(const TableSnapshot& snapshot) {
    if (!snapshot.table) return false;
    return snapshot.table->replace_records_json(snapshot.records_json);
}

bool TransactionManager::commit(const std::string& client_id, std::string& error) {
    auto transaction = find_transaction(client_id);
    if (!transaction) {
        error = "No active transaction for this session";
        return false;
    }

    if (wal_enabled) for (const auto& entry : transaction->before_images) {
        TableSnapshot after = entry.second;
        after.records_json = after.table->records_to_json();
        // Save the finished table before writing the commit marker
        if (!append_snapshot(WAL_AFTER, after, transaction->id)) {
            error = "Could not write the transaction after image to the write-ahead log";
            rollback(client_id, error);
            return false;
        }
    }
    if (!transaction->before_images.empty() && !append_marker(WAL_COMMIT, transaction->id)) {
        error = "Could not force the commit record to the write-ahead log";
        rollback(client_id, error);
        return false;
    }

    bool pages_flushed = true;
    for (const auto& entry : transaction->before_images) {
        if (!entry.second.table->flush_storage()) pages_flushed = false;
    }
    release_all(transaction);
    {
        std::lock_guard<std::mutex> guard(state_mutex);
        sessions.erase(client_id);
    }
    if (!pages_flushed) {
        if (!wal_enabled) {
            error = "Database pages could not be flushed with WAL disabled; check the stored data";
            return false;
        }
        std::cerr << "Committed pages will be restored from the write-ahead log during recovery" << std::endl;
    }
    return true;
}

bool TransactionManager::rollback(const std::string& client_id, std::string& error) {
    auto transaction = find_transaction(client_id);
    if (!transaction) {
        error = "No active transaction for this session";
        return false;
    }

    bool restored = true;
    for (const auto& entry : transaction->before_images) {
        if (!restore_snapshot(entry.second)) restored = false;
    }
    bool logged = transaction->before_images.empty() || append_marker(WAL_ABORT, transaction->id);
    release_all(transaction);
    {
        std::lock_guard<std::mutex> guard(state_mutex);
        sessions.erase(client_id);
    }
    if (!restored) error = "Rollback could not restore every table image";
    else if (!logged) error = "Rollback completed but its log marker could not be forced";
    return restored && logged;
}

bool TransactionManager::record_table_drop(const std::string& schema_name,
                                           const std::string& table_name) {
    TableSnapshot dropped_table;
    dropped_table.schema_name = schema_name;
    dropped_table.table_name = table_name;
    return append_snapshot(WAL_DROP_TABLE, dropped_table, 0);
}

bool TransactionManager::recover(const std::string& path, DatabaseManager& database) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return true;

    input.seekg(0, std::ios::end);
    const std::streamoff log_end = input.tellg();
    input.seekg(0);
    if (log_end < 0 || !input) return false;

    // Track metadata only until commit, rollback and drop ordering is resolved.
    struct RecoveryImage : TableSnapshot {
        std::streamoff offset{};
        uint64_t length{};
    };
    struct RecoveryTransaction {
        bool committed{false};
        uint64_t first_change{std::numeric_limits<uint64_t>::max()};
        uint64_t commit_position{0};
        std::unordered_map<std::string, RecoveryImage> before;
        std::unordered_map<std::string, RecoveryImage> after;
    };
    struct RecoveryAction {
        uint64_t position;
        bool erase_table;
        std::string key;
        RecoveryImage snapshot;
    };
    std::unordered_map<uint64_t, RecoveryTransaction> transactions;
    std::vector<RecoveryAction> drop_actions;
    uint64_t log_position = 0;

    for (;;) {
        uint32_t magic = 0;
        input.read(reinterpret_cast<char*>(&magic), sizeof(magic));
        if (input.eof()) break;
        if (!input.good() || magic != WAL_MAGIC) break;

        uint8_t type = 0;
        uint64_t transaction_id = 0;
        uint32_t schema_size = 0, table_size = 0, column_count = 0;
        uint64_t json_size = 0;
        if (!read_value(input, type) || !read_value(input, transaction_id) ||
            !read_value(input, schema_size) || !read_value(input, table_size) ||
            !read_value(input, column_count) || !read_value(input, json_size)) break;
        uint64_t payload_size = static_cast<uint64_t>(schema_size) + table_size + json_size;
        if (json_size > MAX_WAL_RECORD_BYTES || payload_size > MAX_WAL_RECORD_BYTES || column_count > 10000) break;

        ++log_position;
        if (type == WAL_COMMIT) {
            RecoveryTransaction& transaction = transactions[transaction_id];
            transaction.committed = true;
            transaction.commit_position = log_position;
            continue;
        }
        if (type == WAL_ABORT) {
            transactions[transaction_id].committed = false;
            continue;
        }
        if (type != WAL_BEFORE && type != WAL_AFTER && type != WAL_DROP_TABLE) break;

        RecoveryImage snapshot;
        snapshot.schema_name.resize(schema_size);
        snapshot.table_name.resize(table_size);
        input.read(snapshot.schema_name.data(), schema_size);
        input.read(snapshot.table_name.data(), table_size);
        if (!input.good()) break;
        for (uint32_t index = 0; index < column_count; ++index) {
            uint32_t name_size = 0;
            int32_t field_type = 0;
            uint8_t primary_key = 0, nullable = 0;
            if (!read_value(input, name_size) || name_size > 1024 * 1024) break;
            std::string name(name_size, '\0');
            input.read(name.data(), name_size);
            if (!input.good() || !read_value(input, field_type) ||
                !read_value(input, primary_key) || !read_value(input, nullable)) break;
            snapshot.columns.push_back({name, static_cast<FieldType>(field_type),
                                        primary_key != 0, nullable != 0});
        }
        if (snapshot.columns.size() != column_count) break;
        // Seeking past EOF can succeed. Never replay an incomplete trailing image.
        snapshot.offset = input.tellg();
        snapshot.length = json_size;
        if (snapshot.offset < 0 || snapshot.offset > log_end ||
            json_size > static_cast<uint64_t>(log_end - snapshot.offset)) break;
        input.seekg(snapshot.offset + static_cast<std::streamoff>(json_size));
        if (!input) return false;

        const std::string key = table_key(snapshot.schema_name, snapshot.table_name);
        if (type == WAL_DROP_TABLE) {
            drop_actions.push_back({log_position, true, key, {}});
            continue;
        }
        RecoveryTransaction& transaction = transactions[transaction_id];
        transaction.first_change = std::min(transaction.first_change, log_position);
        auto& image_set = type == WAL_BEFORE ? transaction.before : transaction.after;
        image_set[key] = std::move(snapshot);
    }

    // Keep new images for committed work and old images for unfinished work
    std::vector<RecoveryAction> actions = std::move(drop_actions);
    for (auto& entry : transactions) {
        RecoveryTransaction& transaction = entry.second;
        auto& images = transaction.committed ? transaction.after : transaction.before;
        uint64_t action_position = transaction.committed
            ? transaction.commit_position : transaction.first_change;
        if (action_position == 0 || action_position == std::numeric_limits<uint64_t>::max()) continue;
        for (auto& image : images) {
            actions.push_back({action_position, false, image.first, std::move(image.second)});
        }
    }
    std::sort(actions.begin(), actions.end(), [](const RecoveryAction& left, const RecoveryAction& right) {
        return left.position < right.position;
    });

    std::unordered_map<std::string, RecoveryImage> final_images;
    for (RecoveryAction& action : actions) {
        if (action.erase_table) final_images.erase(action.key);
        else final_images[action.key] = std::move(action.snapshot);
    }

    for (auto& entry : final_images) {
        auto& snapshot = entry.second;
        if (!database.schema_exists(snapshot.schema_name)) continue;
        Catalog* catalog = database.get_catalog(snapshot.schema_name);
        if (!catalog) return false;
        input.clear();
        input.seekg(snapshot.offset);
        std::string records(static_cast<size_t>(snapshot.length), '\0');
        if (!input.read(records.data(), static_cast<std::streamsize>(snapshot.length))) return false;
        Table* table = catalog->get_table(snapshot.table_name);
        if (!table) {
            if (!catalog->create_table(snapshot.table_name, snapshot.columns)) return false;
            table = catalog->get_table(snapshot.table_name);
        }
        if (!table || !table->replace_records_json(records)) return false;
    }
    return true;
}
