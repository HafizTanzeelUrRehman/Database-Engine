import React from 'react';

export default function StatsCards({ records, treeData }) {
    return (
        <div className="grid grid-cols-2 md:grid-cols-5 gap-4">
            {/* Card 1: Records */}
            <div className="bg-white border border-[#E2E8F0] p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg bg-[#F8EFE6] text-[#8F5325] border border-[#E2C8B0] flex items-center justify-center text-lg font-bold shadow-2xs">
                    <i className="fa-solid fa-table-list"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[#64748B] uppercase tracking-wider">Total Records</div>
                    <div className="text-2xl font-black font-mono text-[#1E293B]">{records.length}</div>
                </div>
            </div>

            {/* Card 2: Tree Height */}
            <div className="bg-white border border-[#E2E8F0] p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg bg-[#FAEDCD] text-[#6E472A] border border-[#E2C8B0] flex items-center justify-center text-lg font-bold shadow-2xs">
                    <i className="fa-solid fa-sitemap"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[#64748B] uppercase tracking-wider">Tree Height</div>
                    <div className="text-2xl font-black font-mono text-[#6E472A]">{treeData?.height || 1}</div>
                </div>
            </div>

            {/* Card 3: B+ Tree Order */}
            <div className="bg-white border border-[#E2E8F0] p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg bg-[#F8EFE6] text-[#8F5325] border border-[#E2C8B0] flex items-center justify-center text-lg font-bold shadow-2xs">
                    <i className="fa-solid fa-bezier-curve"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[#64748B] uppercase tracking-wider">Tree Order</div>
                    <div className="text-2xl font-black font-mono text-[#8F5325]">{treeData?.order || 4}</div>
                </div>
            </div>

            {/* Card 4: Page Size */}
            <div className="bg-white border border-[#E2E8F0] p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg bg-stone-100 text-[#64748B] flex items-center justify-center text-lg font-bold">
                    <i className="fa-solid fa-hard-drive"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[#64748B] uppercase tracking-wider">Page Size</div>
                    <div className="text-2xl font-black font-mono text-[#1E293B]">4096 B</div>
                </div>
            </div>

            {/* Card 5: Buffer Pool */}
            <div className="bg-white border border-[#E2E8F0] p-4 rounded-xl shadow-sm flex items-center gap-3.5">
                <div className="w-11 h-11 rounded-lg bg-emerald-50 text-emerald-600 flex items-center justify-center text-lg font-bold">
                    <i className="fa-solid fa-memory"></i>
                </div>
                <div>
                    <div className="text-[11px] font-bold text-[#64748B] uppercase tracking-wider">LRU Cache</div>
                    <div className="text-2xl font-black font-mono text-emerald-600">16 Frames</div>
                </div>
            </div>
        </div>
    );
}
