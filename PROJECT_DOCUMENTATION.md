# PROJECT_DOCUMENTATION.md — Relational Database Engine

> **Version:** 1.1.0 (Core Engine, Slotted Pages, LRU Buffer Pool Manager, B+ Tree Indexing, HTTP REST API & React Frontend Complete)  
> **Last Updated:** 2026-11-15

---

## Table of Contents

1. [Project Overview](#1-project-overview)
2. [Project Architecture](#2-project-architecture)
3. [Technology Stack](#3-technology-stack)
4. [Code Explanation & Class Hierarchy](#4-code-explanation--class-hierarchy)
   - [4.1 Field Class](#41-field-class)
   - [4.2 Tuple Class](#42-tuple-class)
   - [4.3 Page Class & Slotted Page Architecture](#43-page-class--slotted-page-architecture)
   - [4.4 DiskManager Class](#44-diskmanager-class)
   - [4.5 LRUReplacer Class](#45-lrureplacer-class)
   - [4.6 BufferPoolManager Class](#46-bufferpoolmanager-class)
   - [4.7 BPlusTree & BPlusTreeNode Classes](#47-bplustree--bplustreenode-classes)
   - [4.8 Schema & ColumnDef Classes](#48-schema--columndef-classes)
   - [4.9 Table Class](#49-table-class)
   - [4.10 Catalog Class](#410-catalog-class)
   - [4.11 HttpServer Class](#411-httpserver-class)
   - [4.12 React Frontend (Single Page App)](#412-react-frontend-single-page-app)
5. [Algorithms & Data Structures](#5-algorithms--data-structures)
6. [Execution Flow & Life Cycle of Operations](#6-execution-flow--life-cycle-of-operations)
7. [Implementation Details & Serialization](#7-implementation-details--serialization)
8. [REST API Documentation](#8-rest-api-documentation)
9. [Configuration, Build & Setup Guide](#9-configuration-build--setup-guide)
10. [Technical Decisions](#10-technical-decisions)
11. [Known Issues & Future Extensions](#11-known-issues--future-extensions)

---

## 1. Project Overview

### What Is This Project?

This is a **custom relational database engine** built from scratch in C++. It features low-level memory management, disk persistence using a **slotted page format**, an **in-memory LRU Buffer Pool Manager**, primary key indexing using an **Order-4 B+ Tree**, table and catalog management, JSON import/export, an **embedded C++ HTTP REST API server**, and an **interactive React web application** with live B+ Tree visualization.

### Why Build It?

Rather than relying on pre-existing database management systems (like SQLite, PostgreSQL, or MySQL), we implement every layer ourselves to demonstrate and master:
- **How databases organize and persist raw bytes on disk.**
- **How a Buffer Pool Manager caches pages in RAM to minimize expensive disk I/O.**
- **How B+ Trees enable $O(\log n)$ key search, insertion, deletion, and fast sequential range scans.**
- **How slotted pages prevent internal fragmentation and support variable-length records.**
- **How type systems, schemas, and catalogs structure relational tables.**
- **How a low-level C++ engine interfaces with modern web frontends (React) via RESTful JSON APIs.**

### Implemented Features

| Feature | Status | Description |
|---|---|---|
| **Storage Layer** | Complete | Slotted page format (4096 bytes), Field typing, Tuple serialization, DiskManager |
| **Buffer Pool Manager** | Complete | In-memory frame cache (16 frames per table), $O(1)$ LRU eviction replacer, pin counts, dirty writeback |
| **B+ Tree Index** | Complete | Custom Order-4 B+ Tree with node splitting, merging, borrowing, range search |
| **Schema Validation** | Complete | Typed column definitions (`INT`, `DOUBLE`, `BOOL`, `STRING`), nullability, PK flags |
| **Table Management** | Complete | BufferPoolManager integration, B+ Tree PK index, automatic disk allocation, full CRUD |
| **Range Queries** | Complete | Fast range search utilizing the leaf-node doubly linked list |
| **JSON Export/Import** | Complete | `records_to_json()`, `get_tree_json()`, `import_json()` |
| **Catalog System** | Complete | Manages multiple tables and independent `.db` disk files |
| **REST API Server** | Complete | Embedded C++ HTTP server using Winsock2 with full CORS support |
| **React Frontend** | Complete | React 18 + Tailwind CSS UI with table view, CRUD forms, and live B+ Tree visualizer |
| **CMake Build** | Complete | Cross-platform `CMakeLists.txt` build configuration |

---

## 2. Project Architecture

The database engine follows a strict **layered architecture**. Each layer abstracts specific responsibilities and communicates with the layer below it:

```
┌─────────────────────────────────────────────────────────────┐
│               React / Next.js Web Frontend                  │  (public/index.html)
│   - Live Records Grid, CRUD forms, B+ Tree SVG Visualizer   │
└──────────────────────────────┬──────────────────────────────┘
                               │ HTTP / JSON (Port 8080)
┌──────────────────────────────▼──────────────────────────────┐
│                    HTTP REST API Server                     │  (Include/Server/HttpServer.h)
│   - Winsock2 TCP listener, route dispatcher, CORS handler   │
└──────────────────────────────┬──────────────────────────────┘
                               │ C++ API Calls
┌──────────────────────────────▼──────────────────────────────┐
│                       Catalog Layer                         │  (Include/Catalog/Catalog.h)
│   - Multi-table management, creates/drops tables            │
└──────────────────────────────┬──────────────────────────────┘
                               │
┌──────────────────────────────▼──────────────────────────────┐
│                        Table Layer                          │  (Include/Catalog/Table.h)
│   - Schema enforcement, page chain coordination             │
│   - Coordinates BufferPoolManager and B+ Tree Index         │
└──────────────┬───────────────────────────────┬──────────────┘
               │                               │
┌──────────────▼──────────────┐ ┌──────────────▼──────────────┐
│       B+ Tree Index         │ │    Buffer Pool Manager      │  (Include/Storage/Buffer/)
│ (Include/Index/BPlusTree.h) │ │ - 16-frame in-memory cache  │
│ - Key -> RID (page_id, slot)│ │ - LRU eviction replacer     │
│ - Leaf Doubly-Linked List   │ │ - Pin counts & Dirty flags  │
└─────────────────────────────┘ └──────────────┬──────────────┘
                                               │
                                ┌──────────────▼──────────────┐
                                │        Slotted Pages        │  (Include/Storage/Page/Page.h)
                                │ - 4096-byte memory blocks   │
                                └──────────────┬──────────────┘
                                               │
                                ┌──────────────▼──────────────┐
                                │        Disk Manager         │  (Include/Storage/Disk/)
                                │ - Binary file I/O & Seek    │
                                └─────────────────────────────┘
```

---

## 3. Technology Stack

- **C++17**: Chosen for explicit control over memory layout, pointer arithmetic, zero-cost abstractions, and binary file I/O.
- **MinGW-W64 (g++ 16.2.0)**: Modern C++ compiler on Windows.
- **Windows Sockets (Winsock2 `ws2_32.lib`)**: Embedded, zero-dependency HTTP server directly inside the C++ backend.
- **React 18 & Tailwind CSS**: Modern, reactive user interface with components for tables, interactive CRUD, query runners, and dynamic B+ Tree diagrams.
- **Standard Library (`<vector>`, `<string>`, `<list>`, `<unordered_map>`, `<fstream>`, `<filesystem>`, `<sstream>`)**: Keeps the project self-contained, portable, and educational.

---

## 4. Code Explanation & Class Hierarchy

### 4.1 Field Class (`Include/Storage/Page/Field.h`, `src/Storage/Page/Field.cpp`)

- **Role**: Represents an atomic typed value in a table row (e.g. integer `42`, string `"Alice"`, double `3.85`, bool `true`).
- **Data Layout**:
  - `FieldType field_type`: Enum indicating `TYPE_INT`, `TYPE_DOUBLE`, `TYPE_BOOL`, or `TYPE_STRING`.
  - `union`: Memory-efficient storage sharing bytes across `int`, `double`, `bool`, and `const char*`.
  - `bool is_null`: Null indicator flag.
  - `int size`: Size in bytes of the payload.
- **Serialization Format**:
  - `[type_tag: 1 byte ('I'|'D'|'B'|'S')][is_null: 1 byte][size: 4 bytes][value_bytes: variable]`
  - `get_serialized_size()` returns $1 + 1 + 4 + \text{size} = 6 + \text{size}$ bytes.
- **Important Functions**:
  - `serialize_field(char* buffer)`: Writes the field bytes into a destination memory buffer.
  - `deserialize_field(char* buffer)`: Reads bytes from buffer, restores the type and value (with null-terminator safety for strings).

### 4.2 Tuple Class (`Include/Storage/Page/Tuple.h`, `src/Storage/Page/tuple.cpp`)

- **Role**: Represents a complete database record (row) composed of a sequence of `Field` objects.
- **Data Layout**:
  - `vector<Field> fields`: The ordered collection of fields in this record.
  - `bool is_deleted`: Soft-delete flag (allows $O(1)$ deletions without shifting subsequent memory).
  - `int size`: Total byte length of the serialized tuple.
- **Serialization Format**:
  - `[is_deleted: 1 byte][total_size: 4 bytes][num_fields: 4 bytes][Field 1][Field 2]...`
- **Important Functions**:
  - `serialize_tuple(char* buffer)`: Serializes header, field count, and all contained fields.
  - `deserialize_tuple(char* buffer)`: Deserializes the exact number of fields recorded in the header.
  - `mark_as_deleted()`: Flags the tuple as soft-deleted.

### 4.3 Page Class & Slotted Page Architecture (`Include/Storage/Page/Page.h`, `src/Storage/Page/Page.cpp`)

- **Role**: Fixed 4096-byte storage unit that hosts records on disk and in memory.
- **Slotted Page Design**:
  ```
  +-------------------------------------------------------------------------+
  | PageHeader                                                              |
  |  (page_id, num_of_tuples, num_of_deleted_tuples, offset_pointer)        |
  +-------------------------------------------------------------------------+
  | Slot 0 (offset, size, is_deleted)   ==> grows downwards                 |
  | Slot 1 (offset, size, is_deleted)                                       |
  | Slot 2 ...                                                              |
  +-------------------------------------------------------------------------+
  |                         --- FREE SPACE ---                              |
  +-------------------------------------------------------------------------+
  |                                                  <== Tuple 2 data       |
  |                                        <== Tuple 1 data                 |
  |                              <== Tuple 0 data                           |
  +-------------------------------------------------------------------------+
  ```
- **Why Slotted Page?**
  Variable-length records (e.g. strings of different lengths) cannot be accessed by simple multiplication (`index * size`). The slot table at the top stores fixed-size pointers to the variable-length tuples stored at the bottom.
- **Important Functions**:
  - `insert_tuple(Tuple tuple)`: Checks if free space $\ge (\text{tuple\_size} + \text{sizeof(Slot)})$. Writes tuple data backward from `offset_pointer`, registers a new slot, and returns the assigned `slot_num`. Correctly uses `num_of_tuples + num_of_deleted_tuples` to index slots without corrupting deleted entries.
  - `get_tuple(int slot_num, Tuple& tuple)`: Bounds-checks slot number, verifies `!slot.is_deleted`, and deserializes the tuple from the offset.
  - `delete_tuple(int slot_num)`: Flags the tuple and slot as deleted, updates `num_of_deleted_tuples`, keeping the slot table intact.
  - `update_tuple(int slot_num, Tuple new_tuple)`: In-place update if the new tuple fits in the old slot; otherwise marks old slot deleted and re-inserts.

### 4.4 DiskManager Class (`Include/Storage/Disk/disk_manager.h`, `src/Storage/Disk/disk_manager.cpp`)

- **Role**: Manages physical file I/O for database files (`.db`).
- **Key Responsibilities**:
  - Creates or opens binary database files.
  - Converts logical `page_id` into a physical file byte offset: $\text{offset} = \text{page\_id} \times \text{PAGE\_SIZE}$.
  - `write_page(int page_id, char* data)`: Seeks to offset and writes 4096 bytes.
  - `read_page(int page_id, char* data)`: Seeks to offset and reads 4096 bytes.
  - `allocate_new_page_id()`: Extends the file if capacity is reached and formats a new blank page.

### 4.5 LRUReplacer Class (`Include/Storage/Buffer/LRUReplacer.h`)

- **Role**: Implements the Least Recently Used (LRU) eviction algorithm to track unpinned buffer pool frames eligible for replacement.
- **Design & Performance**:
  - Uses a doubly-linked list (`std::list<int>`) combined with a hash table (`std::unordered_map<int, std::list<int>::iterator>`).
  - `pin(frame_id)`: Removes a frame from the replacer in $O(1)$ because it is in active use.
  - `unpin(frame_id)`: Adds a frame to the front of the candidate list in $O(1)$ when its pin count hits 0.
  - `victim(frame_id*)`: Selects and evicts the least recently used frame from the back in $O(1)$.

### 4.6 BufferPoolManager Class (`Include/Storage/Buffer/BufferPoolManager.h`, `src/Storage/Buffer/BufferPoolManager.cpp`)

- **Role**: Manages the in-memory cache of pages between the Table layer and the Disk layer.
- **Key Mechanisms**:
  - **Page Frames (`pages[pool_size]`)**: Fixed array of 4KB `Page` blocks kept in RAM.
  - **Page Table (`page_table`)**: Hash map mapping logical `page_id -> frame_id`.
  - **Pin Count (`pin_counts[frame_id]`)**: Prevents pages currently being read or modified from being evicted.
  - **Dirty Flag (`is_dirty[frame_id]`)**: Flags whether in-memory modifications have occurred. Dirty pages are automatically flushed to disk when evicted or during `flush_all_pages()`.
- **Important Functions**:
  - `fetch_page(page_id)`: Returns page pointer from cache if present (**Hit**); otherwise loads from disk into an available frame (**Miss**).
  - `unpin_page(page_id, is_dirty)`: Decrements the frame's pin count. If zero, marks it as an eviction candidate.
  - `new_page(page_id*)`: Allocates a new page on disk and places it into an available frame in memory.
  - `flush_page(page_id)` / `flush_all_pages()`: Writes dirty pages back to disk.

### 4.7 BPlusTree & BPlusTreeNode Classes (`Include/Index/BPlusTree.h`, `src/Index/BPlusTree.cpp`)

- **Role**: The core indexing engine. Provides $O(\log n)$ search, insert, delete, and $O(\log n + k)$ range queries on primary keys.
- **Node Structure**:
  - Order $M = 4$:
    - Internal nodes: up to $M - 1 = 3$ keys, up to $M = 4$ child pointers.
    - Leaf nodes: up to $M - 1 = 3$ keys and 3 `RID` values (`page_id`, `slot_num`).
    - Doubly linked leaves: `next_leaf` and `prev_leaf` pointers link all leaf nodes sequentially.
    - Temporary overflow slots: Arrays sized `MAX_KEYS + 2` and `MAX_CHILDREN + 2` so that a key can be temporarily inserted before a split occurs without buffer overflows.
- **Important Functions**:
  - `insert(int key, RID rid)`: Inserts into appropriate leaf; if `num_keys > MAX_KEYS`, triggers `split_leaf()`. Pushes the median key up into the parent internal node; if parent overflows, triggers `split_internal()`.
  - `search(int key, RID& result)`: Traverses from root to the correct leaf using routing keys, then searches within the leaf.
  - `range_search(int low, int high)`: Finds the starting leaf in $O(\log n)$, then walks along `next_leaf` collecting records until keys exceed `high`.
  - `remove(int key)`: Removes key from leaf. If leaf underflows ($< \text{MIN\_KEYS}$), attempts borrowing from adjacent sibling; if sibling cannot spare a key, merges the nodes.
  - `to_json()`: Serializes the entire tree hierarchy into nested JSON for visual rendering in the web UI.

### 4.8 Schema & ColumnDef Classes (`Include/Catalog/Schema.h`, `src/Catalog/Schema.cpp`)

- **Role**: Defines table structure, types, nullability, and primary key designation.
- **ColumnDef**:
  ```cpp
  struct ColumnDef {
      string name;
      FieldType type;
      bool is_primary_key;
      bool is_nullable;
  };
  ```
- **Important Functions**:
  - `validate_tuple(const Tuple& tuple)`: Verifies that every field matches the declared column type and respects nullability.
  - `serialize(char* buffer)` / `deserialize(char* buffer)`: Persists schema metadata.

### 4.9 Table Class (`Include/Catalog/Table.h`, `src/Catalog/Table.cpp`)

- **Role**: High-level manager for a single table. Coordinates between `BufferPoolManager`, slotted `Page` instances, and the `BPlusTree` primary index.
- **Important Functions**:
  - `insert_record(vector<Field> fields)`:
    1. Validates against `Schema`.
    2. Checks B+ Tree for duplicate primary keys (enforcing PK uniqueness).
    3. Fetches active page from `BufferPoolManager`. If full, allocates a new page via `buffer_pool->new_page()`.
    4. Inserts tuple into slotted page and marks frame dirty.
    5. Inserts `{key, RID(page_id, slot_num)}` into `primary_index`.
  - `search_by_key(int key, Tuple& result)`: Queries B+ Tree index in $O(\log n)$, fetches page from buffer pool, and extracts the tuple.
  - `range_search(int low, int high)`: Uses B+ Tree range scan to retrieve `RID`s, loads necessary pages via buffer pool, and returns matching `Tuple`s.
  - `update_record(int key, vector<Field> new_fields)`: Locates record via B+ Tree, updates the slotted page in memory, and rebalances index if slot changed.
  - `delete_record(int key)`: Soft-deletes record in slotted page via buffer pool, removes key from B+ Tree.
  - `scan_all()`: Scans all allocated pages for full-table operations.
  - `records_to_json()`: Serializes all table records into a JSON array of objects.
  - `get_tree_json()`: Returns JSON representation of the table's B+ Tree index.
  - `import_json(string json_str)`: Parses a JSON array of objects and batch-inserts records through the engine.

### 4.10 Catalog Class (`Include/Catalog/Catalog.h`, `src/Catalog/Catalog.cpp`)

- **Role**: Multi-table database coordinator.
- **Important Functions**:
  - `create_table(name, columns)`: Initializes a new `Table` with an independent `DiskManager` and `BufferPoolManager` mapped to `<name>.db` in `data/`.
  - `drop_table(name)`: Removes table from memory and deletes its `.db` file from disk.
  - `get_table(name)`: Returns pointer to the `Table` instance.
  - `list_tables()`: Returns a list of all active table names.
  - `to_json()`: Returns JSON metadata of all tables and their column schemas.

### 4.11 HttpServer Class (`Include/Server/HttpServer.h`, `src/Server/HttpServer.cpp`)

- **Role**: Embedded HTTP REST server providing access to all engine features via standard web protocols.
- **Key Responsibilities**:
  - Binds and listens on port 8080 using native Winsock2 TCP sockets.
  - Correctly parses incoming HTTP methods, URLs, query parameters (`?low=X&high=Y`), Content-Length headers, and request bodies.
  - Loops over `send()` to ensure large responses (e.g. 60KB HTML payloads or bulk record JSON) are delivered without truncation.
  - Injects standard CORS headers on every response (`Access-Control-Allow-Origin: *`, `OPTIONS` preflight).
  - Serves static web assets (`public/index.html`) with proper MIME types (`text/html`, `application/json`).

### 4.12 React Frontend (`public/index.html`)

- **Role**: Clean, responsive web dashboard built with React 18 and Tailwind CSS.
- **Components & Views**:
  - **Stats Bar**: Displays total records, tree height, tree order, page size (4096 B), and the active **LRU Buffer Pool (16 frames)**.
  - **Table Selector & Creator**: Lets users pick active tables or create new custom tables with typed column schemas (`INT`, `STRING`, `DOUBLE`, `BOOL`, PK radio button).
  - **Live Records Table**: Displays table records with column types, primary key badges, and delete actions.
  - **Interactive B+ Tree Visualizer**: Dynamically renders the B+ Tree index level-by-level. Internal routing nodes are displayed in purple with routing keys; leaf nodes are displayed in green with primary keys, physical disk Record IDs (`page_id:slot_num`), and leaf-link cues.
  - **Operations Panel**: Forms for record insertion, exact primary key search, range queries (`[low, high]`), and record updates.
  - **JSON Import / Export**: Text editor to paste raw JSON records for bulk loading, and a one-click button to download table records as `.json`.
  - **Engine Console**: Real-time activity log showing timestamps, HTTP status codes, and query execution results.

---

## 5. Algorithms & Data Structures

| Algorithm / Data Structure | Where Used | Role & Computational Complexity |
|---|---|---|
| **LRU Replacer** | `Include/Storage/Buffer/LRUReplacer.h` | Frame eviction. $O(1)$ pin, unpin, and victim selection using `std::list` + `std::unordered_map`. |
| **Buffer Pool Manager** | `Include/Storage/Buffer/BufferPoolManager.h` | In-memory frame caching. Hit lookup: $O(1)$. Prevents disk bottleneck by serving repeated reads from RAM. |
| **B+ Tree** | `Include/Index/BPlusTree.h` | Primary index. Search: $O(\log n)$, Insert: $O(\log n)$, Delete: $O(\log n)$, Range Scan: $O(\log n + k)$. All data pointers reside in leaf nodes; internal nodes only route. |
| **Doubly-Linked List** | Leaf nodes in `BPlusTreeNode` | Enables sequential scan across leaves during range queries without re-traversing the tree from the root. |
| **Slotted Page** | `Include/Storage/Page/Page.h` | Storage format within 4096-byte pages. Slot directory at the head, variable-length records at the tail. Insertion: $O(1)$, Tuple lookup: $O(1)$. |
| **Hash Table (`unordered_map`)** | `Catalog`, `DiskManager`, `page_table` | $O(1)$ page-to-frame mapping, table lookup, and page directory mapping. |
| **Tagged Binary Serialization** | `Field.cpp`, `tuple.cpp` | Compact, endian-safe serialization using fixed headers and `memcpy`. |

---

## 6. Execution Flow & Life Cycle of Operations

### Insertion Flow with Buffer Pool
```
User / Web Form / JSON Import (e.g. INSERT ID=102, Name="Bob", GPA=3.95)
   │
   ▼
Table::insert_record()
   ├── 1. Schema::validate_tuple() -> Verify column count & types
   ├── 2. BPlusTree::search(102) -> Verify primary key uniqueness
   ├── 3. BufferPoolManager::fetch_page(current_page_id)
   │       ├── If in page_table: return frame pointer immediately (Cache Hit)
   │       └── If not: read 4096 bytes from DiskManager into frame (Cache Miss)
   ├── 4. Page::insert_tuple() -> Write tuple into slotted page buffer in RAM
   │       └── If page full: BufferPoolManager::new_page(), retry on new frame
   ├── 5. BufferPoolManager::unpin_page(page_id, is_dirty=true) -> Mark frame dirty
   └── 6. BPlusTree::insert(102, RID{page_id, slot_num}) -> Update index with node split if required
```

### Search Flow (Point Query via Buffer Pool)
```
User / API Request (e.g. GET /api/tables/students/records/30)
   │
   ▼
Table::search_by_key(30)
   ├── 1. BPlusTree::search(30) -> Returns RID{page_id: 1, slot_num: 2} in O(log n)
   ├── 2. BufferPoolManager::fetch_page(1) -> Read from RAM frame (Cache Hit)
   ├── 3. Page::get_tuple(2) -> Read slot, deserialize tuple
   └── 4. BufferPoolManager::unpin_page(1, is_dirty=false)
```

---

## 7. Implementation Details & Serialization

### Binary Serialization Offsets
To prevent data corruption during disk persistence, records follow an exact byte format:

1. **Field Binary Format**:
   ```
   [1 Byte: Type Tag ('I','D','B','S')]
   [1 Byte: is_null (bool)]
   [4 Bytes: size (int)]
   [size Bytes: Raw Payload]
   ```

2. **Tuple Binary Format**:
   ```
   [1 Byte: is_deleted (bool)]
   [4 Bytes: total_size (int)]
   [4 Bytes: num_fields (int)]
   [Field 0 Bytes]
   [Field 1 Bytes]
   ...
   ```

3. **Slotted Page Binary Format (4096 Bytes Total)**:
   ```
   Bytes 0..15:     PageHeader (page_id, num_of_tuples, num_of_deleted_tuples, offset_pointer)
   Bytes 16..N:     Slot Array [Slot 0, Slot 1, ... Slot K] (each Slot is 12 bytes)
   Bytes N..P:      FREE SPACE
   Bytes P..4095:   Serialized Tuples (growing upward from end of buffer)
   ```

---

## 8. REST API Documentation

| Method | Endpoint | Description | Request Body |
|---|---|---|---|
| `GET` | `/api/tables` | Lists all tables and schemas | None |
| `POST` | `/api/tables` | Creates a new table | `{"name":"employees","columns":[{"name":"id","type":"INT","is_primary_key":true}, ...]}` |
| `DELETE` | `/api/tables/:name` | Drops a table and deletes its `.db` file | None |
| `GET` | `/api/tables/:name/records` | Fetches all live records in the table | None |
| `POST` | `/api/tables/:name/records` | Inserts a new record | `{"id": 100, "name": "Bruce", ...}` |
| `GET` | `/api/tables/:name/records/:id` | Searches record by primary key | None |
| `PUT` | `/api/tables/:name/records/:id` | Updates record by primary key | `{"id": 100, "name": "Bruce", ...}` |
| `DELETE` | `/api/tables/:name/records/:id` | Deletes record by primary key | None |
| `GET` | `/api/tables/:name/range?low=X&high=Y` | Range query between low and high keys | Query params `low` & `high` |
| `GET` | `/api/tables/:name/tree` | Returns B+ Tree hierarchy for visualizer | None |
| `POST` | `/api/tables/:name/import` | Bulk imports JSON records array | `[{"id": 1, ...}, {"id": 2, ...}]` |
| `GET` | `/api/tables/:name/export` | Downloads raw JSON array of records | None |
| `GET` | `/api/tables/:name/benchmark` | Real-time performance benchmark ($O(\log n)$ vs $O(n)$) & buffer pool stats | None |
| `GET` | `/` or `/index.html` | Serves the interactive React web dashboard | None |

### Frontend Architecture & Enterprise Design System
The frontend is a single-page React 18 application hosted directly by the C++ engine via `GET /`. It uses a modern Enterprise SaaS design system:
- **Main Background**: Soft White (`#F8FAFC`)
- **Sidebar Navigation**: Navy (`#172554`)
- **Card Surfaces**: Crisp White (`#FFFFFF`) with subtle border lines
- **Primary Accent / Brand**: Royal Blue (`#2563EB`)
- **Secondary Text / Subtitles**: Slate Blue (`#64748B`)
- **Main Headings & Body Text**: Charcoal (`#1E293B`)
- **Dividers & Table Borders**: Light Gray (`#E2E8F0`)

---

## 9. Configuration, Build & Setup Guide

### Prerequisites
- **Compiler**: `g++` with C++17 support (e.g. MinGW-W64 GCC 16.2.0).
- **Libraries**: `ws2_32.lib` (built into Windows).

### How to Build

#### Option A: Direct Compilation with g++
```powershell
g++ -std=c++17 -I"Include" src/Storage/Page/Field.cpp src/Storage/Page/tuple.cpp src/Storage/Page/Page.cpp src/Storage/Disk/disk_manager.cpp src/Storage/Buffer/BufferPoolManager.cpp src/Index/BPlusTree.cpp src/Catalog/Schema.cpp src/Catalog/Table.cpp src/Catalog/Catalog.cpp src/Server/HttpServer.cpp src/main.cpp -o server.exe -lws2_32
```

#### Option B: CMake Build
```powershell
mkdir build
cd build
cmake ..
cmake --build .
```

### Running the System
```powershell
# Start the server on port 8080:
.\server.exe 8080
```
Then open your web browser to:
```
http://localhost:8080/
```

### Running Unit Tests
```powershell
# Buffer Pool Manager Tests:
g++ -std=c++17 -I"Include" src/Storage/Page/Field.cpp src/Storage/Page/tuple.cpp src/Storage/Page/Page.cpp src/Storage/Disk/disk_manager.cpp src/Storage/Buffer/BufferPoolManager.cpp tests/test_buffer_pool.cpp -o tests/test_buffer_pool.exe
.\tests\test_buffer_pool.exe

# B+ Tree Tests:
g++ -std=c++17 -I"Include" src/Index/BPlusTree.cpp tests/test_bplustree.cpp -o tests/test_bplustree.exe
.\tests\test_bplustree.exe

# Catalog & Table Tests:
g++ -std=c++17 -I"Include" src/Storage/Page/Field.cpp src/Storage/Page/tuple.cpp src/Storage/Page/Page.cpp src/Storage/Disk/disk_manager.cpp src/Storage/Buffer/BufferPoolManager.cpp src/Index/BPlusTree.cpp src/Catalog/Schema.cpp src/Catalog/Table.cpp src/Catalog/Catalog.cpp tests/test_catalog.cpp -o tests/test_catalog.exe
.\tests\test_catalog.exe

# Performance Benchmark & Verification Suite:
g++ -std=c++17 -I"Include" -O2 src/Storage/Page/Field.cpp src/Storage/Page/tuple.cpp src/Storage/Page/Page.cpp src/Storage/Disk/disk_manager.cpp src/Storage/Buffer/BufferPoolManager.cpp src/Index/BPlusTree.cpp src/Catalog/Schema.cpp src/Catalog/Table.cpp src/Catalog/Catalog.cpp tests/test_benchmark.cpp -o tests/test_benchmark.exe
.\tests\test_benchmark.exe
```

---

## 10. Performance Benchmarks & Complexity Verification

The project includes an automated benchmark suite (`tests/test_benchmark.cpp`) specifically addressing the academic requirements:
> *"We will compare engine results with a simple reference list and measure operation counts or timings as the dataset grows."*

### Empirical Benchmark Results

Below are the actual benchmark numbers recorded across varying dataset sizes (with 16-frame LRU Buffer Pool):

| Dataset Size ($N$) | Insert Time (ms) | B+ Tree Lookup ($\mu s$) | Slotted Table Scan ($\mu s$) | Speedup Factor |
|:---:|:---:|:---:|:---:|:---:|
| **250** | 0.97 ms | 1.64 $\mu s$ | 177.41 $\mu s$ | **108.2x** |
| **500** | 0.53 ms | 1.52 $\mu s$ | 332.07 $\mu s$ | **218.5x** |
| **1,000** | 0.78 ms | 2.20 $\mu s$ | 527.50 $\mu s$ | **240.0x** |
| **2,000** | 1.39 ms | 4.48 $\mu s$ | 1,350.08 $\mu s$ | **301.5x** |

### Algorithmic Breakdown:
1. **B+ Tree Point Lookup ($O(\log_B N)$)**:
   - Root-to-leaf traversal takes at most $\lceil \log_B N \rceil$ comparisons.
   - For an Order-4 tree ($B=4$), 2,000 keys require only 5 to 6 node comparisons.
   - Touches exactly **1 target frame** in the LRU Buffer Pool to retrieve the physical record.
   - Query latency stays practically constant ($\approx 1.5 - 4.5 \mu s$).
2. **Full Table Scan ($O(N)$)**:
   - Iterates through every slotted page in the database table and checks every slot directory entry.
   - As $N$ doubles, execution time doubles proportionally ($177 \mu s \to 332 \mu s \to 527 \mu s \to 1,350 \mu s$).
3. **Speedup Factor**:
   - The B+ Tree index demonstrates a **100x to 300x acceleration** over unindexed linear scanning.

---

## 11. Technical Decisions

1. **Why Buffer Pool Manager with LRU Eviction?**
   - Disk access is $10^5$ times slower than RAM access. The Buffer Pool Manager maintains an in-memory frame cache of the most recently used pages, drastically reducing physical disk reads and writes.
2. **Why Pin Counts?**
   - In a concurrent or multi-step database operation, a page being examined cannot be replaced while a query is using it. Pin counts ensure that active pages cannot be evicted by the LRU replacer.
3. **Why B+ Tree over B Tree or Hash Index?**
   - In a traditional B Tree, both internal and leaf nodes store data pointers, reducing fanout. A B+ Tree stores data pointers strictly in leaves, allowing internal nodes to store many more keys (maximizing branching factor and minimizing tree height).
   - Unlike Hash Indexes, the linked leaf chain in a B+ Tree supports efficient, sorted range queries.
4. **Why Pre-allocated Overflow Slots in BPlusTreeNode?**
   - Splitting a node requires temporarily inserting the overflow key to determine the true median. By sizing keys array as `MAX_KEYS + 2`, we avoid separate dynamic memory allocations during split operations.
5. **Why Slotted Pages?**
   - Supports variable-length records (strings) with $O(1)$ slot-based lookups and eliminates external fragmentation.
6. **Why Soft Deletion?**
   - Avoids expensive memory shifts inside a page. Soft-deleted records are skipped during scans and can be reclaimed during page compaction.

---

## 12. Known Limitations & Future Roadmap

1. **Single Secondary Index**: Currently, the primary key is indexed automatically via B+ Tree. Secondary non-clustered indexes can be added.
2. **Crash Recovery / WAL (Write-Ahead Logging)**: In case of unexpected system crashes, unwritten dirty buffer pages can be lost. Implementing an ARIES-style write-ahead log would guarantee durability.
3. **Multi-Threaded Concurrency (Latches)**: The buffer pool and B+ Tree currently run in single-threaded request mode. Fine-grained reader-writer page latches could unlock parallel concurrent transactions.
