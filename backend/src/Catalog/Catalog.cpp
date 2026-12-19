#include "Catalog/Catalog.h"
#include <iostream>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <cstdint>

using namespace std;

namespace {
constexpr uint32_t CATALOG_MAGIC = 0x43415431;
constexpr uint32_t CATALOG_MAGIC_INDEXES = 0x43415432;

template <typename T>
bool read_number(istream& input, T& value) {
    return static_cast<bool>(input.read(reinterpret_cast<char*>(&value), sizeof(value)));
}

template <typename T>
void write_number(ostream& output, T value) {
    output.write(reinterpret_cast<const char*>(&value), sizeof(value));
}

bool read_name(istream& input, string& value) {
    uint32_t length = 0;
    if (!read_number(input, length) || length > 1024 * 1024) return false;
    value.resize(length);
    return static_cast<bool>(input.read(value.data(), length));
}

void write_name(ostream& output, const string& value) {
    write_number(output, static_cast<uint32_t>(value.size()));
    output.write(value.data(), value.size());
}

bool equal_non_null_fields(Field& left, Field& right) {
    if (left.get_is_null() || right.get_is_null() || left.get_field_type() != right.get_field_type()) return false;
    switch (left.get_field_type()) {
        case FieldType::TYPE_INT: return left.get_value_int() == right.get_value_int();
        case FieldType::TYPE_DOUBLE: return left.get_value_double() == right.get_value_double();
        case FieldType::TYPE_BOOL: return left.get_value_bool() == right.get_value_bool();
        case FieldType::TYPE_STRING: return left.get_value_string() == right.get_value_string();
    }
    return false;
}
}

Catalog::Catalog(string dir) : base_dir(std::move(dir)) {
    if (!base_dir.empty() && !filesystem::exists(base_dir)) {
        filesystem::create_directories(base_dir);
    }
    load_metadata();
}

bool Catalog::save_metadata() const {
    if (loading_metadata) return true;
    const filesystem::path path = filesystem::path(base_dir) / ".catalog";
    const filesystem::path temporary = filesystem::path(base_dir) / ".catalog.tmp";
    ofstream output(temporary, ios::binary | ios::trunc);
    if (!output) return false;
    write_number(output, CATALOG_MAGIC_INDEXES);
    write_number(output, static_cast<uint32_t>(tables.size()));
    for (const auto& entry : tables) {
        write_name(output, entry.first);
        vector<ColumnDef> columns = entry.second->get_schema().get_columns();
        write_number(output, static_cast<uint32_t>(columns.size()));
        for (const ColumnDef& column : columns) {
            write_name(output, column.name);
            write_number(output, static_cast<int32_t>(column.type));
            write_number(output, static_cast<uint8_t>(column.is_primary_key));
            write_number(output, static_cast<uint8_t>(column.is_nullable));
        }
        vector<ForeignKeyDef> keys = entry.second->get_schema().get_foreign_keys();
        write_number(output, static_cast<uint32_t>(keys.size()));
        for (const ForeignKeyDef& key : keys) {
            write_name(output, key.column_name);
            write_name(output, key.referenced_table);
            write_name(output, key.referenced_column);
        }
        auto indexes = entry.second->get_secondary_indexes();
        write_number(output, static_cast<uint32_t>(indexes.size()));
        for (const auto* index : indexes) {
            write_name(output, index->get_name());
            write_name(output, index->get_column());
        }
    }
    output.close();
    if (!output) return false;
    error_code error;
    filesystem::rename(temporary, path, error);
    return !error;
}

