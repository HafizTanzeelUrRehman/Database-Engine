#pragma once

#include "Catalog/Schema.h"
#include "Storage/Page/Page.h"
#include "Storage/Disk/disk_manager.h"
#include "Storage/Buffer/BufferPoolManager.h"
#include "Index/BPlusTree.h"
#include "Index/SecondaryIndex.h"
#include <vector>
#include <string>
#include <sstream>
#include <memory>
#include <unordered_set>
#include <functional>

struct ColumnStatistics {
    size_t distinct_values{0};
    double minimum{0};
    double maximum{0};
    bool has_numeric_values{false};
};

struct TableStatistics {
    size_t row_count{0};
    std::vector<ColumnStatistics> columns;
};

class Table {
private:
    Schema schema;
    DiskManager* disk_manager;
    std::unique_ptr<BufferPoolManager> buffer_pool;
    size_t buffer_pool_size{16};
    BPlusTree primary_index;
    std::vector<std::unique_ptr<SecondaryIndex>> secondary_indexes;
    std::vector<int> page_ids;
    int current_page_id{-1};
    int record_count{0};
    mutable bool statistics_valid{false};
    mutable TableStatistics statistics_cache;
    bool restoring_records{false};
    std::function<bool(const std::vector<Field>&, std::string&)> record_validator;
    std::function<bool(int, const std::vector<Field>&, std::string&)> update_validator;
    std::function<bool(int, std::string&)> delete_validator;

    int extract_primary_key(const std::vector<Field>& fields);
    bool valid_index_values(const std::vector<Field>& fields) const;

public:
    Table(Schema schema, DiskManager* dm, size_t buffer_pool_size = 16);
    ~Table() = default;

    void set_constraint_validators(
        std::function<bool(const std::vector<Field>&, std::string&)> insert_check,
        std::function<bool(int, const std::vector<Field>&, std::string&)> update_check,
        std::function<bool(int, std::string&)> delete_check) {
        record_validator = std::move(insert_check);
        update_validator = std::move(update_check);
        delete_validator = std::move(delete_check);
    }

    // CRUD Operations
    bool insert_record(const std::vector<Field>& fields, std::string* error = nullptr);
    bool search_by_key(int key, Tuple& result);
    std::vector<Tuple> range_search(int low_key, int high_key);
    std::vector<Tuple> range_search(int low_key, int high_key, std::size_t limit, std::size_t& total_count);
    bool delete_record(int key, std::string* error = nullptr);
    bool update_record(int key, const std::vector<Field>& new_fields, std::string* error = nullptr);
    std::vector<Tuple> scan_all();
    void visit_records(const std::function<bool(Tuple&)>& visitor, size_t offset = 0);
    void visit_primary_range(int low, int high, const std::function<bool(Tuple&)>& visitor,
                             bool reverse = false, size_t offset = 0);
    bool create_secondary_index(const std::string& name, const std::string& column, std::string& error);
    bool drop_secondary_index(const std::string& name);
    SecondaryIndex* get_secondary_index(const std::string& name);
    SecondaryIndex* index_for_column(int column_index);
    std::vector<SecondaryIndex*> get_secondary_indexes();
    std::vector<Tuple> search_secondary(SecondaryIndex& index, const SecondaryIndex::Key* low, bool include_low,
                                       const SecondaryIndex::Key* high, bool include_high);

    // Metadata & inspection
    Schema& get_schema() { return schema; }
    int get_record_count() const { return record_count; }
    const TableStatistics& get_statistics();
    std::vector<int> get_page_ids() const { return page_ids; }
    BPlusTree& get_index() { return primary_index; }
    BufferPoolManager* get_buffer_pool() { return buffer_pool.get(); }

    // JSON export/import and visualizer
    std::string records_to_json();
    std::string records_to_json(std::size_t offset, std::size_t limit);
    std::string schema_to_json();
    std::string get_tree_json();
    std::string get_tree_json(int max_depth);
    std::string get_tree_subtree_json(const std::vector<int>& path, int max_depth);
    std::string get_tree_path_json(int key);
    std::string get_tree_range_json(int low, int high);
    int import_json(const std::string& json_str);
    bool flush_storage();
    bool replace_records_json(const std::string& records_json);
};
