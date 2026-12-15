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
#include <unordered_set>

using namespace std;

namespace {
string normalize_sql_whitespace(const string& sql) {
    string normalized;
    normalized.reserve(sql.size());
    bool in_quote = false;
    char quote = 0;
    bool pending_space = false;
    for (size_t i = 0; i < sql.size(); ++i) {
        char c = sql[i];
        if (in_quote) {
            normalized += c;
            if (c == quote && (i == 0 || sql[i - 1] != '\\')) in_quote = false;
            continue;
        }
        if (c == '\'' || c == '"') {
            if (pending_space && !normalized.empty()) normalized += ' ';
            pending_space = false;
            in_quote = true;
            quote = c;
            normalized += c;
        } else if (isspace(static_cast<unsigned char>(c))) {
            pending_space = true;
        } else {
            if (pending_space && !normalized.empty()) normalized += ' ';
            pending_space = false;
            normalized += c;
        }
    }
    return normalized;
}

string field_json_value(Field field) {
    if (field.get_is_null()) return "null";
    ostringstream out;
    switch (field.get_field_type()) {
        case FieldType::TYPE_INT: out << field.get_value_int(); break;
        case FieldType::TYPE_DOUBLE: out << setprecision(15) << field.get_value_double(); break;
        case FieldType::TYPE_BOOL: out << (field.get_value_bool() ? "true" : "false"); break;
        case FieldType::TYPE_STRING: {
            out << '"';
            for (char c : field.get_value_string()) {
                if (c == '"' || c == '\\') out << '\\';
                if (static_cast<unsigned char>(c) >= 0x20) out << c;
            }
            out << '"';
            break;
        }
    }
    return out.str();
}

string field_key(Field field) {
    switch (field.get_field_type()) {
        case FieldType::TYPE_INT: return "i:" + to_string(field.get_value_int());
        case FieldType::TYPE_DOUBLE: return "d:" + to_string(field.get_value_double());
        case FieldType::TYPE_BOOL: return field.get_value_bool() ? "b:1" : "b:0";
        case FieldType::TYPE_STRING: return "s:" + field.get_value_string();
    }
    return "null";
}

string sql_upper(string value) {
    transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(toupper(c)); });
    return value;
}

size_t find_top_level_keyword(const string& sql, const string& keyword) {
    int depth = 0; char quote = 0;
    for (size_t i = 0; i + keyword.size() <= sql.size(); ++i) {
        char c = sql[i];
        if (quote) { if (c == quote && (i == 0 || sql[i - 1] != '\\')) quote = 0; continue; }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '(') { ++depth; continue; }
        if (c == ')') { depth = max(0, depth - 1); continue; }
        if (depth == 0 && sql_upper(sql.substr(i, keyword.size())) == keyword) return i;
    }
    return string::npos;
}

vector<string> json_array_items(const string& json) {
    vector<string> items; bool quoted = false, escaped = false; int depth = 0; size_t start = string::npos;
    for (size_t i = 0; i < json.size(); ++i) {
        char c = json[i];
        if (quoted) { if (escaped) escaped = false; else if (c == '\\') escaped = true; else if (c == '"') quoted = false; continue; }
        if (c == '"') { quoted = true; continue; }
        if (c == '{') { if (depth++ == 0) start = i; }
        else if (c == '}' && depth > 0 && --depth == 0 && start != string::npos) { items.push_back(json.substr(start, i - start + 1)); start = string::npos; }
    }
    return items;
}

class BooleanWhere {
    vector<string> tokens;
    size_t pos{0};
    bool valid{true};
    Tuple* tuple{nullptr};
    const vector<ColumnDef>* columns{nullptr};

