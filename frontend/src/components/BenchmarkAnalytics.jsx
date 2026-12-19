import React from 'react';

export default function BenchmarkAnalytics({
    queryPerformance,
    benchmarkData,
    benchmarkLoading,
    benchmarkMessage,
    runBenchmark,
    selectedTable
}) {
    return (
        <div className="flex flex-col gap-6">
            {queryPerformance && (
                <section className="bg-white border border-table-border rounded-xl p-6 shadow-sm">
                    <h3 className="font-extrabold text-base text-table-text flex items-center gap-2">
                        <i className="fa-solid fa-chart-line table-accent-text" /> Last accepted query
                    </h3>
                    <p className="mt-2 text-xs text-[#64748B]">Recorded during execution. Viewing these statistics does not run the query again.</p>
                    <pre className="mt-4 rounded-lg bg-[#F8FAFC] border border-table-border p-3 text-xs text-table-text whitespace-pre-wrap break-words">{queryPerformance.query}</pre>
                    <div className="mt-4 grid grid-cols-2 md:grid-cols-4 gap-3">
                        {[
                            ['Table', queryPerformance.table],
                            ['Access method', queryPerformance.method],
                            ...(queryPerformance.index ? [['Index', queryPerformance.index]] : []),
                            ['Engine time', `${(queryPerformance.elapsed / 1000).toFixed(3)} ms`],
                            ['Rows examined', queryPerformance.scanned],
                            ['Rows matched', queryPerformance.returned]
                        ].map(([label, value]) => (
                            <div key={label} className="rounded-lg border border-table-border bg-[#F8FAFC] p-3">
                                <div className="text-xs text-[#64748B]">{label}</div>
                                <div className="mt-1 font-mono font-bold text-table-text break-words">{value ?? '—'}</div>
                            </div>
                        ))}
                    </div>
                </section>
            )}
            {/* Header Controls */}
            <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm flex flex-col md:flex-row md:items-center justify-between gap-4">
                <div>
                    <h3 className="font-extrabold text-base text-[#1E293B] flex items-center gap-2">
                        <i className="fa-solid fa-chart-line text-[#8F4936]"></i>
                        Query performance
                    </h3>
                    <p className="text-xs text-[#64748B] mt-1">
                        Run a separate benchmark to compare indexed lookups with full table scans for the selected table.
                    </p>
                </div>

                <div className="flex items-center gap-2.5 flex-wrap">
                    <button 
                        onClick={runBenchmark}
                        disabled={!selectedTable || benchmarkLoading}
                        className="px-4 py-2 btn-primary text-xs font-extrabold rounded-lg transition shadow-sm flex items-center gap-1.5 uppercase tracking-wide disabled:opacity-50 cursor-pointer"
                    >
                        <i className={`fa-solid ${benchmarkLoading ? 'fa-spinner fa-spin' : 'fa-play'}`}></i>
                        Run Benchmark
                    </button>
                </div>
            </div>

            {!selectedTable && (
                <div className="bg-white border border-table-border rounded-xl p-8 text-center text-sm text-[#64748B]">
                    Select a table to view its benchmark.
                </div>
            )}

            {selectedTable && !benchmarkData && (
                <div className="bg-white border border-table-border rounded-xl p-8 text-center text-sm text-[#64748B]">
                    {benchmarkMessage || "Run the benchmark to measure the selected table’s current records."}
                </div>
            )}

            {benchmarkData && (
                <>
                    {/* Speedup Hero Banner */}
                    <div className="bg-white border-2 border-table-border rounded-xl p-6 shadow-sm flex flex-col md:flex-row items-center justify-between gap-6">
                        <div className="flex items-center gap-5">
                            <div className="w-16 h-16 rounded-2xl btn-chip flex items-center justify-center text-3xl font-black shadow-sm">
                                <i className="fa-solid fa-bolt-lightning table-accent-text"></i>
                            </div>
                            <div>
                                <div className="text-xs uppercase tracking-widest font-mono font-bold table-accent-text">Measured speedup</div>
                                <div className="text-3xl md:text-4xl font-black font-mono text-table-text mt-1">
                                    {benchmarkData.speedup_factor}x <span className="table-accent-text">FASTER</span>
                                </div>
                                <div className="text-xs text-[#64748B] mt-1">
                                    Indexed lookup compared with a full scan across {benchmarkData.record_count} records.
                                </div>
                            </div>
                        </div>

                        <div className="flex items-center gap-4 bg-[#F8FAFC] border border-table-border rounded-xl p-4 font-mono text-xs">
                            <div className="text-center px-3 border-r border-table-border">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Table</div>
                                <div className="text-table-text font-bold">{benchmarkData.table}</div>
                            </div>
                            <div className="text-center px-3 border-r border-table-border">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Records</div>
                                <div className="table-accent-text font-bold">{benchmarkData.record_count}</div>
                            </div>
                            <div className="text-center px-3">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Samples</div>
                                <div className="text-table-text font-bold">{benchmarkData.sample_queries} lookups</div>
                            </div>
                        </div>
                    </div>

                    {/* Side by Side Comparison Cards */}
                    <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
                        {/* Left Card: B+ Tree */}
                        <div className="bg-white border-2 border-table-border rounded-xl p-6 shadow-sm flex flex-col justify-between">
                            <div>
                                <div className="flex items-center justify-between border-b border-table-border pb-3 mb-4">
                                    <div className="flex items-center gap-2.5">
                                        <div className="w-9 h-9 rounded-lg btn-chip flex items-center justify-center font-bold">
                                            <i className="fa-solid fa-sitemap table-accent-text"></i>
                                        </div>
                                        <div>
                                            <h4 className="font-extrabold text-sm text-table-text">B+ Tree Index Lookup</h4>
                                            <span className="text-[11px] font-mono table-accent-text font-semibold">Indexed lookup</span>
                                        </div>
                                    </div>
                                    <span className="text-[10px] table-pk-badge px-2 py-0.5 rounded font-black font-mono">INDEXED</span>
                                </div>

                                <div className="space-y-4 font-mono text-xs">
                                    <div className="bg-[#F8FAFC] border border-table-border rounded-lg p-4">
                                        <div className="text-[#64748B] text-[11px]">Average Query Latency:</div>
                                        <div className="text-3xl font-black table-accent-text mt-1">{benchmarkData.btree_avg_us} <span className="text-sm font-normal text-[#64748B]">µs</span></div>
                                    </div>

                                    <div className="space-y-2 text-[#1E293B] text-xs">
                                        <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-1">
                                            <span className="text-[#64748B]">Index Access:</span>
                                            <span className="text-emerald-700 font-bold">Tree traversal</span>
                                        </div>
                                        <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-1">
                                            <span className="text-[#64748B]">Tree Height:</span>
                                            <span className="text-[#1E293B] font-bold">{benchmarkData.btree_height ?? "—"}</span>
                                        </div>
                                        <div className="flex items-center justify-between">
                                            <span className="text-[#64748B]">Lookup Path:</span>
                                            <span className="text-[#8F4936] font-bold">Index lookup</span>
                                        </div>
                                    </div>
                                </div>
                            </div>
                        </div>

                        {/* Right Card: Full Scan */}
                        <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm flex flex-col justify-between">
                            <div>
                                <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-3 mb-4">
                                    <div className="flex items-center gap-2.5">
                                        <div className="w-9 h-9 rounded-lg bg-stone-100 text-[#64748B] flex items-center justify-center font-bold">
                                            <i className="fa-solid fa-list-check"></i>
                                        </div>
                                        <div>
                                            <h4 className="font-extrabold text-sm text-[#1E293B]">Full Table Scan</h4>
                                            <span className="text-[11px] font-mono text-[#64748B] font-semibold">Full table scan</span>
                                        </div>
                                    </div>
                                    <span className="text-[10px] bg-stone-100 text-[#64748B] px-2 py-0.5 rounded font-black font-mono">UNINDEXED</span>
                                </div>

                                <div className="space-y-4 font-mono text-xs">
                                    <div className="bg-[#F8FAFC] border border-[#E2E8F0] rounded-lg p-4">
                                        <div className="text-[#64748B] text-[11px]">Average Query Latency:</div>
                                        <div className="text-3xl font-black text-rose-600 mt-1">{benchmarkData.table_scan_avg_us} <span className="text-sm font-normal text-[#64748B]">µs</span></div>
                                    </div>

                                    <div className="space-y-2 text-[#1E293B] text-xs">
                                        <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-1">
                                            <span className="text-[#64748B]">Scan Strategy:</span>
                                            <span className="text-rose-600 font-bold">Sequential scan</span>
                                        </div>
                                        <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-1">
                                            <span className="text-[#64748B]">Pages Visited:</span>
                                            <span className="text-[#1E293B] font-bold">{benchmarkData.table_page_count ?? "—"}</span>
                                        </div>
                                        <div className="flex items-center justify-between">
                                            <span className="text-[#64748B]">Table Records:</span>
                                            <span className="text-rose-600 font-bold">{benchmarkData.record_count}</span>
                                        </div>
                                    </div>
                                </div>
                            </div>
                        </div>
                    </div>

                    {/* Buffer Pool Metrics Card */}
                    <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm">
                        <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-3 mb-4">
                            <div className="flex items-center gap-2">
                                <i className="fa-solid fa-memory text-[#8F4936] text-lg"></i>
                                <h4 className="font-extrabold text-sm text-[#1E293B]">In-Memory LRU Buffer Pool Cache Analytics</h4>
                            </div>
                            <span className="text-xs font-mono font-bold text-emerald-700 bg-emerald-50 border border-emerald-200 px-2.5 py-1 rounded">
                                Hit Rate: {benchmarkData.buffer_pool.hit_rate_pct}%
                            </span>
                        </div>

                        <div className="grid grid-cols-2 md:grid-cols-4 gap-4 font-mono text-xs">
                            <div className="bg-[#F8FAFC] border border-[#E2E8F0] p-3.5 rounded-lg">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Buffer Capacity</div>
                                <div className="text-lg font-black text-[#1E293B] mt-1">{benchmarkData.buffer_pool.pool_size} frames ({benchmarkData.buffer_pool.capacity_kb ?? "—"} KB)</div>
                            </div>
                            <div className="bg-[#F8FAFC] border border-[#E2E8F0] p-3.5 rounded-lg">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Cache Hits</div>
                                <div className="text-lg font-black text-emerald-600 mt-1">{benchmarkData.buffer_pool.hits}</div>
                            </div>
                            <div className="bg-[#F8FAFC] border border-[#E2E8F0] p-3.5 rounded-lg">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Cache Misses (Disk I/O)</div>
                                <div className="text-lg font-black text-rose-600 mt-1">{benchmarkData.buffer_pool.misses}</div>
                            </div>
                            <div className="bg-[#F8FAFC] border border-[#E2E8F0] p-3.5 rounded-lg">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Hit Rate Progress</div>
                                <div className="w-full bg-[#E2E8F0] rounded-full h-3 mt-2 overflow-hidden">
                                    <div 
                                        className="bg-btn-primary h-full rounded-full transition-all duration-500" 
                                        style={{ width: `${Math.min(100, benchmarkData.buffer_pool.hit_rate_pct)}%` }}
                                    ></div>
                                </div>
                            </div>
                        </div>
                    </div>
                </>
            )}
        </div>
    );
}
