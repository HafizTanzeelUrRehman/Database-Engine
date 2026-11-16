#include "Index/BPlusTree.h"
#include <iostream>
#include <cassert>
#include <vector>
#include <algorithm>

using namespace std;

void test_basic_insert_search() {
    cout << "--- Test 1: Basic Insert & Search ---" << endl;
    BPlusTree tree;
    RID r;

    // Search empty tree
    assert(!tree.search(10, r));

    // Insert keys: 10, 20, 5, 15, 25, 30, 35
    tree.insert(10, {1, 0});
    tree.insert(20, {1, 1});
    tree.insert(5,  {1, 2});
    tree.insert(15, {1, 3});
    tree.insert(25, {2, 0});
    tree.insert(30, {2, 1});
    tree.insert(35, {2, 2});

    assert(tree.search(10, r) && r.page_id == 1 && r.slot_num == 0);
    assert(tree.search(20, r) && r.page_id == 1 && r.slot_num == 1);
    assert(tree.search(5,  r) && r.page_id == 1 && r.slot_num == 2);
    assert(tree.search(15, r) && r.page_id == 1 && r.slot_num == 3);
    assert(tree.search(25, r) && r.page_id == 2 && r.slot_num == 0);
    assert(tree.search(30, r) && r.page_id == 2 && r.slot_num == 1);
    assert(tree.search(35, r) && r.page_id == 2 && r.slot_num == 2);
    assert(!tree.search(99, r));
    assert(!tree.search(0, r));

    cout << "Passed! Tree height = " << tree.get_height() << endl;
}

void test_range_search() {
    cout << "--- Test 2: Range Search ---" << endl;
    BPlusTree tree;
    for (int k = 1; k <= 50; k++) {
        tree.insert(k * 2, {k, k % 10});
    }

    // Range search [20, 40]
    vector<RID> res = tree.range_search(20, 40);
    assert(res.size() == 11); // 20, 22, 24, 26, 28, 30, 32, 34, 36, 38, 40
    for (size_t i = 0; i < res.size(); i++) {
        int expected_k = 10 + i;
        assert(res[i].page_id == expected_k);
    }

    // Range search out of bounds
    vector<RID> empty_res = tree.range_search(101, 200);
    assert(empty_res.empty());

    cout << "Passed! Found " << res.size() << " items in range [20, 40]." << endl;
}

void test_deletion() {
    cout << "--- Test 3: Deletion & Rebalancing ---" << endl;
    BPlusTree tree;
    for (int k = 1; k <= 30; k++) {
        tree.insert(k, {k, 0});
    }

    RID r;
    // Delete non-existent key
    assert(!tree.remove(100));

    // Delete some keys
    assert(tree.remove(5));
    assert(!tree.search(5, r));

    assert(tree.remove(15));
    assert(!tree.search(15, r));

    assert(tree.remove(1));
    assert(!tree.search(1, r));

    assert(tree.remove(30));
    assert(!tree.search(30, r));

    // Verify remaining keys still exist
    for (int k = 2; k <= 29; k++) {
        if (k == 5 || k == 15) continue;
        assert(tree.search(k, r));
    }

    cout << "Passed! Delete with rebalance works correctly." << endl;
}

void test_json_visualization() {
    cout << "--- Test 4: JSON Visualization Output ---" << endl;
    BPlusTree tree;
    tree.insert(10, {1, 0});
    tree.insert(20, {1, 1});
    tree.insert(30, {1, 2});
    tree.insert(40, {2, 0});
    tree.insert(50, {2, 1});

    string json_str = tree.to_json();
    assert(!json_str.empty());
    assert(json_str.find("\"order\":4") != string::npos);
    assert(json_str.find("\"keys\":") != string::npos);
    cout << "Tree JSON output:" << endl << json_str << endl;
    cout << "Passed!" << endl;
}

int main() {
    cout << "Running B+ Tree Unit Tests..." << endl;
    test_basic_insert_search();
    test_range_search();
    test_deletion();
    test_json_visualization();
    cout << "ALL B+ TREE TESTS PASSED SUCCESSFULLY!" << endl;
    return 0;
}
