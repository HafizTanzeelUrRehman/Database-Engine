import React, { useState, useEffect } from 'react';
import Sidepane from './components/sidepane.jsx';
import Navbar from './components/navbar.jsx';
import RecordsTable from './components/RecordsTable.jsx';
import SqlConsole from './components/SqlConsole.jsx';
import BPlusTreeVisualizer from './components/BPlusTreeVisualizer.jsx';
import CrudOperations from './components/CrudOperations.jsx';
import ImportExport from './components/ImportExport.jsx';
import BenchmarkAnalytics from './components/BenchmarkAnalytics.jsx';
import ActivityLog from './components/ActivityLog.jsx';
import NewTableModal from './components/NewTableModal.jsx';
import NewSchemaModal from './components/NewSchemaModal.jsx';
import LoginPage from './components/LoginPage.jsx';
import UsersModal from './components/UsersModal.jsx';

const API_BASE = import.meta.env?.VITE_API_BASE || 
    (typeof window !== 'undefined' && window.location.port === "8080"
        ? "/api"
        : (typeof window !== 'undefined' && window.location.port !== ""
            ? "/api"
            : "http://localhost:8080/api"));

async function safeParseJson(res) {
    if (!res) return null;
    try {
        const text = await res.text();
        if (!text || text.trim().startsWith('<')) {
            return null;
        }
        return JSON.parse(text);
    } catch {
        return null;
    }
}

