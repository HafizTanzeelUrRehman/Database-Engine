import React, { useState } from 'react';

const TABS = [
    { id: "records", label: "Records", icon: "fa-table-cells" },
    { id: "tree", label: "Index Explorer", icon: "fa-diagram-project" },
    { id: "import_export", label: "Import / Export", icon: "fa-file-import" },
    { id: "benchmark", label: "Benchmark", icon: "fa-gauge-high" },
];

export default function Navbar({
    activeSchema,
    activeTab,
    setActiveTab,
    selectedTable,
    fetchTableData,
    handleExport,
    currentUser,
    onLogout,
    onOpenUsersModal,
    safeMode,
    onToggleSafeMode,
    benchmarkData,
    runBenchmark
}) {
    const [showSettings, setShowSettings] = useState(false);

    return (
        <header className="bg-navbar-bg border-b border-navbar-border sticky top-0 z-20 shadow-sm">
            {/* Top Row: breadcrumb + actions */}
            <div className="px-6 py-2.5 flex items-center justify-between">
                <div className="flex items-center gap-2">
                    <span className="inline-flex items-center gap-1.5 px-2.5 py-0.5 rounded-md text-[11px] font-mono font-bold btn-chip shadow-2xs">
                        <i className="fa-solid fa-server text-[10px] table-accent-text"></i>
                        <span>{activeSchema || 'default'}</span>
                    </span>
                    <span className="text-stone-400 text-xs">/</span>
                    <span className="inline-flex items-center gap-1 text-[11px] font-mono font-semibold text-stone-700 bg-stone-100 px-2 py-0.5 rounded-md border border-stone-200">
                        <i className="fa-solid fa-table text-[10px] table-accent-text"></i>
                        <span>{selectedTable || 'No table'}</span>
                    </span>
                </div>

                <div className="flex items-center gap-2.5">
                    <button 
                        onClick={() => fetchTableData(selectedTable)}
                        className="bg-white hover:bg-stone-50 text-[#64748B] hover:text-[#1E293B] border border-navbar-border px-3 py-1.5 rounded-lg text-xs font-bold transition flex items-center gap-1.5 shadow-sm cursor-pointer"
                    >
                        <i className="fa-solid fa-arrows-rotate table-accent-text"></i> Refresh
                    </button>

                    <button 
                        onClick={handleExport}
                        className="btn-primary px-3 py-1.5 rounded-lg text-xs transition flex items-center gap-1.5 shadow-sm cursor-pointer"
                    >
                        <i className="fa-solid fa-download"></i> Export
                    </button>

                    {/* Settings gear */}
                    <div className="relative">
                        <button
                            onClick={() => setShowSettings(prev => !prev)}
                            title="Settings"
                            className="bg-white hover:bg-stone-50 text-[#64748B] hover:text-[#1E293B] border border-navbar-border p-1.5 rounded-lg text-xs transition shadow-sm cursor-pointer"
                        >
                            <i className="fa-solid fa-gear"></i>
                        </button>

                        {showSettings && (
                            <>
                                <div className="fixed inset-0 z-30" onClick={() => setShowSettings(false)} />
                                <div className="absolute right-0 top-full mt-1.5 z-40 bg-white border border-[#E2E8F0] rounded-xl shadow-lg p-3 w-56 animate-in fade-in zoom-in-95 duration-100">
                                    <div className="text-[10px] font-bold uppercase tracking-wider text-[#64748B] mb-2">Settings</div>
                                    <label className="flex items-center justify-between gap-3 py-2 px-1 rounded-lg hover:bg-[#F8FAFC] cursor-pointer transition">
                                        <div className="flex items-center gap-2">
                                            <i className={`fa-solid fa-shield-halved text-xs ${safeMode ? 'text-emerald-600' : 'text-[#94A3B8]'}`}></i>
                                            <span className="text-xs font-semibold text-[#1E293B]">Safe Mode</span>
                                        </div>
                                        <button
                                            type="button"
                                            onClick={onToggleSafeMode}
                                            className={`relative w-9 h-5 rounded-full transition-colors cursor-pointer ${safeMode ? 'bg-emerald-500' : 'bg-[#CBD5E1]'}`}
                                        >
                                            <span className={`absolute top-0.5 w-4 h-4 rounded-full bg-white shadow transition-transform ${safeMode ? 'left-[18px]' : 'left-0.5'}`} />
                                        </button>
                                    </label>
                                    <p className="text-[10px] text-[#94A3B8] mt-1 px-1">
                                        {safeMode ? 'Blocks DELETE & DROP queries' : 'DELETE & DROP queries allowed'}
                                    </p>
                                </div>
                            </>
                        )}
                    </div>

                    {/* User Status */}
                    {currentUser && (
                        <div className="flex items-center gap-2 pl-2 border-l border-navbar-border">
                            <span className="inline-flex items-center gap-1.5 px-2.5 py-1 rounded-lg text-xs font-mono font-bold bg-[#F8EFE6] text-[#6E472A] border border-[#E2C8B0] shadow-2xs">
                                <i className="fa-solid fa-user-shield text-[#8F5325]"></i>
                                <span>{currentUser.username}</span>
                                <span className="text-[9px] bg-white/70 px-1 py-0.2 rounded font-sans uppercase font-extrabold">{currentUser.role}</span>
                            </span>

                            {currentUser.role === 'admin' && onOpenUsersModal && (
                                <button
                                    onClick={onOpenUsersModal}
                                    title="Manage Database Users"
                                    className="bg-white hover:bg-stone-50 text-[#64748B] hover:text-[#1E293B] border border-navbar-border p-1.5 rounded-lg text-xs font-bold transition shadow-sm cursor-pointer"
                                >
                                    <i className="fa-solid fa-users-gear text-[#8F5325]"></i>
                                </button>
                            )}

                            {onLogout && (
                                <button
                                    onClick={onLogout}
                                    title="Sign Out"
                                    className="bg-rose-50 hover:bg-rose-600 text-rose-600 hover:text-white border border-rose-200 p-1.5 rounded-lg text-xs font-bold transition shadow-sm cursor-pointer"
                                >
                                    <i className="fa-solid fa-right-from-bracket"></i>
                                </button>
                            )}
                        </div>
                    )}
                </div>
            </div>

            {/* Bottom Row: Tab Bar */}
            <div className="px-6 flex items-center gap-1 border-t border-navbar-border bg-[#FAFAF9]">
                {TABS.map(tab => (
                    <button
                        key={tab.id}
                        onClick={() => {
                            setActiveTab(tab.id);
                            if (tab.id === 'benchmark' && !benchmarkData && runBenchmark) {
                                runBenchmark();
                            }
                        }}
                        className={`px-4 py-2.5 text-xs font-bold flex items-center gap-2 transition border-b-2 cursor-pointer ${
                            activeTab === tab.id
                                ? 'border-[#8F5325] text-[#8F5325] bg-white'
                                : 'border-transparent text-[#64748B] hover:text-[#1E293B] hover:bg-white/60'
                        }`}
                    >
                        <i className={`fa-solid ${tab.icon} text-[11px]`}></i>
                        <span>{tab.label}</span>
                    </button>
                ))}
            </div>
        </header>
    );
}
