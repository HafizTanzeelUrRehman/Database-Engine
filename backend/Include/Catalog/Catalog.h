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
    bool loading_metadata{false};
    bool save_metadata() const;
    void load_metadata();

public:
    explicit Catalog(std::string dir = ".");
    ~Catalog() {
        tables.clear();
        table_disk_managers.clear();
    }

    bool create_table(const std::string& name, const std::vector<ColumnDef>& columns,
                      const std::vector<ForeignKeyDef>& foreign_keys = {});
    bool drop_table(const std::string& name);
    Table* get_table(const std::string& name);
    std::vector<std::string> list_tables() const;
    bool table_exists(const std::string& name) const;
    bool create_index(const std::string& name, const std::string& table, const std::string& column, std::string& error);
    bool drop_index(const std::string& name, std::string& error);
    Table* find_index_table(const std::string& name);
    int get_table_count() const { return static_cast<int>(tables.size()); }

    // Constraint-aware record operations shared by SQL and backend callers.
    bool validate_record(const std::string& table_name, const std::vector<Field>& fields,
                         std::string& error);
    bool validate_update_record(const std::string& table_name, int key,
                                const std::vector<Field>& fields, std::string& error);
    bool validate_delete_record(const std::string& table_name, int key, std::string& error);
    bool insert_record(const std::string& table_name, const std::vector<Field>& fields,
                       std::string& error);
    bool update_record(const std::string& table_name, int key, const std::vector<Field>& fields,
                       std::string& error);
    bool delete_record(const std::string& table_name, int key, std::string& error);

    // JSON export of catalog information
    std::string to_json() const;
};
