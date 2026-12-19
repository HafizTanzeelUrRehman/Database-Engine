#include "Catalog/Schema.h"
#include <cstring>
#include <stdexcept>

Schema::Schema(string name, vector<ColumnDef> cols, vector<ForeignKeyDef> fks)
    : table_name(std::move(name)), columns(std::move(cols)), foreign_keys(std::move(fks)) {}

int Schema::get_column_index(const string& col_name) {
    for (int i = 0; i < (int)columns.size(); i++) {
        if (columns[i].name == col_name) return i;
    }
    return -1;  // not found
}

ColumnDef Schema::get_column(int index) {
    if (index < 0 || index >= (int)columns.size()) {
        throw out_of_range("Column index out of range");
    }
    return columns[index];
}

FieldType Schema::get_column_type(const string& col_name) {
    int idx = get_column_index(col_name);
    if (idx < 0) throw runtime_error("Column not found: " + col_name);
    return columns[idx].type;
}

int Schema::get_primary_key_index() {
    for (int i = 0; i < (int)columns.size(); i++) {
        if (columns[i].is_primary_key) return i;
    }
    return -1;  // no primary key
}

int Schema::get_num_columns() {
    return (int)columns.size();
}

string Schema::get_table_name() {
    return table_name;
}

vector<ColumnDef> Schema::get_columns() {
    return columns;
}

vector<ForeignKeyDef> Schema::get_foreign_keys() {
    return foreign_keys;
}

bool Schema::validate_tuple(const Tuple& tuple) {
    // Need non-const access to Tuple methods (they aren't const-qualified)
    Tuple& t = const_cast<Tuple&>(tuple);
    vector<Field> fields = t.get_tuple_fields();

    if ((int)fields.size() != (int)columns.size()) {
        return false;
    }

    for (int i = 0; i < (int)columns.size(); i++) {
        // Check type match
        if (fields[i].get_field_type() != columns[i].type) {
            return false;
        }
        // Check nullable constraint
        if (!columns[i].is_nullable && fields[i].get_is_null()) {
            return false;
        }
    }
    return true;
}

// Serialization format:
// [table_name_len(int)][table_name(chars)][num_cols(int)]
// For each column: [name_len(int)][name(chars)][type(int)][is_pk(bool)][is_nullable(bool)]
void Schema::serialize(char* buffer) {
    int offset = 0;

    // Table name
    int name_len = (int)table_name.size();
    memcpy(buffer + offset, &name_len, sizeof(int));
    offset += sizeof(int);
    memcpy(buffer + offset, table_name.c_str(), name_len);
    offset += name_len;

    // Number of columns
    int num_cols = (int)columns.size();
    memcpy(buffer + offset, &num_cols, sizeof(int));
    offset += sizeof(int);

    // Each column
    for (auto& col : columns) {
        int col_name_len = (int)col.name.size();
        memcpy(buffer + offset, &col_name_len, sizeof(int));
        offset += sizeof(int);
        memcpy(buffer + offset, col.name.c_str(), col_name_len);
        offset += col_name_len;

        int type_val = static_cast<int>(col.type);
        memcpy(buffer + offset, &type_val, sizeof(int));
        offset += sizeof(int);

        memcpy(buffer + offset, &col.is_primary_key, sizeof(bool));
        offset += sizeof(bool);

        memcpy(buffer + offset, &col.is_nullable, sizeof(bool));
        offset += sizeof(bool);
    }
}

Schema Schema::deserialize(char* buffer) {
    int offset = 0;

    // Table name
    int name_len;
    memcpy(&name_len, buffer + offset, sizeof(int));
    offset += sizeof(int);
    string tname(buffer + offset, name_len);
    offset += name_len;

    // Number of columns
    int num_cols;
    memcpy(&num_cols, buffer + offset, sizeof(int));
    offset += sizeof(int);

    vector<ColumnDef> cols;
    for (int i = 0; i < num_cols; i++) {
        ColumnDef col;

        int col_name_len;
        memcpy(&col_name_len, buffer + offset, sizeof(int));
        offset += sizeof(int);
        col.name = string(buffer + offset, col_name_len);
        offset += col_name_len;

        int type_val;
        memcpy(&type_val, buffer + offset, sizeof(int));
        offset += sizeof(int);
        col.type = static_cast<FieldType>(type_val);

        memcpy(&col.is_primary_key, buffer + offset, sizeof(bool));
        offset += sizeof(bool);

        memcpy(&col.is_nullable, buffer + offset, sizeof(bool));
        offset += sizeof(bool);

        cols.push_back(col);
    }

    return Schema(tname, cols);
}
