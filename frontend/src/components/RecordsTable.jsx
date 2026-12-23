import React, { useState } from 'react';
import { useVerticalResize } from '../hooks/useVerticalResize.js';
import SqlEditor from './SqlEditor.jsx';

export default function RecordsTable({
    records,
    recordCount = records.length,
    recordsPage = 0,
    recordsPageSize = 50,
    onRecordsPageChange,
    schema,
    selectedTable,
    safeMode,
    editorTheme,
    toggleEditorTheme,
    // SQL Console props (merged)
    sqlQuery,
    setSqlQuery,
    sqlResult,
    setSqlResult,
    sqlExecuting,
    sqlHistory,
    setSqlHistory,
    loadResultPage,
    executeSql
}) {
    const [showSql, setShowSql] = useState(true);
    const resultOffset = sqlResult?.offset || 0;
    const sqlResize = useVerticalResize(160, 90, 550);
    const recordsResize = useVerticalResize(null, 140, 800);

    // Which data to show in results: SQL result data or table records
    const showingSqlData = sqlResult && sqlResult.data && Array.isArray(sqlResult.data) && sqlResult.data.length > 0;

    return (
        <div className="flex flex-col gap-4">
            {/* SQL Query Bar (collapsible) */}
            <div className="bg-white border border-table-border rounded-xl shadow-sm overflow-hidden">
                {/* Toggle Header */}
                <button
                    type="button"
                    onClick={() => setShowSql(prev => !prev)}
                    className="w-full px-5 py-3 flex items-center justify-between cursor-pointer hover:bg-[color:var(--studio-surface,#FCFAFB)] transition"
                >
                    <div className="flex items-center gap-2.5">
                        <i className={`fa-solid fa-terminal text-xs ${showSql ? 'table-accent-text' : 'text-[color:var(--studio-muted,#746570)]'}`}></i>
                        <span className="text-sm font-bold text-table-text">SQL editor</span>
                        <span className="text-[11px] text-secondary font-mono">Ctrl+Enter</span>
                    </div>
                    <i className={`fa-solid ${showSql ? 'fa-chevron-up' : 'fa-chevron-down'} text-[10px] text-[color:var(--studio-muted,#746570)]`}></i>
                </button>

                {showSql && (
                    <div className="px-5 pb-4 border-t border-table-border">
                        {/* Quick Templates */}
                        <div className="flex flex-wrap items-center gap-1.5 py-3 text-xs font-mono">
                            <span className="text-secondary text-xs font-sans font-semibold mr-1">Templates</span>
                            {[
                                ...(selectedTable ? [
                                    { label: 'SELECT *', sql: `SELECT * FROM ${selectedTable};` },
                                    { label: 'DESCRIBE', sql: `DESCRIBE ${selectedTable};` },
                                    { label: 'COUNT', sql: `SELECT COUNT(*) FROM ${selectedTable};` },
                                    ...(schema?.columns?.some(c => c.is_primary_key) ? [{
                                        label: 'ORDER BY PRIMARY KEY',
                                        sql: `SELECT * FROM ${selectedTable} ORDER BY ${schema.columns.find(c => c.is_primary_key).name};`
                                    }] : [])
                                ] : []),
                                { label: 'SHOW TABLES', sql: 'SHOW TABLES;' }
                            ].map(t => (
                                <button
                                    key={t.label}
                                    type="button"
                                    onClick={() => setSqlQuery(t.sql)}
                                    className="quick-chip px-2.5 py-1 rounded-md text-[11px] font-bold transition cursor-pointer"
                                >
                                    {t.label}
                                </button>
                            ))}
                        </div>

                        {/* Editor + Run */}
                        <div className="flex gap-3">
                            <SqlEditor
                                ref={sqlResize.containerRef}
                                theme={editorTheme}
                                value={sqlQuery}
                                onChange={(e) => setSqlQuery(e.target.value)}
                                onKeyDown={(e) => {
                                    if ((e.ctrlKey || e.metaKey) && e.key === 'Enter') {
                                        e.preventDefault();
                                        executeSql();
                                    }
                                }}
                                placeholder="Enter SQL query..."
                                style={{ height: `${sqlResize.height}px` }}
                            />
                            <div className="flex flex-col gap-2 shrink-0">
                                <button
                                    type="button"
                                    disabled={sqlExecuting || !sqlQuery?.trim()}
                                    onClick={() => executeSql()}
                                    className="btn-primary px-4 py-2 rounded-lg text-xs font-extrabold transition shadow-sm flex items-center gap-2 cursor-pointer"
                                >
                                    {sqlExecuting ? (
                                        <><i className="fa-solid fa-spinner fa-spin"></i> Run</>
                                    ) : (
                                        <><i className="fa-solid fa-play"></i> Run</>
                                    )}
                                </button>
                                <button
                                    type="button"
                                    onClick={() => { setSqlQuery(""); setSqlResult(null); }}
                                    className="px-4 py-2 bg-stone-100 hover:bg-stone-200 text-[color:var(--studio-muted,#70616C)] text-xs font-bold rounded-lg transition cursor-pointer"
                                >
                                    Clear
                                </button>
                                <button
                                    type="button"
                                    onClick={toggleEditorTheme}
                                    className="quick-chip px-3 py-2 rounded-lg text-xs font-bold flex items-center justify-center gap-2 transition cursor-pointer"
                                    aria-label={`Switch SQL editor to ${editorTheme === 'dark' ? 'light' : 'dark'} mode`}
                                >
                                    <i aria-hidden="true" className={`fa-solid ${editorTheme === 'dark' ? 'fa-sun' : 'fa-moon'}`} />
                                    {editorTheme === 'dark' ? 'Light mode' : 'Dark mode'}
                                </button>
                            </div>
                        </div>

                        {/* SQL Result Status */}
                        {sqlResult && !showingSqlData && (
                            <div className={`mt-3 px-4 py-2.5 rounded-lg flex items-center gap-2 text-xs font-semibold ${
                                sqlResult.success
                                    ? 'semantic-success'
                                    : 'semantic-error'
                            }`}>
                                <i className={`fa-solid ${sqlResult.success ? 'fa-circle-check' : 'fa-circle-xmark'}`}></i>
                                <span>{sqlResult.message}</span>
                                {sqlResult.rows_affected !== undefined && (
                                    <span className="font-mono text-[11px] ml-auto">{sqlResult.rows_affected} row(s)</span>
                                )}
                            </div>
                        )}

                        {/* Query History */}
                        {sqlHistory && sqlHistory.length > 0 && (
                            <div className="mt-3 flex flex-wrap gap-1.5">
                                <span className="text-[10px] text-secondary font-semibold self-center mr-1">History:</span>
                                {sqlHistory.slice(0, 8).map((h, i) => (
                                    <button
                                        key={i}
                                        onClick={() => { setSqlQuery(h); executeSql(h); }}
                                        className="btn-chip px-2 py-1 rounded text-[10px] font-mono truncate max-w-[200px] cursor-pointer"
                                        title={h}
                                    >
                                        {h}
                                    </button>
                                ))}
                                {sqlHistory.length > 8 && (
                                    <span className="text-[10px] text-[color:var(--studio-muted,#746570)] self-center">+{sqlHistory.length - 8} more</span>
                                )}
                            </div>
                        )}
                    </div>
                )}

                {showSql && (
                    <div
                        onMouseDown={sqlResize.onMouseDown}
                        onDoubleClick={() => sqlResize.setHeight(160)}
                        title="Drag to resize query panel (double-click to reset)"
                        className="h-2 w-full cursor-ns-resize flex items-center justify-center bg-[color:var(--studio-surface,#FCFAFB)] hover:bg-[color:var(--tint,#F6EAF2)] border-t border-table-border transition group"
                    >
                        <div className="w-10 h-0.5 rounded-full bg-[color:var(--line,#D9CAD4)] group-hover:bg-[color:var(--accent,#843E70)] transition" />
                    </div>
                )}
            </div>

            {/* SQL Query Result Table (if SQL returned data) */}
            {showingSqlData && (
                <div className="bg-white border border-table-border rounded-xl shadow-sm overflow-hidden">
                    <div className="px-5 py-3 border-b border-table-border flex items-center justify-between bg-emerald-50/50">
                        <div className="flex items-center gap-2 text-xs font-bold text-emerald-800">
                            <i className="fa-solid fa-terminal"></i>
                            <span>Query Results</span>
                            <span className="font-mono text-[11px] text-[color:var(--studio-muted,#70616C)]">{resultOffset + 1}-{resultOffset + sqlResult.data.length}</span>
                        </div>
                        <button
                            onClick={() => setSqlResult(null)}
                            className="text-[11px] text-[color:var(--studio-muted,#70616C)] hover:text-[color:var(--ink,#31252E)] font-bold cursor-pointer"
                        >
                            <i className="fa-solid fa-xmark mr-1"></i>Dismiss
                        </button>
                    </div>
                    <div key={resultOffset} className="overflow-auto max-h-[60vh] custom-scrollbar">
                        <table className="w-full text-left text-sm border-collapse">
                            <thead className="bg-table-header text-[color:var(--studio-muted,#70616C)] uppercase text-xs tracking-wider border-b border-table-border font-mono">
                                <tr>
                                    {Object.keys(sqlResult.data[0]).map(colKey => (
                                        <th key={colKey} className="px-5 py-3 font-bold text-table-text">{colKey}</th>
                                    ))}
                                </tr>
                            </thead>
                            <tbody className="divide-y divide-table-border font-mono text-xs">
                                {sqlResult.data.map((row, rIdx) => (
                                    <tr key={rIdx} className="table-row-hover transition">
                                        {Object.keys(sqlResult.data[0]).map(colKey => (
                                            <td key={colKey} className="px-5 py-3 text-table-text">
                                                {typeof row[colKey] === 'boolean' ? (
                                                    <span className={`px-2 py-0.5 rounded text-[10px] font-black ${
                                                        row[colKey] ? "bg-emerald-100 text-emerald-700" : "bg-rose-100 text-rose-700"
                                                    }`}>
                                                        {row[colKey] ? "TRUE" : "FALSE"}
                                                    </span>
                                                ) : typeof row[colKey] === 'object' && row[colKey] !== null ? (
                                                    JSON.stringify(row[colKey])
                                                ) : (
                                                    String(row[colKey])
                                                )}
                                            </td>
                                        ))}
                                    </tr>
                                ))}
                            </tbody>
                        </table>
                    </div>
                    {sqlResult.pageError && <p role="alert" className="semantic-error p-3 text-xs">{sqlResult.pageError}</p>}
                    {(resultOffset > 0 || sqlResult.result_truncated) && (
                        <div className="flex items-center justify-center gap-3 border-t border-table-border p-3 text-xs font-bold">
                            {resultOffset > 0 && <button disabled={sqlExecuting} onClick={() => loadResultPage(Math.max(0, resultOffset - 200))}
                                className="quick-chip rounded-lg px-4 py-2">Previous 200</button>}
                            {sqlResult.result_truncated && <button disabled={sqlExecuting} onClick={() => loadResultPage(resultOffset + sqlResult.data.length)}
                                className="btn-primary px-4 py-2">{sqlExecuting ? 'Loading...' : 'Load more'}</button>}
                        </div>
                    )}
                </div>
            )}

            {/* Table Records */}
            <div className="bg-white border border-table-border rounded-xl shadow-sm overflow-hidden flex flex-col">
                <div className="px-5 py-3 border-b border-table-border flex items-center justify-between">
                    <div className="flex items-center gap-2">
                        <i className="fa-solid fa-table table-accent-text text-sm"></i>
                        <h3 className="font-extrabold text-sm text-table-text">
                            {selectedTable || 'No table selected'}
                        </h3>
                        <span className="text-[11px] text-secondary font-mono">{recordCount === 0 ? 0 : recordsPage * recordsPageSize + 1}–{Math.min((recordsPage + 1) * recordsPageSize, recordCount)} of {recordCount} rows</span>
                    </div>
                    <div className="flex items-center gap-3">
                        {recordCount > recordsPageSize && (
                            <div className="flex items-center gap-1">
                                <button type="button" disabled={recordsPage === 0} onClick={() => onRecordsPageChange?.(recordsPage - 1)} className="px-2 py-1 rounded border border-table-border text-xs font-bold disabled:opacity-40">Previous</button>
                                <span className="px-2 text-[10px] text-[color:var(--studio-muted,#70616C)] font-mono">{recordsPage + 1} / {Math.ceil(recordCount / recordsPageSize)}</span>
                                <button type="button" disabled={(recordsPage + 1) * recordsPageSize >= recordCount} onClick={() => onRecordsPageChange?.(recordsPage + 1)} className="px-2 py-1 rounded border border-table-border text-xs font-bold disabled:opacity-40">Next</button>
                            </div>
                        )}
                        {safeMode && (
                        <span className="text-[10px] font-bold text-emerald-700 bg-emerald-50 border border-emerald-200 px-2 py-0.5 rounded flex items-center gap-1">
                            <i className="fa-solid fa-shield-halved text-[9px]"></i> Safe Mode
                        </span>
                        )}
                    </div>
                </div>

                <div
                    ref={recordsResize.containerRef}
                    style={recordsResize.height ? { height: `${recordsResize.height}px` } : undefined}
                    className="overflow-x-auto overflow-y-auto custom-scrollbar"
                >
                    {records.length === 0 ? (
                        <div className="p-12 text-center text-[color:var(--studio-muted,#70616C)]">
                            <i className="fa-solid fa-folder-open text-3xl mb-3 text-stone-300"></i>
                            <p className="font-semibold text-sm">No records in this table</p>
                            <p className="text-xs text-stone-500 mt-1">Add records with an INSERT query above.</p>
                        </div>
                    ) : (
                        <table className="w-full text-left text-sm border-collapse">
                            <thead className="bg-table-header text-[color:var(--studio-muted,#70616C)] uppercase text-xs tracking-wider border-b border-table-border font-mono">
                                <tr>
                                    {schema?.columns?.map(col => (
                                        <th key={col.name} className="px-5 py-3 font-bold">
                                            <div className="flex items-center gap-1.5">
                                                <span className="text-table-text">{col.name}</span>
                                                {col.is_primary_key && (
                                                    <span className="text-[10px] table-pk-badge px-1.5 py-0.5 rounded font-extrabold">PK</span>
                                                )}
                                                <span className="text-[10px] text-secondary font-semibold">({col.type})</span>
                                            </div>
                                        </th>
                                    ))}
                                </tr>
                            </thead>
                            <tbody className="divide-y divide-table-border font-mono text-xs">
                                {records.map((r, rIdx) => {
                                    return (
                                        <tr key={rIdx} className="table-row-hover transition">
                                            {schema?.columns?.map(col => (
                                                 <td key={col.name} className="px-5 py-3 text-table-text">
                                                    {r[col.name] !== undefined && r[col.name] !== null ? (
                                                        col.is_primary_key ? (
                                                            <span className="font-bold table-accent-text">{String(r[col.name])}</span>
                                                        ) : (
                                                            String(r[col.name])
                                                        )
                                                    ) : (
                                                        <span className="text-stone-400 italic">NULL</span>
                                                    )}
                                                </td>
                                            ))}
                                        </tr>
                                    );
                                })}
                            </tbody>
                        </table>
                    )}
                </div>

                {/* VS Code-style bottom drag handle for Records panel */}
                <div
                    onMouseDown={recordsResize.onMouseDown}
                    onDoubleClick={() => recordsResize.setHeight(null)}
                    title="Drag to resize records panel (double-click to reset)"
                    className="h-2 w-full cursor-ns-resize flex items-center justify-center bg-[color:var(--studio-surface,#FCFAFB)] hover:bg-[color:var(--tint,#F6EAF2)] border-t border-table-border transition group"
                >
                    <div className="w-10 h-0.5 rounded-full bg-[color:var(--line,#D9CAD4)] group-hover:bg-[color:var(--accent,#843E70)] transition" />
                </div>
            </div>
        </div>
    );
}
