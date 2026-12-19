#include "Catalog/Table.h"
#include <iostream>
#include <unordered_map>
#include <unordered_set>
#include <sstream>

using namespace std;

Table::Table(Schema schema, DiskManager* dm, size_t buffer_pool_size)
    : schema(std::move(schema)), disk_manager(dm), buffer_pool_size(buffer_pool_size) {
    if (disk_manager != nullptr) {
        buffer_pool = make_unique<BufferPoolManager>(buffer_pool_size, disk_manager);
        Page* init_page = buffer_pool->new_page(&current_page_id);
        if (init_page) {
            page_ids.push_back(current_page_id);
            buffer_pool->unpin_page(current_page_id, true);
        }
    }
}

int Table::extract_primary_key(const vector<Field>& fields) {
    int pk_idx = schema.get_primary_key_index();
    if (pk_idx >= 0 && pk_idx < (int)fields.size()) {
        Field f = fields[pk_idx];
        if (f.get_field_type() == FieldType::TYPE_INT) {
            return f.get_value_int();
        }
    }
    // Fallback: auto-generated record ID
    return record_count + 1;
}

bool Table::insert_record(const vector<Field>& fields, string* error_out) {
    Tuple tuple(fields);
    if (!schema.validate_tuple(tuple)) {
        return false;
    }
    if (!restoring_records && record_validator) {
        string local_error;
        string& error = error_out ? *error_out : local_error;
        if (!record_validator(fields, error)) return false;
    }

    int pk = extract_primary_key(fields);

    // Enforce primary key uniqueness via B+ Tree
    RID existing_rid;
    if (primary_index.search(pk, existing_rid)) {
        return false; // Duplicate primary key
    }

    if (current_page_id == -1) {
        Page* np = buffer_pool->new_page(&current_page_id);
        if (np) {
            page_ids.push_back(current_page_id);
            buffer_pool->unpin_page(current_page_id, true);
        }
    }

    // Read current page from buffer pool
    Page* page = buffer_pool->fetch_page(current_page_id);
    if (!page) return false;

    int slot_num = page->insert_tuple(tuple);

    // If current page is full, allocate a new page in buffer pool
    if (slot_num == -1) {
        buffer_pool->unpin_page(current_page_id, false);

        int new_pid = -1;
        Page* new_page = buffer_pool->new_page(&new_pid);
        if (!new_page) return false;

        current_page_id = new_pid;
        page_ids.push_back(current_page_id);

        slot_num = new_page->insert_tuple(tuple);
        if (slot_num == -1) {
            buffer_pool->unpin_page(current_page_id, false);
            return false; // Tuple exceeds page size
        }
        buffer_pool->unpin_page(current_page_id, true);
    } else {
        buffer_pool->unpin_page(current_page_id, true);
    }

    // Insert into B+ Tree index
    RID rid{current_page_id, slot_num};
    primary_index.insert(pk, rid);

    record_count++;
    statistics_valid = false;
    return true;
}

const TableStatistics& Table::get_statistics() {
    if (statistics_valid) return statistics_cache;

    TableStatistics fresh;
    vector<ColumnDef> columns = schema.get_columns();
    fresh.columns.resize(columns.size());
    vector<unordered_set<string>> distinct(columns.size());
    vector<bool> has_numeric(columns.size(), false);

    for (Tuple& tuple : scan_all()) {
        vector<Field> fields = tuple.get_tuple_fields();
        for (size_t index = 0; index < fields.size() && index < columns.size(); ++index) {
            Field& field = fields[index];
            if (field.get_is_null()) continue;

            string value;
            double numeric = 0;
            if (columns[index].type == FieldType::TYPE_INT) {
                numeric = field.get_value_int();
                value = to_string(field.get_value_int());
            } else if (columns[index].type == FieldType::TYPE_DOUBLE) {
                numeric = field.get_value_double();
                value = to_string(field.get_value_double());
            } else if (columns[index].type == FieldType::TYPE_BOOL) {
                value = field.get_value_bool() ? "true" : "false";
            } else {
                value = field.get_value_string();
            }

            distinct[index].insert(value);
            if (columns[index].type == FieldType::TYPE_INT ||
                columns[index].type == FieldType::TYPE_DOUBLE) {
                ColumnStatistics& column_stats = fresh.columns[index];
                if (!has_numeric[index]) {
                    column_stats.minimum = numeric;
                    column_stats.maximum = numeric;
                    has_numeric[index] = true;
                } else {
                    column_stats.minimum = min(column_stats.minimum, numeric);
                    column_stats.maximum = max(column_stats.maximum, numeric);
                }
            }
        }
        ++fresh.row_count;
    }

    for (size_t index = 0; index < fresh.columns.size(); ++index) {
        fresh.columns[index].distinct_values = distinct[index].size();
        fresh.columns[index].has_numeric_values = has_numeric[index];
    }
    statistics_cache = std::move(fresh);
    statistics_valid = true;
    return statistics_cache;
}

