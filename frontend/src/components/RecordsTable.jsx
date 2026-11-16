import React from 'react';

export default function RecordsTable({
    records,
    schema,
    selectedTable,
    handleDelete
}) {
    return (
        <div className="bg-white border border-[#E2E8F0] rounded-xl shadow-sm overflow-hidden flex flex-col">
            <div className="px-6 py-4 border-b border-[#E2E8F0] flex items-center justify-between">
                <div className="flex items-center gap-2">
                    <i className="fa-solid fa-table text-[#8F5325]"></i>
                    <h3 className="font-extrabold text-sm text-[#1E293B]">
                        Records in <span className="text-[#8F5325]">{selectedTable || 'None'}</span>
                    </h3>
                </div>
                <span className="text-xs font-semibold text-[#64748B]">
                    Showing {records.length} total rows
                </span>
            </div>

            <div className="overflow-x-auto custom-scrollbar">
                {records.length === 0 ? (
                    <div className="p-16 text-center text-[#64748B]">
                        <i className="fa-solid fa-folder-open text-4xl mb-3 text-stone-300"></i>
                        <p className="font-semibold text-sm">No records found in this table.</p>
                        <p className="text-xs text-stone-400 mt-1">Use the Operations tab to insert records or the Import tab for bulk JSON.</p>
                    </div>
                ) : (
                    <table className="w-full text-left text-sm border-collapse">
                        <thead className="bg-[#F8FAFC] text-[#64748B] uppercase text-xs tracking-wider border-b border-[#E2E8F0] font-mono">
                            <tr>
                                {schema?.columns?.map(col => (
                                    <th key={col.name} className="px-6 py-3.5 font-bold">
                                        <div className="flex items-center gap-1.5">
                                            <span className="text-[#1E293B]">{col.name}</span>
                                            {col.is_primary_key && (
                                                <span className="text-[10px] bg-[#F8EFE6] text-[#6E472A] border border-[#E2C8B0] px-1.5 py-0.5 rounded font-extrabold">PK</span>
                                            )}
                                            <span className="text-[10px] text-[#64748B] font-semibold">({col.type})</span>
                                        </div>
                                    </th>
                                ))}
                                <th className="px-6 py-3.5 text-right font-bold text-[#1E293B]">Action</th>
                            </tr>
                        </thead>
                        <tbody className="divide-y divide-[#E2E8F0] font-mono text-xs">
                            {records.map((r, rIdx) => {
                                const pkCol = schema?.columns?.find(c => c.is_primary_key)?.name || "id";
                                const pkVal = r[pkCol];
                                return (
                                    <tr key={rIdx} className="hover:bg-[#F8EFE6]/40 transition">
                                        {schema?.columns?.map(col => (
                                            <td key={col.name} className="px-6 py-3.5 text-[#1E293B]">
                                                {r[col.name] !== undefined && r[col.name] !== null ? (
                                                    col.is_primary_key ? (
                                                        <span className="font-bold text-[#8F5325]">{String(r[col.name])}</span>
                                                    ) : (
                                                        String(r[col.name])
                                                    )
                                                ) : (
                                                    <span className="text-stone-400 italic">NULL</span>
                                                )}
                                            </td>
                                        ))}
                                        <td className="px-6 py-3.5 text-right">
                                            <button 
                                                onClick={() => handleDelete(pkVal)}
                                                className="bg-rose-50 hover:bg-rose-600 text-rose-600 hover:text-white px-2.5 py-1.5 rounded-lg border border-rose-200 transition text-xs font-bold cursor-pointer"
                                                title="Delete Record"
                                            >
                                                <i className="fa-solid fa-trash-can mr-1"></i> Delete
                                            </button>
                                        </td>
                                    </tr>
                                );
                            })}
                        </tbody>
                    </table>
                )}
            </div>
        </div>
    );
}
