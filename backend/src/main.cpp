#include "Catalog/Catalog.h"
#include "Server/HttpServer.h"
#include <iostream>
#include <filesystem>

using namespace std;

void init_sample_data(Catalog& catalog) {
    if (!catalog.table_exists("students")) {
        cout << "[Engine] Initializing sample table: 'students'..." << endl;
        vector<ColumnDef> columns = {
            {"id",    FieldType::TYPE_INT,    true,  false}, // PK
            {"name",  FieldType::TYPE_STRING, false, false},
            {"dept",  FieldType::TYPE_STRING, false, false},
            {"gpa",   FieldType::TYPE_DOUBLE, false, false}
        };
        catalog.create_table("students", columns);
        Table* t = catalog.get_table("students");
        if (t) {
            string sample_json = R"([
                {"id": 10, "name": "Alice Johnson", "dept": "Computer Science", "gpa": 3.92},
                {"id": 20, "name": "Bob Smith",     "dept": "Mathematics",      "gpa": 3.65},
                {"id": 30, "name": "Charlie Davis", "dept": "Data Science",     "gpa": 3.80},
                {"id": 40, "name": "Diana Prince",  "dept": "Cyber Security",   "gpa": 3.98},
                {"id": 50, "name": "Ethan Hunt",    "dept": "Software Eng",     "gpa": 3.50},
                {"id": 60, "name": "Fiona Gallagher", "dept": "Computer Science", "gpa": 3.75},
                {"id": 70, "name": "George Clark",  "dept": "AI & Robotics",   "gpa": 3.88}
            ])";
            int count = t->import_json(sample_json);
            cout << "[Engine] Seeded 'students' with " << count << " records." << endl;
        }
    }
}

int main(int argc, char* argv[]) {
    int port = 8080;
    if (argc > 1) {
        port = atoi(argv[1]);
    }

    string data_dir = "data";
    if (!filesystem::exists(data_dir)) {
        if (filesystem::exists("backend/data")) {
            data_dir = "backend/data";
        } else if (filesystem::exists("../backend/data")) {
            data_dir = "../backend/data";
        } else if (filesystem::exists("../data")) {
            data_dir = "../data";
        } else {
            filesystem::create_directories(data_dir);
        }
    }

    string static_dir = "public";
    if (filesystem::exists("frontend/dist")) {
        static_dir = "frontend/dist";
    } else if (filesystem::exists("../frontend/dist")) {
        static_dir = "../frontend/dist";
    } else if (filesystem::exists("public")) {
        static_dir = "public";
    } else if (filesystem::exists("../public")) {
        static_dir = "../public";
    } else if (filesystem::exists("backend/public")) {
        static_dir = "backend/public";
    }

    cout << "=====================================================" << endl;
    cout << "  Starting Custom Relational Database Engine...      " << endl;
    cout << "  Data Directory:   " << data_dir << endl;
    cout << "  Static Directory: " << static_dir << endl;
    cout << "=====================================================" << endl;

    Catalog catalog(data_dir);
    init_sample_data(catalog);

    HttpServer server(port, &catalog, static_dir);
    server.start();

    return 0;
}