bool Table::search_by_key(int key, Tuple& result) {
    RID rid;
    if (!primary_index.search(key, rid)) {
        return false;
    }

    Page* page = buffer_pool->fetch_page(rid.page_id);
    if (!page) return false;

    bool ok = page->get_tuple(rid.slot_num, result);
    buffer_pool->unpin_page(rid.page_id, false);
    return ok;
}

vector<Tuple> Table::range_search(int low_key, int high_key) {
    vector<Tuple> results;
    vector<RID> rids = primary_index.range_search(low_key, high_key);

    for (const auto& rid : rids) {
        Page* page = buffer_pool->fetch_page(rid.page_id);
        if (page) {
            Tuple t({});
            if (page->get_tuple(rid.slot_num, t)) {
                results.push_back(t);
            }
            buffer_pool->unpin_page(rid.page_id, false);
        }
    }

    return results;
}

vector<Tuple> Table::range_search(int low_key, int high_key, size_t limit, size_t& total_count) {
    vector<Tuple> results;
    vector<RID> rids = primary_index.range_search(low_key, high_key, limit, total_count);
    results.reserve(rids.size());
    for (const auto& rid : rids) {
        Page* page = buffer_pool->fetch_page(rid.page_id);
        if (page) {
            Tuple tuple({});
            if (page->get_tuple(rid.slot_num, tuple)) results.push_back(tuple);
            buffer_pool->unpin_page(rid.page_id, false);
        }
    }
    return results;
}

bool Table::delete_record(int key, string* error_out) {
    if (!restoring_records && delete_validator) {
        string local_error;
        string& error = error_out ? *error_out : local_error;
        if (!delete_validator(key, error)) return false;
    }
    RID rid;
    if (!primary_index.search(key, rid)) {
        return false;
    }

    Page* page = buffer_pool->fetch_page(rid.page_id);
    if (!page) return false;

    bool ok = page->delete_tuple(rid.slot_num);
    buffer_pool->unpin_page(rid.page_id, ok);

    if (ok) {
        primary_index.remove(key);
        record_count--;
        statistics_valid = false;
        return true;
    }
    return false;
}

bool Table::update_record(int key, const vector<Field>& new_fields, string* error_out) {
    Tuple new_tuple(new_fields);
    if (!schema.validate_tuple(new_tuple)) {
        return false;
    }
    if (!restoring_records && update_validator) {
        string local_error;
        string& error = error_out ? *error_out : local_error;
        if (!update_validator(key, new_fields, error)) return false;
    }

    RID rid;
    if (!primary_index.search(key, rid)) {
        return false;
    }

    const int primary_key_index = schema.get_primary_key_index();
    int new_key = key;
    if (primary_key_index >= 0 && primary_key_index < static_cast<int>(new_fields.size())) {
        Field new_primary_key = new_fields[primary_key_index];
        if (new_primary_key.get_is_null() ||
            new_primary_key.get_field_type() != FieldType::TYPE_INT) return false;
        new_key = new_primary_key.get_value_int();
        RID duplicate_rid;
        if (new_key != key && primary_index.search(new_key, duplicate_rid)) return false;
    }

    Page* page = buffer_pool->fetch_page(rid.page_id);
    if (!page) return false;

    int new_slot = page->update_tuple(rid.slot_num, new_tuple);
    buffer_pool->unpin_page(rid.page_id, new_slot >= 0);

    if (new_slot < 0) {
        return false;
    }

    if (new_key != key || new_slot != rid.slot_num) {
        primary_index.remove(key);
        primary_index.insert(new_key, RID{rid.page_id, new_slot});
    }

    statistics_valid = false;

    return true;
}

