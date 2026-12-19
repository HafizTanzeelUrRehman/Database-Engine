import React, { useLayoutEffect, useRef, useState } from 'react';

export default function TreeNode({ node, depth = 0, activeNodes = [], queryStartedAt, nodeElementRef, path = [], onExpand }) {
    if (!node) return null;
    const rootRef = useRef(null);
    const circleRef = useRef(null);
    const childCircleRefs = useRef([]);
    const [connectors, setConnectors] = useState([]);
    const isLeaf = node.is_leaf;
    const isActive = activeNodes.includes(node);
    const activeIndex = activeNodes.indexOf(node);
    const keys = Array.isArray(node.keys)
        ? node.keys
        : typeof node.keys === 'string'
            ? node.keys.split(' ').filter(Boolean)
            : [];

    useLayoutEffect(() => {
        const root = rootRef.current;
        const parent = circleRef.current;
        if (!root || !parent || !node.children?.length) {
            setConnectors([]);
            return;
        }

        const rootRect = root.getBoundingClientRect();
        const scaleX = root.offsetWidth ? rootRect.width / root.offsetWidth : 1;
        const scaleY = root.offsetHeight ? rootRect.height / root.offsetHeight : 1;
        const parentRect = parent.getBoundingClientRect();
        const width = root.clientWidth;
        const height = root.clientHeight;
        const start = {
            x: (parentRect.left + parentRect.width / 2 - rootRect.left) / scaleX,
            y: (parentRect.bottom - rootRect.top) / scaleY
        };
        const next = childCircleRefs.current.slice(0, node.children.length).map(child => {
            if (!child) return null;
            const rect = child.getBoundingClientRect();
            return {
                x1: start.x,
                y1: start.y,
                x2: (rect.left + rect.width / 2 - rootRect.left) / scaleX,
                y2: (rect.top - rootRect.top) / scaleY
            };
        }).filter(Boolean);
        setConnectors(next.length && width && height ? next : []);
    }, [node, node.children?.length]);

    return (
        <div ref={rootRef} className="relative flex flex-col items-center my-3 transition-all duration-300">
            {connectors.length > 0 && (
                <svg aria-hidden="true" className="absolute inset-0 w-full h-full pointer-events-none overflow-visible z-0">
                    {connectors.map((line, index) => (
                        <line key={index} {...line} stroke="#746570" strokeWidth="2" />
                    ))}
                </svg>
            )}
            {/* Node Box */}
            <div
                ref={element => {
                    circleRef.current = element;
                    if (nodeElementRef) nodeElementRef(element);
                }}
                key={queryStartedAt || 'idle'}
                style={isActive ? { animationDelay: `${Math.max(activeIndex, 0) * 180}ms` } : undefined}
                className={`relative z-10 w-36 h-36 rounded-full px-3 py-3 flex flex-col justify-center text-center transition-all transform hover:scale-105 shadow-md ${isActive ? 'ring-4 ring-amber-400 ring-offset-2 scale-105 animate-pulse' : ''} ${isLeaf
                    ? "tree-node-leaf"
                    : "tree-node-internal"
                    }`}
            >
                <div className="text-[9px] font-bold uppercase tracking-wider mb-1 flex items-center justify-center gap-1">
                    <i className={`fa-solid ${isLeaf ? 'fa-leaf text-emerald-600' : 'fa-sitemap'}`}></i>
                    <span>
                        {isLeaf ? "Leaf Node" : `Internal Node • Level ${depth}`}
                    </span>
                </div>

                {/* Keys Container */}
                <div className="flex items-center justify-center gap-1 font-mono text-xs">
                    {keys.map((k, idx) => (
                        <span
                            key={idx}
                            className={`px-1.5 py-1 rounded-full font-extrabold shadow-sm ${isLeaf
                                ? "tree-key-badge-leaf"
                                : "tree-key-badge-internal"
                                }`}
                        >
                            {k}
                        </span>
                    ))}
                </div>

                {/* RIDs for Leaf */}
                {isLeaf && node.values && (
                    <div className="mt-1.5 pt-1 border-t border-table-border flex flex-col items-center justify-center gap-0.5 overflow-hidden">
                        {node.values.map((v, vIdx) => (
                            <span
                                key={vIdx}
                                className={`text-[8px] px-1 py-0.5 rounded-full font-mono font-semibold ${isActive ? 'bg-amber-100 text-amber-900' : 'table-pk-badge'}`}
                            >
                                {keys[vIdx]} → P{v.page_id}:S{v.slot_num}
                            </span>
                        ))}
                    </div>
                )}
                {node.has_more && (
                    <button
                        type="button"
                        title="Load this branch"
                        onClick={() => onExpand?.(path)}
                        className="mt-1 text-[8px] font-bold text-blue-800 bg-white/80 hover:bg-white px-2 py-0.5 rounded-full shadow-sm"
                    >
                        <i className="fa-solid fa-chevron-down mr-1" />Load branch
                    </button>
                )}
            </div>

            {/* Children */}
            {!isLeaf && node.children && node.children.length > 0 && (
                <div className="relative z-10 mt-3 pt-3 w-full flex flex-nowrap justify-center gap-4 relative">
                    {node.children.map((child, cIdx) => (
                        <div key={cIdx} className="flex flex-col items-center relative z-10">
                            <TreeNode
                                node={child}
                                depth={depth + 1}
                                activeNodes={activeNodes}
                                queryStartedAt={queryStartedAt}
                                path={[...path, cIdx]}
                                onExpand={onExpand}
                                nodeElementRef={element => { childCircleRefs.current[cIdx] = element; }}
                            />
                        </div>
                    ))}
                </div>
            )}
        </div>
    );
}
