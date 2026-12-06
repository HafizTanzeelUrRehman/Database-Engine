import { useState, useRef, useCallback } from 'react';

export function useVerticalResize(initialHeight = null, minHeight = 80, maxHeight = 900) {
    const [height, setHeight] = useState(initialHeight);
    const containerRef = useRef(null);

    const onMouseDown = useCallback((e) => {
        e.preventDefault();
        const startY = e.clientY;
        const startHeight = containerRef.current
            ? containerRef.current.getBoundingClientRect().height
            : (initialHeight || 150);

        const onMouseMove = (moveEvent) => {
            const delta = moveEvent.clientY - startY;
            const next = Math.min(maxHeight, Math.max(minHeight, Math.round(startHeight + delta)));
            setHeight(next);
        };

        const onMouseUp = () => {
            document.removeEventListener('mousemove', onMouseMove);
            document.removeEventListener('mouseup', onMouseUp);
            document.body.style.cursor = '';
            document.body.style.userSelect = '';
        };

        document.body.style.cursor = 'ns-resize';
        document.body.style.userSelect = 'none';
        document.addEventListener('mousemove', onMouseMove);
        document.addEventListener('mouseup', onMouseUp);
    }, [initialHeight, minHeight, maxHeight]);

    return { height, setHeight, containerRef, onMouseDown };
}
