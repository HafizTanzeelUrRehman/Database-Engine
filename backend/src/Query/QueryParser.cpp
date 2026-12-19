#include "Query/QueryParser.h"
#include "Catalog/DatabaseManager.h"
#include "Transaction/TransactionManager.h"
#include <iostream>
#include <regex>
#include <cctype>
#include <future>
#include <limits>
#include <thread>
#include <mutex>
#include <unordered_map>
#include <queue>

using namespace std;

namespace {
bool secondary_bounds(SecondaryIndex* index, const WhereClause& where,
                      SecondaryIndex::Key& low, bool& has_low, bool& include_low,
                      SecondaryIndex::Key& high, bool& has_high, bool& include_high) {
    if (!index || !where.has_where) return false;
    const string& op = where.op;
    if (op != "=" && op != "<" && op != "<=" && op != ">" && op != ">=" && op != "BETWEEN") return false;
    if (index->get_type() == FieldType::TYPE_BOOL && op != "=") return false;
    auto parse = [&](const string& text, SecondaryIndex::Key& key) {
        try {
            switch (index->get_type()) {
                case FieldType::TYPE_INT: {
                    size_t used = 0; int value = stoi(text, &used);
                    if (used != text.size()) return false;
                    key = value; return true;
                }
                case FieldType::TYPE_DOUBLE: {
                    size_t used = 0; double value = stod(text, &used);
                    if (used != text.size() || !isfinite(value)) return false;
                    key = value; return true;
                }
                case FieldType::TYPE_BOOL: {
                    string value = text;
                    transform(value.begin(), value.end(), value.begin(), ::toupper);
                    if (value != "TRUE" && value != "FALSE" && value != "1" && value != "0") return false;
                    key = value == "TRUE" || value == "1"; return true;
                }
                case FieldType::TYPE_STRING: key = text; return true;
            }
        } catch (const std::exception&) { return false; }
        return false;
    };
    SecondaryIndex::Key first;
    if (!parse(where.value, first)) return false;
    has_low = op == "=" || op == ">" || op == ">=" || op == "BETWEEN";
    has_high = op == "=" || op == "<" || op == "<=" || op == "BETWEEN";
    include_low = op != ">";
    include_high = op != "<";
    if (has_low) low = first;
    if (has_high) high = first;
    if (op == "BETWEEN" && !parse(where.value2, high)) return false;
    return true;
}

struct OptimizerPlan {
    bool use_primary_index{false};
    double estimated_rows{0};
};

mutex plan_cache_mutex;
unordered_map<string, OptimizerPlan> query_plan_cache;

OptimizerPlan choose_access_plan(Table* table, const WhereClause& where, int where_column_index) {
    TableStatistics stats;
    stats.row_count = static_cast<size_t>(table->get_record_count());
    OptimizerPlan plan;
    plan.estimated_rows = static_cast<double>(stats.row_count);
    int primary_key_index = table->get_schema().get_primary_key_index();
    vector<ColumnDef> columns = table->get_schema().get_columns();
    if (!where.has_where || primary_key_index < 0 ||
        primary_key_index >= static_cast<int>(columns.size()) ||
        where_column_index != primary_key_index ||
        columns[primary_key_index].type != FieldType::TYPE_INT) return plan;

    stats.columns.resize(columns.size());
    int minimum = 0, maximum = 0;
    if (table->get_index().key_bounds(minimum, maximum)) {
        auto& key = stats.columns[primary_key_index];
        key.minimum = minimum;
        key.maximum = maximum;
        key.distinct_values = stats.row_count;
        key.has_numeric_values = true;
    }

    const ColumnStatistics& key_stats = stats.columns[primary_key_index];
    string cache_key = table->get_schema().get_table_name() + "|" +
        to_string(stats.row_count) + "|" + where.column + "|" + where.op + "|" +
        where.value + "|" + where.value2 + "|" + to_string(key_stats.distinct_values) + "|" +
        to_string(key_stats.minimum) + "|" + to_string(key_stats.maximum);
    {
        lock_guard<mutex> lock(plan_cache_mutex);
        auto cached = query_plan_cache.find(cache_key);
        if (cached != query_plan_cache.end()) return cached->second;
    }

    if (where.op == "=" && key_stats.distinct_values > 0) {
        plan.estimated_rows = static_cast<double>(stats.row_count) / key_stats.distinct_values;
        plan.use_primary_index = true;
    } else if (key_stats.has_numeric_values &&
               (where.op == "BETWEEN" || where.op == "<" || where.op == "<=" ||
                where.op == ">" || where.op == ">=")) {
        double low = key_stats.minimum;
        double high = key_stats.maximum;
        double first = stod(where.value);
        if (where.op == "BETWEEN") {
            low = max(low, first);
            high = min(high, stod(where.value2));
        } else if (where.op == "<") high = min(high, first - 1);
        else if (where.op == "<=") high = min(high, first);
        else if (where.op == ">") low = max(low, first + 1);
        else if (where.op == ">=") low = max(low, first);
        double span = key_stats.maximum - key_stats.minimum + 1.0;
        plan.estimated_rows = high < low || span <= 0
            ? 0.0 : stats.row_count * min(1.0, (high - low + 1.0) / span);
        plan.use_primary_index = true;
    }
    plan.use_primary_index = plan.use_primary_index && (where.op == "=" || plan.estimated_rows <= stats.row_count * 0.6);

    {
        lock_guard<mutex> lock(plan_cache_mutex);
        if (query_plan_cache.size() >= 512) query_plan_cache.clear();
        query_plan_cache[cache_key] = plan;
    }
    return plan;
}
}

// ==================== Utilities ====================

string QueryParser::trim(const string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n;");
    return s.substr(start, end - start + 1);
}

string QueryParser::to_upper(const string& s) {
    string r = s;
    transform(r.begin(), r.end(), r.begin(), ::toupper);
    return r;
}

string QueryParser::strip_quotes(const string& s) {
    if (s.size() >= 2 && ((s.front() == '\'' && s.back() == '\'') ||
                          (s.front() == '"' && s.back() == '"'))) {
        return s.substr(1, s.size() - 2);
    }
    return s;
}

vector<string> QueryParser::split_tokens(const string& sql) {
    vector<string> tokens;
    string current;
    bool in_quote = false;
    char quote_char = 0;
    for (size_t i = 0; i < sql.size(); i++) {
        char c = sql[i];
        if (in_quote) {
            current += c;
            if (c == quote_char) {
                in_quote = false;
            }
        } else if (c == '\'' || c == '"') {
            in_quote = true;
            quote_char = c;
            current += c;
        } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else if (c == '(' || c == ')' || c == ',' || c == ';') {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            tokens.push_back(string(1, c));
        } else if (c == '>' || c == '<' || c == '!' || c == '=') {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            string op(1, c);
            if (i + 1 < sql.size() && (sql[i + 1] == '=' || (c == '<' && sql[i + 1] == '>'))) {
                op += sql[i + 1];
                i++;
            }
            tokens.push_back(op);
        } else {
            current += c;
        }
    }
    if (!current.empty()) tokens.push_back(current);
    return tokens;
}

// ==================== Main Execute ====================

