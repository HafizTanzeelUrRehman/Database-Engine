#pragma once

#include <list>
#include <unordered_map>
#include <mutex>
#include <cstddef>

class LRUReplacer {
private:
    size_t capacity;
    std::list<int> lru_list; // front = most recently unpinned, back = least recently unpinned
    std::unordered_map<int, std::list<int>::iterator> lru_map;
    std::mutex mutex;

public:
    explicit LRUReplacer(size_t num_pages) : capacity(num_pages) {}
    ~LRUReplacer() = default;

    // Removes the least recently used frame from the replacer and outputs its frame_id
    bool victim(int* frame_id) {
        std::lock_guard<std::mutex> lock(mutex);
        if (lru_list.empty()) {
            return false;
        }
        *frame_id = lru_list.back();
        lru_map.erase(*frame_id);
        lru_list.pop_back();
        return true;
    }

    // Pins a frame, indicating that a page is being accessed and cannot be evicted
    void pin(int frame_id) {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = lru_map.find(frame_id);
        if (it != lru_map.end()) {
            lru_list.erase(it->second);
            lru_map.erase(it);
        }
    }

    // Unpins a frame, indicating that no thread is accessing it and it can be a candidate for eviction
    void unpin(int frame_id) {
        std::lock_guard<std::mutex> lock(mutex);
        if (lru_map.find(frame_id) != lru_map.end()) {
            return; // Already in replacer
        }
        lru_list.push_front(frame_id);
        lru_map[frame_id] = lru_list.begin();
    }

    size_t size() {
        std::lock_guard<std::mutex> lock(mutex);
        return lru_list.size();
    }
};
