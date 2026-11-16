import React from 'react';

export default function CrudOperations({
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
    return (
        <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
            {/* Left: Insert Record */}
            <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm">
                <h3 className="font-extrabold text-sm text-[#1E293B] flex items-center gap-2 mb-4 border-b border-[#E2E8F0] pb-3">
                    <i className="fa-solid fa-circle-plus text-[#8F5325] text-base"></i>
                    Insert New Record
                </h3>
                <form onSubmit={handleInsert} className="flex flex-col gap-3.5 font-mono text-xs">
                    {schema?.columns?.map(col => (
                        <div key={col.name} className="flex flex-col gap-1.5">
                            <label className="text-[#1E293B] font-sans text-xs font-bold flex items-center justify-between">
                                <span>{col.name}</span>
                                {col.is_primary_key ? (
                                    <span className="text-[10px] bg-[#F8EFE6] text-[#6E472A] border border-[#E2C8B0] px-1.5 py-0.5 rounded font-black font-mono">PRIMARY KEY</span>
                                ) : (
                                    <span className="text-[10px] text-[#64748B] font-mono">({col.type})</span>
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
                                className="bg-white border border-[#E2E8F0] focus:border-[#D4A373] focus:ring-1 focus:ring-[#D4A373] rounded-lg px-3.5 py-2 text-[#1E293B] outline-none transition"
                            />
                        </div>
                    ))}
                    <button 
                        type="submit"
                        className="mt-3 bg-[#D4A373] hover:bg-[#C59260] text-[#2E180E] font-sans text-xs font-extrabold py-2.5 rounded-lg transition shadow-sm uppercase tracking-wider cursor-pointer"
                    >
                        <i className="fa-solid fa-check mr-1.5"></i> Insert Record
                    </button>
                </form>
            </div>

            {/* Right: Point & Range Queries */}
            <div className="flex flex-col gap-6">
                {/* Point Query */}
                <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm">
                    <h3 className="font-extrabold text-sm text-[#1E293B] flex items-center gap-2 mb-3 border-b border-[#E2E8F0] pb-2">
                        <i className="fa-solid fa-magnifying-glass text-[#8F5325]"></i>
                        Point Query (B+ Tree O(log n) Key Lookup)
                    </h3>
                    <form onSubmit={handleSearch} className="flex gap-2 mb-3 font-mono text-xs">
                        <input 
                            type="number"
                            value={searchKey}
                            onChange={(e) => setSearchKey(e.target.value)}
                            placeholder="Enter Primary Key (e.g. 10, 30)"
                            className="flex-1 bg-white border border-[#E2E8F0] focus:border-[#D4A373] rounded-lg px-3.5 py-2 text-[#1E293B] outline-none"
                        />
                        <button 
                            type="submit"
                            className="bg-[#D4A373] hover:bg-[#C59260] text-[#2E180E] font-sans font-extrabold px-4 rounded-lg transition uppercase tracking-wider cursor-pointer"
                        >
                            Search
                        </button>
                    </form>

                    {searchResult && (
                        <div className="p-3.5 bg-[#F8EFE6] border border-[#E2C8B0] rounded-lg font-mono text-xs">
                            <div className="text-emerald-700 font-bold mb-1.5 flex items-center gap-1.5 font-sans">
                                <i className="fa-solid fa-circle-check"></i> Record Found via Buffer Pool:
                            </div>
                            <pre className="text-[#1E293B] overflow-x-auto">{JSON.stringify(searchResult, null, 2)}</pre>
                        </div>
                    )}
                </div>

                {/* Range Query */}
                <div className="bg-white border border-[#E2E8F0] rounded-xl p-6 shadow-sm">
                    <h3 className="font-extrabold text-sm text-[#1E293B] flex items-center gap-2 mb-3 border-b border-[#E2E8F0] pb-2">
                        <i className="fa-solid fa-arrows-left-right text-[#8F5325]"></i>
                        Range Query (Leaf Linked List Traversal)
                    </h3>
                    <form onSubmit={handleRangeSearch} className="grid grid-cols-2 gap-2 mb-3 font-mono text-xs">
                        <input 
                            type="number"
                            value={rangeLow}
                            onChange={(e) => setRangeLow(e.target.value)}
                            placeholder="Low Key (e.g. 10)"
                            className="bg-white border border-[#E2E8F0] focus:border-[#D4A373] rounded-lg px-3 py-2 text-[#1E293B] outline-none"
                        />
                        <input 
                            type="number"
                            value={rangeHigh}
                            onChange={(e) => setRangeHigh(e.target.value)}
                            placeholder="High Key (e.g. 50)"
                            className="bg-white border border-[#E2E8F0] focus:border-[#D4A373] rounded-lg px-3 py-2 text-[#1E293B] outline-none"
                        />
                        <button 
                            type="submit"
                            className="col-span-2 bg-stone-600 hover:bg-stone-700 text-white font-sans font-bold py-2 rounded-lg transition uppercase tracking-wider text-xs cursor-pointer"
                        >
                            Scan Range
                        </button>
                    </form>

                    {rangeResults.length > 0 && (
                        <div className="max-h-40 overflow-y-auto custom-scrollbar font-mono text-xs divide-y divide-[#E2E8F0] border border-[#E2E8F0] rounded-lg p-2 bg-[#F8FAFC]">
                            {rangeResults.map((r, idx) => (
                                <div key={idx} className="py-1 text-[#1E293B] flex items-center justify-between">
                                    <span className="font-bold text-[#8F5325]">ID: {r.id}</span>
                                    <span className="text-[#64748B]">{JSON.stringify(r)}</span>
                                </div>
                            ))}
                        </div>
                    )}
                </div>
            </div>
        </div>
    );
}