    static bool is_keyword(const string& token, const string& keyword) { return sql_upper(token) == keyword; }
    static string literal_value(const string& token) {
        if (token.size() >= 2 && (token.front() == '\'' || token.front() == '"') && token.back() == token.front())
            return token.substr(1, token.size() - 2);
        return token;
    }
    bool known_column(string name) const {
        size_t dot = name.rfind('.'); if (dot != string::npos) name = name.substr(dot + 1);
        for (const auto& column : *columns) if (sql_upper(column.name) == sql_upper(name)) return true;
        return false;
    }
    bool value_for(const string& token, string& value, FieldType& type, bool& is_null) {
        string name = token;
        size_t dot = name.rfind('.'); if (dot != string::npos) name = name.substr(dot + 1);
        for (size_t i = 0; i < columns->size(); ++i) {
            if (sql_upper((*columns)[i].name) != sql_upper(name)) continue;
            Field field = tuple->get_field(static_cast<int>(i));
            type = field.get_field_type(); is_null = field.get_is_null();
            if (is_null) { value.clear(); return true; }
            switch (type) {
                case FieldType::TYPE_INT: value = to_string(field.get_value_int()); break;
                case FieldType::TYPE_DOUBLE: value = to_string(field.get_value_double()); break;
                case FieldType::TYPE_BOOL: value = field.get_value_bool() ? "true" : "false"; break;
                case FieldType::TYPE_STRING: value = field.get_value_string(); break;
            }
            return true;
        }
        value = literal_value(token); is_null = sql_upper(token) == "NULL";
        if (sql_upper(token) == "TRUE" || sql_upper(token) == "FALSE") { type = FieldType::TYPE_BOOL; value = sql_upper(token) == "TRUE" ? "true" : "false"; return true; }
        type = (token.size() && (token.front() == '\'' || token.front() == '"')) ? FieldType::TYPE_STRING : FieldType::TYPE_DOUBLE;
        if (type == FieldType::TYPE_DOUBLE) {
            try { size_t used = 0; stod(value, &used); if (used != value.size()) type = FieldType::TYPE_STRING; }
            catch (...) { type = FieldType::TYPE_STRING; }
        }
        return true;
    }
    static bool like_match(const string& value, const string& pattern) {
        size_t v = 0, p = 0, star = string::npos, retry = 0;
        while (v < value.size()) {
            if (p < pattern.size() && (pattern[p] == '_' || pattern[p] == value[v])) { ++p; ++v; }
            else if (p < pattern.size() && pattern[p] == '%') { star = p++; retry = v; }
            else if (star != string::npos) { p = star + 1; v = ++retry; }
            else return false;
        }
        while (p < pattern.size() && pattern[p] == '%') ++p;
        return p == pattern.size();
    }
    bool expression() { bool value = conjunction(); while (pos < tokens.size() && is_keyword(tokens[pos], "OR")) { ++pos; bool rhs = conjunction(); value = value || rhs; } return value; }
    bool conjunction() { bool value = negation(); while (pos < tokens.size() && is_keyword(tokens[pos], "AND")) { ++pos; bool rhs = negation(); value = value && rhs; } return value; }
    bool negation() { if (pos < tokens.size() && is_keyword(tokens[pos], "NOT")) { ++pos; return !negation(); } if (pos < tokens.size() && tokens[pos] == "(") { ++pos; bool v = expression(); if (pos >= tokens.size() || tokens[pos] != ")") valid = false; else ++pos; return v; } return predicate(); }
    bool predicate() {
        if (pos >= tokens.size()) { valid = false; return false; }
        string lhs = tokens[pos++]; string left; FieldType left_type; bool left_null = false;
        if (!known_column(lhs)) { valid = false; return false; }
        value_for(lhs, left, left_type, left_null);
        if (pos < tokens.size() && is_keyword(tokens[pos], "IS")) {
            ++pos; bool negate = pos < tokens.size() && is_keyword(tokens[pos], "NOT"); if (negate) ++pos;
            if (pos >= tokens.size() || !is_keyword(tokens[pos++], "NULL")) { valid = false; return false; }
            return negate ? !left_null : left_null;
        }
        bool negate = false;
        if (pos < tokens.size() && is_keyword(tokens[pos], "NOT")) { ++pos; negate = true; }
        if (pos < tokens.size() && is_keyword(tokens[pos], "IN")) {
            ++pos; if (pos >= tokens.size() || tokens[pos++] != "(") { valid = false; return false; }
            bool found = false;
            while (pos < tokens.size() && tokens[pos] != ")") { string candidate; FieldType type; bool null_value = false; value_for(tokens[pos++], candidate, type, null_value); bool equal = left == candidate;
                if (!left_null && !null_value && left_type != FieldType::TYPE_STRING && type != FieldType::TYPE_STRING) { try { equal = stod(left) == stod(candidate); } catch (...) {} }
                if (!left_null && !null_value && equal) found = true; if (pos < tokens.size() && tokens[pos] == ",") ++pos; else if (pos < tokens.size() && tokens[pos] != ")") { valid = false; return false; } }
            if (pos >= tokens.size()) { valid = false; return false; } ++pos; return negate ? !found : found;
        }
        if (pos < tokens.size() && is_keyword(tokens[pos], "LIKE")) {
            ++pos; if (pos >= tokens.size()) { valid = false; return false; } bool result = like_match(left, literal_value(tokens[pos++])); return negate ? !result : result;
        }
        if (negate) { valid = false; return false; }
        if (pos < tokens.size() && is_keyword(tokens[pos], "BETWEEN")) {
            ++pos; if (pos + 2 >= tokens.size()) { valid = false; return false; }
            string low = literal_value(tokens[pos++]); if (!is_keyword(tokens[pos++], "AND")) { valid = false; return false; } string high = literal_value(tokens[pos++]);
            try { double n = stod(left); return n >= stod(low) && n <= stod(high); } catch (...) { return left >= low && left <= high; }
        }
        if (pos >= tokens.size()) { valid = false; return false; }
        string op = tokens[pos++]; if (pos >= tokens.size()) { valid = false; return false; }
        string right; FieldType right_type; bool right_null = false; value_for(tokens[pos++], right, right_type, right_null);
        if (left_null || right_null) return op == "=" ? left_null && right_null : (op == "!=" || op == "<>") ? left_null != right_null : false;
        int comparison = 0;
        if (left_type == FieldType::TYPE_BOOL && right_type == FieldType::TYPE_BOOL) comparison = left == right ? 0 : left == "false" ? -1 : 1;
        else if (left_type != FieldType::TYPE_STRING && right_type != FieldType::TYPE_STRING) {
            try { double a = stod(left), b = stod(right); comparison = a < b ? -1 : a > b ? 1 : 0; }
            catch (...) { comparison = left.compare(right); }
        } else comparison = left.compare(right);
        if (op == "=" || op == "==") return comparison == 0;
        if (op == "!=" || op == "<>") return comparison != 0;
        if (op == "<") return comparison < 0; if (op == ">") return comparison > 0;
        if (op == "<=") return comparison <= 0; if (op == ">=") return comparison >= 0;
        valid = false; return false;
    }
public:
    BooleanWhere(const string& condition, Tuple& row, const vector<ColumnDef>& schema) : tuple(&row), columns(&schema) {
        string current; char quote = 0;
        for (size_t i = 0; i < condition.size(); ++i) {
            char c = condition[i];
            if (quote) { current += c; if (c == quote && (i == 0 || condition[i - 1] != '\\')) quote = 0; continue; }
            if (c == '\'' || c == '"') { quote = c; current += c; continue; }
            if (isspace(static_cast<unsigned char>(c))) { if (!current.empty()) { tokens.push_back(current); current.clear(); } continue; }
            if (c == '(' || c == ')' || c == ',') { if (!current.empty()) { tokens.push_back(current); current.clear(); } tokens.emplace_back(1, c); continue; }
            if (c == '=' || c == '<' || c == '>' || c == '!') { if (!current.empty()) { tokens.push_back(current); current.clear(); } string op(1, c); if (i + 1 < condition.size() && (condition[i + 1] == '=' || (c == '<' && condition[i + 1] == '>'))) op += condition[++i]; tokens.push_back(op); continue; }
            current += c;
        }
        if (!current.empty()) tokens.push_back(current);
    }
    bool evaluate() { bool result = expression(); if (pos != tokens.size()) valid = false; return valid && result; }
    bool is_valid() const { return valid; }
};

