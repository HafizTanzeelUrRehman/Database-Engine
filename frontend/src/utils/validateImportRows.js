export function validateImportRows(rows, columns, firstRow = 1) {
    if (!Array.isArray(rows)) throw new Error('Provide a JSON array of record objects.');
    if (!columns?.length) throw new Error('Table schema is unavailable. Select the table again.');
    const byName = new Map(columns.map(column => [column.name, column]));
    for (let index = 0; index < rows.length; index++) {
        const row = rows[index];
        const label = 'Record ' + (firstRow + index);
        if (!row || typeof row !== 'object' || Array.isArray(row)) {
            throw new Error(label + ' must be a JSON object.');
        }
        for (const name of Object.keys(row)) {
            const column = byName.get(name);
            if (!column) throw new Error(label + " has unknown column '" + name + "'. Column names are case-sensitive.");
            const value = row[name];
            if (value == null) continue;
            const type = String(column.type).toUpperCase();
            const valid = type === 'INT' ? Number.isInteger(value) && value >= -2147483648 && value <= 2147483647
                : type === 'DOUBLE' ? typeof value === 'number' && Number.isFinite(value)
                : type === 'STRING' ? typeof value === 'string'
                : type === 'BOOL' ? typeof value === 'boolean' : true;
            if (!valid) throw new Error(label + ", column '" + name + "' must be " + type + '.');
        }
        for (const column of columns) {
            if ((column.is_primary_key || column.is_nullable === false) && row[column.name] == null) {
                throw new Error(label + " is missing required column '" + column.name + "'.");
            }
        }
    }
}
