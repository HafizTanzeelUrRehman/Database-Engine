import React, { useEffect } from 'react';

export default function BenchmarkAnalytics({
    benchmarkData,
    benchmarkLoading,
    benchmarkMessage,
    runBenchmark,
    selectedTable,
    bufferPoolData,
    bufferPoolLoading,
    refreshBufferPool
}) {
    useEffect(() => { if (selectedTable) refreshBufferPool?.(); }, [selectedTable]);
    return (
        <div className="flex flex-col gap-6 db-benchmark-grid">
            <section className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm db-bento-panel db-buffer-inspector">
                <div className="flex flex-wrap items-center justify-between gap-3">
                    <div><h3 className="font-extrabold text-base text-[#1E293B] flex items-center gap-2"><i className="fa-solid fa-memory text-[#8F5325]"/>Buffer Pool Inspector</h3><p className="text-xs text-[#64748B] mt-1">Resident pages, cache activity, pinned frames, and dirty pages for {selectedTable || 'the selected table'}.</p></div>
                    <button onClick={refreshBufferPool} disabled={!selectedTable || bufferPoolLoading} className="px-3.5 py-2 btn-primary text-xs font-bold rounded-lg disabled:opacity-50"><i className={`fa-solid ${bufferPoolLoading ? 'fa-spinner fa-spin' : 'fa-rotate'} mr-2`}/>Refresh</button>
                </div>
                {bufferPoolData?.error ? <p className="mt-4 rounded-lg bg-rose-50 border border-rose-200 px-4 py-3 text-xs text-rose-800">{bufferPoolData.error}</p> : bufferPoolData ? <>
                    <div className="mt-5 grid grid-cols-2 lg:grid-cols-5 gap-3">
                        {[["Frames", `${bufferPoolData.cached_pages}/${bufferPoolData.pool_size}`], ["Cache hits", bufferPoolData.hits], ["Cache misses", bufferPoolData.misses], ["Hit rate", `${bufferPoolData.hit_rate_pct}%`], ["Eviction", bufferPoolData.eviction_policy]].map(([label, value]) => <div key={label} className="rounded-lg border border-[#E2E8F0] bg-[#FAFAF9] px-4 py-3"><div className="text-[10px] uppercase tracking-wider font-bold text-[#94A3B8]">{label}</div><div className="mt-1 text-lg font-extrabold text-[#334155]">{value}</div></div>)}
                    </div>
                    <div className="mt-5 grid grid-cols-2 sm:grid-cols-4 lg:grid-cols-8 gap-2">
                        {(bufferPoolData.frames || []).map(frame => <div key={frame.frame_id} className={`rounded-lg border p-3 ${frame.occupied ? (frame.dirty ? 'border-amber-300 bg-amber-50' : 'border-emerald-200 bg-emerald-50/60') : 'border-slate-200 bg-slate-50'}`}>
                            <div className="flex items-center justify-between text-[10px] font-bold text-slate-500"><span>FRAME {frame.frame_id}</span><span className={`h-2 w-2 rounded-full ${frame.occupied ? frame.dirty ? 'bg-amber-500' : 'bg-emerald-500' : 'bg-slate-300'}`}/></div>
                            <div className="mt-2 font-mono text-sm font-bold text-slate-800">{frame.occupied ? `Page ${frame.page_id}` : 'Empty'}</div>
                            <div className="mt-1 text-[10px] text-slate-500">{frame.dirty ? 'Dirty' : frame.occupied ? 'Clean' : 'Available'} · pin {frame.pin_count}</div>
                        </div>)}
                    </div><div className="mt-3 text-[10px] text-[#94A3B8]">LRU eviction · amber marks modified pages waiting to be written back.</div>
                </> : <div className="mt-5 rounded-lg border border-dashed border-[#CBD5E1] p-6 text-center text-xs text-[#64748B]">{bufferPoolLoading ? 'Reading buffer pool…' : 'Select a table to inspect its buffer pool.'}</div>}
            </section>
            {/* Header Controls */}
            <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm flex flex-col md:flex-row md:items-center justify-between gap-4 db-bento-panel db-benchmark-controls">
                <div>
                    <h3 className="font-extrabold text-base text-[#1E293B] flex items-center gap-2">
                        <i className="fa-solid fa-chart-line text-[#8F5325]"></i>
                        Algorithmic Complexity & Real-Time Performance Benchmarks
                    </h3>
                    <p className="text-xs text-[#64748B] mt-1">
                        Measure indexed lookups and full table scans using the selected table’s current records.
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
                                <div className="text-xs uppercase tracking-widest font-mono font-bold table-accent-text">Observed Performance Acceleration</div>
                                <div className="text-3xl md:text-4xl font-black font-mono text-table-text mt-1">
                                    {benchmarkData.speedup_factor}x <span className="table-accent-text">FASTER</span>
                                </div>
                                <div className="text-xs text-[#64748B] mt-1">
                                    B+ Tree direct index navigation eliminated {benchmarkData.speedup_factor > 1 ? Math.round((1 - (1 / benchmarkData.speedup_factor)) * 100) : 0}% of query scan latency over {benchmarkData.record_count} active records.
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
                                            <span className="text-[11px] font-mono table-accent-text font-semibold">Algorithmic Complexity: O(log N)</span>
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
                                            <span className="text-emerald-600 font-bold">Logarithmic Root-to-Leaf Traversal</span>
                                        </div>
                                        <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-1">
                                            <span className="text-[#64748B]">Tree Height:</span>
                                            <span className="text-[#1E293B] font-bold">{benchmarkData.btree_height ?? "—"}</span>
                                        </div>
                                        <div className="flex items-center justify-between">
                                            <span className="text-[#64748B]">Lookup Path:</span>
                                            <span className="text-[#8F5325] font-bold">B+ tree traversal</span>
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
                                            <span className="text-[11px] font-mono text-[#64748B] font-semibold">Algorithmic Complexity: O(N)</span>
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
                                            <span className="text-rose-600 font-bold">Sequential Slotted-Page Inspection</span>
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
                                <i className="fa-solid fa-memory text-[#8F5325] text-lg"></i>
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
