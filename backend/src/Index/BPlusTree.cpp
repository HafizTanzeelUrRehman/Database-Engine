#include "Index/BPlusTree.h"
#include <iostream>
#include <queue>
#include <sstream>
#include <limits>
using namespace std;

// ============================================================
// BPlusTreeNode
// ============================================================

BPlusTreeNode::BPlusTreeNode(bool leaf)
    : is_leaf(leaf), num_keys(0), next_leaf(nullptr), prev_leaf(nullptr), parent(nullptr)
{
    for (int i = 0; i < MAX_CHILDREN + 2; i++) children[i] = nullptr;
    memset(keys, 0, sizeof(keys));
    memset(values, 0, sizeof(values));
}

// ============================================================
// BPlusTree — constructor / destructor
// ============================================================

BPlusTree::BPlusTree() : root(nullptr) {}

bool BPlusTree::key_bounds(int& minimum, int& maximum) const {
    const BPlusTreeNode* left = root;
    const BPlusTreeNode* right = root;
    while (left && !left->is_leaf) left = left->children[0];
    while (right && !right->is_leaf) right = right->children[right->num_keys];
    if (!left || !right || left->num_keys == 0 || right->num_keys == 0) return false;
    minimum = left->keys[0];
    maximum = right->keys[right->num_keys - 1];
    return true;
}

BPlusTree::~BPlusTree() {
    destroy_tree(root);
}

void BPlusTree::destroy_tree(BPlusTreeNode* node) {
    if (!node) return;
    if (!node->is_leaf) {
        for (int i = 0; i <= node->num_keys; i++) {
            destroy_tree(node->children[i]);
        }
    }
    delete node;
}

// ============================================================
// find_leaf — traverse from root to the leaf that should contain key
// ============================================================

BPlusTreeNode* BPlusTree::find_leaf(int key) {
    if (!root) return nullptr;
    BPlusTreeNode* cur = root;
    while (!cur->is_leaf) {
        int i = 0;
        while (i < cur->num_keys && key >= cur->keys[i]) i++;
        cur = cur->children[i];
    }
    return cur;
}

// ============================================================
// SEARCH
// ============================================================

bool BPlusTree::search(int key, RID& result) {
    BPlusTreeNode* leaf = find_leaf(key);
    if (!leaf) return false;
    for (int i = 0; i < leaf->num_keys; i++) {
        if (leaf->keys[i] == key) {
            result = leaf->values[i];
            return true;
        }
    }
    return false;
}

// ============================================================
// RANGE SEARCH — walk the leaf linked list
// ============================================================

vector<RID> BPlusTree::range_search(int low, int high) {
    size_t total_count = 0;
    return range_search(low, high, 0, total_count);
}

void BPlusTree::visit_range(int low, int high, const std::function<bool(RID)>& visitor, bool reverse) {
    if (low > high) return;
    if (reverse) {
        for (BPlusTreeNode* leaf = find_leaf(high); leaf; leaf = leaf->prev_leaf) {
            for (int i = leaf->num_keys - 1; i >= 0; --i) {
                if (leaf->keys[i] < low) return;
                if (leaf->keys[i] <= high && !visitor(leaf->values[i])) return;
            }
        }
        return;
    }
    for (BPlusTreeNode* leaf = find_leaf(low); leaf; leaf = leaf->next_leaf) {
        for (int i = 0; i < leaf->num_keys; ++i) {
            if (leaf->keys[i] > high) return;
            if (leaf->keys[i] >= low && !visitor(leaf->values[i])) return;
        }
    }
}

vector<RID> BPlusTree::range_search(int low, int high, size_t limit, size_t& total_count) {
    vector<RID> results;
    total_count = 0;
    BPlusTreeNode* leaf = find_leaf(low);
    if (!leaf || low > high) return results;

    while (leaf) {
        for (int i = 0; i < leaf->num_keys; i++) {
            if (leaf->keys[i] >= low && leaf->keys[i] <= high) {
                ++total_count;
                if (limit == 0 || results.size() < limit) results.push_back(leaf->values[i]);
            } else if (leaf->keys[i] > high) {
                return results;
            }
        }
        leaf = leaf->next_leaf;
    }
    return results;
}

