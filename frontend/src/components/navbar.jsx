import React from 'react';

export default function Navbar({
    activeSchema,
    activeTab,
    selectedTable,
    fetchTableData,
    handleExport
}) {
    return (
        <header className="bg-white border-b border-[#E2E8F0] px-8 py-3.5 flex items-center justify-between sticky top-0 z-20 shadow-sm">
            <div>
                <div className="flex items-center gap-2 mb-1">
                    <span className="inline-flex items-center gap-1.5 px-2.5 py-0.5 rounded-md text-[11px] font-mono font-bold bg-[#F8EFE6] text-[#6E472A] border border-[#E2C8B0] shadow-2xs">
                        <i className="fa-solid fa-server text-[10px] text-[#8F5325]"></i>
                        <span>Schema: {activeSchema || 'default'}</span>
                    </span>
                    <span className="text-stone-400 text-xs">/</span>
                    <span className="inline-flex items-center gap-1 text-[11px] font-mono font-semibold text-stone-700 bg-stone-100 px-2 py-0.5 rounded-md border border-stone-200">
                        <i className="fa-solid fa-table text-[10px] text-[#8F5325]"></i>
                        <span>{selectedTable || 'No table selected'}</span>
                    </span>
                </div>
                <h2 className="text-base font-extrabold text-[#1E293B] capitalize leading-snug">
                    {activeTab === "records" && `Table Records: ${selectedTable || 'None'}`}
                    {activeTab === "sql" && `Interactive SQL Console & Parser Engine (${activeSchema})`}
                    {activeTab === "tree" && `Live Order-4 B+ Tree Index: ${selectedTable || 'None'}`}
                    {activeTab === "crud" && `Database Operations: ${selectedTable || 'None'}`}
                    {activeTab === "import_export" && `JSON Data Transfer: ${selectedTable || 'None'}`}
                    {activeTab === "benchmark" && `Performance Benchmarking & Complexity Analytics`}
                </h2>
                <p className="text-[11px] text-[#64748B]">
                    Engine Port: 8080 • Binary Storage: <code className="font-mono text-[#8F5325] font-bold">data/{activeSchema}/{selectedTable || '<table_name>'}.db</code>
                </p>
            </div>

            <div className="flex items-center gap-3">
                <button 
                    onClick={() => fetchTableData(selectedTable)}
                    className="bg-white hover:bg-stone-50 text-[#64748B] hover:text-[#1E293B] border border-[#E2E8F0] px-3.5 py-1.5 rounded-lg text-xs font-bold transition flex items-center gap-1.5 shadow-sm cursor-pointer"
                >
                    <i className="fa-solid fa-arrows-rotate text-[#8F5325]"></i> Refresh
                </button>

                <button 
                    onClick={handleExport}
                    className="bg-[#D4A373] hover:bg-[#C59260] text-[#2E180E] px-3.5 py-1.5 rounded-lg text-xs font-extrabold transition flex items-center gap-1.5 shadow-sm cursor-pointer"
                >
                    <i className="fa-solid fa-download"></i> Export JSON
                </button>
            </div>
        </header>
    );
}
