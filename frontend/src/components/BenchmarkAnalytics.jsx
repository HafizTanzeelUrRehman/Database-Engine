import React from 'react';

export default function BenchmarkAnalytics({
    benchmarkData,
    benchmarkLoading,
    runBenchmark,
    seedBenchmarkRecords
}) {
    return (
        <div className="flex flex-col gap-6">
            {/* Header Controls */}
            <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm flex flex-col md:flex-row md:items-center justify-between gap-4">
                <div>
                    <h3 className="font-extrabold text-base text-[#1E293B] flex items-center gap-2">
                        <i className="fa-solid fa-chart-line text-[#8F5325]"></i>
                        Algorithmic Complexity & Real-Time Performance Benchmarks
                    </h3>
                    <p className="text-xs text-[#64748B] mt-1">
                        Compare O(log n) B+ Tree Index search vs. O(n) Linear Slotted-Page Table Scan in real time.
                    </p>
                </div>

                <div className="flex items-center gap-2.5 flex-wrap">
                    <button 
                        onClick={runBenchmark}
                        disabled={benchmarkLoading}
                        className="px-4 py-2 bg-[#D4A373] hover:bg-[#C59260] text-[#2E180E] text-xs font-extrabold rounded-lg transition shadow-sm flex items-center gap-1.5 uppercase tracking-wide disabled:opacity-50 cursor-pointer"
                    >
                        <i className={`fa-solid ${benchmarkLoading ? 'fa-spinner fa-spin' : 'fa-play'}`}></i>
                        Run Benchmark
                    </button>
                    <button 
                        onClick={() => seedBenchmarkRecords(200)}
                        disabled={benchmarkLoading}
                        className="px-3.5 py-2 bg-[#F8EFE6] hover:bg-[#F2DFC9] text-[#6E472A] border border-[#E2C8B0] text-xs font-bold rounded-lg transition shadow-sm flex items-center gap-1.5 disabled:opacity-50 cursor-pointer"
                    >
                        <i className="fa-solid fa-plus text-[#8F5325]"></i> +200 Records
                    </button>
                    <button 
                        onClick={() => seedBenchmarkRecords(500)}
                        disabled={benchmarkLoading}
                        className="px-3.5 py-2 bg-emerald-50 hover:bg-emerald-100 text-emerald-700 border border-emerald-200 text-xs font-bold rounded-lg transition shadow-sm flex items-center gap-1.5 disabled:opacity-50 cursor-pointer"
                    >
                        <i className="fa-solid fa-bolt text-emerald-600"></i> +500 Records
                    </button>
                </div>
            </div>

            {benchmarkData && (
                <>
                    {/* Speedup Hero Banner */}
                    <div className="bg-white border-2 border-[#D4A373]/50 rounded-xl p-6 shadow-sm flex flex-col md:flex-row items-center justify-between gap-6">
                        <div className="flex items-center gap-5">
                            <div className="w-16 h-16 rounded-2xl bg-[#F8EFE6] text-[#8F5325] border border-[#E2C8B0] flex items-center justify-center text-3xl font-black shadow-sm">
                                <i className="fa-solid fa-bolt-lightning"></i>
                            </div>
                            <div>
                                <div className="text-xs uppercase tracking-widest font-mono font-bold text-[#8F5325]">Observed Performance Acceleration</div>
                                <div className="text-3xl md:text-4xl font-black font-mono text-[#1E293B] mt-1">
                                    {benchmarkData.speedup_factor}x <span className="text-[#8F5325]">FASTER</span>
                                </div>
                                <div className="text-xs text-[#64748B] mt-1">
                                    B+ Tree direct index navigation eliminated {benchmarkData.speedup_factor > 1 ? Math.round((1 - (1 / benchmarkData.speedup_factor)) * 100) : 0}% of query scan latency over {benchmarkData.record_count} active records.
                                </div>
                            </div>
                        </div>

                        <div className="flex items-center gap-4 bg-[#F8FAFC] border border-[#E2E8F0] rounded-xl p-4 font-mono text-xs">
                            <div className="text-center px-3 border-r border-[#E2E8F0]">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Table</div>
                                <div className="text-[#1E293B] font-bold">{benchmarkData.table}</div>
                            </div>
                            <div className="text-center px-3 border-r border-[#E2E8F0]">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Records</div>
                                <div className="text-[#8F5325] font-bold">{benchmarkData.record_count}</div>
                            </div>
                            <div className="text-center px-3">
                                <div className="text-[#64748B] text-[10px] uppercase font-semibold">Samples</div>
                                <div className="text-[#1E293B] font-bold">{benchmarkData.sample_queries} lookups</div>
                            </div>
                        </div>
                    </div>

                    {/* Side by Side Comparison Cards */}
                    <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
                        {/* Left Card: B+ Tree */}
                        <div className="bg-white border-2 border-[#D4A373] rounded-xl p-6 shadow-sm flex flex-col justify-between">
                            <div>
                                <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-3 mb-4">
                                    <div className="flex items-center gap-2.5">
                                        <div className="w-9 h-9 rounded-lg bg-[#F8EFE6] text-[#8F5325] border border-[#E2C8B0] flex items-center justify-center font-bold">
                                            <i className="fa-solid fa-sitemap"></i>
                                        </div>
                                        <div>
                                            <h4 className="font-extrabold text-sm text-[#1E293B]">B+ Tree Index Lookup</h4>
                                            <span className="text-[11px] font-mono text-[#8F5325] font-semibold">Algorithmic Complexity: O(log N)</span>
                                        </div>
                                    </div>
                                    <span className="text-[10px] bg-[#F8EFE6] text-[#6E472A] border border-[#E2C8B0] px-2 py-0.5 rounded font-black font-mono">INDEXED</span>
                                </div>

                                <div className="space-y-4 font-mono text-xs">
                                    <div className="bg-[#F8FAFC] border border-[#E2E8F0] rounded-lg p-4">
                                        <div className="text-[#64748B] text-[11px]">Average Query Latency:</div>
                                        <div className="text-3xl font-black text-[#8F5325] mt-1">{benchmarkData.btree_avg_us} <span className="text-sm font-normal text-[#64748B]">µs</span></div>
                                    </div>

                                    <div className="space-y-2 text-[#1E293B] text-xs">
                                        <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-1">
                                            <span className="text-[#64748B]">Index Access:</span>
                                            <span className="text-emerald-600 font-bold">Logarithmic Root-to-Leaf Traversal</span>
                                        </div>
                                        <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-1">
                                            <span className="text-[#64748B]">Pages Visited:</span>
                                            <span className="text-[#1E293B] font-bold">1 Target Page</span>
                                        </div>
                                        <div className="flex items-center justify-between">
                                            <span className="text-[#64748B]">Data Scalability:</span>
                                            <span className="text-[#8F5325] font-bold">Constant shallow height (1-3 levels)</span>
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
                                            <span className="text-[#1E293B] font-bold">All Table Pages</span>
                                        </div>
                                        <div className="flex items-center justify-between">
                                            <span className="text-[#64748B]">Data Scalability:</span>
                                            <span className="text-rose-600 font-bold">Degrades linearly with table growth</span>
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
                                <div className="text-lg font-black text-[#1E293B] mt-1">{benchmarkData.buffer_pool.pool_size} Frames (64 KB)</div>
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
                                        className="bg-[#D4A373] h-full rounded-full transition-all duration-500" 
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