// ============================================================
// INSERT
// ============================================================

void BPlusTree::insert(int key, RID rid) {
    // Empty tree
    if (!root) {
        root = new BPlusTreeNode(true);
        root->keys[0] = key;
        root->values[0] = rid;
        root->num_keys = 1;
        return;
    }

    BPlusTreeNode* leaf = find_leaf(key);

    // Insert key into the leaf in sorted order
    insert_into_leaf(leaf, key, rid);

    // Check overflow
    if (leaf->num_keys > MAX_KEYS) {
        split_leaf(leaf);
    }
}

void BPlusTree::insert_into_leaf(BPlusTreeNode* leaf, int key, RID rid) {
    // Find insertion position
    int pos = 0;
    while (pos < leaf->num_keys && leaf->keys[pos] < key) pos++;

    // Shift everything right
    for (int i = leaf->num_keys; i > pos; i--) {
        leaf->keys[i] = leaf->keys[i - 1];
        leaf->values[i] = leaf->values[i - 1];
    }
    leaf->keys[pos] = key;
    leaf->values[pos] = rid;
    leaf->num_keys++;
}

void BPlusTree::split_leaf(BPlusTreeNode* leaf) {
    BPlusTreeNode* new_leaf = new BPlusTreeNode(true);

    // We have MAX_KEYS+1 entries in the overflowed leaf. Split: left keeps ceil((MAX_KEYS+1)/2), right gets the rest.
    int total = leaf->num_keys; // MAX_KEYS + 1
    int split = (total + 1) / 2;  // left keeps this many

    // Copy upper half to new leaf
    new_leaf->num_keys = total - split;
    for (int i = 0; i < new_leaf->num_keys; i++) {
        new_leaf->keys[i] = leaf->keys[split + i];
        new_leaf->values[i] = leaf->values[split + i];
    }
    leaf->num_keys = split;

    // Maintain doubly-linked list
    new_leaf->next_leaf = leaf->next_leaf;
    new_leaf->prev_leaf = leaf;
    if (leaf->next_leaf) leaf->next_leaf->prev_leaf = new_leaf;
    leaf->next_leaf = new_leaf;

    // The key to push up is the first key of the new leaf
    int push_up_key = new_leaf->keys[0];

    // Insert into parent
    insert_into_parent(leaf, push_up_key, new_leaf);
}

void BPlusTree::insert_into_parent(BPlusTreeNode* left, int key, BPlusTreeNode* right) {
    if (left->parent == nullptr) {
        // left is root — create new root
        BPlusTreeNode* new_root = new BPlusTreeNode(false);
        new_root->keys[0] = key;
        new_root->children[0] = left;
        new_root->children[1] = right;
        new_root->num_keys = 1;
        left->parent = new_root;
        right->parent = new_root;
        root = new_root;
        return;
    }

    BPlusTreeNode* parent = left->parent;
    right->parent = parent;

    // Insert key+right into parent
    insert_into_internal(parent, key, right);

    // Check overflow
    if (parent->num_keys > MAX_KEYS) {
        split_internal(parent);
    }
}

void BPlusTree::insert_into_internal(BPlusTreeNode* node, int key, BPlusTreeNode* right_child) {
    int pos = 0;
    while (pos < node->num_keys && node->keys[pos] < key) pos++;

    // Shift keys and children right
    for (int i = node->num_keys; i > pos; i--) {
        node->keys[i] = node->keys[i - 1];
        node->children[i + 1] = node->children[i];
    }
    node->keys[pos] = key;
    node->children[pos + 1] = right_child;
    node->num_keys++;
}