QueryResult QueryParser::execute(const string& sql, const string& client_id) {
    string trimmed = trim(sql);
    if (trimmed.empty()) {
        return {false, "Empty query", "", 0};
    }

    // Remove trailing semicolons
    while (!trimmed.empty() && trimmed.back() == ';') trimmed.pop_back();
    trimmed = trim(trimmed);

    string upper = to_upper(trimmed);

    if (upper == "BEGIN" || upper == "BEGIN TRANSACTION" || upper == "START TRANSACTION") {
        if (!transaction_manager) return {false, "Transaction support is not available", "", 0};
        string error;
        bool ok = transaction_manager->begin(client_id, false, error);
        return {ok, ok ? "Transaction started" : error, "", 0};
    }
    if (upper == "COMMIT") {
        if (!transaction_manager) return {false, "Transaction support is not available", "", 0};
        string error;
        bool ok = transaction_manager->commit(client_id, error);
        return {ok, ok ? "Transaction committed" : error, "", 0};
    }
    if (upper == "ROLLBACK") {
        if (!transaction_manager) return {false, "Transaction support is not available", "", 0};
        string error;
        bool ok = transaction_manager->rollback(client_id, error);
        return {ok, ok ? "Transaction rolled back" : error, "", 0};
    }
    if (upper.rfind("SET TRANSACTION ISOLATION LEVEL ", 0) == 0) {
        if (!transaction_manager) return {false, "Transaction support is not available", "", 0};
        string level = trim(trimmed.substr(upper.find("LEVEL") + 5));
        IsolationLevel isolation;
        if (level == "READ COMMITTED" || to_upper(level) == "READ COMMITTED") {
            isolation = IsolationLevel::READ_COMMITTED;
        } else if (to_upper(level) == "REPEATABLE READ") {
            isolation = IsolationLevel::REPEATABLE_READ;
        } else if (to_upper(level) == "SERIALIZABLE") {
            isolation = IsolationLevel::SERIALIZABLE;
        } else {
            return {false, "Isolation level must be READ COMMITTED, REPEATABLE READ, or SERIALIZABLE", "", 0};
        }
        if (!transaction_manager->set_default_isolation(client_id, isolation)) {
            return {false, "Set the isolation level before starting a transaction", "", 0};
        }
        return {true, "Default transaction isolation level updated", "", 0};
    }

    bool is_write = upper.rfind("INSERT INTO", 0) == 0 || upper.rfind("INSERT  INTO", 0) == 0 ||
                    upper.rfind("UPDATE ", 0) == 0 || upper.rfind("DELETE FROM", 0) == 0 ||
                    upper.rfind("DELETE  FROM", 0) == 0;
    bool is_explain = upper.rfind("EXPLAIN ", 0) == 0;
    bool is_read = upper.rfind("SELECT", 0) == 0 || is_explain;
    string transaction_table;
    vector<string> statement_tokens = split_tokens(trimmed);
    if (is_write) {
        size_t table_index = upper.rfind("INSERT INTO", 0) == 0 || upper.rfind("INSERT  INTO", 0) == 0 ? 2 :
                             upper.rfind("DELETE FROM", 0) == 0 || upper.rfind("DELETE  FROM", 0) == 0 ? 2 : 1;
        if (statement_tokens.size() > table_index) transaction_table = statement_tokens[table_index];
    } else if (is_read) {
        for (size_t index = 0; index + 1 < statement_tokens.size(); ++index) {
            if (to_upper(statement_tokens[index]) == "FROM") {
                transaction_table = statement_tokens[index + 1];
                break;
            }
        }
    }

    bool owns_transaction = false;
    if (transaction_manager && (is_write || is_read) && !transaction_table.empty()) {
        Table* table = catalog ? catalog->get_table(transaction_table) : nullptr;
        string error;
        string schema_name = db_manager ? db_manager->get_active_schema() : "default";
        if (!transaction_manager->begin_statement(client_id, schema_name, transaction_table,
                                                  table, is_write, owns_transaction, error)) {
            if (transaction_manager->is_active(client_id)) {
                string rollback_error;
                transaction_manager->finish_statement(client_id, false, false, rollback_error);
            }
            return {false, error, "", 0};
        }
        if (is_read) {
            for (size_t i = 0; i + 1 < statement_tokens.size(); ++i) {
                if (to_upper(statement_tokens[i]) != "JOIN") continue;
                const string& joined_name = statement_tokens[i + 1];
                bool unused_owner = false;
                if (!transaction_manager->begin_statement(client_id, schema_name, joined_name,
                        catalog ? catalog->get_table(joined_name) : nullptr, false, unused_owner, error)) {
                    string rollback_error;
                    transaction_manager->finish_statement(client_id, owns_transaction, false, rollback_error);
                    return {false, rollback_error.empty() ? error : rollback_error, "", 0};
                }
            }
        }
    }

    QueryResult result;

    try {
    if (upper.rfind("CREATE INDEX", 0) == 0 || upper.rfind("DROP INDEX", 0) == 0 ||
        upper.rfind("SHOW INDEXES", 0) == 0) {
        if (transaction_manager && transaction_manager->is_active(client_id) && upper.rfind("SHOW", 0) != 0)
            result = {false, "Finish the active transaction before changing indexes.", "", 0};
        else result = exec_index_command(trimmed);
    } else if (upper.rfind("CREATE DATABASE", 0) == 0 || upper.rfind("CREATE  DATABASE", 0) == 0 ||
        upper.rfind("CREATE SCHEMA", 0) == 0 || upper.rfind("CREATE  SCHEMA", 0) == 0) {
        result = exec_create_database(trimmed);
    } else if (upper.rfind("DROP DATABASE", 0) == 0 || upper.rfind("DROP SCHEMA", 0) == 0) {
        result = exec_drop_database(trimmed);
    } else if (upper == "SHOW DATABASES" || upper == "SHOW SCHEMAS" || upper == "SHOW  DATABASES" || upper == "SHOW  SCHEMAS") {
        result = exec_show_databases();
    } else if (upper.rfind("USE ", 0) == 0) {
        result = exec_use_database(trimmed);
    } else if (upper.rfind("CREATE TABLE", 0) == 0 || upper.rfind("CREATE  TABLE", 0) == 0) {
        result = exec_create_table(trimmed);
    } else if (upper.rfind("DROP TABLE", 0) == 0) {
        result = exec_drop_table(trimmed);
    } else if (upper.rfind("INSERT INTO", 0) == 0 || upper.rfind("INSERT  INTO", 0) == 0) {
        result = exec_insert(trimmed);
    } else if (is_explain) {
        result = exec_explain(trimmed);
    } else if (upper.rfind("SELECT", 0) == 0) {
        result = exec_select(trimmed);
    } else if (upper.rfind("UPDATE", 0) == 0) {
        result = exec_update(trimmed);
    } else if (upper.rfind("DELETE FROM", 0) == 0 || upper.rfind("DELETE  FROM", 0) == 0) {
        result = exec_delete(trimmed);
    } else if (upper == "SHOW TABLES" || upper == "SHOW  TABLES") {
        result = exec_show_tables();
    } else if (upper.rfind("DESCRIBE", 0) == 0 || upper.rfind("DESC ", 0) == 0) {
        result = exec_describe(trimmed);
    } else {
        result = {false, "Unknown SQL command. Supported: BEGIN, COMMIT, ROLLBACK, SET TRANSACTION ISOLATION LEVEL, CREATE DATABASE, DROP DATABASE, SHOW DATABASES, USE, CREATE TABLE, DROP TABLE, CREATE INDEX, DROP INDEX, SHOW INDEXES, INSERT INTO, SELECT, UPDATE, DELETE FROM, SHOW TABLES, DESCRIBE", "", 0};
    }
    } catch (const std::exception& error) {
        result = {false, string("Statement failed: ") + error.what(), "", 0};
    }

    if (transaction_manager && (is_write || is_read) && !transaction_table.empty()) {
        string finish_error;
        if (!transaction_manager->finish_statement(client_id, owns_transaction, result.success,
                                                   finish_error)) {
            if (result.success || !finish_error.empty()) {
                result.success = false;
                result.message = finish_error.empty() ? "Transaction rolled back after a failed statement" : finish_error;
                result.json_data.clear();
                result.rows_affected = 0;
            }
        }
    }
    return result;
}

QueryResult QueryParser::exec_index_command(const string& sql) {
    static const regex create_pattern(R"(^CREATE\s+INDEX\s+([A-Za-z_][A-Za-z_0-9]*)\s+ON\s+([A-Za-z_][A-Za-z_0-9]*)\s*\(\s*([A-Za-z_][A-Za-z_0-9]*)\s*\)$)", regex::icase);
    static const regex drop_pattern(R"(^DROP\s+INDEX\s+([A-Za-z_][A-Za-z_0-9]*)$)", regex::icase);
    static const regex show_pattern(R"(^SHOW\s+INDEXES(?:\s+FROM\s+([A-Za-z_][A-Za-z_0-9]*))?$)", regex::icase);
    smatch match;
    string error;
    if (regex_match(sql, match, create_pattern)) {
        if (!catalog->create_index(match[1], match[2], match[3], error)) return {false, error, "", 0};
        return {true, "Index '" + match[1].str() + "' created.", "", 0};
    }
    if (regex_match(sql, match, drop_pattern)) {
        if (!catalog->drop_index(match[1], error)) return {false, error, "", 0};
        return {true, "Index '" + match[1].str() + "' dropped.", "", 0};
    }
    if (regex_match(sql, match, show_pattern)) {
        vector<string> tables = match[1].matched ? vector<string>{match[1].str()} : catalog->list_tables();
        ostringstream json;
        json << "[";
        int count = 0;
        for (const string& name : tables) {
            Table* table = catalog->get_table(name);
            if (!table) return {false, "Table '" + name + "' does not exist.", "", 0};
            auto columns = table->get_schema().get_columns();
            int pk = table->get_schema().get_primary_key_index();
            if (pk >= 0) {
                if (count++) json << ",";
                json << "{\"table\":\"" << name << "\",\"name\":\"PRIMARY\",\"column\":\""
                     << columns[pk].name << "\",\"is_primary\":true}";
            }
            for (SecondaryIndex* index : table->get_secondary_indexes()) {
                if (count++) json << ",";
                json << "{\"table\":\"" << name << "\",\"name\":\"" << index->get_name()
                     << "\",\"column\":\"" << index->get_column() << "\",\"is_primary\":false}";
            }
        }
        json << "]";
        return {true, to_string(count) + " index(es) found.", json.str(), count};
    }
    return {false, "Expected CREATE INDEX name ON table (column), DROP INDEX name, or SHOW INDEXES [FROM table].", "", 0};
}

