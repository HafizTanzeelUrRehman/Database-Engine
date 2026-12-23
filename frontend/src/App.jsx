import React, { useState, useEffect, useRef } from 'react';
import Sidepane from './components/sidepane.jsx';
import Navbar from './components/navbar.jsx';
import RecordsTable from './components/RecordsTable.jsx';
import BPlusTreeVisualizer from './components/BPlusTreeVisualizer.jsx';
import ImportExport from './components/ImportExport.jsx';
import BenchmarkAnalytics from './components/BenchmarkAnalytics.jsx';
import ActivityLog from './components/ActivityLog.jsx';
import NewTableModal from './components/NewTableModal.jsx';
import NewSchemaModal from './components/NewSchemaModal.jsx';
import LoginPage from './components/LoginPage.jsx';
import UsersModal from './components/UsersModal.jsx';
import { jsonFileBatches } from './utils/jsonBatches.js';
import { validateImportRows } from './utils/validateImportRows.js';

const getDefaultApiBase = () => {
    const savedHost = sessionStorage.getItem('db_server_host');
    if (savedHost) {
        if (typeof window !== 'undefined' && savedHost === `${window.location.hostname}:${window.location.port}`) {
            return '/api';
        }
        return `http://${savedHost}/api`;
    }
    if (import.meta.env?.VITE_API_BASE) return import.meta.env.VITE_API_BASE;
    if (typeof window !== 'undefined' && window.location.port) return '/api';
    return 'http://localhost:8080/api';
};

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

function replaceTreeNode(node, path, replacement, depth = 0) {
    if (depth === path.length) return replacement;
    const childIndex = path[depth];
    if (!node?.children?.[childIndex]) return node;
    const children = node.children.slice();
    children[childIndex] = replaceTreeNode(children[childIndex], path, replacement, depth + 1);
    return { ...node, children };
}