void BPlusTree::split_internal(BPlusTreeNode* node) {
    // node has MAX_KEYS+1 keys. Middle key is pushed up, not kept in either node.
    int total = node->num_keys; // MAX_KEYS + 1
    int mid = total / 2;
    int push_up_key = node->keys[mid];

    BPlusTreeNode* new_node = new BPlusTreeNode(false);

    // new_node gets keys[mid+1..total-1] and children[mid+1..total]
    new_node->num_keys = total - mid - 1;
    for (int i = 0; i < new_node->num_keys; i++) {
        new_node->keys[i] = node->keys[mid + 1 + i];
    }
    for (int i = 0; i <= new_node->num_keys; i++) {
        new_node->children[i] = node->children[mid + 1 + i];
        new_node->children[i]->parent = new_node;
        node->children[mid + 1 + i] = nullptr;
    }

    node->num_keys = mid;

    insert_into_parent(node, push_up_key, new_node);
}

// ============================================================
// DELETE
// ============================================================

bool BPlusTree::remove(int key) {
    if (!root) return false;

    BPlusTreeNode* leaf = find_leaf(key);
    if (!leaf) return false;

    // Check key exists
    int idx = find_key_index(leaf, key);
    if (idx == -1) return false;

    // Remove from the leaf
    remove_from_leaf(leaf, key);

    // If leaf is root
    if (leaf == root) {
        if (leaf->num_keys == 0) {
            delete root;
            root = nullptr;
        }
        return true;
    }

    // Check underflow (less than MIN_KEYS)
    if (leaf->num_keys < MIN_KEYS) {
        fix_underflow(leaf);
    }

    return true;
}

int BPlusTree::find_key_index(BPlusTreeNode* node, int key) {
    for (int i = 0; i < node->num_keys; i++) {
        if (node->keys[i] == key) return i;
    }
    return -1;
}

void BPlusTree::remove_from_leaf(BPlusTreeNode* leaf, int key) {
    int idx = find_key_index(leaf, key);
    if (idx == -1) return;

    for (int i = idx; i < leaf->num_keys - 1; i++) {
        leaf->keys[i] = leaf->keys[i + 1];
        leaf->values[i] = leaf->values[i + 1];
    }
    leaf->num_keys--;
}

void BPlusTree::remove_from_internal(BPlusTreeNode* node, int key) {
    int idx = find_key_index(node, key);
    if (idx == -1) return;

    for (int i = idx; i < node->num_keys - 1; i++) {
        node->keys[i] = node->keys[i + 1];
        node->children[i + 1] = node->children[i + 2];
    }
    node->children[node->num_keys] = nullptr;
    node->num_keys--;
}

int BPlusTree::get_parent_index(BPlusTreeNode* parent, BPlusTreeNode* child) {
    for (int i = 0; i <= parent->num_keys; i++) {
        if (parent->children[i] == child) return i;
    }
    return -1;
}

void BPlusTree::fix_underflow(BPlusTreeNode* node) {
    if (node == root) {
        // If root is internal and empty, shrink tree
        if (!node->is_leaf && node->num_keys == 0) {
            root = node->children[0];
            if (root) root->parent = nullptr;
            delete node;
        }
        return;
    }

    BPlusTreeNode* parent = node->parent;
    int idx = get_parent_index(parent, node);

    BPlusTreeNode* left_sibling = (idx > 0) ? parent->children[idx - 1] : nullptr;
    BPlusTreeNode* right_sibling = (idx < parent->num_keys) ? parent->children[idx + 1] : nullptr;

    if (node->is_leaf) {
        // Try borrowing from left sibling
        if (left_sibling && left_sibling->num_keys > MIN_KEYS) {
            borrow_from_left_leaf(node, left_sibling, parent, idx);
            return;
        }
        // Try borrowing from right sibling
        if (right_sibling && right_sibling->num_keys > MIN_KEYS) {
            borrow_from_right_leaf(node, right_sibling, parent, idx);
            return;
        }
        // Merge
        if (left_sibling) {
            merge_leaves(left_sibling, node, parent, idx);
        } else if (right_sibling) {
            merge_leaves(node, right_sibling, parent, idx + 1);
        }
    } else {
        // Internal node underflow
        if (left_sibling && left_sibling->num_keys > MIN_KEYS) {
            borrow_from_left_internal(node, left_sibling, parent, idx);
            return;
        }
        if (right_sibling && right_sibling->num_keys > MIN_KEYS) {
            borrow_from_right_internal(node, right_sibling, parent, idx);
            return;
        }
        if (left_sibling) {
            merge_internal(left_sibling, node, parent, idx);
        } else if (right_sibling) {
            merge_internal(node, right_sibling, parent, idx + 1);
        }
    }
}