// ==================== CREATE TABLE ====================
// CREATE TABLE employees (id INT PRIMARY KEY, name STRING, salary DOUBLE, active BOOL)

QueryResult QueryParser::exec_create_table(const string& sql) {
    // Find table name between CREATE TABLE and (
    size_t table_start = to_upper(sql).find("TABLE") + 5;
    string rest = trim(sql.substr(table_start));

    size_t paren_pos = rest.find('(');
    if (paren_pos == string::npos) {
        return {false, "Syntax error: Expected '(' after table name", "", 0};
    }

    string table_name = trim(rest.substr(0, paren_pos));
    if (table_name.empty()) {
        return {false, "Syntax error: Missing table name", "", 0};
    }

    size_t paren_end = rest.rfind(')');
    if (paren_end == string::npos || paren_end <= paren_pos) {
        return {false, "Syntax error: Missing closing ')'", "", 0};
    }

    string col_defs_str = rest.substr(paren_pos + 1, paren_end - paren_pos - 1);

    // Split column definitions by comma (but respect nested parens)
    vector<string> col_defs;
    string current;
    int depth = 0;
    for (char c : col_defs_str) {
        if (c == '(') depth++;
        else if (c == ')') depth--;
        else if (c == ',' && depth == 0) {
            col_defs.push_back(trim(current));
            current.clear();
            continue;
        }
        current += c;
    }
    if (!current.empty()) col_defs.push_back(trim(current));

    vector<ColumnDef> columns;
    vector<ForeignKeyDef> foreign_keys;
    for (auto& def : col_defs) {
        vector<string> parts = split_tokens(def);
        for (const string& part : parts) {
            if (to_upper(part) == "ON")
                return {false, "Only RESTRICT behavior is supported for foreign keys; ON DELETE/UPDATE actions are not supported yet.", "", 0};
        }
        size_t constraint_offset = 0;
        if (parts.size() >= 2 && to_upper(parts[0]) == "CONSTRAINT") constraint_offset = 2;
        if (parts.size() > constraint_offset && to_upper(parts[constraint_offset]) == "FOREIGN") {
            size_t i = constraint_offset + 1;
            if (i >= parts.size() || to_upper(parts[i++]) != "KEY" || i >= parts.size() || parts[i++] != "(" ||
                i >= parts.size()) return {false, "Invalid FOREIGN KEY constraint syntax.", "", 0};
            string local_col = parts[i++];
            if (i >= parts.size() || parts[i++] != ")" || i >= parts.size() || to_upper(parts[i++]) != "REFERENCES" ||
                i >= parts.size()) return {false, "Expected REFERENCES table(column) in FOREIGN KEY constraint.", "", 0};
            string ref_table = parts[i++];
            if (i >= parts.size() || parts[i++] != "(" || i >= parts.size())
                return {false, "Expected referenced column in FOREIGN KEY constraint.", "", 0};
            string ref_column = parts[i++];
            if (i >= parts.size() || parts[i] != ")")
                return {false, "Expected ')' after referenced column.", "", 0};
            foreign_keys.push_back({local_col, ref_table, ref_column});
            continue;
        }
        if (parts.size() < 2) {
            return {false, "Syntax error in column definition: '" + def + "'", "", 0};
        }

        string col_name = parts[0];
        string type_str = to_upper(parts[1]);

        FieldType ftype;
        if (type_str == "INT" || type_str == "INTEGER") ftype = FieldType::TYPE_INT;
        else if (type_str == "STRING" || type_str == "VARCHAR" || type_str == "TEXT") ftype = FieldType::TYPE_STRING;
        else if (type_str == "DOUBLE" || type_str == "FLOAT" || type_str == "REAL") ftype = FieldType::TYPE_DOUBLE;
        else if (type_str == "BOOL" || type_str == "BOOLEAN") ftype = FieldType::TYPE_BOOL;
        else {
            return {false, "Unknown type '" + type_str + "' for column '" + col_name + "'. Supported: INT, STRING, DOUBLE, BOOL", "", 0};
        }

        bool is_pk = false;
        bool is_nullable = true;
        string inline_ref_table, inline_ref_column;
        // Check remaining parts for PRIMARY KEY, NOT NULL
        for (size_t i = 2; i < parts.size(); i++) {
            string up = to_upper(parts[i]);
            if (up == "PRIMARY") {
                if (i + 1 < parts.size() && to_upper(parts[i + 1]) == "KEY") {
                    is_pk = true;
                    is_nullable = false;
                    i++;
                }
            } else if (up == "NOT") {
                if (i + 1 < parts.size() && to_upper(parts[i + 1]) == "NULL") {
                    is_nullable = false;
                    i++;
                }
            } else if (up == "REFERENCES" && i + 4 < parts.size() && parts[i + 2] == "(" && parts[i + 4] == ")") {
                inline_ref_table = parts[i + 1];
                inline_ref_column = parts[i + 3];
                i += 4;
            }
        }

        columns.push_back({col_name, ftype, is_pk, is_nullable});
        if (!inline_ref_table.empty()) foreign_keys.push_back({col_name, inline_ref_table, inline_ref_column});
    }

    if (columns.empty()) {
        return {false, "No columns defined for table '" + table_name + "'", "", 0};
    }

    // Ensure at least one PK
    bool has_pk = false;
    for (auto& c : columns) {
        if (c.is_primary_key) { has_pk = true; break; }
    }
    if (!has_pk) {
        return {false, "Table must have at least one PRIMARY KEY column (INT type)", "", 0};
    }

    for (const ForeignKeyDef& fk : foreign_keys) {
        auto local = find_if(columns.begin(), columns.end(), [&](const ColumnDef& col) { return to_upper(col.name) == to_upper(fk.column_name); });
        Table* parent = catalog->get_table(fk.referenced_table);
        if (local == columns.end()) return {false, "Foreign key column '" + fk.column_name + "' does not exist.", "", 0};
        ColumnDef target;
        if (to_upper(fk.referenced_table) == to_upper(table_name)) {
            auto local_target = find_if(columns.begin(), columns.end(), [&](const ColumnDef& col) { return to_upper(col.name) == to_upper(fk.referenced_column); });
            if (local_target == columns.end()) return {false, "Referenced column '" + fk.referenced_column + "' does not exist in '" + table_name + "'.", "", 0};
            target = *local_target;
        } else {
            if (!parent) return {false, "Referenced table '" + fk.referenced_table + "' does not exist.", "", 0};
            int target_idx = parent->get_schema().get_column_index(fk.referenced_column);
            if (target_idx < 0) return {false, "Referenced column '" + fk.referenced_column + "' does not exist in '" + fk.referenced_table + "'.", "", 0};
            target = parent->get_schema().get_column(target_idx);
        }
        if (!target.is_primary_key) return {false, "Foreign keys must reference a PRIMARY KEY column.", "", 0};
        if (target.type != FieldType::TYPE_INT) return {false, "Foreign keys currently support INT primary keys only.", "", 0};
        if (local->type != target.type) return {false, "Foreign key column and referenced primary key must have the same type.", "", 0};
    }

    if (catalog->create_table(table_name, columns, foreign_keys)) {
        return {true, "Table '" + table_name + "' created successfully with " + to_string(columns.size()) + " columns.", "", 0};
    }
    return {false, "Failed to create table '" + table_name + "'. It may already exist.", "", 0};
}

// ==================== DROP TABLE ====================

QueryResult QueryParser::exec_drop_table(const string& sql) {
    string rest = trim(sql.substr(to_upper(sql).find("TABLE") + 5));
    // handle IF EXISTS
    string upper_rest = to_upper(rest);
    if (upper_rest.rfind("IF EXISTS", 0) == 0) {
        rest = trim(rest.substr(9));
    }
    string table_name = trim(rest);
    if (table_name.empty()) {
        return {false, "Syntax error: Missing table name after DROP TABLE", "", 0};
    }
    if (!catalog->get_table(table_name)) {
        return {false, "Table '" + table_name + "' not found.", "", 0};
    }
    for (const string& candidate_name : catalog->list_tables()) {
        if (to_upper(candidate_name) == to_upper(table_name)) continue;
        Table* candidate = catalog->get_table(candidate_name);
        if (!candidate) continue;
        for (const ForeignKeyDef& fk : candidate->get_schema().get_foreign_keys()) {
            if (to_upper(fk.referenced_table) == to_upper(table_name)) {
                return {false, "Cannot drop table '" + table_name + "': table '" + candidate_name + "' has a foreign key that references it.", "", 0};
            }
        }
    }
    if (transaction_manager && db_manager &&
        !transaction_manager->record_table_drop(db_manager->get_active_schema(), table_name)) {
        return {false, "Could not record the table drop in the write ahead log", "", 0};
    }
    if (catalog->drop_table(table_name)) {
        return {true, "Table '" + table_name + "' dropped successfully.", "", 0};
    }
    return {false, "Table '" + table_name + "' not found.", "", 0};
}

