import React from 'react';

export default function Navbar({
    activeTab,
    selectedTable,
    fetchTableData,
    handleExport
}) {
    return (
        <header className="bg-white border-b border-[#E2E8F0] px-8 py-4 flex items-center justify-between sticky top-0 z-20 shadow-sm">
            <div>
                <h2 className="text-base font-extrabold text-[#1E293B] capitalize">
                    {activeTab === "records" && `Table Records: ${selectedTable}`}
                    {activeTab === "sql" && `Interactive SQL Console & Parser Engine`}
                    {activeTab === "tree" && `Live Order-4 B+ Tree Index: ${selectedTable}`}
                    {activeTab === "crud" && `Database Operations: ${selectedTable}`}
                    {activeTab === "import_export" && `JSON Data Transfer: ${selectedTable}`}
                    {activeTab === "benchmark" && `Performance Benchmarking & Complexity Analytics`}
                </h2>
                <p className="text-xs text-[#64748B]">
                    Engine Port: 8080 • Binary Storage: <code className="font-mono text-[#2563EB]">data/{selectedTable}.db</code>
                </p>
            </div>

            <div className="flex items-center gap-3">
                <button 
                    onClick={() => fetchTableData(selectedTable)}
                    className="bg-white hover:bg-slate-50 text-[#64748B] hover:text-[#1E293B] border border-[#E2E8F0] px-3.5 py-1.5 rounded-lg text-xs font-bold transition flex items-center gap-1.5 shadow-sm"
                >
                    <i className="fa-solid fa-arrows-rotate text-[#2563EB]"></i> Refresh
                </button>

                <button 
                    onClick={handleExport}
                    className="bg-[#2563EB] hover:bg-blue-700 text-white px-3.5 py-1.5 rounded-lg text-xs font-bold transition flex items-center gap-1.5 shadow-sm"
                >
                    <i className="fa-solid fa-download"></i> Export JSON
                </button>
            </div>
        </header>
    );
}
