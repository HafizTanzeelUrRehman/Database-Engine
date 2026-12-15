import React from 'react';

export default function ImportExport({
    importText,
    setImportText,
    handleImport,
    handleExport,
    selectedTable,
    records
}) {
    return (
        <div className="grid grid-cols-1 md:grid-cols-2 gap-6 db-import-export-grid">
            <div className="bg-white border border-table-border rounded-xl p-6 shadow-sm flex flex-col justify-between db-bento-panel">
                <h3 className="font-extrabold text-sm text-table-text flex items-center gap-2 mb-2">
                    <i className="fa-solid fa-file-import table-accent-text"></i>
                    Import JSON Records
                </h3>
                <p className="text-xs text-[#64748B] mb-4">
                    Paste a JSON array of record objects. The engine validates column types and indexes each primary key.
                </p>
                {!selectedTable && <p className="text-xs text-[#64748B] mb-3">Select a table to import records.</p>}
                <textarea 
                    rows="10"
                    value={importText}
                    onChange={(e) => setImportText(e.target.value)}
                    disabled={!selectedTable}
                    placeholder="Paste a JSON array of records matching this table’s columns."
                    className="w-full bg-[#F8FAFC] border border-table-border input-theme-focus rounded-lg p-3 font-mono text-xs text-table-text outline-none resize-none flex-1"
                ></textarea>
                <button 
                    onClick={handleImport}
                    disabled={!selectedTable || !importText.trim()}
                    className="mt-4 btn-primary py-2.5 rounded-lg transition shadow-sm text-xs uppercase tracking-wider cursor-pointer disabled:opacity-50"
                >
                    Import to {selectedTable || 'selected table'}
                </button>
            </div>

            <div className="bg-white border border-table-border rounded-xl p-6 shadow-sm flex flex-col justify-between db-bento-panel">
                <div>
                    <h3 className="font-extrabold text-sm text-table-text flex items-center gap-2 mb-2">
                        <i className="fa-solid fa-file-export text-emerald-600"></i>
                        Export JSON Data
                    </h3>
                    <p className="text-xs text-[#64748B] mb-4">
                        Download all persisted records from the binary slotted page store into a standard JSON file.
                    </p>
                    <div className="p-4 bg-[#F8FAFC] border border-table-border rounded-lg font-mono text-xs space-y-2">
                        <div><strong className="text-[#64748B]">Active Table:</strong> <span className="text-table-text font-bold">{selectedTable || 'None'}</span></div>
                        <div><strong className="text-[#64748B]">Total Rows:</strong> <span className="table-accent-text font-bold">{records.length}</span></div>
                    </div>
                </div>
                <button 
                    onClick={handleExport}
                    disabled={!selectedTable}
                    className="mt-6 bg-stone-600 hover:bg-stone-700 text-white font-bold py-2.5 rounded-lg transition shadow-sm text-xs flex items-center justify-center gap-2 uppercase tracking-wider cursor-pointer disabled:opacity-50"
                >
                    <i className="fa-solid fa-download"></i> Download records
                </button>
            </div>
        </div>
    );
}