// ==================== SHOW TABLES ====================

QueryResult QueryParser::exec_show_tables() {
    auto names = catalog->list_tables();
    ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < names.size(); i++) {
        if (i > 0) oss << ",";
        oss << "{\"table_name\":\"" << names[i] << "\"}";
    }
    oss << "]";
    return {true, to_string(names.size()) + " table(s) found.", oss.str(), (int)names.size()};
}

// ==================== DESCRIBE ====================

QueryResult QueryParser::exec_describe(const string& sql) {
    vector<string> tokens = split_tokens(sql);
    if (tokens.size() < 2) {
        return {false, "Syntax error: DESCRIBE <table_name>", "", 0};
    }
    string table_name = tokens[1];
    Table* tbl = catalog->get_table(table_name);
    if (!tbl) {
        return {false, "Table '" + table_name + "' not found.", "", 0};
    }
    string json = tbl->schema_to_json();
    return {true, "Schema for table '" + table_name + "'", json, 0};
}

// ==================== INSERT INTO ====================
// INSERT INTO employees (id, name, salary) VALUES (1, 'Alice', 75000.50)
// INSERT INTO employees VALUES (1, 'Alice', 75000.50, true)

QueryResult QueryParser::exec_insert(const string& sql) {
    string upper = to_upper(sql);
    size_t into_pos = upper.find("INTO");
    if (into_pos == string::npos) return {false, "Syntax error: Expected INSERT INTO", "", 0};

    string rest = trim(sql.substr(into_pos + 4));

    // Find table name
    string table_name;
    size_t i = 0;
    while (i < rest.size() && rest[i] != ' ' && rest[i] != '(' && rest[i] != '\t') {
        table_name += rest[i++];
    }

    Table* tbl = catalog->get_table(table_name);
    if (!tbl) return {false, "Table '" + table_name + "' not found.", "", 0};

    rest = trim(rest.substr(i));

    // Check for explicit column list
    vector<string> specified_cols;
    if (!rest.empty() && rest[0] == '(') {
        size_t close = rest.find(')');
        if (close == string::npos) return {false, "Syntax error: Unclosed '(' in column list", "", 0};
        string col_list = rest.substr(1, close - 1);
        // Split by comma
        stringstream ss(col_list);
        string tok;
        while (getline(ss, tok, ',')) {
            specified_cols.push_back(trim(tok));
        }
        rest = trim(rest.substr(close + 1));
    }

    // Expect VALUES
    string upper_rest = to_upper(rest);
    if (upper_rest.rfind("VALUES", 0) != 0) {
        return {false, "Syntax error: Expected VALUES keyword", "", 0};
    }
    rest = trim(rest.substr(6));

    // Parse value list(s): (v1, v2, v3) or (v1, v2), (v3, v4)
    int total_inserted = 0;
    vector<int> inserted_index_keys;
    vector<vector<Field>> pending_rows;
    int primary_key_index = tbl->get_schema().get_primary_key_index();
    size_t pos = 0;
    while (pos < rest.size()) {
        size_t open = rest.find('(', pos);
        if (open == string::npos) break;
        // Find matching close, respecting quotes
        size_t close = string::npos;
        bool in_q = false;
        char qc = 0;
        for (size_t j = open + 1; j < rest.size(); j++) {
            if (in_q) {
                if (rest[j] == qc) in_q = false;
            } else if (rest[j] == '\'' || rest[j] == '"') {
                in_q = true;
                qc = rest[j];
            } else if (rest[j] == ')') {
                close = j;
                break;
            }
        }
        if (close == string::npos) break;

        string val_str = rest.substr(open + 1, close - open - 1);
        pos = close + 1;

        // Parse values by comma, respecting quotes
        vector<string> values;
        string cur;
        in_q = false;
        qc = 0;
        for (char c : val_str) {
            if (in_q) {
                cur += c;
                if (c == qc) in_q = false;
            } else if (c == '\'' || c == '"') {
                in_q = true;
                qc = c;
                cur += c;
            } else if (c == ',') {
                values.push_back(trim(cur));
                cur.clear();
            } else {
                cur += c;
            }
        }
        if (!cur.empty()) values.push_back(trim(cur));

        vector<ColumnDef> cols = tbl->get_schema().get_columns();

        // Map values to columns
        vector<Field> fields;
        if (!specified_cols.empty()) {
            // Build fields in schema order, filling unspecified with NULL
            for (auto& col : cols) {
                int idx = -1;
                for (size_t k = 0; k < specified_cols.size(); k++) {
                    if (to_upper(specified_cols[k]) == to_upper(col.name)) {
                        idx = (int)k;
                        break;
                    }
                }
                if (idx >= 0 && idx < (int)values.size()) {
                    string v = strip_quotes(values[idx]);
                    string uv = to_upper(v);
                    if (uv == "NULL") {
                        fields.emplace_back(col.type);
                    } else if (col.type == FieldType::TYPE_INT) {
                        fields.emplace_back(FieldType::TYPE_INT, stoi(v));
                    } else if (col.type == FieldType::TYPE_DOUBLE) {
                        fields.emplace_back(FieldType::TYPE_DOUBLE, stod(v));
                    } else if (col.type == FieldType::TYPE_BOOL) {
                        fields.emplace_back(FieldType::TYPE_BOOL, (uv == "TRUE" || uv == "1"));
                    } else {
                        fields.emplace_back(FieldType::TYPE_STRING, v.c_str());
                    }
                } else {
                    fields.emplace_back(col.type); // NULL
                }
            }
        } else {
            // Values in schema order
            if (values.size() != cols.size()) {
                return {false, "Column count mismatch: expected " + to_string(cols.size()) + " values but got " + to_string(values.size()), "", total_inserted};
            }
            for (size_t k = 0; k < cols.size(); k++) {
                string v = strip_quotes(values[k]);
                string uv = to_upper(v);
                if (uv == "NULL") {
                    fields.emplace_back(cols[k].type);
                } else if (cols[k].type == FieldType::TYPE_INT) {
                    fields.emplace_back(FieldType::TYPE_INT, stoi(v));
                } else if (cols[k].type == FieldType::TYPE_DOUBLE) {
                    fields.emplace_back(FieldType::TYPE_DOUBLE, stod(v));
                } else if (cols[k].type == FieldType::TYPE_BOOL) {
                    fields.emplace_back(FieldType::TYPE_BOOL, (uv == "TRUE" || uv == "1"));
                } else {
                    fields.emplace_back(FieldType::TYPE_STRING, v.c_str());
                }
            }
        }

        pending_rows.push_back(std::move(fields));
    }

    for (vector<Field>& fields : pending_rows) {
        string fk_error;
        if (!catalog->validate_record(table_name, fields, fk_error)) return {false, fk_error, "", 0};
    }
    for (vector<Field>& fields : pending_rows) {
        int inserted_key = 0;
        bool has_indexed_key = primary_key_index >= 0 &&
                               primary_key_index < static_cast<int>(fields.size()) &&
                               fields[primary_key_index].get_field_type() == FieldType::TYPE_INT &&
                               !fields[primary_key_index].get_is_null();
        if (has_indexed_key) inserted_key = fields[primary_key_index].get_value_int();
        string insert_error;
        if (catalog->insert_record(table_name, fields, insert_error)) {
            total_inserted++;
            if (has_indexed_key) inserted_index_keys.push_back(inserted_key);
        }
    }

    if (total_inserted > 0) {
        QueryResult result{true, to_string(total_inserted) + " row(s) inserted into '" + table_name + "'.", "", total_inserted};
        if (!inserted_index_keys.empty()) {
            result.inserted_table = table_name;
            result.inserted_index_keys = std::move(inserted_index_keys);
        }
        return result;
    }
    return {false, "Insert failed. Check data types or duplicate primary key.", "", 0};
}

// ==================== WHERE Parsing ====================

