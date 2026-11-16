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
};

class QueryParser {
private:
    Catalog* catalog;

    // Utility
    static std::string trim(const std::string& s);
    static std::string to_upper(const std::string& s);
    static std::vector<std::string> split_tokens(const std::string& sql);
    static std::string strip_quotes(const std::string& s);

    // Parsers
    QueryResult exec_create_table(const std::string& sql);
    QueryResult exec_drop_table(const std::string& sql);
    QueryResult exec_insert(const std::string& sql);
    QueryResult exec_select(const std::string& sql);
    QueryResult exec_update(const std::string& sql);
    QueryResult exec_delete(const std::string& sql);
    QueryResult exec_show_tables();
    QueryResult exec_describe(const std::string& sql);

    // WHERE evaluation
    bool evaluate_where(const WhereClause& wc, Field& field, FieldType type);
    WhereClause parse_where(const std::string& clause_str);

public:
    explicit QueryParser(Catalog* cat) : catalog(cat) {}

    QueryResult execute(const std::string& sql);
    std::string result_to_json(const QueryResult& res);
};
