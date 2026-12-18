import React, { useEffect, useRef, useState } from 'react';
import * as THREE from 'three';
import { RoundedBoxGeometry } from 'three/addons/geometries/RoundedBoxGeometry.js';

const NODE_GAP = 4.25;
const LEVEL_GAP = 3.4;
const NODE_RADIUS = 1.52;
const QUERY_STEP_MS = 380;
const MAX_NODES = 220;
const ACTIVE_ROOT_TINT = new THREE.Color('#f5d58b');
const ACTIVE_INDEX_TINT = new THREE.Color('#c7e5f3');
const ACTIVE_LEAF_TINT = new THREE.Color('#d1f0d9');
const ACTIVE_ROOT_EMISSIVE = new THREE.Color('#c28b35');
const ACTIVE_INDEX_EMISSIVE = new THREE.Color('#5798bf');
const ACTIVE_LEAF_EMISSIVE = new THREE.Color('#62a77a');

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

function getQueryPathKeys(root, query) {
    if (!root || !query?.startedAt) return [];

    if (query.type === 'point' || query.type === 'insert') {
        const pathKeys = [];
        let node = root;
        const path = [];
        while (node) {
            pathKeys.push(path.join('.'));
            const children = getChildren(node);
            if (!children.length || node.is_leaf) break;
            const index = getKeys(node).findIndex(key => Number(query.key) < Number(key));
            const childIndex = index < 0 ? getKeys(node).length : index;
            if (!children[childIndex]) break;
            path.push(childIndex);
            node = children[childIndex];
        }
        return pathKeys;
    }

    if (query.type === 'range') {
        const pathKeys = [];
        const visit = (node, path = []) => {
            if (!node) return;
            if (node.range_match || node.range_path) pathKeys.push(path.join('.'));
            getChildren(node).forEach((child, index) => visit(child, [...path, index]));
        };
        visit(root);
        return pathKeys;
    }

    return [];
}

function makeFaceTexture(node, level, isLeaf, isRoot) {
    const canvas = document.createElement('canvas');
    canvas.width = 1024;
    canvas.height = 640;
    const ctx = canvas.getContext('2d');
    if (!ctx) throw new Error('Could not prepare the B+ tree node labels.');
    ctx.scale(4 / 3, 4 / 3);

    const keys = getKeys(node);
    const panelColor = isRoot ? 'rgba(124,84,29,.94)'
        : isLeaf ? 'rgba(45,94,69,.94)' : 'rgba(45,79,103,.94)';
    ctx.fillStyle = panelColor;
    ctx.strokeStyle = 'rgba(255,255,255,.72)';
    ctx.lineWidth = 6;
    ctx.beginPath();
    if (ctx.roundRect) ctx.roundRect(5, 5, 758, 470, 42);
    else ctx.rect(5, 5, 758, 470);
    ctx.fill();
    ctx.stroke();

    ctx.textBaseline = 'middle';
    ctx.fillStyle = '#ffffff';
    ctx.font = '700 38px Arial, sans-serif';
    ctx.fillText(isRoot ? 'ROOT NODE' : isLeaf ? 'LEAF PAGE' : 'INDEX NODE', 28, 64);
    ctx.textAlign = 'right';
    ctx.fillStyle = 'rgba(255,255,255,.86)';
    ctx.font = '700 32px Arial, sans-serif';
    ctx.fillText(`LEVEL ${level}`, 740, 64);
    ctx.textAlign = 'left';

    const shownKeys = keys.slice(0, 3);
    shownKeys.forEach((key, index) => {
        const x = 24 + index * 238;
        ctx.fillStyle = 'rgba(255,255,255,.94)';
        ctx.beginPath();
        if (ctx.roundRect) ctx.roundRect(x, 122, 220, 194, 24);
        else ctx.rect(x, 122, 220, 194);
        ctx.fill();
        ctx.fillStyle = '#263746';
        ctx.font = '700 58px Arial, sans-serif';
        ctx.textAlign = 'center';
        ctx.fillText(String(key), x + 110, 219, 204);
    });
    ctx.textAlign = 'left';
    ctx.fillStyle = 'rgba(255,255,255,.9)';
    ctx.font = '600 30px Arial, sans-serif';
    ctx.fillText(isLeaf
        ? `Records: ${Array.isArray(node.values) ? node.values.length : keys.length}`
        : `Child pointers: ${getChildren(node).length || '…'}`, 28, 402);

    const texture = new THREE.CanvasTexture(canvas);
    texture.colorSpace = THREE.SRGBColorSpace;
    texture.magFilter = THREE.LinearFilter;
    return texture;
}