WhereClause QueryParser::parse_where(const string& clause_str) {
    WhereClause wc;
    wc.has_where = true;

    string s = trim(clause_str);
    vector<string> tokens = split_tokens(s);

    if (tokens.size() < 3) {
        wc.has_where = false;
        return wc;
    }

    wc.column = tokens[0];

    string op_upper = to_upper(tokens[1]);
    if (op_upper == "BETWEEN") {
        wc.op = "BETWEEN";
        wc.value = strip_quotes(tokens[2]);
        // find AND
        for (size_t i = 3; i < tokens.size(); i++) {
            if (to_upper(tokens[i]) == "AND" && i + 1 < tokens.size()) {
                wc.value2 = strip_quotes(tokens[i + 1]);
                break;
            }
        }
    } else {
        wc.op = tokens[1]; // =, !=, <, >, <=, >=
        wc.value = strip_quotes(tokens[2]);
    }

    return wc;
}

bool QueryParser::evaluate_where(const WhereClause& wc, Field& field, FieldType type) {
    if (!wc.has_where) return true;
    if (field.get_is_null()) return false;

    if (type == FieldType::TYPE_INT) {
        int fval = field.get_value_int();
        int cval = stoi(wc.value);
        if (wc.op == "=") return fval == cval;
        if (wc.op == "!=" || wc.op == "<>") return fval != cval;
        if (wc.op == "<") return fval < cval;
        if (wc.op == ">") return fval > cval;
        if (wc.op == "<=") return fval <= cval;
        if (wc.op == ">=") return fval >= cval;
        if (wc.op == "BETWEEN") {
            int lo = stoi(wc.value);
            int hi = stoi(wc.value2);
            return fval >= lo && fval <= hi;
        }
    } else if (type == FieldType::TYPE_DOUBLE) {
        double fval = field.get_value_double();
        double cval = stod(wc.value);
        if (wc.op == "=") return fval == cval;
        if (wc.op == "!=" || wc.op == "<>") return fval != cval;
        if (wc.op == "<") return fval < cval;
        if (wc.op == ">") return fval > cval;
        if (wc.op == "<=") return fval <= cval;
        if (wc.op == ">=") return fval >= cval;
        if (wc.op == "BETWEEN") {
            return fval >= stod(wc.value) && fval <= stod(wc.value2);
        }
    } else if (type == FieldType::TYPE_STRING) {
        string fval = field.get_value_string();
        string cval = wc.value;
        if (wc.op == "=") return fval == cval;
        if (wc.op == "!=" || wc.op == "<>") return fval != cval;
        if (wc.op == "<") return fval < cval;
        if (wc.op == ">") return fval > cval;
        if (wc.op == "<=") return fval <= cval;
        if (wc.op == ">=") return fval >= cval;
        if (wc.op == "BETWEEN") return fval >= cval && fval <= wc.value2;
    } else if (type == FieldType::TYPE_BOOL) {
        bool fval = field.get_value_bool();
        string uv = to_upper(wc.value);
        bool cval = (uv == "TRUE" || uv == "1");
        if (wc.op == "=") return fval == cval;
        if (wc.op == "!=" || wc.op == "<>") return fval != cval;
    }

    return false;
}

QueryResult QueryParser::exec_explain(const string& sql) {
    string query = trim(sql.substr(7));
    if (to_upper(query).rfind("SELECT", 0) != 0) {
        return {false, "EXPLAIN currently supports SELECT statements", "", 0};
    }
    for (const string& token : split_tokens(query))
        if (to_upper(token) == "JOIN") return exec_join(query, true);

    string upper = to_upper(query);
    size_t from_pos = upper.find(" FROM ");
    if (from_pos == string::npos) {
        return {false, "Syntax error: Expected FROM clause", "", 0};
    }

    string after_from = trim(query.substr(from_pos + 6));
    size_t table_end = after_from.find_first_of(" \t\r\n");
    string table_name = table_end == string::npos ? after_from : after_from.substr(0, table_end);
    Table* table = catalog ? catalog->get_table(table_name) : nullptr;
    if (!table) return {false, "Table '" + table_name + "' not found", "", 0};

    WhereClause where;
    string upper_after = to_upper(after_from);
    size_t where_pos = upper_after.find("WHERE ");
    if (where_pos != string::npos) {
        string condition = trim(after_from.substr(where_pos + 6));
        size_t bound = to_upper(condition).find(" ORDER ");
        size_t limit = to_upper(condition).find(" LIMIT ");
        if (limit != string::npos && (bound == string::npos || limit < bound)) bound = limit;
        if (bound != string::npos) condition = trim(condition.substr(0, bound));
        where = parse_where(condition);
    }

    vector<ColumnDef> columns = table->get_schema().get_columns();
    int where_column_index = -1;
    for (size_t index = 0; index < columns.size(); ++index) {
        if (to_upper(columns[index].name) == to_upper(where.column)) {
            where_column_index = static_cast<int>(index);
            break;
        }
    }
    OptimizerPlan plan = choose_access_plan(table, where, where_column_index);
    size_t table_rows = static_cast<size_t>(table->get_record_count());

    SecondaryIndex::Key low, high;
    bool has_low = false, has_high = false, include_low = true, include_high = true;
    SecondaryIndex* secondary = table->index_for_column(where_column_index);
    bool use_secondary = secondary_bounds(secondary, where, low, has_low, include_low, high, has_high, include_high);
    string access = use_secondary ? "secondary B+ tree scan (" + secondary->get_name() + ")" :
                    plan.use_primary_index ? "B+ tree range scan" : "table scan";
    ostringstream json;
    json << "[{\"plan\":\"" << access << "\",\"table\":\"" << table_name
         << "\",\"estimated_rows\":" << static_cast<size_t>(plan.estimated_rows)
         << ",\"table_rows\":" << table_rows
         << ",\"cost_model\":\"estimated rows visited\"}]";
    return {true, access + " on " + table_name, json.str(), 0};
}

// ==================== SELECT ====================
// SELECT * FROM employees
// SELECT * FROM employees WHERE salary > 50000
// SELECT name, salary FROM employees WHERE id = 5
// SELECT * FROM employees WHERE id BETWEEN 10 AND 50
// SELECT COUNT(*) FROM employees
// SELECT * FROM employees ORDER BY salary
// SELECT * FROM employees LIMIT 10

