#pragma once

#include "Catalog/Schema.h"
#include "Storage/Page/Page.h"
#include "Storage/Disk/disk_manager.h"
#include "Storage/Buffer/BufferPoolManager.h"
#include "Index/BPlusTree.h"
#include <vector>
#include <string>
#include <sstream>
#include <memory>

class Table {
private:
    Schema schema;
    DiskManager* disk_manager;
    std::unique_ptr<BufferPoolManager> buffer_pool;
    BPlusTree primary_index;
    std::vector<int> page_ids;
    int current_page_id{-1};
    int record_count{0};

    int extract_primary_key(const std::vector<Field>& fields);

public:
    Table(Schema schema, DiskManager* dm, size_t buffer_pool_size = 16);
    ~Table() = default;

    // CRUD Operations
    bool insert_record(const std::vector<Field>& fields);
    bool search_by_key(int key, Tuple& result);
    std::vector<Tuple> range_search(int low_key, int high_key);
    bool delete_record(int key);
    bool update_record(int key, const std::vector<Field>& new_fields);
    std::vector<Tuple> scan_all();

    // Metadata & inspection
    Schema& get_schema() { return schema; }
    int get_record_count() const { return record_count; }
    std::vector<int> get_page_ids() const { return page_ids; }
    BPlusTree& get_index() { return primary_index; }
    BufferPoolManager* get_buffer_pool() { return buffer_pool.get(); }

    // JSON export/import and visualizer
    std::string records_to_json();
    std::string schema_to_json();
    std::string get_tree_json();
    int import_json(const std::string& json_str);
};
