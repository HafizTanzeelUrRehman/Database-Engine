#include "Catalog/Catalog.h"
#include <iostream>
#include <cassert>
#include <filesystem>

using namespace std;

void test_table_crud() {
    cout << "--- Test 1: Table Schema & CRUD ---" << endl;
    
    // Clean up old test db file if exists
    if (filesystem::exists("students.db")) {
        filesystem::remove("students.db");
    }

    Catalog catalog(".");

    vector<ColumnDef> columns = {
        {"id",   FieldType::TYPE_INT,    true,  false}, // PK
        {"name", FieldType::TYPE_STRING, false, false},
        {"age",  FieldType::TYPE_INT,    false, false},
        {"gpa",  FieldType::TYPE_DOUBLE, false, false}
    };

    assert(catalog.create_table("students", columns));
    assert(catalog.table_exists("students"));
    assert(!catalog.create_table("students", columns)); // Duplicate table fails

    Table* table = catalog.get_table("students");
    assert(table != nullptr);

    // Insert 5 records
    vector<Field> r1 = {
        Field(FieldType::TYPE_INT, 101),
        Field(FieldType::TYPE_STRING, "Alice"),
        Field(FieldType::TYPE_INT, 20),
        Field(FieldType::TYPE_DOUBLE, 3.85)
    };
    vector<Field> r2 = {
        Field(FieldType::TYPE_INT, 102),
        Field(FieldType::TYPE_STRING, "Bob"),
        Field(FieldType::TYPE_INT, 21),
        Field(FieldType::TYPE_DOUBLE, 3.40)
    };
    vector<Field> r3 = {
        Field(FieldType::TYPE_INT, 103),
        Field(FieldType::TYPE_STRING, "Charlie"),
        Field(FieldType::TYPE_INT, 22),
        Field(FieldType::TYPE_DOUBLE, 3.90)
    };
    vector<Field> r4 = {
        Field(FieldType::TYPE_INT, 104),
        Field(FieldType::TYPE_STRING, "Diana"),
        Field(FieldType::TYPE_INT, 19),
        Field(FieldType::TYPE_DOUBLE, 3.75)
    };

    assert(table->insert_record(r1));
    assert(table->insert_record(r2));
    assert(table->insert_record(r3));
    assert(table->insert_record(r4));
    assert(table->get_record_count() == 4);

    // Duplicate primary key check (should fail)
    assert(!table->insert_record(r1));

    // Search by key
    Tuple found({});
    assert(table->search_by_key(102, found));
    vector<Field> found_fields = found.get_tuple_fields();
    assert(found_fields[1].get_value_string() == "Bob");
    assert(found_fields[2].get_value_int() == 21);

    // Search non-existent key
    Tuple missing({});
    assert(!table->search_by_key(999, missing));

    // Range search: 102 to 104
    vector<Tuple> range_res = table->range_search(102, 104);
    assert(range_res.size() == 3);

    // Update record 102 (change Bob's GPA to 3.95 and age to 22)
    vector<Field> r2_updated = {
        Field(FieldType::TYPE_INT, 102),
        Field(FieldType::TYPE_STRING, "Bob"),
        Field(FieldType::TYPE_INT, 22),
        Field(FieldType::TYPE_DOUBLE, 3.95)
    };
    assert(table->update_record(102, r2_updated));
    assert(table->search_by_key(102, found));
    assert(found.get_tuple_fields()[2].get_value_int() == 22);

    // Delete record 103
    assert(table->delete_record(103));
    assert(!table->search_by_key(103, found));
    assert(table->get_record_count() == 3);

    // Full table scan
    vector<Tuple> all = table->scan_all();
    assert(all.size() == 3);

    // JSON export
    string json_records = table->records_to_json();
    assert(json_records.find("Alice") != string::npos);
    assert(json_records.find("Bob") != string::npos);
    assert(json_records.find("Charlie") == string::npos); // deleted
    cout << "Exported records JSON:" << endl << json_records << endl;

    // Tree visualization JSON
    string tree_json = table->get_tree_json();
    assert(!tree_json.empty());
    cout << "Exported Tree JSON:" << endl << tree_json << endl;

    cout << "Passed!" << endl;
}

void test_json_import() {
    cout << "--- Test 2: JSON Import ---" << endl;
    if (filesystem::exists("products.db")) {
        filesystem::remove("products.db");
    }

    Catalog catalog(".");
    vector<ColumnDef> columns = {
        {"id",    FieldType::TYPE_INT,    true,  false},
        {"title", FieldType::TYPE_STRING, false, false},
        {"price", FieldType::TYPE_DOUBLE, false, false}
    };
    assert(catalog.create_table("products", columns));
    Table* table = catalog.get_table("products");

    string json_data = R"([
        {"id": 1, "title": "Laptop", "price": 999.99},
        {"id": 2, "title": "Mouse", "price": 25.50},
        {"id": 3, "title": "Keyboard", "price": 75.00}
    ])";

    int imported = table->import_json(json_data);
    assert(imported == 3);
    assert(table->get_record_count() == 3);

    Tuple found({});
    assert(table->search_by_key(2, found));
    assert(found.get_tuple_fields()[1].get_value_string() == "Mouse");

    cout << "Passed! Successfully imported " << imported << " records from JSON." << endl;
}

int main() {
    cout << "Running Catalog & Table Unit Tests..." << endl;
    test_table_crud();
    test_json_import();
    cout << "ALL CATALOG & TABLE TESTS PASSED SUCCESSFULLY!" << endl;
    return 0;
}
