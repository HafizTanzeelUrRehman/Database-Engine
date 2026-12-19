import React, { forwardRef, useMemo, useRef } from 'react';
import './SqlEditor.css';

const keywords = new Set(`SELECT FROM WHERE JOIN INNER LEFT RIGHT FULL OUTER CROSS ON AS AND OR NOT NULL IS BETWEEN IN LIKE ORDER BY ASC DESC LIMIT OFFSET GROUP HAVING DISTINCT INSERT INTO VALUES UPDATE SET DELETE CREATE DROP ALTER TABLE DATABASE SCHEMA INDEX REFERENCES FOREIGN KEY PRIMARY UNIQUE DEFAULT CHECK BEGIN COMMIT ROLLBACK EXPLAIN SHOW USE DESCRIBE IF EXISTS INTEGER INT STRING DOUBLE BOOL BOOLEAN TRUE FALSE UNION ALL CASE WHEN THEN ELSE END`.split(/\s+/));
const functions = new Set(['COUNT', 'SUM', 'AVG', 'MIN', 'MAX', 'COALESCE', 'LOWER', 'UPPER', 'LENGTH']);

function highlightSql(sql) {
    const tokens = /--[^\n]*|\/\*[\s\S]*?(?:\*\/|$)|'(?:''|[^'])*(?:'|$)|"(?:""|[^"])*(?:"|$)|\b\d+(?:\.\d+)?(?:[eE][+-]?\d+)?\b|[A-Za-z_][\w$]*|[=<>!+*/%|-]+/g;
    const parts = [];
    let end = 0;
    for (const match of sql.matchAll(tokens)) {
        const value = match[0];
        const start = match.index;
        if (start > end) parts.push(sql.slice(end, start));
        let type = '';
        if (value.startsWith('--') || value.startsWith('/*')) type = 'comment';
        else if (value.startsWith("'")) type = 'string';
        else if (value.startsWith('"')) type = 'identifier';
        else if (/^\d/.test(value)) type = 'number';
        else if (functions.has(value.toUpperCase()) && /^\s*\(/.test(sql.slice(start + value.length))) type = 'function';
        else if (keywords.has(value.toUpperCase())) type = 'keyword';
        else if (/^[=<>!+*/%|-]/.test(value)) type = 'operator';
        parts.push(type ? <span key={start} className={`sql-token-${type}`}>{value}</span> : value);
        end = start + value.length;
    }
    if (end < sql.length) parts.push(sql.slice(end));
    return parts;
}

const SqlEditor = forwardRef(function SqlEditor({ value = '', onChange, onKeyDown, placeholder, style, theme = 'dark' }, ref) {
    const highlightRef = useRef(null);
    const highlighted = useMemo(() => highlightSql(value), [value]);

    function syncScroll(event) {
        if (highlightRef.current) {
            highlightRef.current.scrollTop = event.currentTarget.scrollTop;
            highlightRef.current.scrollLeft = event.currentTarget.scrollLeft;
        }
    }

    return (
        <div className="sql-highlight-editor" data-theme={theme} style={style}>
            <pre ref={highlightRef} aria-hidden="true" className="sql-highlight-layer">{highlighted}{'\n'}</pre>
            <textarea
                ref={ref}
                aria-label="SQL query"
                value={value}
                onChange={onChange}
                onKeyDown={onKeyDown}
                onScroll={syncScroll}
                placeholder={placeholder}
                spellCheck={false}
                autoCapitalize="off"
                autoCorrect="off"
                wrap="off"
                className="sql-highlight-input custom-scrollbar"
            />
        </div>
    );
});

export default SqlEditor;