// ---- Leaf borrow / merge ----

void BPlusTree::borrow_from_left_leaf(BPlusTreeNode* node, BPlusTreeNode* left_sibling, BPlusTreeNode* parent, int parent_idx) {
    // Shift node's entries right
    for (int i = node->num_keys; i > 0; i--) {
        node->keys[i] = node->keys[i - 1];
        node->values[i] = node->values[i - 1];
    }
    // Take last entry from left sibling
    node->keys[0] = left_sibling->keys[left_sibling->num_keys - 1];
    node->values[0] = left_sibling->values[left_sibling->num_keys - 1];
    node->num_keys++;
    left_sibling->num_keys--;

    // Update parent key
    parent->keys[parent_idx - 1] = node->keys[0];
}

void BPlusTree::borrow_from_right_leaf(BPlusTreeNode* node, BPlusTreeNode* right_sibling, BPlusTreeNode* parent, int parent_idx) {
    // Take first entry from right sibling
    node->keys[node->num_keys] = right_sibling->keys[0];
    node->values[node->num_keys] = right_sibling->values[0];
    node->num_keys++;

    // Shift right sibling left
    for (int i = 0; i < right_sibling->num_keys - 1; i++) {
        right_sibling->keys[i] = right_sibling->keys[i + 1];
        right_sibling->values[i] = right_sibling->values[i + 1];
    }
    right_sibling->num_keys--;

    // Update parent key
    parent->keys[parent_idx] = right_sibling->keys[0];
}

void BPlusTree::merge_leaves(BPlusTreeNode* left, BPlusTreeNode* right, BPlusTreeNode* parent, int parent_idx) {
    // Append all of right's entries to left
    for (int i = 0; i < right->num_keys; i++) {
        left->keys[left->num_keys + i] = right->keys[i];
        left->values[left->num_keys + i] = right->values[i];
    }
    left->num_keys += right->num_keys;

    // Fix linked list
    left->next_leaf = right->next_leaf;
    if (right->next_leaf) right->next_leaf->prev_leaf = left;

    // Remove the parent key at parent_idx-1 and child pointer at parent_idx
    // parent_idx is the index of `right` in parent's children
    int key_idx = parent_idx - 1;
    for (int i = key_idx; i < parent->num_keys - 1; i++) {
        parent->keys[i] = parent->keys[i + 1];
    }
    for (int i = parent_idx; i < parent->num_keys; i++) {
        parent->children[i] = parent->children[i + 1];
    }
    parent->children[parent->num_keys] = nullptr;
    parent->num_keys--;

    delete right;

    // Fix parent underflow
    if (parent == root && parent->num_keys == 0) {
        root = left;
        left->parent = nullptr;
        delete parent;
    } else if (parent != root && parent->num_keys < MIN_KEYS) {
        fix_underflow(parent);
    }
}

// ---- Internal borrow / merge ----

void BPlusTree::borrow_from_left_internal(BPlusTreeNode* node, BPlusTreeNode* left_sibling, BPlusTreeNode* parent, int parent_idx) {
    // Shift node's keys and children right
    node->children[node->num_keys + 1] = node->children[node->num_keys];
    for (int i = node->num_keys; i > 0; i--) {
        node->keys[i] = node->keys[i - 1];
        node->children[i] = node->children[i - 1];
    }

    // Pull parent key down to node
    node->keys[0] = parent->keys[parent_idx - 1];
    // Move last child of left_sibling to node
    node->children[0] = left_sibling->children[left_sibling->num_keys];
    if (node->children[0]) node->children[0]->parent = node;
    node->num_keys++;

    // Push last key of left_sibling up to parent
    parent->keys[parent_idx - 1] = left_sibling->keys[left_sibling->num_keys - 1];
    left_sibling->children[left_sibling->num_keys] = nullptr;
    left_sibling->num_keys--;
}

