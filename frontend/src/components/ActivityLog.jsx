import React, { useState } from 'react';
import { useVerticalResize } from '../hooks/useVerticalResize.js';

export default function ActivityLog({ logs, setLogs }) {
    const [isCollapsed, setIsCollapsed] = useState(false);
    const { height, setHeight, containerRef, onMouseDown } = useVerticalResize(144, 64, 600);

    return (
        <div className="bg-white border border-table-border rounded-xl shadow-sm overflow-hidden flex flex-col">
            <div className="px-4 py-2.5 flex items-center justify-between border-b border-table-border bg-[color:var(--studio-surface,#FCFAFB)]">
                <span className="text-sm font-bold text-table-text flex items-center gap-2">
                    <i className="fa-solid fa-terminal table-accent-text"></i> Engine activity
                    <span className="text-[10px] font-mono text-[color:var(--studio-muted,#746570)] font-normal">({logs.length})</span>
                </span>
                <div className="flex items-center gap-3">
                    <button
                        type="button"
                        onClick={() => setLogs([])}
                        className="text-[11px] text-[color:var(--studio-muted,#70616C)] hover:text-table-text font-bold transition cursor-pointer"
                    >
                        Clear Log
                    </button>
                    <button
                        type="button"
                        onClick={() => setHeight(height >= 320 ? 144 : 360)}
                        title={height >= 320 ? "Restore default size" : "Expand log"}
                        className="text-[color:var(--studio-muted,#70616C)] hover:text-table-text text-xs transition cursor-pointer"
                    >
                        <i className={`fa-solid ${height >= 320 ? 'fa-compress' : 'fa-expand'}`}></i>
                    </button>
                    <button
                        type="button"
                        onClick={() => setIsCollapsed(prev => !prev)}
                        title={isCollapsed ? "Show log" : "Minimize log"}
                        className="text-[color:var(--studio-muted,#70616C)] hover:text-table-text text-xs transition cursor-pointer"
                    >
                        <i className={`fa-solid ${isCollapsed ? 'fa-chevron-up' : 'fa-chevron-down'}`}></i>
                    </button>
                </div>
            </div>

            {!isCollapsed && (
                <>
                    <div
                        ref={containerRef}
                        style={{ height: `${height}px` }}
                        role="log" className="px-4 py-2 overflow-y-auto custom-scrollbar font-mono text-xs divide-y divide-table-border"
                    >
                        {logs.length === 0 ? (
                            <div className="text-stone-400 italic">No activity yet</div>
                        ) : (
                            logs.map((log, lIdx) => (
                                <div key={lIdx} className="flex items-start gap-3 py-2">
                                    <span className="text-[color:var(--studio-muted,#70616C)]">[{log.time}]</span>
                                    <span className={
                                        log.type === "error" ? "text-rose-700 font-semibold" :
                                        log.type === "success" ? "text-emerald-700 font-semibold" :
                                        log.type === "warning" ? "text-amber-700 font-bold" : "text-[color:var(--accent,#70345F)]"
                                    }>
                                        {log.msg}
                                    </span>
                                </div>
                            ))
                        )}
                    </div>

                    {/* VS Code-style bottom drag handle */}
                    <div
                        onMouseDown={onMouseDown}
                        onDoubleClick={() => setHeight(144)}
                        title="Drag to resize (double-click to reset)"
                        className="h-2 w-full cursor-ns-resize flex items-center justify-center bg-[color:var(--studio-surface,#FCFAFB)] hover:bg-[color:var(--tint,#F6EAF2)] border-t border-table-border transition group"
                    >
                        <div className="w-10 h-0.5 rounded-full bg-[color:var(--line,#D9CAD4)] group-hover:bg-[color:var(--accent,#843E70)] transition" />
                    </div>
                </>
            )}
        </div>
    );
}
