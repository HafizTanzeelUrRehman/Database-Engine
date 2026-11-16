#include "Query/QueryParser.h"
#include "Catalog/DatabaseManager.h"
#include <iostream>
#include <regex>
#include <cctype>

using namespace std;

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

QueryResult QueryParser::execute(const string& sql) {
    string trimmed = trim(sql);
    if (trimmed.empty()) {
        return {false, "Empty query", "", 0};
    }

    // Remove trailing semicolons
    while (!trimmed.empty() && trimmed.back() == ';') trimmed.pop_back();
    trimmed = trim(trimmed);

    string upper = to_upper(trimmed);

    if (upper.rfind("CREATE DATABASE", 0) == 0 || upper.rfind("CREATE  DATABASE", 0) == 0 ||
        upper.rfind("CREATE SCHEMA", 0) == 0 || upper.rfind("CREATE  SCHEMA", 0) == 0) {
        return exec_create_database(trimmed);
    } else if (upper.rfind("DROP DATABASE", 0) == 0 || upper.rfind("DROP SCHEMA", 0) == 0) {
        return exec_drop_database(trimmed);
    } else if (upper == "SHOW DATABASES" || upper == "SHOW SCHEMAS" || upper == "SHOW  DATABASES" || upper == "SHOW  SCHEMAS") {
        return exec_show_databases();
    } else if (upper.rfind("USE ", 0) == 0) {
        return exec_use_database(trimmed);
    } else if (upper.rfind("CREATE TABLE", 0) == 0 || upper.rfind("CREATE  TABLE", 0) == 0) {
        return exec_create_table(trimmed);
    } else if (upper.rfind("DROP TABLE", 0) == 0) {
        return exec_drop_table(trimmed);
    } else if (upper.rfind("INSERT INTO", 0) == 0 || upper.rfind("INSERT  INTO", 0) == 0) {
        return exec_insert(trimmed);
    } else if (upper.rfind("SELECT", 0) == 0) {
        return exec_select(trimmed);
    } else if (upper.rfind("UPDATE", 0) == 0) {
        return exec_update(trimmed);
    } else if (upper.rfind("DELETE FROM", 0) == 0 || upper.rfind("DELETE  FROM", 0) == 0) {
        return exec_delete(trimmed);
    } else if (upper == "SHOW TABLES" || upper == "SHOW  TABLES") {
        return exec_show_tables();
    } else if (upper.rfind("DESCRIBE", 0) == 0 || upper.rfind("DESC ", 0) == 0) {
        return exec_describe(trimmed);
    }

    return {false, "Unknown SQL command. Supported: CREATE DATABASE, DROP DATABASE, SHOW DATABASES, USE, CREATE TABLE, DROP TABLE, INSERT INTO, SELECT, UPDATE, DELETE FROM, SHOW TABLES, DESCRIBE", "", 0};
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
        if (ob_pos != string::npos) bound = ob_pos;
        if (lim_pos != string::npos && (bound == string::npos || lim_pos < bound)) bound = lim_pos;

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
        try { limit = stoi(lim_str); } catch (...) {}
    }

    // Execute: scan all records and filter
    vector<ColumnDef> cols = tbl->get_schema().get_columns();
    vector<Tuple> all_tuples = tbl->scan_all();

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

    // Filter
    vector<Tuple> filtered;
    for (auto& t : all_tuples) {
        if (wc.has_where) {
            Field f = t.get_field(wc_col_idx);
            if (!evaluate_where(wc, f, wc_col_type)) continue;
        }
        filtered.push_back(t);
    }

    // ORDER BY
    if (!order_col.empty()) {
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
                bool less = false;
                if (order_type == FieldType::TYPE_INT) less = fa.get_value_int() < fb.get_value_int();
                else if (order_type == FieldType::TYPE_DOUBLE) less = fa.get_value_double() < fb.get_value_double();
                else if (order_type == FieldType::TYPE_STRING) less = fa.get_value_string() < fb.get_value_string();
                return order_desc ? !less : less;
            });
        }
    }

    // LIMIT
    if (limit > 0 && (int)filtered.size() > limit) {
        filtered.erase(filtered.begin() + limit, filtered.end());
    }

    // COUNT(*)
    if (is_count) {
        ostringstream oss;
        oss << "[{\"COUNT(*)\":" << filtered.size() << "}]";
        return {true, "COUNT = " + to_string(filtered.size()), oss.str(), (int)filtered.size()};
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

    return {true, to_string(filtered.size()) + " row(s) returned.", oss.str(), (int)filtered.size()};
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
    if (!res.json_data.empty()) {
        oss << ",\"data\":" << res.json_data;
    }
    oss << "}";
    return oss.str();
}
