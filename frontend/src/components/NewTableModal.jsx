import React from 'react';

export default function NewTableModal({
    showNewTableModal,
    setShowNewTableModal,
    newTableName,
    setNewTableName,
    newColumns,
    setNewColumns,
    handleCreateTable
}) {
    if (!showNewTableModal) return null;

    return (
        <div 
            className="fixed inset-0 bg-black/50 backdrop-blur-xs z-[100] flex items-center justify-center p-4"
            onClick={(e) => {
                if (e.target === e.currentTarget) setShowNewTableModal(false);
            }}
        >
            <div className="bg-white border border-[#E2E8F0] rounded-2xl max-w-lg w-full p-6 shadow-2xl flex flex-col gap-4">
                <div className="flex items-center justify-between border-b border-[#E2E8F0] pb-3">
                    <h3 className="font-extrabold text-base text-[#1E293B] flex items-center gap-2">
                        <i className="fa-solid fa-table-columns text-[#8F5325]"></i>
                        Create New Relational Table
                    </h3>
                    <button 
                        type="button"
                        onClick={() => setShowNewTableModal(false)} 
                        className="text-[#64748B] hover:text-[#1E293B] cursor-pointer"
                    >
                        <i className="fa-solid fa-xmark text-lg"></i>
                    </button>
                </div>

                <form onSubmit={handleCreateTable} className="flex flex-col gap-4">
                    <div className="flex flex-col gap-1.5">
                        <label className="text-xs text-[#1E293B] font-bold">Table Name:</label>
                        <input 
                            type="text" 
                            required
                            value={newTableName}
                            onChange={(e) => setNewTableName(e.target.value)}
                            placeholder="e.g. employees, courses, orders"
                            className="bg-white border border-[#E2E8F0] focus:border-[#D4A373] focus:ring-2 focus:ring-[#D4A373]/30 rounded-lg px-3.5 py-2 text-sm text-[#1E293B] outline-none font-mono"
                        />
                    </div>

                    <div className="flex flex-col gap-2">
                        <label className="text-xs text-[#1E293B] font-bold flex items-center justify-between">
                            <span>Columns Schema:</span>
                            <button 
                                type="button" 
                                onClick={() => setNewColumns([...newColumns, { name: "", type: "STRING", is_primary_key: false, is_nullable: false }])}
                                className="text-xs text-[#8F5325] hover:text-[#6E472A] font-bold cursor-pointer"
                            >
                                + Add Column
                            </button>
                        </label>

                        <div className="max-h-48 overflow-y-auto custom-scrollbar space-y-2">
                            {newColumns.map((col, idx) => (
                                <div key={idx} className="flex items-center gap-2 font-mono text-xs">
                                    <input 
                                        type="text" 
                                        required
                                        placeholder="col name"
                                        value={col.name}
                                        onChange={(e) => {
                                            const copy = [...newColumns];
                                            copy[idx].name = e.target.value;
                                            setNewColumns(copy);
                                        }}
                                        className="flex-1 bg-white border border-[#E2E8F0] rounded px-2.5 py-1.5 text-[#1E293B] outline-none focus:border-[#D4A373]"
                                    />
                                    <select 
                                        value={col.type}
                                        onChange={(e) => {
                                            const copy = [...newColumns];
                                            copy[idx].type = e.target.value;
                                            setNewColumns(copy);
                                        }}
                                        className="bg-white border border-[#E2E8F0] rounded px-2 py-1.5 text-[#1E293B] outline-none font-bold cursor-pointer"
                                    >
                                        <option value="INT">INT</option>
                                        <option value="STRING">STRING</option>
                                        <option value="DOUBLE">DOUBLE</option>
                                        <option value="BOOL">BOOL</option>
                                    </select>
                                    <label className="flex items-center gap-1 text-[11px] text-[#1E293B] cursor-pointer font-bold">
                                        <input 
                                            type="radio"
                                            name="pk"
                                            checked={col.is_primary_key}
                                            onChange={() => {
                                                const copy = newColumns.map((c, i) => ({ ...c, is_primary_key: i === idx }));
                                                setNewColumns(copy);
                                            }}
                                        />
                                        <span className="text-[#8F5325]">PK</span>
                                    </label>
                                    {newColumns.length > 1 && (
                                        <button 
                                            type="button" 
                                            onClick={() => setNewColumns(newColumns.filter((_, i) => i !== idx))}
                                            className="text-rose-500 hover:text-rose-700 p-1 cursor-pointer"
                                        >
                                            <i className="fa-solid fa-trash-can"></i>
                                        </button>
                                    )}
                                </div>
                            ))}
                        </div>
                    </div>

                    <div className="flex items-center justify-end gap-2.5 pt-3 border-t border-[#E2E8F0]">
                        <button 
                            type="button" 
                            onClick={() => setShowNewTableModal(false)}
                            className="px-4 py-2 bg-stone-100 hover:bg-stone-200 text-[#64748B] text-xs font-bold rounded-lg transition cursor-pointer"
                        >
                            Cancel
                        </button>
                        <button 
                            type="submit"
                            className="px-5 py-2 bg-[#D4A373] hover:bg-[#C59260] text-[#2E180E] text-xs font-extrabold rounded-lg transition shadow-sm uppercase tracking-wider cursor-pointer"
                        >
                            Create Table
                        </button>
                    </div>
                </form>
            </div>
        </div>
    );
}
