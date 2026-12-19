#pragma once

#include "Catalog/Catalog.h"
#include <unordered_map>
#include <map>
#include <string>
#include <vector>
#include <memory>
#include <mutex>

class DatabaseManager {
private:
    std::string base_dir;
    std::string active_schema;
    bool wal_enabled{true};
    std::map<std::string, std::unique_ptr<Catalog>> catalogs;
    mutable std::recursive_mutex catalogs_mutex;

public:
    explicit DatabaseManager(std::string dir = "data");
    ~DatabaseManager() = default;

    bool create_schema(const std::string& name);
    bool drop_schema(const std::string& name);
    bool set_active_schema(const std::string& name);
    std::string get_active_schema() const;
    const std::string& get_base_dir() const { return base_dir; }
    bool is_wal_enabled() const { return wal_enabled; }
    bool persist_wal_enabled(bool enabled);
    std::vector<std::string> list_schemas() const;
    bool schema_exists(const std::string& name) const;

    Catalog* get_active_catalog();
    Catalog* get_catalog(const std::string& name);

    // JSON representation of all schemas, tables, columns, indexes
    std::string to_json() const;
};
