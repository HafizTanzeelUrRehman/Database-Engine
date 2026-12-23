import React from 'react';

export default function StatsCards({ records, treeData, pageSizeBytes, bufferPoolFrames }) {
    return (
        <div className="grid grid-cols-2 md:grid-cols-5 gap-4">
            {/* Card 1: Records */}
            <div className="bg-white border border-table-border p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg btn-chip flex items-center justify-center text-lg font-bold shadow-2xs">
                    <i className="fa-solid fa-table-list table-accent-text"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[color:var(--studio-muted,#70616C)] uppercase tracking-wider">Total Records</div>
                    <div className="text-2xl font-black font-mono text-table-text">{records.length}</div>
                </div>
            </div>

            {/* Card 2: Tree Height */}
            <div className="bg-white border border-table-border p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg btn-chip flex items-center justify-center text-lg font-bold shadow-2xs">
                    <i className="fa-solid fa-sitemap table-accent-text"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[color:var(--studio-muted,#70616C)] uppercase tracking-wider">Tree Height</div>
                    <div className="text-2xl font-black font-mono table-accent-text">{treeData?.height ?? "—"}</div>
                </div>
            </div>

            {/* Card 3: B+ Tree Order */}
            <div className="bg-white border border-table-border p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg btn-chip flex items-center justify-center text-lg font-bold shadow-2xs">
                    <i className="fa-solid fa-bezier-curve table-accent-text"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[color:var(--studio-muted,#70616C)] uppercase tracking-wider">Tree Order</div>
                    <div className="text-2xl font-black font-mono table-accent-text">{treeData?.order ?? "—"}</div>
                </div>
            </div>

            {/* Card 4: Page Size */}
            <div className="bg-white border border-table-border p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg bg-stone-100 text-[color:var(--studio-muted,#70616C)] flex items-center justify-center text-lg font-bold">
                    <i className="fa-solid fa-hard-drive"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[color:var(--studio-muted,#70616C)] uppercase tracking-wider">Page Size</div>
                    <div className="text-2xl font-black font-mono text-table-text">{pageSizeBytes ? `${pageSizeBytes} B` : "—"}</div>
                </div>
            </div>

            {/* Card 5: Buffer Pool */}
            <div className="bg-white border border-table-border p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg bg-emerald-50 text-emerald-600 flex items-center justify-center text-lg font-bold">
                    <i className="fa-solid fa-memory"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[color:var(--studio-muted,#70616C)] uppercase tracking-wider">LRU Cache</div>
                    <div className="text-2xl font-black font-mono text-emerald-600">{bufferPoolFrames ?? "—"} Frames</div>
                </div>
            </div>
        </div>
    );
}
