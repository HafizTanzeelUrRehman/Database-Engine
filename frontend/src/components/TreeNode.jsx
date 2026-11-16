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
                        ? "bg-white border-[#D4A373] text-[#1E293B]"
                        : "bg-[#482E1D] border-[#D4A373] text-white"
                }`}
            >
                <div className="text-[11px] font-bold uppercase tracking-wider mb-1.5 flex items-center justify-center gap-1.5">
                    <i className={`fa-solid ${isLeaf ? 'fa-leaf text-emerald-600' : 'fa-sitemap text-[#FAEDCD]'}`}></i>
                    <span className={isLeaf ? "text-[#1E293B]" : "text-[#FFF1E6]"}>
                        {isLeaf ? "Leaf Node" : `Internal Node • Level ${depth}`}
                    </span>
                </div>

                {/* Keys Container */}
                <div className="flex items-center gap-1.5 font-mono text-sm">
                    {keys.map((k, idx) => (
                        <span
                            key={idx}
                            className={`px-2.5 py-1 rounded-md font-extrabold shadow-sm ${
                                isLeaf
                                    ? "bg-[#D4A373] text-[#2E180E]"
                                    : "bg-white text-[#482E1D]"
                            }`}
                        >
                            {k}
                        </span>
                    ))}
                </div>

                {/* RIDs for Leaf */}
                {isLeaf && node.values && (
                    <div className="mt-2 pt-1.5 border-t border-[#E2C8B0] flex items-center justify-center gap-1 flex-wrap">
                        {node.values.map((v, vIdx) => (
                            <span
                                key={vIdx}
                                className="text-[10px] bg-[#F8EFE6] text-[#6E472A] border border-[#E2C8B0] px-1.5 py-0.5 rounded font-mono font-semibold"
                            >
                                P{v.page_id}:S{v.slot_num}
                            </span>
                        ))}
                    </div>
                )}
            </div>

            {/* Children */}
            {!isLeaf && node.children && node.children.length > 0 && (
                <div className="mt-3 pt-3 border-t-2 border-[#D4A373]/40 w-full flex flex-wrap justify-center gap-6 relative">
                    {node.children.map((child, cIdx) => (
                        <div key={cIdx} className="flex flex-col items-center">
                            <div className="w-0.5 h-3 bg-[#D4A373] -mt-3 mb-1"></div>
                            <TreeNode node={child} depth={depth + 1} />
                        </div>
                    ))}
                </div>
            )}
        </div>
    );
}