QueryResult QueryParser::exec_select(const string& sql) {
    for (const string& token : split_tokens(sql))
        if (to_upper(token) == "JOIN") return exec_join(sql);
    string upper = to_upper(sql);

    // Check for COUNT(*)
    bool is_count = (upper.find("COUNT(*)") != string::npos || upper.find("COUNT( * )") != string::npos);

    // Find FROM
    size_t from_pos = upper.find(" FROM ");
    if (from_pos == string::npos) {
        return {false, "Syntax error: Expected FROM clause", "", 0};
    }

    // Extract selected columns
    string select_part = trim(sql.substr(6, from_pos - 6));
    bool select_all = (trim(select_part) == "*" || is_count);
    vector<string> select_cols;
    if (!select_all && !is_count) {
        stringstream ss(select_part);
        string tok;
        while (getline(ss, tok, ',')) {
            select_cols.push_back(trim(tok));
        }
    }

    // Extract table name
    string after_from = trim(sql.substr(from_pos + 6));
    string table_name;
    size_t sp = after_from.find_first_of(" \t\r\n");
    if (sp == string::npos) {
        table_name = after_from;
        after_from = "";
    } else {
        table_name = after_from.substr(0, sp);
        after_from = trim(after_from.substr(sp));
    }

    Table* tbl = catalog->get_table(table_name);
    if (!tbl) {
        return {false, "Table '" + table_name + "' not found.", "", 0};
    }

    // Parse WHERE
    WhereClause wc;
    string remaining_after_where;
    string upper_after = to_upper(after_from);
    size_t where_pos = upper_after.find("WHERE ");
    if (where_pos != string::npos) {
        string where_str = after_from.substr(where_pos + 6);
        // Find ORDER BY or LIMIT to bound the WHERE clause
        string upper_where = to_upper(where_str);
        size_t bound = string::npos;
        size_t ob_pos = upper_where.find(" ORDER ");
        size_t lim_pos = upper_where.find(" LIMIT ");
        size_t off_pos = upper_where.find(" OFFSET ");
        if (ob_pos != string::npos) bound = ob_pos;
        if (lim_pos != string::npos && (bound == string::npos || lim_pos < bound)) bound = lim_pos;
        if (off_pos != string::npos && (bound == string::npos || off_pos < bound)) bound = off_pos;

        if (bound != string::npos) {
            remaining_after_where = trim(where_str.substr(bound));
            where_str = where_str.substr(0, bound);
        }
        wc = parse_where(trim(where_str));
    } else {
        remaining_after_where = after_from;
    }

    // Parse ORDER BY
    string order_col;
    bool order_desc = false;
    string upper_rem = to_upper(remaining_after_where);
    size_t order_pos = upper_rem.find("ORDER BY");
    if (order_pos != string::npos) {
        string order_str = trim(remaining_after_where.substr(order_pos + 8));
        // Find LIMIT to bound
        string upper_order = to_upper(order_str);
        size_t lim_pos2 = upper_order.find("LIMIT ");
        if (lim_pos2 != string::npos) {
            remaining_after_where = trim(order_str.substr(lim_pos2));
            order_str = trim(order_str.substr(0, lim_pos2));
        } else {
            remaining_after_where = "";
        }
        vector<string> order_tokens = split_tokens(order_str);
        if (!order_tokens.empty()) {
            order_col = order_tokens[0];
            if (order_tokens.size() > 1 && to_upper(order_tokens[1]) == "DESC") {
                order_desc = true;
            }
        }
    }

    // Parse LIMIT
    int limit = -1;
    size_t lim_pos3 = to_upper(remaining_after_where).find("LIMIT ");
    if (lim_pos3 != string::npos) {
        string lim_str = trim(remaining_after_where.substr(lim_pos3 + 6));
        size_t end = lim_str.find_first_of(" \t\r\n");
        if (end != string::npos) lim_str = lim_str.substr(0, end);
        if (lim_str.empty() || lim_str.find_first_not_of("0123456789") != string::npos)
            return {false, "LIMIT must be a nonnegative integer.", "", 0};
        try { limit = static_cast<int>(min<unsigned long long>(stoull(lim_str), numeric_limits<int>::max())); }
        catch (...) { return {false, "LIMIT is too large.", "", 0}; }
    }
    size_t offset = 0;
    size_t offset_pos = to_upper(remaining_after_where).find("OFFSET ");
    if (offset_pos != string::npos) {
        string value = trim(remaining_after_where.substr(offset_pos + 7));
        if (value.empty() || value.find_first_not_of("0123456789") != string::npos)
            return {false, "OFFSET must be a nonnegative integer.", "", 0};
        try { offset = stoull(value); }
        catch (...) { return {false, "OFFSET must be a nonnegative integer.", "", 0}; }
    }

    // Execute: scan all records and filter
    vector<ColumnDef> cols = tbl->get_schema().get_columns();

    // Find WHERE column index
    int wc_col_idx = -1;
    FieldType wc_col_type = FieldType::TYPE_INT;
    if (wc.has_where) {
        for (size_t ci = 0; ci < cols.size(); ci++) {
            if (to_upper(cols[ci].name) == to_upper(wc.column)) {
                wc_col_idx = (int)ci;
                wc_col_type = cols[ci].type;
                break;
            }
        }
        if (wc_col_idx == -1) {
            return {false, "Column '" + wc.column + "' not found in table '" + table_name + "'", "", 0};
        }
    }

    int primary_key_index = tbl->get_schema().get_primary_key_index();
    OptimizerPlan plan = choose_access_plan(tbl, wc, wc_col_idx);
    bool use_primary_index = plan.use_primary_index;
    SecondaryIndex* secondary = tbl->index_for_column(wc_col_idx);
    SecondaryIndex::Key secondary_low, secondary_high;
    bool has_low = false, has_high = false, include_low = true, include_high = true;
    bool use_secondary = secondary_bounds(secondary, wc, secondary_low, has_low, include_low,
                                          secondary_high, has_high, include_high);
    int low_key = numeric_limits<int>::min();
    int high_key = numeric_limits<int>::max();
    if (use_primary_index && wc.op == "=") {
        low_key = stoi(wc.value);
        high_key = low_key;
    } else if (use_primary_index && primary_key_index >= 0) {
        tbl->get_index().key_bounds(low_key, high_key);
        int first = stoi(wc.value);
        if (wc.op == "BETWEEN") {
            low_key = max(low_key, first);
            high_key = min(high_key, stoi(wc.value2));
        } else if (wc.op == "<") {
            if (first == numeric_limits<int>::min()) high_key = first;
            else high_key = min(high_key, first - 1);
        } else if (wc.op == "<=") high_key = min(high_key, first);
        else if (wc.op == ">") {
            if (first == numeric_limits<int>::max()) low_key = first;
            else low_key = max(low_key, first + 1);
        } else if (wc.op == ">=") low_key = max(low_key, first);
    }

    auto attach_index_metadata = [&](QueryResult result) {
        result.query_table = table_name;
        if (use_secondary) result.secondary_index_name = secondary->get_name();
        if (use_primary_index && primary_key_index >= 0 && primary_key_index < static_cast<int>(cols.size())) {
            result.used_primary_index = true;
            result.index_table = table_name;
            result.index_column = cols[primary_key_index].name;
            result.index_is_point_lookup = wc.op == "=";
            result.index_key = low_key;
            result.index_low = low_key;
            result.index_high = high_key;
        }
        return result;
    };

    // Stream candidates from pages or indexes. Keep only the requested result window.
    constexpr size_t default_limit = 200;
    constexpr size_t max_result_limit = 5000;
    const size_t already = paged && !is_count ? page_offset : 0;
    if (already > numeric_limits<size_t>::max() - offset)
        return {false, "Invalid result offset.", "", 0};
    offset += already;
    const size_t remaining = limit < 0 ? numeric_limits<size_t>::max()
        : static_cast<size_t>(limit) - min(already, static_cast<size_t>(limit));
    const size_t take = min(remaining, paged || limit < 0 ? default_limit : max_result_limit);
    const bool preview = remaining > take;
    int order_idx = -1;
    if (!order_col.empty()) {
        for (size_t i = 0; i < cols.size(); ++i)
            if (to_upper(cols[i].name) == to_upper(order_col)) order_idx = static_cast<int>(i);
        if (order_idx < 0) return {false, "Order column '" + order_col + "' not found.", "", 0};
    }
    const bool primary_order = !is_count && order_idx >= 0 && order_idx == primary_key_index;
    if (primary_order) use_secondary = false;
    const bool needs_sort = !is_count && order_idx >= 0 && !primary_order;
    if (needs_sort && offset > 10000)
        return {false, "Large offsets with non-primary ORDER BY are unsupported; narrow the query.", "", 0};

    auto comes_before = [&](const Tuple& left, const Tuple& right) {
        Field a = const_cast<Tuple&>(left).get_field(order_idx);
        Field b = const_cast<Tuple&>(right).get_field(order_idx);
        if (a.get_is_null() != b.get_is_null())
            return order_desc ? !a.get_is_null() : a.get_is_null();
        if (a.get_is_null()) return false;
        int cmp = 0;
        switch (cols[order_idx].type) {
            case FieldType::TYPE_INT: cmp = (a.get_value_int() > b.get_value_int()) - (a.get_value_int() < b.get_value_int()); break;
            case FieldType::TYPE_DOUBLE: cmp = (a.get_value_double() > b.get_value_double()) - (a.get_value_double() < b.get_value_double()); break;
            case FieldType::TYPE_BOOL: cmp = (a.get_value_bool() > b.get_value_bool()) - (a.get_value_bool() < b.get_value_bool()); break;
            case FieldType::TYPE_STRING: cmp = a.get_value_string().compare(b.get_value_string()); break;
        }
        if (!cmp && primary_key_index >= 0)
            return const_cast<Tuple&>(left).get_field(primary_key_index).get_value_int() <
                   const_cast<Tuple&>(right).get_field(primary_key_index).get_value_int();
        return order_desc ? cmp > 0 : cmp < 0;
    };
    priority_queue<Tuple, vector<Tuple>, decltype(comes_before)> best(comes_before);
    vector<Tuple> filtered;
    size_t matched = 0;
    int rows_scanned = 0;
    bool truncated = false;
    size_t skip = offset;
    const size_t window = needs_sort ? offset + take + (preview ? 1 : 0) : 0;
    auto consume = [&](Tuple& tuple) {
        if (rows_scanned < numeric_limits<int>::max()) ++rows_scanned;
        if (wc.has_where) {
            Field field = tuple.get_field(wc_col_idx);
            if (!evaluate_where(wc, field, wc_col_type)) return true;
        }
        ++matched;
        if (is_count) return true;
        if (needs_sort) {
            if (window && best.size() < window) best.push(tuple);
            else if (window && comes_before(tuple, best.top())) { best.pop(); best.push(tuple); }
            return true;
        }
        if (skip) { --skip; return true; }
        if (filtered.size() < take) {
            filtered.push_back(tuple);
            return preview || filtered.size() < take;
        }
        truncated = true;
        return false;
    };
    if (is_count && !wc.has_where) {
        matched = static_cast<size_t>(max(0, tbl->get_record_count()));
    } else if (!is_count && take == 0) {
        // LIMIT 0 requires no scan.
    } else if (primary_order && !wc.has_where) {
        skip = 0;
        tbl->visit_primary_range(numeric_limits<int>::min(), numeric_limits<int>::max(),
                                 consume, order_desc, offset);
    } else if (!wc.has_where && !needs_sort && !primary_order && !is_count) {
        skip = 0;
        tbl->visit_records(consume, offset);
    } else if (use_secondary) {
        secondary->visit_lookup(has_low ? &secondary_low : nullptr, include_low,
                                has_high ? &secondary_high : nullptr, include_high, [&](int key) {
            Tuple tuple({});
            return !tbl->search_by_key(key, tuple) || consume(tuple);
        });
    } else if (use_primary_index && wc.op == "=") {
        Tuple tuple({});
        if (tbl->search_by_key(low_key, tuple)) consume(tuple);
    } else if (use_primary_index) {
        tbl->visit_primary_range(low_key, high_key, consume, primary_order && order_desc);
    } else if (primary_order) {
        tbl->visit_primary_range(numeric_limits<int>::min(), numeric_limits<int>::max(), consume, order_desc);
    } else {
        tbl->visit_records(consume);
    }
    if (is_count) {
        ostringstream json;
        if (limit == 0 || offset) json << "[]";
        else json << "[{\"COUNT(*)\":" << matched << "}]";
        return attach_index_metadata({true, "COUNT = " + to_string(matched), json.str(),
                                      static_cast<int>(min<size_t>(matched, numeric_limits<int>::max())), rows_scanned});
    }
    if (needs_sort) {
        truncated = preview && matched > offset && matched - offset > take;
        vector<Tuple> ordered;
        ordered.reserve(best.size());
        while (!best.empty()) { ordered.push_back(best.top()); best.pop(); }
        sort(ordered.begin(), ordered.end(), comes_before);
        if (offset < ordered.size()) {
            size_t end = min(ordered.size(), offset + take);
            filtered.assign(ordered.begin() + offset, ordered.begin() + end);
        }
    }
    auto finish_result = [&](QueryResult result) {
        result = attach_index_metadata(std::move(result));
        result.result_truncated = truncated;
        result.result_limit = take;
        return result;
    };

    // Determine output columns
    vector<int> out_col_indices;
    vector<string> out_col_names;
    if (select_all) {
        for (size_t ci = 0; ci < cols.size(); ci++) {
            out_col_indices.push_back((int)ci);
            out_col_names.push_back(cols[ci].name);
        }
    } else {
        for (auto& sc : select_cols) {
            bool found = false;
            for (size_t ci = 0; ci < cols.size(); ci++) {
                if (to_upper(cols[ci].name) == to_upper(sc)) {
                    out_col_indices.push_back((int)ci);
                    out_col_names.push_back(cols[ci].name);
                    found = true;
                    break;
                }
            }
            if (!found) {
                return {false, "Column '" + sc + "' not found in table '" + table_name + "'", "", 0};
            }
        }
    }

    // Build JSON result
    ostringstream oss;
    oss << "[";
    for (size_t ri = 0; ri < filtered.size(); ri++) {
        if (ri > 0) oss << ",";
        oss << "{";
        vector<Field> fields = filtered[ri].get_tuple_fields();
        for (size_t ci = 0; ci < out_col_indices.size(); ci++) {
            if (ci > 0) oss << ",";
            int idx = out_col_indices[ci];
            Field& f = fields[idx];
            oss << "\"" << out_col_names[ci] << "\":";
            if (f.get_is_null()) {
                oss << "null";
            } else {
                switch (f.get_field_type()) {
                    case FieldType::TYPE_INT: oss << f.get_value_int(); break;
                    case FieldType::TYPE_DOUBLE: oss << f.get_value_double(); break;
                    case FieldType::TYPE_BOOL: oss << (f.get_value_bool() ? "true" : "false"); break;
                    case FieldType::TYPE_STRING: {
                        string sv = f.get_value_string();
                        oss << "\"";
                        for (char c : sv) {
                            if (c == '"') oss << "\\\"";
                            else if (c == '\\') oss << "\\\\";
                            else oss << c;
                        }
                        oss << "\"";
                        break;
                    }
                    default: oss << "null"; break;
                }
            }
        }
        oss << "}";
    }
    oss << "]";

    string message = to_string(filtered.size()) + " row(s) returned.";

    return finish_result({true, message, oss.str(), static_cast<int>(filtered.size()), rows_scanned});
}

