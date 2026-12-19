cmake_minimum_required(VERSION 3.15)
project(RelationalDatabaseEngine VERSION 1.0.0 LANGUAGES CXX)

find_package(Threads REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Include directories
include_directories(Include)

# Source files for core storage and index engine
set(CORE_SOURCES
    src/Storage/Page/Field.cpp
    src/Storage/Page/tuple.cpp
    src/Storage/Page/Page.cpp
    src/Storage/Disk/disk_manager.cpp
    src/Storage/Buffer/BufferPoolManager.cpp
    src/Index/BPlusTree.cpp
    src/Catalog/Schema.cpp
    src/Catalog/Table.cpp
    src/Catalog/Catalog.cpp
    src/Catalog/DatabaseManager.cpp
    src/Transaction/TransactionManager.cpp
    src/Query/QueryParser.cpp
    src/Query/JoinExecutor.cpp
    src/Auth/SHA256.cpp
    src/Auth/AuthManager.cpp
)

# Core library
add_library(dbengine_core STATIC ${CORE_SOURCES})

# Platform socket libraries
if(WIN32)
    set(EXTRA_LIBS ws2_32 advapi32)
else()
    set(EXTRA_LIBS "")
endif()

# Main HTTP REST Server Executable
add_executable(server src/Server/HttpServer.cpp src/main.cpp)
target_link_libraries(server PRIVATE dbengine_core ${EXTRA_LIBS} Threads::Threads)
option(DBENGINE_SYNC_ROOT_SERVER "Copy the server executable to the workspace root" ON)
if(WIN32 AND DBENGINE_SYNC_ROOT_SERVER AND NOT CMAKE_CURRENT_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
    add_custom_command(TARGET server POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            "-DSOURCE=$<TARGET_FILE:server>"
            "-DDESTINATION=${CMAKE_SOURCE_DIR}/server${CMAKE_EXECUTABLE_SUFFIX}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/SyncServer.cmake"
        VERBATIM)
endif()

# Unit Tests
enable_testing()

add_executable(test_bplustree src/Index/BPlusTree.cpp tests/test_bplustree.cpp)
add_test(NAME TestBPlusTree COMMAND test_bplustree)

add_executable(test_catalog ${CORE_SOURCES} tests/test_catalog.cpp)
add_test(NAME TestCatalog COMMAND test_catalog)

add_executable(test_buffer_pool ${CORE_SOURCES} tests/test_buffer_pool.cpp)
add_test(NAME TestBufferPool COMMAND test_buffer_pool)

add_executable(test_benchmark ${CORE_SOURCES} tests/test_benchmark.cpp)
add_test(NAME TestBenchmark COMMAND test_benchmark)

add_executable(test_query_parser ${CORE_SOURCES} tests/test_query_parser.cpp)
add_test(NAME TestQueryParser COMMAND test_query_parser)

add_executable(test_auth ${CORE_SOURCES} tests/test_auth.cpp)
target_link_libraries(test_auth PRIVATE ${EXTRA_LIBS})
add_test(NAME TestAuth COMMAND test_auth)

add_executable(test_wal_settings tests/test_wal_settings.cpp)
target_link_libraries(test_wal_settings PRIVATE dbengine_core ${EXTRA_LIBS} Threads::Threads)
add_test(NAME TestWalSettings COMMAND test_wal_settings)

add_executable(test_large_reads EXCLUDE_FROM_ALL tests/test_large_reads.cpp)
target_link_libraries(test_large_reads PRIVATE dbengine_core ${EXTRA_LIBS} Threads::Threads)
