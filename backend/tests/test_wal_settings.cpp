#include "Catalog/DatabaseManager.h"
#include "Transaction/TransactionManager.h"
#include <chrono>
#include <filesystem>
#include <stdexcept>

static void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int main() {
    const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = std::filesystem::path("wal-settings-check-" + std::to_string(suffix));
    const std::string wal = (dir / "transactions.wal").string();
    {
        DatabaseManager database(dir.string());
        Catalog* catalog = database.get_catalog("test");
        require(catalog && catalog->create_table("items", {
                    {"id", FieldType::TYPE_INT, true, false},
                    {"name", FieldType::TYPE_STRING, false, true},
                    {"amount", FieldType::TYPE_DOUBLE, false, true}}),
                "Could not create test table");
        require(catalog->create_table("pages", {
                    {"id", FieldType::TYPE_INT, true, false},
                    {"name", FieldType::TYPE_STRING, false, true}}), "Could not create paging table");
        Table* pages = catalog->get_table("pages");
        const std::string name(100, 'x');
        for (int id = 0; id < 400; ++id) {
            require(pages->insert_record({Field(FieldType::TYPE_INT, id),
                Field(FieldType::TYPE_STRING, name.c_str())}), "Paging insert failed");
        }
        require(pages->delete_record(1), "Paging delete failed");
        const std::string page = pages->records_to_json(30, 2);
        require(page.find("\"id\":31") != std::string::npos &&
                page.find("\"id\":32") != std::string::npos, "Offset after deleted row was incorrect");
        require(pages->flush_storage(), "Paging flush failed");
        Table* table = catalog->get_table("items");
        TransactionManager transactions(wal, database.is_wal_enabled());
        std::string error;
        auto insert = [&](int id) {
            bool owns = false;
            require(transactions.begin_statement("test", "test", "items", table, true, owns, error),
                    "Could not begin statement");
            require(table->insert_record({Field(FieldType::TYPE_INT, id),
                Field(FieldType::TYPE_STRING, "taxi"), Field(FieldType::TYPE_DOUBLE, 12.5)}), "Insert failed");
            require(transactions.finish_statement("test", owns, true, error), "Commit failed");
        };
        insert(1);
        require(std::filesystem::file_size(wal) > 0, "Enabled WAL was empty");
        require(transactions.configure_wal(false, database, error), "Could not disable WAL");
        require(std::filesystem::file_size(wal) == 0, "Checkpoint did not retire WAL");
        insert(2);
        require(std::filesystem::file_size(wal) == 0, "Disabled WAL grew");
    }
    {
        DatabaseManager database(dir.string());
        require(!database.is_wal_enabled(), "WAL setting did not persist");
        Table* table = database.get_catalog("test")->get_table("items");
        require(table && table->get_record_count() == 2, "Committed records did not persist");
        Tuple found({});
        require(table->search_by_key(2, found), "Primary index did not reopen");
        require(found.get_field(1).get_value_string() == "taxi" &&
                found.get_field(2).get_value_double() == 12.5, "Stored values did not reopen");
        TransactionManager transactions(wal, database.is_wal_enabled());
        std::string error;
        require(transactions.configure_wal(true, database, error), "Could not enable WAL");
        require(database.is_wal_enabled(), "WAL setting did not update");
        bool owns = false;
        require(transactions.begin_statement("test", "test", "items", table, true, owns, error),
                "Could not begin enabled statement");
        require(table->insert_record({Field(FieldType::TYPE_INT, 3),
            Field(FieldType::TYPE_STRING, "taxi"), Field(FieldType::TYPE_DOUBLE, 12.5)}), "Enabled insert failed");
        require(transactions.finish_statement("test", owns, true, error), "Enabled commit failed");
        require(std::filesystem::file_size(wal) > 0, "Re-enabled WAL did not grow");
    }
    {
        DatabaseManager database(dir.string());
        require(database.is_wal_enabled(), "Enabled setting did not persist");
        Tuple found({});
        require(database.get_catalog("test")->get_table("items")->search_by_key(3, found),
                "Logged record did not survive restart");
    }
}
