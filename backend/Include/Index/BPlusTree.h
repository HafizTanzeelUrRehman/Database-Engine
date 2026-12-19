#ifndef BPLUSTREE_H
#define BPLUSTREE_H

#include <iostream>
#include <vector>
#include <queue>
#include <algorithm>
#include <cstring>
#include <cstddef>
#include <functional>

// Configurable order. ORDER=4 means max 3 keys per node (MAX_KEYS = ORDER-1).
#ifndef BPLUS_TREE_ORDER
#define BPLUS_TREE_ORDER 4
#endif

const int MAX_KEYS = BPLUS_TREE_ORDER - 1;
const int MAX_CHILDREN = BPLUS_TREE_ORDER;
const int MIN_KEYS = (BPLUS_TREE_ORDER - 1) / 2; // minimum keys for non-root

struct RID {
    int page_id;
    int slot_num;

    bool operator==(const RID& other) const {
        return page_id == other.page_id && slot_num == other.slot_num;
    }
};

class BPlusTreeNode {
public:
    bool is_leaf;
    int num_keys;
    // Temporary extra slots (+2) to hold overflow key/child before splitting
    int keys[MAX_KEYS + 2];
    // For internal nodes: child pointers
    BPlusTreeNode* children[MAX_CHILDREN + 2];
    // For leaf nodes: RID values
    RID values[MAX_KEYS + 2];
    // Leaf doubly linked list
    BPlusTreeNode* next_leaf;
    BPlusTreeNode* prev_leaf;
    // Parent pointer (for deletion rebalancing)
    BPlusTreeNode* parent;

    BPlusTreeNode(bool leaf = false);
};

class BPlusTree {
private:
    BPlusTreeNode* root;

    // Internal helpers
    BPlusTreeNode* find_leaf(int key);
    void insert_into_leaf(BPlusTreeNode* leaf, int key, RID rid);
    void insert_into_parent(BPlusTreeNode* left, int key, BPlusTreeNode* right);
    void insert_into_internal(BPlusTreeNode* node, int key, BPlusTreeNode* right_child);
    void split_leaf(BPlusTreeNode* leaf);
    void split_internal(BPlusTreeNode* node);

    // Deletion helpers
    void remove_from_leaf(BPlusTreeNode* leaf, int key);
    void remove_from_internal(BPlusTreeNode* node, int key);
    int find_key_index(BPlusTreeNode* node, int key);
    void fix_underflow(BPlusTreeNode* node);
    int get_parent_index(BPlusTreeNode* parent, BPlusTreeNode* child);
    void borrow_from_left_leaf(BPlusTreeNode* node, BPlusTreeNode* left_sibling, BPlusTreeNode* parent, int parent_idx);
    void borrow_from_right_leaf(BPlusTreeNode* node, BPlusTreeNode* right_sibling, BPlusTreeNode* parent, int parent_idx);
    void merge_leaves(BPlusTreeNode* left, BPlusTreeNode* right, BPlusTreeNode* parent, int parent_idx);
    void borrow_from_left_internal(BPlusTreeNode* node, BPlusTreeNode* left_sibling, BPlusTreeNode* parent, int parent_idx);
    void borrow_from_right_internal(BPlusTreeNode* node, BPlusTreeNode* right_sibling, BPlusTreeNode* parent, int parent_idx);
    void merge_internal(BPlusTreeNode* left, BPlusTreeNode* right, BPlusTreeNode* parent, int parent_idx);

    void destroy_tree(BPlusTreeNode* node);
    int compute_height(BPlusTreeNode* node);

public:
    BPlusTree();
    ~BPlusTree();

    void insert(int key, RID rid);
    bool search(int key, RID& result);
    bool key_bounds(int& minimum, int& maximum) const;
    bool remove(int key);
    std::vector<RID> range_search(int low, int high);
    std::vector<RID> range_search(int low, int high, std::size_t limit, std::size_t& total_count);
    void visit_range(int low, int high, const std::function<bool(RID)>& visitor, bool reverse = false);
    void print_tree();
    int get_height();
    BPlusTreeNode* get_root();
    std::string to_json();
    std::string to_json_limited(int max_depth);
    std::string to_json_subtree(const std::vector<int>& path, int max_depth);
    std::string to_json_path_for_key(int key);
    std::string to_json_range(int low, int high);
    void clear();
};

#endif // BPLUSTREE_H