vector<Tuple> Table::scan_all() {
    vector<Tuple> results;
    for (int pid : page_ids) {
        Page* page = buffer_pool->fetch_page(pid);
        if (page) {
            int total_slots = page->get_total_slots();
            for (int slot = 0; slot < total_slots; slot++) {
                Tuple t({});
                if (page->get_tuple(slot, t)) {
                    results.push_back(t);
                }
            }
            buffer_pool->unpin_page(pid, false);
        }
    }
    return results;
}

static string field_to_json_val(Field& f) {
    if (f.get_is_null()) return "null";
    switch (f.get_field_type()) {
        case FieldType::TYPE_INT:
            return to_string(f.get_value_int());
        case FieldType::TYPE_DOUBLE:
            return to_string(f.get_value_double());
        case FieldType::TYPE_BOOL:
            return f.get_value_bool() ? "true" : "false";
        case FieldType::TYPE_STRING: {
            string s = f.get_value_string();
            // Basic escape
            string res = "\"";
            for (char c : s) {
                if (c == '"') res += "\\\"";
                else if (c == '\\') res += "\\\\";
                else if (c == '\n') res += "\\n";
                else if (c == '\r') res += "\\r";
                else if (c == '\t') res += "\\t";
                else if (c == '\b') res += "\\b";
                else if (c == '\f') res += "\\f";
                else res += c;
            }
            res += "\"";
            return res;
        }
        default:
            return "null";
    }
}

static string decode_json_string(const string& value) {
    string decoded;
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 >= value.size()) {
            decoded += value[i];
            continue;
        }
        char escaped = value[++i];
        if (escaped == '"' || escaped == '\\' || escaped == '/') decoded += escaped;
        else if (escaped == 'n') decoded += '\n';
        else if (escaped == 'r') decoded += '\r';
        else if (escaped == 't') decoded += '\t';
        else if (escaped == 'b') decoded += '\b';
        else if (escaped == 'f') decoded += '\f';
        else decoded += escaped;
    }
    return decoded;
}

string Table::records_to_json() {
    vector<Tuple> records = scan_all();
    vector<ColumnDef> cols = schema.get_columns();

    ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < records.size(); i++) {
        if (i > 0) oss << ",";
        oss << "{";
        vector<Field> fields = records[i].get_tuple_fields();
        for (size_t c = 0; c < cols.size() && c < fields.size(); c++) {
            if (c > 0) oss << ",";
            oss << "\"" << cols[c].name << "\":" << field_to_json_val(fields[c]);
        }
        oss << "}";
    }
    oss << "]";
    return oss.str();
}

string Table::records_to_json(size_t offset, size_t limit) {
    vector<ColumnDef> cols = schema.get_columns();
    ostringstream oss;
    oss << "[";
    size_t active_index = 0;
    size_t emitted = 0;
    bool first = true;
    bool page_full = false;
    for (int page_id : page_ids) {
        Page* page = buffer_pool->fetch_page(page_id);
        if (!page) continue;
        for (int slot = 0; slot < page->get_total_slots(); ++slot) {
            Tuple tuple({});
            if (!page->get_tuple(slot, tuple)) continue;
            if (active_index++ < offset) continue;
            if (limit && emitted >= limit) {
                page_full = true;
                break;
            }
            if (!first) oss << ",";
            first = false;
            oss << "{";
            vector<Field> fields = tuple.get_tuple_fields();
            for (size_t column = 0; column < cols.size() && column < fields.size(); ++column) {
                if (column) oss << ",";
                oss << "\"" << cols[column].name << "\":" << field_to_json_val(fields[column]);
            }
            oss << "}";
            ++emitted;
        }
        buffer_pool->unpin_page(page_id, false);
        if (page_full || (limit && emitted >= limit)) break;
    }
    oss << "]";
    return oss.str();
}

