import React, { useEffect, useRef, useState } from 'react';
import * as THREE from 'three';
import { RoundedBoxGeometry } from 'three/addons/geometries/RoundedBoxGeometry.js';

const NODE_GAP = 4.25;
const LEVEL_GAP = 2.8;
const MAX_NODES = 220;

const getChildren = node => Array.isArray(node?.children) ? node.children.filter(Boolean) : [];
const getKeys = node => Array.isArray(node?.keys) ? node.keys : [];

function leafCount(node) {
    const children = getChildren(node);
    return children.length ? children.reduce((sum, child) => sum + leafCount(child), 0) : 1;
}

function makeLayout(root) {
    const leaves = Math.max(1, leafCount(root));
    const depth = (node, level = 0) => {
        const children = getChildren(node);
        return children.length ? Math.max(...children.map(child => depth(child, level + 1))) : level;
    };
    const maxDepth = depth(root);
    const nodes = [];
    const visit = (node, level, path, start) => {
        if (!node || nodes.length >= MAX_NODES) return;
        const children = getChildren(node);
        const span = children.length ? children.reduce((sum, child) => sum + leafCount(child), 0) : 1;
        const center = start + span / 2;
        nodes.push({
            node, level, path, pathKey: path.join('.'), children,
            x: (center - leaves / 2) * NODE_GAP,
            y: (maxDepth / 2 - level) * LEVEL_GAP,
            z: Math.sin(center * 0.45 + level * 0.7) * 0.24
        });
        let childStart = start;
        children.forEach((child, index) => {
            visit(child, level + 1, [...path, index], childStart);
            childStart += leafCount(child);
        });
    };
    visit(root, 0, [], 0);
    return nodes;
}

function makeFaceTexture(node, level, active, queryType, targetKey) {
    const canvas = document.createElement('canvas');
    canvas.width = 512;
    canvas.height = 256;
    const ctx = canvas.getContext('2d');
    if (!ctx) throw new Error('Could not prepare the B+ tree node labels.');

    const leaf = Boolean(node.is_leaf || !getChildren(node).length);
    const keys = getKeys(node);
    const accent = active ? (queryType === 'range' ? '#c67d46' : '#567f9f') : leaf ? '#4b9b8b' : '#a98156';
    ctx.fillStyle = leaf ? '#f0f7f3' : active ? '#fff7ed' : '#ffffff';
    ctx.strokeStyle = accent;
    ctx.lineWidth = 5;
    ctx.beginPath();
    if (ctx.roundRect) ctx.roundRect(7, 7, 498, 242, 24);
    else ctx.rect(7, 7, 498, 242);
    ctx.fill();
    ctx.stroke();

    ctx.textBaseline = 'middle';
    ctx.fillStyle = accent;
    ctx.font = '700 22px Arial, sans-serif';
    ctx.fillText(leaf ? 'LEAF PAGE' : 'INDEX NODE', 28, 42);
    ctx.textAlign = 'right';
    ctx.fillStyle = '#60717d';
    ctx.font = '700 18px Arial, sans-serif';
    ctx.fillText(`LEVEL ${level + 1}`, 480, 42);
    ctx.textAlign = 'left';

    const shownKeys = keys.slice(0, 3);
    shownKeys.forEach((key, index) => {
        const x = 28 + index * 150;
        const isTargetKey = leaf && queryType === 'point' && Number(key) === Number(targetKey);
        ctx.fillStyle = isTargetKey ? '#c77e45' : leaf ? '#deeee6' : '#e9eff3';
        if (isTargetKey) { ctx.shadowColor = 'rgba(191, 111, 53, 0.34)'; ctx.shadowBlur = 18; }
        ctx.beginPath();
        if (ctx.roundRect) ctx.roundRect(x, 83, 132, 62, 12);
        else ctx.rect(x, 83, 132, 62);
        ctx.fill();
        ctx.shadowBlur = 0;
        ctx.fillStyle = isTargetKey ? '#ffffff' : '#304251';
        ctx.font = '700 28px Arial, sans-serif';
        ctx.textAlign = 'center';
        ctx.fillText(String(key), x + 66, 114, 118);
        if (isTargetKey) {
            ctx.fillStyle = '#fff6e9';
            ctx.font = '700 10px Arial, sans-serif';
            ctx.fillText('MATCH', x + 66, 157, 118);
        }
    });
    ctx.textAlign = 'left';
    ctx.fillStyle = '#71808a';
    ctx.font = '600 16px Arial, sans-serif';
    ctx.fillText(leaf ? `${Array.isArray(node.values) ? node.values.length : keys.length} RECORDS` : `${getChildren(node).length || '…'} CHILD POINTERS`, 28, 211);

    const texture = new THREE.CanvasTexture(canvas);
    texture.colorSpace = THREE.SRGBColorSpace;
    return texture;
}

