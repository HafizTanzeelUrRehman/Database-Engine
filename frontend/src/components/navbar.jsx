import React from 'react';

export default function Navbar({
    activeSchema,
    activeTab,
    selectedTable,
    fetchTableData,
    handleExport,
    currentUser,
    onLogout,
    onOpenUsersModal
}) {
    return (
        <header className="bg-navbar-bg border-b border-navbar-border px-8 py-3.5 flex items-center justify-between sticky top-0 z-20 shadow-sm">
            <div>
                <div className="flex items-center gap-2 mb-1">
                    <span className="inline-flex items-center gap-1.5 px-2.5 py-0.5 rounded-md text-[11px] font-mono font-bold btn-chip shadow-2xs">
                        <i className="fa-solid fa-server text-[10px] table-accent-text"></i>
                        <span>Schema: {activeSchema || 'default'}</span>
                    </span>
                    <span className="text-stone-400 text-xs">/</span>
                    <span className="inline-flex items-center gap-1 text-[11px] font-mono font-semibold text-stone-700 bg-stone-100 px-2 py-0.5 rounded-md border border-stone-200">
                        <i className="fa-solid fa-table text-[10px] table-accent-text"></i>
                        <span>{selectedTable || 'No table selected'}</span>
                    </span>
                </div>
                <h2 className="text-base font-extrabold text-navbar-text capitalize leading-snug">
                    {activeTab === "records" && `Table Records: ${selectedTable || 'None'}`}
                    {activeTab === "sql" && `Interactive SQL Console & Parser Engine (${activeSchema})`}
                    {activeTab === "tree" && `Live Order-4 B+ Tree Index: ${selectedTable || 'None'}`}
                    {activeTab === "crud" && `Database Operations: ${selectedTable || 'None'}`}
                    {activeTab === "import_export" && `JSON Data Transfer: ${selectedTable || 'None'}`}
                    {activeTab === "benchmark" && `Performance Benchmarking & Complexity Analytics`}
                </h2>
                <p className="text-[11px] text-[#64748B]">
                    Engine Port: 8080 • Binary Storage: <code className="font-mono table-accent-text font-bold">data/{activeSchema}/{selectedTable || '<table_name>'}.db</code>
                </p>
            </div>

            <div className="flex items-center gap-3">
                <button 
                    onClick={() => fetchTableData(selectedTable)}
                    className="bg-white hover:bg-stone-50 text-[#64748B] hover:text-[#1E293B] border border-navbar-border px-3.5 py-1.5 rounded-lg text-xs font-bold transition flex items-center gap-1.5 shadow-sm cursor-pointer"
                >
                    <i className="fa-solid fa-arrows-rotate table-accent-text"></i> Refresh
                </button>

                <button 
                    onClick={handleExport}
                    className="btn-primary px-3.5 py-1.5 rounded-lg text-xs transition flex items-center gap-1.5 shadow-sm cursor-pointer"
                >
                    <i className="fa-solid fa-download"></i> Export JSON
                </button>

                {/* User Status & Management */}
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
                                title="Sign Out of Database"
                                className="bg-rose-50 hover:bg-rose-600 text-rose-600 hover:text-white border border-rose-200 p-1.5 rounded-lg text-xs font-bold transition shadow-sm cursor-pointer"
                            >
                                <i className="fa-solid fa-right-from-bracket"></i>
                            </button>
                        )}
                    </div>
                )}
            </div>
        </header>
    );
}
