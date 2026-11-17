import React from 'react';
import TreeNode from './TreeNode.jsx';

export default function BPlusTreeVisualizer({
    treeData,
    selectedTable,
    fetchTableData
}) {
    return (
        <div className="bg-white border border-table-border rounded-xl p-6 shadow-sm flex flex-col gap-4">
            <div className="flex items-center justify-between border-b border-table-border pb-4">
                <div>
                    <h3 className="font-extrabold text-base text-table-text flex items-center gap-2">
                        <i className="fa-solid fa-diagram-project table-accent-text"></i>
                        Order-4 B+ Tree Index Architecture
                    </h3>
                    <p className="text-xs text-[#64748B] mt-1">
                        Internal nodes route binary search paths. Leaf nodes store physical Record IDs (<code className="table-accent-text font-bold">page_id:slot_num</code>).
                    </p>
                </div>
                <div className="flex items-center gap-4 text-xs font-mono font-bold">
                    <div className="flex items-center gap-1.5">
                        <span className="w-3.5 h-3.5 rounded tree-node-internal"></span>
                        <span className="table-accent-text">Internal Node</span>
                    </div>
                    <div className="flex items-center gap-1.5">
                        <span className="w-3.5 h-3.5 rounded tree-node-leaf"></span>
                        <span className="table-accent-text">Leaf Node</span>
                    </div>
                    <button
                        onClick={() => fetchTableData(selectedTable)}
                        className="px-3.5 py-1.5 bg-[#F8FAFC] hover:bg-[#E2E8F0] text-table-text rounded-lg transition border border-table-border font-sans font-bold cursor-pointer"
                    >
                        <i className="fa-solid fa-arrows-rotate table-accent-text mr-1"></i> Refresh Tree
                    </button>
                </div>
            </div>

            {/* Visual Area */}
            <div className="overflow-x-auto custom-scrollbar p-8 bg-[#F8FAFC] rounded-xl border border-table-border min-h-[360px] flex justify-center items-center">
                {treeData && treeData.root ? (
                    <div className="w-full flex justify-center">
                        <TreeNode node={treeData.root} />
                    </div>
                ) : (
                    <div className="text-[#64748B] text-center font-medium">
                        <i className="fa-solid fa-tree text-4xl mb-2 text-stone-300"></i>
                        <p>No index keys yet. Insert records to populate the B+ Tree.</p>
                    </div>
                )}
            </div>
        </div>
    );
}