string Table::schema_to_json() {
    vector<ColumnDef> cols = schema.get_columns();
    ostringstream oss;
    oss << "{\"table_name\":\"" << schema.get_table_name() << "\","
        << "\"record_count\":" << record_count << ","
        << "\"columns\":[";
    string pk_col = "";
    for (size_t i = 0; i < cols.size(); i++) {
        if (i > 0) oss << ",";
        string type_str;
        switch (cols[i].type) {
            case FieldType::TYPE_INT: type_str = "INT"; break;
            case FieldType::TYPE_DOUBLE: type_str = "DOUBLE"; break;
            case FieldType::TYPE_BOOL: type_str = "BOOL"; break;
            case FieldType::TYPE_STRING: type_str = "STRING"; break;
            default: type_str = "UNKNOWN"; break;
        }
        if (cols[i].is_primary_key) pk_col = cols[i].name;
        oss << "{\"name\":\"" << cols[i].name << "\","
            << "\"type\":\"" << type_str << "\","
            << "\"is_primary_key\":" << (cols[i].is_primary_key ? "true" : "false") << ","
            << "\"is_nullable\":" << (cols[i].is_nullable ? "true" : "false") << "}";
    }
    oss << "],";
    oss << "\"indexes\":[";
    if (!pk_col.empty()) {
        oss << "{\"name\":\"PRIMARY\","
            << "\"type\":\"B+ Tree\","
            << "\"column\":\"" << pk_col << "\","
            << "\"is_primary\":true,"
            << "\"order\":4,"
            << "\"height\":" << primary_index.get_height() << "}";
    }
    oss << "],";
    oss << "\"foreign_keys\":[";
    const vector<ForeignKeyDef> foreign_keys = schema.get_foreign_keys();
    for (size_t i = 0; i < foreign_keys.size(); ++i) {
        if (i) oss << ",";
        oss << "{\"column\":\"" << foreign_keys[i].column_name
            << "\",\"referenced_table\":\"" << foreign_keys[i].referenced_table
            << "\",\"referenced_column\":\"" << foreign_keys[i].referenced_column << "\"}";
    }
    oss << "]";
    oss << "}";
    return oss.str();
}

string Table::get_tree_json() {
    return primary_index.to_json();
}

string Table::get_tree_json(int max_depth) {
    return primary_index.to_json_limited(max_depth);
}

string Table::get_tree_subtree_json(const vector<int>& path, int max_depth) {
    return primary_index.to_json_subtree(path, max_depth);
}

string Table::get_tree_path_json(int key) {
    return primary_index.to_json_path_for_key(key);
}

string Table::get_tree_range_json(int low, int high) {
    return primary_index.to_json_range(low, high);
}

