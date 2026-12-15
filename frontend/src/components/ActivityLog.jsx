import React, { useState } from 'react';
import { useVerticalResize } from '../hooks/useVerticalResize.js';

export default function ActivityLog({ logs, setLogs }) {
    const [isCollapsed, setIsCollapsed] = useState(false);
    const { height, setHeight, containerRef, onMouseDown } = useVerticalResize(144, 64, 600);

    return (
        <div className="bg-white border border-table-border rounded-xl shadow-sm overflow-hidden flex flex-col db-bento-panel db-activity-log">
            <div className="px-4 py-2.5 flex items-center justify-between border-b border-table-border bg-[#FAFAF9]">
                <span className="text-xs font-bold uppercase tracking-wider text-table-text flex items-center gap-2">
                    <i className="fa-solid fa-terminal table-accent-text"></i> Engine Activity Log
                    <span className="text-[10px] font-mono text-[#94A3B8] font-normal">({logs.length})</span>
                </span>
                <div className="flex items-center gap-3">
                    <button
                        type="button"
                        onClick={() => setLogs([])}
                        className="text-[11px] text-[#64748B] hover:text-table-text font-bold transition cursor-pointer"
                    >
                        Clear Log
                    </button>
                    <button
                        type="button"
                        onClick={() => setHeight(height >= 320 ? 144 : 360)}
                        title={height >= 320 ? "Restore default size" : "Expand log"}
                        className="text-[#64748B] hover:text-table-text text-xs transition cursor-pointer"
                    >
                        <i className={`fa-solid ${height >= 320 ? 'fa-compress' : 'fa-expand'}`}></i>
                    </button>
                    <button
                        type="button"
                        onClick={() => setIsCollapsed(prev => !prev)}
                        title={isCollapsed ? "Show log" : "Minimize log"}
                        className="text-[#64748B] hover:text-table-text text-xs transition cursor-pointer"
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
                        className="p-4 overflow-y-auto custom-scrollbar font-mono text-[11px] space-y-1"
                    >
                        {logs.length === 0 ? (
                            <div className="text-stone-400 italic">No activity yet. Execute queries or operations above.</div>
                        ) : (
                            logs.map((log, lIdx) => (
                                <div key={lIdx} className="flex items-start gap-2">
                                    <span className="text-[#64748B]">[{log.time}]</span>
                                    <span className={
                                        log.type === "error" ? "text-rose-600 font-bold" :
                                        log.type === "success" ? "text-emerald-600 font-bold" :
                                        log.type === "warning" ? "text-amber-600 font-bold" : "text-[#6E472A]"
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
                        className="h-2 w-full cursor-ns-resize flex items-center justify-center bg-[#FAFAF9] hover:bg-[#F3ECE4] border-t border-table-border transition group"
                    >
                        <div className="w-10 h-0.5 rounded-full bg-[#CBD5E1] group-hover:bg-[#C19A6B] transition" />
                    </div>
                </>
            )}
        </div>
    );
}
