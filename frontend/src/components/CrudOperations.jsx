import React from 'react';

export default function CrudOperations({
    selectedTable,
    schema,
    insertForm,
    setInsertForm,
    handleInsert,
    searchKey,
    setSearchKey,
    handleSearch,
    searchResult,
    rangeLow,
    setRangeLow,
    rangeHigh,
    setRangeHigh,
    handleRangeSearch,
    rangeResults
}) {
    if (!selectedTable) {
        return <div className="bg-white border border-table-border rounded-xl p-8 text-center text-sm text-[color:var(--studio-muted,#70616C)]">Select a table to use record operations.</div>;
    }

    return (
        <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
            {/* Left: Insert Record */}
            <div className="bg-white border border-table-border rounded-xl p-6 shadow-sm">
                <h3 className="font-extrabold text-sm text-table-text flex items-center gap-2 mb-4 border-b border-table-border pb-3">
                    <i className="fa-solid fa-circle-plus table-accent-text text-base"></i>
                    Insert New Record
                </h3>
                <form onSubmit={handleInsert} className="flex flex-col gap-3.5 font-mono text-xs">
                    {schema?.columns?.map(col => (
                        <div key={col.name} className="flex flex-col gap-1.5">
                            <label className="text-table-text font-sans text-xs font-bold flex items-center justify-between">
                                <span>{col.name}</span>
                                {col.is_primary_key ? (
                                    <span className="text-[10px] table-pk-badge px-1.5 py-0.5 rounded font-black font-mono">PRIMARY KEY</span>
                                ) : (
                                    <span className="text-[10px] text-[color:var(--studio-muted,#70616C)] font-mono">({col.type})</span>
                                )}
                            </label>
                            <input 
                                type={col.type === "INT" || col.type === "DOUBLE" ? "number" : "text"}
                                step={col.type === "DOUBLE" ? "0.01" : "1"}
                                required={!col.is_nullable}
                                value={insertForm[col.name] !== undefined ? insertForm[col.name] : ""}
                                onChange={(e) => {
                                    const val = col.type === "INT" ? parseInt(e.target.value) || ""
                                              : col.type === "DOUBLE" ? parseFloat(e.target.value) || ""
                                              : col.type === "BOOL" ? (e.target.value === "true")
                                              : e.target.value;
                                    setInsertForm({ ...insertForm, [col.name]: val });
                                }}
                                placeholder={`Enter ${col.name}`}
                                className="bg-white border border-table-border input-theme-focus rounded-lg px-3.5 py-2 text-table-text outline-none transition"
                            />
                        </div>
                    ))}
                    <button 
                        type="submit"
                        className="mt-3 btn-primary font-sans text-xs font-extrabold py-2.5 rounded-lg transition shadow-sm uppercase tracking-wider cursor-pointer"
                    >
                        <i className="fa-solid fa-check mr-1.5"></i> Insert Record
                    </button>
                </form>
            </div>

            {/* Right: Point & Range Queries */}
            <div className="flex flex-col gap-6">
                {/* Point Query */}
                <div className="bg-white border border-table-border rounded-xl p-6 shadow-sm">
                    <h3 className="font-extrabold text-sm text-table-text flex items-center gap-2 mb-3 border-b border-table-border pb-2">
                        <i className="fa-solid fa-magnifying-glass table-accent-text"></i>
                        Point Query
                    </h3>
                    <form onSubmit={handleSearch} className="flex gap-2 mb-3 font-mono text-xs">
                        <input 
                            type="number"
                            value={searchKey}
                            onChange={(e) => setSearchKey(e.target.value)}
                                placeholder="Enter primary key"
                            className="flex-1 bg-white border border-table-border input-theme-focus rounded-lg px-3.5 py-2 text-table-text outline-none"
                        />
                        <button 
                            type="submit"
                            className="btn-primary font-sans font-extrabold px-4 rounded-lg transition uppercase tracking-wider cursor-pointer"
                        >
                            Search
                        </button>
                    </form>

                    {searchResult && (
                        <div className="p-3.5 btn-chip rounded-lg font-mono text-xs">
                            <div className="text-emerald-700 font-bold mb-1.5 flex items-center gap-1.5 font-sans">
                                <i className="fa-solid fa-circle-check"></i> Record found:
                            </div>
                            <pre className="text-table-text overflow-x-auto">{JSON.stringify(searchResult, null, 2)}</pre>
                        </div>
                    )}
                </div>

                {/* Range Query */}
                <div className="bg-white border border-table-border rounded-xl p-6 shadow-sm">
                    <h3 className="font-extrabold text-sm text-table-text flex items-center gap-2 mb-3 border-b border-table-border pb-2">
                        <i className="fa-solid fa-arrows-left-right table-accent-text"></i>
                        Range Query
                    </h3>
                    <form onSubmit={handleRangeSearch} className="grid grid-cols-2 gap-2 mb-3 font-mono text-xs">
                        <input 
                            type="number"
                            value={rangeLow}
                            onChange={(e) => setRangeLow(e.target.value)}
                            placeholder="Enter lower key"
                            className="bg-white border border-table-border input-theme-focus rounded-lg px-3 py-2 text-table-text outline-none"
                        />
                        <input 
                            type="number"
                            value={rangeHigh}
                            onChange={(e) => setRangeHigh(e.target.value)}
                            placeholder="Enter upper key"
                            className="bg-white border border-table-border input-theme-focus rounded-lg px-3 py-2 text-table-text outline-none"
                        />
                        <button 
                            type="submit"
                            className="col-span-2 bg-stone-600 hover:bg-stone-700 text-white font-sans font-bold py-2 rounded-lg transition uppercase tracking-wider text-xs cursor-pointer"
                        >
                            Scan Range
                        </button>
                    </form>

                    {rangeResults.length > 0 && (
                        <div className="max-h-40 overflow-y-auto custom-scrollbar font-mono text-xs divide-y divide-table-border border border-table-border rounded-lg p-2 bg-[color:var(--studio-surface,#FCFAFB)]">
                            {rangeResults.map((r, idx) => (
                                <div key={idx} className="py-1 text-table-text flex items-center justify-between">
                                    <span className="font-bold table-accent-text">ID: {r.id}</span>
                                    <span className="text-[color:var(--studio-muted,#70616C)]">{JSON.stringify(r)}</span>
                                </div>
                            ))}
                        </div>
                    )}
                </div>
            </div>
        </div>
    );
}
