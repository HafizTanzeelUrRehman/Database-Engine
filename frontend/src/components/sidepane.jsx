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
    onQuickQuery
}) {
    // State for expanded tables in the object explorer tree
    const [expandedTables, setExpandedTables] = useState({});
    // State for expanded sections within a table (columns, indexes, foreign_keys)
    const [expandedSections, setExpandedSections] = useState({});
    // Quick search filter for tables / attributes
    const [filterQuery, setFilterQuery] = useState('');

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
        setActiveTab('records');
    };

    const handleAddSchemaClick = () => {
        if (onOpenNewSchemaModal) {
            onOpenNewSchemaModal();
        } else {
            const name = window.prompt("Enter a database name:");
            if (name && onCreateSchema) {
                onCreateSchema(name);
            }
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
        <aside className="w-80 h-screen sticky top-0 sidepane-root flex flex-col shrink-0 min-h-0 border-r border-sidepane-border shadow-xs select-none">
            {/* 1. Brand Header */}
            <div className="p-4 border-b sidepane-header flex items-center justify-between">
                <div className="flex items-center gap-3">
                    <div className="w-9 h-9 rounded-xl btn-primary flex items-center justify-center text-base font-black shadow-md shadow-black/10">
                        <i className="fa-solid fa-database"></i>
                    </div>
                    <div>
                        <h1 className="font-extrabold text-sm tracking-tight leading-tight flex items-center gap-1.5">
                            <span>Database Studio</span>
                        </h1>
                    </div>
                </div>
            </div>

            {/* 2. MySQL-style Database / Schema Switcher */}
            <div className="p-3.5 border-b sidepane-section">
                <div className="flex items-center justify-between mb-2">
                    <label className="text-[10px] uppercase tracking-wider font-extrabold flex items-center gap-1.5 opacity-90">
                        <i className="fa-solid fa-server text-[10px]"></i>
                        <span>Databases</span>
                    </label>
                    <div className="flex items-center">
                        <button
                            type="button"
                            onClick={handleAddSchemaClick}
                            title="Create a database"
                            className="btn-primary px-2.5 py-1 rounded text-[11px] font-extrabold transition shadow-xs flex items-center gap-1 cursor-pointer border border-sidepane-border"
                        >
                            <i className="fa-solid fa-plus text-[10px]"></i>
                            <span>New Database</span>
                        </button>
                    </div>
                </div>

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
                                        {sName}
                                    </option>
                                );
                            })}
                        </select>
                        <i className="fa-solid fa-layer-group absolute left-2.5 top-2.5 text-xs pointer-events-none opacity-80"></i>
                        <i className="fa-solid fa-chevron-down absolute right-2.5 top-3 text-[10px] pointer-events-none opacity-80"></i>
                    </div>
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
                                                                    <span className={col.is_primary_key ? "text-[#8F4936] font-black truncate" : "font-medium truncate"}>
                                                                        {col.name}
                                                                    </span>
                                                                </div>

                                                                <div className="flex items-center gap-1 text-[10px] shrink-0 font-mono">
                                                                    {col.is_primary_key && (
                                                                        <span className="bg-amber-100 text-amber-800 border border-amber-300 px-1 rounded text-[9px] font-bold">PK</span>
                                                                    )}
                                                                    <span className={`px-1 rounded text-[9px] font-bold ${
                                                                        col.type === 'INT' ? 'bg-[#F7ECE7] text-[#784332] border border-[#E7CFC3]' :
                                                                        col.type === 'DOUBLE' ? 'bg-[#F1EAF1] text-[#674F68] border border-[#DFD0DF]' :
                                                                        col.type === 'BOOL' ? 'bg-[#F3EEE5] text-[#7B623D] border border-[#E7D9C1]' : 'bg-[#F3F0ED] text-[#6E625B] border border-[#E4DCD6]'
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
                                                                <div className="flex items-center gap-1.5 truncate text-[#8F4936] font-semibold">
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

            {/* 4. Active Schema Status Indicator */}
            <div className="p-3.5 sidepane-header border-t border-sidepane-border text-xs font-mono">
                <div className="sidepane-status-card rounded-xl p-3 flex flex-col gap-2 shadow-xs">
                    <div className="flex items-center justify-between text-[11px]">
                        <span className="font-sans font-bold flex items-center gap-1.5 uppercase tracking-wider text-[10px]">
                            <i className="fa-solid fa-circle-dot text-[#A85D46] text-[8px]"></i>
                            <span>Current Database</span>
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
                        </div>
                    </div>

                    <div className="pt-2 border-t border-sidepane-status-border flex items-center justify-between text-[10px] text-slate-600">
                        <span>{tables.length} table{tables.length === 1 ? '' : 's'}</span>
                    </div>
                </div>
            </div>
        </aside>
    );
}
