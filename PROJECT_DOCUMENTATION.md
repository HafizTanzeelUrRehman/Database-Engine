# Relational Database Engine

This project is a small relational database engine written in C++17 with a React interface. It stores rows in files, caches pages in memory, and uses indexes to find records. The browser provides a SQL console, a table viewer, a B+ tree visualization, and a buffer pool inspector. These views let you follow a query from the SQL statement down to the pages it accesses.

## Running the project

On Windows, install Node.js with npm, CMake, and a MinGW toolchain that provides g++ and MinGW Makefiles. From the repository root, run:

```powershell
Set-Location frontend
npm ci
npm run start:app
```

Open http://localhost:8080. On a fresh data directory, the app prompts you to set up the first account.

The startup script builds the frontend into `frontend/dist`, compiles the server, and runs `build/app/server.exe` from the repository root. The server prefers the Vite build when it is present and can otherwise serve the bundled site in `public`. The frontend source and HTML entry point are in `frontend`. The files in `public` are generated output.

To build and run the C++ server separately on Windows, use these commands from the repository root:

```powershell
cmake -S backend -B build/app -G "MinGW Makefiles" "-DCMAKE_EXE_LINKER_FLAGS=-static -static-libgcc -static-libstdc++" -DDBENGINE_SYNC_ROOT_SERVER=OFF
cmake --build build/app --target server -j 4
.\build\app\server.exe 8080
```

GitHub contains the source and bundled frontend. The executable and runtime database files are local build and application outputs. Run the server from the repository root so its relative paths resolve to the expected folders.

## Following a request through the engine

The React app sends HTTP requests to the C++ server. The [HTTP server](backend/src/Server/HttpServer.cpp) checks the session and routes the request. SQL requests go to the [query parser](backend/src/Query/QueryParser.cpp). The [database manager](backend/src/Catalog/DatabaseManager.cpp) provides access to named schemas, each with its own catalog.

Suppose an indexed lookup asks for student 102. The catalog locates the students table by name. The table asks its primary index for the record ID, which contains a page ID and a slot number. It fetches the page through the buffer pool, reads the tuple at that slot, then releases its pin. The server returns the result as JSON.

## Catalog and table definitions

The [catalog](backend/src/Catalog/Catalog.cpp) uses two hash maps. One maps a table name to its Table object. The other maps the same name to the DiskManager that owns the connection to its database file. The catalog destroys tables before their disk managers so the buffer pools can write back dirty pages during shutdown.

A [table schema](backend/src/Catalog/Schema.cpp) stores ordered column definitions and foreign key definitions in vectors. It identifies the primary key column and checks whether the values in a tuple match the expected types and nullability. The database manager also uses the word schema for a named group of tables. A Schema object describes one table.

Each catalog directory has a binary `.catalog` file containing table definitions and secondary index definitions. Catalog changes are written to a temporary file before the metadata file is replaced. When the engine reopens a catalog, it loads the definitions and restores tables in passes so that referenced tables can be created before dependent tables.

The [Table class](backend/src/Catalog/Table.cpp) coordinates inserts, updates, deletes, indexed lookups, and scans. The catalog supplies checks that involve multiple tables. For example, a foreign key check looks for a matching parent record. The current implementation scans the parent table for this check. A parent row cannot be deleted or have its key changed while another row still references that key.

## Storage and the buffer pool

A [Page](backend/src/Storage/Page/Page.cpp) holds 4,096 bytes. The page header and slot directory grow from the start of the page, while serialized rows grow from the end. Each slot stores a row's offset, size, and deletion flag. The page checks that both the row and its slot fit before inserting it. A row that exceeds the capacity of an empty page cannot be stored by this layout.

A [Tuple](backend/src/Storage/Page/tuple.cpp) holds a vector of fields. It serializes a deletion flag, the total tuple size, and the field count before serializing each [Field](backend/src/Storage/Page/Field.cpp). A field records its type, null status, size, and value. The integer, double, boolean, and string types use this same general layout.

The [disk manager](backend/src/Storage/Disk/disk_manager.cpp) reads and writes whole pages. Its directory maps a page ID to the starting byte of that page in the database file. It rebuilds the directory from page headers when opening an existing file. The file stream's flush operation pushes buffered output to the operating system. The separate sync operation requests durable storage.

The [buffer pool manager](backend/src/Storage/Buffer/BufferPoolManager.cpp) keeps a fixed array of page frames in RAM. A hash map maps a cached page ID to its frame number. A fetch increments the frame's pin count so it cannot be reused while the caller is using it. The caller unpins the page when finished and indicates whether it was modified. Dirty pages are written back before their frames are reused.

When no empty frame remains, the [LRU replacer](backend/Include/Storage/Buffer/LRUReplacer.h) chooses from the unpinned frames. A doubly linked list maintains their order and a hash map locates list nodes by frame number. If every frame is pinned and the requested page is absent, the fetch fails. The buffer pool inspector reports cached pages, pins, dirty flags, and hit and miss counts.

## Indexes and query plans

The [primary B+ tree](backend/src/Index/BPlusTree.cpp) maps integer keys to record IDs. Internal nodes guide the search, and links between leaves let a range lookup continue through adjacent entries. An index traversal can find a range in O(log n + k) time for k matching entries. Fetching the actual rows adds page access and decoding work.

A [secondary index](backend/Include/Index/SecondaryIndex.h) can index another column and associate a value with multiple primary keys. The SQL engine can use an index for supported conditions and can scan the table when an index is unsuitable. Use EXPLAIN in the SQL console to inspect the access path for a supported query.

## Transactions and concurrent access

The [transaction manager](backend/src/Transaction/TransactionManager.cpp) associates transaction state with a session. The HTTP server passes the session token to query execution, so BEGIN, later statements, and COMMIT or ROLLBACK can belong to the same transaction across requests.

Shared table locks allow compatible reads. Exclusive table locks protect writes from conflicting access. The manager tracks which transactions hold locks and builds a wait for graph when a transaction is blocked. It checks for a cycle to detect a deadlock. The isolation level and transaction outcome determine when locks are released.

Before images support rollback. The write ahead log supports recovery when logging is enabled. The buffer pool mutex separately protects its in memory bookkeeping during operations such as fetching or unpinning a frame.

## API entry points

The browser uses `POST /api/query` for SQL, `GET /api/schemas` and `GET /api/tables` to browse the database, and `GET /api/tables/{name}/records` to display rows. The same table route prefix provides `/range`, `/tree`, and `/buffer-pool` for range results, index visualization, and buffer pool statistics. Sign in before calling the protected database routes. For exact methods, parameters, and error responses, see the HTTP server source.

## Testing

After configuring the backend with CMake, build the test executables and run CTest from the repository root.

```powershell
cmake --build build/app -j 4
ctest --test-dir build/app --output-on-failure
```

The suite includes tests for the B+ tree, catalog, buffer pool, SQL parser, authentication, and WAL settings, along with a benchmark. Benchmark results depend on the dataset, cache state, and machine.

## Current scope

The SQL engine supports a subset of SQL. The page format stores each row in one page, and deleted slots are not compacted by the current page implementation. The storage code uses binary layouts intended for this engine. Treat database files as local runtime data and use the application's export feature when moving records between installations.
