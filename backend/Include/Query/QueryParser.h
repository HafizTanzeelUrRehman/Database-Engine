#pragma once

#include "Catalog/Catalog.h"
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>

enum class QueryType {
    CREATE_TABLE,
    DROP_TABLE,
    INSERT,
    SELECT,
    UPDATE,
    DELETE_ROW,
    SHOW_TABLES,
    DESCRIBE,
    UNKNOWN
};

struct WhereClause {
    std::string column;
    std::string op;       // "=", "!=", "<", ">", "<=", ">=", "BETWEEN"
    std::string value;
    std::string value2;   // for BETWEEN: col BETWEEN val AND val2
    bool has_where{false};
};

struct QueryResult {
    bool success{false};
    std::string message;
    std::string json_data;   // JSON result for SELECTs
    int rows_affected{0};
    int rows_scanned{-1};
    std::string query_table;
    std::string secondary_index_name;
    std::string query_access_method;
    long long elapsed_us{-1};
    bool used_primary_index{false};
    std::string index_table;
    std::string index_column;
    bool index_is_point_lookup{false};
    int index_key{0};
    int index_low{0};
    int index_high{0};
    std::string inserted_table;
    std::vector<int> inserted_index_keys;
    bool result_truncated{false};
    size_t result_limit{0};
};

class DatabaseManager;
class TransactionManager;

class QueryParser {
private:
    Catalog* catalog{nullptr};
    DatabaseManager* db_manager{nullptr};
    TransactionManager* transaction_manager{nullptr};

    bool paged = false;
    size_t page_offset = 0;

    // Utility
    static std::string trim(const std::string& s);
    static std::string to_upper(const std::string& s);
    static std::vector<std::string> split_tokens(const std::string& sql);
    static std::string strip_quotes(const std::string& s);

    // Parsers
    QueryResult exec_create_table(const std::string& sql);
    QueryResult exec_index_command(const std::string& sql);
    QueryResult exec_drop_table(const std::string& sql);
    QueryResult exec_insert(const std::string& sql);
    QueryResult exec_select(const std::string& sql);
    QueryResult exec_join(const std::string& sql, bool explain = false);
    QueryResult exec_explain(const std::string& sql);
    QueryResult exec_update(const std::string& sql);
    QueryResult exec_delete(const std::string& sql);
    QueryResult exec_show_tables();
    QueryResult exec_describe(const std::string& sql);
    QueryResult exec_show_databases();
    QueryResult exec_create_database(const std::string& sql);
    QueryResult exec_drop_database(const std::string& sql);
    QueryResult exec_use_database(const std::string& sql);

    // WHERE evaluation
    bool evaluate_where(const WhereClause& wc, Field& field, FieldType type);
    WhereClause parse_where(const std::string& clause_str);

public:
    explicit QueryParser(Catalog* cat, DatabaseManager* db_mgr = nullptr,
                         TransactionManager* transaction_mgr = nullptr)
        : catalog(cat), db_manager(db_mgr), transaction_manager(transaction_mgr) {}

    void set_result_page(size_t offset) { paged = true; page_offset = offset; }
    void set_catalog(Catalog* cat) { catalog = cat; }
    void set_database_manager(DatabaseManager* db_mgr) { db_manager = db_mgr; }
    void set_transaction_manager(TransactionManager* manager) { transaction_manager = manager; }

    QueryResult execute(const std::string& sql, const std::string& client_id = "default");
    std::string result_to_json(const QueryResult& res);
};
