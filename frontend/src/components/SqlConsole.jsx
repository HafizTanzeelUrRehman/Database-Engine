import React from 'react';

export default function SqlConsole({
    selectedTable,
    sqlQuery,
    setSqlQuery,
    sqlResult,
    setSqlResult,
    sqlExecuting,
    sqlHistory,
    setSqlHistory,
    executeSql
}) {
    return (
        <div className="flex flex-col gap-6">
            {/* SQL Editor Card */}
            <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm flex flex-col gap-4">
                <div className="flex flex-wrap items-center justify-between gap-3 border-b border-[#E2E8F0] pb-4">
                    <div className="flex items-center gap-3">
                        <div className="w-10 h-10 rounded-lg bg-[#F8EFE6] text-[#8F5325] border border-[#E2C8B0] flex items-center justify-center font-bold text-lg shadow-2xs">
                            <i className="fa-solid fa-terminal"></i>
                        </div>
                        <div>
                            <h3 className="font-extrabold text-base text-[#1E293B]">Interactive SQL Console</h3>
                            <p className="text-xs text-[#64748B]">Execute custom DDL & DML statements directly on the C++ database engine</p>
                        </div>
                    </div>

                    {/* Quick Templates Buttons */}
                    <div className="flex flex-wrap items-center gap-1.5 text-xs font-mono">
                        <span className="text-[#64748B] text-[11px] font-sans font-semibold mr-1">Templates:</span>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`SHOW DATABASES;`)}
                            className="bg-[#F8EFE6] hover:bg-[#F2DFC9] text-[#6E472A] px-2.5 py-1 rounded font-bold text-[11px] transition border border-[#E2C8B0] cursor-pointer"
                        >
                            SHOW DATABASES
                        </button>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`USE university;`)}
                            className="bg-[#F8EFE6] hover:bg-[#F2DFC9] text-[#6E472A] px-2.5 py-1 rounded font-bold text-[11px] transition border border-[#E2C8B0] cursor-pointer"
                        >
                            USE schema
                        </button>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`SHOW TABLES;`)}
                            className="bg-stone-100 hover:bg-stone-200 text-[#1E293B] px-2.5 py-1 rounded font-semibold text-[11px] transition border border-[#E2E8F0] cursor-pointer"
                        >
                            SHOW TABLES
                        </button>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`SELECT * FROM ${selectedTable || 'students'};`)}
                            className="bg-stone-100 hover:bg-stone-200 text-[#1E293B] px-2.5 py-1 rounded font-semibold text-[11px] transition border border-[#E2E8F0] cursor-pointer"
                        >
                            SELECT *
                        </button>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`SELECT * FROM ${selectedTable || 'students'} WHERE id = 10;`)}
                            className="bg-stone-100 hover:bg-stone-200 text-[#1E293B] px-2.5 py-1 rounded font-semibold text-[11px] transition border border-[#E2E8F0] cursor-pointer"
                        >
                            WHERE
                        </button>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`SELECT * FROM ${selectedTable || 'students'} ORDER BY id DESC LIMIT 5;`)}
                            className="bg-stone-100 hover:bg-stone-200 text-[#1E293B] px-2.5 py-1 rounded font-semibold text-[11px] transition border border-[#E2E8F0] cursor-pointer"
                        >
                            ORDER BY
                        </button>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`SELECT COUNT(*) FROM ${selectedTable || 'students'};`)}
                            className="bg-stone-100 hover:bg-stone-200 text-[#1E293B] px-2.5 py-1 rounded font-semibold text-[11px] transition border border-[#E2E8F0] cursor-pointer"
                        >
                            COUNT(*)
                        </button>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`DESCRIBE ${selectedTable || 'students'};`)}
                            className="bg-stone-100 hover:bg-stone-200 text-[#1E293B] px-2.5 py-1 rounded font-semibold text-[11px] transition border border-[#E2E8F0] cursor-pointer"
                        >
                            DESCRIBE
                        </button>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`CREATE TABLE courses (id INT PRIMARY KEY, title STRING, credits INT, active BOOL);`)}
                            className="bg-stone-100 hover:bg-stone-200 text-[#1E293B] px-2.5 py-1 rounded font-semibold text-[11px] transition border border-[#E2E8F0] cursor-pointer"
                        >
                            CREATE TABLE
                        </button>
                        <button 
                            type="button" 
                            onClick={() => setSqlQuery(`CREATE DATABASE store;`)}
                            className="bg-[#F8EFE6] hover:bg-[#F2DFC9] text-[#6E472A] px-2.5 py-1 rounded font-bold text-[11px] transition border border-[#E2C8B0] cursor-pointer"
                        >
                            CREATE DATABASE
                        </button>
                    </div>
                </div>

                {/* Query Input Area: Lighter Warm Coffee Brown Terminal */}
                <div className="relative">
                    <textarea
                        rows={4}
                        value={sqlQuery}
                        onChange={(e) => setSqlQuery(e.target.value)}
                        onKeyDown={(e) => {
                            if ((e.ctrlKey || e.metaKey) && e.key === 'Enter') {
                                e.preventDefault();
                                executeSql();
                            }
                        }}
                        placeholder="Enter SQL Query (e.g. SELECT * FROM students WHERE gpa > 3.7;)"
                        className="w-full bg-[#382215] text-emerald-300 font-mono text-sm rounded-xl p-4 border border-[#68442B] outline-none focus:border-[#D4A373] shadow-inner resize-y custom-scrollbar"
                        style={{ minHeight: "120px" }}
                    />
                    <div className="absolute right-3 bottom-3 text-[10px] font-mono text-[#E6CCB2] pointer-events-none">
                        Press <span className="bg-[#482E1D] text-[#FFF1E6] px-1.5 py-0.5 rounded font-bold border border-[#633E26]">Ctrl+Enter</span> to run
                    </div>
                </div>

                {/* Actions Bar */}
                <div className="flex flex-wrap items-center justify-between gap-3">
                    <div className="text-xs text-[#64748B] flex items-center gap-2">
                        <i className="fa-solid fa-circle-info text-[#8F5325]"></i>
                        <span>Supported: <code>CREATE DATABASE</code>, <code>USE</code>, <code>CREATE TABLE</code>, <code>DROP TABLE</code>, <code>INSERT INTO</code>, <code>SELECT</code>, <code>UPDATE</code>, <code>DELETE</code>, <code>SHOW TABLES</code>, <code>DESCRIBE</code></span>
                    </div>

                    <div className="flex items-center gap-2.5">
                        <button
                            type="button"
                            onClick={() => { setSqlQuery(""); setSqlResult(null); }}
                            className="px-3.5 py-2 bg-stone-100 hover:bg-stone-200 text-[#64748B] text-xs font-bold rounded-lg transition cursor-pointer"
                        >
                            Clear
                        </button>
                        <button
                            type="button"
                            disabled={sqlExecuting || !sqlQuery.trim()}
                            onClick={() => executeSql()}
                            className={`px-5 py-2 bg-[#D4A373] hover:bg-[#C59260] text-[#2E180E] text-xs font-extrabold rounded-lg transition shadow-sm flex items-center gap-2 cursor-pointer ${
                                sqlExecuting ? "opacity-50 cursor-not-allowed" : ""
                            }`}
                        >
                            {sqlExecuting ? (
                                <>
                                    <i className="fa-solid fa-spinner fa-spin"></i>
                                    <span>Executing...</span>
                                </>
                            ) : (
                                <>
                                    <i className="fa-solid fa-play"></i>
                                    <span>Execute Query</span>
                                </>
                            )}
                        </button>
                    </div>
                </div>
            </div>

            {/* Query Result Card */}
            {sqlResult && (
                <div className="bg-white border border-[#E2E8F0] rounded-xl shadow-sm overflow-hidden flex flex-col">
                    <div className={`px-6 py-3.5 border-b flex items-center justify-between ${
                        sqlResult.success ? "bg-emerald-50/70 border-emerald-200" : "bg-rose-50/70 border-rose-200"
                    }`}>
                        <div className="flex items-center gap-2.5">
                            <i className={`fa-solid ${sqlResult.success ? "fa-circle-check text-emerald-600" : "fa-circle-xmark text-rose-600"} text-base`}></i>
                            <span className={`text-xs font-extrabold ${sqlResult.success ? "text-emerald-900" : "text-rose-900"}`}>
                                {sqlResult.success ? "Query Executed Successfully" : "SQL Execution Error"}
                            </span>
                            <span className="text-xs text-[#64748B] font-mono">
                                — {sqlResult.message}
                            </span>
                        </div>
                        {sqlResult.rows_affected !== undefined && (
                            <span className={`text-[11px] font-mono font-bold px-2.5 py-1 rounded-full ${
                                sqlResult.success ? "bg-emerald-100 text-emerald-800" : "bg-rose-100 text-rose-800"
                            }`}>
                                {sqlResult.rows_affected} row(s) affected
                            </span>
                        )}
                    </div>

                    {/* Data Table View */}
                    {sqlResult.data && Array.isArray(sqlResult.data) && sqlResult.data.length > 0 && (
                        <div className="overflow-x-auto custom-scrollbar">
                            <table className="w-full text-left text-sm border-collapse">
                                <thead className="bg-[#F8FAFC] text-[#64748B] uppercase text-xs tracking-wider border-b border-[#E2E8F0] font-mono">
                                    <tr>
                                        {Object.keys(sqlResult.data[0]).map(colKey => (
                                            <th key={colKey} className="px-6 py-3 font-bold text-[#1E293B]">
                                                {colKey}
                                            </th>
                                        ))}
                                    </tr>
                                </thead>
                                <tbody className="divide-y divide-[#E2E8F0] font-mono text-xs">
                                    {sqlResult.data.map((row, rIdx) => (
                                        <tr key={rIdx} className="hover:bg-[#F8EFE6]/40 transition">
                                            {Object.keys(sqlResult.data[0]).map(colKey => (
                                                <td key={colKey} className="px-6 py-3 text-[#1E293B]">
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
                    )}
                </div>
            )}

            {/* Query History */}
            {sqlHistory.length > 0 && (
                <div className="bg-white border border-[#E2E8F0] rounded-xl p-4 shadow-sm flex flex-col gap-2">
                    <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-2">
                        <span className="text-xs font-bold uppercase tracking-wider text-[#1E293B] flex items-center gap-2">
                            <i className="fa-solid fa-clock-rotate-left text-[#8F5325]"></i> Query History
                        </span>
                        <button 
                            onClick={() => setSqlHistory([])}
                            className="text-[11px] text-[#64748B] hover:text-[#1E293B] font-bold cursor-pointer"
                        >
                            Clear History
                        </button>
                    </div>
                    <div className="flex flex-wrap gap-2 pt-1 font-mono text-xs">
                        {sqlHistory.map((hQuery, hIdx) => (
                            <button
                                key={hIdx}
                                onClick={() => {
                                    setSqlQuery(hQuery);
                                    executeSql(hQuery);
                                }}
                                className="bg-[#F8EFE6]/60 hover:bg-[#F8EFE6] border border-[#E2C8B0] text-[#1E293B] px-3 py-1.5 rounded-lg text-left text-xs transition truncate max-w-md flex items-center gap-2 cursor-pointer"
                            >
                                <i className="fa-solid fa-chevron-right text-[10px] text-[#8F5325]"></i>
                                <span className="truncate">{hQuery}</span>
                            </button>
                        ))}
                    </div>
                </div>
            )}
        </div>
    );
}
