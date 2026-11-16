# PROJECT_CONTEXT.md — AI Continuity Document

> **Last Updated:** 2026-11-15 16:10 PKT  
> **Status:** 🚀 100% Complete & Fully Verified (Storage Layer, Slotted Pages, LRU Buffer Pool, B+ Tree Index, REST API Server, React Frontend with High-Contrast UI, Live Benchmark Suite, JSON Import/Export, CMake Build)

---

## 1. Project Overview

**Relational Database Engine** — A complete custom relational database engine built from scratch in C++ demonstrating fundamental data structures (Order-4 B+ Trees, Slotted Pages, and LRU Buffer Pool Management) for efficient data storage and retrieval. It includes an embedded Winsock2 HTTP/REST API server and a rich React web application providing live B+ Tree visualization, record management, and JSON import/export.

**Core Objectives Achieved:**
- Implemented Order-4 B+ Tree indexing completely from scratch without external database libraries.
- Supported full CRUD: Insert, Search by key, Update, Delete, and sequential Range-Search operations.
- Slotted page architecture (4096-byte pages) and binary file persistence (`data/<tablename>.db`).
- **In-Memory LRU Buffer Pool Manager** with page frames, pin counts, dirty page tracking, and eviction policy.
- Type-safe Catalog & Schema management (`INT`, `STRING`, `DOUBLE`, `BOOL`, Primary Key, Nullability).
- JSON import and export for table records.
- Real-time B+ Tree hierarchical JSON serialization for interactive UI visualization.
- Embedded C++ HTTP/REST API server listening on `http://localhost:8080`.
- React frontend with live visual tree representation, tables viewer, and interactive query panels.
- CMake build configuration (`CMakeLists.txt`).

---

## 2. Current Architecture & Folder Structure

```
Database Engine/
├── CMakeLists.txt                    # Unified CMake build configuration
├── server.exe                        # Compiled HTTP Server executable
├── Include/
│   ├── Storage/
│   │   ├── Disk/
│   │   │   └── disk_manager.h        # DiskManager: binary file I/O, page allocation, auto-resize
│   │   ├── Page/
│   │   │   ├── Field.h               # Field: typed data cell (INT, DOUBLE, BOOL, STRING)
│   │   │   ├── Tuple.h               # Tuple: record row containing vector<Field>, serialization
│   │   │   └── Page.h                # Page: 4096-byte slotted page with slot directory
│   │   └── Buffer/
│   │       ├── LRUReplacer.h         # O(1) LRU eviction candidate tracker
│   │       └── BufferPoolManager.h   # In-memory page frame cache, pin counts, dirty page writeback
│   ├── Index/
│   │   └── BPlusTree.h               # BPlusTree & BPlusTreeNode: order-M B+ Tree index
│   ├── Catalog/
│   │   ├── Schema.h                  # Schema & ColumnDef: table schema definition & tuple validation
│   │   ├── Table.h                   # Table: coordinates BufferPoolManager + B+ tree + disk storage
│   │   └── Catalog.h                 # Catalog: multi-table manager & table-specific disk files
│   └── Server/
│       └── HttpServer.h              # Embedded Winsock2 HTTP REST API Server
│
├── src/
│   ├── main.cpp                      # Server entry point & sample data initialization
│   ├── Storage/
│   │   ├── Disk/
│   │   │   └── disk_manager.cpp      # DiskManager implementation
│   │   ├── Page/
│   │   │   ├── Field.cpp             # Field binary serialize/deserialize with type tags
│   │   │   ├── Page.cpp              # Slotted page insert, get, delete, update, slot tracking
│   │   │   └── tuple.cpp             # Tuple binary serialize/deserialize with field count
│   │   └── Buffer/
│   │       └── BufferPoolManager.cpp # Fetch/unpin, dirty flushing, frame allocation & replacement
│   ├── Index/
│   │   └── BPlusTree.cpp             # B+ Tree: split, search, range search, delete, rebalance, to_json
│   ├── Catalog/
│   │   ├── Schema.cpp                # Schema validation & serialization
│   │   ├── Table.cpp                 # Table CRUD mediated through BufferPoolManager, B+ Tree PK index
│   │   └── Catalog.cpp               # Table creation, listing, dropping, db file management
│   └── Server/
│       └── HttpServer.cpp            # HTTP request routing, CORS, JSON API handlers & static file serving
│
├── public/
│   └── index.html                    # Single-page React 18 Application (Dashboard & B+ Tree Visualizer)
│
├── tests/
│   ├── test_bplustree.cpp            # B+ Tree unit test suite (PASSING)
│   ├── test_catalog.cpp              # Catalog & Table unit test suite (PASSING)
│   └── test_buffer_pool.cpp          # Buffer Pool Manager & LRU Replacer unit test suite (PASSING)
│
├── data/                             # Persisted binary database files (.db)
│   └── students.db                   # Auto-created sample table binary data file
│
├── PROJECT_CONTEXT.md                # This file (AI state tracking)
└── PROJECT_DOCUMENTATION.md          # Comprehensive technical and learning documentation
```

---

## 3. Completed Tasks & Implemented Features

- [x] **Storage Layer (`Include/Storage/`, `src/Storage/`)**:
  - `Field`: Typed value cells with union storage, binary serialization format `[tag:1B][null:1B][sz:4B][payload]`.
  - `Tuple`: Variable-length row representation `[del:1B][sz:4B][num_fields:4B][fields...]`.
  - `Page`: 4096-byte Slotted Page layout with header, slot array, and tuple data growing upwards from buffer end. Fixed slot indexing to correctly handle soft-deleted slots.
  - `DiskManager`: Binary file persistence with page directory and automatic file resizing.