// ==================== UPDATE ====================
// UPDATE employees SET salary = 80000, name = 'Bob' WHERE id = 5

QueryResult QueryParser::exec_update(const string& sql) {
    string upper = to_upper(sql);

    // Get table name
    string rest = trim(sql.substr(6)); // after UPDATE
    string table_name;
    size_t sp = rest.find_first_of(" \t");
    if (sp == string::npos) return {false, "Syntax error: Expected SET clause", "", 0};
    table_name = rest.substr(0, sp);
    rest = trim(rest.substr(sp));

    Table* tbl = catalog->get_table(table_name);
    if (!tbl) return {false, "Table '" + table_name + "' not found.", "", 0};

    // Find SET
    string upper_rest = to_upper(rest);
    if (upper_rest.rfind("SET ", 0) != 0) {
        return {false, "Syntax error: Expected SET keyword", "", 0};
    }
    rest = trim(rest.substr(3));

    // Split SET and WHERE
    string set_str, where_str;
    size_t where_pos = to_upper(rest).find(" WHERE ");
    if (where_pos != string::npos) {
        set_str = trim(rest.substr(0, where_pos));
        where_str = trim(rest.substr(where_pos + 7));
    } else {
        set_str = rest;
    }

    if (where_str.empty()) {
        return {false, "UPDATE requires a WHERE clause to prevent accidental full-table updates.", "", 0};
    }

    WhereClause wc = parse_where(where_str);
    if (!wc.has_where) {
        return {false, "Could not parse WHERE clause.", "", 0};
    }

    // Parse SET assignments
    vector<pair<string, string>> assignments;
    // Split by comma respecting quotes
    string cur;
    bool in_q = false;
    char qc = 0;
    for (char c : set_str) {
        if (in_q) {
            cur += c;
            if (c == qc) in_q = false;
        } else if (c == '\'' || c == '"') {
            in_q = true; qc = c; cur += c;
        } else if (c == ',') {
            assignments.push_back({"", ""});
            vector<string> parts = split_tokens(cur);
            if (parts.size() >= 3 && parts[1] == "=") {
                assignments.back().first = parts[0];
                // Join remaining parts for value
                string val;
                for (size_t i = 2; i < parts.size(); i++) {
                    if (i > 2) val += " ";
                    val += parts[i];
                }
                assignments.back().second = strip_quotes(val);
            }
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) {
        assignments.push_back({"", ""});
        vector<string> parts = split_tokens(cur);
        if (parts.size() >= 3 && parts[1] == "=") {
            assignments.back().first = parts[0];
            string val;
            for (size_t i = 2; i < parts.size(); i++) {
                if (i > 2) val += " ";
                val += parts[i];
            }
            assignments.back().second = strip_quotes(val);
        }
    }

    vector<ColumnDef> cols = tbl->get_schema().get_columns();

    // Find WHERE column
    int wc_col_idx = -1;
    FieldType wc_type = FieldType::TYPE_INT;
    for (size_t ci = 0; ci < cols.size(); ci++) {
        if (to_upper(cols[ci].name) == to_upper(wc.column)) {
            wc_col_idx = (int)ci;
            wc_type = cols[ci].type;
            break;
        }
    }
    if (wc_col_idx < 0) return {false, "WHERE column '" + wc.column + "' not found.", "", 0};

    // Scan and update
    vector<Tuple> all_tuples = tbl->scan_all();
    int pk_idx = tbl->get_schema().get_primary_key_index();
    int updated = 0;

    for (auto& t : all_tuples) {
        Field wf = t.get_field(wc_col_idx);
        if (!evaluate_where(wc, wf, wc_type)) continue;

        // Build updated fields
        vector<Field> old_fields = t.get_tuple_fields();
        vector<Field> new_fields;
        for (size_t ci = 0; ci < cols.size(); ci++) {
            bool assigned = false;
            for (auto& [aname, aval] : assignments) {
                if (to_upper(aname) == to_upper(cols[ci].name)) {
                    string uv = to_upper(aval);
                    if (uv == "NULL") {
                        new_fields.emplace_back(cols[ci].type);
                    } else if (cols[ci].type == FieldType::TYPE_INT) {
                        new_fields.emplace_back(FieldType::TYPE_INT, stoi(aval));
                    } else if (cols[ci].type == FieldType::TYPE_DOUBLE) {
                        new_fields.emplace_back(FieldType::TYPE_DOUBLE, stod(aval));
                    } else if (cols[ci].type == FieldType::TYPE_BOOL) {
                        new_fields.emplace_back(FieldType::TYPE_BOOL, (uv == "TRUE" || uv == "1"));
                    } else {
                        new_fields.emplace_back(FieldType::TYPE_STRING, aval.c_str());
                    }
                    assigned = true;
                    break;
                }
            }
            if (!assigned) {
                new_fields.push_back(old_fields[ci]);
            }
        }

        int pk = (pk_idx >= 0) ? old_fields[pk_idx].get_value_int() : 0;
        string update_error;
        if (catalog->update_record(table_name, pk, new_fields, update_error)) {
            updated++;
        } else if (update_error.find("Foreign key") != string::npos || update_error.find("referenced key") != string::npos) {
            return {false, update_error, "", updated};
        }
    }

    return {true, to_string(updated) + " row(s) updated in '" + table_name + "'.", "", updated};
}

// ==================== DELETE ====================
// DELETE FROM employees WHERE id = 5
// DELETE FROM employees WHERE salary < 30000

QueryResult QueryParser::exec_delete(const string& sql) {
    string upper = to_upper(sql);
    size_t from_pos = upper.find("FROM");
    if (from_pos == string::npos) return {false, "Syntax error: Expected FROM", "", 0};

    string rest = trim(sql.substr(from_pos + 4));
    string table_name;
    size_t sp = rest.find_first_of(" \t");
    if (sp == string::npos) {
        table_name = rest;
        rest = "";
    } else {
        table_name = rest.substr(0, sp);
        rest = trim(rest.substr(sp));
    }

    Table* tbl = catalog->get_table(table_name);
    if (!tbl) return {false, "Table '" + table_name + "' not found.", "", 0};

    string upper_rest = to_upper(rest);
    size_t where_pos = upper_rest.find("WHERE ");
    if (where_pos == string::npos) {
        return {false, "DELETE requires a WHERE clause to prevent accidental full-table deletion.", "", 0};
    }

    string where_str = trim(rest.substr(where_pos + 6));
    WhereClause wc = parse_where(where_str);
    if (!wc.has_where) return {false, "Could not parse WHERE clause.", "", 0};

    vector<ColumnDef> cols = tbl->get_schema().get_columns();
    int wc_col_idx = -1;
    FieldType wc_type = FieldType::TYPE_INT;
    for (size_t ci = 0; ci < cols.size(); ci++) {
        if (to_upper(cols[ci].name) == to_upper(wc.column)) {
            wc_col_idx = (int)ci;
            wc_type = cols[ci].type;
            break;
        }
    }
    if (wc_col_idx < 0) return {false, "Column '" + wc.column + "' not found.", "", 0};

    int pk_idx = tbl->get_schema().get_primary_key_index();
    vector<Tuple> all_tuples = tbl->scan_all();
    int deleted = 0;

    // Collect keys to delete (avoid modifying while iterating)
    vector<int> keys_to_del;
    for (auto& t : all_tuples) {
        Field wf = t.get_field(wc_col_idx);
        if (evaluate_where(wc, wf, wc_type)) {
            if (pk_idx >= 0) {
                keys_to_del.push_back(t.get_field(pk_idx).get_value_int());
            }
        }
    }

    for (int k : keys_to_del) {
        string delete_error;
        if (catalog->delete_record(table_name, k, delete_error)) deleted++;
        else if (delete_error.find("referenced row") != string::npos) return {false, delete_error, "", deleted};
    }

    return {true, to_string(deleted) + " row(s) deleted from '" + table_name + "'.", "", deleted};
}

// ==================== Database / Schema DDL ====================

QueryResult QueryParser::exec_show_databases() {
    if (!db_manager) {
        return {true, "Current schema: default", "[{\"Database\":\"default\"}]", 1};
    }
    vector<string> schemas = db_manager->list_schemas();
    ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < schemas.size(); i++) {
        if (i > 0) oss << ",";
        oss << "{\"Database\":\"" << schemas[i] << "\"}";
    }
    oss << "]";
    return {true, to_string(schemas.size()) + " database(s) found", oss.str(), static_cast<int>(schemas.size())};
}

