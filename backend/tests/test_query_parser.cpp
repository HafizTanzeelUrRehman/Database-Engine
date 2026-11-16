#include "Catalog/Catalog.h"
#include "Query/QueryParser.h"
#include <iostream>
#include <cassert>
#include <filesystem>

using namespace std;

void test_sql_queries() {
    cout << "--- Testing SQL Query Parser ---" << endl;

    if (filesystem::exists("test_sql.db")) {
        filesystem::remove("test_sql.db");
    }

    Catalog catalog(".");
    QueryParser qp(&catalog);

    // 1. CREATE TABLE
    cout << "1. Executing CREATE TABLE..." << endl;
    auto res = qp.execute("CREATE TABLE test_sql (id INT PRIMARY KEY, name STRING, salary DOUBLE, dept STRING)");
    cout << "   " << res.message << endl;
    assert(res.success);

    // 2. SHOW TABLES
    cout << "2. Executing SHOW TABLES..." << endl;
    res = qp.execute("SHOW TABLES");
    cout << "   " << res.json_data << endl;
    assert(res.success);
    assert(res.json_data.find("test_sql") != string::npos);

    // 3. DESCRIBE
    cout << "3. Executing DESCRIBE..." << endl;
    res = qp.execute("DESCRIBE test_sql");
    cout << "   " << res.json_data << endl;
    assert(res.success);
    assert(res.json_data.find("salary") != string::npos);

    // 4. INSERT INTO
    cout << "4. Executing INSERTs..." << endl;
    res = qp.execute("INSERT INTO test_sql VALUES (1, 'Alice', 95000.0, 'Engineering')");
    assert(res.success);
    res = qp.execute("INSERT INTO test_sql (id, name, salary, dept) VALUES (2, 'Bob', 65000.0, 'HR')");
    assert(res.success);
    res = qp.execute("INSERT INTO test_sql VALUES (3, 'Charlie', 85000.0, 'Engineering')");
    assert(res.success);
    res = qp.execute("INSERT INTO test_sql VALUES (4, 'Diana', 50000.0, 'Sales')");
    assert(res.success);
    cout << "   4 records inserted successfully." << endl;

    // 5. SELECT * FROM
    cout << "5. Executing SELECT * FROM..." << endl;
    res = qp.execute("SELECT * FROM test_sql");
    cout << "   Result: " << res.json_data << endl;
    assert(res.success);
    assert(res.rows_affected == 4);

    // 6. SELECT WHERE (equality)
    cout << "6. Executing SELECT WHERE id = 1..." << endl;
    res = qp.execute("SELECT * FROM test_sql WHERE id = 1");
    cout << "   Result: " << res.json_data << endl;
    assert(res.success);
    assert(res.rows_affected == 1);
    assert(res.json_data.find("Alice") != string::npos);

    // 7. SELECT WHERE (comparison >)
    cout << "7. Executing SELECT WHERE salary > 70000..." << endl;
    res = qp.execute("SELECT name, salary FROM test_sql WHERE salary > 70000");
    cout << "   Result: " << res.json_data << endl;
    assert(res.success);
    assert(res.rows_affected == 2); // Alice (95k) and Charlie (85k)

    // 8. SELECT COUNT(*)
    cout << "8. Executing SELECT COUNT(*)..." << endl;
    res = qp.execute("SELECT COUNT(*) FROM test_sql WHERE dept = 'Engineering'");
    cout << "   Result: " << res.json_data << endl;
    assert(res.success);
    assert(res.rows_affected == 2);

    // 9. SELECT ORDER BY and LIMIT
    cout << "9. Executing SELECT ORDER BY salary DESC LIMIT 2..." << endl;
    res = qp.execute("SELECT * FROM test_sql ORDER BY salary DESC LIMIT 2");
    cout << "   Result: " << res.json_data << endl;
    assert(res.success);
    assert(res.rows_affected == 2);
    // First should be Alice
    assert(res.json_data.find("Alice") < res.json_data.find("Charlie"));

    // 10. UPDATE WHERE
    cout << "10. Executing UPDATE..." << endl;
    res = qp.execute("UPDATE test_sql SET salary = 72000.0 WHERE id = 2");
    cout << "   " << res.message << endl;
    assert(res.success);
    res = qp.execute("SELECT salary FROM test_sql WHERE id = 2");
    assert(res.json_data.find("72000") != string::npos);

    // 11. DELETE WHERE
    cout << "11. Executing DELETE WHERE..." << endl;
    res = qp.execute("DELETE FROM test_sql WHERE id = 4");
    cout << "   " << res.message << endl;
    assert(res.success);
    res = qp.execute("SELECT COUNT(*) FROM test_sql");
    assert(res.rows_affected == 3);

    // 12. DROP TABLE
    cout << "12. Executing DROP TABLE..." << endl;
    res = qp.execute("DROP TABLE test_sql");
    cout << "   " << res.message << endl;
    assert(res.success);

    cout << "\n>>> ALL SQL QUERY PARSER TESTS PASSED! <<<" << endl;
}

int main() {
    test_sql_queries();
    return 0;
}