// Simple JSON parser for import: parses array of flat objects `[{"col1": val, ...}, ...]`
int Table::import_json(const string& json_str) {
    int imported = 0;
    vector<ColumnDef> cols = schema.get_columns();

    size_t pos = 0;
    while ((pos = json_str.find('{', pos)) != string::npos) {
        size_t end_pos = pos + 1;
        bool in_string = false;
        bool escaped = false;
        for (; end_pos < json_str.size(); ++end_pos) {
            char current = json_str[end_pos];
            if (escaped) {
                escaped = false;
            } else if (in_string && current == '\\') {
                escaped = true;
            } else if (current == '"') {
                in_string = !in_string;
            } else if (!in_string && current == '}') {
                break;
            }
        }
        if (end_pos >= json_str.size()) break;

        string obj_str = json_str.substr(pos + 1, end_pos - pos - 1);
        pos = end_pos + 1;

        vector<Field> fields;
        bool valid_obj = true;

        for (const auto& col : cols) {
            string key_pattern = "\"" + col.name + "\"";
            size_t key_pos = obj_str.find(key_pattern);
            if (key_pos == string::npos) {
                if (col.is_nullable) {
                    fields.emplace_back(col.type);
                    continue;
                } else {
                    valid_obj = false;
                    break;
                }
            }

            size_t colon_pos = obj_str.find(':', key_pos + key_pattern.size());
            if (colon_pos == string::npos) { valid_obj = false; break; }

            size_t val_start = obj_str.find_first_not_of(" \t\r\n", colon_pos + 1);
            if (val_start == string::npos) { valid_obj = false; break; }

            if (obj_str.compare(val_start, 4, "null") == 0) {
                if (!col.is_nullable) { valid_obj = false; break; }
                fields.emplace_back(col.type);
                continue;
            }

            if (col.type == FieldType::TYPE_STRING) {
                if (obj_str[val_start] == '"') {
                    size_t quote_end = val_start + 1;
                    bool string_escape = false;
                    for (; quote_end < obj_str.size(); ++quote_end) {
                        char current = obj_str[quote_end];
                        if (string_escape) string_escape = false;
                        else if (current == '\\') string_escape = true;
                        else if (current == '"') break;
                    }
                    if (quote_end >= obj_str.size()) { valid_obj = false; break; }
                    string val = decode_json_string(obj_str.substr(val_start + 1, quote_end - val_start - 1));
                    fields.emplace_back(FieldType::TYPE_STRING, val.c_str());
                } else {
                    valid_obj = false; break;
                }
            } else if (col.type == FieldType::TYPE_INT) {
                size_t val_end = obj_str.find_first_of(",} \t\r\n", val_start);
                string num_str = obj_str.substr(val_start, (val_end == string::npos ? obj_str.size() : val_end) - val_start);
                int val = stoi(num_str);
                fields.emplace_back(FieldType::TYPE_INT, val);
            } else if (col.type == FieldType::TYPE_DOUBLE) {
                size_t val_end = obj_str.find_first_of(",} \t\r\n", val_start);
                string num_str = obj_str.substr(val_start, (val_end == string::npos ? obj_str.size() : val_end) - val_start);
                double val = stod(num_str);
                fields.emplace_back(FieldType::TYPE_DOUBLE, val);
            } else if (col.type == FieldType::TYPE_BOOL) {
                bool val = (obj_str.compare(val_start, 4, "true") == 0);
                fields.emplace_back(FieldType::TYPE_BOOL, val);
            }
        }

        if (valid_obj && fields.size() == cols.size()) {
            if (insert_record(fields)) {
                imported++;
            }
        }
    }

    return imported;
}

bool Table::flush_storage() {
    if (!buffer_pool || !disk_manager) return false;
    buffer_pool->flush_all_pages();
    return disk_manager->sync();
}

bool Table::replace_records_json(const string& records_json) {
    if (!disk_manager) return false;

    struct RestoreGuard {
        bool& flag;
        explicit RestoreGuard(bool& value) : flag(value) { flag = true; }
        ~RestoreGuard() { flag = false; }
    } restore_guard(restoring_records);

    buffer_pool.reset();
    if (!disk_manager->reset()) return false;
    primary_index.clear();
    page_ids.clear();
    current_page_id = -1;
    record_count = 0;
    statistics_valid = false;

    buffer_pool = make_unique<BufferPoolManager>(buffer_pool_size, disk_manager);
    Page* first_page = buffer_pool->new_page(&current_page_id);
    if (!first_page) return false;
    page_ids.push_back(current_page_id);
    buffer_pool->unpin_page(current_page_id, true);

    if (!records_json.empty() && records_json != "[]") {
        import_json(records_json);
    }
    return flush_storage();
}