void BPlusTree::borrow_from_right_internal(BPlusTreeNode* node, BPlusTreeNode* right_sibling, BPlusTreeNode* parent, int parent_idx) {
    // Pull parent key down to node
    node->keys[node->num_keys] = parent->keys[parent_idx];
    // Move first child of right_sibling to node
    node->children[node->num_keys + 1] = right_sibling->children[0];
    if (node->children[node->num_keys + 1]) node->children[node->num_keys + 1]->parent = node;
    node->num_keys++;

    // Push first key of right_sibling up to parent
    parent->keys[parent_idx] = right_sibling->keys[0];

    // Shift right_sibling left
    for (int i = 0; i < right_sibling->num_keys - 1; i++) {
        right_sibling->keys[i] = right_sibling->keys[i + 1];
        right_sibling->children[i] = right_sibling->children[i + 1];
    }
    right_sibling->children[right_sibling->num_keys - 1] = right_sibling->children[right_sibling->num_keys];
    right_sibling->children[right_sibling->num_keys] = nullptr;
    right_sibling->num_keys--;
}

void BPlusTree::merge_internal(BPlusTreeNode* left, BPlusTreeNode* right, BPlusTreeNode* parent, int parent_idx) {
    // Pull parent key down into left
    int key_idx = parent_idx - 1;
    left->keys[left->num_keys] = parent->keys[key_idx];
    left->num_keys++;

    // Append all of right's keys and children to left
    for (int i = 0; i < right->num_keys; i++) {
        left->keys[left->num_keys + i] = right->keys[i];
    }
    for (int i = 0; i <= right->num_keys; i++) {
        left->children[left->num_keys + i] = right->children[i];
        if (right->children[i]) right->children[i]->parent = left;
    }
    left->num_keys += right->num_keys;

    // Remove from parent
    for (int i = key_idx; i < parent->num_keys - 1; i++) {
        parent->keys[i] = parent->keys[i + 1];
    }
    for (int i = parent_idx; i < parent->num_keys; i++) {
        parent->children[i] = parent->children[i + 1];
    }
    parent->children[parent->num_keys] = nullptr;
    parent->num_keys--;

    delete right;

    if (parent == root && parent->num_keys == 0) {
        root = left;
        left->parent = nullptr;
        delete parent;
    } else if (parent != root && parent->num_keys < MIN_KEYS) {
        fix_underflow(parent);
    }
}

// ============================================================
// PRINT — level-order
// ============================================================

void BPlusTree::print_tree() {
    if (!root) {
        cout << "(empty tree)" << endl;
        return;
    }

    queue<BPlusTreeNode*> q;
    q.push(root);
    int level = 0;

    while (!q.empty()) {
        int sz = q.size();
        cout << "Level " << level << ": ";
        for (int s = 0; s < sz; s++) {
            BPlusTreeNode* node = q.front(); q.pop();
            cout << "[";
            for (int i = 0; i < node->num_keys; i++) {
                if (i > 0) cout << ",";
                cout << node->keys[i];
            }
            cout << "]";
            if (node->is_leaf) {
                cout << "(leaf)";
            }
            cout << " ";
            if (!node->is_leaf) {
                for (int i = 0; i <= node->num_keys; i++) {
                    if (node->children[i]) q.push(node->children[i]);
                }
            }
        }
        cout << endl;
        level++;
    }
}

// ============================================================
// HEIGHT
// ============================================================

int BPlusTree::compute_height(BPlusTreeNode* node) {
    if (!node) return 0;
    if (node->is_leaf) return 1;
    return 1 + compute_height(node->children[0]);
}

int BPlusTree::get_height() {
    return compute_height(root);
}

// ============================================================
// GET ROOT
// ============================================================

BPlusTreeNode* BPlusTree::get_root() {
    return root;
}

void BPlusTree::clear() {
    destroy_tree(root);
    root = nullptr;
}

