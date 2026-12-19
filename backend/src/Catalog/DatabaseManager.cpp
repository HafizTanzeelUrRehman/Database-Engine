#include "Catalog/DatabaseManager.h"
#include "Transaction/TransactionManager.h"
#include <iostream>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <stdexcept>
#include <fstream>

using namespace std;

DatabaseManager::DatabaseManager(string dir) : base_dir(std::move(dir)) {
    if (!filesystem::exists(base_dir)) {
        filesystem::create_directories(base_dir);
    }
    {
        ifstream settings(base_dir + "/wal.settings");
        char value = '1';
        if (settings >> value) wal_enabled = value != '0';
    }

    // Scan for existing schema subdirectories
    for (const auto& entry : filesystem::directory_iterator(base_dir)) {
        if (entry.is_directory()) {
            string schema_name = entry.path().filename().string();
            catalogs[schema_name] = make_unique<Catalog>(entry.path().string());
        }
    }

    // Start with an empty schema when a new database has no folders
    // Keep existing folders and their data intact
    create_schema("test");

    if (active_schema.empty() || !schema_exists(active_schema)) {
        active_schema = catalogs.empty() ? "" : catalogs.begin()->first;
        if (schema_exists("test")) active_schema = "test";
    }

    if (wal_enabled && !TransactionManager::recover(base_dir + "/transactions.wal", *this)) {
        throw runtime_error("Transaction log recovery could not restore the database");
    }
}

bool DatabaseManager::persist_wal_enabled(bool enabled) {
    ofstream settings(base_dir + "/wal.settings", ios::trunc);
    settings << (enabled ? '1' : '0') << '\n';
    settings.flush();
    if (!settings.good()) return false;
    wal_enabled = enabled;
    return true;
}

bool DatabaseManager::create_schema(const string& name) {
    std::lock_guard<std::recursive_mutex> guard(catalogs_mutex);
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
    std::lock_guard<std::recursive_mutex> guard(catalogs_mutex);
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
    std::lock_guard<std::recursive_mutex> guard(catalogs_mutex);
    if (schema_exists(name)) {
        active_schema = name;
        return true;
    }
    return false;
}

vector<string> DatabaseManager::list_schemas() const {
    std::lock_guard<std::recursive_mutex> guard(catalogs_mutex);
    vector<string> list;
    list.reserve(catalogs.size());
    for (const auto& pair : catalogs) {
        list.push_back(pair.first);
    }
    return list;
}

bool DatabaseManager::schema_exists(const string& name) const {
    std::lock_guard<std::recursive_mutex> guard(catalogs_mutex);
    return catalogs.find(name) != catalogs.end();
}

Catalog* DatabaseManager::get_active_catalog() {
    std::lock_guard<std::recursive_mutex> guard(catalogs_mutex);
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
    std::lock_guard<std::recursive_mutex> guard(catalogs_mutex);
    auto it = catalogs.find(name);
    if (it != catalogs.end()) {
        return it->second.get();
    }
    return nullptr;
}

string DatabaseManager::get_active_schema() const {
    std::lock_guard<std::recursive_mutex> guard(catalogs_mutex);
    return active_schema;
}

string DatabaseManager::to_json() const {
    std::lock_guard<std::recursive_mutex> guard(catalogs_mutex);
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