void Catalog::load_metadata() {
    const filesystem::path path = filesystem::path(base_dir) / ".catalog";
    if (!filesystem::exists(path)) return;
    ifstream input(path, ios::binary);
    uint32_t magic = 0, count = 0;
    if (!read_number(input, magic) || (magic != CATALOG_MAGIC && magic != CATALOG_MAGIC_INDEXES) ||
        !read_number(input, count) || count > 10000)
        throw runtime_error("Invalid catalog metadata: " + path.string());

    struct Definition {
        string name;
        vector<ColumnDef> columns;
        vector<ForeignKeyDef> keys;
        vector<pair<string, string>> indexes;
    };
    vector<Definition> definitions;
    for (uint32_t i = 0; i < count; ++i) {
        Definition definition;
        uint32_t column_count = 0, key_count = 0;
        if (!read_name(input, definition.name) || !read_number(input, column_count) || column_count > 10000)
            throw runtime_error("Invalid catalog table metadata");
        for (uint32_t j = 0; j < column_count; ++j) {
            ColumnDef column;
            int32_t type = 0;
            uint8_t primary = 0, nullable = 0;
            if (!read_name(input, column.name) || !read_number(input, type) ||
                !read_number(input, primary) || !read_number(input, nullable) || type < 0 || type > 3)
                throw runtime_error("Invalid catalog column metadata");
            column.type = static_cast<FieldType>(type);
            column.is_primary_key = primary != 0;
            column.is_nullable = nullable != 0;
            definition.columns.push_back(column);
        }
        if (!read_number(input, key_count) || key_count > 10000) throw runtime_error("Invalid catalog foreign key metadata");
        for (uint32_t j = 0; j < key_count; ++j) {
            ForeignKeyDef key;
            if (!read_name(input, key.column_name) || !read_name(input, key.referenced_table) ||
                !read_name(input, key.referenced_column)) throw runtime_error("Invalid catalog foreign key metadata");
            definition.keys.push_back(key);
        }
        if (magic == CATALOG_MAGIC_INDEXES) {
            uint32_t index_count = 0;
            if (!read_number(input, index_count) || index_count > 10000)
                throw runtime_error("Invalid catalog index metadata");
            for (uint32_t j = 0; j < index_count; ++j) {
                string name, column;
                if (!read_name(input, name) || !read_name(input, column))
                    throw runtime_error("Invalid catalog index metadata");
                definition.indexes.emplace_back(name, column);
            }
        }
        definitions.push_back(std::move(definition));
    }
    loading_metadata = true;
    while (!definitions.empty()) {
        bool progress = false;
        for (auto it = definitions.begin(); it != definitions.end();) {
            if (create_table(it->name, it->columns, it->keys)) {
                for (const auto& index : it->indexes) {
                    string error;
                    if (!create_index(index.first, it->name, index.second, error))
                        throw runtime_error("Cannot restore index: " + error);
                }
                it = definitions.erase(it);
                progress = true;
            } else ++it;
        }
        if (!progress) throw runtime_error("Catalog contains unresolved table references");
    }
    loading_metadata = false;
}

bool Catalog::create_table(const string& name, const vector<ColumnDef>& columns,
                           const vector<ForeignKeyDef>& foreign_keys) {
    if (table_exists(name)) {
        return false; // Table already exists
    }

    for (const ForeignKeyDef& fk : foreign_keys) {
        auto local = find_if(columns.begin(), columns.end(), [&](const ColumnDef& column) { return column.name == fk.column_name; });
        if (local == columns.end()) return false;
        ColumnDef target;
        if (fk.referenced_table == name) {
            auto found = find_if(columns.begin(), columns.end(), [&](const ColumnDef& column) { return column.name == fk.referenced_column; });
            if (found == columns.end()) return false;
            target = *found;
        } else {
            Table* referenced = get_table(fk.referenced_table);
            if (!referenced) return false;
            int target_index = referenced->get_schema().get_column_index(fk.referenced_column);
            if (target_index < 0) return false;
            target = referenced->get_schema().get_column(target_index);
        }
        if (!target.is_primary_key || target.type != FieldType::TYPE_INT || target.type != local->type) return false;
    }

    Schema schema(name, columns, foreign_keys);

    string db_path = base_dir.empty() ? (name + ".db") : (base_dir + "/" + name + ".db");
    auto dm = make_unique<DiskManager>(db_path);
    DiskManager* dm_ptr = dm.get();

    table_disk_managers[name] = std::move(dm);
    tables[name] = make_unique<Table>(schema, dm_ptr);
    Table* created = tables[name].get();
    created->set_constraint_validators(
        [this, name](const vector<Field>& fields, string& error) { return validate_record(name, fields, error); },
        [this, name](int key, const vector<Field>& fields, string& error) { return validate_update_record(name, key, fields, error); },
        [this, name](int key, string& error) { return validate_delete_record(name, key, error); });

    if (!save_metadata()) {
        tables.erase(name);
        table_disk_managers.erase(name);
        return false;
    }

    return true;
}

