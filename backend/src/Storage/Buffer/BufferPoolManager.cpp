#include "Storage/Buffer/BufferPoolManager.h"
#include <iostream>
#include <cstring>

BufferPoolManager::Snapshot BufferPoolManager::get_snapshot() const {
    std::lock_guard<std::mutex> lock(mutex);
    Snapshot snapshot{pool_size, page_table.size(), hit_count, miss_count, 0.0, {}};
    const size_t total = hit_count + miss_count;
    snapshot.hit_rate_pct = total ? (static_cast<double>(hit_count) / total) * 100.0 : 0.0;
    snapshot.frames.reserve(pool_size);
    for (size_t frame = 0; frame < pool_size; ++frame) {
        int page_id = -1;
        bool occupied = false;
        for (const auto& entry : page_table) {
            if (entry.second == static_cast<int>(frame)) {
                page_id = entry.first;
                occupied = true;
                break;
            }
        }
        snapshot.frames.push_back({static_cast<int>(frame), page_id,
            occupied ? pin_counts[frame] : 0, occupied && is_dirty[frame], occupied});
    }
    return snapshot;
}

BufferPoolManager::BufferPoolManager(size_t pool_sz, DiskManager* dm)
    : pool_size(pool_sz), disk_manager(dm), replacer(pool_sz) {
    pages = new Page[pool_size];
    is_dirty = new bool[pool_size];
    pin_counts = new int[pool_size];

    for (size_t i = 0; i < pool_size; ++i) {
        is_dirty[i] = false;
        pin_counts[i] = 0;
        free_list.push_back(static_cast<int>(i));
    }
}

BufferPoolManager::~BufferPoolManager() {
    flush_all_pages();
    delete[] pages;
    delete[] is_dirty;
    delete[] pin_counts;
}

bool BufferPoolManager::find_available_frame(int* frame_id) {
    if (!free_list.empty()) {
        *frame_id = free_list.front();
        free_list.pop_front();
        return true;
    }

    if (replacer.victim(frame_id)) {
        int victim_frame = *frame_id;
        int victim_page_id = pages[victim_frame].get_page_id();

        // If dirty, persist back to disk
        if (is_dirty[victim_frame]) {
            disk_manager->write_page(victim_page_id, pages[victim_frame].getData());
            is_dirty[victim_frame] = false;
        }

        page_table.erase(victim_page_id);
        return true;
    }

    return false; // All pages are pinned in memory
}

Page* BufferPoolManager::fetch_page(int page_id) {
    std::lock_guard<std::mutex> lock(mutex);

    // 1. Check if page is already cached in memory (Cache Hit)
    auto it = page_table.find(page_id);
    if (it != page_table.end()) {
        int frame_id = it->second;
        pin_counts[frame_id]++;
        replacer.pin(frame_id);
        hit_count++;
        return &pages[frame_id];
    }

    // 2. Cache Miss: load from disk into an available frame
    miss_count++;
    int frame_id = -1;
    if (!find_available_frame(&frame_id)) {
        return nullptr; // No frame available (all pages pinned)
    }

    // Read page data from disk into frame
    disk_manager->read_page(page_id, pages[frame_id].getData());

    page_table[page_id] = frame_id;
    pin_counts[frame_id] = 1;
    is_dirty[frame_id] = false;
    replacer.pin(frame_id);

    return &pages[frame_id];
}

bool BufferPoolManager::unpin_page(int page_id, bool is_dirty_flag) {
    std::lock_guard<std::mutex> lock(mutex);

    auto it = page_table.find(page_id);
    if (it == page_table.end()) {
        return false;
    }

    int frame_id = it->second;
    if (is_dirty_flag) {
        is_dirty[frame_id] = true;
    }

    if (pin_counts[frame_id] <= 0) {
        return false;
    }

    pin_counts[frame_id]--;
    if (pin_counts[frame_id] == 0) {
        replacer.unpin(frame_id);
    }

    return true;
}

bool BufferPoolManager::flush_page(int page_id) {
    std::lock_guard<std::mutex> lock(mutex);

    auto it = page_table.find(page_id);
    if (it == page_table.end()) {
        return false;
    }

    int frame_id = it->second;
    if (is_dirty[frame_id]) {
        disk_manager->write_page(page_id, pages[frame_id].getData());
        is_dirty[frame_id] = false;
    }

    return true;
}

void BufferPoolManager::flush_all_pages() {
    std::lock_guard<std::mutex> lock(mutex);

    for (const auto& pair : page_table) {
        int page_id = pair.first;
        int frame_id = pair.second;
        if (is_dirty[frame_id]) {
            disk_manager->write_page(page_id, pages[frame_id].getData());
            is_dirty[frame_id] = false;
        }
    }
}

Page* BufferPoolManager::new_page(int* page_id) {
    std::lock_guard<std::mutex> lock(mutex);

    int frame_id = -1;
    if (!find_available_frame(&frame_id)) {
        return nullptr; // No frames available
    }

    // Allocate page ID on disk
    int new_pid = disk_manager->allocate_new_page_id();
    *page_id = new_pid;

    // Reset page frame
    Page fresh_page(new_pid);
    std::memcpy(pages[frame_id].getData(), fresh_page.getData(), PAGE_SIZE);

    page_table[new_pid] = frame_id;
    pin_counts[frame_id] = 1;
    is_dirty[frame_id] = true; // New page must be flushed to disk
    replacer.pin(frame_id);

    return &pages[frame_id];
}

bool BufferPoolManager::delete_page(int page_id) {
    std::lock_guard<std::mutex> lock(mutex);

    auto it = page_table.find(page_id);
    if (it != page_table.end()) {
        int frame_id = it->second;
        if (pin_counts[frame_id] > 0) {
            return false; // Page is currently in use
        }

        page_table.erase(it);
        replacer.pin(frame_id); // Remove from replacer
        is_dirty[frame_id] = false;
        pin_counts[frame_id] = 0;
        free_list.push_back(frame_id);
    }

    disk_manager->delete_page(page_id);
    return true;
}
