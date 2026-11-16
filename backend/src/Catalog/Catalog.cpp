#include "Catalog/Catalog.h"
#include <iostream>
#include <sstream>
#include <filesystem>

using namespace std;

Catalog::Catalog(string dir) : base_dir(std::move(dir)) {
    if (!base_dir.empty() && !filesystem::exists(base_dir)) {
        filesystem::create_directories(base_dir);
    }
}

bool Catalog::create_table(const string& name, const vector<ColumnDef>& columns) {
    if (table_exists(name)) {
        return false; // Table already exists
    }

    Schema schema(name, columns);

    string db_path = base_dir.empty() ? (name + ".db") : (base_dir + "/" + name + ".db");
    auto dm = make_unique<DiskManager>(db_path);
    DiskManager* dm_ptr = dm.get();

    table_disk_managers[name] = std::move(dm);
    tables[name] = make_unique<Table>(schema, dm_ptr);

    return true;
}

bool Catalog::drop_table(const string& name) {
    auto it = tables.find(name);
    if (it == tables.end()) {
        return false;
    }

    tables.erase(it);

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
