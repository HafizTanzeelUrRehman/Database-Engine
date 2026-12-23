import React, { useCallback, useEffect, useLayoutEffect, useMemo, useRef, useState } from 'react';
import TreeNode from './TreeNode.jsx';
import './BPlusTreeVisualizer.css';

const BPlusTreeScene = React.lazy(() => import('./BPlusTreeScene.jsx'));

function findPointPath(node, target, path = []) {
    if (!node) return path;
    const nextPath = [...path, node];
    if (node.is_leaf) return nextPath;
    const keys = (node.keys || []).map(Number);
    const childIndex = keys.findIndex(key => target < key);
    const nextNode = node.children?.[childIndex < 0 ? keys.length : childIndex];
    return nextNode ? findPointPath(nextNode, target, nextPath) : nextPath;
}

function collectRangeNodes(node, hits = []) {
    if (!node) return hits;
    if (node.range_match || node.range_path) hits.push(node);
    (node.children || []).forEach(child => collectRangeNodes(child, hits));
    return hits;
}

function getExploredLevels(node) {
    if (!node) return 0;
    if (!node.children?.length) return 1;
    let deepestChild = 0;
    for (const child of node.children) deepestChild = Math.max(deepestChild, getExploredLevels(child));
    return deepestChild + 1;
}

