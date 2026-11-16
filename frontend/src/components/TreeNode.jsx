import React from 'react';

export default function TreeNode({ node, depth = 0 }) {
    if (!node) return null;
    const isLeaf = node.is_leaf;
    const keys = Array.isArray(node.keys)
        ? node.keys
        : typeof node.keys === 'string'
        ? node.keys.split(' ').filter(Boolean)
        : [];

    return (
        <div className="flex flex-col items-center my-3 transition-all duration-300">
            {/* Node Box */}
            <div
                className={`px-4 py-2.5 rounded-xl border-2 text-center transition-all transform hover:scale-105 shadow-md ${
                    isLeaf
                        ? "bg-white border-[#2563EB] text-[#1E293B]"
                        : "bg-[#172554] border-[#2563EB] text-white"
                }`}
            >
                <div className="text-[11px] font-bold uppercase tracking-wider mb-1.5 flex items-center justify-center gap-1.5">
                    <i className={`fa-solid ${isLeaf ? 'fa-leaf text-emerald-600' : 'fa-sitemap text-blue-300'}`}></i>
                    <span className={isLeaf ? "text-[#1E293B]" : "text-blue-100"}>
                        {isLeaf ? "Leaf Node" : `Internal Node • Level ${depth}`}
                    </span>
                </div>

                {/* Keys Container */}
                <div className="flex items-center gap-1.5 font-mono text-sm">
                    {keys.map((k, idx) => (
                        <span
                            key={idx}
                            className={`px-2.5 py-1 rounded-md font-bold shadow-sm ${
                                isLeaf
                                    ? "bg-[#2563EB] text-white"
                                    : "bg-white text-[#172554]"
                            }`}
                        >
                            {k}
                        </span>
                    ))}
                </div>

                {/* RIDs for Leaf */}
                {isLeaf && node.values && (
                    <div className="mt-2 pt-1.5 border-t border-[#E2E8F0] flex items-center justify-center gap-1 flex-wrap">
                        {node.values.map((v, vIdx) => (
                            <span
                                key={vIdx}
                                className="text-[10px] bg-slate-100 text-[#64748B] border border-[#E2E8F0] px-1.5 py-0.5 rounded font-mono font-semibold"
                            >
                                P{v.page_id}:S{v.slot_num}
                            </span>
                        ))}
                    </div>
                )}
            </div>

            {/* Children */}
            {!isLeaf && node.children && node.children.length > 0 && (
                <div className="mt-3 pt-3 border-t-2 border-[#2563EB]/30 w-full flex flex-wrap justify-center gap-6 relative">
                    {node.children.map((child, cIdx) => (
                        <div key={cIdx} className="flex flex-col items-center">
                            <div className="w-0.5 h-3 bg-[#2563EB] -mt-3 mb-1"></div>
                            <TreeNode node={child} depth={depth + 1} />
                        </div>
                    ))}
                </div>
            )}
        </div>
    );
}
