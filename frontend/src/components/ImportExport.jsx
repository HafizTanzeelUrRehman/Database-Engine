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
        <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
            <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm flex flex-col justify-between">
                <h3 className="font-extrabold text-sm text-[#1E293B] flex items-center gap-2 mb-2">
                    <i className="fa-solid fa-file-import text-[#8F5325]"></i>
                    Import JSON Records
                </h3>
                <p className="text-xs text-[#64748B] mb-4">
                    Paste a JSON array of record objects. The engine validates types, writes tuples into 4096-byte slotted pages, and inserts primary keys into the B+ Tree.
                </p>
                <textarea 
                    rows="10"
                    value={importText}
                    onChange={(e) => setImportText(e.target.value)}
                    placeholder={`[\n  {"id": 90, "name": "Bruce Wayne", "dept": "Forensics", "score": 3.95},\n  {"id": 95, "name": "Clark Kent", "dept": "Journalism", "score": 3.85}\n]`}
                    className="w-full bg-[#F8FAFC] border border-[#E2E8F0] focus:border-[#D4A373] rounded-lg p-3 font-mono text-xs text-[#1E293B] outline-none resize-none flex-1"
                ></textarea>
                <button 
                    onClick={handleImport}
                    className="mt-4 bg-[#D4A373] hover:bg-[#C59260] text-[#2E180E] font-extrabold py-2.5 rounded-lg transition shadow-sm text-xs uppercase tracking-wider cursor-pointer"
                >
                    Import to {selectedTable || 'Table'}
                </button>
            </div>

            <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm flex flex-col justify-between">
                <div>
                    <h3 className="font-extrabold text-sm text-[#1E293B] flex items-center gap-2 mb-2">
                        <i className="fa-solid fa-file-export text-emerald-600"></i>
                        Export JSON Data
                    </h3>
                    <p className="text-xs text-[#64748B] mb-4">
                        Download all persisted records from the binary slotted page store into a standard JSON file.
                    </p>
                    <div className="p-4 bg-[#F8FAFC] border border-[#E2E8F0] rounded-lg font-mono text-xs space-y-2">
                        <div><strong className="text-[#64748B]">Active Table:</strong> <span className="text-[#1E293B] font-bold">{selectedTable || 'None'}</span></div>
                        <div><strong className="text-[#64748B]">Total Rows:</strong> <span className="text-[#8F5325] font-bold">{records.length}</span></div>
                        <div><strong className="text-[#64748B]">Disk File:</strong> <span className="text-stone-700">data/{selectedTable || '<table_name>'}.db</span></div>
                    </div>
                </div>
                <button 
                    onClick={handleExport}
                    className="mt-6 bg-stone-600 hover:bg-stone-700 text-white font-bold py-2.5 rounded-lg transition shadow-sm text-xs flex items-center justify-center gap-2 uppercase tracking-wider cursor-pointer"
                >
                    <i className="fa-solid fa-download"></i> Download {selectedTable || 'data'}_records.json
                </button>
            </div>
        </div>
    );
}
