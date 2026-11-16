import React from 'react';

export default function Sidepane({
    tables,
    selectedTable,
    setSelectedTable,
    setShowNewTableModal,
    activeTab,
    setActiveTab,
    benchmarkData,
    runBenchmark
}) {
    return (
        <aside className="w-64 bg-[#172554] text-white flex flex-col shrink-0 min-h-screen border-r border-[#172554]">
            {/* Sidebar Header / Brand */}
            <div className="p-5 border-b border-blue-900/60 flex items-center gap-3">
                <div className="w-10 h-10 rounded-xl bg-[#2563EB] flex items-center justify-center text-white text-lg font-black shadow-md">
                    <i className="fa-solid fa-database"></i>
                </div>
                <div>
                    <h1 className="font-extrabold text-sm tracking-tight text-white leading-tight">
                        Relational Engine
                    </h1>
                    <span className="text-[10px] font-mono font-semibold text-blue-200">
                        C++17 • Slotted Pages
                    </span>
                </div>
            </div>

            {/* Table Selector Box */}
            <div className="p-4 border-b border-blue-900/40">
                <label className="text-[10px] uppercase tracking-wider font-extrabold text-blue-300 block mb-1.5">
                    Active Table
                </label>
                <div className="flex items-center gap-2">
                    <select 
                        value={selectedTable} 
                        onChange={(e) => setSelectedTable(e.target.value)}
                        className="flex-1 bg-[#1e293b] text-white text-xs font-semibold rounded-lg px-2.5 py-2 border border-blue-900 outline-none cursor-pointer"
                    >
                        {tables.map(t => (
                            <option key={t.table_name} value={t.table_name}>
                                {t.table_name}
                            </option>
                        ))}
                    </select>
                    <button 
                        onClick={() => setShowNewTableModal(true)}
                        title="Create New Table"
                        className="bg-[#2563EB] hover:bg-blue-600 text-white p-2 rounded-lg text-xs font-bold transition shadow-sm"
                    >
                        <i className="fa-solid fa-plus"></i>
                    </button>
                </div>
            </div>

            {/* Navigation Menu Links */}
            <nav className="p-3 flex-1 flex flex-col gap-1 text-xs font-semibold">
                <button 
                    onClick={() => setActiveTab("records")}
                    className={`w-full text-left px-3.5 py-2.5 rounded-lg transition flex items-center gap-3 ${
                        activeTab === "records"
                            ? "bg-[#2563EB] text-white font-bold shadow-sm"
                            : "text-slate-300 hover:bg-[#1e3a8a] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-table-cells w-4 text-center"></i>
                    <span>Records Table</span>
                </button>

                <button 
                    onClick={() => setActiveTab("sql")}
                    className={`w-full text-left px-3.5 py-2.5 rounded-lg transition flex items-center gap-3 ${
                        activeTab === "sql"
                            ? "bg-[#2563EB] text-white font-bold shadow-sm"
                            : "text-slate-300 hover:bg-[#1e3a8a] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-terminal w-4 text-center text-emerald-400"></i>
                    <div className="flex items-center justify-between flex-1">
                        <span>SQL Console</span>
                        <span className="text-[9px] bg-emerald-500/20 text-emerald-300 px-1.5 py-0.5 rounded font-bold uppercase">SQL</span>
                    </div>
                </button>

                <button 
                    onClick={() => setActiveTab("tree")}
                    className={`w-full text-left px-3.5 py-2.5 rounded-lg transition flex items-center gap-3 ${
                        activeTab === "tree"
                            ? "bg-[#2563EB] text-white font-bold shadow-sm"
                            : "text-slate-300 hover:bg-[#1e3a8a] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-diagram-project w-4 text-center"></i>
                    <span>B+ Tree Visualizer</span>
                </button>

                <button 
                    onClick={() => setActiveTab("crud")}
                    className={`w-full text-left px-3.5 py-2.5 rounded-lg transition flex items-center gap-3 ${
                        activeTab === "crud"
                            ? "bg-[#2563EB] text-white font-bold shadow-sm"
                            : "text-slate-300 hover:bg-[#1e3a8a] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-bolt w-4 text-center"></i>
                    <span>Operations & Queries</span>
                </button>

                <button 
                    onClick={() => setActiveTab("import_export")}
                    className={`w-full text-left px-3.5 py-2.5 rounded-lg transition flex items-center gap-3 ${
                        activeTab === "import_export"
                            ? "bg-[#2563EB] text-white font-bold shadow-sm"
                            : "text-slate-300 hover:bg-[#1e3a8a] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-file-import w-4 text-center"></i>
                    <span>JSON Import / Export</span>
                </button>

                <button 
                    onClick={() => {
                        setActiveTab("benchmark");
                        if (!benchmarkData) runBenchmark();
                    }}
                    className={`w-full text-left px-3.5 py-2.5 rounded-lg transition flex items-center gap-3 ${
                        activeTab === "benchmark"
                            ? "bg-[#2563EB] text-white font-bold shadow-sm"
                            : "text-slate-300 hover:bg-[#1e3a8a] hover:text-white"
                    }`}
                >
                    <i className="fa-solid fa-gauge-high w-4 text-center"></i>
                    <span>Benchmark & Analytics</span>
                </button>
            </nav>

            {/* Sidebar Footer Info */}
            <div className="p-4 border-t border-blue-900/60 text-xs font-mono space-y-2">
                <div className="flex items-center justify-between text-slate-300 text-[11px]">
                    <span>Status:</span>
                    <span className="text-emerald-400 font-bold flex items-center gap-1.5">
                        <span className="w-2 h-2 rounded-full bg-emerald-400 animate-pulse"></span> ONLINE :8080
                    </span>
                </div>
                <div className="flex items-center justify-between text-slate-300 text-[11px]">
                    <span>LRU Replacer:</span>
                    <span className="text-blue-300 font-bold">16 Frames</span>
                </div>
            </div>
        </aside>
    );
}