static void node_to_json_shallow(BPlusTreeNode* node, ostream& os, bool include_range_marker = false,
                                 bool range_path = false) {
    if (!node) {
        os << "null";
        return;
    }
    os << "{\"is_leaf\":" << (node->is_leaf ? "true" : "false") << ",";
    os << "\"keys\":[";
    for (int i = 0; i < node->num_keys; i++) {
        if (i > 0) os << ",";
        os << node->keys[i];
    }
    os << "]";

    if (node->is_leaf) {
        os << ",\"values\":[";
        for (int i = 0; i < node->num_keys; i++) {
            if (i > 0) os << ",";
            os << "{\"page_id\":" << node->values[i].page_id << ",\"slot_num\":" << node->values[i].slot_num << "}";
        }
        os << "]";
    } else {
        os << ",\"has_more\":true";
    }
    if (include_range_marker) {
        os << ",\"range_match\":false,\"range_path\":" << (range_path ? "true" : "false");
    }
    os << "}";
}

static bool child_intersects_key_range(BPlusTreeNode* node, int child_index, int low, int high) {
    const bool above_lower_bound = child_index == 0 || high >= node->keys[child_index - 1];
    const bool below_upper_bound = child_index == node->num_keys || low < node->keys[child_index];
    return above_lower_bound && below_upper_bound;
}

static bool node_contains_key_range(BPlusTreeNode* node, int low, int high) {
    if (!node) return false;
    if (node->is_leaf) {
        for (int i = 0; i < node->num_keys; ++i) {
            if (node->keys[i] >= low && node->keys[i] <= high) return true;
        }
        return false;
    }
    for (int i = 0; i <= node->num_keys; ++i) {
        if (child_intersects_key_range(node, i, low, high) &&
            node_contains_key_range(node->children[i], low, high)) return true;
    }
    return false;
}

static void node_to_json_range(BPlusTreeNode* node, ostream& os, int low, int high, bool on_search_path) {
    if (!node) {
        os << "null";
        return;
    }
    if (node->is_leaf) {
        const bool matches = node_contains_key_range(node, low, high);
        if (!matches) {
            node_to_json_shallow(node, os, true, on_search_path);
            return;
        }
        os << "{\"is_leaf\":true,\"keys\":[";
        for (int i = 0; i < node->num_keys; ++i) {
            if (i) os << ",";
            os << node->keys[i];
        }
        os << "],\"values\":[";
        for (int i = 0; i < node->num_keys; ++i) {
            if (i) os << ",";
            os << "{\"page_id\":" << node->values[i].page_id << ",\"slot_num\":" << node->values[i].slot_num << "}";
        }
        os << "],\"range_match\":true,\"range_path\":" << (on_search_path ? "true" : "false") << "}";
        return;
    }

    os << "{\"is_leaf\":false,\"keys\":[";
    for (int i = 0; i < node->num_keys; ++i) {
        if (i) os << ",";
        os << node->keys[i];
    }
    os << "],\"children\":[";
    bool matches = false;
    int search_child = 0;
    while (search_child < node->num_keys && low >= node->keys[search_child]) ++search_child;
    for (int i = 0; i <= node->num_keys; ++i) {
        if (i) os << ",";
        BPlusTreeNode* child = node->children[i];
        const bool child_matches = child_intersects_key_range(node, i, low, high) && node_contains_key_range(child, low, high);
        const bool child_on_path = on_search_path && i == search_child;
        if (child_matches || child_on_path) {
            matches = matches || child_matches;
            node_to_json_range(child, os, low, high, child_on_path);
        } else {
            node_to_json_shallow(child, os, true);
        }
    }
    os << "],\"range_match\":" << (matches ? "true" : "false")
       << ",\"range_path\":" << (on_search_path ? "true" : "false") << "}";
}

