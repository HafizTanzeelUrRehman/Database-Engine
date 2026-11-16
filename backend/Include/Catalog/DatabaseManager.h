#pragma once

#include "Catalog/Catalog.h"
#include <unordered_map>
#include <map>
#include <string>
#include <vector>
#include <memory>

class DatabaseManager {
private:
    std::string base_dir;
    std::string active_schema;
    std::map<std::string, std::unique_ptr<Catalog>> catalogs;

public:
    explicit DatabaseManager(std::string dir = "data");
    ~DatabaseManager() = default;

    bool create_schema(const std::string& name);
    bool drop_schema(const std::string& name);
    bool set_active_schema(const std::string& name);
    std::string get_active_schema() const { return active_schema; }
    std::vector<std::string> list_schemas() const;
    bool schema_exists(const std::string& name) const;

    Catalog* get_active_catalog();
    Catalog* get_catalog(const std::string& name);

    // Initializer with sample schemas & tables
    void init_sample_databases();

    // JSON representation of all schemas, tables, columns, indexes
    std::string to_json() const;
};
