import React from 'react';

export default function ActivityLog({ logs, setLogs }) {
    return (
        <div className="bg-white border border-table-border rounded-xl p-4 shadow-sm">
            <div className="flex items-center justify-between border-b border-table-border pb-2 mb-3">
                <span className="text-xs font-bold uppercase tracking-wider text-table-text flex items-center gap-2">
                    <i className="fa-solid fa-terminal table-accent-text"></i> Engine Activity Log
                </span>
                <button 
                    onClick={() => setLogs([])}
                    className="text-[11px] text-[#64748B] hover:text-table-text font-bold transition cursor-pointer"
                >
                    Clear Log
                </button>
            </div>
            <div className="max-h-36 overflow-y-auto custom-scrollbar font-mono text-[11px] space-y-1">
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
        </div>
    );
}
