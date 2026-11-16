import React, { useState, useEffect } from 'react';
import Sidepane from './components/sidepane.jsx';
import Navbar from './components/navbar.jsx';
import StatsCards from './components/StatsCards.jsx';
import RecordsTable from './components/RecordsTable.jsx';
import SqlConsole from './components/SqlConsole.jsx';
import BPlusTreeVisualizer from './components/BPlusTreeVisualizer.jsx';
import CrudOperations from './components/CrudOperations.jsx';
import ImportExport from './components/ImportExport.jsx';
import BenchmarkAnalytics from './components/BenchmarkAnalytics.jsx';
import ActivityLog from './components/ActivityLog.jsx';
import NewTableModal from './components/NewTableModal.jsx';

const API_BASE = import.meta.env?.VITE_API_BASE || 
    (typeof window !== 'undefined' && window.location.port === "8080" 
        ? "/api" 
        : "http://localhost:8080/api");

export default function App() {
    const [tables, setTables] = useState([]);
    const [selectedTable, setSelectedTable] = useState("");
    const [schema, setSchema] = useState(null);
    const [records, setRecords] = useState([]);
    const [treeData, setTreeData] = useState(null);
    const [activeTab, setActiveTab] = useState("records");
    const [loading, setLoading] = useState(false);
    const [logs, setLogs] = useState([]);

    // Form states
    const [insertForm, setInsertForm] = useState({});
    const [searchKey, setSearchKey] = useState("");
    const [searchResult, setSearchResult] = useState(null);
    const [rangeLow, setRangeLow] = useState("");
    const [rangeHigh, setRangeHigh] = useState("");
    const [rangeResults, setRangeResults] = useState([]);
    const [importText, setImportText] = useState("");
    const [newTableName, setNewTableName] = useState("");
    const [newColumns, setNewColumns] = useState([
        { name: "id", type: "INT", is_primary_key: true, is_nullable: false },
        { name: "name", type: "STRING", is_primary_key: false, is_nullable: false },
        { name: "dept", type: "STRING", is_primary_key: false, is_nullable: false },
        { name: "score", type: "DOUBLE", is_primary_key: false, is_nullable: false }
    ]);
    const [showNewTableModal, setShowNewTableModal] = useState(false);
    const [benchmarkData, setBenchmarkData] = useState(null);
    const [benchmarkLoading, setBenchmarkLoading] = useState(false);

    // SQL Console states
    const [sqlQuery, setSqlQuery] = useState("SELECT * FROM students WHERE gpa > 3.7;");
    const [sqlResult, setSqlResult] = useState(null);
    const [sqlExecuting, setSqlExecuting] = useState(false);
    const [sqlHistory, setSqlHistory] = useState([
        "SELECT * FROM students;",
        "SELECT name, dept, gpa FROM students WHERE gpa > 3.8;",
        "SELECT COUNT(*) FROM students;"
    ]);

    const addLog = (msg, type = "info") => {
        const time = new Date().toLocaleTimeString();
        setLogs(prev => [{ time, msg, type }, ...prev.slice(0, 49)]);
    };

    // Fetch table list
    const fetchTables = async () => {
        try {
            const res = await fetch(`${API_BASE}/tables`);
            const data = await res.json();
            if (data && data.tables) {
                setTables(data.tables);
                if (data.tables.length > 0 && !selectedTable) {
                    setSelectedTable(data.tables[0].table_name);
                }
            }
        } catch (err) {
            addLog("Failed to fetch tables: " + err.message, "error");
        }
    };

    // Fetch records and schema for selected table
    const fetchTableData = async (tbl) => {
        if (!tbl) return;
        setLoading(true);
        try {
            // Records
            const recRes = await fetch(`${API_BASE}/tables/${tbl}/records`);
            const recData = await recRes.json();
            if (recData && recData.records) {
                setRecords(recData.records);
            }

            // Tree
            const treeRes = await fetch(`${API_BASE}/tables/${tbl}/tree`);
            const treeJson = await treeRes.json();
            if (treeJson && treeJson.tree) {
                setTreeData(treeJson.tree);
            }

            // Schema from tables list
            const found = tables.find(t => t.table_name === tbl);
            if (found) {
                setSchema({ columns: found.columns });
            }
        } catch (err) {
            addLog("Error loading table data: " + err.message, "error");
        } finally {
            setLoading(false);
        }
    };

    useEffect(() => {
        fetchTables();
    }, []);

    useEffect(() => {
        if (selectedTable) {
            fetchTableData(selectedTable);
            setSearchResult(null);
            setRangeResults([]);
            setInsertForm({});
            setBenchmarkData(null);
        }
    }, [selectedTable, tables]);

    // Handle SQL Query Execution
    const executeSql = async (sqlToRun) => {
        const q = (sqlToRun !== undefined ? sqlToRun : sqlQuery).trim();
        if (!q) return;
        setSqlExecuting(true);
        try {
            const res = await fetch(`${API_BASE}/query`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ sql: q })
            });
            const data = await res.json();
            setSqlResult(data);
            if (data.success) {
                addLog(`SQL: ${data.message}`, "success");
                setSqlHistory(prev => [q, ...prev.filter(item => item !== q)].slice(0, 15));
                const upper = q.toUpperCase();
                if (upper.includes("CREATE TABLE") || upper.includes("DROP TABLE")) {
                    await fetchTables();
                }
                if (upper.includes("INSERT") || upper.includes("UPDATE") || upper.includes("DELETE") || upper.includes("CREATE") || upper.includes("DROP")) {
                    if (selectedTable) await fetchTableData(selectedTable);
                }
            } else {
                addLog(`SQL Error: ${data.message}`, "error");
            }
        } catch (err) {
            setSqlResult({ success: false, message: "Network error: " + err.message });
            addLog("SQL Execution error: " + err.message, "error");
        } finally {
            setSqlExecuting(false);
        }
    };

    // Handle Insert
    const handleInsert = async (e) => {
        e.preventDefault();
        try {
            const res = await fetch(`${API_BASE}/tables/${selectedTable}/records`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify(insertForm)
            });
            const data = await res.json();
            if (res.ok) {
                addLog(`Record inserted into '${selectedTable}'! Key added to B+ Tree.`, "success");
                setInsertForm({});
                fetchTableData(selectedTable);
            } else {
                addLog(data.error || "Insert failed", "error");
            }
        } catch (err) {
            addLog("Insert error: " + err.message, "error");
        }
    };

    // Handle Exact Search
    const handleSearch = async (e) => {
        e.preventDefault();
        if (!searchKey) return;
        try {
            const res = await fetch(`${API_BASE}/tables/${selectedTable}/records/${searchKey}`);
            const data = await res.json();
            if (res.ok) {
                setSearchResult(data.record);
                addLog(`Found record with Key ${searchKey} via B+ Tree index lookup O(log n)!`, "success");
            } else {
                setSearchResult(null);
                addLog(`Key ${searchKey} not found in '${selectedTable}'`, "error");
            }
        } catch (err) {
            addLog("Search error: " + err.message, "error");
        }
    };

    // Handle Range Search
    const handleRangeSearch = async (e) => {
        e.preventDefault();
        try {
            const q = new URLSearchParams();
            if (rangeLow) q.append("low", rangeLow);
            if (rangeHigh) q.append("high", rangeHigh);
            const res = await fetch(`${API_BASE}/tables/${selectedTable}/range?${q.toString()}`);
            const data = await res.json();
            if (res.ok) {
                setRangeResults(data.records || []);
                addLog(`Range query [${rangeLow || 0} → ${rangeHigh || 999999}] matched ${data.records.length} records!`, "success");
            }
        } catch (err) {
            addLog("Range search error: " + err.message, "error");
        }
    };

    // Handle Delete
    const handleDelete = async (key) => {
        if (!confirm(`Delete record with Key ${key}?`)) return;
        try {
            const res = await fetch(`${API_BASE}/tables/${selectedTable}/records/${key}`, {
                method: "DELETE"
            });
            const data = await res.json();
            if (res.ok) {
                addLog(`Record ${key} removed & B+ Tree rebalanced.`, "warning");
                fetchTableData(selectedTable);
            } else {
                addLog(data.error || "Delete failed", "error");
            }
        } catch (err) {
            addLog("Delete error: " + err.message, "error");
        }
    };

    // Handle Import JSON
    const handleImport = async () => {
        if (!importText) return;
        try {
            const res = await fetch(`${API_BASE}/tables/${selectedTable}/import`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: importText
            });
            const data = await res.json();
            if (res.ok) {
                addLog(`JSON Imported: ${data.message || 'success'}`, "success");
                setImportText("");
                fetchTableData(selectedTable);
            } else {
                addLog(data.error || "Import failed", "error");
            }
        } catch (err) {
            addLog("Import error: " + err.message, "error");
        }
    };

    // Handle Export JSON
    const handleExport = async () => {
        try {
            const res = await fetch(`${API_BASE}/tables/${selectedTable}/export`);
            const data = await res.text();
            const blob = new Blob([data], { type: "application/json" });
            const url = URL.createObjectURL(blob);
            const a = document.createElement("a");
            a.href = url;
            a.download = `${selectedTable}_records.json`;
            a.click();
            addLog(`Exported records of '${selectedTable}' to JSON file`, "success");
        } catch (err) {
            addLog("Export error: " + err.message, "error");
        }
    };

    // Create Table
    const handleCreateTable = async (e) => {
        e.preventDefault();
        if (!newTableName) return;
        try {
            const res = await fetch(`${API_BASE}/tables`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ name: newTableName, columns: newColumns })
            });
            const data = await res.json();
            if (res.ok) {
                addLog(`New table '${newTableName}' created with custom schema!`, "success");
                setShowNewTableModal(false);
                setNewTableName("");
                fetchTables();
                setSelectedTable(newTableName);
            } else {
                addLog(data.error || "Failed to create table", "error");
            }
        } catch (err) {
            addLog("Create table error: " + err.message, "error");
        }
    };

    // Benchmark Actions
    const runBenchmark = async () => {
        if (!selectedTable) return;
        setBenchmarkLoading(true);
        addLog(`Running benchmark on table '${selectedTable}'...`, "info");
        try {
            const res = await fetch(`${API_BASE}/tables/${selectedTable}/benchmark`);
            const data = await res.json();
            if (res.ok) {
                setBenchmarkData(data);
                addLog(`Benchmark completed! B+ Tree: ${data.btree_avg_us}µs vs Scan: ${data.table_scan_avg_us}µs (${data.speedup_factor}x speedup)`, "success");
            } else {
                addLog(data.error || "Benchmark failed", "error");
            }
        } catch (err) {
            addLog("Benchmark error: " + err.message, "error");
        } finally {
            setBenchmarkLoading(false);
        }
    };

    const seedBenchmarkRecords = async (numToSeed = 200) => {
        if (!selectedTable) return;
        setBenchmarkLoading(true);
        addLog(`Seeding ${numToSeed} benchmark records into '${selectedTable}'...`, "info");
        try {
            const pkCol = schema?.columns?.find(c => c.is_primary_key) || schema?.columns?.[0] || { name: "id" };
            const startId = records.length > 0 ? Math.max(...records.map(r => Number(r[pkCol.name]) || 0)) + 1 : 1;
            const newRecords = [];
            const cols = schema?.columns || [{ name: "id", type: "INT", is_primary_key: true }];

            for (let i = 0; i < numToSeed; i++) {
                const id = startId + i;
                const row = {};
                for (const col of cols) {
                    if (col.is_primary_key) {
                        row[col.name] = id;
                    } else if (col.type === "INT") {
                        row[col.name] = (i + 1) * 10;
                    } else if (col.type === "DOUBLE") {
                        row[col.name] = parseFloat((10.0 + (i % 200) * 1.5).toFixed(2));
                    } else if (col.type === "BOOL") {
                        row[col.name] = (i % 2 === 0);
                    } else {
                        row[col.name] = `${col.name}_${id}`;
                    }
                }
                newRecords.push(row);
            }

            const res = await fetch(`${API_BASE}/tables/${selectedTable}/import`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify(newRecords)
            });
            if (res.ok) {
                addLog(`Successfully seeded ${numToSeed} records into '${selectedTable}'!`, "success");
                await fetchTableData(selectedTable);
                await runBenchmark();
            } else {
                addLog("Seeding failed", "error");
            }
        } catch (err) {
            addLog("Seeding error: " + err.message, "error");
        } finally {
            setBenchmarkLoading(false);
        }
    };

    return (
        <div className="min-h-screen flex bg-[#F8FAFC]">
            {/* SIDEBAR: Navy (#172554) */}
            <Sidepane
                tables={tables}
                selectedTable={selectedTable}
                setSelectedTable={setSelectedTable}
                setShowNewTableModal={setShowNewTableModal}
                activeTab={activeTab}
                setActiveTab={setActiveTab}
                benchmarkData={benchmarkData}
                runBenchmark={runBenchmark}
            />

            {/* MAIN CONTENT AREA: Soft White (#F8FAFC) */}
            <div className="flex-1 flex flex-col min-w-0">
                {/* Top Header Navbar */}
                <Navbar
                    activeTab={activeTab}
                    selectedTable={selectedTable}
                    fetchTableData={fetchTableData}
                    handleExport={handleExport}
                />

                {/* Page Body */}
                <main className="p-8 flex-1 flex flex-col gap-6 max-w-7xl w-full mx-auto">
                    {/* Stats Cards */}
                    <StatsCards
                        records={records}
                        treeData={treeData}
                    />

                    {/* TAB 1: Records Table */}
                    {activeTab === "records" && (
                        <RecordsTable
                            records={records}
                            schema={schema}
                            selectedTable={selectedTable}
                            handleDelete={handleDelete}
                        />
                    )}

                    {/* TAB: SQL Console */}
                    {activeTab === "sql" && (
                        <SqlConsole
                            selectedTable={selectedTable}
                            sqlQuery={sqlQuery}
                            setSqlQuery={setSqlQuery}
                            sqlResult={sqlResult}
                            setSqlResult={setSqlResult}
                            sqlExecuting={sqlExecuting}
                            sqlHistory={sqlHistory}
                            setSqlHistory={setSqlHistory}
                            executeSql={executeSql}
                        />
                    )}

                    {/* TAB 2: B+ Tree Visualizer */}
                    {activeTab === "tree" && (
                        <BPlusTreeVisualizer
                            treeData={treeData}
                            selectedTable={selectedTable}
                            fetchTableData={fetchTableData}
                        />
                    )}

                    {/* TAB 3: Operations & Queries (CRUD) */}
                    {activeTab === "crud" && (
                        <CrudOperations
                            schema={schema}
                            insertForm={insertForm}
                            setInsertForm={setInsertForm}
                            handleInsert={handleInsert}
                            searchKey={searchKey}
                            setSearchKey={setSearchKey}
                            handleSearch={handleSearch}
                            searchResult={searchResult}
                            rangeLow={rangeLow}
                            setRangeLow={setRangeLow}
                            rangeHigh={rangeHigh}
                            setRangeHigh={setRangeHigh}
                            handleRangeSearch={handleRangeSearch}
                            rangeResults={rangeResults}
                        />
                    )}

                    {/* TAB 4: JSON Import / Export */}
                    {activeTab === "import_export" && (
                        <ImportExport
                            importText={importText}
                            setImportText={setImportText}
                            handleImport={handleImport}
                            handleExport={handleExport}
                            selectedTable={selectedTable}
                            records={records}
                        />
                    )}

                    {/* TAB 5: Benchmark & Analytics */}
                    {activeTab === "benchmark" && (
                        <BenchmarkAnalytics
                            benchmarkData={benchmarkData}
                            benchmarkLoading={benchmarkLoading}
                            runBenchmark={runBenchmark}
                            seedBenchmarkRecords={seedBenchmarkRecords}
                        />
                    )}

                    {/* Console & Activity Log Card */}
                    <ActivityLog
                        logs={logs}
                        setLogs={setLogs}
                    />
                </main>
            </div>

            {/* New Table Modal */}
            <NewTableModal
                showNewTableModal={showNewTableModal}
                setShowNewTableModal={setShowNewTableModal}
                newTableName={newTableName}
                setNewTableName={setNewTableName}
                newColumns={newColumns}
                setNewColumns={setNewColumns}
                handleCreateTable={handleCreateTable}
            />
        </div>
    );
}
