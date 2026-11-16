#include "Catalog/DatabaseManager.h"
#include <iostream>
#include <sstream>
#include <filesystem>
#include <algorithm>

using namespace std;

DatabaseManager::DatabaseManager(string dir) : base_dir(std::move(dir)) {
    if (!filesystem::exists(base_dir)) {
        filesystem::create_directories(base_dir);
    }

    // Scan for existing schema subdirectories
    for (const auto& entry : filesystem::directory_iterator(base_dir)) {
        if (entry.is_directory()) {
            string schema_name = entry.path().filename().string();
            catalogs[schema_name] = make_unique<Catalog>(entry.path().string());
        }
    }

    // Ensure standard sample databases & schemas are registered
    init_sample_databases();

    if (active_schema.empty() || !schema_exists(active_schema)) {
        active_schema = catalogs.empty() ? "" : catalogs.begin()->first;
        if (schema_exists("test")) active_schema = "test";
    }
}

bool DatabaseManager::create_schema(const string& name) {
    if (name.empty() || schema_exists(name)) {
        return false;
    }

    // Ensure directory exists
    string schema_path = base_dir + "/" + name;
    if (!filesystem::exists(schema_path)) {
        filesystem::create_directories(schema_path);
    }

    catalogs[name] = make_unique<Catalog>(schema_path);
    if (active_schema.empty()) {
        active_schema = name;
    }
    return true;
}

bool DatabaseManager::drop_schema(const string& name) {
    auto it = catalogs.find(name);
    if (it == catalogs.end()) {
        return false;
    }

    catalogs.erase(it);

    string schema_path = base_dir + "/" + name;
    if (filesystem::exists(schema_path)) {
        filesystem::remove_all(schema_path);
    }

    if (active_schema == name) {
        active_schema = catalogs.empty() ? "" : catalogs.begin()->first;
    }

    return true;
}

bool DatabaseManager::set_active_schema(const string& name) {
    if (schema_exists(name)) {
        active_schema = name;
        return true;
    }
    return false;
}

vector<string> DatabaseManager::list_schemas() const {
    vector<string> list;
    list.reserve(catalogs.size());
    for (const auto& pair : catalogs) {
        list.push_back(pair.first);
    }
    return list;
}

bool DatabaseManager::schema_exists(const string& name) const {
    return catalogs.find(name) != catalogs.end();
}

Catalog* DatabaseManager::get_active_catalog() {
    if (active_schema.empty() || !schema_exists(active_schema)) {
        if (!catalogs.empty()) {
            active_schema = catalogs.begin()->first;
        } else {
            create_schema("test");
            active_schema = "test";
        }
    }
    return catalogs[active_schema].get();
}

Catalog* DatabaseManager::get_catalog(const string& name) {
    auto it = catalogs.find(name);
    if (it != catalogs.end()) {
        return it->second.get();
    }
    return nullptr;
}

