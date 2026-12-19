#include "Query/QueryParser.h"
#include <cctype>
#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>
#include <unordered_map>

namespace {
using Row = std::vector<Field>;
using Key = SecondaryIndex::Key;
using Predicate = std::function<bool(const Row&)>;

struct ColumnBinding {
    std::string source;
    std::string name;
    FieldType type;
};
struct Source {
    Table* table;
    std::string alias;
    size_t offset;
    size_t width;
};
enum class JoinKind { Inner, Left, Right, Full, Cross };
struct JoinStep {
    Source source;
    JoinKind kind;
    std::vector<std::pair<size_t, size_t>> conditions;
};

std::string upper_text(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

bool is_quoted(const std::string& text) {
    return text.size() >= 2 && (text.front() == '\'' || text.front() == '"') && text.back() == text.front();
}

std::string unquote(const std::string& text) {
    if (!is_quoted(text)) return text;
    std::string result;
    for (size_t i = 1; i + 1 < text.size(); ++i) {
        result += text[i];
        if (text[i] == text.front() && i + 2 < text.size() && text[i + 1] == text.front()) ++i;
    }
    return result;
}

Key literal_key(const std::string& text, FieldType type) {
    try {
        switch (type) {
            case FieldType::TYPE_INT: {
                size_t used = 0;
                int value = std::stoi(text, &used);
                if (used == text.size()) return value;
                break;
            }
            case FieldType::TYPE_DOUBLE: {
                size_t used = 0;
                double value = std::stod(text, &used);
                if (used == text.size() && std::isfinite(value)) return value;
                break;
            }
            case FieldType::TYPE_BOOL: {
                std::string value = upper_text(text);
                if (value == "TRUE" || value == "1") return true;
                if (value == "FALSE" || value == "0") return false;
                break;
            }
            case FieldType::TYPE_STRING:
                if (is_quoted(text)) return unquote(text);
                break;
        }
    } catch (const std::exception&) {}
    throw std::runtime_error("Invalid literal '" + text + "' for column type.");
}

bool key_at(const Row& row, size_t index, Key& key) {
    return SecondaryIndex::field_key(row[index], key);
}

std::string json_string(const std::string& value) {
    static const char* hex = "0123456789abcdef";
    std::string out = "\"";
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 0x20) {
            out += "\\u00";
            out += hex[c >> 4]; out += hex[c & 15];
        } else out += static_cast<char>(c);
    }
    return out + "\"";
}

std::string field_json(Field field) {
    if (field.get_is_null()) return "null";
    switch (field.get_field_type()) {
        case FieldType::TYPE_INT: return std::to_string(field.get_value_int());
        case FieldType::TYPE_DOUBLE: {
            if (!std::isfinite(field.get_value_double())) return "null";
            std::ostringstream out;
            out.precision(std::numeric_limits<double>::max_digits10);
            out << field.get_value_double();
            return out.str();
        }
        case FieldType::TYPE_BOOL: return field.get_value_bool() ? "true" : "false";
        case FieldType::TYPE_STRING: return json_string(field.get_value_string());
    }
    return "null";
}

bool compare_keys(const Key& left, const std::string& op, const Key& right) {
    if (op == "=") return left == right;
    if (op == "!=" || op == "<>") return left != right;
    if (op == "<") return left < right;
    if (op == "<=") return left <= right;
    if (op == ">") return left > right;
    if (op == ">=") return left >= right;
    throw std::runtime_error("Unsupported comparison operator '" + op + "'.");
}
}