export default function BPlusTreeScene({ treeData, treeQuery, onExpandTreeNode, selectedTable }) {
    const hostRef = useRef(null);
    const resetRef = useRef(null);
    const [motionOn, setMotionOn] = useState(true);
    const [panMode, setPanMode] = useState(false);
    const [ready, setReady] = useState(false);
    const [sceneError, setSceneError] = useState('');
    const [retry, setRetry] = useState(0);
    const motionRef = useRef(motionOn);
    const panModeRef = useRef(panMode);
    const expandRef = useRef(onExpandTreeNode);
    motionRef.current = motionOn;
    panModeRef.current = panMode;
    expandRef.current = onExpandTreeNode;

    const nodes = treeData?.root ? makeLayout(treeData.root) : [];
    const stats = nodes.reduce((sum, item) => ({
        nodes: sum.nodes + 1,
        keys: sum.keys + getKeys(item.node).length,
        depth: Math.max(sum.depth, item.level + 1)
    }), { nodes: 0, keys: 0, depth: 0 });

    useEffect(() => {
        const host = hostRef.current;
        if (!host || !treeData?.root) return undefined;

        setReady(false);
        setSceneError('');
        let renderer;
        let observer;
        let frameId = 0;
        let disposed = false;
        const geometries = [];
        const materials = [];
        const textures = [];
        const nodeMeshes = [];

        try {
            const scene = new THREE.Scene();
            scene.background = new THREE.Color('#f4f6f6');
            const camera = new THREE.PerspectiveCamera(42, 1, 0.1, 500);
            renderer = new THREE.WebGLRenderer({ antialias: true, alpha: false });
            renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 1.5));
            renderer.outputColorSpace = THREE.SRGBColorSpace;
            renderer.toneMapping = THREE.ACESFilmicToneMapping;
            renderer.toneMappingExposure = 1.12;
            renderer.setClearColor('#f4f6f6', 1);
            renderer.domElement.className = 'bt3d-webgl';
            renderer.domElement.setAttribute('aria-hidden', 'true');
            host.appendChild(renderer.domElement);

            scene.add(new THREE.HemisphereLight(0xffffff, 0x927957, 1.25));
            const keyLight = new THREE.DirectionalLight(0xfff5e7, 2.8);
            keyLight.position.set(-8, 12, 10);
            scene.add(keyLight);
            const fillLight = new THREE.DirectionalLight(0xd9e9e1, 1.1);
            fillLight.position.set(8, 5, -8);
            scene.add(fillLight);

            const group = new THREE.Group();
            scene.add(group);
            const byPath = new Map(nodes.map(item => [item.pathKey, item]));
            const tubeMaterial = new THREE.MeshStandardMaterial({ color: '#9b7954', roughness: 0.4, metalness: 0.04 });
            const leafMaterial = new THREE.MeshStandardMaterial({ color: '#4b9b8b', roughness: 0.42, metalness: 0.03 });
            materials.push(tubeMaterial, leafMaterial);

            nodes.forEach(item => {
                item.children.forEach((_, index) => {
                    const child = byPath.get([...item.path, index].join('.'));
                    if (!child) return;
                    const curve = new THREE.QuadraticBezierCurve3(
                        new THREE.Vector3(item.x, item.y - 0.82, item.z),
                        new THREE.Vector3((item.x + child.x) / 2, (item.y + child.y) / 2, 0.18),
                        new THREE.Vector3(child.x, child.y + 0.82, child.z)
                    );
                    const geometry = new THREE.TubeGeometry(curve, 18, 0.075, 8, false);
                    geometries.push(geometry);
                    group.add(new THREE.Mesh(geometry, tubeMaterial));
                });
            });

            const leaves = nodes.filter(item => item.node.is_leaf || !item.children.length).sort((a, b) => a.x - b.x);
            leaves.slice(0, -1).forEach((item, index) => {
                const next = leaves[index + 1];
                const start = new THREE.Vector3(item.x + 1.8, item.y - 0.9, item.z + 0.55);
                const end = new THREE.Vector3(next.x - 1.8, next.y - 0.9, next.z + 0.55);
                const curve = new THREE.QuadraticBezierCurve3(start, start.clone().lerp(end, 0.5).add(new THREE.Vector3(0, -0.25, 0.15)), end);
                const geometry = new THREE.TubeGeometry(curve, 16, 0.05, 8, false);
                geometries.push(geometry);
                group.add(new THREE.Mesh(geometry, leafMaterial));
                const arrowGeometry = new THREE.ConeGeometry(0.14, 0.36, 12);
                geometries.push(arrowGeometry);
                const arrow = new THREE.Mesh(arrowGeometry, leafMaterial);
                arrow.position.copy(end);
                arrow.quaternion.setFromUnitVectors(new THREE.Vector3(0, 1, 0), curve.getTangent(1));
                group.add(arrow);
            });

            const boxGeometry = new RoundedBoxGeometry(3.7, 1.8, 1.45, 6, 0.16);
            const faceGeometry = new THREE.PlaneGeometry(3.48, 1.58);
            const edgeGeometry = new THREE.EdgesGeometry(boxGeometry);
            geometries.push(boxGeometry, faceGeometry, edgeGeometry);
            const outlineMaterials = {
                index: new THREE.LineBasicMaterial({ color: '#8f6d48' }),
                leaf: new THREE.LineBasicMaterial({ color: '#468c7c' }),
                active: new THREE.LineBasicMaterial({ color: '#bd7542' }),
                target: new THREE.LineBasicMaterial({ color: '#e47c37' })
            };
            materials.push(...Object.values(outlineMaterials));
            const targetRingMaterial = new THREE.MeshBasicMaterial({ color: '#d98a4e', transparent: true, opacity: 0.7, depthWrite: false });
            materials.push(targetRingMaterial);
            const targetRings = [];

            const activePaths = new Set();
            let targetLeafPath = null;
            if (treeQuery?.type === 'point') {
                let item = treeData.root;
                let path = [];
                while (item) {
                    activePaths.add(path.join('.'));
                    const children = getChildren(item);
                    if (!children.length || item.is_leaf) {
                        targetLeafPath = path.join('.');
                        break;
                    }
                    const childIndex = getKeys(item).findIndex(key => Number(treeQuery.key) < Number(key));
                    const index = childIndex < 0 ? getKeys(item).length : childIndex;
                    if (!children[index]) break;
                    path = [...path, index];
                    item = children[index];
                }
            } else if (treeQuery?.type === 'range') {
                nodes.forEach(item => {
                    if (item.node.range_match || item.node.range_path) activePaths.add(item.pathKey);
                });
            }

            nodes.forEach((item, index) => {
                const leaf = Boolean(item.node.is_leaf || !item.children.length);
                const active = activePaths.has(item.pathKey);
                const targetLeaf = treeQuery?.type === 'point' && leaf && item.pathKey === targetLeafPath;
                const containsTargetKey = targetLeaf && getKeys(item.node).some(key => Number(key) === Number(treeQuery.key));
                const boxMaterial = new THREE.MeshStandardMaterial({
                    color: targetLeaf ? (containsTargetKey ? '#dfa16b' : '#d1aa7e') : active ? '#c89561' : leaf ? '#a7cfbf' : '#c19a6b',
                    roughness: 0.34,
                    metalness: 0.04,
                    emissive: targetLeaf ? '#9c5428' : active ? '#355a70' : '#000000',
                    emissiveIntensity: targetLeaf ? 0.28 : active ? 0.08 : 0
                });
                const box = new THREE.Mesh(boxGeometry, boxMaterial);
                box.position.set(item.x, item.y, item.z);
                box.userData = { path: item.path, item, active, targetLeaf, phase: index * 0.7 };
                group.add(box);
                nodeMeshes.push(box);
                materials.push(boxMaterial);

                const outline = new THREE.LineSegments(edgeGeometry, targetLeaf ? outlineMaterials.target : active ? outlineMaterials.active : leaf ? outlineMaterials.leaf : outlineMaterials.index);
                box.add(outline);
                const texture = makeFaceTexture(item.node, item.level, active, treeQuery?.type, treeQuery?.key);
                textures.push(texture);
                const faceMaterial = new THREE.MeshBasicMaterial({ map: texture, toneMapped: false, side: THREE.DoubleSide });
                materials.push(faceMaterial);
                const face = new THREE.Mesh(faceGeometry, faceMaterial);
                face.position.z = 0.735;
                box.add(face);

                if (targetLeaf) {
                    const ringGeometry = new THREE.TorusGeometry(2.08, 0.045, 8, 56);
                    geometries.push(ringGeometry);
                    const ring = new THREE.Mesh(ringGeometry, targetRingMaterial);
                    ring.rotation.x = Math.PI / 2;
                    ring.position.set(item.x, item.y - 1.05, item.z);
                    ring.userData.phase = index * 0.45;
                    group.add(ring);
                    targetRings.push(ring);
                }
            });

            if (!nodes.length) throw new Error('The selected index contains no nodes to draw.');

            const xs = nodes.map(item => item.x);
            const ys = nodes.map(item => item.y);
            const center = new THREE.Vector3((Math.min(...xs) + Math.max(...xs)) / 2, (Math.min(...ys) + Math.max(...ys)) / 2, 0);
            const width = Math.max(4, Math.max(...xs) - Math.min(...xs) + 5);
            const height = Math.max(4, Math.max(...ys) - Math.min(...ys) + 4);
            const gridSize = Math.max(24, Math.min(90, width + 12));
            const grid = new THREE.GridHelper(gridSize, Math.max(18, Math.round(gridSize / 1.5)), '#c8b79f', '#e3dbd1');
            grid.position.set(center.x, Math.min(...ys) - 2.15, center.z);
            grid.material.transparent = true;
            grid.material.opacity = 0.26;
            grid.material.depthWrite = false;
            group.add(grid);
            geometries.push(grid.geometry);
            materials.push(grid.material);

            const cameraTarget = center.clone();
            const cameraState = { theta: 0.58, phi: 0.95, radius: 18, targetRadius: 18 };
            let fitRadius = 18;
            const updateSize = () => {
                if (disposed) return;
                const rect = host.getBoundingClientRect();
                const w = Math.max(1, rect.width);
                const h = Math.max(1, rect.height);
                camera.aspect = w / h;
                camera.updateProjectionMatrix();
                renderer.setSize(w, h, false);
                const halfFov = THREE.MathUtils.degToRad(camera.fov / 2);
                const fit = Math.max(height / (2 * Math.tan(halfFov)), width / (2 * Math.tan(halfFov) * camera.aspect)) * 1.35;
                fitRadius = THREE.MathUtils.clamp(fit, 10, 100);
                cameraState.radius = cameraState.targetRadius = fitRadius;
            };
            const aimCamera = () => {
                const horizontal = cameraState.radius * Math.sin(cameraState.phi);
                camera.position.set(
                    cameraTarget.x + horizontal * Math.sin(cameraState.theta),
                    cameraTarget.y + cameraState.radius * Math.cos(cameraState.phi),
                    cameraTarget.z + horizontal * Math.cos(cameraState.theta)
                );
                camera.lookAt(cameraTarget);
            };
            observer = new ResizeObserver(updateSize);
            observer.observe(host);
            updateSize();
            aimCamera();
            renderer.render(scene, camera);
            if (!renderer.info.render.calls) throw new Error('WebGL could not draw the B+ tree nodes.');

            const raycaster = new THREE.Raycaster();
            const pointerNdc = new THREE.Vector2();
            const drag = { active: false, moved: false, x: 0, y: 0, startX: 0, startY: 0, pan: false };
            let lastInput = performance.now();
            resetRef.current = () => {
                cameraState.theta = 0.58;
                cameraState.phi = 0.95;
                cameraState.targetRadius = fitRadius;
                cameraTarget.copy(center);
                lastInput = 0;
            };
            const onDown = event => {
                if (event.target.closest?.('button')) return;
                drag.active = true;
                drag.moved = false;
                drag.pan = event.button === 2 || event.shiftKey || panModeRef.current;
                drag.x = drag.startX = event.clientX;
                drag.y = drag.startY = event.clientY;
                host.classList.add('is-dragging');
                host.setPointerCapture?.(event.pointerId);
            };
            const onMove = event => {
                if (!drag.active) return;
                const dx = event.clientX - drag.x;
                const dy = event.clientY - drag.y;
                drag.x = event.clientX;
                drag.y = event.clientY;
                if (Math.hypot(event.clientX - drag.startX, event.clientY - drag.startY) > 5) drag.moved = true;
                if (drag.pan) {
                    camera.updateMatrixWorld(true);
                    const right = new THREE.Vector3(1, 0, 0).applyQuaternion(camera.quaternion);
                    const up = new THREE.Vector3(0, 1, 0).applyQuaternion(camera.quaternion);
                    const rect = host.getBoundingClientRect();
                    const scale = (2 * cameraState.radius * Math.tan(THREE.MathUtils.degToRad(camera.fov / 2)) / Math.max(1, rect.height)) * 1.65;
                    cameraTarget.addScaledVector(right, -dx * scale).addScaledVector(up, dy * scale);
                } else {
                    cameraState.theta -= dx * 0.006;
                    cameraState.phi = THREE.MathUtils.clamp(cameraState.phi + dy * 0.005, 0.35, 1.5);
                }
                lastInput = performance.now();
            };
            const onUp = event => {
                if (!drag.active) return;
                drag.active = false;
                host.classList.remove('is-dragging');
                if (drag.moved || drag.pan || event.button !== 0) return;
                const rect = host.getBoundingClientRect();
                pointerNdc.set(((event.clientX - rect.left) / rect.width) * 2 - 1, -((event.clientY - rect.top) / rect.height) * 2 + 1);
                raycaster.setFromCamera(pointerNdc, camera);
                const picked = raycaster.intersectObjects(nodeMeshes, false)[0]?.object?.userData?.item;
                if (!picked) return;
                if (picked.node.has_more && !picked.node.is_leaf) expandRef.current?.(picked.path);
            };
            const onWheel = event => {
                event.preventDefault();
                cameraState.targetRadius = THREE.MathUtils.clamp(cameraState.targetRadius * Math.exp(event.deltaY * 0.001), 7, 100);
                lastInput = performance.now();
            };
            const onContextMenu = event => event.preventDefault();
            host.addEventListener('pointerdown', onDown);
            host.addEventListener('pointermove', onMove);
            host.addEventListener('pointerup', onUp);
            host.addEventListener('pointercancel', onUp);
            host.addEventListener('wheel', onWheel, { passive: false });
            host.addEventListener('contextmenu', onContextMenu);

            let previousFrame = 0;
            const animate = time => {
                if (disposed) return;
                const delta = previousFrame ? Math.min((time - previousFrame) / 1000, 0.05) : 0;
                previousFrame = time;
                if (motionRef.current && !drag.active && time - lastInput > 2200) cameraState.theta += delta * 0.022;
                cameraState.radius += (cameraState.targetRadius - cameraState.radius) * (1 - Math.exp(-delta * 8));
                nodeMeshes.forEach(mesh => {
                    const { phase, targetLeaf } = mesh.userData;
                    mesh.position.y = mesh.userData.item.y + (motionRef.current ? Math.sin(time * 0.0007 + phase) * 0.07 : 0);
                    if (targetLeaf) {
                        const pulse = motionRef.current ? 1 + Math.sin(time * 0.003 + phase) * 0.018 : 1;
                        mesh.scale.setScalar(pulse);
                    }
                });
                targetRings.forEach(ring => {
                    const pulse = motionRef.current ? 1 + Math.sin(time * 0.003 + ring.userData.phase) * 0.035 : 1;
                    ring.scale.setScalar(pulse);
                    ring.material.opacity = motionRef.current ? 0.52 + (pulse - 0.965) * 4 : 0.7;
                });
                aimCamera();
                renderer.render(scene, camera);
                frameId = requestAnimationFrame(animate);
            };
            setReady(true);
            frameId = requestAnimationFrame(animate);

            return () => {
                disposed = true;
                cancelAnimationFrame(frameId);
                observer?.disconnect();
                host.removeEventListener('pointerdown', onDown);
                host.removeEventListener('pointermove', onMove);
                host.removeEventListener('pointerup', onUp);
                host.removeEventListener('pointercancel', onUp);
                host.removeEventListener('wheel', onWheel);
                host.removeEventListener('contextmenu', onContextMenu);
                geometries.forEach(geometry => geometry.dispose());
                materials.forEach(material => material.dispose());
                textures.forEach(texture => texture.dispose());
                renderer.dispose();
                renderer.domElement.remove();
            };
        } catch (error) {
            console.error('Unable to create the 3D B+ tree scene:', error);
            observer?.disconnect();
            geometries.forEach(geometry => geometry.dispose());
            materials.forEach(material => material.dispose());
            textures.forEach(texture => texture.dispose());
            renderer?.dispose();
            renderer?.domElement.remove();
            setReady(false);
            setSceneError(error instanceof Error ? error.message : 'The 3D scene could not be drawn.');
            return undefined;
        }
    }, [treeData, treeQuery?.type, treeQuery?.key, treeQuery?.low, treeQuery?.high, selectedTable, retry]);

    return (
        <div className="bt3d-stage">
            <div className="bt3d-scene-halo bt3d-halo-one" />
            <div className="bt3d-scene-halo bt3d-halo-two" />
            <div ref={hostRef} className={`bt3d-scene-host${ready ? '' : ' is-loading'}`} aria-label="Three dimensional B plus tree scene">
                {!ready && <div className="bt3d-scene-placeholder"><p>{sceneError || `Preparing ${stats.nodes} B+ tree nodes…`}</p>{sceneError && <button type="button" className="bt3d-retry-button" onClick={() => setRetry(value => value + 1)}>Try again</button>}</div>}
            </div>
            {ready && <>
                <div className="bt3d-stage-toolbar">
                    <div className="bt3d-live-tag"><span /> LIVE INDEX</div>
                    <div className="bt3d-stage-actions">
                        <button type="button" className={`bt3d-glass-icon${panMode ? ' is-enabled' : ''}`} aria-pressed={panMode} title={panMode ? 'Drag to move the tree; click to return to orbit' : 'Click to move the tree with a drag'} onClick={() => setPanMode(value => !value)}><i className="fa-solid fa-arrows-up-down-left-right" /><span>{panMode ? 'Pan mode on' : 'Pan mode'}</span></button>
                        <button type="button" className="bt3d-glass-icon" onClick={() => setMotionOn(value => !value)}><i className={`fa-solid ${motionOn ? 'fa-wand-magic-sparkles' : 'fa-play'}`} /><span>{motionOn ? 'Motion on' : 'Motion off'}</span></button>
                        <button type="button" className="bt3d-glass-icon" onClick={() => resetRef.current?.()}><i className="fa-solid fa-arrows-rotate" /><span>Reset view</span></button>
                    </div>
                </div>
                <div className="bt3d-stage-caption"><span>Click a partial node to expand</span><span>Drag to orbit</span><span>Pan mode + drag to move</span><span>Scroll to zoom</span></div>
                <div className="bt3d-scene-stats">
                    <div><strong>{treeData?.height || stats.depth}</strong><span>HEIGHT</span></div>
                    <div><strong>{stats.nodes}</strong><span>VISIBLE NODES</span></div>
                    <div><strong>{stats.keys}</strong><span>ROUTING KEYS</span></div>
                </div>
            </>}
            <div className="bt3d-scene-badge"><i className="fa-solid fa-cube" /> THREE.JS / WEBGL</div>
        </div>
    );
}
