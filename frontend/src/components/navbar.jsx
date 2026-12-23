import React, { useState } from 'react';

const TABS = [
    { id: "records", label: "Records", icon: "fa-table-cells" },
    { id: "tree", label: "B+ Tree", icon: "fa-diagram-project" },
    { id: "import_export", label: "Import / Export", icon: "fa-file-import" },
    { id: "benchmark", label: "Performance", icon: "fa-gauge-high" },
];

export default function Navbar({
    activeSchema,
    activeTab,
    setActiveTab,
    selectedTable,
    fetchTableData,
    handleExport,
    currentUser,
    onLogout,
    onOpenUsersModal,
    safeMode,
    onToggleSafeMode,
    appearance,
    setAppearance,
    editorTheme,
    onToggleEditorTheme,
    walEnabled,
    walBusy,
    walError,
    onLoadWal,
    onChangeWal,
    benchmarkData,
    runBenchmark
}) {
    const [showSettings, setShowSettings] = useState(false);
    const [pendingWal, setPendingWal] = useState(null);
    const closeSettings = () => { setShowSettings(false); setPendingWal(null); };

    return (
        <header className="bg-navbar-bg border-b border-navbar-border sticky top-0 z-20 shadow-sm">
            {/* Top Row: breadcrumb + actions */}
            <div className="px-6 py-2.5 flex items-center justify-between">
                <div className="flex items-center gap-2">
                    <span className="inline-flex items-center gap-1.5 px-2.5 py-0.5 rounded-md text-[11px] font-mono font-bold btn-chip shadow-2xs">
                        <i className="fa-solid fa-server text-[10px] table-accent-text"></i>
                        <span>{activeSchema || 'default'}</span>
                    </span>
                    <span className="text-stone-400 text-xs">/</span>
                    <span className="inline-flex items-center gap-1 text-[11px] font-mono font-semibold text-stone-700 bg-stone-100 px-2 py-0.5 rounded-md border border-stone-200">
                        <i className="fa-solid fa-table text-[10px] table-accent-text"></i>
                        <span>{selectedTable || 'No table'}</span>
                    </span>
                </div>

                <div className="flex items-center gap-2.5">
                    <button 
                        onClick={() => fetchTableData(selectedTable)}
                        className="bg-white hover:bg-stone-50 text-[color:var(--studio-muted,#70616C)] hover:text-[color:var(--ink,#31252E)] border border-navbar-border px-3 py-1.5 rounded-lg text-xs font-bold transition flex items-center gap-1.5 shadow-sm cursor-pointer"
                    >
                        <i className="fa-solid fa-arrows-rotate table-accent-text"></i> Refresh
                    </button>

                    <button 
                        onClick={handleExport}
                        className="btn-primary px-3 py-1.5 rounded-lg text-xs transition flex items-center gap-1.5 shadow-sm cursor-pointer"
                    >
                        <i className="fa-solid fa-download"></i> Export
                    </button>

                    {/* Settings gear */}
                    <div className="relative">
                        <button
                            onClick={() => {
                                if (showSettings) closeSettings();
                                else { setShowSettings(true); onLoadWal(); }
                            }}
                            title="Settings"
                            aria-label="Settings"
                            aria-expanded={showSettings}
                            className="bg-white hover:bg-stone-50 text-[color:var(--studio-muted,#70616C)] hover:text-[color:var(--ink,#31252E)] border border-navbar-border p-1.5 rounded-lg text-xs transition shadow-sm cursor-pointer"
                        >
                            <i className="fa-solid fa-gear"></i>
                        </button>

                        {showSettings && (
                            <>
                                <div className="fixed inset-0 z-30" onClick={closeSettings} />
                                <div role="dialog" aria-label="Settings" className="absolute right-0 top-full mt-1.5 z-40 bg-white border border-table-border rounded-xl shadow-lg p-4 w-72">
                                    <h2 className="text-sm font-extrabold text-table-text mb-3">Settings</h2>
                                    <div className="space-y-3">
                                        <label className="flex items-center justify-between text-sm font-semibold">
                                            Appearance
                                            <select value={appearance} onChange={e => setAppearance(e.target.value)}
                                                className="rounded-md border border-navbar-border bg-white px-2 py-1 text-sm">
                                                <option value="studio">Studio</option>
                                                <option value="classic">Classic</option>
                                            </select>
                                        </label>
                                        <div className="flex items-center justify-between gap-3">
                                            <div>
                                                <div className="text-xs font-bold text-table-text">Safe Mode</div>
                                                <p className="text-[11px] text-secondary">Block DELETE and DROP in the editor.</p>
                                            </div>
                                            <button type="button" role="switch" aria-label="Safe Mode" aria-checked={safeMode}
                                                onClick={onToggleSafeMode} className={`relative shrink-0 w-9 h-5 rounded-full ${safeMode ? 'bg-btn-primary' : 'bg-stone-300'}`}>
                                                <span className={`absolute top-0.5 w-4 h-4 rounded-full bg-white shadow ${safeMode ? 'left-[18px]' : 'left-0.5'}`} />
                                            </button>
                                        </div>
                                        <div className="flex items-center justify-between gap-3">
                                            <div>
                                                <div className="text-xs font-bold text-table-text">SQL editor dark mode</div>
                                                <p className="text-[11px] text-secondary">Change the editor appearance.</p>
                                            </div>
                                            <button type="button" role="switch" aria-label="SQL editor dark mode" aria-checked={editorTheme === 'dark'}
                                                onClick={onToggleEditorTheme} className={`relative shrink-0 w-9 h-5 rounded-full ${editorTheme === 'dark' ? 'bg-btn-primary' : 'bg-stone-300'}`}>
                                                <span className={`absolute top-0.5 w-4 h-4 rounded-full bg-white shadow ${editorTheme === 'dark' ? 'left-[18px]' : 'left-0.5'}`} />
                                            </button>
                                        </div>
                                        <div className="border-t border-table-border pt-3">
                                            <div className="flex items-center justify-between gap-3">
                                                <div>
                                                    <div className="text-xs font-bold text-table-text">Write-ahead log</div>
                                                    <p className="text-[11px] text-secondary">Database-wide crash recovery.</p>
                                                </div>
                                                <button type="button" role="switch" aria-label="Write-ahead log" aria-checked={walEnabled === true}
                                                    disabled={walBusy || walEnabled === null} onClick={() => setPendingWal(!walEnabled)}
                                                    className={`relative shrink-0 w-9 h-5 rounded-full disabled:opacity-50 ${walEnabled ? 'bg-btn-primary' : 'bg-stone-300'}`}>
                                                    <span className={`absolute top-0.5 w-4 h-4 rounded-full bg-white shadow ${walEnabled ? 'left-[18px]' : 'left-0.5'}`} />
                                                </button>
                                            </div>
                                            {walBusy && <p className="mt-2 text-[11px] text-secondary">Updating WAL setting...</p>}
                                            {walError && <p role="alert" className="semantic-error mt-2 rounded p-2 text-[11px]">{walError}</p>}
                                            {pendingWal !== null && (
                                                <div className="semantic-warning mt-2 rounded-lg p-2 text-[11px]">
                                                    <p>{pendingWal ? 'Enable crash recovery for future writes?' : 'Disable crash recovery? A crash may lose or corrupt recent changes.'} The current log will be retired after flushing database pages.</p>
                                                    <div className="mt-2 flex gap-2">
                                                        <button type="button" disabled={walBusy} onClick={async () => {
                                                            if (await onChangeWal(pendingWal)) setPendingWal(null);
                                                        }} className="btn-primary px-2 py-1 rounded">Confirm</button>
                                                        <button type="button" disabled={walBusy} onClick={() => setPendingWal(null)} className="quick-chip px-2 py-1 rounded">Cancel</button>
                                                    </div>
                                                </div>
                                            )}
                                        </div>
                                    </div>
                                    <div className="mt-3 border-t border-table-border pt-2 space-y-1">
                                        {currentUser?.role === 'admin' && onOpenUsersModal && (
                                            <button type="button" onClick={() => { closeSettings(); onOpenUsersModal(); }}
                                                className="w-full text-left rounded-lg px-2 py-2 text-xs font-semibold hover:bg-stone-100">
                                                <i className="fa-solid fa-users-gear mr-2" />Manage users
                                            </button>
                                        )}
                                        {onLogout && (
                                            <button type="button" onClick={() => { closeSettings(); onLogout(); }}
                                                className="w-full text-left rounded-lg px-2 py-2 text-xs font-semibold text-[#a12536] hover:bg-[#fff0f1]">
                                                <i className="fa-solid fa-right-from-bracket mr-2" />Log out
                                            </button>
                                        )}
                                    </div>
                                </div>
                            </>
                        )}
                    </div>

                    {/* User Status */}
                    {currentUser && (
                        <div className="flex items-center gap-2 pl-2 border-l border-navbar-border">
                            <span className="inline-flex items-center gap-1.5 px-2.5 py-1 rounded-lg text-xs font-mono font-bold bg-[color:var(--tint,#FAEFF6)] text-[color:var(--accent,#70345F)] border border-[color:var(--line,#EAD1E1)] shadow-2xs">
                                <i className="fa-solid fa-user-shield text-[color:var(--accent,#653052)]"></i>
                                <span>{currentUser.username}</span>
                                <span className="text-[9px] bg-white/70 px-1 py-0.2 rounded font-sans uppercase font-extrabold">{currentUser.role}</span>
                            </span>

                        </div>
                    )}
                </div>
            </div>

            {/* Bottom Row: Tab Bar */}
            <div className="workspace-tabs px-6 py-2 flex items-center gap-1 border-t border-navbar-border bg-white overflow-x-auto">
                {TABS.map(tab => (
                    <button
                        key={tab.id}
                        aria-current={activeTab === tab.id ? "page" : undefined}
                        onClick={() => {
                            setActiveTab(tab.id);
                        }}
                        className={`px-4 py-2 rounded-lg whitespace-nowrap text-xs font-bold flex items-center gap-2 transition cursor-pointer ${
                            activeTab === tab.id
                                ? 'nav-tab-active'
                                : 'text-secondary hover:text-table-text hover:bg-slate-50'
                        }`}
                    >
                        <i className={`fa-solid ${tab.icon} text-[11px]`}></i>
                        <span>{tab.label}</span>
                    </button>
                ))}
            </div>
        </header>
    );
}
