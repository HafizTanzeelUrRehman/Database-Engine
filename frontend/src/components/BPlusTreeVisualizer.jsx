import React, { useState } from 'react';
import BPlusTreeScene from './BPlusTreeScene.jsx';
import './BPlusTreeVisualizer.css';

export default function BPlusTreeVisualizer({
    treeData, selectedTable, tables = [], onTableChange, fetchTableData,
    searchKey, setSearchKey, onPointQuery, searchResult,
    rangeLow, setRangeLow, rangeHigh, setRangeHigh, onRangeQuery, rangeResults = [], treeQuery, onExpandTreeNode
}) {
    const [queryMode, setQueryMode] = useState('point');
    const primaryKeyColumn = tables.find(table => table.table_name === selectedTable)?.columns?.find(column => column.is_primary_key)?.name;
    const hasPrimaryKey = Boolean(primaryKeyColumn);

    return (
        <div className="bt3d-page">
            <section className="bt3d-intro bt3d-bento-card">
                <div className="bt3d-intro-copy">
                    <div className="bt3d-eyebrow"><span className="bt3d-eyebrow-icon"><i className="fa-solid fa-cube" /></span> DATABASE ENGINE <span className="bt3d-eyebrow-divider">/</span> INDEX VIEW</div>
                    <h1>B+ Tree Explorer</h1>
                    <p>Rotate the live index, inspect node keys, and trace point or range queries.</p>
                    <div className="bt3d-intro-note"><i className="fa-solid fa-hand-pointer" /> Drag to orbit <span>·</span> Scroll to zoom <span>·</span> Turn on Pan mode, then drag to move</div>
                </div>
            </section>

            <section className="bt3d-table-picker-wrap bt3d-bento-card">
                <div className="bt3d-picker-label"><i className="fa-solid fa-table" /> ACTIVE INDEX</div>
                <div className="bt3d-table-picker">
                    <i className="fa-solid fa-database" />
                    <select value={selectedTable || ''} onChange={event => onTableChange(event.target.value)} aria-label="Select table to explore">
                        <option value="">Choose a table</option>
                        {tables.map(table => <option key={table.table_name} value={table.table_name}>{table.table_name}</option>)}
                    </select>
                    <i className="fa-solid fa-chevron-down bt3d-picker-chevron" />
                </div>
                <div className="bt3d-picker-footnote">{selectedTable ? `${treeData?.order || 4}-way branching index` : 'Choose a table to load its index'}</div>
                {selectedTable && <div className="bt3d-picker-status"><span /> Index selected</div>}
            </section>

            <section className="bt3d-scene-card" aria-label="Three dimensional B plus tree visualization">
                <div className="bt3d-scene-card-head">
                    <div>
                        <span className="bt3d-card-kicker">SPATIAL VIEW</span>
                        <h2>{selectedTable || 'B+ Tree'} <span>index</span></h2>
                    </div>
                    <div className="bt3d-scene-head-actions">
                        <div className="bt3d-scene-hint"><i className="fa-solid fa-mouse" /> Interactive 3D</div>
                        <button type="button" className="bt3d-refresh-button" disabled={!selectedTable} onClick={() => fetchTableData(selectedTable)} title="Refresh index" aria-label="Refresh index">
                            <i className="fa-solid fa-arrows-rotate" /><span>Refresh</span>
                        </button>
                    </div>
                </div>
                {!selectedTable ? (
                    <div className="bt3d-scene-empty">
                        <span><i className="fa-solid fa-cube" /></span>
                        <h3>Your index is waiting</h3>
                        <p>Select a table above to bring its B+ tree into the scene.</p>
                    </div>
                ) : !hasPrimaryKey ? (
                    <div className="bt3d-scene-empty">
                        <span><i className="fa-solid fa-key" /></span>
                        <h3>No primary key index</h3>
                        <p>This table does not have an indexed primary key to visualize.</p>
                    </div>
                ) : !treeData?.root ? (
                    <div className="bt3d-scene-empty">
                        <span className="bt3d-empty-pulse"><i className="fa-solid fa-circle-nodes" /></span>
                        <h3>Building the scene</h3>
                        <p>Loading the latest index structure for {selectedTable}…</p>
                    </div>
                ) : (
                    <BPlusTreeScene
                        treeData={treeData}
                        treeQuery={treeQuery}
                        onExpandTreeNode={onExpandTreeNode}
                        selectedTable={selectedTable}
                    />
                )}
                <div className="bt3d-legend">
                    <div className="bt3d-legend-items">
                        <span><i className="bt3d-legend-dot bt3d-dot-index" /> Internal routing node</span>
                        <span><i className="bt3d-legend-dot bt3d-dot-leaf" /> Leaf page with records</span>
                        <span><i className="bt3d-legend-dot bt3d-dot-route" /> Active query route</span>
                    </div>
                    <div className="bt3d-order-chip"><i className="fa-solid fa-code-branch" /> Order {treeData?.order || 4}</div>
                </div>
            </section>

            <section className="bt3d-query-card bt3d-bento-card">
                <div className="bt3d-query-intro">
                    <span className="bt3d-query-icon"><i className="fa-solid fa-route" /></span>
                    <div>
                        <span className="bt3d-card-kicker">TRACE A QUERY</span>
                        <h2>See the route unfold</h2>
                        <p>Search the index and watch the traversal light up in 3D.</p>
                    </div>
                </div>
                {selectedTable && hasPrimaryKey ? (
                    <div className="bt3d-query-workspace">
                        <div className="bt3d-query-tabs" role="tablist" aria-label="Query type">
                            <button type="button" role="tab" aria-selected={queryMode === 'point'} className={queryMode === 'point' ? 'is-selected' : ''} onClick={() => setQueryMode('point')}>
                                <i className="fa-solid fa-bullseye" /> Point lookup
                            </button>
                            <button type="button" role="tab" aria-selected={queryMode === 'range'} className={queryMode === 'range' ? 'is-selected' : ''} onClick={() => setQueryMode('range')}>
                                <i className="fa-solid fa-arrows-left-right-to-line" /> Range scan
                            </button>
                        </div>
                        {queryMode === 'point' ? (
                            <form className="bt3d-query-form" onSubmit={onPointQuery}>
                                <label htmlFor="bt3d-search-key">Find a primary key</label>
                                <div className="bt3d-query-input-row">
                                    <div className="bt3d-input-shell"><i className="fa-solid fa-hashtag" /><input id="bt3d-search-key" type="number" value={searchKey} onChange={event => setSearchKey(event.target.value)} placeholder="e.g. 42" /></div>
                                    <button className="bt3d-run-button" type="submit"><span>Trace lookup</span><i className="fa-solid fa-arrow-right" /></button>
                                </div>
                                {treeQuery?.type === 'point' && treeQuery.found !== undefined && (
                                    <div className={`bt3d-result-note ${treeQuery.found ? 'is-found' : 'is-missing'}`}>
                                        <i className={`fa-solid ${treeQuery.found ? 'fa-circle-check' : 'fa-circle-exclamation'}`} />
                                        <span>{treeQuery.found ? `Key ${treeQuery.key} found in its leaf page.` : `Key ${treeQuery.key} not found. The route ends at its target leaf.`}</span>
                                        {searchResult && <small>{Object.keys(searchResult).length} fields returned</small>}
                                    </div>
                                )}
                            </form>
                        ) : (
                            <form className="bt3d-query-form" onSubmit={onRangeQuery}>
                                <label>Scan a key range</label>
                                <div className="bt3d-query-input-row">
                                    <div className="bt3d-range-inputs">
                                        <div className="bt3d-input-shell"><i className="fa-solid fa-arrow-down-1-9" /><input type="number" value={rangeLow} onChange={event => setRangeLow(event.target.value)} placeholder="From key" aria-label="Range start key" /></div>
                                        <span className="bt3d-range-dash">to</span>
                                        <div className="bt3d-input-shell"><i className="fa-solid fa-arrow-up-1-9" /><input type="number" value={rangeHigh} onChange={event => setRangeHigh(event.target.value)} placeholder="To key" aria-label="Range end key" /></div>
                                    </div>
                                    <button className="bt3d-run-button" type="submit"><span>Trace scan</span><i className="fa-solid fa-arrow-right" /></button>
                                </div>
                                {treeQuery?.type === 'range' && treeQuery.count !== undefined && (
                                    <div className="bt3d-result-note is-found"><i className="fa-solid fa-circle-check" /><span>{treeQuery.truncated ? `Showing ${rangeResults.length} of ${treeQuery.count} matching records.` : `${treeQuery.count} matching record${treeQuery.count === 1 ? '' : 's'}.`}</span>
                                        {!!rangeResults.length && <small>Keys: {rangeResults.slice(0, 7).map(row => row[primaryKeyColumn]).join(', ')}{rangeResults.length > 7 ? '…' : ''}</small>}
                                    </div>
                                )}
                            </form>
                        )}
                    </div>
                ) : (
                    <div className="bt3d-query-locked"><i className="fa-solid fa-lock" /> Select an indexed table to run and trace queries.</div>
                )}
            </section>

            <section className="bt3d-how-card bt3d-bento-card">
                <div className="bt3d-how-symbol"><i className="fa-solid fa-lightbulb" /></div>
                <div><span className="bt3d-card-kicker">HOW TO EXPLORE</span><p>Drag to rotate the tree, scroll to move closer, or turn on <strong>Pan mode</strong> and drag to move around after zooming. Tap <strong>Load branch</strong> on a partial node to reveal more of the index.</p></div>
                <div className="bt3d-how-index"><span className="bt3d-mini-node"><i /></span><span>Balanced at every level</span></div>
            </section>
        </div>
    );
}