QueryResult QueryParser::exec_join(const std::string& sql, bool explain) {
    const auto tokens = split_tokens(sql);
    size_t pos = 0;
    auto at = [&](const std::string& word) {
        return pos < tokens.size() && to_upper(tokens[pos]) == word;
    };
    auto take = [&]() -> std::string {
        if (pos >= tokens.size()) throw std::runtime_error("Unexpected end of JOIN query.");
        return tokens[pos++];
    };
    auto expect = [&](const std::string& word) {
        if (!at(word)) throw std::runtime_error("Expected " + word + " in JOIN query.");
        ++pos;
    };
    auto boundary = [&]() {
        return at("JOIN") || at("INNER") || at("LEFT") || at("RIGHT") || at("FULL") ||
               at("CROSS") || at("WHERE") || at("ORDER") || at("LIMIT") || at("ON") || at("OUTER");
    };
    expect("SELECT");
    std::vector<std::vector<std::string>> projection_tokens;
    std::vector<std::string> current;
    while (pos < tokens.size() && !at("FROM")) {
        if (at(",")) {
            if (current.empty()) throw std::runtime_error("Empty SELECT expression.");
            projection_tokens.push_back(std::move(current)); current.clear(); ++pos;
        } else current.push_back(take());
    }
    if (current.empty()) throw std::runtime_error("Expected a SELECT expression.");
    projection_tokens.push_back(std::move(current));
    expect("FROM");

    std::vector<ColumnBinding> columns;
    std::vector<Source> sources;
    auto parse_source = [&]() -> Source {
        std::string name = take();
        Table* table = catalog ? catalog->get_table(name) : nullptr;
        if (!table) throw std::runtime_error("Table '" + name + "' does not exist.");
        std::string alias = name;
        if (at("AS")) { ++pos; alias = take(); }
        else if (pos < tokens.size() && !boundary()) alias = take();
        for (const Source& source : sources)
            if (to_upper(source.alias) == to_upper(alias))
                throw std::runtime_error("Duplicate table alias '" + alias + "'.");
        Source source{table, alias, columns.size(), 0};
        for (const ColumnDef& column : table->get_schema().get_columns()) {
            columns.push_back({alias, column.name, column.type});
            ++source.width;
        }
        sources.push_back(source);
        return source;
    };
    auto resolve = [&](const std::string& name) -> size_t {
        size_t dot = name.find('.');
        std::string qualifier = dot == std::string::npos ? "" : to_upper(name.substr(0, dot));
        std::string column = to_upper(dot == std::string::npos ? name : name.substr(dot + 1));
        size_t found = columns.size();
        for (size_t i = 0; i < columns.size(); ++i) {
            if (to_upper(columns[i].name) != column ||
                (!qualifier.empty() && to_upper(columns[i].source) != qualifier)) continue;
            if (found != columns.size()) throw std::runtime_error("Ambiguous column '" + name + "'.");
            found = i;
        }
        if (found == columns.size()) throw std::runtime_error("Column '" + name + "' does not exist.");
        return found;
    };
    Source first = parse_source();
    std::vector<JoinStep> steps;
    while (at("JOIN") || at("INNER") || at("LEFT") || at("RIGHT") || at("FULL") || at("CROSS")) {
        JoinKind kind = JoinKind::Inner;
        if (!at("JOIN")) {
            if (at("LEFT")) kind = JoinKind::Left;
            else if (at("RIGHT")) kind = JoinKind::Right;
            else if (at("FULL")) kind = JoinKind::Full;
            else if (at("CROSS")) kind = JoinKind::Cross;
            ++pos;
            if (at("OUTER")) ++pos;
        }
        expect("JOIN");
        Source source = parse_source();
        JoinStep step{source, kind, {}};
        if (kind != JoinKind::Cross) {
            expect("ON");
            do {
                std::string lhs = take();
                expect("=");
                std::string rhs = take();
                size_t left = resolve(lhs), right = resolve(rhs);
                if (left >= source.offset && right < source.offset) std::swap(left, right);
                if (left >= source.offset || right < source.offset)
                    throw std::runtime_error("JOIN condition must compare an earlier source with the new source.");
                if (columns[left].type != columns[right].type)
                    throw std::runtime_error("JOIN columns must have the same type.");
                step.conditions.emplace_back(left, right);
                if (!at("AND")) break;
                ++pos;
            } while (true);
        }
        steps.push_back(std::move(step));
    }
    if (steps.empty()) throw std::runtime_error("Expected JOIN clause.");

    std::vector<std::pair<size_t, std::string>> projection;
    bool count_only = projection_tokens.size() == 1 &&
        projection_tokens[0].size() == 4 && to_upper(projection_tokens[0][0]) == "COUNT" &&
        projection_tokens[0][1] == "(" && projection_tokens[0][2] == "*" && projection_tokens[0][3] == ")";
    if (!count_only) {
        for (const auto& expression : projection_tokens) {
            if (expression.empty()) throw std::runtime_error("Empty SELECT expression.");
            if (expression.size() == 1 && (expression[0] == "*" ||
                (expression[0].size() > 2 && expression[0].substr(expression[0].size() - 2) == ".*"))) {
                std::string qualifier = expression[0] == "*" ? "" :
                    to_upper(expression[0].substr(0, expression[0].size() - 2));
                size_t before = projection.size();
                for (size_t i = 0; i < columns.size(); ++i)
                    if (qualifier.empty() || to_upper(columns[i].source) == qualifier)
                        projection.emplace_back(i, columns[i].source + "." + columns[i].name);
                if (before == projection.size()) throw std::runtime_error("Unknown table alias in wildcard.");
            } else {
                if (expression.size() != 1 && !(expression.size() == 3 && to_upper(expression[1]) == "AS"))
                    throw std::runtime_error("Expected a column or column AS alias in SELECT.");
                size_t index = resolve(expression[0]);
                projection.emplace_back(index, expression.size() == 3 ? expression[2] : expression[0]);
            }
        }
        for (size_t i = 0; i < projection.size(); ++i)
            for (size_t j = 0; j < i; ++j)
                if (projection[i].second == projection[j].second)
                    throw std::runtime_error("Duplicate output column '" + projection[i].second + "'. Use AS aliases.");
    }

    Predicate filter = [](const Row&) { return true; };
    std::function<Predicate()> parse_or, parse_and, parse_predicate;
    parse_predicate = [&]() -> Predicate {
        if (at("(")) { ++pos; Predicate p = parse_or(); expect(")"); return p; }
        size_t column = resolve(take());
        if (at("IS")) {
            ++pos;
            bool negate = at("NOT");
            if (negate) ++pos;
            expect("NULL");
            return [column, negate](const Row& row) {
                Field field = row[column];
                return field.get_is_null() != negate;
            };
        }
        std::string op = to_upper(take());
        if (op != "=" && op != "!=" && op != "<>" && op != "<" && op != "<=" &&
            op != ">" && op != ">=" && op != "BETWEEN")
            throw std::runtime_error("Unsupported WHERE operator '" + op + "'.");
        std::string literal = take();
        if (upper_text(literal) == "NULL")
            throw std::runtime_error("Use IS NULL or IS NOT NULL to compare nulls.");
        Key value = literal_key(literal, columns[column].type);
        Key high = value;
        if (op == "BETWEEN") { expect("AND"); high = literal_key(take(), columns[column].type); }
        return [column, op, value, high](const Row& row) {
            Key actual;
            if (!key_at(row, column, actual)) return false;
            if (op == "BETWEEN") return actual >= value && actual <= high;
            return compare_keys(actual, op, value);
        };
    };
    parse_and = [&]() -> Predicate {
        Predicate left = parse_predicate();
        while (at("AND")) {
            ++pos; Predicate right = parse_predicate();
            left = [left, right](const Row& row) { return left(row) && right(row); };
        }
        return left;
    };
    parse_or = [&]() -> Predicate {
        Predicate left = parse_and();
        while (at("OR")) {
            ++pos; Predicate right = parse_and();
            left = [left, right](const Row& row) { return left(row) || right(row); };
        }
        return left;
    };
    if (at("WHERE")) { ++pos; filter = parse_or(); }

    std::vector<std::pair<size_t, bool>> ordering;
    if (at("ORDER")) {
        ++pos; expect("BY");
        do {
            std::string name = take();
            size_t index = columns.size();
            for (const auto& item : projection)
                if (to_upper(item.second) == to_upper(name)) { index = item.first; break; }
            if (index == columns.size()) index = resolve(name);
            bool descending = at("DESC");
            if (descending || at("ASC")) ++pos;
            ordering.emplace_back(index, descending);
            if (!at(",")) break;
            ++pos;
        } while (true);
    }
    size_t limit = std::numeric_limits<size_t>::max();
    if (at("LIMIT")) {
        ++pos;
        std::string value = take();
        if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
            throw std::runtime_error("LIMIT must be a nonnegative integer.");
        limit = std::stoull(value);
    }
    if (pos != tokens.size()) throw std::runtime_error("Unexpected token '" + tokens[pos] + "' in JOIN query.");

    auto indexed_column = [&](const JoinStep& step) -> int {
        if (step.kind != JoinKind::Inner && step.kind != JoinKind::Left) return -1;
        int column = static_cast<int>(step.conditions.front().second - step.source.offset);
        if (column == step.source.table->get_schema().get_primary_key_index() ||
            step.source.table->index_for_column(column)) return column;
        return -1;
    };
    bool has_hash = false, has_index = false, has_cross = false;
    for (const auto& step : steps) {
        if (step.kind == JoinKind::Cross) has_cross = true;
        else if (indexed_column(step) >= 0) has_index = true;
        else has_hash = true;
    }
    std::string plan = has_cross ? "Join with cross product" :
        has_index && has_hash ? "Mixed index and hash joins" :
        has_index ? "Index nested loop join" : "Hash join";
    if (explain) {
        std::ostringstream json;
        json << "[{\"plan\":" << json_string(plan) << ",\"tables\":[";
        for (size_t i = 0; i < sources.size(); ++i) {
            if (i) json << ",";
            json << json_string(sources[i].table->get_schema().get_table_name());
        }
        json << "],\"join_count\":" << steps.size() << "}]";
        return {true, plan, json.str(), 0};
    }

    int scanned = 0;
    std::vector<Row> rows;
    for (Tuple& tuple : first.table->scan_all()) {
        rows.push_back(tuple.get_tuple_fields()); ++scanned;
    }
    for (const JoinStep& step : steps) {
        int indexed = indexed_column(step);
        if (indexed >= 0) {
            std::vector<Row> joined;
            SecondaryIndex* secondary = step.source.table->index_for_column(indexed);
            for (const Row& left : rows) {
                Key key;
                std::vector<Tuple> matches;
                if (key_at(left, step.conditions.front().first, key)) {
                    if (secondary) matches = step.source.table->search_secondary(*secondary, &key, true, &key, true);
                    else if (std::holds_alternative<int>(key)) {
                        Tuple match({});
                        if (step.source.table->search_by_key(std::get<int>(key), match)) matches.push_back(match);
                    }
                }
                scanned += static_cast<int>(matches.size());
                bool matched = false;
                for (Tuple& match : matches) {
                    Row right = match.get_tuple_fields();
                    bool equal = true;
                    for (const auto& condition : step.conditions) {
                        Key a, b;
                        if (!key_at(left, condition.first, a) ||
                            !key_at(right, condition.second - step.source.offset, b) || a != b) {
                            equal = false; break;
                        }
                    }
                    if (!equal) continue;
                    Row combined = left;
                    combined.insert(combined.end(), right.begin(), right.end());
                    joined.push_back(std::move(combined));
                    matched = true;
                }
                if (!matched && step.kind == JoinKind::Left) {
                    Row combined = left;
                    for (size_t i = 0; i < step.source.width; ++i)
                        combined.emplace_back(columns[step.source.offset + i].type);
                    joined.push_back(std::move(combined));
                }
            }
            rows = std::move(joined);
            continue;
        }
        std::vector<Row> right_rows;
        for (Tuple& tuple : step.source.table->scan_all()) {
            right_rows.push_back(tuple.get_tuple_fields()); ++scanned;
        }
        std::unordered_map<Key, std::vector<size_t>> buckets;
        if (step.kind != JoinKind::Cross) {
            size_t right_col = step.conditions.front().second - step.source.offset;
            for (size_t i = 0; i < right_rows.size(); ++i) {
                Key key;
                if (key_at(right_rows[i], right_col, key)) buckets[key].push_back(i);
            }
        }
        std::vector<bool> matched_right(right_rows.size(), false);
        std::vector<Row> joined;
        auto append = [&](const Row& left, const Row* right) {
            Row combined = left;
            if (right) combined.insert(combined.end(), right->begin(), right->end());
            else for (size_t i = 0; i < step.source.width; ++i)
                combined.emplace_back(columns[step.source.offset + i].type);
            joined.push_back(std::move(combined));
        };
        for (const Row& left : rows) {
            bool matched = false;
            auto emit_match = [&](size_t right_index) {
                const Row& right = right_rows[right_index];
                for (const auto& condition : step.conditions) {
                    Key a, b;
                    if (!key_at(left, condition.first, a) ||
                        !key_at(right, condition.second - step.source.offset, b) || a != b) return;
                }
                matched = true;
                matched_right[right_index] = true;
                append(left, &right);
            };
            if (step.kind == JoinKind::Cross) {
                for (size_t i = 0; i < right_rows.size(); ++i) emit_match(i);
            } else {
                Key key;
                if (key_at(left, step.conditions.front().first, key)) {
                    auto found = buckets.find(key);
                    if (found != buckets.end()) for (size_t i : found->second) emit_match(i);
                }
            }
            if (!matched && (step.kind == JoinKind::Left || step.kind == JoinKind::Full)) append(left, nullptr);
        }
        if (step.kind == JoinKind::Right || step.kind == JoinKind::Full) {
            Row null_left;
            for (size_t i = 0; i < step.source.offset; ++i) null_left.emplace_back(columns[i].type);
            for (size_t i = 0; i < right_rows.size(); ++i)
                if (!matched_right[i]) append(null_left, &right_rows[i]);
        }
        rows = std::move(joined);
    }
    rows.erase(std::remove_if(rows.begin(), rows.end(), [&](const Row& row) { return !filter(row); }), rows.end());
    if (!ordering.empty()) {
        std::stable_sort(rows.begin(), rows.end(), [&](const Row& left, const Row& right) {
            for (const auto& order : ordering) {
                Key a, b;
                bool has_a = key_at(left, order.first, a), has_b = key_at(right, order.first, b);
                if (has_a != has_b) return order.second ? has_a : !has_a;
                if (has_a && a != b) return order.second ? b < a : a < b;
            }
            return false;
        });
    }
    const size_t matched_count = rows.size();
    const size_t available = std::min(matched_count, limit);
    const size_t begin_row = paged ? std::min(page_offset, available) : 0;
    const size_t end_row = paged ? std::min(available, begin_row + 200) : available;
    std::ostringstream json;
    json << "[";
    if (count_only) {
        if (limit > 0) json << "{\"COUNT(*)\":" << matched_count << "}";
    }
    else {
        for (size_t i = begin_row; i < end_row; ++i) {
            if (i != begin_row) json << ",";
            json << "{";
            for (size_t j = 0; j < projection.size(); ++j) {
                if (j) json << ",";
                json << json_string(projection[j].second) << ":" << field_json(rows[i][projection[j].first]);
            }
            json << "}";
        }
    }
    json << "]";
    QueryResult result{true, std::to_string(matched_count) + " joined row(s) matched.", json.str(),
                       static_cast<int>(count_only ? matched_count : end_row - begin_row), scanned};
    result.result_truncated = !count_only && end_row < available;
    result.result_limit = 200;
    result.query_table = first.table->get_schema().get_table_name();
    result.query_access_method = plan;
    return result;
}
