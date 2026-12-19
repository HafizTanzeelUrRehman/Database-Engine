// Read a JSON array of objects incrementally, retaining at most one batch and
// the current object. JSON.parse handles each complete object.
export async function* jsonFileBatches(file, batchSize = 1000) {
    const reader = file.stream().getReader();
    const decoder = new TextDecoder();
    let state = 'start';
    let depth = 0;
    let quoted = false;
    let escaped = false;
    let fragments = [];
    let batch = [];

    try {
        while (true) {
            const { value, done } = await reader.read();
            const chunk = done ? decoder.decode() : decoder.decode(value, { stream: true });
            let objectStart = state === 'object' ? 0 : -1;
            for (let i = 0; i < chunk.length; i++) {
                const char = chunk[i];
                if (state === 'object') {
                    if (quoted) {
                        if (escaped) escaped = false;
                        else if (char === '\\') escaped = true;
                        else if (char === '"') quoted = false;
                    } else if (char === '"') quoted = true;
                    else if (char === '{' || char === '[') depth++;
                    else if (char === '}' || char === ']') {
                        depth--;
                        if (depth === 0) {
                            fragments.push(chunk.slice(objectStart, i + 1));
                            const record = JSON.parse(fragments.join(''));
                            if (!record || Array.isArray(record) || typeof record !== 'object') {
                                throw new Error('Each record must be a JSON object.');
                            }
                            batch.push(record);
                            fragments = [];
                            objectStart = -1;
                            state = 'separator';
                            if (batch.length === batchSize) {
                                yield batch;
                                batch = [];
                            }
                        }
                    }
                    continue;
                }
                if (/\s/.test(char)) continue;
                if (state === 'start' && char === '[') state = 'first';
                else if ((state === 'first' || state === 'value') && char === '{') {
                    state = 'object';
                    depth = 1;
                    quoted = false;
                    escaped = false;
                    objectStart = i;
                } else if (state === 'first' && char === ']') state = 'end';
                else if (state === 'separator' && char === ',') state = 'value';
                else if (state === 'separator' && char === ']') state = 'end';
                else throw new Error('Expected a JSON array of record objects.');
            }
            if (state === 'object' && objectStart >= 0) fragments.push(chunk.slice(objectStart));
            if (done) break;
        }
        if (state !== 'end') throw new Error('The JSON file is incomplete.');
        if (batch.length) yield batch;
    } finally {
        await reader.cancel().catch(() => {});
        reader.releaseLock();
    }
}