QueryResult QueryParser::exec_create_database(const string& sql) {
    if (!db_manager) {
        return {false, "Database manager not available", "", 0};
    }
    vector<string> tokens = split_tokens(sql);
    if (tokens.size() < 3) {
        return {false, "Syntax error: Expected 'CREATE DATABASE <name>'", "", 0};
    }
    string db_name = trim(tokens[2]);
    if (db_name.empty()) {
        return {false, "Syntax error: Missing database name", "", 0};
    }
    if (db_manager->create_schema(db_name)) {
        return {true, "Database '" + db_name + "' created successfully", "", 1};
    }
    return {false, "Database '" + db_name + "' already exists or creation failed", "", 0};
}

QueryResult QueryParser::exec_drop_database(const string& sql) {
    if (!db_manager) {
        return {false, "Database manager not available", "", 0};
    }
    vector<string> tokens = split_tokens(sql);
    if (tokens.size() < 3) {
        return {false, "Syntax error: Expected 'DROP DATABASE <name>'", "", 0};
    }
    string db_name = trim(tokens[2]);
    if (db_name.empty()) {
        return {false, "Syntax error: Missing database name", "", 0};
    }
    if (db_manager->drop_schema(db_name)) {
        catalog = db_manager->get_active_catalog();
        return {true, "Database '" + db_name + "' dropped successfully", "", 1};
    }
    return {false, "Database '" + db_name + "' does not exist or cannot be dropped", "", 0};
}

QueryResult QueryParser::exec_use_database(const string& sql) {
    if (!db_manager) {
        return {false, "Database manager not available", "", 0};
    }
    string db_name = trim(sql.substr(4));
    if (db_name.empty()) {
        return {false, "Syntax error: Missing database name in USE statement", "", 0};
    }
    if (db_manager->set_active_schema(db_name)) {
        catalog = db_manager->get_active_catalog();
        return {true, "Database changed to '" + db_name + "'", "", 0};
    }
    return {false, "Unknown database '" + db_name + "'", "", 0};
}

// ==================== JSON Serialization ====================

string QueryParser::result_to_json(const QueryResult& res) {
    ostringstream oss;
    oss << "{";
    oss << "\"success\":" << (res.success ? "true" : "false") << ",";
    // Escape message
    oss << "\"message\":\"";
    for (char c : res.message) {
        if (c == '"') oss << "\\\"";
        else if (c == '\\') oss << "\\\\";
        else if (c == '\n') oss << "\\n";
        else oss << c;
    }
    oss << "\",";
    oss << "\"rows_affected\":" << res.rows_affected;
    if (res.rows_scanned >= 0) {
        oss << ",\"rows_scanned\":" << res.rows_scanned;
    }
    if (res.result_truncated) {
        oss << ",\"result_truncated\":true,\"result_limit\":" << res.result_limit;
    }
    if (res.elapsed_us >= 0) oss << ",\"elapsed_us\":" << res.elapsed_us;
    if (!res.json_data.empty()) {
        oss << ",\"data\":" << res.json_data;
    }
    auto write_json_string = [&oss](const string& value) {
        oss << "\"";
        for (char c : value) {
            if (c == '"') oss << "\\\"";
            else if (c == '\\') oss << "\\\\";
            else if (c == '\n') oss << "\\n";
            else if (c == '\r') oss << "\\r";
            else if (c == '\t') oss << "\\t";
            else oss << c;
        }
        oss << "\"";
    };
    if (res.success && !res.query_table.empty()) {
        oss << ",\"query_table\":";
        write_json_string(res.query_table);
        oss << ",\"access_method\":";
        write_json_string(!res.query_access_method.empty() ? res.query_access_method :
                          !res.secondary_index_name.empty() ? "Secondary B+ Tree" :
                          res.used_primary_index ? "B+ Tree" : "Table scan");
        if (!res.secondary_index_name.empty()) {
            oss << ",\"secondary_index\":";
            write_json_string(res.secondary_index_name);
        }
    }
    if (res.success && res.used_primary_index) {
        oss << ",\"used_primary_index\":true,\"index_table\":";
        write_json_string(res.index_table);
        oss << ",\"index_column\":";
        write_json_string(res.index_column);
        oss << ",\"index_lookup_type\":\"" << (res.index_is_point_lookup ? "point" : "range") << "\"";
        if (res.index_is_point_lookup) oss << ",\"index_key\":" << res.index_key;
        else oss << ",\"index_low\":" << res.index_low << ",\"index_high\":" << res.index_high;
    }
    if (res.success && !res.inserted_index_keys.empty()) {
        oss << ",\"inserted_table\":";
        write_json_string(res.inserted_table);
        oss << ",\"inserted_keys\":[";
        for (size_t i = 0; i < res.inserted_index_keys.size(); ++i) {
            if (i) oss << ",";
            oss << res.inserted_index_keys[i];
        }
        oss << "]";
    }
    oss << "}";
    return oss.str();
}
