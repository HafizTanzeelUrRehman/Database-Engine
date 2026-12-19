#pragma once

#include "Storage/Page/Field.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <string>
#include <variant>
#include <vector>
#include <functional>

// Each leaf entry holds all primary keys for one indexed value.
class SecondaryIndex {
public:
    using Key = std::variant<int, double, bool, std::string>;
private:
    static constexpr size_t capacity = 16;
    struct Node {
        bool leaf;
        std::vector<Key> keys;
        std::vector<std::set<int>> values;
        std::vector<std::unique_ptr<Node>> children;
        Node* next{nullptr};
        explicit Node(bool is_leaf) : leaf(is_leaf) {}
    };
    std::unique_ptr<Node> root;
    std::string name;
    std::string column;
    int column_index;
    FieldType type;

    static const Key& minimum(const Node& node) {
        const Node* current = &node;
        while (!current->leaf) current = current->children.front().get();
        return current->keys.front();
    }
    static void refresh(Node& node) {
        if (node.leaf) return;
        node.keys.clear();
        for (size_t i = 1; i < node.children.size(); ++i)
            node.keys.push_back(minimum(*node.children[i]));
    }
    static size_t child_position(const Node& node, const Key& key) {
        return std::upper_bound(node.keys.begin(), node.keys.end(), key) - node.keys.begin();
    }
    static std::unique_ptr<Node> insert_node(Node& node, const Key& key, int primary_key) {
        if (node.leaf) {
            size_t pos = std::lower_bound(node.keys.begin(), node.keys.end(), key) - node.keys.begin();
            if (pos < node.keys.size() && node.keys[pos] == key) {
                node.values[pos].insert(primary_key);
                return nullptr;
            }
            node.keys.insert(node.keys.begin() + pos, key);
            node.values.insert(node.values.begin() + pos, std::set<int>{primary_key});
            if (node.keys.size() < capacity) return nullptr;
            auto right = std::make_unique<Node>(true);
            size_t middle = node.keys.size() / 2;
            right->keys.assign(node.keys.begin() + middle, node.keys.end());
            right->values.assign(node.values.begin() + middle, node.values.end());
            node.keys.resize(middle);
            node.values.resize(middle);
            right->next = node.next;
            node.next = right.get();
            return right;
        }
        size_t pos = child_position(node, key);
        auto right = insert_node(*node.children[pos], key, primary_key);
        if (right) node.children.insert(node.children.begin() + pos + 1, std::move(right));
        refresh(node);
        if (node.children.size() <= capacity) return nullptr;
        auto sibling = std::make_unique<Node>(false);
        size_t middle = node.children.size() / 2;
        for (size_t i = middle; i < node.children.size(); ++i)
            sibling->children.push_back(std::move(node.children[i]));
        node.children.resize(middle);
        refresh(node);
        refresh(*sibling);
        return sibling;
    }
    static size_t occupancy(const Node& node) {
        return node.leaf ? node.keys.size() : node.children.size();
    }
    static void rebalance(Node& parent, size_t pos) {
        Node& node = *parent.children[pos];
        constexpr size_t minimum_size = capacity / 2;
        if (occupancy(node) >= minimum_size || parent.children.size() == 1) return;
        if (pos > 0 && occupancy(*parent.children[pos - 1]) > minimum_size) {
            Node& left = *parent.children[pos - 1];
            if (node.leaf) {
                node.keys.insert(node.keys.begin(), left.keys.back());
                node.values.insert(node.values.begin(), std::move(left.values.back()));
                left.keys.pop_back(); left.values.pop_back();
            } else {
                node.children.insert(node.children.begin(), std::move(left.children.back()));
                left.children.pop_back();
            }
            refresh(left); refresh(node); return;
        }
        if (pos + 1 < parent.children.size() && occupancy(*parent.children[pos + 1]) > minimum_size) {
            Node& right = *parent.children[pos + 1];
            if (node.leaf) {
                node.keys.push_back(right.keys.front());
                node.values.push_back(std::move(right.values.front()));
                right.keys.erase(right.keys.begin()); right.values.erase(right.values.begin());
            } else {
                node.children.push_back(std::move(right.children.front()));
                right.children.erase(right.children.begin());
            }
            refresh(right); refresh(node); return;
        }
        size_t left_pos = pos ? pos - 1 : pos;
        Node& left = *parent.children[left_pos];
        Node& right = *parent.children[left_pos + 1];
        if (left.leaf) {
            left.keys.insert(left.keys.end(), right.keys.begin(), right.keys.end());
            for (auto& value : right.values) left.values.push_back(std::move(value));
            left.next = right.next;
        } else {
            for (auto& child : right.children) left.children.push_back(std::move(child));
        }
        parent.children.erase(parent.children.begin() + left_pos + 1);
        refresh(left);
    }
    static void erase_node(Node& node, const Key& key, int primary_key) {
        if (node.leaf) {
            size_t pos = std::lower_bound(node.keys.begin(), node.keys.end(), key) - node.keys.begin();
            if (pos == node.keys.size() || node.keys[pos] != key) return;
            node.values[pos].erase(primary_key);
            if (node.values[pos].empty()) {
                node.keys.erase(node.keys.begin() + pos);
                node.values.erase(node.values.begin() + pos);
            }
            return;
        }
        size_t pos = child_position(node, key);
        erase_node(*node.children[pos], key, primary_key);
        rebalance(node, pos);
        refresh(node);
    }
public:
    SecondaryIndex(std::string index_name, std::string column_name, int index, FieldType field_type)
        : root(std::make_unique<Node>(true)), name(std::move(index_name)),
          column(std::move(column_name)), column_index(index), type(field_type) {}
    const std::string& get_name() const { return name; }
    const std::string& get_column() const { return column; }
    int get_column_index() const { return column_index; }
    FieldType get_type() const { return type; }
    int height() const {
        const Node* node = root.get();
        int levels = 1;
        while (!node->leaf) { node = node->children.front().get(); ++levels; }
        return levels;
    }
    static bool field_key(Field field, Key& key) {
        if (field.get_is_null()) return false;
        switch (field.get_field_type()) {
            case FieldType::TYPE_INT: key = field.get_value_int(); return true;
            case FieldType::TYPE_DOUBLE:
                if (!std::isfinite(field.get_value_double())) return false;
                key = field.get_value_double(); return true;
            case FieldType::TYPE_BOOL: key = field.get_value_bool(); return true;
            case FieldType::TYPE_STRING: key = field.get_value_string(); return true;
        }
        return false;
    }
    void clear() { root = std::make_unique<Node>(true); }
    void insert(Field field, int primary_key) {
        Key key;
        if (!field_key(field, key)) return;
        auto right = insert_node(*root, key, primary_key);
        if (right) {
            auto parent = std::make_unique<Node>(false);
            parent->children.push_back(std::move(root));
            parent->children.push_back(std::move(right));
            refresh(*parent);
            root = std::move(parent);
        }
    }
    void erase(Field field, int primary_key) {
        Key key;
        if (!field_key(field, key)) return;
        erase_node(*root, key, primary_key);
        if (!root->leaf && root->children.size() == 1) {
            auto child = std::move(root->children.front());
            root = std::move(child);
        }
    }
    void visit_lookup(const Key* low, bool include_low, const Key* high, bool include_high,
                      const std::function<bool(int)>& visitor) const {
        const Node* leaf = root.get();
        while (!leaf->leaf)
            leaf = leaf->children[low ? child_position(*leaf, *low) : 0].get();
        for (; leaf; leaf = leaf->next) {
            for (size_t i = 0; i < leaf->keys.size(); ++i) {
                const Key& key = leaf->keys[i];
                if (low && (key < *low || (!include_low && key == *low))) continue;
                if (high && (*high < key || (!include_high && key == *high))) return;
                for (int primary_key : leaf->values[i]) if (!visitor(primary_key)) return;
            }
        }
    }
    std::vector<int> lookup(const Key* low, bool include_low, const Key* high, bool include_high) const {
        std::vector<int> result;
        visit_lookup(low, include_low, high, include_high, [&](int key) {
            result.push_back(key);
            return true;
        });
        return result;
    }
};
