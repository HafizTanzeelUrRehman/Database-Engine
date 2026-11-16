#include "Catalog/Table.h"
#include <iostream>
#include <unordered_map>
#include <sstream>

using namespace std;

Table::Table(Schema schema, DiskManager* dm, size_t buffer_pool_size)
    : schema(std::move(schema)), disk_manager(dm) {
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

bool Table::insert_record(const vector<Field>& fields) {
    Tuple tuple(fields);
    if (!schema.validate_tuple(tuple)) {
        return false;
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
    return true;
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

bool Table::delete_record(int key) {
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
        return true;
    }
    return false;
}

bool Table::update_record(int key, const vector<Field>& new_fields) {
    Tuple new_tuple(new_fields);
    if (!schema.validate_tuple(new_tuple)) {
        return false;
    }

    RID rid;
    if (!primary_index.search(key, rid)) {
        return false;
    }

    Page* page = buffer_pool->fetch_page(rid.page_id);
    if (!page) return false;

    int new_slot = page->update_tuple(rid.slot_num, new_tuple);
    buffer_pool->unpin_page(rid.page_id, new_slot >= 0);

    if (new_slot < 0) {
        return false;
    }

    if (new_slot != rid.slot_num) {
        primary_index.remove(key);
        primary_index.insert(key, RID{rid.page_id, new_slot});
    }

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
                else res += c;
            }
            res += "\"";
            return res;
        }
        default:
            return "null";
    }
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
    oss << "\"foreign_keys\":[]";
    oss << "}";
    return oss.str();
}

string Table::get_tree_json() {
    return primary_index.to_json();
}

// Simple JSON parser for import: parses array of flat objects `[{"col1": val, ...}, ...]`
int Table::import_json(const string& json_str) {
    int imported = 0;
    vector<ColumnDef> cols = schema.get_columns();

    size_t pos = 0;
    while ((pos = json_str.find('{', pos)) != string::npos) {
        size_t end_pos = json_str.find('}', pos);
        if (end_pos == string::npos) break;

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

            if (col.type == FieldType::TYPE_STRING) {
                if (obj_str[val_start] == '"') {
                    size_t quote_end = obj_str.find('"', val_start + 1);
                    if (quote_end == string::npos) { valid_obj = false; break; }
                    string val = obj_str.substr(val_start + 1, quote_end - val_start - 1);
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