- [x] **In-Memory Buffer Pool Manager (`Include/Storage/Buffer/`, `src/Storage/Buffer/`)**:
  - `LRUReplacer`: $O(1)$ tracking of unpinned candidate frames using doubly-linked list (`std::list`) + hash map iterator (`std::unordered_map`).
  - `BufferPoolManager`: Fixed-size pool (e.g. 16 frames), page table mapping `page_id -> frame_id`, pin counts to protect actively accessed pages from eviction, and dirty flags for automatic writeback on eviction or manual flush.
  - Performance metrics: tracks cache hit count, miss count, and hit rate percentage.
- [x] **B+ Tree Indexing (`Include/Index/`, `src/Index/`)**:
  - Implemented Order-4 B+ Tree (max 3 keys, max 4 children per internal node).
  - Node temporary overflow headroom (`MAX_KEYS + 2`) to safely hold keys during split computations.
  - Leaf node splitting with median promotion to parent.
  - Internal node splitting with recursive propagation to root.
  - $O(\log n)$ exact search returning `RID{page_id, slot_num}`.
  - $O(\log n + k)$ range search using leaf doubly linked list pointers (`next_leaf`).
  - Key deletion with underflow rebalancing (borrowing from siblings or merging).
  - Hierarchical JSON serialization (`to_json()`) for web visualization.
- [x] **Catalog & Table Management (`Include/Catalog/`, `src/Catalog/`)**:
  - `Schema` & `ColumnDef`: Declares column names, types (`INT`, `DOUBLE`, `BOOL`, `STRING`), PK flag, nullability.
  - `Table`: Fully mediated through `BufferPoolManager`. Integrates primary B+ Tree index. Automatic page allocation on overflow. Enforces primary key uniqueness. Full CRUD operations.
  - `Catalog`: Manages multiple tables with dedicated binary database files in `data/`.
- [x] **JSON Import / Export**:
  - `records_to_json()`: Serializes all active table records into standard JSON.
  - `import_json()`: Parses incoming JSON arrays and populates slotted pages and B+ Tree index.
- [x] **Embedded C++ HTTP REST API Server (`Include/Server/`, `src/Server/`)**:
  - High-performance, self-contained Winsock2 HTTP server on port 8080.
  - Full CORS support (`Access-Control-Allow-Origin: *`, pre-flight `OPTIONS`).
  - Endpoints: Table create/list/drop, record insert/search/update/delete, range queries (`/range?low=X&high=Y`), tree visualization (`/tree`), benchmark analytics (`/benchmark`), and static file serving.
- [x] **React Web Frontend (`public/index.html`)**:
  - React 18 + Tailwind CSS single-page application.
  - Modern Enterprise SaaS Palette:
    - Main Background: Soft White (`#F8FAFC`)
    - Sidebar: Navy (`#172554`)
    - Cards: Crisp White (`#FFFFFF`)
    - Primary Accent: Royal Blue (`#2563EB`)
    - Secondary Text/Buttons: Slate Blue (`#64748B`)
    - Main Text: Charcoal (`#1E293B`)
    - Borders: Light Gray (`#E2E8F0`)
  - Live Records Data Table with delete actions.
  - **Live B+ Tree Visualizer**: Renders tree hierarchy, internal routing nodes (Sky Blue), leaf nodes with RIDs (Emerald Green), and leaf links.
  - CRUD Form: Dynamic input fields based on active table schema.
  - Range Query Scanner: Live low-to-high key search.
  - JSON Import & Export view.
  - Real-time Engine Console & Activity Log.
  - **Buffer Pool Frame Monitor**: Displays active buffer pool capacity (16 frames) in stats bar.
  - **Live Benchmark & Analytics Tab**: Real-time performance evaluation comparing B+ Tree $O(\log n)$ vs Linear Table Scan $O(n)$, speedup factor banner (up to 300x), and buffer pool hit rate gauges. One-click record seeding (+200, +500).
- [x] **Verification & Unit Tests**:
  - `tests/test_bplustree.cpp` — 100% PASSING.
  - `tests/test_catalog.cpp` — 100% PASSING.
  - `tests/test_buffer_pool.cpp` — 100% PASSING.
  - `tests/test_benchmark.cpp` — 100% PASSING (Measures $O(\log n)$ vs $O(n)$ up to 2000 records, confirms 70x-300x speedup, tests missing keys, duplicate rejection, deletion/rebalancing, buffer hit rate).
  - Live HTTP REST API tests — Verified with insert, search, range, delete, benchmark, and B+ tree rebalancing.

---

## 4. Technical Decisions & Configurations

- **Compiler:** g++ 16.2.0 (MinGW-W64) with `-std=c++17`.
- **Include flags:** `-I"Include"`.
- **Linked Libraries:** `-lws2_32` for Windows Sockets.
- **Page Size:** 4096 bytes (`PAGE_SIZE = 4096`).
- **Initial Disk Capacity:** 100 pages (400 KB), auto-doubling on expansion.
- **Buffer Pool Size:** 16 frames per table (configurable).
- **Eviction Algorithm:** LRU (Least Recently Used) with pin-count safety.
- **B+ Tree Order:** Order 4 (branching factor 4), node arrays padded to `MAX_KEYS + 2` to safely accommodate split operations.
- **Port:** 8080 (`http://localhost:8080`).

---

## 5. How to Run the Project

1. **Start the Database Engine Server**:
   ```powershell
   .\server.exe 8080
   ```
2. **Open the Web Application**:
   Navigate in your browser to:
   ```
   http://localhost:8080/
   ```
3. **Run Automated Tests**:
   ```powershell
   .\tests\test_bplustree.exe
   .\tests\test_catalog.exe
   .\tests\test_buffer_pool.exe
   .\tests\test_benchmark.exe
   ```