export default function App() {
    // Authentication & Multi-user state
    const [apiBase, setApiBase] = useState(getDefaultApiBase);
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
    const API_BASE = apiBase;

    // Multi-schema state
    const [schemas, setSchemas] = useState([]);
    const [activeSchema, setActiveSchema] = useState('');
    const [showNewSchemaModal, setShowNewSchemaModal] = useState(false);

    // Tables & records state
    const [tables, setTables] = useState([]);
    const [selectedTable, setSelectedTable] = useState("");
    const selectedTableRef = useRef(selectedTable);
    selectedTableRef.current = selectedTable;
    const [schema, setSchema] = useState(null);
    const [records, setRecords] = useState([]);
    const [recordCount, setRecordCount] = useState(0);
    const [recordsPage, setRecordsPage] = useState(0);
    const recordsPageSize = 50;
    const recordsRequestRef = useRef(null);
    const [treeData, setTreeData] = useState(null);
    const [indexTable, setIndexTable] = useState("");
    const indexTableRef = useRef(indexTable);
    indexTableRef.current = indexTable;
    const [treeQuery, setTreeQuery] = useState(null);
    const [indexPrompt, setIndexPrompt] = useState(null);
    const [performancePrompt, setPerformancePrompt] = useState(null);
    const [queryPerformance, setQueryPerformance] = useState(null);
    const pendingIndexVisualizationRef = useRef(null);
    const [activeTab, setActiveTab] = useState("records");
    const [loading, setLoading] = useState(false);
    const [logs, setLogs] = useState([]);
    const [appearance, setAppearance] = useState(() =>
        localStorage.getItem('db_appearance') === 'classic' ? 'classic' : 'studio'
    );
    React.useLayoutEffect(() => {
        document.documentElement.dataset.appearance = appearance;
        localStorage.setItem('db_appearance', appearance);
    }, [appearance]);
    const [safeMode, setSafeMode] = useState(() => localStorage.getItem('db_safe_mode') !== 'false');
    const [editorTheme, setEditorTheme] = useState(() => {
        try { return localStorage.getItem('sql-editor-theme') === 'light' ? 'light' : 'dark'; }
        catch { return 'dark'; }
    });
    const [walEnabled, setWalEnabled] = useState(null);
    const [walBusy, setWalBusy] = useState(false);
    const [walError, setWalError] = useState('');

    // Form states
    const [searchKey, setSearchKey] = useState("");
    const [searchResult, setSearchResult] = useState(null);
    const [rangeLow, setRangeLow] = useState("");
    const [rangeHigh, setRangeHigh] = useState("");
    const [rangeResults, setRangeResults] = useState([]);
    const [importText, setImportText] = useState("");
    const [newTableName, setNewTableName] = useState("");
    const [newColumns, setNewColumns] = useState([
        { name: "id", type: "INT", is_primary_key: true, is_nullable: false }
    ]);
    const [showNewTableModal, setShowNewTableModal] = useState(false);
    const [benchmarkData, setBenchmarkData] = useState(null);
    const [benchmarkLoading, setBenchmarkLoading] = useState(false);
    const [benchmarkMessage, setBenchmarkMessage] = useState("");

    // SQL Console states
    const [sqlQuery, setSqlQuery] = useState("");
    const [sqlResult, setSqlResult] = useState(null);
    useEffect(() => setSqlResult(null), [activeSchema]);
    const [sqlExecuting, setSqlExecuting] = useState(false);
    const [sqlHistory, setSqlHistory] = useState([]);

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
        addLog(`Authenticated as '${user.username}' (${user.role})`, "success");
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
                const cur = data.active_schema || (data.schemas.length > 0 ? (typeof data.schemas[0] === 'string' ? data.schemas[0] : data.schemas[0].schema_name) : '');
                setActiveSchema(cur);
                return cur;
            } else if (!data) {
                addLog("Could not reach the database service. Check the connection and try again.", "error");
            }
        } catch (err) {
            addLog("Failed to fetch schemas: " + err.message, "error");
        }
        return '';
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
                const nextActive = data.active_schema || '';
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

    const fetchTreeData = async (tbl, options = {}) => {
        if (!tbl) return;
        try {
            const query = new URLSearchParams();
            if (options.range) {
                query.set('range', '1');
                query.set('low', options.range.low);
                query.set('high', options.range.high);
            } else if (options.key !== undefined) query.set('key', options.key);
            else if (options.path?.length) {
                query.set('path', options.path.join('.'));
                query.set('depth', '2');
            } else query.set('depth', '2');
            const treeRes = await authFetch(`${API_BASE}/tables/${tbl}/tree?${query.toString()}`);
            const treeJson = await treeRes.json();
            if (!treeRes.ok || !treeJson?.tree || !treeJson.tree.root || tbl !== indexTableRef.current) return;
            if (options.path?.length) {
                setTreeData(current => current ? {
                    ...current,
                    root: replaceTreeNode(current.root, options.path, treeJson.tree.root)
                } : treeJson.tree);
            } else if (tbl === indexTableRef.current || !indexTableRef.current) {
                setTreeData(treeJson.tree);
            }
        } catch (err) {
            addLog("Error loading B+ Tree: " + err.message, "error");
        }
    };

    // Fetch records and schema for selected table
    const fetchTableData = async (tbl, page = recordsPage) => {
        if (!tbl) return;
        recordsRequestRef.current?.abort();
        const controller = new AbortController();
        recordsRequestRef.current = controller;
        setLoading(true);
        try {
            // Records
            const offset = page * recordsPageSize;
            const recRes = await authFetch(`${API_BASE}/tables/${tbl}/records?offset=${offset}&limit=${recordsPageSize}`, { signal: controller.signal });
            const recData = await recRes.json();
            if (controller.signal.aborted || selectedTableRef.current !== tbl) return;
            if (!recRes.ok) throw new Error(recData.error || 'Could not load records.');
            if (recData && recData.records) {
                setRecords(recData.records);
                setRecordCount(recData.count || 0);
                setRecordsPage(page);
            }

            // Schema from tables list
            const found = tables.find(t => t.table_name === tbl);
            if (found) {
                setSchema({ columns: found.columns });
            }
        } catch (err) {
            if (err.name !== 'AbortError') addLog("Error loading table data: " + err.message, "error");
        } finally {
            if (recordsRequestRef.current === controller) {
                recordsRequestRef.current = null;
                setLoading(false);
            }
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
        if (selectedTable && activeTab === "records") {
            setRecordsPage(0);
            fetchTableData(selectedTable, 0);
            setSearchResult(null);
            setRangeResults([]);
            setBenchmarkData(null);
            setBenchmarkMessage("");
        } else {
            recordsRequestRef.current?.abort();
            recordsRequestRef.current = null;
            setLoading(false);
            setRecords([]);
            if (!selectedTable) {
                setRecordCount(0);
                setRecordsPage(0);
            }
        }
    }, [selectedTable, tables, activeTab]);

    useEffect(() => {
        if (selectedTable && !indexTable) setIndexTable(selectedTable);
    }, [selectedTable, indexTable]);

    useEffect(() => {
        if (indexTable) {
            setTreeData(null);
            const pendingVisualization = pendingIndexVisualizationRef.current;
            if (pendingVisualization?.table === indexTable) {
                pendingIndexVisualizationRef.current = null;
                fetchTreeData(indexTable, pendingVisualization.options);
            } else {
                setTreeQuery(null);
                fetchTreeData(indexTable);
            }
        } else setTreeData(null);
    }, [indexTable, tables]);

    // Handle SQL Query Execution
    const loadResultPage = async (offset) => {
        const previous = sqlResult;
        if (sqlExecuting || !previous?.sourceSql || previous.database !== activeSchema) return;
        setSqlExecuting(true);
        try {
            const response = await authFetch(`${API_BASE}/query?result_offset=${offset}`, {
                method: "POST", headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ sql: previous.sourceSql })
            });
            const page = await response.json();
            if (!response.ok || !page.success) {
                addLog("Invalid SQL", "error");
                return;
            }
            setSqlResult(current => current === previous ? {
                ...page, sourceSql: previous.sourceSql, database: previous.database, offset
            } : current);
        } catch (err) {
            setSqlResult(current => current === previous ? { ...previous, pageError: err.message } : current);
        } finally { setSqlExecuting(false); }
    };

    const executeSql = async (sqlToRun) => {
        const q = (sqlToRun !== undefined ? sqlToRun : sqlQuery).trim();
        if (!q) return;
        setIndexPrompt(null);
        setPerformancePrompt(null);

        // Safe Mode guard: block destructive DELETE / DROP / TRUNCATE queries when enabled
        const strippedSql = q.replace(/\/\*[\s\S]*?\*\/|--.*$/gm, '').trim();
        const isDestructive = /\b(DELETE\s+FROM|DROP\s+(?:TABLE|DATABASE|SCHEMA)|TRUNCATE\b)/i.test(strippedSql);
        if (safeMode && isDestructive) {
            const msg = "Safe Mode blocked this query.";
            setSqlResult({ success: false, message: msg });
            addLog(msg, "warning");
            return;
        }

        setSqlExecuting(true);
        try {
            const res = await authFetch(`${API_BASE}/query?result_offset=0`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ sql: q })
            });
            const data = await res.json();
            setSqlResult(!data.success ? null : /^\s*SELECT\b/i.test(q)
                ? { ...data, sourceSql: q, database: activeSchema, offset: 0 } : data);
            if (data.success) {
                if (/^\s*SELECT\b/i.test(strippedSql) && data.query_table && data.elapsed_us !== undefined) {
                    setPerformancePrompt({
                        table: data.query_table, query: q, method: data.access_method,
                        elapsed: data.elapsed_us, scanned: data.rows_scanned, returned: data.rows_affected,
                        index: data.secondary_index
                    });
                }
                addLog(`SQL: ${data.message}`, "success");
                setSqlHistory(prev => [q, ...prev.filter(item => item !== q)].slice(0, 15));
                const upper = q.toUpperCase();
                if (upper.includes("CREATE DATABASE") || upper.includes("DROP DATABASE") || 
                    upper.includes("CREATE SCHEMA") || upper.includes("DROP SCHEMA") ||
                    upper.includes("USE ")) {
                    const cur = await fetchSchemas();
                    await fetchTablesForSchema(cur);
                } else if (upper.includes("CREATE TABLE") || upper.includes("DROP TABLE") ||
                           upper.includes("CREATE INDEX") || upper.includes("DROP INDEX")) {
                    await fetchTablesForSchema(activeSchema);
                }
                if (upper.includes("INSERT") || upper.includes("UPDATE") || upper.includes("DELETE") || upper.includes("CREATE") || upper.includes("DROP")) {
                    const refreshTable = data.inserted_table || selectedTable;
                    if (selectedTable && refreshTable === selectedTable) await fetchTableData(selectedTable);
                }

                if (/^\s*SELECT\b/i.test(strippedSql) && data.used_primary_index) {
                    setIndexPrompt({
                        type: data.index_lookup_type,
                        table: data.index_table,
                        column: data.index_column,
                        key: data.index_key,
                        low: data.index_low,
                        high: data.index_high
                    });
                } else if (/^\s*INSERT\s+INTO\b/i.test(strippedSql) && data.inserted_keys?.length) {
                    setIndexPrompt({
                        type: 'insert',
                        table: data.inserted_table,
                        key: data.inserted_keys[0],
                        insertedCount: data.inserted_keys.length
                    });
                }
            } else {
                addLog("Invalid SQL", "error");
            }
        } catch (err) {
            setSqlResult(null);
            addLog("Could not reach the database.", "error");
        } finally {
            setSqlExecuting(false);
        }
    };

    const visualizeIndexPrompt = async () => {
        if (!indexPrompt?.table) return;
        const prompt = indexPrompt;
        const options = prompt.type === 'range'
            ? { range: { low: prompt.low, high: prompt.high } }
            : { key: prompt.key };
        const query = {
            type: prompt.type,
            key: prompt.key,
            low: prompt.low,
            high: prompt.high,
            insertedCount: prompt.insertedCount,
            startedAt: Date.now()
        };

        if (prompt.type === 'range') {
            setRangeLow(String(prompt.low));
            setRangeHigh(String(prompt.high));
        } else {
            setSearchKey(String(prompt.key));
        }
        setIndexPrompt(null);
        setTreeQuery(query);
        setTreeData(null);
        setActiveTab('tree');

        if (indexTableRef.current !== prompt.table) {
            pendingIndexVisualizationRef.current = { table: prompt.table, options };
            indexTableRef.current = prompt.table;
            setIndexTable(prompt.table);
        } else {
            await fetchTreeData(prompt.table, options);
        }
    };

    const showQueryPerformance = () => {
        if (!performancePrompt) return;
        setQueryPerformance(performancePrompt);
        setPerformancePrompt(null);
        setIndexPrompt(null);
        setActiveTab('benchmark');
    };

    // Quick query trigger from Sidepane tree
    const handleQuickQuery = (sql) => {
        setSqlQuery(sql);
        setActiveTab("records");
        executeSql(sql);
    };

    // Handle Exact Search
    const handleSearch = async (e, table = selectedTable) => {
        e.preventDefault();
        if (!searchKey || !table) return;
        setPerformancePrompt(null);
        setTreeQuery({ type: "point", key: Number(searchKey), startedAt: Date.now() });
        fetchTreeData(table, { key: searchKey });
        try {
            const res = await authFetch(`${API_BASE}/tables/${table}/records/${searchKey}`);
            const data = await res.json();
            if (data.elapsed_us !== undefined) setPerformancePrompt({
                table, query: `Point lookup: ${searchKey}`, method: 'B+ Tree', elapsed: data.elapsed_us,
                scanned: res.ok ? 1 : 0, returned: res.ok ? 1 : 0
            });
            if (res.ok) {
                setSearchResult(data.record);
                setTreeQuery(current => current?.type === "point" ? { ...current, found: true } : current);
                addLog(`Point query found key ${searchKey} in '${table}'.`, "success");
            } else {
                setSearchResult(null);
                setTreeQuery(current => current?.type === "point" ? { ...current, found: false } : current);
                addLog(`Key ${searchKey} not found in '${table}'`, "error");
            }
        } catch (err) {
            addLog("Search error: " + err.message, "error");
        }
    };

    // Handle Range Search
    const handleRangeSearch = async (e, table = selectedTable) => {
        e.preventDefault();
        if (!table) return;
        setPerformancePrompt(null);
        setTreeQuery({ type: "range", low: rangeLow === "" ? 0 : Number(rangeLow), high: rangeHigh === "" ? 1000000 : Number(rangeHigh), startedAt: Date.now() });
        fetchTreeData(table, { range: {
            low: rangeLow === "" ? 0 : rangeLow,
            high: rangeHigh === "" ? 1000000 : rangeHigh
        } });
        try {
            const q = new URLSearchParams();
            if (rangeLow) q.append("low", rangeLow);
            if (rangeHigh) q.append("high", rangeHigh);
            q.append("limit", "500");
            const res = await authFetch(`${API_BASE}/tables/${table}/range?${q.toString()}`);
            const data = await res.json();
            if (res.ok) {
                if (data.elapsed_us !== undefined) setPerformancePrompt({
                    table, query: `Range lookup: ${rangeLow || 0} to ${rangeHigh || 1000000}`,
                    method: 'B+ Tree', elapsed: data.elapsed_us, scanned: data.rows_scanned,
                    returned: data.count
                });
                setRangeResults(data.records || []);
                setTreeQuery(current => current?.type === "range" ? { ...current, count: data.count ?? (data.records || []).length, truncated: data.truncated } : current);
                addLog(`Range query on '${table}' matched ${data.count ?? data.records.length} records.`, "success");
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
    const handleImport = async (file = null, onProgress = () => {}, shouldCancel = () => false) => {
        if (!selectedTable || (!file && !importText.trim())) {
            return { ok: false, message: "Select a table and provide JSON records." };
        }
        let imported = 0;
        const columns = tables.find(table => table.table_name === selectedTable)?.columns;
        const sendBatch = async (body, expected) => {
            let res;
            try {
                res = await authFetch(`${API_BASE}/tables/${selectedTable}/import`, {
                    method: "POST",
                    headers: { "Content-Type": "application/json" },
                    body
                });
            } catch {
                throw new Error("The server did not confirm the last batch. Check the table before retrying because some rows may have been inserted.");
            }
            let data;
            try {
                data = await res.json();
            } catch {
                throw new Error("The server returned an unreadable response. Check the table before retrying the last batch.");
            }
            if (!res.ok) throw new Error(data.error || "Import failed.");
            if (typeof data.count !== "number") throw new Error("The server did not report an imported row count.");
            imported += data.count;
            onProgress(imported);
            if (expected !== undefined && data.count !== expected) {
                throw new Error("The server inserted " + data.count + " of " + expected + " records in the last batch. Check for duplicate primary keys and table constraints.");
            }
        };
        const cancelled = () => ({
            ok: false,
            cancelled: true,
            message: "Import cancelled. " + imported.toLocaleString() + " records were confirmed inserted."
        });
        try {
            if (file) {
                for await (const batch of jsonFileBatches(file)) {
                    if (shouldCancel()) return cancelled();
                    validateImportRows(batch, columns, imported + 1);
                    await sendBatch(JSON.stringify(batch), batch.length);
                    if (shouldCancel()) return cancelled();
                }
            } else {
                const rows = JSON.parse(importText);
                validateImportRows(rows, columns);
                for (let offset = 0; offset < rows.length; offset += 1000) {
                    if (shouldCancel()) return cancelled();
                    const batch = rows.slice(offset, offset + 1000);
                    await sendBatch(JSON.stringify(batch), batch.length);
                    if (shouldCancel()) return cancelled();
                }
            }
            if (!imported) throw new Error("The JSON contains no records.");
            setImportText("");
            addLog("JSON imported: " + imported + " records.", "success");
            return { ok: true, message: "Imported " + imported.toLocaleString() + " records." };
        } catch (err) {
            const message = (imported ? imported.toLocaleString() + " records were confirmed inserted. " : "Import failed. ") + err.message;
            addLog("Import error: " + message, "error");
            return { ok: false, message };
        } finally {
            if (imported > 0 && selectedTableRef.current === selectedTable) fetchTableData(selectedTable);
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
                setNewColumns([{ name: "id", type: "INT", is_primary_key: true, is_nullable: false }]);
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
        setBenchmarkData(null);
        setBenchmarkMessage("");
        addLog(`Running benchmark on table '${selectedTable}'...`, "info");
        try {
            const res = await authFetch(`${API_BASE}/tables/${selectedTable}/benchmark`);
            const data = await res.json();
            if (res.ok && data.status === "success") {
                setBenchmarkData(data);
                setBenchmarkMessage("");
                addLog(data.scan_skipped ? "Indexed benchmark complete. Sequential scan skipped above 10,000 rows." : `Benchmark completed! B+ Tree: ${data.btree_avg_us}µs vs Scan: ${data.table_scan_avg_us}µs (${data.speedup_factor}x speedup)`, "success");
            } else {
                setBenchmarkData(null);
                setBenchmarkMessage(data.message || data.error || "Benchmark data is unavailable.");
                addLog(data.message || data.error || "Benchmark failed", "warning");
            }
        } catch (err) {
            setBenchmarkData(null);
            setBenchmarkMessage(err.message || "Benchmark request failed.");
            addLog("Benchmark error: " + err.message, "error");
        } finally {
            setBenchmarkLoading(false);
        }
    };

    // 1. Loading Screen
    if (authLoading) {
        return (
            <div className="min-h-screen bg-[#FFFFFF] flex flex-col items-center justify-center selection:bg-[color:var(--accent,#843E70)] selection:text-white">
                <div className="w-14 h-14 rounded-2xl btn-primary flex items-center justify-center text-2xl font-black shadow-lg shadow-black/10 animate-bounce mb-3.5">
                    <i className="fa-solid fa-database"></i>
                </div>
                <div className="text-xs font-bold text-[color:var(--ink,#31252E)] flex items-center gap-2 font-mono">
                    <i className="fa-solid fa-spinner fa-spin text-[color:var(--accent,#843E70)]"></i>
                    <span>Connecting...</span>
                </div>
            </div>
        );
    }

    // 2. Unauthenticated or Initial Setup Screen
    if (!currentUser || setupRequired) {
        return (
            <LoginPage
                setupRequired={setupRequired}
                onLoginSuccess={handleLoginSuccess}
                onServerChange={(newBase) => setApiBase(newBase)}
            />
        );
    }

    const toggleSafeMode = () => {
        setSafeMode(prev => {
            const next = !prev;
            localStorage.setItem('db_safe_mode', String(next));
            addLog(next ? 'Safe Mode enabled — DELETE & DROP queries blocked' : 'Safe Mode disabled — destructive queries allowed', next ? 'info' : 'warning');
            return next;
        });
    };

    const toggleEditorTheme = () => {
        const next = editorTheme === 'dark' ? 'light' : 'dark';
        setEditorTheme(next);
        try { localStorage.setItem('sql-editor-theme', next); } catch {}
    };

    const loadWalSetting = async () => {
        setWalBusy(true);
        setWalError('');
        try {
            const res = await authFetch(`${API_BASE}/settings/wal`);
            const data = await res.json();
            if (!res.ok || typeof data.enabled !== 'boolean') throw new Error(data.error || 'WAL setting unavailable.');
            setWalEnabled(data.enabled);
        } catch (err) {
            setWalEnabled(null);
            setWalError(err.message || 'Could not load WAL setting.');
        } finally { setWalBusy(false); }
    };

    const changeWalSetting = async (enabled) => {
        setWalBusy(true);
        setWalError('');
        try {
            const res = await authFetch(`${API_BASE}/settings/wal`, {
                method: 'PUT',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify({ enabled })
            });
            const data = await res.json();
            if (!res.ok || typeof data.enabled !== 'boolean') throw new Error(data.error || 'Could not change WAL setting.');
            setWalEnabled(data.enabled);
            return true;
        } catch (err) {
            setWalError(err.message || 'Could not change WAL setting.');
            return false;
        } finally { setWalBusy(false); }
    };

    return (
        <div className="app-shell h-screen overflow-hidden flex bg-navbar-bg">
            {/* SIDEBAR: Schemas & Tables Only */}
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
                onQuickQuery={handleQuickQuery}
            />

            {/* MAIN CONTENT AREA */}
            <div className="flex-1 flex flex-col min-w-0 h-screen min-h-0 overflow-y-auto overflow-x-hidden">
                {/* Navbar with Tab Bar */}
                <Navbar
                    activeSchema={activeSchema}
                    activeTab={activeTab}
                    setActiveTab={setActiveTab}
                    selectedTable={selectedTable}
                    fetchTableData={fetchTableData}
                    handleExport={handleExport}
                    currentUser={currentUser}
                    onLogout={handleLogout}
                    onOpenUsersModal={() => setShowUsersModal(true)}
                    safeMode={safeMode}
                    onToggleSafeMode={toggleSafeMode}
                    appearance={appearance}
                    setAppearance={setAppearance}
                    editorTheme={editorTheme}
                    onToggleEditorTheme={toggleEditorTheme}
                    walEnabled={walEnabled}
                    walBusy={walBusy}
                    walError={walError}
                    onLoadWal={loadWalSetting}
                    onChangeWal={changeWalSetting}
                    benchmarkData={benchmarkData}
                    runBenchmark={runBenchmark}
                />

                {/* Page Body */}
                <main className="app-page-content p-8 flex-none flex flex-col gap-6 max-w-7xl w-full mx-auto">
                    {/* TAB: Records + SQL (merged) */}
                    {activeTab === "records" && (
                        <RecordsTable
                            records={records}
                            recordCount={recordCount}
                            recordsPage={recordsPage}
                            recordsPageSize={recordsPageSize}
                            onRecordsPageChange={(page) => {
                                setRecordsPage(page);
                                fetchTableData(selectedTable, page);
                            }}
                            schema={schema}
                            selectedTable={selectedTable}
                            safeMode={safeMode}
                            editorTheme={editorTheme}
                            toggleEditorTheme={toggleEditorTheme}
                            sqlQuery={sqlQuery}
                            setSqlQuery={setSqlQuery}
                            sqlResult={sqlResult}
                            setSqlResult={setSqlResult}
                            sqlExecuting={sqlExecuting}
                            sqlHistory={sqlHistory}
                            setSqlHistory={setSqlHistory}
                            executeSql={executeSql}
                            loadResultPage={loadResultPage}
                        />
                    )}

                    {/* TAB: Index Explorer with query path visualization */}
                    {activeTab === "tree" && (
                        <BPlusTreeVisualizer
                            treeData={treeData}
                            selectedTable={indexTable || selectedTable}
                            tables={tables}
                            onTableChange={(table) => {
                                setIndexTable(table);
                                setTreeQuery(null);
                                setSearchResult(null);
                                setRangeResults([]);
                            }}
                            fetchTableData={fetchTreeData}
                            onExpandTreeNode={(path) => fetchTreeData(indexTable || selectedTable, { path })}
                            searchKey={searchKey}
                            setSearchKey={setSearchKey}
                            onPointQuery={(event) => handleSearch(event, indexTable || selectedTable)}
                            searchResult={searchResult}
                            rangeLow={rangeLow}
                            setRangeLow={setRangeLow}
                            rangeHigh={rangeHigh}
                            setRangeHigh={setRangeHigh}
                            onRangeQuery={(event) => handleRangeSearch(event, indexTable || selectedTable)}
                            rangeResults={rangeResults}
                            treeQuery={treeQuery}
                        />
                    )}

                    {/* TAB: JSON Import / Export */}
                    <div hidden={activeTab !== "import_export"}>
                        <ImportExport
                            importText={importText}
                            setImportText={setImportText}
                            handleImport={handleImport}
                            handleExport={handleExport}
                            selectedTable={selectedTable}
                            records={records}
                        />
                    </div>

                    {/* TAB: Benchmark & Analytics */}
                    {activeTab === "benchmark" && (
                        <BenchmarkAnalytics
                            key={selectedTable}
                            loadBufferPool={async () => {
                                const response = await authFetch(`${API_BASE}/tables/${encodeURIComponent(selectedTable)}/buffer-pool`);
                                const data = await safeParseJson(response);
                                if (!response.ok) throw new Error(data?.error || `HTTP ${response.status}`);
                                return data;
                            }}
                            queryPerformance={queryPerformance}
                            benchmarkData={benchmarkData}
                            benchmarkLoading={benchmarkLoading}
                            benchmarkMessage={benchmarkMessage}
                            runBenchmark={runBenchmark}
                            selectedTable={selectedTable}
                        />
                    )}

                    {/* Activity Log */}
                    <ActivityLog
                        logs={logs}
                        setLogs={setLogs}
                    />
                </main>
            </div>

            {(indexPrompt || performancePrompt) && <div className="fixed bottom-5 right-5 z-[120] flex flex-col gap-3 items-end">
            {performancePrompt && (
                <aside role="dialog" aria-live="polite" aria-label="View query performance"
                    className="w-[min(390px,calc(100vw-2.5rem))] rounded-2xl border border-slate-200 bg-white p-4 shadow-2xl shadow-slate-900/15">
                    <div className="flex items-start gap-3">
                        <div className="flex h-9 w-9 shrink-0 items-center justify-center rounded-xl bg-slate-100 text-slate-700">
                            <i className="fa-solid fa-gauge-high" />
                        </div>
                        <div className="min-w-0 flex-1">
                            <h3 className="text-sm font-extrabold text-slate-800">View query performance?</h3>
                            <p className="mt-1 text-xs leading-5 text-slate-600">Show the statistics collected for this query on {performancePrompt.table}. No query will be rerun.</p>
                            <div className="mt-3 flex justify-end gap-2">
                                <button type="button" onClick={() => setPerformancePrompt(null)} className="rounded-lg border border-slate-200 px-3 py-2 text-xs font-bold text-slate-600">Not now</button>
                                <button type="button" onClick={showQueryPerformance} className="rounded-lg bg-slate-800 px-3 py-2 text-xs font-bold text-white">View stats</button>
                            </div>
                        </div>
                    </div>
                </aside>
            )}
            {indexPrompt && (
                <aside
                    role="dialog"
                    aria-live="polite"
                    aria-label="Visualize B+ Tree operation"
                    className="w-[min(390px,calc(100vw-2.5rem))] rounded-2xl border border-slate-200 bg-white p-4 shadow-2xl shadow-slate-900/15"
                >
                    <div className="flex items-start gap-3">
                        <div className="flex h-9 w-9 shrink-0 items-center justify-center rounded-xl bg-emerald-50 text-emerald-700">
                            <i className="fa-solid fa-diagram-project" />
                        </div>
                        <div className="min-w-0 flex-1">
                            <h3 className="text-sm font-extrabold text-slate-800">
                                {indexPrompt.type === 'insert' ? 'Visualize this insertion?'
                                    : indexPrompt.type === 'range' ? 'Visualize the index range scan?'
                                        : 'Visualize the index lookup?'}
                            </h3>
                            <p className="mt-1 text-xs leading-5 text-slate-600">
                                {indexPrompt.type === 'insert'
                                    ? `Key ${indexPrompt.key} was inserted into ${indexPrompt.table}. Watch the route to its leaf${indexPrompt.insertedCount > 1 ? ` (first of ${indexPrompt.insertedCount} inserted keys)` : ''}.`
                                    : indexPrompt.type === 'range'
                                        ? `${indexPrompt.table}.${indexPrompt.column} from ${indexPrompt.low} to ${indexPrompt.high} used the B+ Tree index.`
                                        : `${indexPrompt.table}.${indexPrompt.column} = ${indexPrompt.key} used the B+ Tree index.`}
                            </p>
                            <div className="mt-3 flex justify-end gap-2">
                                <button
                                    type="button"
                                    onClick={() => setIndexPrompt(null)}
                                    className="rounded-lg border border-slate-200 px-3 py-2 text-xs font-bold text-slate-600 hover:bg-slate-50"
                                >
                                    Not now
                                </button>
                                <button
                                    type="button"
                                    onClick={visualizeIndexPrompt}
                                    className="rounded-lg bg-emerald-700 px-3 py-2 text-xs font-bold text-white hover:bg-emerald-800"
                                >
                                    Visualize
                                </button>
                            </div>
                        </div>
                    </div>
                </aside>
            )}
            </div>}

            {/* New Table Modal */}
            <NewTableModal
                showNewTableModal={showNewTableModal}
                setShowNewTableModal={(show) => {
                    if (show) {
                        setNewTableName("");
                        setNewColumns([{ name: "id", type: "INT", is_primary_key: true, is_nullable: false }]);
                    }
                    setShowNewTableModal(show);
                }}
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