static void node_to_json_stream(BPlusTreeNode* node, ostream& os, int depth, int max_depth) {
    if (!node) {
        os << "null";
        return;
    }
    os << "{\"is_leaf\":" << (node->is_leaf ? "true" : "false") << ",\"keys\":[";
    for (int i = 0; i < node->num_keys; ++i) {
        if (i) os << ",";
        os << node->keys[i];
    }
    os << "]";
    if (node->is_leaf) {
        os << ",\"values\":[";
        for (int i = 0; i < node->num_keys; ++i) {
            if (i) os << ",";
            os << "{\"page_id\":" << node->values[i].page_id << ",\"slot_num\":" << node->values[i].slot_num << "}";
        }
        os << "]";
    } else if (max_depth >= 0 && depth >= max_depth) {
        os << ",\"has_more\":true";
    } else {
        os << ",\"children\":[";
        for (int i = 0; i <= node->num_keys; i++) {
            if (i > 0) os << ",";
            node_to_json_stream(node->children[i], os, depth + 1, max_depth);
        }
        os << "]";
    }
    os << "}";
}

static void node_to_json_search_path(BPlusTreeNode* node, ostream& os,
                                     const vector<int>& child_path, size_t path_depth) {
    if (!node) {
        os << "null";
        return;
    }
    os << "{\"is_leaf\":" << (node->is_leaf ? "true" : "false") << ",\"keys\":[";
    for (int i = 0; i < node->num_keys; ++i) {
        if (i) os << ",";
        os << node->keys[i];
    }
    os << "]";
    if (node->is_leaf) {
        os << ",\"values\":[";
        for (int i = 0; i < node->num_keys; ++i) {
            if (i) os << ",";
            os << "{\"page_id\":" << node->values[i].page_id << ",\"slot_num\":" << node->values[i].slot_num << "}";
        }
        os << "]";
    } else {
        os << ",\"children\":[";
        const int selected_child = path_depth < child_path.size() ? child_path[path_depth] : -1;
        for (int i = 0; i <= node->num_keys; ++i) {
            if (i) os << ",";
            if (i == selected_child) node_to_json_search_path(node->children[i], os, child_path, path_depth + 1);
            else node_to_json_shallow(node->children[i], os);
        }
        os << "]";
    }
    os << "}";
}

string BPlusTree::to_json() {
    ostringstream oss;
    oss << "{\"order\":" << BPLUS_TREE_ORDER << ",";
    oss << "\"height\":" << get_height() << ",";
    oss << "\"root\":";
    node_to_json_stream(root, oss, 0, -1);
    oss << "}";
    return oss.str();
}

string BPlusTree::to_json_limited(int max_depth) {
    ostringstream oss;
    oss << "{\"order\":" << BPLUS_TREE_ORDER << ",\"height\":" << get_height() << ",\"root\":";
    node_to_json_stream(root, oss, 0, max(0, max_depth));
    oss << "}";
    return oss.str();
}

string BPlusTree::to_json_subtree(const vector<int>& path, int max_depth) {
    BPlusTreeNode* node = root;
    for (int child_index : path) {
        if (!node || node->is_leaf || child_index < 0 || child_index > node->num_keys) return "null";
        node = node->children[child_index];
    }
    ostringstream oss;
    oss << "{\"order\":" << BPLUS_TREE_ORDER << ",\"height\":" << get_height() << ",\"root\":";
    node_to_json_stream(node, oss, 0, max(0, max_depth));
    oss << "}";
    return oss.str();
}

string BPlusTree::to_json_path_for_key(int key) {
    if (!root) return to_json_limited(2);
    vector<int> path;
    BPlusTreeNode* node = root;
    while (node && !node->is_leaf) {
        int child_index = 0;
        while (child_index < node->num_keys && key >= node->keys[child_index]) ++child_index;
        path.push_back(child_index);
        node = node->children[child_index];
    }
    ostringstream oss;
    oss << "{\"order\":" << BPLUS_TREE_ORDER << ",\"height\":" << get_height() << ",\"root\":";
    node_to_json_search_path(root, oss, path, 0);
    oss << "}";
    return oss.str();
}

string BPlusTree::to_json_range(int low, int high) {
    ostringstream oss;
    oss << "{\"order\":" << BPLUS_TREE_ORDER << ",\"height\":" << get_height() << ",\"root\":";
    if (low > high) node_to_json_stream(nullptr, oss, 0, 0);
    else node_to_json_range(root, oss, low, high, true);
    oss << "}";
    return oss.str();
}

