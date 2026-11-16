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
        <aside className="w-80 bg-[#482E1D] text-[#F5EBE0] flex flex-col shrink-0 min-h-screen border-r border-[#633E26] shadow-2xl select-none">
            {/* 1. Brand Header: Lighter Chocolate Brown with Beige/Skin Accents */}
            <div className="p-4 border-b border-[#633E26] flex items-center justify-between bg-[#3A2315]">
                <div className="flex items-center gap-3">
                    <div className="w-9 h-9 rounded-xl bg-gradient-to-tr from-[#D4A373] to-[#E6CCB2] flex items-center justify-center text-[#2E180E] text-base font-black shadow-md shadow-black/10">
                        <i className="fa-solid fa-database"></i>
                    </div>
                    <div>
                        <h1 className="font-extrabold text-sm tracking-tight text-white leading-tight flex items-center gap-1.5">
                            <span>Relational Engine</span>
                            <span className="text-[9px] bg-[#D4A373]/25 text-[#FAEDCD] font-mono px-1.5 py-0.5 rounded font-bold border border-[#D4A373]/40">v2.0</span>
                        </h1>
                        <span className="text-[10px] font-mono font-medium text-[#E6CCB2]">
                            Multi-Schema • Slotted Pages
                        </span>
                    </div>
                </div>
            </div>

            {/* 2. MySQL-style Database / Schema Switcher */}
            <div className="p-3.5 border-b border-[#633E26] bg-[#482E1D]">
                <div className="flex items-center justify-between mb-2">
                    <label className="text-[10px] uppercase tracking-wider font-extrabold text-[#FAEDCD] flex items-center gap-1.5">
                        <i className="fa-solid fa-server text-[10px] text-[#D4A373]"></i>
                        <span>Database Schemas</span>
                    </label>
                    <div className="flex items-center gap-1">
                        <button 
                            type="button"
                            onClick={handleAddSchemaClick}
                            title="Create New Database / Schema (Open Dialog)"
                            className="bg-[#D4A373] hover:bg-[#C59260] text-[#2E180E] px-2.5 py-1 rounded text-[11px] font-extrabold transition shadow-xs flex items-center gap-1 cursor-pointer"
                        >
                            <i className="fa-solid fa-plus text-[10px]"></i>
                            <span>New Schema</span>
                        </button>
                        <button 
                            type="button"
                            onClick={() => setShowInlineAddSchema(prev => !prev)}
                            title="Toggle Quick Inline Input"
                            className="bg-[#583823] hover:bg-[#68432B] text-[#FAEDCD] p-1 rounded text-[11px] transition border border-[#734A2E] cursor-pointer"
                        >
                            <i className="fa-solid fa-keyboard text-[10px]"></i>
                        </button>
                    </div>
                </div>

                {/* Inline Quick Add Form */}
                {showInlineAddSchema && (
                    <form onSubmit={handleInlineCreate} className="mb-2.5 p-2 bg-[#3A2315] rounded-lg border border-[#734A2E] flex items-center gap-1.5 animate-in fade-in duration-150">
                        <input
                            type="text"
                            autoFocus
                            value={inlineSchemaName}
                            onChange={(e) => setInlineSchemaName(e.target.value)}
                            placeholder="schema_name..."
                            className="bg-[#482E1D] text-white text-xs px-2.5 py-1.5 rounded outline-none border border-[#633E26] focus:border-[#D4A373] flex-1 font-mono placeholder:text-stone-300"
                        />
                        <button
                            type="submit"
                            title="Create Schema"
                            className="bg-[#D4A373] hover:bg-[#C59260] text-[#2E180E] px-2.5 py-1.5 rounded text-xs font-extrabold transition cursor-pointer"
                        >
                            <i className="fa-solid fa-check"></i>
                        </button>
                        <button
                            type="button"
                            onClick={() => setShowInlineAddSchema(false)}
                            title="Cancel"
                            className="text-[#E6CCB2] hover:text-white px-1.5 py-1.5 text-xs transition cursor-pointer"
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
                            className="w-full bg-[#583823] text-[#FFF1E6] text-xs font-bold rounded-lg pl-8 pr-3 py-2 border border-[#734A2E] outline-none cursor-pointer focus:border-[#D4A373] appearance-none font-mono transition"
                        >
                            {schemas.map(s => {
                                const sName = typeof s === 'string' ? s : s.schema_name;
                                return (
                                    <option key={sName} value={sName} className="bg-[#482E1D] text-[#FFF1E6]">
                                        {sName} {sName === activeSchema ? '★ (active)' : ''}
                                    </option>
                                );
                            })}
                        </select>
                        <i className="fa-solid fa-layer-group text-[#D4A373] absolute left-2.5 top-2.5 text-xs pointer-events-none"></i>
                        <i className="fa-solid fa-chevron-down text-[#E6CCB2] absolute right-2.5 top-3 text-[10px] pointer-events-none"></i>
                    </div>

                    {schemas.length > 1 && (
                        <button
                            onClick={() => onDropSchema(activeSchema)}
                            title={`Drop schema '${activeSchema}'`}
                            className="bg-rose-500/20 hover:bg-rose-600 text-rose-200 hover:text-white p-2 rounded-lg text-xs font-bold transition border border-rose-500/30 cursor-pointer"
                        >
                            <i className="fa-solid fa-trash-can"></i>
                        </button>
                    )}
                </div>
            </div>

            {/* 3. Object Explorer: Tables Tree View */}
            <div className="flex-1 flex flex-col min-h-0 border-b border-[#633E26]">
                {/* Tables Header & Quick Filter */}
                <div className="p-3 border-b border-[#633E26] bg-[#3A2315]/60 space-y-2">
                    <div className="flex items-center justify-between text-xs">
                        <span className="font-extrabold uppercase tracking-wider text-[#E6CCB2] text-[10px] flex items-center gap-1.5">
                            <i className="fa-solid fa-folder-tree text-[#D4A373]"></i>
                            <span>Tables in <strong className="text-white">{activeSchema}</strong> ({tables.length})</span>
                        </span>
                        <button 
                            onClick={() => setShowNewTableModal(true)}
                            title="Create New Table in this Schema"
                            className="bg-[#583823] hover:bg-[#D4A373] text-[#FFF1E6] hover:text-[#2E180E] px-2 py-0.5 rounded text-[10px] font-bold transition border border-[#734A2E] cursor-pointer"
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
                            className="w-full bg-[#583823] text-[#FFF1E6] text-xs rounded-md pl-7 pr-2.5 py-1.5 border border-[#734A2E] outline-none focus:border-[#D4A373] font-mono placeholder:text-stone-300 text-[11px]"
                        />
                        <i className="fa-solid fa-magnifying-glass text-[#D4A373] absolute left-2.5 top-2.5 text-[10px]"></i>
                        {filterQuery && (
                            <button onClick={() => setFilterQuery('')} className="absolute right-2 top-2 text-[#E6CCB2] hover:text-white text-[10px] cursor-pointer">
                                <i className="fa-solid fa-xmark"></i>
                            </button>
                        )}
                    </div>
                </div>

                {/* Tree Items List */}
                <div className="flex-1 overflow-y-auto custom-scrollbar p-2 space-y-1 font-mono text-xs">
                    {filteredTables.length === 0 ? (
                        <div className="p-6 text-center text-[#E6CCB2]/80">
                            <i className="fa-solid fa-table-list text-2xl mb-2 text-[#D4A373]/60"></i>
                            <p className="text-xs">No tables in <span className="text-white font-bold">{activeSchema}</span></p>
                            <button
                                onClick={() => setShowNewTableModal(true)}
                                className="mt-2 text-[#FAEDCD] hover:text-white text-[11px] font-sans font-bold underline cursor-pointer"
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
                                    {/* Table Node Header: Selected has high-contrast beige fill with dark brown text */}
                                    <div 
                                        onClick={() => handleSelectTable(tbl.table_name)}
                                        className={`px-2.5 py-2 rounded-lg cursor-pointer flex items-center justify-between group transition ${
                                            isSelected 
                                                ? "bg-[#D4A373] text-[#2E180E] font-black shadow-md" 
                                                : "text-[#FFF1E6] hover:bg-[#5C3B25] hover:text-white"
                                        }`}
                                    >
                                        <div className="flex items-center gap-2 min-w-0">
                                            {/* Expand/Collapse Caret */}
                                            <button
                                                type="button"
                                                onClick={(e) => toggleTableExpand(tbl.table_name, e)}
                                                className={`w-4 h-4 flex items-center justify-center rounded text-[10px] transition cursor-pointer ${
                                                    isSelected ? "text-[#2E180E] hover:bg-[#C59260]" : "text-[#D4A373] hover:bg-[#68432B]"
                                                }`}
                                            >
                                                <i className={`fa-solid ${isExpanded ? 'fa-chevron-down' : 'fa-chevron-right'}`}></i>
                                            </button>

                                            <i className={`fa-solid fa-table text-xs ${isSelected ? 'text-[#2E180E]' : 'text-[#D4A373]'}`}></i>
                                            <span className="truncate font-sans font-bold text-xs">{tbl.table_name}</span>
                                        </div>

                                        <div className="flex items-center gap-1.5 shrink-0">
                                            <span className={`text-[10px] px-1.5 py-0.2 rounded font-mono font-medium ${
                                                isSelected ? "bg-[#B88758] text-[#2E180E] font-bold" : "bg-[#583823] text-[#FAEDCD]"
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
                                                    className="opacity-0 group-hover:opacity-100 p-1 rounded hover:bg-[#68432B] text-[#FFF1E6] hover:text-emerald-300 transition cursor-pointer"
                                                >
                                                    <i className="fa-solid fa-play text-[9px]"></i>
                                                </button>
                                            )}
                                        </div>
                                    </div>

                                    {/* Expanded Table Subtree: Attributes, Indexes, Foreign Keys */}
                                    {isExpanded && (
                                        <div className="pl-5 pr-2 py-1.5 bg-[#3A2315]/80 border-l-2 border-[#D4A373] ml-3 space-y-1.5 my-1 rounded-r-md">
                                            {/* Subfolder 1: Columns with Clear Expand/Collapse Arrow */}
                                            <div>
                                                <div 
                                                    onClick={(e) => toggleSectionExpand(colsKey, e)}
                                                    className="flex items-center justify-between py-1 px-1.5 rounded cursor-pointer font-sans font-semibold text-[11px] hover:bg-[#583823] text-[#F5EBE0] hover:text-white transition group"
                                                >
                                                    <div className="flex items-center gap-1.5">
                                                        <span className="w-3.5 h-3.5 flex items-center justify-center text-[#D4A373] group-hover:text-white transition">
                                                            <i className={`fa-solid ${colsExpanded ? 'fa-chevron-down' : 'fa-chevron-right'} text-[9px]`}></i>
                                                        </span>
                                                        <i className={`fa-solid ${colsExpanded ? 'fa-folder-open text-[#D4A373]' : 'fa-folder text-[#D4A373]'} text-[11px]`}></i>
                                                        <span>Columns</span>
                                                    </div>
                                                    <span className="text-[10px] bg-[#583823] text-[#FAEDCD] px-1.5 py-0.2 rounded font-mono font-medium border border-[#734A2E]">
                                                        {tbl.columns?.length || 0}
                                                    </span>
                                                </div>

                                                {colsExpanded && (
                                                    <div className="pl-5 space-y-1 pt-0.5 pb-1">
                                                        {tbl.columns?.map(col => (
                                                            <div 
                                                                key={col.name} 
                                                                className="flex items-center justify-between text-[11px] py-0.5 group hover:text-white"
                                                            >
                                                                <div className="flex items-center gap-1.5 truncate">
                                                                    {col.is_primary_key ? (
                                                                        <i className="fa-solid fa-key text-[10px] text-amber-300" title="Primary Key"></i>
                                                                    ) : (
                                                                        <i className="fa-regular fa-file-lines text-[10px] text-stone-300"></i>
                                                                    )}
                                                                    <span className={col.is_primary_key ? "text-amber-200 font-bold truncate" : "text-[#FFF1E6] truncate"}>
                                                                        {col.name}
                                                                    </span>
                                                                </div>

                                                                <div className="flex items-center gap-1 text-[10px] shrink-0 font-mono">
                                                                    {col.is_primary_key && (
                                                                        <span className="bg-amber-400/25 text-amber-200 border border-amber-400/40 px-1 rounded text-[9px] font-bold">PK</span>
                                                                    )}
                                                                    <span className={`px-1 rounded text-[9px] font-bold ${
                                                                        col.type === 'INT' ? 'bg-[#D4A373]/25 text-[#FAEDCD]' :
                                                                        col.type === 'DOUBLE' ? 'bg-purple-500/25 text-purple-200' :
                                                                        col.type === 'BOOL' ? 'bg-emerald-500/25 text-emerald-200' : 'bg-[#583823] text-[#FFF1E6]'
                                                                    }`}>
                                                                        {col.type}
                                                                    </span>
                                                                    {!col.is_nullable && (
                                                                        <span className="text-stone-300 text-[9px]" title="NOT NULL">NN</span>
                                                                    )}
                                                                </div>
                                                            </div>
                                                        ))}
                                                    </div>
                                                )}
                                            </div>

                                            {/* Subfolder 2: Indexes with Clear Expand/Collapse Arrow */}
                                            <div>
                                                <div 
                                                    onClick={(e) => toggleSectionExpand(idxKey, e)}
                                                    className="flex items-center justify-between py-1 px-1.5 rounded cursor-pointer font-sans font-semibold text-[11px] hover:bg-[#583823] text-[#F5EBE0] hover:text-white transition group"
                                                >
                                                    <div className="flex items-center gap-1.5">
                                                        <span className="w-3.5 h-3.5 flex items-center justify-center text-[#D4A373] group-hover:text-white transition">
                                                            <i className={`fa-solid ${idxExpanded ? 'fa-chevron-down' : 'fa-chevron-right'} text-[9px]`}></i>
                                                        </span>
                                                        <i className={`fa-solid ${idxExpanded ? 'fa-folder-open text-[#D4A373]' : 'fa-folder text-[#D4A373]'} text-[11px]`}></i>
                                                        <span>Indexes</span>
                                                    </div>
                                                    <span className="text-[10px] bg-[#583823] text-[#FAEDCD] px-1.5 py-0.2 rounded font-mono font-medium border border-[#734A2E]">
                                                        {pkCol ? 1 : 0}
                                                    </span>
                                                </div>

                                                {idxExpanded && (
                                                    <div className="pl-5 space-y-1 pt-0.5 pb-1 text-[11px]">
                                                        {pkCol ? (
                                                            <div className="flex items-center justify-between text-[11px] py-0.5">
                                                                <div className="flex items-center gap-1.5 truncate text-amber-200 font-semibold">
                                                                    <i className="fa-solid fa-bolt-lightning text-amber-300 text-[10px]"></i>
                                                                    <span>PRIMARY</span>
                                                                </div>
                                                                <span className="text-[9px] text-[#FAEDCD] font-mono">
                                                                    B+ Tree ({pkCol.name})
                                                                </span>
                                                            </div>
                                                        ) : (
                                                            <div className="text-[10px] text-stone-300 italic">No index defined</div>
                                                        )}
                                                    </div>
                                                )}
                                            </div>

                                            {/* Subfolder 3: Foreign Keys with Clear Expand/Collapse Arrow */}
                                            <div>
                                                <div 
                                                    onClick={(e) => toggleSectionExpand(fkKey, e)}
                                                    className="flex items-center justify-between py-1 px-1.5 rounded cursor-pointer font-sans font-semibold text-[11px] hover:bg-[#583823] text-[#F5EBE0] hover:text-white transition group"
                                                >
                                                    <div className="flex items-center gap-1.5">
                                                        <span className="w-3.5 h-3.5 flex items-center justify-center text-[#D4A373] group-hover:text-white transition">
                                                            <i className={`fa-solid ${fkExpanded ? 'fa-chevron-down' : 'fa-chevron-right'} text-[9px]`}></i>
                                                        </span>
                                                        <i className={`fa-solid ${fkExpanded ? 'fa-folder-open text-[#D4A373]' : 'fa-folder text-[#D4A373]'} text-[11px]`}></i>
                                                        <span>Foreign Keys</span>
                                                    </div>
                                                    <span className="text-[10px] bg-[#583823] text-[#FAEDCD] px-1.5 py-0.2 rounded font-mono font-medium border border-[#734A2E]">
                                                        0
                                                    </span>
                                                </div>

                                                {fkExpanded && (
                                                    <div className="pl-5 pt-0.5 pb-1 text-[10px] text-stone-300 italic">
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
            <nav className="p-3 border-b border-[#633E26] flex flex-col gap-1 text-xs font-semibold bg-[#3A2315]/40">
                <button 
                    onClick={() => setActiveTab("records")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${
                        activeTab === "records"
                            ? "bg-[#D4A373] text-[#2E180E] font-black shadow-sm"
                            : "text-[#FFF1E6] hover:bg-[#583823] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-table-cells w-4 text-center"></i>
                    <span>Records Table</span>
                </button>

                <button 
                    onClick={() => setActiveTab("sql")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${
                        activeTab === "sql"
                            ? "bg-[#D4A373] text-[#2E180E] font-black shadow-sm"
                            : "text-[#FFF1E6] hover:bg-[#583823] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-terminal w-4 text-center text-emerald-300"></i>
                    <div className="flex items-center justify-between flex-1">
                        <span>SQL Console</span>
                        <span className="text-[9px] bg-emerald-500/25 text-emerald-200 px-1.5 py-0.5 rounded font-bold uppercase">SQL</span>
                    </div>
                </button>

                <button 
                    onClick={() => setActiveTab("tree")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${
                        activeTab === "tree"
                            ? "bg-[#D4A373] text-[#2E180E] font-black shadow-sm"
                            : "text-[#FFF1E6] hover:bg-[#583823] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-diagram-project w-4 text-center text-[#D4A373]"></i>
                    <span>B+ Tree Visualizer</span>
                </button>

                <button 
                    onClick={() => setActiveTab("crud")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${
                        activeTab === "crud"
                            ? "bg-[#D4A373] text-[#2E180E] font-black shadow-sm"
                            : "text-[#FFF1E6] hover:bg-[#583823] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-bolt w-4 text-center text-amber-300"></i>
                    <span>Operations & Queries</span>
                </button>

                <button 
                    onClick={() => setActiveTab("import_export")}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${
                        activeTab === "import_export"
                            ? "bg-[#D4A373] text-[#2E180E] font-black shadow-sm"
                            : "text-[#FFF1E6] hover:bg-[#583823] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-file-import w-4 text-center text-cyan-300"></i>
                    <span>JSON Import / Export</span>
                </button>

                <button 
                    onClick={() => {
                        setActiveTab("benchmark");
                        if (!benchmarkData) runBenchmark();
                    }}
                    className={`w-full text-left px-3 py-2 rounded-lg transition flex items-center gap-2.5 cursor-pointer ${
                        activeTab === "benchmark"
                            ? "bg-[#D4A373] text-[#2E180E] font-black shadow-sm"
                            : "text-[#FFF1E6] hover:bg-[#583823] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-gauge-high w-4 text-center text-rose-300"></i>
                    <span>Benchmark & Analytics</span>
                </button>
            </nav>

            {/* 5. Active Schema Status Indicator */}
            <div className="p-3.5 bg-[#331E12] border-t border-[#633E26] text-xs font-mono">
                <div className="bg-[#442A1A] border border-[#68442B] rounded-xl p-3 flex flex-col gap-2 shadow-inner">
                    <div className="flex items-center justify-between text-[11px]">
                        <span className="text-[#FAEDCD] font-sans font-bold flex items-center gap-1.5 uppercase tracking-wider text-[10px]">
                            <i className="fa-solid fa-circle-dot text-emerald-400 animate-pulse text-[8px]"></i>
                            <span>Active Schema</span>
                        </span>
                        <span className="bg-emerald-500/25 text-emerald-200 px-1.5 py-0.5 rounded text-[10px] font-bold">
                            ONLINE
                        </span>
                    </div>

                    <div className="flex items-center gap-2">
                        <div className="w-7 h-7 rounded-lg bg-[#D4A373]/25 text-[#FAEDCD] flex items-center justify-center font-bold text-xs shrink-0">
                            <i className="fa-solid fa-database"></i>
                        </div>
                        <div className="truncate">
                            <div className="text-white font-black text-sm truncate font-sans">
                                {activeSchema || 'None'}
                            </div>
                            <div className="text-[10px] text-[#E6CCB2] font-mono truncate">
                                data/{activeSchema}/
                            </div>
                        </div>
                    </div>

                    <div className="pt-2 border-t border-[#633E26] flex items-center justify-between text-[10px] text-[#E6CCB2]">
                        <span>{tables.length} table(s) registered</span>
                        <span className="text-[#D4A373]">Port 8080</span>
                    </div>
                </div>
            </div>
        </aside>
    );
}