bool Catalog::drop_table(const string& name) {
    auto it = tables.find(name);
    if (it == tables.end()) {
        return false;
    }

    for (const auto& entry : tables) {
        if (entry.first == name) continue;
        for (const ForeignKeyDef& fk : entry.second->get_schema().get_foreign_keys()) {
            if (fk.referenced_table == name) return false;
        }
    }

    auto removed_table = tables.extract(it);
    if (!save_metadata()) {
        tables.insert(std::move(removed_table));
        return false;
    }
    removed_table = {};

    auto dm_it = table_disk_managers.find(name);
    if (dm_it != table_disk_managers.end()) {
        table_disk_managers.erase(dm_it);
    }

    string db_path = base_dir.empty() ? (name + ".db") : (base_dir + "/" + name + ".db");
    if (filesystem::exists(db_path)) {
        filesystem::remove(db_path);
    }

    return true;
}

Table* Catalog::get_table(const string& name) {
    auto it = tables.find(name);
    if (it != tables.end()) {
        return it->second.get();
    }
    return nullptr;
}

vector<string> Catalog::list_tables() const {
    vector<string> names;
    names.reserve(tables.size());
    for (const auto& pair : tables) {
        names.push_back(pair.first);
    }
    return names;
}

bool Catalog::table_exists(const string& name) const {
    return tables.find(name) != tables.end();
}

Table* Catalog::find_index_table(const string& name) {
    for (auto& entry : tables)
        if (entry.second->get_secondary_index(name)) return entry.second.get();
    return nullptr;
}

bool Catalog::create_index(const string& name, const string& table_name, const string& column, string& error) {
    if (name.empty() || name == "PRIMARY" || find_index_table(name)) {
        error = "Index name already exists or is reserved.";
        return false;
    }
    Table* table = get_table(table_name);
    if (!table) { error = "Table '" + table_name + "' does not exist."; return false; }
    if (!table->create_secondary_index(name, column, error)) return false;
    if (!save_metadata()) {
        table->drop_secondary_index(name);
        error = "Could not save index metadata.";
        return false;
    }
    return true;
}

bool Catalog::drop_index(const string& name, string& error) {
    Table* table = find_index_table(name);
    if (!table) { error = "Index '" + name + "' does not exist."; return false; }
    string column = table->get_secondary_index(name)->get_column();
    table->drop_secondary_index(name);
    if (!save_metadata()) {
        string ignored;
        table->create_secondary_index(name, column, ignored);
        error = "Could not save index metadata.";
        return false;
    }
    return true;
}

bool Catalog::validate_record(const string& table_name, const vector<Field>& fields, string& error) {
    Table* child = get_table(table_name);
    if (!child) { error = "Table '" + table_name + "' does not exist."; return false; }
    if (!child->get_schema().validate_tuple(Tuple(fields))) {
        error = "Record does not match the table schema.";
        return false;
    }
    for (const ForeignKeyDef& fk : child->get_schema().get_foreign_keys()) {
        int child_index = child->get_schema().get_column_index(fk.column_name);
        Table* parent = get_table(fk.referenced_table);
        if (child_index < 0 || child_index >= static_cast<int>(fields.size()) || !parent) {
            error = "Foreign key metadata is invalid for column '" + fk.column_name + "'.";
            return false;
        }
        Field child_value = fields[child_index];
        if (child_value.get_is_null()) continue;
        int parent_index = parent->get_schema().get_column_index(fk.referenced_column);
        if (parent_index < 0) { error = "Referenced column does not exist."; return false; }
        bool found = false;
        for (Tuple& row : parent->scan_all()) {
            Field parent_value = row.get_field(parent_index);
            Field candidate = child_value;
            if (equal_non_null_fields(parent_value, candidate)) { found = true; break; }
        }
        if (!found) {
            error = "Foreign key constraint failed: '" + fk.column_name + "' has no matching value in '" +
                    fk.referenced_table + "." + fk.referenced_column + "'.";
            return false;
        }
    }
    return true;
}

