#pragma once

#include <string>
#include <vector>
#include "Storage/Page/Field.h"
#include "Storage/Page/Tuple.h"

using namespace std;

struct ColumnDef {
    string name;          // column name like "id", "name", "age"
    FieldType type;       // from existing Field.h
    bool is_primary_key;  // for indexing
    bool is_nullable;
};

struct ForeignKeyDef {
    string column_name;
    string referenced_table;
    string referenced_column;
};

class Schema {
    string table_name;
    vector<ColumnDef> columns;
    vector<ForeignKeyDef> foreign_keys;
public:
    Schema(string name, vector<ColumnDef> cols, vector<ForeignKeyDef> fks = {});

    int get_column_index(const string& col_name);
    ColumnDef get_column(int index);
    FieldType get_column_type(const string& col_name);
    int get_primary_key_index();  // returns index of PK column
    int get_num_columns();
    string get_table_name();
    vector<ColumnDef> get_columns();
    vector<ForeignKeyDef> get_foreign_keys();

    // Validate a tuple matches this schema
    bool validate_tuple(const Tuple& tuple);

    // Serialize/deserialize schema for catalog persistence
    void serialize(char* buffer);
    static Schema deserialize(char* buffer);
};
