#include "Storage/Buffer/BufferPoolManager.h"
#include <iostream>
#include <cassert>
#include <filesystem>

using namespace std;

void test_buffer_pool_basic() {
    cout << "--- Test 1: Buffer Pool Fetch, Hit & Miss ---" << endl;
    if (filesystem::exists("test_bpm.db")) {
        filesystem::remove("test_bpm.db");
    }

    DiskManager dm("test_bpm.db");
    // Create a pool of 3 frames
    BufferPoolManager bpm(3, &dm);

    int p0_id = -1;
    Page* p0 = bpm.new_page(&p0_id);
    assert(p0 != nullptr);
    assert(p0_id == 1);

    // Insert a dummy tuple
    vector<Field> fields = { Field(FieldType::TYPE_INT, 42) };
    Tuple t(fields);
    int slot = p0->insert_tuple(t);
    assert(slot == 0);

    // Unpin p0 with dirty = true
    assert(bpm.unpin_page(p0_id, true));

    // Fetch p0 again: should be a CACHE HIT!
    Page* p0_hit = bpm.fetch_page(p0_id);
    assert(p0_hit != nullptr);
    assert(bpm.get_hit_count() == 1);
    assert(bpm.get_miss_count() == 0);

    Tuple read_t({});
    assert(p0_hit->get_tuple(0, read_t));
    assert(read_t.get_field(0).get_value_int() == 42);

    assert(bpm.unpin_page(p0_id, false));
    cout << "Passed! Cache Hit Rate: " << bpm.get_hit_rate() << "%" << endl;
}

void test_lru_eviction() {
    cout << "--- Test 2: LRU Eviction Under Memory Pressure ---" << endl;
    DiskManager dm("test_bpm.db");
    // Pool of 3 frames
    BufferPoolManager bpm(3, &dm);

    // Allocate 3 pages (pool becomes full: p1, p2, p3)
    int p1_id, p2_id, p3_id;
    Page* p1 = bpm.new_page(&p1_id);
    Page* p2 = bpm.new_page(&p2_id);
    Page* p3 = bpm.new_page(&p3_id);

    // Write identifying data to p1
    Tuple t1({ Field(FieldType::TYPE_INT, 111) });
    p1->insert_tuple(t1);

    // Unpin all pages
    bpm.unpin_page(p1_id, true);
    bpm.unpin_page(p2_id, false);
    bpm.unpin_page(p3_id, false);

    assert(bpm.get_cached_pages_count() == 3);

    // Allocate 4th page (causes LRU eviction of p1)
    int p4_id;
    Page* p4 = bpm.new_page(&p4_id);
    assert(p4 != nullptr);
    bpm.unpin_page(p4_id, false);

    // Now p1 was evicted to disk because pool size is 3!
    // Fetch p1 back: will cause a CACHE MISS and reload from disk
    Page* p1_reloaded = bpm.fetch_page(p1_id);
    assert(p1_reloaded != nullptr);

    Tuple verify_t({});
    assert(p1_reloaded->get_tuple(0, verify_t));
    assert(verify_t.get_field(0).get_value_int() == 111);

    bpm.unpin_page(p1_id, false);
    cout << "Passed! Evicted dirty page successfully persisted and reloaded from disk." << endl;
}

void test_pin_protection() {
    cout << "--- Test 3: Pin-count Eviction Protection ---" << endl;
    DiskManager dm("test_bpm.db");
    BufferPoolManager bpm(2, &dm);

    int p1_id, p2_id;
    Page* p1 = bpm.new_page(&p1_id);
    Page* p2 = bpm.new_page(&p2_id);

    // Keep p1 and p2 PINNED (do not unpin)
    int p3_id;
    Page* p3 = bpm.new_page(&p3_id);
    // Should fail (return nullptr) because all frames are currently pinned!
    assert(p3 == nullptr);

    // Now unpin p1
    bpm.unpin_page(p1_id, false);

    // Now p3 can be allocated by evicting p1
    p3 = bpm.new_page(&p3_id);
    assert(p3 != nullptr);

    bpm.unpin_page(p2_id, false);
    bpm.unpin_page(p3_id, false);

    cout << "Passed! Pinned pages were safely protected from eviction." << endl;
}

int main() {
    cout << "Running Buffer Pool Manager Unit Tests..." << endl;
    test_buffer_pool_basic();
    test_lru_eviction();
    test_pin_protection();
    cout << "ALL BUFFER POOL TESTS PASSED SUCCESSFULLY!" << endl;

    if (filesystem::exists("test_bpm.db")) {
        filesystem::remove("test_bpm.db");
    }
    return 0;
}