struct OptimizerPlan {
    bool use_primary_index{false};
    double estimated_rows{0};
};

mutex plan_cache_mutex;
unordered_map<string, OptimizerPlan> query_plan_cache;

OptimizerPlan choose_access_plan(Table* table, const WhereClause& where, int where_column_index) {
    const TableStatistics& stats = table->get_statistics();
    OptimizerPlan plan;
    plan.estimated_rows = static_cast<double>(stats.row_count);
    int primary_key_index = table->get_schema().get_primary_key_index();
    vector<ColumnDef> columns = table->get_schema().get_columns();
    if (!where.has_where || primary_key_index < 0 ||
        primary_key_index >= static_cast<int>(columns.size()) ||
        where_column_index != primary_key_index ||
        columns[primary_key_index].type != FieldType::TYPE_INT) return plan;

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
    plan.use_primary_index = plan.use_primary_index && plan.estimated_rows <= stats.row_count * 0.6;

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
            if (i + 1 < sql.size() && sql[i + 1] == '=') {
                op += '=';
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
    string trimmed = trim(normalize_sql_whitespace(sql));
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
    }

    QueryResult result;

    try {
    if (upper.rfind("CREATE DATABASE", 0) == 0 || upper.rfind("CREATE  DATABASE", 0) == 0 ||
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
        result = {false, "Unknown SQL command. Supported: BEGIN, COMMIT, ROLLBACK, SET TRANSACTION ISOLATION LEVEL, CREATE DATABASE, DROP DATABASE, SHOW DATABASES, USE, CREATE TABLE, DROP TABLE, INSERT INTO, SELECT, UPDATE, DELETE FROM, SHOW TABLES, DESCRIBE", "", 0};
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
    for (auto& def : col_defs) {
        vector<string> parts = split_tokens(def);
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
            }
        }

        columns.push_back({col_name, ftype, is_pk, is_nullable});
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

    if (catalog->create_table(table_name, columns)) {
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

        if (tbl->insert_record(fields)) {
            total_inserted++;
        }
    }

    if (total_inserted > 0) {
        return {true, to_string(total_inserted) + " row(s) inserted into '" + table_name + "'.", "", total_inserted};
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
    size_t table_rows = table->get_statistics().row_count;

    string access = plan.use_primary_index ? "B+ tree range scan" : "table scan";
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
    string upper = to_upper(sql);

    size_t union_pos = find_top_level_keyword(upper, " UNION ");
    if (union_pos != string::npos) {
        QueryResult left = exec_select(trim(sql.substr(0, union_pos)));
        if (!left.success) return left;
        string right_sql = trim(sql.substr(union_pos + 7));
        bool union_all = false;
        if (to_upper(right_sql).rfind("ALL ", 0) == 0) { union_all = true; right_sql = trim(right_sql.substr(4)); }
        else if (to_upper(right_sql).rfind("DISTINCT ", 0) == 0) right_sql = trim(right_sql.substr(9));
        QueryResult right = exec_select(right_sql);
        if (!right.success) return right;
        vector<string> rows = json_array_items(left.json_data);
        vector<string> right_rows = json_array_items(right.json_data);
        unordered_set<string> seen(rows.begin(), rows.end());
        for (const auto& row : right_rows) if (union_all || seen.insert(row).second) rows.push_back(row);
        ostringstream json; json << "[";
        for (size_t i = 0; i < rows.size(); ++i) { if (i) json << ","; json << rows[i]; }
        json << "]";
        return {true, to_string(rows.size()) + " row(s) returned by UNION.", json.str(), static_cast<int>(rows.size()), left.rows_scanned + right.rows_scanned};
    }

    // INNER JOIN with an equality predicate. Qualified projections avoid ambiguous names.
    if (upper.find(" JOIN ") != string::npos) {
        regex join_re(R"(^\s*SELECT\s+(.+?)\s+FROM\s+(\w+)(?:\s+(?:AS\s+)?(\w+))?\s+JOIN\s+(\w+)(?:\s+(?:AS\s+)?(\w+))?\s+ON\s+(\w+)\.(\w+)\s*=\s*(\w+)\.(\w+)\s*;?\s*$)", regex::icase);
        smatch m;
        if (!regex_match(sql, m, join_re)) return {false, "JOIN syntax: SELECT a.col, b.col FROM table_a a JOIN table_b b ON a.key = b.key", "", 0};
        string projection = trim(m[1]), left_name = m[2], left_alias = m[3], right_name = m[4], right_alias = m[5];
        string left_ref = m[6], left_key = m[7], right_ref = m[8], right_key = m[9];
        if (left_alias.empty()) left_alias = left_name;
        if (right_alias.empty()) right_alias = right_name;
        Table* left = catalog->get_table(left_name); Table* right = catalog->get_table(right_name);
        if (!left || !right) return {false, "JOIN table not found", "", 0};
        auto find_column = [](Table* table, const string& name) {
            auto cols = table->get_schema().get_columns();
            for (size_t i = 0; i < cols.size(); ++i) if (to_upper(cols[i].name) == to_upper(name)) return static_cast<int>(i);
            return -1;
        };
        bool key_on_left = to_upper(left_ref) == to_upper(left_alias) || to_upper(left_ref) == to_upper(left_name);
        bool key_on_right = to_upper(right_ref) == to_upper(right_alias) || to_upper(right_ref) == to_upper(right_name);
        if (!key_on_left || !key_on_right) return {false, "JOIN ON must compare one column from each joined table", "", 0};
        int li = find_column(left, left_key), ri = find_column(right, right_key);
        if (li < 0 || ri < 0) return {false, "JOIN key column not found", "", 0};
        struct Projection { bool left; int index; string name; };
        vector<Projection> selected;
        auto add_projection = [&](bool is_left, string col) -> bool {
            string alias;
            size_t as_pos = to_upper(col).find(" AS ");
            if (as_pos != string::npos) { alias = trim(col.substr(as_pos + 4)); col = trim(col.substr(0, as_pos)); }
            size_t dot = col.find('.');
            if (dot == string::npos) return false;
            string ref = trim(col.substr(0, dot)), name = trim(col.substr(dot + 1));
            if (to_upper(ref) != to_upper(is_left ? left_alias : right_alias) && to_upper(ref) != to_upper(is_left ? left_name : right_name)) return false;
            int index = find_column(is_left ? left : right, name);
            if (index < 0) return false;
            selected.push_back({is_left, index, alias.empty() ? ref + "." + name : alias});
            return true;
        };
        if (projection == "*") {
            for (const auto& c : left->get_schema().get_columns()) selected.push_back({true, find_column(left, c.name), left_alias + "." + c.name});
            for (const auto& c : right->get_schema().get_columns()) selected.push_back({false, find_column(right, c.name), right_alias + "." + c.name});
        } else {
            stringstream list(projection); string item;
            while (getline(list, item, ',')) if (!add_projection(true, trim(item)) && !add_projection(false, trim(item))) return {false, "JOIN projections must use qualified columns such as a.id", "", 0};
        }
        auto left_rows = left->scan_all(), right_rows = right->scan_all();
        ostringstream out; out << "["; size_t count = 0;
        for (auto& a : left_rows) for (auto& b : right_rows) {
            if (field_key(a.get_field(li)) != field_key(b.get_field(ri))) continue;
            if (count++) out << ","; out << "{";
            for (size_t i = 0; i < selected.size(); ++i) {
                if (i) out << ","; const auto& p = selected[i];
                out << "\"" << p.name << "\":" << field_json_value((p.left ? a : b).get_field(p.index));
            }
            out << "}";
        }
        out << "]";
        return {true, to_string(count) + " joined row(s) returned.", out.str(), static_cast<int>(count), static_cast<int>(left_rows.size() + right_rows.size())};
    }

    // GROUP BY supports COUNT, SUM and AVG over a single grouping column.
    size_t group_pos = upper.find(" GROUP BY ");
    if (group_pos != string::npos) {
        size_t from_pos = upper.find(" FROM ");
        if (from_pos == string::npos || group_pos < from_pos) return {false, "Syntax error: Expected FROM before GROUP BY", "", 0};
        string select_part = trim(sql.substr(6, from_pos - 6));
        string table_part = trim(sql.substr(from_pos + 6, group_pos - from_pos - 6));
        string table_name = table_part.substr(0, table_part.find_first_of(" \t\r\n"));
        string where_expression;
        size_t source_where_pos = to_upper(table_part).find(" WHERE ");
        if (source_where_pos != string::npos) where_expression = trim(table_part.substr(source_where_pos + 7));
        string group_tail = trim(sql.substr(group_pos + 10));
        string group_col = group_tail.substr(0, group_tail.find_first_of("; \t\r\n"));
        string group_suffix = trim(group_tail.substr(group_col.size()));
        size_t having_pos = to_upper(group_suffix).find("HAVING ");
        string having_condition;
        if (having_pos != string::npos) {
            having_condition = trim(group_suffix.substr(having_pos + 7));
            size_t clause_end = to_upper(having_condition).find(" ORDER BY ");
            if (clause_end != string::npos) having_condition = trim(having_condition.substr(0, clause_end));
        }
        Table* table = catalog->get_table(table_name);
        if (!table) return {false, "Table '" + table_name + "' not found", "", 0};
        auto cols = table->get_schema().get_columns(); int group_idx = -1;
        for (size_t i = 0; i < cols.size(); ++i) if (to_upper(cols[i].name) == to_upper(group_col)) group_idx = static_cast<int>(i);
        if (group_idx < 0) return {false, "GROUP BY column '" + group_col + "' not found", "", 0};
        struct Agg { string fn, col, alias; int idx{-1}; };
        vector<Agg> aggs; stringstream select_list(select_part); string expression;
        while (getline(select_list, expression, ',')) {
            expression = trim(expression); size_t open = expression.find('('), close = expression.find(')');
            if (open == string::npos || close == string::npos || close < open) continue;
            string fn = to_upper(trim(expression.substr(0, open))), col = trim(expression.substr(open + 1, close - open - 1));
            if (fn != "COUNT" && fn != "SUM" && fn != "AVG") return {false, "GROUP BY supports COUNT, SUM and AVG", "", 0};
            string alias = fn + "(" + col + ")"; size_t as_pos = to_upper(expression).find(" AS ");
            if (as_pos != string::npos) alias = trim(expression.substr(as_pos + 4));
            int index = -1;
            if (col != "*") for (size_t i = 0; i < cols.size(); ++i) if (to_upper(cols[i].name) == to_upper(col)) index = static_cast<int>(i);
            if (col != "*" && index < 0) return {false, "Aggregate column '" + col + "' not found", "", 0};
            if ((fn == "SUM" || fn == "AVG") && index < 0) return {false, fn + " requires a column name", "", 0};
            if ((fn == "SUM" || fn == "AVG") && cols[index].type != FieldType::TYPE_INT && cols[index].type != FieldType::TYPE_DOUBLE) return {false, fn + " requires a numeric column", "", 0};
            aggs.push_back({fn, col, alias, index});
        }
        if (aggs.empty()) return {false, "Add COUNT, SUM or AVG to the SELECT list", "", 0};
        struct Group { Field key; vector<double> sums; vector<size_t> counts; Group(Field f, size_t n) : key(f), sums(n), counts(n) {} };
        vector<Group> groups; unordered_map<string, size_t> indices; auto rows = table->scan_all();
        for (auto& row : rows) {
            if (!where_expression.empty()) {
                BooleanWhere where(where_expression, row, cols);
                if (!where.evaluate()) { if (!where.is_valid()) return {false, "Invalid WHERE expression or unknown column", "", 0}; continue; }
            }
            Field key = row.get_field(group_idx); string encoded = field_key(key); auto found = indices.find(encoded);
            if (found == indices.end()) { indices[encoded] = groups.size(); groups.emplace_back(key, aggs.size()); found = indices.find(encoded); }
            Group& g = groups[found->second];
            for (size_t i = 0; i < aggs.size(); ++i) { const auto& a = aggs[i]; if (a.fn == "COUNT") { if (a.col == "*" || !row.get_field(a.idx).get_is_null()) ++g.counts[i]; }
                else { Field f = row.get_field(a.idx); if (f.get_is_null()) continue; g.sums[i] += f.get_field_type() == FieldType::TYPE_INT ? f.get_value_int() : f.get_value_double(); ++g.counts[i]; } }
        }
        int having_agg = -1; string having_op; double having_value = 0;
        if (!having_condition.empty()) {
            smatch match;
            regex having_re(R"(^\s*(COUNT|SUM|AVG)\s*\(\s*(\*|[A-Za-z_][A-Za-z0-9_]*)\s*\)\s*(>=|<=|<>|!=|=|>|<)\s*(-?[0-9]+(?:\.[0-9]+)?)\s*;?\s*$)", regex::icase);
            if (!regex_match(having_condition, match, having_re)) return {false, "HAVING supports a single COUNT/SUM/AVG comparison, e.g. HAVING COUNT(*) > 1", "", 0};
            string fn = to_upper(match[1]), column = to_upper(match[2]); having_op = match[3]; having_value = stod(match[4]);
            for (size_t i = 0; i < aggs.size(); ++i) if (aggs[i].fn == fn && to_upper(aggs[i].col) == column) having_agg = static_cast<int>(i);
            if (having_agg < 0) return {false, "HAVING aggregate must also appear in SELECT", "", 0};
        }
        auto passes_having = [&](const Group& group) {
            if (having_agg < 0) return true;
            const auto& agg = aggs[having_agg];
            double value = agg.fn == "COUNT" ? static_cast<double>(group.counts[having_agg]) :
                (agg.fn == "AVG" && group.counts[having_agg] ? group.sums[having_agg] / group.counts[having_agg] : group.sums[having_agg]);
            if (having_op == "=") return value == having_value; if (having_op == "!=" || having_op == "<>") return value != having_value;
            if (having_op == ">") return value > having_value; if (having_op == "<") return value < having_value;
            if (having_op == ">=") return value >= having_value; return value <= having_value;
        };
        vector<size_t> group_order;
        for (size_t i = 0; i < groups.size(); ++i) if (passes_having(groups[i])) group_order.push_back(i);
        size_t grouped_order_pos = to_upper(group_suffix).find("ORDER BY ");
        if (grouped_order_pos != string::npos) {
            string order_clause = trim(group_suffix.substr(grouped_order_pos + 9));
            size_t tail = to_upper(order_clause).find(" LIMIT "); if (tail == string::npos) tail = to_upper(order_clause).find(" OFFSET ");
            if (tail != string::npos) order_clause = trim(order_clause.substr(0, tail));
            auto order_tokens = split_tokens(order_clause);
            if (order_tokens.empty() || to_upper(order_tokens[0]) != to_upper(group_col)) return {false, "Grouped ORDER BY currently supports the GROUP BY column", "", 0};
            bool descending = order_tokens.size() > 1 && to_upper(order_tokens[1]) == "DESC";
            sort(group_order.begin(), group_order.end(), [&](size_t a, size_t b) {
                Field left = groups[a].key, right = groups[b].key; int cmp = 0;
                if (left.get_is_null() || right.get_is_null()) cmp = left.get_is_null() == right.get_is_null() ? 0 : left.get_is_null() ? -1 : 1;
                else if (left.get_field_type() == FieldType::TYPE_INT) cmp = left.get_value_int() < right.get_value_int() ? -1 : left.get_value_int() > right.get_value_int() ? 1 : 0;
                else if (left.get_field_type() == FieldType::TYPE_DOUBLE) cmp = left.get_value_double() < right.get_value_double() ? -1 : left.get_value_double() > right.get_value_double() ? 1 : 0;
                else if (left.get_field_type() == FieldType::TYPE_BOOL) cmp = left.get_value_bool() == right.get_value_bool() ? 0 : left.get_value_bool() ? 1 : -1;
                else cmp = left.get_value_string().compare(right.get_value_string());
                return descending ? cmp > 0 : cmp < 0;
            });
        }
        int group_offset = 0, group_limit = -1;
        size_t group_limit_pos = to_upper(group_suffix).find("LIMIT ");
        if (group_limit_pos != string::npos) { try { group_limit = stoi(trim(group_suffix.substr(group_limit_pos + 6))); } catch (...) { return {false, "Invalid GROUP BY LIMIT value", "", 0}; } }
        size_t group_offset_pos = to_upper(group_suffix).find("OFFSET ");
        if (group_offset_pos != string::npos) { try { group_offset = max(0, stoi(trim(group_suffix.substr(group_offset_pos + 7)))); } catch (...) { return {false, "Invalid GROUP BY OFFSET value", "", 0}; } }
        if (group_offset > 0 && static_cast<size_t>(group_offset) < group_order.size()) group_order.erase(group_order.begin(), group_order.begin() + group_offset);
        else if (group_offset > 0) group_order.clear();
        if (group_limit >= 0 && group_order.size() > static_cast<size_t>(group_limit)) group_order.resize(group_limit);
        ostringstream out; out << "["; size_t returned_groups = 0;
        for (size_t gi : group_order) { if (returned_groups++) out << ","; out << "{\"" << cols[group_idx].name << "\":" << field_json_value(groups[gi].key);
            for (size_t i = 0; i < aggs.size(); ++i) { const auto& a = aggs[i]; double value = a.fn == "COUNT" ? static_cast<double>(groups[gi].counts[i]) : (a.fn == "AVG" && groups[gi].counts[i] ? groups[gi].sums[i] / groups[gi].counts[i] : groups[gi].sums[i]);
                out << ",\"" << a.alias << "\":" << setprecision(15) << value; }
            out << "}"; }
        out << "]";
        return {true, to_string(returned_groups) + " group(s) returned.", out.str(), static_cast<int>(returned_groups), static_cast<int>(rows.size())};
    }

    // Check for COUNT(*)
    bool is_count = (upper.find("COUNT(*)") != string::npos || upper.find("COUNT( * )") != string::npos);

    // Find FROM
    size_t from_pos = upper.find(" FROM ");
    if (from_pos == string::npos) {
        return {false, "Syntax error: Expected FROM clause", "", 0};
    }

    // Extract selected columns
    string select_part = trim(sql.substr(6, from_pos - 6));
    bool distinct_rows = false;
    if (to_upper(select_part).rfind("DISTINCT ", 0) == 0) {
        distinct_rows = true;
        select_part = trim(select_part.substr(9));
    }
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
    string where_expression;
    bool complex_where = false;
    string remaining_after_where;
    string upper_after = to_upper(after_from);
    size_t where_pos = upper_after.find("WHERE ");
    if (where_pos != string::npos) {
        string where_str = after_from.substr(where_pos + 6);
        // Stop WHERE at the next supported SELECT clause.
        string upper_where = to_upper(where_str);
        size_t bound = string::npos;
        for (const string& marker : {" ORDER BY ", " LIMIT ", " OFFSET ", " GROUP BY ", " HAVING "}) {
            size_t clause_pos = upper_where.find(marker);
            if (clause_pos != string::npos && (bound == string::npos || clause_pos < bound)) bound = clause_pos;
        }

        if (bound != string::npos) {
            remaining_after_where = trim(where_str.substr(bound));
            where_str = where_str.substr(0, bound);
        }
        where_expression = trim(where_str);
        string normalized_condition = " " + to_upper(where_expression) + " ";
        complex_where = normalized_condition.find(" AND ") != string::npos ||
                        normalized_condition.find(" OR ") != string::npos ||
                        normalized_condition.find(" NOT ") != string::npos ||
                        normalized_condition.find(" IN ") != string::npos ||
                        normalized_condition.find(" LIKE ") != string::npos ||
                        normalized_condition.find(" IS ") != string::npos ||
                        normalized_condition.find("(") != string::npos;
        if (!complex_where) wc = parse_where(where_expression);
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
        size_t offset_pos2 = upper_order.find(" OFFSET ");
        size_t tail_pos = lim_pos2;
        if (offset_pos2 != string::npos && (tail_pos == string::npos || offset_pos2 < tail_pos)) tail_pos = offset_pos2;
        if (tail_pos != string::npos) {
            remaining_after_where = trim(order_str.substr(tail_pos));
            order_str = trim(order_str.substr(0, tail_pos));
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
    int offset = 0;
    size_t lim_pos3 = to_upper(remaining_after_where).find("LIMIT ");
    if (lim_pos3 != string::npos) {
        string lim_str = trim(remaining_after_where.substr(lim_pos3 + 6));
        try { limit = stoi(lim_str); } catch (...) {}
    }
    size_t offset_pos3 = to_upper(remaining_after_where).find("OFFSET ");
    if (offset_pos3 != string::npos) {
        string offset_str = trim(remaining_after_where.substr(offset_pos3 + 7));
        try { offset = max(0, stoi(offset_str)); } catch (...) {}
    }

    // Execute: scan all records and filter
    vector<ColumnDef> cols = tbl->get_schema().get_columns();
    vector<Tuple> all_tuples;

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
    int low_key = numeric_limits<int>::min();
    int high_key = numeric_limits<int>::max();
    if (use_primary_index && wc.op == "=") {
        low_key = stoi(wc.value);
        high_key = low_key;
    } else if (use_primary_index && primary_key_index >= 0) {
        const ColumnStatistics& key_stats = tbl->get_statistics().columns[primary_key_index];
        low_key = static_cast<int>(max<double>(numeric_limits<int>::min(), key_stats.minimum));
        high_key = static_cast<int>(min<double>(numeric_limits<int>::max(), key_stats.maximum));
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

    if (use_primary_index && wc.op == "=") {
        Tuple match({});
        if (tbl->search_by_key(low_key, match)) all_tuples.push_back(match);
    } else if (use_primary_index) {
        all_tuples = tbl->range_search(low_key, high_key);
    } else {
        all_tuples = tbl->scan_all();
    }
    int rows_scanned = static_cast<int>(all_tuples.size());

    // Complex predicates run through the expression evaluator; simple predicates retain indexed scans.
    vector<Tuple> filtered;
    bool invalid_expression = false;
    if (complex_where) {
        for (auto& tuple : all_tuples) {
            BooleanWhere expression(where_expression, tuple, cols);
            if (expression.evaluate()) filtered.push_back(tuple);
            else if (!expression.is_valid()) invalid_expression = true;
        }
        if (invalid_expression) return {false, "Invalid WHERE expression or unknown column", "", 0};
    } else if (all_tuples.size() >= 2048) {
        size_t worker_count = min<size_t>(4, max<size_t>(2, thread::hardware_concurrency()));
        size_t chunk_size = (all_tuples.size() + worker_count - 1) / worker_count;
        vector<future<vector<Tuple>>> workers;
        for (size_t worker = 0; worker < worker_count; ++worker) {
            size_t begin = worker * chunk_size;
            size_t end = min(all_tuples.size(), begin + chunk_size);
            if (begin >= end) break;
            workers.push_back(async(launch::async, [this, &all_tuples, wc, wc_col_idx,
                                                    wc_col_type, begin, end]() {
                vector<Tuple> matches;
                for (size_t row = begin; row < end; ++row) {
                    if (wc.has_where) {
                        Field field = all_tuples[row].get_field(wc_col_idx);
                        if (!evaluate_where(wc, field, wc_col_type)) continue;
                    }
                    matches.push_back(all_tuples[row]);
                }
                return matches;
            }));
        }
        for (auto& worker : workers) {
            vector<Tuple> matches = worker.get();
            filtered.insert(filtered.end(), matches.begin(), matches.end());
        }
    } else {
        for (auto& tuple : all_tuples) {
            if (wc.has_where) {
                Field field = tuple.get_field(wc_col_idx);
                if (!evaluate_where(wc, field, wc_col_type)) continue;
            }
            filtered.push_back(tuple);
        }
    }

    // ORDER BY
    if (!order_col.empty()) {
        string order_alias_target;
        for (const auto& projection : select_cols) {
            size_t as_pos = to_upper(projection).find(" AS ");
            if (as_pos != string::npos && to_upper(trim(projection.substr(as_pos + 4))) == to_upper(order_col)) {
                order_alias_target = trim(projection.substr(0, as_pos));
                break;
            }
        }
        if (!order_alias_target.empty()) order_col = order_alias_target;
        size_t qualifier = order_col.rfind('.');
        if (qualifier != string::npos) order_col = order_col.substr(qualifier + 1);
        int order_idx = -1;
        FieldType order_type = FieldType::TYPE_INT;
        for (size_t ci = 0; ci < cols.size(); ci++) {
            if (to_upper(cols[ci].name) == to_upper(order_col)) {
                order_idx = (int)ci;
                order_type = cols[ci].type;
                break;
            }
        }
        if (order_idx >= 0) {
            sort(filtered.begin(), filtered.end(), [order_idx, order_type, order_desc](Tuple& a, Tuple& b) {
                Field fa = a.get_field(order_idx);
                Field fb = b.get_field(order_idx);
                int comparison = 0;
                if (fa.get_is_null() || fb.get_is_null()) comparison = fa.get_is_null() == fb.get_is_null() ? 0 : (fa.get_is_null() ? -1 : 1);
                else if (order_type == FieldType::TYPE_INT) comparison = fa.get_value_int() < fb.get_value_int() ? -1 : fa.get_value_int() > fb.get_value_int() ? 1 : 0;
                else if (order_type == FieldType::TYPE_DOUBLE) comparison = fa.get_value_double() < fb.get_value_double() ? -1 : fa.get_value_double() > fb.get_value_double() ? 1 : 0;
                else if (order_type == FieldType::TYPE_STRING) comparison = fa.get_value_string().compare(fb.get_value_string());
                else comparison = fa.get_value_bool() == fb.get_value_bool() ? 0 : fa.get_value_bool() ? 1 : -1;
                return order_desc ? comparison > 0 : comparison < 0;
            });
        } else return {false, "ORDER BY column '" + order_col + "' not found", "", 0};
    }

    // COUNT(*)
    if (is_count) {
        ostringstream oss;
        oss << "[{\"COUNT(*)\":" << filtered.size() << "}]";
        return {true, "COUNT = " + to_string(filtered.size()), oss.str(),
                static_cast<int>(filtered.size()), rows_scanned};
    }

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
            string column_name = sc;
            string output_name;
            size_t alias_pos = to_upper(sc).find(" AS ");
            if (alias_pos != string::npos) {
                column_name = trim(sc.substr(0, alias_pos));
                output_name = trim(sc.substr(alias_pos + 4));
            }
            bool found = false;
            for (size_t ci = 0; ci < cols.size(); ci++) {
                if (to_upper(cols[ci].name) == to_upper(column_name)) {
                    out_col_indices.push_back((int)ci);
                    out_col_names.push_back(output_name.empty() ? cols[ci].name : output_name);
                    found = true;
                    break;
                }
            }
            if (!found) {
                return {false, "Column '" + column_name + "' not found in table '" + table_name + "'", "", 0};
            }
        }
    }

    if (distinct_rows) {
        unordered_set<string> seen;
        vector<Tuple> unique_rows;
        for (auto& row : filtered) {
            string key;
            for (int index : out_col_indices) key += field_key(row.get_field(index)) + "|";
            if (seen.insert(key).second) unique_rows.push_back(row);
        }
        filtered = std::move(unique_rows);
    }

    // OFFSET is applied before LIMIT, after DISTINCT.
    if (offset > 0 && static_cast<size_t>(offset) < filtered.size()) filtered.erase(filtered.begin(), filtered.begin() + offset);
    else if (offset > 0) filtered.clear();
    if (limit >= 0 && static_cast<int>(filtered.size()) > limit) {
        filtered.erase(filtered.begin() + limit, filtered.end());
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

    return {true, to_string(filtered.size()) + " row(s) returned.", oss.str(),
            static_cast<int>(filtered.size()), rows_scanned};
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

    // Evaluate the complete predicate before mutating any row.
    vector<Tuple> all_tuples = tbl->scan_all();
    vector<Tuple> matching_tuples;
    for (auto& tuple : all_tuples) {
        BooleanWhere expression(where_str, tuple, cols);
        if (expression.evaluate()) matching_tuples.push_back(tuple);
        else if (!expression.is_valid()) return {false, "Invalid WHERE expression or unknown column", "", 0};
    }
    int pk_idx = tbl->get_schema().get_primary_key_index();
    int updated = 0;

    for (auto& t : matching_tuples) {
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
        if (tbl->update_record(pk, new_fields)) {
            updated++;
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
    vector<ColumnDef> cols = tbl->get_schema().get_columns();
    int pk_idx = tbl->get_schema().get_primary_key_index();
    vector<Tuple> all_tuples = tbl->scan_all();
    int deleted = 0;

    // Collect keys to delete (avoid modifying while iterating)
    vector<int> keys_to_del;
    for (auto& t : all_tuples) {
        BooleanWhere expression(where_str, t, cols);
        if (expression.evaluate()) {
            if (pk_idx >= 0) {
                keys_to_del.push_back(t.get_field(pk_idx).get_value_int());
            }
        } else if (!expression.is_valid()) return {false, "Invalid WHERE expression or unknown column", "", 0};
    }

    for (int k : keys_to_del) {
        if (tbl->delete_record(k)) deleted++;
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
    if (!res.json_data.empty()) {
        oss << ",\"data\":" << res.json_data;
    }
    oss << "}";
    return oss.str();
}