bool Catalog::insert_record(const string& table_name, const vector<Field>& fields, string& error) {
    Table* table = get_table(table_name);
    if (!table) { error = "Table '" + table_name + "' does not exist."; return false; }
    if (!table->insert_record(fields, &error)) {
        if (error.empty()) error = "Insert failed. Check types and primary-key uniqueness.";
        return false;
    }
    return true;
}

bool Catalog::validate_update_record(const string& table_name, int key, const vector<Field>& fields, string& error) {
    Table* table = get_table(table_name);
    if (!table) { error = "Table '" + table_name + "' does not exist."; return false; }
    Tuple old_tuple({});
    if (!table->search_by_key(key, old_tuple)) { error = "Record was not found."; return false; }
    if (!validate_record(table_name, fields, error)) return false;

    const int pk_index = table->get_schema().get_primary_key_index();
    vector<ColumnDef> columns = table->get_schema().get_columns();
    if (pk_index >= 0 && pk_index < static_cast<int>(fields.size())) {
        Field old_key = old_tuple.get_field(pk_index);
        Field new_key = fields[pk_index];
        if (!equal_non_null_fields(old_key, new_key)) {
            for (const auto& entry : tables) {
                for (const ForeignKeyDef& fk : entry.second->get_schema().get_foreign_keys()) {
                    if (fk.referenced_table != table_name || fk.referenced_column != columns[pk_index].name) continue;
                    int child_index = entry.second->get_schema().get_column_index(fk.column_name);
                    if (child_index < 0) continue;
                    for (Tuple& row : entry.second->scan_all()) {
                        Field child_value = row.get_field(child_index);
                        Field old_value = old_key;
                        if (equal_non_null_fields(child_value, old_value)) {
                            error = "Cannot change referenced key: rows in '" + entry.first + "' still reference it.";
                            return false;
                        }
                    }
                }
            }
        }
    }
    return true;
}

bool Catalog::validate_delete_record(const string& table_name, int key, string& error) {
    Table* parent = get_table(table_name);
    if (!parent) { error = "Table '" + table_name + "' does not exist."; return false; }
    Tuple old_tuple({});
    if (!parent->search_by_key(key, old_tuple)) { error = "Record was not found."; return false; }
    const int pk_index = parent->get_schema().get_primary_key_index();
    vector<ColumnDef> columns = parent->get_schema().get_columns();
    if (pk_index >= 0) {
        Field old_value = old_tuple.get_field(pk_index);
        for (const auto& entry : tables) {
            for (const ForeignKeyDef& fk : entry.second->get_schema().get_foreign_keys()) {
                if (fk.referenced_table != table_name || fk.referenced_column != columns[pk_index].name) continue;
                int child_index = entry.second->get_schema().get_column_index(fk.column_name);
                if (child_index < 0) continue;
                for (Tuple& row : entry.second->scan_all()) {
                    Field child_value = row.get_field(child_index);
                    Field target_value = old_value;
                    if (equal_non_null_fields(child_value, target_value)) {
                        error = "Cannot delete referenced row: rows in '" + entry.first + "' still reference it.";
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

bool Catalog::update_record(const string& table_name, int key, const vector<Field>& fields, string& error) {
    Table* table = get_table(table_name);
    if (!table) { error = "Table '" + table_name + "' does not exist."; return false; }
    if (!table->update_record(key, fields, &error)) { if (error.empty()) error = "Update failed."; return false; }
    return true;
}

bool Catalog::delete_record(const string& table_name, int key, string& error) {
    Table* table = get_table(table_name);
    if (!table) { error = "Table '" + table_name + "' does not exist."; return false; }
    if (!table->delete_record(key, &error)) { if (error.empty()) error = "Delete failed."; return false; }
    return true;
}

string Catalog::to_json() const {
    ostringstream oss;
    oss << "{\"tables\":[";
    bool first = true;
    for (const auto& pair : tables) {
        if (!first) oss << ",";
        first = false;
        oss << pair.second->schema_to_json();
    }
    oss << "]}";
    return oss.str();
}