void DatabaseManager::init_sample_databases() {
    // Default schema: "test" — holds all sample tables
    create_schema("test");
    Catalog* test_cat = catalogs["test"].get();
    if (test_cat) {
        // Table: students
        if (!test_cat->table_exists("students")) {
            vector<ColumnDef> student_cols = {
                {"id",    FieldType::TYPE_INT,    true,  false},
                {"name",  FieldType::TYPE_STRING, false, false},
                {"dept",  FieldType::TYPE_STRING, false, false},
                {"gpa",   FieldType::TYPE_DOUBLE, false, false}
            };
            test_cat->create_table("students", student_cols);
            Table* t = test_cat->get_table("students");
            if (t && t->get_record_count() == 0) {
                string sample = R"([
                    {"id": 10, "name": "Alice Johnson", "dept": "Computer Science", "gpa": 3.92},
                    {"id": 20, "name": "Bob Smith",     "dept": "Mathematics",      "gpa": 3.65},
                    {"id": 30, "name": "Charlie Davis", "dept": "Data Science",     "gpa": 3.80},
                    {"id": 40, "name": "Diana Prince",  "dept": "Cyber Security",   "gpa": 3.98},
                    {"id": 50, "name": "Ethan Hunt",    "dept": "Software Eng",     "gpa": 3.50},
                    {"id": 60, "name": "Fiona Gallagher", "dept": "Computer Science", "gpa": 3.75},
                    {"id": 70, "name": "George Clark",  "dept": "AI & Robotics",   "gpa": 3.88}
                ])";
                t->import_json(sample);
            }
        }

        // Table: courses
        if (!test_cat->table_exists("courses")) {
            vector<ColumnDef> course_cols = {
                {"course_id", FieldType::TYPE_INT,    true,  false},
                {"title",     FieldType::TYPE_STRING, false, false},
                {"credits",   FieldType::TYPE_INT,    false, false},
                {"dept",      FieldType::TYPE_STRING, false, false}
            };
            test_cat->create_table("courses", course_cols);
            Table* t = test_cat->get_table("courses");
            if (t && t->get_record_count() == 0) {
                string sample = R"([
                    {"course_id": 101, "title": "Intro to CS", "credits": 4, "dept": "Computer Science"},
                    {"course_id": 201, "title": "Linear Algebra", "credits": 3, "dept": "Mathematics"},
                    {"course_id": 301, "title": "Database Systems", "credits": 4, "dept": "Computer Science"},
                    {"course_id": 401, "title": "Operating Systems", "credits": 4, "dept": "Software Eng"}
                ])";
                t->import_json(sample);
            }
        }

        // Table: products
        if (!test_cat->table_exists("products")) {
            vector<ColumnDef> prod_cols = {
                {"product_id", FieldType::TYPE_INT,    true,  false},
                {"name",       FieldType::TYPE_STRING, false, false},
                {"category",   FieldType::TYPE_STRING, false, false},
                {"price",      FieldType::TYPE_DOUBLE, false, false}
            };
            test_cat->create_table("products", prod_cols);
            Table* t = test_cat->get_table("products");
            if (t && t->get_record_count() == 0) {
                string sample = R"([
                    {"product_id": 1, "name": "Pro Gaming Laptop", "category": "Electronics", "price": 1299.99},
                    {"product_id": 2, "name": "Wireless Mechanical Keyboard", "category": "Peripherals", "price": 149.50},
                    {"product_id": 3, "name": "Ultra HD Monitor 27-inch", "category": "Displays", "price": 389.00},
                    {"product_id": 4, "name": "Noise Cancelling Headphones", "category": "Audio", "price": 249.99}
                ])";
                t->import_json(sample);
            }
        }

        // Table: orders
        if (!test_cat->table_exists("orders")) {
            vector<ColumnDef> order_cols = {
                {"order_id",      FieldType::TYPE_INT,    true,  false},
                {"customer_name", FieldType::TYPE_STRING, false, false},
                {"total",         FieldType::TYPE_DOUBLE, false, false},
                {"status",        FieldType::TYPE_STRING, false, false}
            };
            test_cat->create_table("orders", order_cols);
            Table* t = test_cat->get_table("orders");
            if (t && t->get_record_count() == 0) {
                string sample = R"([
                    {"order_id": 501, "customer_name": "Alice Johnson", "total": 1449.49, "status": "Shipped"},
                    {"order_id": 502, "customer_name": "Bob Smith",     "total": 389.00,  "status": "Delivered"},
                    {"order_id": 503, "customer_name": "Diana Prince",  "total": 249.99,  "status": "Processing"}
                ])";
                t->import_json(sample);
            }
        }

        // Table: employees
        if (!test_cat->table_exists("employees")) {
            vector<ColumnDef> emp_cols = {
                {"emp_id", FieldType::TYPE_INT,    true,  false},
                {"name",   FieldType::TYPE_STRING, false, false},
                {"dept",   FieldType::TYPE_STRING, false, false},
                {"salary", FieldType::TYPE_DOUBLE, false, false}
            };
            test_cat->create_table("employees", emp_cols);
            Table* t = test_cat->get_table("employees");
            if (t && t->get_record_count() == 0) {
                string sample = R"([
                    {"emp_id": 1001, "name": "Sarah Connor", "dept": "Security", "salary": 95000.00},
                    {"emp_id": 1002, "name": "John Matrix",  "dept": "Operations", "salary": 88000.00},
                    {"emp_id": 1003, "name": "Ellen Ripley", "dept": "Logistics", "salary": 92000.00}
                ])";
                t->import_json(sample);
            }
        }
    }

    active_schema = "test";
}

string DatabaseManager::to_json() const {
    ostringstream oss;
    oss << "{\"active_schema\":\"" << active_schema << "\",\"schemas\":[";
    bool first_schema = true;
    for (const auto& pair : catalogs) {
        if (!first_schema) oss << ",";
        first_schema = false;

        const string& s_name = pair.first;
        Catalog* cat = pair.second.get();

        oss << "{\"schema_name\":\"" << s_name << "\","
            << "\"is_active\":" << (s_name == active_schema ? "true" : "false") << ","
            << "\"table_count\":" << cat->get_table_count() << ","
            << "\"tables\":[";

        bool first_table = true;
        for (const auto& t_name : cat->list_tables()) {
            Table* tbl = cat->get_table(t_name);
            if (tbl) {
                if (!first_table) oss << ",";
                first_table = false;
                oss << tbl->schema_to_json();
            }
        }
        oss << "]}";
    }
    oss << "]}";
    return oss.str();
}
