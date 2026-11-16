#pragma once

#include "Catalog/Table.h"
#include "Catalog/Schema.h"
#include "Storage/Disk/disk_manager.h"
#include <unordered_map>
#include <string>
#include <vector>
#include <memory>

class Catalog {
private:
    std::string base_dir;
    // DiskManager must be declared before tables so tables (and their BufferPoolManagers) are destroyed first!
    std::unordered_map<std::string, std::unique_ptr<DiskManager>> table_disk_managers;
    std::unordered_map<std::string, std::unique_ptr<Table>> tables;

public:
    explicit Catalog(std::string dir = ".");
    ~Catalog() {
        tables.clear();
        table_disk_managers.clear();
    }

    bool create_table(const std::string& name, const std::vector<ColumnDef>& columns);
    bool drop_table(const std::string& name);
    Table* get_table(const std::string& name);
    std::vector<std::string> list_tables() const;
    bool table_exists(const std::string& name) const;
    int get_table_count() const { return static_cast<int>(tables.size()); }

    // JSON export of catalog information
    std::string to_json() const;
};
