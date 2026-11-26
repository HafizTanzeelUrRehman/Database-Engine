import React, { useState } from 'react';

export default function Sidepane({
    schemas,
    activeSchema,
    onSwitchSchema,
    onOpenNewSchemaModal,
    onCreateSchema,
    onDropSchema,
    tables,
    selectedTable,
    setSelectedTable,
    setShowNewTableModal,
    activeTab,
    setActiveTab,
    benchmarkData,
    runBenchmark,
    onQuickQuery
}) {
    // State for expanded tables in the object explorer tree
    const [expandedTables, setExpandedTables] = useState({});
    // State for expanded sections within a table (columns, indexes, foreign_keys)
    const [expandedSections, setExpandedSections] = useState({});
    // Quick search filter for tables / attributes
    const [filterQuery, setFilterQuery] = useState('');
    // Quick inline input fallback
    const [showInlineAddSchema, setShowInlineAddSchema] = useState(false);
    const [inlineSchemaName, setInlineSchemaName] = useState('');

    const toggleTableExpand = (tableName, e) => {
        if (e) e.stopPropagation();
        setExpandedTables(prev => ({
            ...prev,
            [tableName]: !prev[tableName]
        }));
    };

    const toggleSectionExpand = (key, e) => {
        if (e) e.stopPropagation();
        setExpandedSections(prev => ({
            ...prev,
            [key]: !prev[key]
        }));
    };

    const handleSelectTable = (tblName) => {
        setSelectedTable(tblName);
        if (activeTab !== 'records' && activeTab !== 'tree' && activeTab !== 'crud') {
            setActiveTab('records');
        }
    };

    const handleAddSchemaClick = () => {
        if (onOpenNewSchemaModal) {
            onOpenNewSchemaModal();
        } else {
            const name = window.prompt("Enter new database / schema name (e.g. ecommerce, healthcare):");
            if (name && onCreateSchema) {
                onCreateSchema(name);
            }
        }
    };

    const handleInlineCreate = (e) => {
        if (e) e.preventDefault();
        const trimmed = inlineSchemaName.trim().toLowerCase().replace(/[^a-z0-9_]/g, '_');
        if (trimmed) {
            if (onCreateSchema) {
                onCreateSchema(trimmed);
            }
            setInlineSchemaName('');
            setShowInlineAddSchema(false);
        }
    };

    // Filter tables by name or column name
    const filteredTables = tables.filter(t => {
        if (!filterQuery) return true;
        const q = filterQuery.toLowerCase();
        if (t.table_name.toLowerCase().includes(q)) return true;
        if (t.columns && t.columns.some(c => c.name.toLowerCase().includes(q) || c.type.toLowerCase().includes(q))) {
            return true;
        }
        return false;
    });

    return (
        <aside className="w-80 sidepane-root flex flex-col shrink-0 min-h-screen border-r border-sidepane-border shadow-xs select-none">
            {/* 1. Brand Header */}
            <div className="p-4 border-b sidepane-header flex items-center justify-between">
                <div className="flex items-center gap-3">
                    <div className="w-9 h-9 rounded-xl btn-primary flex items-center justify-center text-base font-black shadow-md shadow-black/10">
                        <i className="fa-solid fa-database"></i>
                    </div>
                    <div>
                        <h1 className="font-extrabold text-sm tracking-tight leading-tight flex items-center gap-1.5">
                            <span>Relational Engine</span>
                            <span className="text-[9px] bg-slate-100 text-slate-700 font-mono px-1.5 py-0.5 rounded font-bold border border-sidepane-border">v2.0</span>
                        </h1>
                        <span className="text-[10px] font-mono font-semibold text-slate-500">
                            Multi-Schema • Slotted Pages
                        </span>
                    </div>
                </div>
            </div>

            {/* 2. MySQL-style Database / Schema Switcher */}
            <div className="p-3.5 border-b sidepane-section">
                <div className="flex items-center justify-between mb-2">
                    <label className="text-[10px] uppercase tracking-wider font-extrabold flex items-center gap-1.5 opacity-90">
                        <i className="fa-solid fa-server text-[10px]"></i>
                        <span>Database Schemas</span>
                    </label>
                    <div className="flex items-center gap-1">
                        <button
                            type="button"
                            onClick={handleAddSchemaClick}
                            title="Create New Database / Schema (Open Dialog)"
                            className="btn-primary px-2.5 py-1 rounded text-[11px] font-extrabold transition shadow-xs flex items-center gap-1 cursor-pointer border border-sidepane-border"
                        >
                            <i className="fa-solid fa-plus text-[10px]"></i>
                            <span>New Schema</span>
                        </button>
                        <button
                            type="button"
                            onClick={() => setShowInlineAddSchema(prev => !prev)}
                            title="Toggle Quick Inline Input"
                            className="sidepane-badge hover:bg-sidepane-hover p-1 rounded text-[11px] transition border border-sidepane-border cursor-pointer"
                        >
                            <i className="fa-solid fa-keyboard text-[10px]"></i>
                        </button>
                    </div>
                </div>

                {/* Inline Quick Add Form */}
                {showInlineAddSchema && (
                    <form onSubmit={handleInlineCreate} className="mb-2.5 p-2 sidepane-header rounded-lg border border-sidepane-border flex items-center gap-1.5 animate-in fade-in duration-150">
                        <input
                            type="text"
                            autoFocus
                            value={inlineSchemaName}
                            onChange={(e) => setInlineSchemaName(e.target.value)}
                            placeholder="schema_name..."
                            className="sidepane-input text-xs px-2.5 py-1.5 rounded outline-none border flex-1 font-mono"
                        />
                        <button
                            type="submit"
                            title="Create Schema"
                            className="btn-primary px-2.5 py-1.5 rounded text-xs font-extrabold transition cursor-pointer"
                        >
                            <i className="fa-solid fa-check"></i>
                        </button>
                        <button
                            type="button"
                            onClick={() => setShowInlineAddSchema(false)}
                            title="Cancel"
                            className="opacity-75 hover:opacity-100 px-1.5 py-1.5 text-xs transition cursor-pointer"
                        >
                            <i className="fa-solid fa-xmark"></i>
                        </button>
                    </form>
                )}

                <div className="flex items-center gap-2">
                    <div className="relative flex-1">
                        <select
                            value={activeSchema || ''}
                            onChange={(e) => onSwitchSchema(e.target.value)}
                            className="w-full sidepane-input text-xs font-bold rounded-lg pl-8 pr-3 py-2 border outline-none cursor-pointer appearance-none font-mono transition"
                        >
                            {schemas.map(s => {
                                const sName = typeof s === 'string' ? s : s.schema_name;
                                return (
                                    <option key={sName} value={sName} className="bg-white text-slate-800 font-semibold">
                                        {sName} {sName === activeSchema ? '★ (active)' : ''}
                                    </option>
                                );
                            })}
                        </select>
                        <i className="fa-solid fa-layer-group absolute left-2.5 top-2.5 text-xs pointer-events-none opacity-80"></i>
                        <i className="fa-solid fa-chevron-down absolute right-2.5 top-3 text-[10px] pointer-events-none opacity-80"></i>
                    </div>

                    {schemas.length > 1 && (
                        <button
                            onClick={() => onDropSchema(activeSchema)}
                            title={`Drop schema '${activeSchema}'`}
                            className="bg-rose-50 hover:bg-rose-600 text-rose-600 hover:text-white p-2 rounded-lg text-xs font-bold transition border border-rose-200 cursor-pointer"
                        >
                            <i className="fa-solid fa-trash-can"></i>
                        </button>
                    )}
                </div>
            </div>

            {/* 3. Object Explorer: Tables Tree View */}
            <div className="flex-1 flex flex-col min-h-0 border-b border-sidepane-border">
                {/* Tables Header & Quick Filter */}
                <div className="p-3 border-b border-sidepane-border sidepane-subbar space-y-2">
                    <div className="flex items-center justify-between text-xs">
                        <span className="font-extrabold uppercase tracking-wider text-[10px] flex items-center gap-1.5 text-slate-700">
                            <i className="fa-solid fa-folder-tree opacity-80"></i>
                            <span>Tables in <strong>{activeSchema}</strong> ({tables.length})</span>
                        </span>
                        <button
                            onClick={() => setShowNewTableModal(true)}
                            title="Create New Table in this Schema"
                            className="bg-white hover:bg-slate-100 text-slate-700 hover:text-slate-900 px-2 py-0.5 rounded text-[10px] font-bold transition border border-sidepane-border cursor-pointer"
                        >
                            <i className="fa-solid fa-plus mr-1"></i>Table
                        </button>
                    </div>

                    {/* Filter Input */}
                    <div className="relative">
                        <input
                            type="text"
                            value={filterQuery}
                            onChange={(e) => setFilterQuery(e.target.value)}
                            placeholder="Filter tables & attributes..."
                            className="w-full sidepane-input text-xs rounded-md pl-7 pr-2.5 py-1.5 border outline-none font-mono text-[11px]"
                        />
                        <i className="fa-solid fa-magnifying-glass absolute left-2.5 top-2.5 text-[10px] opacity-75"></i>
                        {filterQuery && (
                            <button onClick={() => setFilterQuery('')} className="absolute right-2 top-2 opacity-75 hover:opacity-100 text-[10px] cursor-pointer">
                                <i className="fa-solid fa-xmark"></i>
                            </button>
                        )}
                    </div>
                </div>

                {/* Tree Items List */}
                <div className="flex-1 overflow-y-auto custom-scrollbar p-2 space-y-1 font-mono text-xs">
                    {filteredTables.length === 0 ? (
                        <div className="p-6 text-center opacity-80">
                            <i className="fa-solid fa-table-list text-2xl mb-2 opacity-60"></i>
                            <p className="text-xs">No tables in <span className="font-bold">{activeSchema}</span></p>
                            <button
                                onClick={() => setShowNewTableModal(true)}
                                className="mt-2 hover:underline text-[11px] font-sans font-bold cursor-pointer"
                            >
                                + Create your first table
                            </button>
                        </div>
                    ) : (
                        filteredTables.map(tbl => {
                            const isExpanded = !!expandedTables[tbl.table_name];
                            const isSelected = selectedTable === tbl.table_name;
                            const colsKey = `${tbl.table_name}_columns`;
                            const idxKey = `${tbl.table_name}_indexes`;
                            const fkKey = `${tbl.table_name}_fks`;

                            const colsExpanded = expandedSections[colsKey] !== false; // default open
                            const idxExpanded = !!expandedSections[idxKey];
                            const fkExpanded = !!expandedSections[fkKey];

                            const pkCol = tbl.columns?.find(c => c.is_primary_key);

                            return (
                                <div key={tbl.table_name} className="flex flex-col rounded-lg overflow-hidden border border-transparent transition">
                                    {/* Table Node Header */}
                                    <div
                                        onClick={() => handleSelectTable(tbl.table_name)}
                                        className={`px-2.5 py-2 rounded-lg cursor-pointer flex items-center justify-between group transition ${
                                            isSelected 
                                            ? "sidepane-item-active"
                                            : "sidepane-item"
                                            }`}
                                    >
                                        <div className="flex items-center gap-2 min-w-0">
                                            {/* Expand/Collapse Caret */}
                                            <button
                                                type="button"
                                                onClick={(e) => toggleTableExpand(tbl.table_name, e)}
                                                className="w-4 h-4 flex items-center justify-center rounded text-[10px] transition cursor-pointer opacity-80 hover:opacity-100"
                                            >
                                                <i className={`fa-solid ${isExpanded ? 'fa-chevron-down' : 'fa-chevron-right'}`}></i>
                                            </button>

                                            <i className="fa-solid fa-table text-xs opacity-80"></i>
                                            <span className="truncate font-sans font-bold text-xs">{tbl.table_name}</span>
                                        </div>

                                        <div className="flex items-center gap-1.5 shrink-0">
                                            <span className={`text-[10px] px-1.5 py-0.2 rounded font-mono font-medium ${isSelected ? "sidepane-badge-active" : "sidepane-badge"
                                                }`}>
                                                {tbl.record_count !== undefined ? `${tbl.record_count} r` : `${tbl.columns?.length || 0} cols`}
                                            </span>

                                            {/* Quick Query Button */}
                                            {onQuickQuery && (
                                                <button
                                                    onClick={(e) => {
                                                        e.stopPropagation();
                                                        onQuickQuery(`SELECT * FROM ${tbl.table_name};`);
                                                    }}
                                                    title={`Run SELECT * FROM ${tbl.table_name}`}
                                                    className="opacity-0 group-hover:opacity-100 p-1 rounded hover:bg-sidepane-header transition cursor-pointer"
                                                >
                                                    <i className="fa-solid fa-play text-[9px]"></i>
                                                </button>
                                            )}
                                        </div>
                                    </div>

                                    {/* Expanded Table Subtree: Attributes, Indexes, Foreign Keys */}
                                    {isExpanded && (
                                        <div className="pl-5 pr-2 py-1.5 sidepane-subtree-container ml-3 space-y-1.5 my-1 rounded-r-md">
                                            {/* Subfolder 1: Columns */}
                                            <div>
                                                <div
                                                    onClick={(e) => toggleSectionExpand(colsKey, e)}
                                                    className="flex items-center justify-between py-1 px-1.5 rounded cursor-pointer font-sans font-semibold text-[11px] sidepane-item transition group"
                                                >
                                                    <div className="flex items-center gap-1.5">
                                                        <span className="w-3.5 h-3.5 flex items-center justify-center opacity-80 group-hover:opacity-100 transition">
                                                            <i className={`fa-solid ${colsExpanded ? 'fa-chevron-down' : 'fa-chevron-right'} text-[9px]`}></i>
                                                        </span>
                                                        <i className={`fa-solid ${colsExpanded ? 'fa-folder-open' : 'fa-folder'} text-[11px] opacity-80`}></i>
                                                        <span>Columns</span>
                                                    </div>
                                                    <span className="text-[10px] sidepane-badge px-1.5 py-0.2 rounded font-mono font-medium border border-sidepane-border">
                                                        {tbl.columns?.length || 0}
                                                    </span>
                                                </div>

                                                {colsExpanded && (
                                                    <div className="pl-5 space-y-1 pt-0.5 pb-1">
                                                        {tbl.columns?.map(col => (
                                                            <div
                                                                key={col.name}
                                                                className="flex items-center justify-between text-[11px] py-0.5 group"
                                                            >
                                                                <div className="flex items-center gap-1.5 truncate">
                                                                    {col.is_primary_key ? (
                                                                        <i className="fa-solid fa-key text-[10px] text-amber-700" title="Primary Key"></i>
                                                                    ) : (
                                                                        <i className="fa-regular fa-file-lines text-[10px] opacity-60"></i>
                                                                    )}
                                                                    <span className={col.is_primary_key ? "text-[#8F5325] font-black truncate" : "font-medium truncate"}>
                                                                        {col.name}
                                                                    </span>
                                                                </div>

                                                                <div className="flex items-center gap-1 text-[10px] shrink-0 font-mono">
                                                                    {col.is_primary_key && (
                                                                        <span className="bg-amber-100 text-amber-800 border border-amber-300 px-1 rounded text-[9px] font-bold">PK</span>
                                                                    )}
                                                                    <span className={`px-1 rounded text-[9px] font-bold ${
                                                                        col.type === 'INT' ? 'bg-sky-100 text-sky-800 border border-sky-200' :
                                                                        col.type === 'DOUBLE' ? 'bg-purple-100 text-purple-800 border border-purple-200' :
                                                                        col.type === 'BOOL' ? 'bg-emerald-100 text-emerald-800 border border-emerald-200' : 'bg-slate-100 text-slate-700 border border-slate-200'
                                                                    }`}>
                                                                        {col.type}
                                                                    </span>
                                                                    {!col.is_nullable && (
                                                                        <span className="opacity-75 text-[9px] font-bold" title="NOT NULL">NN</span>
                                                                    )}
                                                                </div>
                                                            </div>
                                                        ))}
                                                    </div>
                                                )}
                                            </div>

                                            {/* Subfolder 2: Indexes */}
                                            <div>
                                                <div
                                                    onClick={(e) => toggleSectionExpand(idxKey, e)}
                                                    className="flex items-center justify-between py-1 px-1.5 rounded cursor-pointer font-sans font-semibold text-[11px] sidepane-item transition group"
                                                >
                                                    <div className="flex items-center gap-1.5">
                                                        <span className="w-3.5 h-3.5 flex items-center justify-center opacity-80 group-hover:opacity-100 transition">
                                                            <i className={`fa-solid ${idxExpanded ? 'fa-chevron-down' : 'fa-chevron-right'} text-[9px]`}></i>
                                                        </span>
                                                        <i className={`fa-solid ${idxExpanded ? 'fa-folder-open' : 'fa-folder'} text-[11px] opacity-80`}></i>
                                                        <span>Indexes</span>
                                                    </div>
                                                    <span className="text-[10px] sidepane-badge px-1.5 py-0.2 rounded font-mono font-medium border border-sidepane-border">
                                                        {pkCol ? 1 : 0}
                                                    </span>
                                                </div>

                                                {idxExpanded && (
                                                    <div className="pl-5 space-y-1 pt-0.5 pb-1 text-[11px]">
                                                        {pkCol ? (
                                                            <div className="flex items-center justify-between text-[11px] py-0.5">
                                                                <div className="flex items-center gap-1.5 truncate text-[#8F5325] font-semibold">
                                                                    <i className="fa-solid fa-bolt-lightning text-amber-700 text-[10px]"></i>
                                                                    <span>PRIMARY</span>
                                                                </div>
                                                                <span className="text-[9px] font-mono font-bold opacity-80">
                                                                    B+ Tree ({pkCol.name})
                                                                </span>
                                                            </div>
                                                        ) : (
                                                            <div className="text-[10px] opacity-60 italic">No index defined</div>
                                                        )}
                                                    </div>
                                                )}
                                            </div>

                                            {/* Subfolder 3: Foreign Keys */}
                                            <div>
                                                <div
                                                    onClick={(e) => toggleSectionExpand(fkKey, e)}
                                                    className="flex items-center justify-between py-1 px-1.5 rounded cursor-pointer font-sans font-semibold text-[11px] sidepane-item transition group"
                                                >
                                                    <div className="flex items-center gap-1.5">
                                                        <span className="w-3.5 h-3.5 flex items-center justify-center opacity-80 group-hover:opacity-100 transition">
                                                            <i className={`fa-solid ${fkExpanded ? 'fa-chevron-down' : 'fa-chevron-right'} text-[9px]`}></i>
                                                        </span>
                                                        <i className={`fa-solid ${fkExpanded ? 'fa-folder-open' : 'fa-folder'} text-[11px] opacity-80`}></i>
                                                        <span>Foreign Keys</span>
                                                    </div>
                                                    <span className="text-[10px] sidepane-badge px-1.5 py-0.2 rounded font-mono font-medium border border-sidepane-border">
                                                        0
                                                    </span>
                                                </div>

                                                {fkExpanded && (
                                                    <div className="pl-5 pt-0.5 pb-1 text-[10px] opacity-60 italic">
                                                        No foreign keys configured
                                                    </div>
                                                )}
                                            </div>
                                        </div>
                                    )}
                                </div>
                            );
                        })
                    )}
                </div>
            </div>

            {/* 4. Navigation Menu Links */}
            <nav className="p-3 border-b border-sidepane-border flex flex-col gap-1 text-xs font-semibold sidepane-header opacity-95">
                <button
                    onClick={() => setActiveTab("records")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${activeTab === "records"
                        ? "sidepane-item-active"
                        : "sidepane-item"
                        }`}
                >
                    <i className="fa-solid fa-table-cells w-4 text-center"></i>
                    <span>Records Table</span>
                </button>

                <button
                    onClick={() => setActiveTab("sql")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${activeTab === "sql"
                        ? "sidepane-item-active"
                        : "sidepane-item"
                        }`}
                >
                    <i className="fa-solid fa-terminal w-4 text-center text-emerald-800"></i>
                    <div className="flex items-center justify-between flex-1">
                        <span>SQL Console</span>
                        <span className={`text-[9px] px-1.5 py-0.5 rounded font-bold uppercase ${
                            activeTab === "sql" ? "bg-white/30 text-white" : "bg-emerald-100 text-emerald-800"
                        }`}>SQL</span>
                    </div>
                </button>

                <button
                    onClick={() => setActiveTab("tree")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${activeTab === "tree"
                        ? "sidepane-item-active"
                        : "sidepane-item"
                        }`}
                >
                    <i className="fa-solid fa-diagram-project w-4 text-center"></i>
                    <span>B+ Tree Visualizer</span>
                </button>

                <button
                    onClick={() => setActiveTab("crud")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${activeTab === "crud"
                        ? "sidepane-item-active"
                        : "sidepane-item"
                        }`}
                >
                    <i className="fa-solid fa-bolt w-4 text-center text-amber-800"></i>
                    <span>Operations & Queries</span>
                </button>

                <button
                    onClick={() => setActiveTab("import_export")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${activeTab === "import_export"
                        ? "sidepane-item-active"
                        : "sidepane-item"
                        }`}
                >
                    <i className="fa-solid fa-file-import w-4 text-center text-cyan-800"></i>
                    <span>JSON Import / Export</span>
                </button>

                <button
                    onClick={() => {
                        setActiveTab("benchmark");
                        if (!benchmarkData) runBenchmark();
                    }}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${activeTab === "benchmark"
                        ? "sidepane-item-active"
                        : "sidepane-item"
                        }`}
                >
                    <i className="fa-solid fa-gauge-high w-4 text-center text-rose-800"></i>
                    <span>Benchmark & Analytics</span>
                </button>
            </nav>

            {/* 5. Active Schema Status Indicator */}
            <div className="p-3.5 sidepane-header border-t border-sidepane-border text-xs font-mono">
                <div className="sidepane-status-card rounded-xl p-3 flex flex-col gap-2 shadow-xs">
                    <div className="flex items-center justify-between text-[11px]">
                        <span className="font-sans font-bold flex items-center gap-1.5 uppercase tracking-wider text-[10px]">
                            <i className="fa-solid fa-circle-dot text-emerald-500 animate-pulse text-[8px]"></i>
                            <span>Active Schema</span>
                        </span>
                        <span className="bg-emerald-100 text-emerald-700 border border-emerald-300 px-1.5 py-0.5 rounded text-[10px] font-bold">
                            ONLINE
                        </span>
                    </div>

                    <div className="flex items-center gap-2">
                        <div className="w-7 h-7 rounded-lg btn-primary flex items-center justify-center font-bold text-xs shrink-0">
                            <i className="fa-solid fa-database"></i>
                        </div>
                        <div className="truncate">
                            <div className="font-black text-sm truncate font-sans text-slate-800">
                                {activeSchema || 'None'}
                            </div>
                            <div className="text-[10px] font-mono truncate text-slate-500">
                                data/{activeSchema}/
                            </div>
                        </div>
                    </div>

                    <div className="pt-2 border-t border-sidepane-status-border flex items-center justify-between text-[10px] text-slate-600">
                        <span>{tables.length} table(s) registered</span>
                        <span className="font-bold text-[#8F5325]">Port 8080</span>
                    </div>
                </div>
            </div>
        </aside>
    );
}
