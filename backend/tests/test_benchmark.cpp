#include "Catalog/Table.h"
#include "Catalog/Schema.h"
#include "Storage/Disk/disk_manager.h"
#include <iostream>
#include <vector>
#include <string>
#include <chrono>
#include <random>
#include <iomanip>
#include <cassert>
#include <cstdio>

using namespace std;
using namespace std::chrono;

void cleanup_db_file(const string& filename) {
    remove(filename.c_str());
}

void print_separator(char c = '-', int width = 84) {
    cout << string(width, c) << "\n";
}

int main() {
    cout << "\n====================================================================================\n";
    cout << "  RELATIONAL DATABASE ENGINE -- BENCHMARK & COMPLEXITY COMPARISON SUITE\n";
    cout << "====================================================================================\n\n";

    cout << "Testing: B+ Tree Index (O(log N)) vs. Linear Scan / Reference List (O(N))\n";
    cout << "Storage: Slotted Pages (4096 bytes) + LRU Buffer Pool (16 frames)\n\n";

    const string db_name = "benchmark_test.db";
    cleanup_db_file(db_name);

    // Step 1: Define Schema: (id INT PK, name STRING, dept STRING, score DOUBLE)
    vector<ColumnDef> columns = {
        {"id",    FieldType::TYPE_INT,    true,  false}, // PK
        {"name",  FieldType::TYPE_STRING, false, false},
        {"dept",  FieldType::TYPE_STRING, false, false},
        {"score", FieldType::TYPE_DOUBLE, false, false}
    };
    Schema schema("benchmark", columns);

    DiskManager disk_mgr(db_name);
    // Table with 16-frame LRU buffer pool
    Table table(schema, &disk_mgr, 16);

    // Reference list for verification and baseline comparison
    struct RefRecord {
        int id;
        string name;
        string dept;
        double score;
    };
    vector<RefRecord> reference_list;

    // Test datasets: 250, 500, 1000, 2000 records
    vector<int> test_sizes = {250, 500, 1000, 2000};

    cout << left << setw(14) << "Dataset (N)"
         << setw(16) << "Insert (ms)"
         << setw(20) << "B+ Tree (us)"
         << setw(24) << "Table Scan (us)"
         << setw(12) << "Speedup" << "\n";
    print_separator('=');

    mt19937 rng(42); // Deterministic seed for reproducible benchmarks

    int current_id = 1;

    for (int target_size : test_sizes) {
        int to_add = target_size - (current_id - 1);

        // 1. Measure Insertion Time
        auto start_insert = high_resolution_clock::now();
        for (int i = 0; i < to_add; ++i) {
            int id = current_id++;
            string name = "Student_" + to_string(id);
            string dept = (id % 3 == 0) ? "CS" : (id % 3 == 1) ? "EE" : "Math";
            double score = 3.0 + (id % 100) * 0.01;

            vector<Field> fields = {
                Field(FieldType::TYPE_INT, id),
                Field(FieldType::TYPE_STRING, name.c_str()),
                Field(FieldType::TYPE_STRING, dept.c_str()),
                Field(FieldType::TYPE_DOUBLE, score)
            };

            bool ok = table.insert_record(fields);
            assert(ok && "Record insertion must succeed");

            reference_list.push_back({id, name, dept, score});
        }
        auto end_insert = high_resolution_clock::now();
        double insert_ms = duration_cast<microseconds>(end_insert - start_insert).count() / 1000.0;

        // 2. Select 50 random keys for point lookup benchmark
        uniform_int_distribution<int> dist(1, target_size);
        vector<int> sample_keys;
        sample_keys.reserve(50);
        for (int k = 0; k < 50; ++k) {
            sample_keys.push_back(dist(rng));
        }

        // 3. Measure B+ Tree Point Query Lookup
        auto start_btree = high_resolution_clock::now();
        for (int key : sample_keys) {
            Tuple res({});
            bool found = table.search_by_key(key, res);
            assert(found && "Key must be found via B+ Tree");
        }
        auto end_btree = high_resolution_clock::now();
        double btree_avg_us = duration_cast<nanoseconds>(end_btree - start_btree).count() / (50.0 * 1000.0);

        // 4. Measure Full Slotted-Page Table Scan (scanning all table pages slot by slot)
        auto start_scan = high_resolution_clock::now();
        for (int key : sample_keys) {
            bool found = false;
            vector<Tuple> all_tuples = table.scan_all();
            for (auto& t : all_tuples) {
                if (t.get_field(0).get_value_int() == key) {
                    found = true;
                    break;
                }
            }
            assert(found && "Key must be found via Table Scan");
        }
        auto end_scan = high_resolution_clock::now();
        double scan_avg_us = duration_cast<nanoseconds>(end_scan - start_scan).count() / (50.0 * 1000.0);

        // 5. Calculate Speedup of B+ Tree over Full Table Scan
        double speedup = (btree_avg_us > 0) ? (scan_avg_us / btree_avg_us) : 1.0;

        cout << left << setw(14) << target_size
             << setw(16) << fixed << setprecision(2) << insert_ms
             << setw(20) << fixed << setprecision(3) << btree_avg_us
             << setw(24) << fixed << setprecision(3) << scan_avg_us
             << fixed << setprecision(1) << speedup << "x" << "\n";
    }

    print_separator('=');

    // Step 2: Range Search Benchmark
    cout << "\n--- Range Search Performance Benchmark ---\n";
    int range_low = 300;
    int range_high = 800;

    auto start_btr_range = high_resolution_clock::now();
    vector<Tuple> btr_range_res = table.range_search(range_low, range_high);
    auto end_btr_range = high_resolution_clock::now();
    double btr_range_us = duration_cast<microseconds>(end_btr_range - start_btr_range).count();

    auto start_ref_range = high_resolution_clock::now();
    vector<RefRecord> ref_range_res;
    for (const auto& r : reference_list) {
        if (r.id >= range_low && r.id <= range_high) {
            ref_range_res.push_back(r);
        }
    }
    auto end_ref_range = high_resolution_clock::now();
    double ref_range_us = duration_cast<microseconds>(end_ref_range - start_ref_range).count();

    cout << "Range Query [" << range_low << " -> " << range_high << "] matched " 
         << btr_range_res.size() << " records.\n";
    cout << "B+ Tree Leaf Linked List Range Search Time: " << btr_range_us << " us\n";
    cout << "Linear Scan Range Search Time:              " << ref_range_us << " us\n";
    assert(btr_range_res.size() == ref_range_res.size() && "Range query counts must match");

    // Step 3: Edge Cases Testing
    cout << "\n--- Edge Case & Integrity Verification ---\n";

    // 1. Missing Key Search
    Tuple missing_res({});
    bool found_missing = table.search_by_key(999999, missing_res);
    cout << "[1] Missing Key (999999): " << (found_missing ? "FAILED (Found)" : "PASSED (Not found as expected)") << "\n";
    assert(!found_missing);

    // 2. Duplicate Key Insertion Rejection
    vector<Field> dup_fields = {
        Field(FieldType::TYPE_INT, 1),
        Field(FieldType::TYPE_STRING, "Duplicate"),
        Field(FieldType::TYPE_STRING, "None"),
        Field(FieldType::TYPE_DOUBLE, 0.0)
    };
    bool dup_inserted = table.insert_record(dup_fields);
    cout << "[2] Duplicate Key Insertion Rejection (Key 1): " << (!dup_inserted ? "PASSED (Rejected duplicate)" : "FAILED (Duplicate inserted)") << "\n";
    assert(!dup_inserted);

    // 3. Deletion and Immediate Search Verification
    bool deleted = table.delete_record(50);
    Tuple del_check({});
    bool found_after_del = table.search_by_key(50, del_check);
    cout << "[3] Deletion of Key 50: " << (deleted && !found_after_del ? "PASSED (Deleted and non-searchable)" : "FAILED") << "\n";
    assert(deleted && !found_after_del);

    // 4. Buffer Pool Cache Hit Rate
    BufferPoolManager* bpm = table.get_buffer_pool();
    if (bpm) {
        cout << "[4] Buffer Pool Metrics: "
             << "Total Hits: " << bpm->get_hit_count() << ", "
             << "Total Misses: " << bpm->get_miss_count() << ", "
             << "Cache Hit Rate: " << fixed << setprecision(1) << bpm->get_hit_rate() << "%\n";
    }

    cleanup_db_file(db_name);

    cout << "\n====================================================================================\n";
    cout << "  ALL BENCHMARKS & VERIFICATIONS COMPLETED SUCCESSFULLY!\n";
    cout << "====================================================================================\n\n";

    return 0;
}
