import React, { useState } from 'react';
import { useVerticalResize } from '../hooks/useVerticalResize.js';

export default function RecordsTable({
    records,
    recordCount = records.length,
    recordsPage = 0,
    recordsPageSize = 200,
    onRecordsPageChange,
    schema,
    selectedTable,
    safeMode,
    // SQL Console props (merged)
    sqlQuery,
    setSqlQuery,
    sqlResult,
    setSqlResult,
    sqlExecuting,
    sqlHistory,
    setSqlHistory,
    executeSql,
    transactionOpen = false
}) {
    const [showSql, setShowSql] = useState(true);
    const sqlResize = useVerticalResize(160, 90, 550);
    const recordsResize = useVerticalResize(null, 140, 800);

    // Which data to show in results: SQL result data or table records
    const showingSqlData = sqlResult && sqlResult.data && Array.isArray(sqlResult.data) && sqlResult.data.length > 0;

    return (
        <div className="flex flex-col gap-4 db-records-grid">
            {/* SQL Query Bar (collapsible) */}
            <div className="bg-white border border-table-border rounded-xl shadow-sm overflow-hidden db-bento-panel db-records-sql">
                {/* Toggle Header */}
                <button
                    type="button"
                    onClick={() => setShowSql(prev => !prev)}
                    className="w-full px-5 py-3 flex items-center justify-between cursor-pointer hover:bg-[#FAFAF9] transition"
                >
                    <div className="flex items-center gap-2.5">
                        <i className={`fa-solid fa-terminal text-xs ${showSql ? 'table-accent-text' : 'text-[#94A3B8]'}`}></i>
                        <span className="text-xs font-bold text-[#1E293B]">SQL Query</span>
                        <span className="text-[10px] text-[#94A3B8] font-mono">Ctrl+Enter to run</span>
                    </div>
                    <i className={`fa-solid ${showSql ? 'fa-chevron-up' : 'fa-chevron-down'} text-[10px] text-[#94A3B8]`}></i>
                </button>

                {showSql && (
                    <div className="px-5 pb-4 border-t border-table-border">
                        {/* Quick Templates */}
                        <div className="flex flex-wrap items-center gap-1.5 py-3 text-xs font-mono">
                            <span className="text-[#94A3B8] text-[10px] font-sans font-semibold mr-1">Quick:</span>
                            {[
                                ...(selectedTable ? [
                                    { label: 'SELECT *', sql: `SELECT * FROM ${selectedTable};` },
                                    { label: 'DESCRIBE', sql: `DESCRIBE ${selectedTable};` },
                                    { label: 'COUNT', sql: `SELECT COUNT(*) FROM ${selectedTable};` },
                                    ...(schema?.columns?.length > 1 ? [{
                                        label: 'GROUP + COUNT',
                                        sql: `SELECT ${schema.columns.find(c => !c.is_primary_key)?.name}, COUNT(*) FROM ${selectedTable} GROUP BY ${schema.columns.find(c => !c.is_primary_key)?.name};`
                                    }] : []),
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
                                    className="btn-chip px-2 py-1 rounded text-[10px] font-bold transition cursor-pointer"
                                >
                                    {t.label}
                                </button>
                            ))}
                        </div>

                        {/* Editor + Run */}
                        <div className="flex gap-3">
                            <textarea
                                ref={sqlResize.containerRef}
                                value={sqlQuery}
                                onChange={(e) => setSqlQuery(e.target.value)}
                                onKeyDown={(e) => {
                                    if ((e.ctrlKey || e.metaKey) && e.key === 'Enter') {
                                        e.preventDefault();
                                        executeSql();
                                    }
                                }}
                                placeholder="Enter SQL query..."
                                className="flex-1 sql-terminal-editor font-mono text-sm rounded-lg p-3.5 shadow-inner resize-none custom-scrollbar"
                                style={{ height: `${sqlResize.height}px` }}
                            />
                            <div className="flex flex-col gap-2 shrink-0">
                                <button
                                    type="button"
                                    disabled={sqlExecuting || !sqlQuery?.trim()}
                                    onClick={() => executeSql()}
                                    className="btn-primary px-4 py-2 rounded-lg text-xs font-extrabold transition shadow-sm flex items-center gap-2 cursor-pointer disabled:opacity-50"
                                >
                                    {sqlExecuting ? (
                                        <><i className="fa-solid fa-spinner fa-spin"></i> Run</>
                                    ) : (
                                        <><i className="fa-solid fa-play"></i> Run</>
                                    )}
                                </button>
                                <button
                                    type="button"
                                    disabled={sqlExecuting || !sqlQuery?.trim()}
                                    onClick={() => executeSql(`EXPLAIN ${sqlQuery.trim().replace(/;+$/, '')};`)}
                                    className="px-4 py-2 bg-sky-50 hover:bg-sky-100 text-sky-800 border border-sky-200 rounded-lg text-xs font-bold disabled:opacity-50"
                                    title="Show the engine's access plan for this SELECT"
                                ><i className="fa-solid fa-diagram-project mr-1.5"></i>Explain</button>
                                <button
                                    type="button"
                                    onClick={() => { setSqlQuery(""); setSqlResult(null); }}
                                    className="px-4 py-2 bg-stone-100 hover:bg-stone-200 text-[#64748B] text-xs font-bold rounded-lg transition cursor-pointer"
                                >
                                    Clear
                                </button>
                            </div>
                        </div>

                        <div className="mt-3 flex flex-wrap items-center gap-2 rounded-lg border border-table-border bg-[#FAFAF9] px-3 py-2">
                            <span className={`inline-flex items-center gap-1.5 mr-1 text-[11px] font-bold ${transactionOpen ? 'text-amber-700' : 'text-[#64748B]'}`}>
                                <span className={`h-2 w-2 rounded-full ${transactionOpen ? 'bg-amber-500 animate-pulse' : 'bg-slate-300'}`} />
                                {transactionOpen ? 'Transaction open' : 'No active transaction'}
                            </span>
                            <button type="button" disabled={sqlExecuting || transactionOpen} onClick={() => executeSql('BEGIN;')} className="px-2.5 py-1.5 rounded-md border border-table-border bg-white text-[11px] font-bold disabled:opacity-40">Begin</button>
                            <button type="button" disabled={sqlExecuting || !transactionOpen} onClick={() => executeSql('COMMIT;')} className="px-2.5 py-1.5 rounded-md border border-emerald-200 bg-emerald-50 text-emerald-800 text-[11px] font-bold disabled:opacity-40">Commit</button>
                            <button type="button" disabled={sqlExecuting || !transactionOpen} onClick={() => executeSql('ROLLBACK;')} className="px-2.5 py-1.5 rounded-md border border-rose-200 bg-rose-50 text-rose-800 text-[11px] font-bold disabled:opacity-40">Rollback</button>
                            <span className="ml-auto text-[10px] text-[#94A3B8]">Transaction state is tied to this signed-in session.</span>
                        </div>

                        {/* SQL Result Status */}
                        {sqlResult && (
                            <div className={`mt-3 px-4 py-2.5 rounded-lg flex items-center gap-2 text-xs font-semibold ${
                                sqlResult.success
                                    ? 'bg-emerald-50 border border-emerald-200 text-emerald-800'
                                    : 'bg-rose-50 border border-rose-200 text-rose-800'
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
                                <span className="text-[10px] text-[#94A3B8] font-semibold self-center mr-1">History:</span>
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
                                    <span className="text-[10px] text-[#94A3B8] self-center">+{sqlHistory.length - 8} more</span>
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
                        className="h-2 w-full cursor-ns-resize flex items-center justify-center bg-[#FAFAF9] hover:bg-[#F3ECE4] border-t border-table-border transition group"
                    >
                        <div className="w-10 h-0.5 rounded-full bg-[#CBD5E1] group-hover:bg-[#C19A6B] transition" />
                    </div>
                )}
            </div>

            {/* SQL Query Result Table (if SQL returned data) */}
            {showingSqlData && (
                <div className="bg-white border border-table-border rounded-xl shadow-sm overflow-hidden db-bento-panel db-records-result">
                    <div className="px-5 py-3 border-b border-table-border flex items-center justify-between bg-emerald-50/50">
                        <div className="flex items-center gap-2 text-xs font-bold text-emerald-800">
                            <i className="fa-solid fa-terminal"></i>
                            <span>Query Results</span>
                            <span className="font-mono text-[11px] text-[#64748B]">{sqlResult.data.length} row(s)</span>
                        </div>
                        <button
                            onClick={() => setSqlResult(null)}
                            className="text-[11px] text-[#64748B] hover:text-[#1E293B] font-bold cursor-pointer"
                        >
                            <i className="fa-solid fa-xmark mr-1"></i>Dismiss
                        </button>
                    </div>
                    <div className="overflow-x-auto custom-scrollbar">
                        <table className="w-full text-left text-sm border-collapse">
                            <thead className="bg-table-header text-[#64748B] uppercase text-xs tracking-wider border-b border-table-border font-mono">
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
                </div>
            )}

            {sqlResult?.success && Array.isArray(sqlResult.data) && sqlResult.data.some(row => row.plan) && (
                <section className="rounded-xl border border-sky-200 bg-gradient-to-br from-sky-50 to-white p-5 shadow-sm db-bento-panel db-records-plan">
                    <div className="flex items-start justify-between gap-3">
                        <div>
                            <h3 className="text-sm font-extrabold text-slate-800 flex items-center gap-2"><i className="fa-solid fa-diagram-project text-sky-700" /> Query execution plan</h3>
                            <p className="mt-1 text-xs text-slate-500">Access path selected by the database engine.</p>
                        </div>
                        <span className="rounded-full bg-white px-3 py-1 text-[10px] font-bold uppercase tracking-wide text-sky-800 border border-sky-100">Estimated cost model</span>
                    </div>
                    {sqlResult.data.map((step, index) => {
                        const total = Number(step.table_rows) || 0;
                        const estimate = Number(step.estimated_rows) || 0;
                        const ratio = total ? Math.min(100, (estimate / total) * 100) : 0;
                        return <div key={`${step.table}-${index}`} className="mt-4 grid grid-cols-[auto_1fr_auto] items-center gap-3 rounded-lg border border-white bg-white/80 p-4">
                            <div className="flex h-10 w-10 items-center justify-center rounded-lg bg-sky-100 text-sky-800"><i className="fa-solid fa-database" /></div>
                            <div><div className="font-mono text-xs font-bold text-slate-800">{step.plan}</div><div className="mt-1 text-[11px] text-slate-500">Table <b>{step.table}</b> · {estimate.toLocaleString()} estimated / {total.toLocaleString()} rows</div><div className="mt-2 h-1.5 w-full overflow-hidden rounded-full bg-slate-100"><div className="h-full rounded-full bg-sky-500 transition-all" style={{ width: `${ratio}%` }} /></div></div>
                            <span className="rounded-md bg-slate-50 px-2 py-1 font-mono text-[10px] text-slate-500">{step.cost_model}</span>
                        </div>;
                    })}
                </section>
            )}

            {/* Table Records */}
            <div className="bg-white border border-table-border rounded-xl shadow-sm overflow-hidden flex flex-col db-bento-panel db-records-table">
                <div className="px-5 py-3 border-b border-table-border flex items-center justify-between">
                    <div className="flex items-center gap-2">
                        <i className="fa-solid fa-table table-accent-text text-sm"></i>
                        <h3 className="font-extrabold text-sm text-table-text">
                            {selectedTable || 'No table selected'}
                        </h3>
                        <span className="text-[11px] text-[#94A3B8] font-mono">{recordCount === 0 ? 0 : recordsPage * recordsPageSize + 1}–{Math.min((recordsPage + 1) * recordsPageSize, recordCount)} of {recordCount} rows</span>
                    </div>
                    <div className="flex items-center gap-3">
                        {recordCount > recordsPageSize && (
                            <div className="flex items-center gap-1">
                                <button type="button" disabled={recordsPage === 0} onClick={() => onRecordsPageChange?.(recordsPage - 1)} className="px-2 py-1 rounded border border-table-border text-xs font-bold disabled:opacity-40">Previous</button>
                                <span className="px-2 text-[10px] text-[#64748B] font-mono">{recordsPage + 1} / {Math.ceil(recordCount / recordsPageSize)}</span>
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
                        <div className="p-12 text-center text-[#64748B]">
                            <i className="fa-solid fa-folder-open text-3xl mb-3 text-stone-300"></i>
                            <p className="font-semibold text-sm">No records in this table</p>
                            <p className="text-xs text-stone-400 mt-1">Use the Operations tab to insert records or run an INSERT query above.</p>
                        </div>
                    ) : (
                        <table className="w-full text-left text-sm border-collapse">
                            <thead className="bg-table-header text-[#64748B] uppercase text-xs tracking-wider border-b border-table-border font-mono">
                                <tr>
                                    {schema?.columns?.map(col => (
                                        <th key={col.name} className="px-5 py-3 font-bold">
                                            <div className="flex items-center gap-1.5">
                                                <span className="text-table-text">{col.name}</span>
                                                {col.is_primary_key && (
                                                    <span className="text-[10px] table-pk-badge px-1.5 py-0.5 rounded font-extrabold">PK</span>
                                                )}
                                                <span className="text-[10px] text-[#64748B] font-semibold">({col.type})</span>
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
                    className="h-2 w-full cursor-ns-resize flex items-center justify-center bg-[#FAFAF9] hover:bg-[#F3ECE4] border-t border-table-border transition group"
                >
                    <div className="w-10 h-0.5 rounded-full bg-[#CBD5E1] group-hover:bg-[#C19A6B] transition" />
                </div>
            </div>
        </div>
    );
}