export default function BPlusTreeScene({ treeData, treeQuery, onExpandTreeNode, selectedTable }) {
    const hostRef = useRef(null);
    const resetRef = useRef(null);
    const [motionOn, setMotionOn] = useState(true);
    const [ready, setReady] = useState(false);
    const [sceneError, setSceneError] = useState('');
    const [retry, setRetry] = useState(0);
    const [nodeShape, setNodeShape] = useState('sphere');
    const motionRef = useRef(motionOn);
    const expandRef = useRef(onExpandTreeNode);
    motionRef.current = motionOn;
    expandRef.current = onExpandTreeNode;

    const nodes = treeData?.root ? makeLayout(treeData.root) : [];
    const queryPathKeys = getQueryPathKeys(treeData?.root, treeQuery);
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
            const nodeVerticalEdge = nodeShape === 'block' ? 1.275 : NODE_RADIUS;
            const leafHalfWidth = nodeShape === 'block' ? 1.725 : NODE_RADIUS;
            const leafHalfDepth = nodeShape === 'block' ? 0.61 : NODE_RADIUS;
            const byPath = new Map(nodes.map(item => [item.pathKey, item]));
            const tubeMaterial = new THREE.MeshStandardMaterial({ color: '#9b7954', roughness: 0.4, metalness: 0.04 });
            const leafMaterial = new THREE.MeshStandardMaterial({ color: '#4b9b8b', roughness: 0.42, metalness: 0.03 });
            materials.push(tubeMaterial, leafMaterial);

            nodes.forEach(item => {
                item.children.forEach((_, index) => {
                    const child = byPath.get([...item.path, index].join('.'));
                    if (!child) return;
                    const curve = new THREE.QuadraticBezierCurve3(
                        new THREE.Vector3(item.x, item.y - nodeVerticalEdge, item.z),
                        new THREE.Vector3((item.x + child.x) / 2, (item.y + child.y) / 2, 0.18),
                        new THREE.Vector3(child.x, child.y + nodeVerticalEdge, child.z)
                    );
                    const geometry = new THREE.TubeGeometry(curve, 18, 0.075, 8, false);
                    geometries.push(geometry);
                    group.add(new THREE.Mesh(geometry, tubeMaterial));
                });
            });

            // B+ tree leaves also have next-leaf pointers for efficient range scans.
            const leaves = nodes.filter(item => item.node.is_leaf || !item.children.length).sort((a, b) => a.x - b.x);
            leaves.slice(0, -1).forEach((item, index) => {
                const next = leaves[index + 1];
                const start = new THREE.Vector3(item.x + leafHalfWidth * 0.78, item.y - nodeVerticalEdge * 0.4, item.z + leafHalfDepth * 0.45);
                const end = new THREE.Vector3(next.x - leafHalfWidth * 0.78, next.y - nodeVerticalEdge * 0.4, next.z + leafHalfDepth * 0.45);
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

            const queryPathIndex = new Map(queryPathKeys.map((pathKey, index) => [pathKey, index]));
            const queryAnimationStartedAt = performance.now();
            const sphereGeometry = new THREE.SphereGeometry(NODE_RADIUS, 40, 32);
            const blockGeometry = new RoundedBoxGeometry(3.45, 2.55, 1.22, 5, 0.18);
            const flatLabelGeometry = new THREE.PlaneGeometry(2.95, 1.82);
            const labelPatchGeometry = new THREE.SphereGeometry(
                NODE_RADIUS * 1.018, 40, 28,
                Math.PI / 2 - 1.05, 2.1,
                Math.PI / 2 - 0.6, 1.2
            );
            geometries.push(sphereGeometry, blockGeometry, flatLabelGeometry, labelPatchGeometry);

            nodes.forEach((item, index) => {
                const leaf = Boolean(item.node.is_leaf || (!item.children.length && !item.node.has_more));
                const root = item.level === 0;
                const stepIndex = queryPathIndex.has(item.pathKey) ? queryPathIndex.get(item.pathKey) : -1;
                const baseColor = new THREE.Color(root ? '#e8c37b' : leaf ? '#b5dfc3' : '#a9c8dc');
                const activeTint = root ? ACTIVE_ROOT_TINT : leaf ? ACTIVE_LEAF_TINT : ACTIVE_INDEX_TINT;
                const activeEmissive = root ? ACTIVE_ROOT_EMISSIVE : leaf ? ACTIVE_LEAF_EMISSIVE : ACTIVE_INDEX_EMISSIVE;
                const texture = makeFaceTexture(item.node, item.level, leaf, root);
                textures.push(texture);
                const boxMaterial = new THREE.MeshPhysicalMaterial({
                    color: baseColor,
                    roughness: 0.27,
                    metalness: 0.025,
                    clearcoat: 0.82,
                    clearcoatRoughness: 0.18
                });
                const mesh = new THREE.Mesh(nodeShape === 'sphere' ? sphereGeometry : blockGeometry, boxMaterial);
                mesh.position.set(item.x, item.y, item.z);
                mesh.userData = { path: item.path, item, stepIndex, baseColor, activeTint, activeEmissive, phase: index * 0.7 };
                group.add(mesh);
                nodeMeshes.push(mesh);
                materials.push(boxMaterial);

                const faceMaterial = new THREE.MeshBasicMaterial({ map: texture, transparent: true, depthWrite: false, toneMapped: false, side: THREE.DoubleSide });
                materials.push(faceMaterial);
                const label = new THREE.Mesh(nodeShape === 'sphere' ? labelPatchGeometry : flatLabelGeometry, faceMaterial);
                if (nodeShape === 'block') label.position.z = 0.62;
                mesh.add(label);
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
                drag.pan = event.button === 2 || event.shiftKey;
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
                    const right = new THREE.Vector3().setFromMatrixColumn(camera.matrix, 0);
                    const up = new THREE.Vector3().setFromMatrixColumn(camera.matrix, 1);
                    const scale = cameraState.radius * 0.0015;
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
                const queryElapsed = time - queryAnimationStartedAt;
                const animationFinished = queryPathKeys.length === 0 || queryElapsed >= queryPathKeys.length * QUERY_STEP_MS;
                const activeCount = queryPathKeys.length === 0 ? 0 : Math.min(queryPathKeys.length, Math.floor(Math.max(0, queryElapsed) / QUERY_STEP_MS) + 1);
                const currentStep = animationFinished ? -1 : Math.min(queryPathKeys.length - 1, Math.floor(Math.max(0, queryElapsed) / QUERY_STEP_MS));
                nodeMeshes.forEach(mesh => {
                    const { phase, stepIndex, baseColor, activeTint, activeEmissive } = mesh.userData;
                    const active = stepIndex >= 0 && stepIndex < activeCount;
                    const isCurrent = active && stepIndex === currentStep;
                    const pulse = isCurrent
                        ? 0.5 + 0.5 * Math.sin(time * 0.012)
                        : 0.5 + 0.5 * Math.sin(time * 0.004 + phase);
                    const glow = active ? (isCurrent ? 0.38 + pulse * 0.85 : 0.18 + pulse * 0.3) : 0;
                    mesh.scale.setScalar(active ? 1 + (isCurrent ? pulse * 0.055 : pulse * 0.018) : 1);
                    mesh.material.color.copy(baseColor).lerp(activeTint, active ? (isCurrent ? 0.48 + pulse * 0.28 : 0.2) : 0);
                    mesh.material.emissive.copy(activeEmissive);
                    mesh.material.emissiveIntensity = glow;
                    mesh.position.y = mesh.userData.item.y + (motionRef.current ? Math.sin(time * 0.0007 + phase) * 0.07 : 0);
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
    }, [treeData, treeQuery?.type, treeQuery?.key, treeQuery?.low, treeQuery?.high, treeQuery?.startedAt, selectedTable, retry, nodeShape]);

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
                        <div className="bt3d-shape-switch" role="group" aria-label="Node shape">
                            <button type="button" aria-pressed={nodeShape === 'sphere'} onClick={() => setNodeShape('sphere')}>Spheres</button>
                            <button type="button" aria-pressed={nodeShape === 'block'} onClick={() => setNodeShape('block')}>Blocks</button>
                        </div>
                        <button type="button" className="bt3d-glass-icon" onClick={() => setMotionOn(value => !value)}><i className={`fa-solid ${motionOn ? 'fa-wand-magic-sparkles' : 'fa-play'}`} /><span>{motionOn ? 'Motion on' : 'Motion off'}</span></button>
                        <button type="button" className="bt3d-glass-icon" onClick={() => resetRef.current?.()}><i className="fa-solid fa-arrows-rotate" /><span>Reset view</span></button>
                    </div>
                </div>
                <div className="bt3d-stage-caption"><span>Click a partial node to expand</span><span>Drag to orbit</span><span>Scroll to zoom</span></div>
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
