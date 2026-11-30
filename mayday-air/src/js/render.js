// Scene building and drawing. The cabin is built once; events, objects,
// passengers and other players are synced from the shared state every frame.
import * as THREE from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import * as L from './layout.js';
import * as TX from './textures.js';
import { OBJ_MODELS, passenger, crewMember, extinguisher, wrench, snack, crate, bag, goat as goatModel } from './models.js';
import { createParticles } from './particles.js';
import { attitude } from './sim.js';

const M = (color, o = {}) => new THREE.MeshStandardMaterial(Object.assign({ color, roughness: 0.75 }, o));

export function createRenderer(canvas) {
  const renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance' });
  renderer.setPixelRatio(Math.min(window.devicePixelRatio, 1.75));
  renderer.outputColorSpace = THREE.SRGBColorSpace;
  renderer.toneMapping = THREE.NeutralToneMapping;
  renderer.toneMappingExposure = 1.05;
  const scene = new THREE.Scene();
  scene.fog = new THREE.Fog(0xbcd3ec, 200, 1700);
  const camera = new THREE.PerspectiveCamera(75, 1, 0.05, 4000);
  camera.rotation.order = 'YXZ';
  scene.add(camera);

  const plane = new THREE.Group(); scene.add(plane);
  const sky = new THREE.Group(); scene.add(sky);

  scene.add(new THREE.HemisphereLight(0xfdfbf5, 0xbab3a6, 1.5));
  scene.add(new THREE.AmbientLight(0xffffff, 0.25));
  const sun = new THREE.DirectionalLight(0xfff1d6, 1.1); sun.position.set(-4, 8, 3); scene.add(sun);
  const fireLights = [0, 1, 2].map(() => { const l = new THREE.PointLight(0xff7a2a, 0, 7, 1.6); plane.add(l); return l; });
  const cockpitLight = new THREE.PointLight(0xdfe8ff, 1.6, 6, 1.2); cockpitLight.position.set(0, 2.2, -16.2); plane.add(cockpitLight);
  const alarmLight = new THREE.PointLight(0xff2020, 0, 30, 1.2); alarmLight.position.set(0, 2.3, -4); plane.add(alarmLight);

  // ---------------- Static cabin ----------------
  const stat = new THREE.Group();
  const B = (w, h, d, mat, x, y, z, ry = 0) => { const m = new THREE.Mesh(new THREE.BoxGeometry(w, h, d), mat); m.position.set(x, y, z); m.rotation.y = ry; stat.add(m); return m; };
  const mat = {
    wall: M(0xece8df, { roughness: 0.6 }), wallLow: M(0xd8d3c7), trim: M(0x9aa3ad, { roughness: 0.5 }), ceil: M(0xf4f2ec, { emissive: 0x6a6862 }),
    seat: M(0x24365c, { roughness: 0.85 }), seatCover: M(0xf2efe6), arm: M(0x4a4f57), metal: M(0xb4bac1, { metalness: 0.75, roughness: 0.3 }),
    dark: M(0x3c414a), cockpit: M(0x5d6572), cargo: M(0x6f7a86), rib: M(0x525b66), light: new THREE.MeshBasicMaterial({ color: 0xfff6e0 }),
    glass: new THREE.MeshBasicMaterial({ color: 0xdff1ff, transparent: true, opacity: 0.12, depthWrite: false }),
    frame: M(0xc9c4b8), orange: M(0xe8892a), red: M(0xc2271d, { roughness: 0.4 }), yellow: M(0xf2c230), hay: M(0xd9b85a, { roughness: 1 }),
    fence: M(0x8b6a3e), screen: M(0x101820, { emissive: 0x0b2030, roughness: 0.3 }),
    carpet: new THREE.MeshStandardMaterial({ map: TX.carpet(), roughness: 0.95 }),
    aisle: new THREE.MeshStandardMaterial({ map: TX.carpet(), color: 0xb46a5a, roughness: 0.95 }),
    vinyl: new THREE.MeshStandardMaterial({ map: TX.vinyl(), roughness: 0.7 }),
    metalFloor: new THREE.MeshStandardMaterial({ map: TX.metalFloor(), roughness: 0.55, metalness: 0.4 }),
    hazard: new THREE.MeshStandardMaterial({ map: TX.hazard(), roughness: 0.6 }),
  };
  mat.aisle.map.repeat.set(0.6, 12);

  // Floors.
  const floor = (x0, x1, z0, z1, m, y = 0) => { const g = new THREE.Mesh(new THREE.PlaneGeometry(x1 - x0, z1 - z0), m); g.rotation.x = -Math.PI / 2; g.position.set((x0 + x1) / 2, y, (z0 + z1) / 2); stat.add(g); };
  floor(-2.2, 2.2, L.Z_COCKPIT, 4, mat.carpet);
  floor(-0.55, 0.55, L.Z_COCKPIT, 4, mat.aisle, 0.004);
  floor(-1.6, 1.6, -18, L.Z_COCKPIT, M(0x30343c));
  floor(-2.2, 2.2, 4, L.Z_CARGO, mat.vinyl);
  floor(-2.2, 2.2, L.Z_CARGO, 16, mat.metalFloor);
  // Cargo net area outline.
  const Z = L.CARGO_ZONE;
  for (const [x0, x1, z0, z1] of [[Z.x0, Z.x1, Z.z0, Z.z0 + 0.12], [Z.x0, Z.x0 + 0.12, Z.z0, Z.z1], [Z.x1 - 0.12, Z.x1, Z.z0, Z.z1]]) floor(x0, x1, z0, z1, mat.hazard, 0.006);
  // Exit row floor stripe.
  floor(-2.2, 2.2, L.EXIT_Z - 0.5, L.EXIT_Z - 0.42, mat.yellow, 0.006);
  floor(-2.2, 2.2, L.EXIT_Z + 0.42, L.EXIT_Z + 0.5, mat.yellow, 0.006);

  // Side walls, with windows in the cabin and a door gap at the exit row.
  const windows = [];
  for (let i = 0; i < L.ROWS; i++) if (i !== L.EXIT_ROW) windows.push(L.rowZ(i) - 0.05);
  const strip = (side, z0, z1, y0, y1, gaps, m) => {
    let z = z0;
    for (const [a, b] of [...gaps].sort((p, q) => p[0] - q[0])) { if (a > z) B(0.12, y1 - y0, a - z, m, side * 2.26, (y0 + y1) / 2, (z + a) / 2); z = Math.max(z, b); }
    if (z1 > z) B(0.12, y1 - y0, z1 - z, m, side * 2.26, (y0 + y1) / 2, (z + z1) / 2);
  };
  const DOOR = [L.EXIT_Z - 0.48, L.EXIT_Z + 0.48];
  for (const s of [-1, 1]) {
    strip(s, L.Z_COCKPIT, 4, 0, 1.08, [DOOR], mat.wallLow);
    strip(s, L.Z_COCKPIT, 4, 1.08, 1.5, [DOOR, ...windows.map(w => [w - 0.17, w + 0.17])], mat.wall);
    strip(s, L.Z_COCKPIT, 4, 1.5, 1.98, [DOOR], mat.wall);
    strip(s, L.Z_COCKPIT, 4, 1.98, 2.5, [], mat.wall);
    B(0.06, 0.06, 18.5, mat.trim, s * 2.19, 1.05, (L.Z_COCKPIT + 4) / 2);
    for (const w of windows) {
      const gl = new THREE.Mesh(new THREE.PlaneGeometry(0.34, 0.42), mat.glass); gl.position.set(s * 2.24, 1.29, w); gl.rotation.y = -s * Math.PI / 2; plane.add(gl);
      B(0.03, 0.05, 0.4, mat.frame, s * 2.19, 1.06, w); B(0.03, 0.05, 0.4, mat.frame, s * 2.19, 1.52, w);
      B(0.04, 0.03, 0.2, mat.frame, s * 2.18, 1.6, w);  // window shade handle
    }
    // Galley and cargo walls (no windows).
    B(0.12, 2.5, 5, mat.wall, s * 2.26, 1.25, 6.5);
    B(0.12, 2.5, 7, mat.cargo, s * 2.26, 1.25, 12.5);
    for (let z = 9.6; z < 16; z += 1.1) B(0.12, 2.5, 0.12, mat.rib, s * 2.15, 1.25, z);
    // Cockpit walls with side windows.
    B(0.12, 1.05, 3.5, mat.cockpit, s * 1.66, 0.52, -16.25);
    B(0.12, 0.65, 3.5, mat.cockpit, s * 1.66, 2.17, -16.25);
    B(0.12, 0.8, 1.8, mat.cockpit, s * 1.66, 1.45, -15.4);
    const sw = new THREE.Mesh(new THREE.PlaneGeometry(1.7, 0.8), mat.glass); sw.position.set(s * 1.64, 1.45, -17.15); sw.rotation.y = -s * Math.PI / 2; plane.add(sw);
  }
  // Ceilings.
  const ceil = (x0, x1, z0, z1, m, y = L.CEIL) => { const g = new THREE.Mesh(new THREE.PlaneGeometry(x1 - x0, z1 - z0), m); g.rotation.x = Math.PI / 2; g.position.set((x0 + x1) / 2, y, (z0 + z1) / 2); stat.add(g); };
  ceil(-2.3, 2.3, L.Z_COCKPIT, L.Z_CARGO, mat.ceil);
  ceil(-2.3, 2.3, L.Z_CARGO, 16, mat.cargo);
  ceil(-1.7, 1.7, -18, L.Z_COCKPIT, mat.cockpit, 2.45);
  for (const s of [-1, 1]) { B(0.08, 0.02, 18, mat.light, s * 0.85, 2.49, (L.Z_COCKPIT + 3.6) / 2); B(0.06, 0.02, 4.5, mat.light, s * 1.0, 2.49, 6.5); }
  for (let z = 10; z < 16; z += 2) B(1.2, 0.03, 0.2, mat.light, 0, 2.48, z);
  // Overhead bin bodies (lids are dynamic).
  for (const b of L.BINS) {
    B(0.95, 0.6, b.len, mat.wall, b.side * 1.73, 2.17, b.z);
    B(0.97, 0.04, b.len, mat.trim, b.side * 1.73, 1.86, b.z);
  }
  // Tail and nose walls.
  B(4.6, 2.5, 0.12, mat.cargo, 0, 1.25, 16.02);
  // Cockpit partition with doorway, and the cargo partition.
  for (const s of [-1, 1]) {
    B(1.75, 2.5, 0.16, mat.wall, s * 1.375, 1.25, L.Z_COCKPIT);
    B(1.5, 2.5, 0.12, mat.cargo, s * 1.5, 1.25, L.Z_CARGO);
  }
  B(1.0, 0.45, 0.16, mat.wall, 0, 2.27, L.Z_COCKPIT);
  B(1.5, 0.4, 0.12, mat.cargo, 0, 2.3, L.Z_CARGO);
  const sign = (text, w, h, x, y, z, ry, o) => { const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshBasicMaterial({ map: TX.label(text, o) })); m.position.set(x, y, z); m.rotation.y = ry; plane.add(m); return m; };
  sign('FASTEN SEATBELT', 0.7, 0.16, 0, 2.15, L.Z_COCKPIT + 0.09, 0, { bg: '#20242c', fg: '#ffcf4a', font: 'bold 28px Arial' });
  sign('CREW ONLY', 0.5, 0.13, 0, 2.2, L.Z_CARGO - 0.07, Math.PI, { bg: '#20242c', fg: '#fff', font: 'bold 32px Arial' });
  sign('CARGO HOLD', 0.6, 0.15, 0, 2.2, L.Z_CARGO + 0.07, 0, { bg: '#f2c230', fg: '#111', font: 'bold 34px Arial' });

  // Seats (instanced).
  const seatPos = [];
  for (let i = 0; i < L.ROWS; i++) if (i !== L.EXIT_ROW) for (const x of L.SEAT_X) seatPos.push([x, L.rowZ(i)]);
  const inst = (geo, m, fn) => {
    const im = new THREE.InstancedMesh(geo, m, seatPos.length), o = new THREE.Object3D();
    seatPos.forEach(([x, z], k) => { o.position.set(x, 0, z); o.rotation.set(0, 0, 0); o.scale.set(1, 1, 1); fn(o, x, z); o.updateMatrix(); im.setMatrixAt(k, o.matrix); });
    plane.add(im); return im;
  };
  inst(new THREE.BoxGeometry(0.56, 0.14, 0.5), mat.seat, (o) => { o.position.y = 0.43; o.position.z += 0.02; });
  inst(new THREE.BoxGeometry(0.56, 0.78, 0.12), mat.seat, (o) => { o.position.y = 0.86; o.position.z += 0.29; o.rotation.x = 0.12; });
  inst(new THREE.BoxGeometry(0.42, 0.2, 0.13), mat.seatCover, (o) => { o.position.y = 1.13; o.position.z += 0.33; o.rotation.x = 0.12; });
  inst(new THREE.BoxGeometry(0.06, 0.06, 0.46), mat.arm, (o, x) => { o.position.y = 0.62; o.position.x += (Math.abs(x) > 1.4 ? -1 : 1) * Math.sign(x) * 0.31; });
  inst(new THREE.BoxGeometry(0.5, 0.36, 0.06), mat.metal, (o) => { o.position.y = 0.2; o.position.z += 0.05; });
  // Exit doors (dynamic, so they can open).
  const doors = {};
  for (const s of [-1, 1]) {
    const hinge = new THREE.Group(); hinge.position.set(s * 2.22, 0, L.EXIT_Z + 0.48); plane.add(hinge);
    const d = new THREE.Group(); hinge.add(d);
    const p = new THREE.Mesh(new THREE.BoxGeometry(0.1, 1.96, 0.96), mat.wallLow); p.position.set(0, 0.99, -0.48); d.add(p);
    const w = new THREE.Mesh(new THREE.PlaneGeometry(0.3, 0.4), new THREE.MeshBasicMaterial({ color: 0x9fc6ea })); w.position.set(-s * 0.052, 1.3, -0.48); w.rotation.y = -s * Math.PI / 2; d.add(w);
    const h = new THREE.Mesh(new THREE.BoxGeometry(0.06, 0.06, 0.36), mat.red); h.position.set(-s * 0.07, 1.0, -0.48); d.add(h);
    const lab = new THREE.Mesh(new THREE.PlaneGeometry(0.5, 0.12), new THREE.MeshBasicMaterial({ map: TX.label('EMERGENCY EXIT', { bg: '#c2271d', font: 'bold 26px Arial' }) }));
    lab.position.set(-s * 0.053, 1.62, -0.48); lab.rotation.y = -s * Math.PI / 2; d.add(lab);
    doors[s] = { hinge, open: 0 };
    sign('EXIT', 0.3, 0.12, s * 2.0, 2.1, L.EXIT_Z, -s * Math.PI / 2, { bg: '#0c7a3a', font: 'bold 40px Arial' });
  }

  // Cockpit: console, windscreen, seats, yokes, engine fire handle.
  B(3.2, 1.0, 0.75, mat.cockpit, 0, 0.5, -17.82);
  B(3.2, 0.06, 0.8, mat.dark, 0, 1.02, -17.8);
  B(3.2, 0.5, 0.2, mat.dark, 0, 2.2, -17.9);
  for (const x of [-1.25, 0, 1.25]) B(0.12, 1.0, 0.12, mat.cockpit, x, 1.5, -18.0);
  const ws = new THREE.Mesh(new THREE.PlaneGeometry(3.2, 1.0), mat.glass); ws.position.set(0, 1.5, -18.05); plane.add(ws);
  B(2.4, 0.22, 0.6, mat.dark, 0, 2.38, -16.7);  // overhead panel
  for (const st of [L.PILOT_SEAT, L.COPILOT_SEAT]) {
    B(0.6, 0.15, 0.55, mat.dark, st.x, 0.5, st.z + 0.15);
    B(0.6, 0.85, 0.14, mat.dark, st.x, 1.0, st.z + 0.42);
    B(0.12, 0.45, 0.12, mat.metal, st.x, 0.22, st.z + 0.15);
    B(0.06, 0.5, 0.06, mat.metal, st.x, 0.75, st.z - 0.7);
    B(0.36, 0.05, 0.05, mat.dark, st.x, 1.0, st.z - 0.7);
  }
  // Console screens: two decorative, one live (needles and hull).
  for (const x of [-1.1, 1.1]) { const s = B(0.5, 0.32, 0.02, mat.screen, x, 1.25, -17.42); s.rotation.x = -0.35; }
  const instC = document.createElement('canvas'); instC.width = 512; instC.height = 192;
  const instT = new THREE.CanvasTexture(instC); instT.colorSpace = THREE.SRGBColorSpace;
  const instM = new THREE.Mesh(new THREE.PlaneGeometry(1.2, 0.45), new THREE.MeshBasicMaterial({ map: instT }));
  instM.position.set(0, 1.27, -17.43); instM.rotation.x = -0.35; plane.add(instM);
  const handle = new THREE.Group(); handle.position.set(L.ENGINE_HANDLE.x, L.ENGINE_HANDLE.y, L.ENGINE_HANDLE.z); plane.add(handle);
  const handleMat = M(0xd8261c, { emissive: 0x000000, roughness: 0.4 });
  const hstem = new THREE.Mesh(new THREE.BoxGeometry(0.04, 0.12, 0.04), mat.metal); hstem.position.y = 0.02; handle.add(hstem);
  const hbar = new THREE.Mesh(new THREE.BoxGeometry(0.24, 0.05, 0.06), handleMat); hbar.position.y = 0.09; handle.add(hbar);
  sign('ENG FIRE', 0.28, 0.07, 0, 1.04, -17.05, 0, { bg: '#111', fg: '#ff4a3a', font: 'bold 40px Arial' }).rotation.x = -Math.PI / 2;

  // Galley.
  B(0.75, 1.0, 3.6, mat.metal, -1.83, 0.5, 6.8); B(0.75, 1.0, 2.7, mat.metal, 1.83, 0.5, 7.25);
  B(0.5, 0.7, 3.6, mat.wall, -1.95, 1.95, 6.8); B(0.5, 0.7, 2.7, mat.wall, 1.95, 1.95, 7.25);
  for (const z of [7.2, 8.0]) { B(0.02, 0.32, 0.5, mat.dark, -1.44, 0.6, z); B(0.02, 0.32, 0.5, mat.dark, 1.44, 0.6, z); }
  const snackBox = B(0.4, 0.44, 0.5, mat.orange, L.SNACKS.x, 1.22, L.SNACKS.z);
  sign('SNACKS', 0.36, 0.1, L.SNACKS.x + 0.205, 1.32, L.SNACKS.z, Math.PI / 2, { bg: '#e8892a', fg: '#fff', font: 'bold 44px Arial' });
  // Racks.
  for (const r of L.RACKS.ext) B(0.2, 0.03, 0.2, mat.metal, r.x, r.y - 0.015, r.z);
  B(0.3, 0.03, 0.3, mat.metal, L.RACKS.wrench[1].x, L.RACKS.wrench[1].y - 0.015, L.RACKS.wrench[1].z);
  // Electrical panels.
  const panelScreens = L.PANELS.map((p) => {
    const g = new THREE.Group(); g.position.set(p.x, p.y, p.z); g.rotation.y = Math.atan2(p.nx, p.nz); plane.add(g);
    const body = new THREE.Mesh(new THREE.BoxGeometry(0.5, 0.6, 0.08), mat.trim); g.add(body);
    const scr = new THREE.Mesh(new THREE.PlaneGeometry(0.34, 0.2), new THREE.MeshBasicMaterial({ color: 0x1f7a3a })); scr.position.set(0, 0.12, 0.042); g.add(scr);
    for (let i = 0; i < 3; i++) { const sw = new THREE.Mesh(new THREE.BoxGeometry(0.06, 0.1, 0.04), mat.dark); sw.position.set(-0.12 + i * 0.12, -0.14, 0.05); g.add(sw); }
    return scr;
  });
  // Cargo hold: goat pen, hay, straps.
  const P = L.GOAT_PEN;
  for (const z of [P.z0 + 0.05, P.z1 - 0.05]) for (const y of [0.35, 0.8]) B(1.3, 0.08, 0.05, mat.fence, (P.x0 + P.x1) / 2 + 0.05, y, z);
  for (const [x, z] of [[P.x1, P.z0 + 0.05], [P.x1, P.z1 - 0.05]]) B(0.08, 1.0, 0.08, mat.fence, x, 0.5, z);
  B(1.1, 0.05, 1.7, mat.hay, -1.6, 0.025, (P.z0 + P.z1) / 2);
  sign('GOAT (DO NOT ASK)', 0.8, 0.14, -2.18, 1.4, (P.z0 + P.z1) / 2, Math.PI / 2, { bg: '#f2c230', fg: '#111', font: 'bold 26px Arial' });
  for (let z = 12.2; z < 15.8; z += 1.2) B(4.1, 0.02, 0.06, mat.yellow, 0, 0.02, z);

  // Merge static meshes by material to keep draw calls down.
  bake(stat, plane);

  // ---------------- Outside: wings, engines, sky ----------------
  const skin = M(0xf1f3f5, { roughness: 0.45, metalness: 0.15 });
  for (const s of [-1, 1]) {
    const sh = new THREE.Shape();
    sh.moveTo(0, -7.2); sh.lineTo(s * 15, -2.2); sh.lineTo(s * 15, -0.8); sh.lineTo(0, -1.0); sh.closePath();
    const wg = new THREE.ExtrudeGeometry(sh, { depth: 0.35, bevelEnabled: false });
    wg.rotateX(Math.PI / 2);
    const wing = new THREE.Mesh(wg, skin); wing.position.set(s * 2.3, -0.05, 0); plane.add(wing);
    const eng = new THREE.Group(); eng.position.set(s * 5.6, -0.95, -5.4); plane.add(eng);
    const nac = new THREE.Mesh(new THREE.CylinderGeometry(0.85, 0.75, 3.4, 20), skin); nac.rotation.x = Math.PI / 2; eng.add(nac);
    const intake = new THREE.Mesh(new THREE.CircleGeometry(0.78, 20), M(0x22262c)); intake.position.z = -1.71; intake.rotation.y = Math.PI; eng.add(intake);
    const pyl = new THREE.Mesh(new THREE.BoxGeometry(0.25, 0.8, 2.2), skin); pyl.position.set(0, 0.7, 0.3); eng.add(pyl);
  }
  const fus = new THREE.Mesh(new THREE.CylinderGeometry(2.55, 2.55, 36, 28, 1, true), new THREE.MeshStandardMaterial({ color: 0xf1f3f5, side: THREE.BackSide, roughness: 0.5 }));
  fus.rotation.x = Math.PI / 2; fus.position.set(0, 1.0, -1); fus.scale.set(1, 1, 1); fus.visible = false; plane.add(fus);

  const skyMat = new THREE.ShaderMaterial({
    side: THREE.BackSide, depthWrite: false, fog: false,
    uniforms: {},
    vertexShader: 'varying vec3 vP; void main(){ vP = normalize(position); gl_Position = projectionMatrix * modelViewMatrix * vec4(position,1.0); }',
    fragmentShader: 'varying vec3 vP; void main(){ float h = vP.y; vec3 top = vec3(0.24,0.5,0.9); vec3 mid = vec3(0.62,0.8,0.97); vec3 low = vec3(0.86,0.9,0.93); vec3 c = h > 0.0 ? mix(mid, top, pow(h, 0.6)) : mix(mid, low, min(1.0, -h * 4.0)); gl_FragColor = vec4(c, 1.0); }',
  });
  const skyBall = new THREE.Mesh(new THREE.SphereGeometry(3000, 32, 16), skyMat); sky.add(skyBall);
  const ground = new THREE.Mesh(new THREE.PlaneGeometry(8000, 8000), new THREE.MeshLambertMaterial({ map: TX.fields() }));
  ground.rotation.x = -Math.PI / 2; ground.position.y = -700; sky.add(ground);
  const cloudTex = TX.cloud();
  const clouds = [];
  for (let i = 0; i < 70; i++) {
    const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: cloudTex, transparent: true, depthWrite: false, opacity: 0.75 + Math.random() * 0.25, fog: true }));
    const low = i < 45;
    s.position.set((Math.random() - 0.5) * 1400, low ? -140 - Math.random() * 120 : -40 + Math.random() * 140, (Math.random() - 0.5) * 2400);
    const sc = (low ? 160 : 70) + Math.random() * 120; s.scale.set(sc * 2, sc, 1);
    sky.add(s); clouds.push(s);
  }

  // ---------------- Dynamic things ----------------
  const fx = {
    fire: createParticles(plane, TX.puff(255, 190, 90), { max: 500, additive: true }),
    smoke: createParticles(plane, TX.puff(60, 60, 64), { max: 400 }),
    spray: createParticles(plane, TX.puff(255, 255, 255), { max: 500 }),
    spark: createParticles(plane, TX.puff(255, 240, 160), { max: 300, additive: true }),
    wind: createParticles(plane, TX.puff(255, 255, 255), { max: 300 }),
  };
  const flameTex = TX.flame(), bangTex = TX.bang();
  const fires = new Map();
  const makeFire = () => {
    const g = new THREE.Group();
    for (let i = 0; i < 4; i++) {
      const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: flameTex, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, color: 0xffffff }));
      s.userData.ph = Math.random() * 10; s.userData.off = [(Math.random() - 0.5) * 0.5, (Math.random() - 0.5) * 0.5];
      g.add(s);
    }
    plane.add(g); return g;
  };

  const bins = L.BINS.map((b) => {
    const pv = new THREE.Group(); pv.position.set(b.side * 1.25, 2.46, b.z); plane.add(pv);
    const lid = new THREE.Mesh(new THREE.BoxGeometry(0.04, 0.58, b.len - 0.02), M(0xe3dfd5, { roughness: 0.5 })); lid.position.y = -0.29; pv.add(lid);
    const lh = new THREE.Mesh(new THREE.BoxGeometry(0.03, 0.05, 0.2), mat.trim); lh.position.set(-b.side * 0.03, -0.5, 0); pv.add(lh);
    return { pv, open: 0 };
  });

  let paxGroups = [], paxBangs = [];
  const objMeshes = new Map();
  const avatars = new Map();
  const fpHold = new THREE.Group(); camera.add(fpHold); fpHold.position.set(0.32, -0.32, -0.55);
  let fpType = null, fpModel = null;
  const targetRing = new THREE.Mesh(new THREE.RingGeometry(0.16, 0.2, 28), new THREE.MeshBasicMaterial({ color: 0xffe36a, transparent: true, opacity: 0.85, depthTest: false, side: THREE.DoubleSide }));
  targetRing.renderOrder = 20; targetRing.visible = false; plane.add(targetRing);

  function setupFlight(pax) {
    for (const g of paxGroups) plane.remove(g);
    for (const s of paxBangs) plane.remove(s);
    paxGroups = pax.map((p) => { const g = passenger(p); g.position.set(p.x, 0.36, p.z + 0.08); plane.add(g); return g; });
    paxBangs = pax.map((p) => { const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: bangTex, depthTest: false, transparent: true })); s.scale.set(0.32, 0.32, 1); s.position.set(p.x, 1.75, p.z); s.renderOrder = 11; s.visible = false; plane.add(s); return s; });
    for (const m of objMeshes.values()) plane.remove(m);
    objMeshes.clear();
    for (const a of avatars.values()) plane.remove(a.g);
    avatars.clear();
    for (const f of fires.values()) plane.remove(f);
    fires.clear();
  }

  function resize() {
    const w = window.innerWidth, h = window.innerHeight;
    renderer.setSize(w, h, false); camera.aspect = w / h; camera.updateProjectionMatrix();
    for (const k in fx) fx[k].resize(h * renderer.getPixelRatio());
  }
  window.addEventListener('resize', resize); resize();

  // Instrument screen in the cockpit.
  let instT0 = 0;
  function drawInstruments(S) {
    const g = instC.getContext('2d'), w = instC.width, h = instC.height;
    g.fillStyle = '#081018'; g.fillRect(0, 0, w, h);
    const gauge = (cx, label, v) => {
      g.strokeStyle = '#2a4a5a'; g.lineWidth = 3; g.beginPath(); g.arc(cx, 100, 62, 0, 7); g.stroke();
      g.fillStyle = 'rgba(70,200,120,0.18)'; g.beginPath(); g.moveTo(cx, 100); g.arc(cx, 100, 60, -Math.PI / 2 - 0.6 * 1.2, -Math.PI / 2 + 0.6 * 1.2); g.fill();
      const a = -Math.PI / 2 + v * 1.2, bad = Math.abs(v) > 0.6;
      g.strokeStyle = bad ? '#ff4a3a' : '#7dffb0'; g.lineWidth = 6; g.beginPath(); g.moveTo(cx, 100); g.lineTo(cx + Math.cos(a) * 56, 100 + Math.sin(a) * 56); g.stroke();
      g.fillStyle = '#9fc6e0'; g.font = 'bold 22px Arial'; g.textAlign = 'center'; g.fillText(label, cx, 186);
    };
    gauge(90, 'PITCH', S.err[0]); gauge(w - 90, 'HEADING', S.err[1]);
    g.fillStyle = S.hp > 50 ? '#7dffb0' : S.hp > 25 ? '#ffd24a' : '#ff4a3a'; g.font = 'bold 54px Arial'; g.textAlign = 'center';
    g.fillText(Math.ceil(S.hp) + '%', w / 2, 96); g.fillStyle = '#9fc6e0'; g.font = 'bold 22px Arial'; g.fillText('HULL', w / 2, 128);
    if (S.events.some(e => e.k === 'engine') && Math.floor(performance.now() / 300) % 2) { g.fillStyle = '#ff3a2a'; g.fillText('ENGINE FIRE', w / 2, 172); }
    instT.needsUpdate = true;
  }

  // Smoothly place a remote thing from its snapshot buffer.
  function interp(o, delay = 130) {
    const buf = o.buf;
    if (!buf || !buf.length) return o;
    const at = performance.now() - delay;
    let i = buf.length - 1;
    while (i > 0 && buf[i - 1].t > at) i--;
    const b = buf[i], a = i > 0 ? buf[i - 1] : b, sp = b.t - a.t;
    const t = sp > 0 ? Math.max(0, Math.min(1, (at - a.t) / sp)) : 1;
    const ang = (p, q) => p + Math.atan2(Math.sin(q - p), Math.cos(q - p)) * t;
    return { x: a.x + (b.x - a.x) * t, y: a.y + (b.y - a.y) * t, z: a.z + (b.z - a.z) * t, ry: ang(a.ry, b.ry), yaw: b.yaw !== undefined ? ang(a.yaw, b.yaw) : 0, pitch: b.pitch, seat: b.seat, held: b.held, use: b.use, walk: Math.hypot(b.x - a.x, b.z - a.z) / Math.max(0.03, sp / 1000) };
  }

  const tmpV = new THREE.Vector3();
  function frame(v, dt) {
    const { S, me, others, pax, local } = v;
    const now = performance.now() / 1000;
    const att = attitude(S);
    sky.rotation.set(-att.pitch, 0, att.roll, 'ZXY');
    sky.position.y = att.heave * 2;
    for (const c of clouds) { c.position.z += dt * 90; if (c.position.z > 1200) { c.position.z -= 2400; c.position.x = (Math.random() - 0.5) * 1400; } }
    ground.material.map.offset.y += dt * 0.004;

    // Camera.
    const shake = S.turb * 0.025 + (v.shake || 0);
    camera.position.set(me.x + (Math.random() - 0.5) * shake, me.y + me.eye + att.heave * 0.15 + (Math.random() - 0.5) * shake, me.z + (Math.random() - 0.5) * shake);
    camera.rotation.set(me.pitch, me.yaw, -att.roll * 0.15);

    // Fires.
    const live = new Set();
    let li = 0;
    const fireList = S.events.filter(e => e.k === 'fire');
    for (const e of fireList) {
      live.add(e.id);
      let g = fires.get(e.id); if (!g) { g = makeFire(); fires.set(e.id, g); }
      g.position.set(e.x, e.y, e.z);
      const a = Math.max(0.15, e.a);
      g.children.forEach((s, i) => {
        const ph = s.userData.ph + now * (7 + i);
        const sc = (0.55 + a * 0.9) * (0.85 + Math.sin(ph) * 0.15);
        s.scale.set(sc * 0.6, sc, 1);
        s.position.set(s.userData.off[0] * a, sc * 0.45, s.userData.off[1] * a);
      });
      if (Math.random() < dt * 30 * a) fx.fire.spawn({ x: e.x + (Math.random() - 0.5) * 0.5 * a, y: e.y + 0.2, z: e.z + (Math.random() - 0.5) * 0.5 * a, vy: 1.2 + Math.random(), vx: (Math.random() - 0.5) * 0.3, vz: (Math.random() - 0.5) * 0.3, life: 0.6, size: 0.25 * (0.5 + a), grow: 0.05, color: 0xffa040 });
      if (Math.random() < dt * 14 * a) fx.smoke.spawn({ x: e.x, y: e.y + 0.8 * a + 0.3, z: e.z, vy: 0.7, vx: (Math.random() - 0.5) * 0.4, vz: (Math.random() - 0.5) * 0.4, life: 2.6, size: 0.4, grow: 1.6, alpha: 0.55, drag: 0.3 });
      if (li < 3) { const l = fireLights[li++]; l.position.set(e.x, e.y + 0.6, e.z); l.intensity = (2.5 + Math.sin(now * 23 + e.id) * 0.6) * a * 3; }
    }
    for (; li < 3; li++) fireLights[li].intensity = 0;
    for (const [id, g] of fires) if (!live.has(id)) { plane.remove(g); fires.delete(id); }

    // Sparking panels.
    const sparkSet = new Set(S.events.filter(e => e.k === 'spark').map(e => e.p));
    panelScreens.forEach((scr, i) => {
      const on = sparkSet.has(i);
      scr.material.color.setHex(on ? (Math.floor(now * 6) % 2 ? 0xff2a1a : 0x401010) : 0x1f7a3a);
      if (on && Math.random() < dt * 12) {
        const p = L.PANELS[i];
        for (let k = 0; k < 6; k++) fx.spark.spawn({ x: p.x + p.nx * 0.08, y: p.y + (Math.random() - 0.5) * 0.4, z: p.z + p.nz * 0.08, vx: p.nx * 1.5 + (Math.random() - 0.5) * 2.5, vy: Math.random() * 2, vz: p.nz * 1.5 + (Math.random() - 0.5) * 2.5, g: 6, life: 0.4 + Math.random() * 0.3, size: 0.06, grow: 0.02 });
      }
    });

    // Exit doors.
    const doorEv = S.events.find(e => e.k === 'door');
    for (const s of [-1, 1]) {
      const d = doors[s], want = doorEv && doorEv.side === s ? 1 - doorEv.prog * 0.85 : 0;
      d.open += (want - d.open) * Math.min(1, dt * 6);
      d.hinge.rotation.y = s * d.open * 1.7;
    }
    if (doorEv) {
      for (let k = 0; k < 6; k++) {
        const z = L.EXIT_Z + (Math.random() - 0.5) * 14, x = (Math.random() - 0.5) * 3.6, y = 0.2 + Math.random() * 2;
        const dx = doorEv.side * 2.3 - x, dz = L.EXIT_Z - z, d = Math.hypot(dx, dz);
        fx.wind.spawn({ x, y, z, vx: dx / d * 9, vy: (1.1 - y) * 0.5, vz: dz / d * 9, life: Math.min(0.9, d / 9), size: 0.05, grow: 0.12, alpha: 0.45 });
      }
    }
    alarmLight.intensity = (doorEv || S.events.some(e => e.k === 'engine') || S.hp < 25) ? (Math.sin(now * 8) > 0 ? 1.6 : 0) : 0;

    // Engine fire.
    const eng = S.events.find(e => e.k === 'engine');
    handleMat.emissive.setHex(eng && Math.floor(now * 4) % 2 ? 0xaa1a10 : 0x000000);
    if (eng && Math.random() < dt * 60) {
      const ex = eng.side * 5.6;
      fx.fire.spawn({ x: ex + (Math.random() - 0.5) * 1.2, y: 0.25 + Math.random() * 0.6, z: -4.2 + Math.random() * 1.5, vz: 6 + Math.random() * 4, vy: 1 + Math.random(), life: 0.6, size: 1.0, grow: 0.4, color: 0xff7a20 });
      fx.smoke.spawn({ x: ex + (Math.random() - 0.5), y: 0.6, z: -3.0, vz: 14, vy: 2.5, life: 2.5, size: 1.4, grow: 7, alpha: 0.75 });
    }

    // Overhead bins.
    const binSet = new Map(S.events.filter(e => e.k === 'bin').map(e => [e.b, e]));
    bins.forEach((b, i) => {
      const e = binSet.get(i), want = e ? 1 - e.prog : 0;
      b.open += (want - b.open) * Math.min(1, dt * 8);
      b.pv.rotation.z = -L.BINS[i].side * b.open * 1.25;
    });

    // Passengers.
    const angry = new Map(S.events.filter(e => e.k === 'pax').map(e => [e.pi, e]));
    paxGroups.forEach((g, i) => {
      const e = angry.get(i), p = pax[i];
      const torso = g.getObjectByName('torso'), aL = g.getObjectByName('armL'), aR = g.getObjectByName('armR');
      const t = now + i * 1.7;
      if (e) {
        const a = Math.min(1, e.a);
        g.position.y = 0.36 + 0.22 * a + Math.abs(Math.sin(t * 9)) * 0.04 * a;
        torso.rotation.z = Math.sin(t * 7) * 0.12 * a;
        aL.rotation.z = -0.4 - Math.abs(Math.sin(t * 8)) * 1.6 * a; aR.rotation.z = 0.4 + Math.abs(Math.sin(t * 8 + 1)) * 1.6 * a;
        paxBangs[i].visible = true;
        paxBangs[i].material.color.setRGB(1, 1 - a * 0.6, 1 - a * 0.9);
        paxBangs[i].position.y = 1.6 + 0.25 * a + Math.sin(t * 5) * 0.04;
      } else {
        g.position.y = 0.36 + att.heave * 0.3 * Math.sin(i);
        torso.rotation.z = Math.sin(t * 0.7) * 0.02 + S.turb * Math.sin(t * 9) * 0.06;
        aL.rotation.z = S.turb > 0.5 ? -1.2 : 0; aR.rotation.z = S.turb > 0.5 ? 1.2 : 0;
        paxBangs[i].visible = false;
      }
      g.getObjectByName('head').rotation.y = e ? Math.sin(t * 4) * 0.4 : Math.sin(t * 0.3) * 0.3;
    });

    // Objects.
    const seen = new Set();
    for (const o of S.objs) {
      seen.add(o.id);
      let m = objMeshes.get(o.id);
      if (!m) { m = OBJ_MODELS[o.type](); objMeshes.set(o.id, m); plane.add(m); m.userData.prev = [o.x, o.z]; }
      if (o.holder === me.id) { m.visible = false; continue; }
      m.visible = true;
      let p = local ? o : interp(o);
      const holderAv = o.holder != null && avatars.get(o.holder);
      if (holderAv) { holderAv.g.getObjectByName('hand').getWorldPosition(tmpV); p = { x: tmpV.x, y: tmpV.y - 0.2, z: tmpV.z, ry: holderAv.g.rotation.y }; }
      m.position.set(p.x, p.y, p.z); m.rotation.y = p.ry;
      if (o.type === 'ext' && !o.loose) m.rotation.y = Math.PI;
      if (o.type === 'crate') { const b = m.getObjectByName('body'); b.material.emissive.setHex(o.loose && Math.floor(now * 3) % 2 ? 0x552200 : 0); }
      if (o.type === 'goat') {
        const sp = Math.hypot(p.x - m.userData.prev[0], p.z - m.userData.prev[1]) / Math.max(dt, 1e-3);
        const legs = m.userData.legs;
        legs.forEach((l, k) => { l.rotation.x = Math.sin(now * 16 + k * Math.PI) * Math.min(0.7, sp * 0.25); });
        m.getObjectByName('head').rotation.x = Math.sin(now * 3) * 0.15;
      }
      m.userData.prev = [p.x, p.z];
    }
    for (const [id, m] of objMeshes) if (!seen.has(id)) { plane.remove(m); objMeshes.delete(id); }

    // Other players.
    const live2 = new Set();
    for (const o of others) {
      live2.add(o.id);
      let a = avatars.get(o.id);
      if (!a) { a = { g: crewMember(o.name, o.c), ph: 0 }; avatars.set(o.id, a); plane.add(a.g); }
      const p = interp(o, 120);
      a.g.position.set(p.x, p.seat ? p.y - 0.4 : p.y, p.z);
      a.g.rotation.y = p.yaw;
      const walk = Math.min(1, (p.walk || 0) / 3);
      a.ph += dt * 10 * (0.3 + walk);
      const sw = Math.sin(a.ph) * 0.7 * walk;
      a.g.getObjectByName('legL').rotation.x = p.seat ? -1.4 : sw; a.g.getObjectByName('legR').rotation.x = p.seat ? -1.4 : -sw;
      a.g.getObjectByName('armL').rotation.x = p.seat ? -0.9 : -sw * 0.8;
      a.g.getObjectByName('armR').rotation.x = p.held ? -1.2 : (p.seat ? -0.9 : sw * 0.8);
      a.g.getObjectByName('head').rotation.x = -(p.pitch || 0) * 0.5;
      if (p.use && p.held != null) {
        const ho = S.objs.find(x => x.id === p.held);
        if (ho && ho.type === 'ext') {
          a.g.getObjectByName('hand').getWorldPosition(tmpV);
          sprayFrom(tmpV.x, tmpV.y + 0.15, tmpV.z, p.yaw, p.pitch || 0, dt);
        }
      }
    }
    for (const [id, a] of avatars) if (!live2.has(id)) { plane.remove(a.g); avatars.delete(id); }

    // First-person held item.
    const held = me.held != null ? S.objs.find(o => o.id === me.held) : null;
    const ht = held ? held.type : null;
    if (ht !== fpType) {
      if (fpModel) fpHold.remove(fpModel);
      fpModel = ht ? ({ ext: extinguisher, wrench, snack, crate, bag, goat: goatModel })[ht]() : null;
      if (fpModel) {
        fpHold.add(fpModel);
        const place = { ext: [0, -0.15, 0, 0, 0.3, 0], wrench: [0, 0.02, 0, 0.3, 0.6, -0.3], snack: [0, -0.02, 0, 0.3, 0.5, 0], crate: [-0.32, -0.45, -0.35, 0, 0, 0], bag: [-0.25, -0.2, -0.15, 0, 0.3, 0], goat: [-0.3, -0.55, -0.4, 0, Math.PI / 2, 0] }[ht];
        fpModel.position.set(place[0], place[1], place[2]); fpModel.rotation.set(place[3], place[4], place[5]);
        fpModel.traverse((c) => { if (c.isMesh) { c.material = c.material.clone(); c.material.depthTest = true; } });
      }
      fpType = ht;
    }
    if (fpModel) {
      const bob = Math.sin(now * 9) * 0.01 * (me.moving ? 1 : 0.2);
      fpHold.position.set(0.32, -0.32 + bob, -0.55);
      if (ht === 'wrench') fpModel.rotation.z = me.use ? -0.3 + Math.sin(now * 18) * 0.5 : -0.3;
      if (ht === 'goat') { fpModel.userData.legs.forEach((l, k) => { l.rotation.x = Math.sin(now * 20 + k) * 0.6; }); }
      if (ht === 'ext' && me.use) {
        camera.updateMatrixWorld();
        tmpV.set(0.3, -0.12, -0.75).applyMatrix4(camera.matrixWorld);
        sprayFrom(tmpV.x, tmpV.y, tmpV.z, me.yaw, me.pitch, dt);
      }
      if (ht === 'wrench' && me.use && me.target && me.target.kind === 'spark' && Math.random() < dt * 20) {
        const p = L.PANELS[me.target.p];
        for (let k = 0; k < 3; k++) fx.spark.spawn({ x: p.x + p.nx * 0.1, y: p.y, z: p.z + p.nz * 0.1, vx: (Math.random() - 0.5) * 2, vy: Math.random() * 2, vz: (Math.random() - 0.5) * 2, g: 6, life: 0.3, size: 0.05, color: 0x9fd8ff });
      }
    }

    // Target ring.
    if (me.target && me.target.pos) {
      targetRing.visible = true;
      targetRing.position.copy(me.target.pos);
      targetRing.lookAt(camera.position);
      const s = (1 + Math.sin(now * 6) * 0.08) * Math.min(1.3, me.target.size || 1); targetRing.scale.set(s, s, 1);
    } else targetRing.visible = false;

    for (const k in fx) fx[k].update(dt);
    if (now - instT0 > 0.2) { instT0 = now; drawInstruments(S); }
    renderer.render(scene, camera);
  }

  function sprayFrom(x, y, z, yaw, pitch, dt) {
    const fx0 = -Math.sin(yaw) * Math.cos(pitch), fy0 = Math.sin(pitch), fz0 = -Math.cos(yaw) * Math.cos(pitch);
    for (let k = 0; k < Math.ceil(dt * 90); k++) {
      const sp = 5 + Math.random() * 2;
      fx.spray.spawn({ x, y, z, vx: fx0 * sp + (Math.random() - 0.5) * 1.2, vy: fy0 * sp + (Math.random() - 0.5) * 1.2, vz: fz0 * sp + (Math.random() - 0.5) * 1.2, life: 0.7, size: 0.08, grow: 0.9, alpha: 0.65, drag: 2.5 });
    }
  }

  return { renderer, scene, camera, frame, setupFlight, resize, snackBox };
}

// Merge every mesh in `src` that shares a material into one mesh in `dst`.
function bake(src, dst) {
  src.updateMatrixWorld(true);
  const byMat = new Map();
  src.traverse((m) => {
    if (!m.isMesh) return;
    const g = m.geometry.clone().applyMatrix4(m.matrixWorld);
    if (g.index) { const ng = g.toNonIndexed(); g.dispose(); byMat.set(m.material, [...(byMat.get(m.material) || []), ng]); }
    else byMat.set(m.material, [...(byMat.get(m.material) || []), g]);
  });
  for (const [mat, geos] of byMat) {
    for (const g of geos) for (const k of Object.keys(g.attributes)) if (!['position', 'normal', 'uv'].includes(k)) g.deleteAttribute(k);
    const merged = mergeGeometries(geos, false);
    if (merged) dst.add(new THREE.Mesh(merged, mat));
  }
}
