#include "Catalog/DatabaseManager.h"
#include "Query/QueryParser.h"
#include <chrono>
#include <iostream>
#include <stdexcept>

static void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int main() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    DatabaseManager db("large-read-check-" + std::to_string(stamp));
    Catalog* catalog = db.get_catalog("test");
    require(catalog->create_table("items", {
        {"id", FieldType::TYPE_INT, true, false},
        {"category", FieldType::TYPE_INT, false, true},
        {"name", FieldType::TYPE_STRING, false, true}}), "Table creation failed");
    Table* table = catalog->get_table("items");
    for (int id = 1; id <= 300000; ++id) {
        require(table->insert_record({Field(FieldType::TYPE_INT, id),
            Field(FieldType::TYPE_INT, id % 10), Field(FieldType::TYPE_STRING, "sample")}),
            "Insert failed");
    }
    QueryParser parser(catalog);
    auto run = [&](const char* sql) {
        const auto start = std::chrono::steady_clock::now();
        QueryResult result = parser.execute(sql);
        require(result.success, result.message.c_str());
        std::cout << sql << " | scanned " << result.rows_scanned << " | "
                  << std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::steady_clock::now() - start).count() << " ms\n";
        return result;
    };
    auto point = run("SELECT * FROM items WHERE id = 300000");
    require(point.used_primary_index && point.rows_scanned == 1 &&
            point.json_data.find("\"id\":300000") != std::string::npos, "Point lookup failed");
    auto page = run("SELECT * FROM items LIMIT 1 OFFSET 299999");
    require(page.json_data.find("\"id\":300000") != std::string::npos, "Page offset failed");
    auto ordered = run("SELECT * FROM items ORDER BY id LIMIT 1 OFFSET 299999");
    require(ordered.json_data.find("\"id\":300000") != std::string::npos, "Indexed offset failed");
    auto descending = run("SELECT * FROM items ORDER BY id DESC LIMIT 1");
    require(descending.json_data.find("\"id\":300000") != std::string::npos, "Descending order failed");
    auto preview = run("SELECT * FROM items");
    require(preview.rows_affected == 200 && preview.result_truncated, "Preview was not bounded");
    parser.set_result_page(200);
    auto more = run("SELECT id FROM items LIMIT 405 OFFSET 10");
    require(more.result_truncated && more.rows_affected == 200 && more.json_data.find("{\"id\":211}") == 1, "Second page failed");
    parser.set_result_page(400);
    auto last = run("SELECT id FROM items LIMIT 405 OFFSET 10");
    require(!last.result_truncated && last.rows_affected == 5, "Final page failed");
    parser.set_result_page(0);
    auto count = run("SELECT COUNT(*) FROM items");
    require(count.json_data.find("300000") != std::string::npos, "Count failed");
    auto filtered = run("SELECT * FROM items WHERE category = 7 LIMIT 2");
    require(filtered.rows_affected == 2 && filtered.rows_scanned <= 20, "Streaming filter failed");
    auto sorted = run("SELECT * FROM items ORDER BY category DESC LIMIT 3");
    require(sorted.rows_affected == 3 && sorted.json_data.find("\"category\":9") != std::string::npos,
            "Bounded sort failed");
}