export default function App() {
    // Authentication & Multi-user state
    const [sessionToken, setSessionToken] = useState(() => sessionStorage.getItem('db_session_token') || '');
    const [currentUser, setCurrentUser] = useState(() => {
        try {
            return JSON.parse(sessionStorage.getItem('db_current_user') || 'null');
        } catch {
            return null;
        }
    });
    const [authLoading, setAuthLoading] = useState(true);
    const [setupRequired, setSetupRequired] = useState(false);
    const [showUsersModal, setShowUsersModal] = useState(false);

    // Multi-schema state
    const [schemas, setSchemas] = useState([]);
    const [activeSchema, setActiveSchema] = useState('');
    const [showNewSchemaModal, setShowNewSchemaModal] = useState(false);

    // Tables & records state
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
        "SHOW DATABASES;",
        "SHOW TABLES;",
        "SELECT * FROM students;",
        "SELECT name, dept, gpa FROM students WHERE gpa > 3.8;"
    ]);

    const addLog = (msg, type = "info") => {
        const time = new Date().toLocaleTimeString();
        setLogs(prev => [{ time, msg, type }, ...prev.slice(0, 49)]);
    };

    // Authenticated API Fetch helper with token injection & 401 handling
    const authFetch = async (url, options = {}) => {
        const headers = {
            ...(options.headers || {})
        };
        const token = sessionToken || sessionStorage.getItem('db_session_token');
        if (token) {
            headers['Authorization'] = `Bearer ${token}`;
            headers['X-Session-Token'] = token;
        }

        const res = await fetch(url, { ...options, headers });
        if (res.status === 401) {
            try {
                const clone = res.clone();
                const body = await clone.json();
                if (body && body.setup_required) {
                    setSetupRequired(true);
                }
            } catch {}
            setCurrentUser(null);
            setSessionToken('');
            sessionStorage.removeItem('db_session_token');
            sessionStorage.removeItem('db_current_user');
        }
        return res;
    };

    const checkAuthStatus = async () => {
        setAuthLoading(true);
        try {
            const token = sessionStorage.getItem('db_session_token') || sessionToken;
            const res = await fetch(`${API_BASE}/auth/status`, {
                headers: token ? { 'Authorization': `Bearer ${token}`, 'X-Session-Token': token } : {}
            });
            const data = await safeParseJson(res);
            if (data) {
                setSetupRequired(!!data.setup_required);
                if (data.authenticated && data.user) {
                    setCurrentUser(data.user);
                    setSessionToken(token);
                    sessionStorage.setItem('db_current_user', JSON.stringify(data.user));
                } else {
                    setCurrentUser(null);
                    setSessionToken('');
                    sessionStorage.removeItem('db_session_token');
                    sessionStorage.removeItem('db_current_user');
                }
            }
        } catch (err) {
            console.error("Auth status error:", err);
        } finally {
            setAuthLoading(false);
        }
    };

    const handleLoginSuccess = (token, user) => {
        setSessionToken(token);
        setCurrentUser(user);
        setSetupRequired(false);
        sessionStorage.setItem('db_session_token', token);
        sessionStorage.setItem('db_current_user', JSON.stringify(user));
        addLog(`Authenticated as '${user.username}' (${user.role}) with SHA-256`, "success");
    };

    const handleLogout = async () => {
        try {
            await authFetch(`${API_BASE}/auth/logout`, { method: 'POST' });
        } catch {}
        setCurrentUser(null);
        setSessionToken('');
        sessionStorage.removeItem('db_session_token');
        sessionStorage.removeItem('db_current_user');
        addLog("Logged out from database engine", "info");
    };

    useEffect(() => {
        checkAuthStatus();
    }, []);

    // 1. Fetch schemas list
    const fetchSchemas = async () => {
        try {
            const res = await authFetch(`${API_BASE}/schemas`);
            const data = await safeParseJson(res);
            if (data && data.schemas) {
                setSchemas(data.schemas);
                const cur = data.active_schema || (data.schemas.length > 0 ? (typeof data.schemas[0] === 'string' ? data.schemas[0] : data.schemas[0].schema_name) : 'test');
                setActiveSchema(cur);
                return cur;
            } else if (!data) {
                addLog("Cannot reach backend server. Please verify server.exe is running on port 8080.", "error");
            }
        } catch (err) {
            addLog("Failed to fetch schemas: " + err.message, "error");
        }
        return 'test';
    };

    // 2. Switch active schema
    const handleSwitchSchema = async (schemaName) => {
        try {
            const res = await authFetch(`${API_BASE}/schemas/use`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ name: schemaName })
            });
            const data = await safeParseJson(res);
            if (res.ok && data) {
                setActiveSchema(schemaName);
                setSelectedTable("");
                setRecords([]);
                setTreeData(null);
                setSchema(null);
                addLog(`Switched active database schema to '${schemaName}'`, "success");
                
                // Use tables from the switch response if available (single round-trip)
                if (data.tables && data.tables.tables) {
                    setTables(data.tables.tables);
                    if (data.tables.tables.length > 0) {
                        setSelectedTable(data.tables.tables[0].table_name);
                    }
                } else {
                    await fetchTablesForSchema(schemaName);
                }
            } else {
                addLog((data && data.error) || `Failed to switch to schema '${schemaName}'`, "error");
            }
        } catch (err) {
            addLog("Switch schema error: " + err.message, "error");
        }
    };

    // 3. Create new schema
    const handleCreateSchema = async (schemaName) => {
        if (!schemaName || !schemaName.trim()) {
            addLog("Schema name cannot be empty", "error");
            return;
        }
        const cleanName = schemaName.trim().toLowerCase().replace(/[^a-z0-9_]/g, '_');

        // Optimistic UI update:
        setSchemas(prev => {
            const list = Array.isArray(prev) ? prev : [];
            const exists = list.some(s => (typeof s === 'string' ? s : s.schema_name) === cleanName);
            if (exists) return list;
            return [...list, { schema_name: cleanName, is_active: true, table_count: 0, tables: [] }];
        });
        setActiveSchema(cleanName);
        setSelectedTable("");
        setTables([]);
        setRecords([]);
        setTreeData(null);
        setSchema(null);

        // Persist to backend server (dual REST + SQL)
        try {
            let success = false;
            let errorMsg = "";

            // Attempt 1: Direct API endpoint POST /api/schemas
            try {
                const res = await authFetch(`${API_BASE}/schemas`, {
                    method: "POST",
                    headers: { "Content-Type": "application/json" },
                    body: JSON.stringify({ name: cleanName })
                });
                const data = await safeParseJson(res);
                if (res.ok && data && (data.success || !data.error)) {
                    success = true;
                    if (data.tables && data.tables.tables) {
                        setTables(data.tables.tables);
                    }
                } else if (data && data.error) {
                    errorMsg = data.error;
                }
            } catch (apiErr) {
                console.warn("Direct schemas API call failed, trying SQL fallback", apiErr);
            }

            // Attempt 2: SQL engine fallback via /api/query
            if (!success) {
                try {
                    const sqlRes = await authFetch(`${API_BASE}/query`, {
                        method: "POST",
                        headers: { "Content-Type": "application/json" },
                        body: JSON.stringify({ sql: `CREATE DATABASE ${cleanName};` })
                    });
                    const sqlData = await safeParseJson(sqlRes);
                    if (sqlRes.ok && sqlData && sqlData.success) {
                        success = true;
                        await authFetch(`${API_BASE}/query`, {
                            method: "POST",
                            headers: { "Content-Type": "application/json" },
                            body: JSON.stringify({ sql: `USE ${cleanName};` })
                        });
                    } else if (sqlData && sqlData.error) {
                        errorMsg = sqlData.error;
                    }
                } catch (sqlErr) {
                    console.warn("SQL fallback query also failed", sqlErr);
                }
            }

            if (success) {
                addLog(`Database schema '${cleanName}' created and activated!`, "success");
            } else if (errorMsg) {
                addLog(errorMsg, "error");
            }

            // Sync with server
            await fetchSchemas();
            await fetchTablesForSchema(cleanName);
        } catch (err) {
            console.warn("Backend sync notice:", err.message);
        }
    };

    // 4. Drop schema
    const handleDropSchema = async (schemaName) => {
        if (!confirm(`Are you sure you want to drop schema '${schemaName}' and all its tables?`)) return;
        try {
            const res = await authFetch(`${API_BASE}/schemas/${schemaName}`, {
                method: "DELETE"
            });
            const data = await safeParseJson(res);
            if (res.ok && data) {
                addLog(`Database schema '${schemaName}' dropped.`, "warning");
                const nextActive = data.active_schema || 'test';
                setActiveSchema(nextActive);
                setSelectedTable("");
                setRecords([]);
                setTreeData(null);
                setSchema(null);
                await fetchSchemas();
                await fetchTablesForSchema(nextActive);
            } else {
                addLog((data && data.error) || "Failed to drop schema", "error");
            }
        } catch (err) {
            addLog("Drop schema error: " + err.message, "error");
        }
    };

    // Fetch tables for a specific schema (explicit schema param)
    const fetchTablesForSchema = async (schemaName) => {
        try {
            const url = schemaName 
                ? `${API_BASE}/tables?schema=${encodeURIComponent(schemaName)}`
                : `${API_BASE}/tables`;
            const res = await authFetch(url);
            const data = await safeParseJson(res);
            if (data && data.tables) {
                setTables(data.tables);
                if (data.tables.length > 0) {
                    setSelectedTable(data.tables[0].table_name);
                } else {
                    setSelectedTable("");
                    setRecords([]);
                    setTreeData(null);
                    setSchema(null);
                }
            } else if (!data) {
                setTables([]);
                setSelectedTable("");
                setRecords([]);
                setTreeData(null);
                setSchema(null);
            }
        } catch (err) {
            addLog("Failed to fetch tables: " + err.message, "error");
        }
    };

    // Fetch tables for current active schema
    const fetchTables = async () => {
        await fetchTablesForSchema(activeSchema);
    };

    // Fetch records and schema for selected table
    const fetchTableData = async (tbl) => {
        if (!tbl) return;
        setLoading(true);
        try {
            // Records
            const recRes = await authFetch(`${API_BASE}/tables/${tbl}/records`);
            const recData = await recRes.json();
            if (recData && recData.records) {
                setRecords(recData.records);
            }

            // Tree
            const treeRes = await authFetch(`${API_BASE}/tables/${tbl}/tree`);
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
        if (currentUser) {
            const init = async () => {
                const cur = await fetchSchemas();
                if (cur) {
                    await fetchTablesForSchema(cur);
                }
            };
            init();
        }
    }, [currentUser]);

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
            const res = await authFetch(`${API_BASE}/query`, {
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
                if (upper.includes("CREATE DATABASE") || upper.includes("DROP DATABASE") || 
                    upper.includes("CREATE SCHEMA") || upper.includes("DROP SCHEMA") ||
                    upper.includes("USE ")) {
                    const cur = await fetchSchemas();
                    await fetchTablesForSchema(cur);
                } else if (upper.includes("CREATE TABLE") || upper.includes("DROP TABLE")) {
                    await fetchTablesForSchema(activeSchema);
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

    // Quick query trigger from Sidepane tree
    const handleQuickQuery = (sql) => {
        setSqlQuery(sql);
        setActiveTab("sql");
        executeSql(sql);
    };

    // Handle Insert
    const handleInsert = async (e) => {
        e.preventDefault();
        try {
            const res = await authFetch(`${API_BASE}/tables/${selectedTable}/records`, {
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
            const res = await authFetch(`${API_BASE}/tables/${selectedTable}/records/${searchKey}`);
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
            const res = await authFetch(`${API_BASE}/tables/${selectedTable}/range?${q.toString()}`);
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
            const res = await authFetch(`${API_BASE}/tables/${selectedTable}/records/${key}`, {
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
            const res = await authFetch(`${API_BASE}/tables/${selectedTable}/import`, {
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
            const res = await authFetch(`${API_BASE}/tables/${selectedTable}/export`);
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
            const res = await authFetch(`${API_BASE}/tables`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ name: newTableName, columns: newColumns })
            });
            const data = await res.json();
            if (res.ok) {
                addLog(`New table '${newTableName}' created in schema '${activeSchema}'!`, "success");
                setShowNewTableModal(false);
                setNewTableName("");
                await fetchTablesForSchema(activeSchema);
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
            const res = await authFetch(`${API_BASE}/tables/${selectedTable}/benchmark`);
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

            const res = await authFetch(`${API_BASE}/tables/${selectedTable}/import`, {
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

    // 1. Loading Screen
    if (authLoading) {
        return (
            <div className="min-h-screen bg-[#F8FAFC] flex flex-col items-center justify-center selection:bg-[#C19A6B] selection:text-white">
                <div className="w-14 h-14 rounded-2xl btn-primary flex items-center justify-center text-2xl font-black shadow-lg shadow-black/10 animate-bounce mb-3.5">
                    <i className="fa-solid fa-database"></i>
                </div>
                <div className="text-xs font-bold text-[#1E293B] flex items-center gap-2 font-mono">
                    <i className="fa-solid fa-spinner fa-spin text-[#C19A6B]"></i>
                    <span>Connecting to Relational Database Engine...</span>
                </div>
                <p className="text-[10px] text-[#64748B] mt-1 font-mono">Verifying SHA-256 Authentication & Security Gate</p>
            </div>
        );
    }

    // 2. Unauthenticated or Initial Setup Screen
    if (!currentUser || setupRequired) {
        return (
            <LoginPage
                setupRequired={setupRequired}
                onLoginSuccess={handleLoginSuccess}
                apiBase={API_BASE}
            />
        );
    }

    return (
        <div className="min-h-screen flex bg-navbar-bg">
            {/* SIDEBAR: Modern MySQL Workbench / DBeaver Style Object Explorer */}
            <Sidepane
                schemas={schemas}
                activeSchema={activeSchema}
                onSwitchSchema={handleSwitchSchema}
                onOpenNewSchemaModal={() => setShowNewSchemaModal(true)}
                onCreateSchema={handleCreateSchema}
                onDropSchema={handleDropSchema}
                tables={tables}
                selectedTable={selectedTable}
                setSelectedTable={setSelectedTable}
                setShowNewTableModal={setShowNewTableModal}
                activeTab={activeTab}
                setActiveTab={setActiveTab}
                benchmarkData={benchmarkData}
                runBenchmark={runBenchmark}
                onQuickQuery={handleQuickQuery}
            />

            {/* MAIN CONTENT AREA: Soft White (#F8FAFC) */}
            <div className="flex-1 flex flex-col min-w-0">
                {/* Top Header Navbar */}
                <Navbar
                    activeSchema={activeSchema}
                    activeTab={activeTab}
                    selectedTable={selectedTable}
                    fetchTableData={fetchTableData}
                    handleExport={handleExport}
                    currentUser={currentUser}
                    onLogout={handleLogout}
                    onOpenUsersModal={() => setShowUsersModal(true)}
                />

                {/* Page Body */}
                <main className="p-8 flex-1 flex flex-col gap-6 max-w-7xl w-full mx-auto">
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

            {/* New Database / Schema Modal */}
            <NewSchemaModal
                show={showNewSchemaModal}
                onClose={() => setShowNewSchemaModal(false)}
                onCreateSchema={handleCreateSchema}
            />

            {/* Database User Management Modal (Admin) */}
            <UsersModal
                isOpen={showUsersModal}
                onClose={() => setShowUsersModal(false)}
                apiBase={API_BASE}
                sessionToken={sessionToken}
                currentUser={currentUser}
                onLog={addLog}
            />
        </div>
    );
}
