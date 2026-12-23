import React, { useRef, useState } from 'react';

export default function ImportExport({
    importText,
    setImportText,
    handleImport,
    handleExport,
    selectedTable,
    records
}) {
    const [importFile, setImportFile] = useState(null);
    const [importing, setImporting] = useState(false);
    const [importedCount, setImportedCount] = useState(0);
    const [importStatus, setImportStatus] = useState(null);
    const [cancelRequested, setCancelRequested] = useState(false);
    const [importTarget, setImportTarget] = useState('');
    const cancelRef = useRef(false);
    const fileInput = useRef(null);

    const clearFile = () => {
        setImportFile(null);
        if (fileInput.current) fileInput.current.value = '';
    };

    const submitImport = async () => {
        setImporting(true);
        setImportedCount(0);
        setImportStatus(null);
        setCancelRequested(false);
        cancelRef.current = false;
        setImportTarget(selectedTable);
        try {
            const result = await handleImport(importFile, setImportedCount, () => cancelRef.current);
            setImportStatus(result);
            if (result.ok) clearFile();
        } finally {
            setImporting(false);
        }
    };

    const cancelImport = () => {
        cancelRef.current = true;
        setCancelRequested(true);
    };

    return (
        <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
            <div className="bg-white border border-table-border rounded-xl p-6 shadow-sm flex flex-col justify-between">
                <h3 className="font-extrabold text-sm text-table-text flex items-center gap-2 mb-2">
                    <i className="fa-solid fa-file-import table-accent-text"></i>
                    Import JSON Records
                </h3>
                <p className="text-xs text-[color:var(--studio-muted,#70616C)] mb-4">
                    Choose a JSON file or paste an array of record objects matching the table columns.
                </p>
                {!selectedTable && <p className="text-xs text-[color:var(--studio-muted,#70616C)] mb-3">Select a table to import records.</p>}
                <div className="flex flex-wrap items-center gap-2 mb-3">
                    <label className="quick-chip relative rounded-lg px-3 py-2 text-xs font-bold cursor-pointer focus-within:outline focus-within:outline-2 focus-within:outline-[color:var(--accent,#843E70)]">
                        <i className="fa-solid fa-folder-open mr-2" aria-hidden="true"></i>
                        Choose JSON file
                        <input
                            ref={fileInput}
                            type="file"
                            accept=".json,application/json"
                            className="sr-only"
                            disabled={!selectedTable || importing}
                            onChange={(e) => {
                                const file = e.target.files?.[0];
                                if (file) {
                                    setImportFile(file);
                                    setImportText('');
                                    setImportStatus(null);
                                }
                            }}
                        />
                    </label>
                    {importFile && (
                        <>
                            <span className="text-xs text-secondary break-all">{importFile.name} ({(importFile.size / 1024 / 1024).toFixed(1)} MB)</span>
                            <button type="button" onClick={clearFile} disabled={importing} className="text-xs text-secondary underline">Remove</button>
                        </>
                    )}
                </div>
                <textarea 
                    rows="10"
                    value={importText}
                    onChange={(e) => { clearFile(); setImportStatus(null); setImportText(e.target.value); }}
                    disabled={!selectedTable || importing || !!importFile}
                    placeholder="Paste a JSON array of records matching this table’s columns."
                    className="w-full bg-[color:var(--studio-surface,#FCFAFB)] border border-table-border input-theme-focus rounded-lg p-3 font-mono text-xs text-table-text outline-none resize-none flex-1"
                ></textarea>
                <button 
                    onClick={submitImport}
                    disabled={!selectedTable || importing || (!importFile && !importText.trim())}
                    className="mt-4 btn-primary py-2.5 rounded-lg transition shadow-sm text-xs uppercase tracking-wider cursor-pointer disabled:opacity-50"
                >
                    {importing ? 'Importing...' : `Import to ${selectedTable || 'selected table'}`}
                </button>
                {importing && (
                    <div className="mt-3 flex flex-col gap-2">
                        <p role="status" className="text-xs text-secondary">
                            Importing into {importTarget} · {importedCount.toLocaleString()} records confirmed
                        </p>
                        <button type="button" onClick={cancelImport} disabled={cancelRequested}
                            className="semantic-error rounded-lg px-3 py-2 text-xs font-bold cursor-pointer disabled:opacity-70">
                            {cancelRequested ? 'Cancelling after current batch...' : 'Cancel import'}
                        </button>
                    </div>
                )}
                {importStatus && (
                    <p role="status" className={`mt-3 rounded-lg px-3 py-2 text-xs font-semibold ${importStatus.ok ? 'semantic-success' : importStatus.cancelled ? 'semantic-warning' : 'semantic-error'}`}>
                        {importStatus.message}
                    </p>
                )}
            </div>

            <div className="bg-white border border-table-border rounded-xl p-6 shadow-sm flex flex-col justify-between">
                <div>
                    <h3 className="font-extrabold text-sm text-table-text flex items-center gap-2 mb-2">
                        <i className="fa-solid fa-file-export text-emerald-600"></i>
                        Export JSON Data
                    </h3>
                    <p className="text-xs text-[color:var(--studio-muted,#70616C)] mb-4">
                        Download all persisted records from the binary slotted page store into a standard JSON file.
                    </p>
                    <div className="p-4 bg-[color:var(--studio-surface,#FCFAFB)] border border-table-border rounded-lg font-mono text-xs space-y-2">
                        <div><strong className="text-[color:var(--studio-muted,#70616C)]">Active Table:</strong> <span className="text-table-text font-bold">{selectedTable || 'None'}</span></div>
                        <div><strong className="text-[color:var(--studio-muted,#70616C)]">Total Rows:</strong> <span className="table-accent-text font-bold">{records.length}</span></div>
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