export default function BPlusTreeVisualizer({
    treeData, selectedTable, tables = [], onTableChange, fetchTableData,
    searchKey, setSearchKey, onPointQuery, searchResult,
    rangeLow, setRangeLow, rangeHigh, setRangeHigh, onRangeQuery, rangeResults = [], treeQuery, onExpandTreeNode
}) {
    const [viewMode, setViewMode] = useState('2d');
    const [zoom, setZoom] = useState(1);
    const zoomRef = useRef(zoom);
    const treeViewportRef = useRef(null);
    const treeContentRef = useRef(null);
    const changeZoom = useCallback((nextZoom) => {
        const clampedZoom = Math.max(0.35, Math.min(2.5, nextZoom));
        const previousZoom = zoomRef.current;
        zoomRef.current = clampedZoom;
        setZoom(clampedZoom);
        requestAnimationFrame(() => {
            const viewport = treeViewportRef.current;
            if (!viewport || !previousZoom) return;
            const ratio = clampedZoom / previousZoom;
            viewport.scrollTop *= ratio;
            viewport.scrollLeft *= ratio;
        });
    }, []);

    useLayoutEffect(() => {
        const viewport = treeViewportRef.current;
        const content = treeContentRef.current;
        if (!viewport || !content || !treeData?.root) {
            if (!treeData?.root) changeZoom(1);
            return undefined;
        }

        let frame = 0;
        const fitTree = () => {
            const currentZoom = zoomRef.current || 1;
            const rect = content.getBoundingClientRect();
            const naturalWidth = rect.width / currentZoom;
            const naturalHeight = rect.height / currentZoom;
            const availableWidth = Math.max(1, viewport.clientWidth - 32);
            const availableHeight = Math.max(1, viewport.clientHeight - 32);
            const exploredLevels = getExploredLevels(treeData.root);
            const depthTarget = exploredLevels >= 6 ? 0.35
                : exploredLevels === 5 ? 0.5
                    : exploredLevels === 4 ? 0.7 : 1;
            const sizeTarget = Math.min(1, availableWidth / naturalWidth, availableHeight / naturalHeight);
            const targetZoom = Math.max(0.35, Math.min(depthTarget, sizeTarget));

            if (Math.abs(targetZoom - zoomRef.current) > 0.015) {
                zoomRef.current = targetZoom;
                setZoom(targetZoom);
                requestAnimationFrame(() => {
                    if (!treeViewportRef.current) return;
                    treeViewportRef.current.scrollTop = 0;
                    treeViewportRef.current.scrollLeft = Math.max(0,
                        (treeViewportRef.current.scrollWidth - treeViewportRef.current.clientWidth) / 2);
                });
            }
        };
        const scheduleFit = () => {
            cancelAnimationFrame(frame);
            frame = requestAnimationFrame(fitTree);
        };

        scheduleFit();
        const observer = typeof ResizeObserver !== 'undefined' ? new ResizeObserver(scheduleFit) : null;
        observer?.observe(viewport);
        return () => {
            cancelAnimationFrame(frame);
            observer?.disconnect();
        };
    }, [treeData, changeZoom]);

    useEffect(() => {
        const viewport = treeViewportRef.current;
        if (!viewport) return undefined;
        const handlePinchZoom = event => {
            // Chromium reports trackpad pinch gestures as Ctrl+wheel. A native,
            // non-passive listener is needed so the browser does not zoom the page.
            if (event.ctrlKey || event.metaKey) {
                event.preventDefault();
                event.stopPropagation();
                changeZoom(zoomRef.current * Math.exp(-event.deltaY * 0.002));
            }
        };
        viewport.addEventListener('wheel', handlePinchZoom, { passive: false });
        return () => viewport.removeEventListener('wheel', handlePinchZoom);
    }, [changeZoom]);
    const highlightedNodes = useMemo(() => {
        const root = treeData?.root;
        if (!root || !treeQuery) return [];
        if (treeQuery.type === 'point' || treeQuery.type === 'insert') return findPointPath(root, Number(treeQuery.key));
        return collectRangeNodes(root);
    }, [treeData, treeQuery?.type, treeQuery?.key, treeQuery?.low, treeQuery?.high]);

    const [animatedNodes, setAnimatedNodes] = useState([]);
    useEffect(() => {
        const routeIsLoaded = highlightedNodes.at(-1)?.is_leaf === true;
        if (!treeQuery?.startedAt || highlightedNodes.length === 0 || !routeIsLoaded) {
            setAnimatedNodes([]);
            return undefined;
        }

        setAnimatedNodes([]);
        let visibleCount = 0;
        const timer = window.setInterval(() => {
            visibleCount += 1;
            setAnimatedNodes(highlightedNodes.slice(0, visibleCount));
            if (visibleCount >= highlightedNodes.length) window.clearInterval(timer);
        }, 380);
        return () => window.clearInterval(timer);
    }, [treeQuery?.startedAt, highlightedNodes]);

    const primaryKeyColumn = tables.find(table => table.table_name === selectedTable)?.columns?.find(column => column.is_primary_key)?.name;
    const hasPrimaryKey = Boolean(primaryKeyColumn);

    return (
        <div className="flex flex-col gap-5">
            <section className="bg-white border border-table-border rounded-xl p-5 shadow-sm">
                <div className="flex flex-col gap-4 lg:flex-row lg:items-end lg:justify-between">
                    <div>
                        <h2 className="font-extrabold text-lg text-table-text flex items-center gap-2"><i className="fa-solid fa-diagram-project table-accent-text" /> B+ Tree</h2>
                        <p className="text-sm text-[color:var(--studio-muted,#685B64)] mt-1">Explore a table’s index and follow a search.</p>
                    </div>
                    <label className="flex flex-col gap-1 text-xs font-bold text-[color:var(--studio-muted,#70616C)] min-w-56">
                        Table
                        <select value={selectedTable || ''} onChange={event => onTableChange(event.target.value)} className="bg-white border border-table-border rounded-lg px-3 py-2 text-sm text-table-text">
                            <option value="">Select a table</option>
                            {tables.map(table => <option key={table.table_name} value={table.table_name}>{table.table_name}</option>)}
                        </select>
                    </label>
                </div>

                {selectedTable && hasPrimaryKey && (
                    <div className="grid grid-cols-1 lg:grid-cols-2 gap-4 mt-5">
                        <form onSubmit={onPointQuery} className="rounded-xl border border-table-border p-4">
                            <h3 className="font-bold text-sm text-table-text mb-3">Point Query</h3>
                            <div className="flex gap-2">
                                <input type="number" value={searchKey} onChange={event => setSearchKey(event.target.value)} placeholder="Primary key" className="flex-1 min-w-0 border border-table-border rounded-lg px-3 py-2 text-sm" />
                                <button className="btn-primary px-4 py-2 rounded-lg text-sm font-bold" type="submit">Search</button>
                            </div>
                            {searchResult && <pre className="mt-3 p-3 rounded-lg bg-[color:var(--studio-surface,#FCFAFB)] text-xs overflow-auto">{JSON.stringify(searchResult, null, 2)}</pre>}
                            {treeQuery?.type === 'point' && treeQuery.found !== undefined && <p className={`mt-2 text-xs font-semibold ${treeQuery.found ? 'text-emerald-700' : 'text-amber-700'}`}>{treeQuery.found ? `Key ${treeQuery.key} found in the highlighted leaf.` : `Key ${treeQuery.key} was not found; the highlighted path ends at its target leaf.`}</p>}
                        </form>
                        <form onSubmit={onRangeQuery} className="rounded-xl border border-table-border p-4">
                            <h3 className="font-bold text-sm text-table-text mb-3">Range Query</h3>
                            <div className="grid grid-cols-[1fr_1fr_auto] gap-2">
                                <input type="number" value={rangeLow} onChange={event => setRangeLow(event.target.value)} placeholder="From key" className="min-w-0 border border-table-border rounded-lg px-3 py-2 text-sm" />
                                <input type="number" value={rangeHigh} onChange={event => setRangeHigh(event.target.value)} placeholder="To key" className="min-w-0 border border-table-border rounded-lg px-3 py-2 text-sm" />
                                <button className="btn-primary px-4 py-2 rounded-lg text-sm font-bold" type="submit">Scan</button>
                            </div>
                            {!!rangeResults.length && <div className="mt-3 text-xs text-[#475569]">{rangeResults.length} matching record{rangeResults.length === 1 ? '' : 's'}: {rangeResults.slice(0, 8).map(row => row[primaryKeyColumn]).join(', ')}{rangeResults.length > 8 ? '…' : ''}</div>}
                            {treeQuery?.type === 'range' && treeQuery.count !== undefined && <p className="mt-2 text-xs font-semibold text-emerald-700">{treeQuery.truncated ? `Showing ${rangeResults.length} of ${treeQuery.count} matching records.` : `${treeQuery.count} matching record${treeQuery.count === 1 ? '' : 's'}.`} The index route is highlighted.</p>}
                        </form>
                    </div>
                )}
            </section>

            <section className="bg-white border border-table-border rounded-xl p-5 shadow-sm">
                <div className="flex items-center justify-between gap-4 mb-4">
                    <div>
                        <h3 className="font-bold text-base text-table-text">{selectedTable || 'Table'} B+ Tree</h3>
                        <p className="text-xs text-[color:var(--studio-muted,#685B64)] mt-1">{viewMode === '2d' ? 'Follow how the tree finds a record.' : 'Drag to rotate, scroll to zoom, or select a node to expand it.'}</p>
                        {treeQuery?.type === 'insert' && <p className="mt-1 text-xs font-semibold text-emerald-700">Inserted key {treeQuery.key}; the animated route ends at its leaf page.</p>}
                    </div>
                    <div className="flex items-center gap-2 shrink-0">
                        <div className="inline-flex items-center rounded-lg border border-table-border bg-white p-0.5" role="group" aria-label="B+ Tree view">
                            <button type="button" aria-pressed={viewMode === '2d'} onClick={() => setViewMode('2d')} className={`px-3 py-1.5 rounded-md text-xs font-bold ${viewMode === '2d' ? 'bg-[#EAF2F8] text-[#355F95]' : 'text-table-text hover:bg-stone-50'}`}>2D</button>
                            <button type="button" aria-pressed={viewMode === '3d'} onClick={() => setViewMode('3d')} className={`px-3 py-1.5 rounded-md text-xs font-bold ${viewMode === '3d' ? 'bg-[#EAF2F8] text-[#355F95]' : 'text-table-text hover:bg-stone-50'}`}>3D</button>
                        </div>
                        {viewMode === '2d' && <>
                            <div className="inline-flex items-center rounded-lg border border-table-border bg-white overflow-hidden">
                                <button type="button" title="Zoom out" aria-label="Zoom out" onClick={() => changeZoom(zoom - 0.15)} disabled={zoom <= 0.35} className="px-3 py-2 text-sm font-bold text-table-text hover:bg-stone-50 disabled:opacity-40">−</button>
                                <span className="min-w-14 text-center text-xs font-mono text-[color:var(--studio-muted,#70616C)]">{Math.round(zoom * 100)}%</span>
                                <button type="button" title="Zoom in" aria-label="Zoom in" onClick={() => changeZoom(zoom + 0.15)} disabled={zoom >= 2.5} className="px-3 py-2 text-sm font-bold text-table-text hover:bg-stone-50 disabled:opacity-40">+</button>
                            </div>
                            <button type="button" onClick={() => changeZoom(1)} className="px-3 py-2 rounded-lg border border-table-border text-xs font-bold">Reset</button>
                        </>}
                        <button type="button" disabled={!selectedTable} onClick={() => fetchTableData(selectedTable)} className="px-3 py-2 rounded-lg border border-table-border text-sm font-bold disabled:opacity-40"><i className="fa-solid fa-arrows-rotate mr-2"/>Refresh</button>
                    </div>
                </div>
                <div
                    ref={treeViewportRef}
                    className={`overflow-auto p-4 bg-[color:var(--studio-surface,#FCFAFB)] rounded-xl border border-table-border min-h-[180px] max-h-[72vh] ${viewMode === '2d' ? 'cursor-grab active:cursor-grabbing' : ''}`}
                >
                    {!selectedTable ? <EmptyState>Select a table to inspect its index.</EmptyState>
                        : !hasPrimaryKey ? <EmptyState>This table has no primary key index.</EmptyState>
                        : treeData?.root ? (viewMode === '3d'
                            ? <React.Suspense fallback={<EmptyState>Loading the 3D B+ Tree view…</EmptyState>}>
                                <BPlusTreeScene treeData={treeData} treeQuery={treeQuery} onExpandTreeNode={onExpandTreeNode} selectedTable={selectedTable} />
                            </React.Suspense>
                            : <div ref={treeContentRef} className="w-max mx-auto py-4" style={{ zoom }}><TreeNode node={treeData.root} activeNodes={animatedNodes} queryStartedAt={treeQuery?.startedAt} onExpand={path => onExpandTreeNode(path)} /></div>)
                        : <EmptyState>This index is empty. Add records to see its structure.</EmptyState>}
                </div>
            </section>
        </div>
    );
}

function EmptyState({ children }) {
    return <div className="min-h-[250px] flex flex-col items-center justify-center text-center text-sm text-[color:var(--studio-muted,#70616C)]"><i className="fa-solid fa-tree text-4xl mb-3 text-stone-300" />{children}</div>;
}
