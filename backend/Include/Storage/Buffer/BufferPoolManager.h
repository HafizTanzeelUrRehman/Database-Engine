#pragma once

#include "Storage/Page/Page.h"
#include "Storage/Disk/disk_manager.h"
#include "Storage/Buffer/LRUReplacer.h"
#include <unordered_map>
#include <list>
#include <vector>
#include <mutex>
#include <cstddef>

class BufferPoolManager {
private:
    size_t pool_size;
    DiskManager* disk_manager;
    Page* pages;
    bool* is_dirty;
    int* pin_counts;
    std::unordered_map<int, int> page_table; // page_id -> frame_id
    std::list<int> free_list;                // available frame_ids
    LRUReplacer replacer;
    std::mutex mutex;

    // Cache metrics
    size_t hit_count{0};
    size_t miss_count{0};

    bool find_available_frame(int* frame_id);

public:
    BufferPoolManager(size_t pool_size, DiskManager* disk_manager);
    ~BufferPoolManager();

    // Core Buffer Pool Operations
    Page* fetch_page(int page_id);
    bool unpin_page(int page_id, bool is_dirty = false);
    bool flush_page(int page_id);
    void flush_all_pages();
    Page* new_page(int* page_id);
    bool delete_page(int page_id);

    // Cache Statistics & Diagnostics
    size_t get_hit_count() const { return hit_count; }
    size_t get_miss_count() const { return miss_count; }
    double get_hit_rate() const {
        size_t total = hit_count + miss_count;
        return total > 0 ? (static_cast<double>(hit_count) / total) * 100.0 : 0.0;
    }
    size_t get_pool_size() const { return pool_size; }
    size_t get_cached_pages_count() const { return page_table.size(); }
    void reset_metrics() { hit_count = 0; miss_count = 0; }
};
