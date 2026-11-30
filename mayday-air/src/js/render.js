// Three.js scene: cabin, lighting, objects, passengers, crew, particles, HUD
import * as THREE from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import * as L from './layout.js';
import * as TX from './textures.js';
import { OBJ_MODELS, passenger, crewMember, CREW_COLORS } from './models.js';
import { createEffects } from './particles.js';
import { attitude } from './sim.js';

const M = (color, rough = 0.75, metal = 0, emissiveHex = 0, emissiveIntensity = 0) =>
  new THREE.MeshStandardMaterial({ color, roughness: rough, metalness: metal,
    emissive: emissiveHex, emissiveIntensity });
const B = (w, h, d) => new THREE.BoxGeometry(w, h, d);
const mesh = (geo, mat) => new THREE.Mesh(geo, mat);

export function createRenderer(canvas) {
  const renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance' });
  renderer.setPixelRatio(Math.min(window.devicePixelRatio, 1.5));
  renderer.outputColorSpace = THREE.SRGBColorSpace;
  renderer.toneMapping = THREE.NeutralToneMapping;
  renderer.toneMappingExposure = 1.08;
  renderer.shadowMap.enabled = false; // shadows too expensive on school laptops

  const scene = new THREE.Scene();
  scene.fog = new THREE.Fog(0xc5daf2, 200, 1800);
  const camera = new THREE.PerspectiveCamera(78, 1, 0.04, 3000);
  camera.rotation.order = 'YXZ';
  scene.add(camera);

  // ---- Groups ----
  const plane = new THREE.Group(); scene.add(plane);
  const sky = new THREE.Group(); scene.add(sky);

  // ---- Lighting ----
  const hemi = new THREE.HemisphereLight(0xfdfcf5, 0xbfb8a8, 1.6); scene.add(hemi);
  const ambient = new THREE.AmbientLight(0xffffff, 0.3); scene.add(ambient);
  const sun = new THREE.DirectionalLight(0xfff2d6, 1.2); sun.position.set(-5, 10, 4); scene.add(sun);

  const fireLights = [0, 1, 2, 3].map(() => { const l = new THREE.PointLight(0xff8030, 0, 8, 1.8); plane.add(l); return l; });
  const cockpitLight = new THREE.PointLight(0xddeeff, 1.8, 7, 1.5); cockpitLight.position.set(0, 2.2, -16.2); plane.add(cockpitLight);
  const alarmLight = new THREE.PointLight(0xff2828, 0, 32, 1.4); alarmLight.position.set(0, 2.4, -2); plane.add(alarmLight);
  const galleyLight = new THREE.PointLight(0xfff0cc, 1.0, 5, 2); galleyLight.position.set(-1.6, 2.1, 1.5); plane.add(galleyLight);

  // ---- Materials ----
  const mat = {
    wall:     M(0xeae5dc, 0.65),
    wallLow:  M(0xd5d0c4, 0.75),
    trim:     M(0x9aa3ad, 0.5, 0.2),
    ceil:     M(0xf3f1ec, 0.6, 0, 0x706860, 0.6),
    seat:     M(0x24375c, 0.9),
    seatBack: M(0xf0ece0, 0.8),
    arm:      M(0x4a5060, 0.7),
    metal:    M(0xb0b8c0, 0.3, 0.8),
    dark:     M(0x3c424a, 0.9),
    cockpit:  M(0x5a6270, 0.8),
    cargo:    M(0x6a7580, 0.85),
    rib:      M(0x505a66, 0.7),
    light:    new THREE.MeshBasicMaterial({ color: 0xfff4d8 }),
    glass:    new THREE.MeshBasicMaterial({ color: 0xd0e8ff, transparent: true, opacity: 0.14, depthWrite: false }),
    frame:    M(0xc5c0b4, 0.6),
    orange:   M(0xe8902a),
    red:      M(0xbe2520, 0.4),
    yellow:   M(0xf0c220),
    hay:      M(0xd8b458, 1),
    fence:    M(0x8a6840, 0.9),
    screen:   M(0x0e1820, 0.3, 0, 0x0a2030, 0.8),
    carpet:   new THREE.MeshStandardMaterial({ map: TX.carpet(), roughness: 0.95 }),
    aisle:    new THREE.MeshStandardMaterial({ map: TX.carpet(), color: 0xad6252, roughness: 0.95 }),
    vinyl:    new THREE.MeshStandardMaterial({ map: TX.vinyl(), roughness: 0.7 }),
    metalFloor: new THREE.MeshStandardMaterial({ map: TX.metalFloor(), roughness: 0.5, metalness: 0.45 }),
    hazard:   new THREE.MeshStandardMaterial({ map: TX.hazard(), roughness: 0.65 }),
    sky:      new THREE.MeshBasicMaterial({ color: 0x7ab8f0, side: THREE.BackSide }),
    cloud:    M(0xffffff, 1),
    snack_rack: M(0xd0a040),
  };
  mat.aisle.map.repeat.set(0.6, 14);

  // ---- Helper: add box to group ----
  function bx(group, w, h, d, m, x, y, z, ry = 0) {
    const mk = mesh(B(w, h, d), m); mk.position.set(x, y, z); if (ry) mk.rotation.y = ry; group.add(mk); return mk;
  }
  function fl(group, x0, x1, z0, z1, m, y = 0) {
    const mk = mesh(new THREE.PlaneGeometry(x1 - x0, z1 - z0), m);
    mk.rotation.x = -Math.PI / 2; mk.position.set((x0 + x1) / 2, y, (z0 + z1) / 2); group.add(mk);
  }

  // ---- Static cabin geometry ----
  const stat = new THREE.Group(); plane.add(stat);

  // Floors.
  fl(stat, -2.2, 2.2, L.Z_COCKPIT, L.Z_GALLEY, mat.carpet);
  fl(stat, -0.55, 0.55, L.Z_COCKPIT, L.Z_GALLEY, mat.aisle, 0.005);
  fl(stat, -1.8, 1.8, -18.5, L.Z_COCKPIT, M(0x2c3038));
  fl(stat, -2.2, 2.2, L.Z_GALLEY, L.Z_CARGO, mat.vinyl);
  fl(stat, -2.2, 2.2, L.Z_CARGO, 16.2, mat.metalFloor);
  // Cargo net outline.
  const Z = L.CARGO_ZONE;
  for (const [x0, x1, z0, z1] of [[Z.x0, Z.x1, Z.z0, Z.z0 + 0.1], [Z.x0, Z.x0 + 0.1, Z.z0, Z.z1], [Z.x1 - 0.1, Z.x1, Z.z0, Z.z1]])
    fl(stat, x0, x1, z0, z1, mat.hazard, 0.007);
  // Exit row stripe.
  fl(stat, -2.2, 2.2, L.EXIT_Z - 0.52, L.EXIT_Z - 0.44, mat.yellow, 0.007);
  fl(stat, -2.2, 2.2, L.EXIT_Z + 0.44, L.EXIT_Z + 0.52, mat.yellow, 0.007);

  // Ceilings.
  fl(stat, -2.3, 2.3, L.Z_COCKPIT, L.Z_CARGO, mat.ceil, L.CEIL);
  fl(stat, -2.3, 2.3, L.Z_CARGO, 16.3, mat.cargo, L.CEIL);
  fl(stat, -1.7, 1.7, -18.5, L.Z_COCKPIT, mat.cockpit, 2.46);

  // Side walls with windows.
  const windows = [];
  for (let i = 0; i < L.ROWS; i++) if (i !== L.EXIT_ROW) windows.push(L.rowZ(i));
  function strip(side, z0, z1, y0, y1, gaps, m) {
    let z = z0;
    for (const [a, b] of [...gaps].sort((p, q) => p[0] - q[0])) {
      if (a > z) bx(stat, 0.11, y1 - y0, a - z, m, side * 2.26, (y0 + y1) / 2, (z + a) / 2);
      z = Math.max(z, b);
    }
    if (z1 > z) bx(stat, 0.11, y1 - y0, z1 - z, m, side * 2.26, (y0 + y1) / 2, (z + z1) / 2);
  }
  const DOOR_GAP = [L.EXIT_Z - 0.5, L.EXIT_Z + 0.5];
  for (const s of [-1, 1]) {
    strip(s, L.Z_COCKPIT, L.Z_GALLEY, 0, 1.08, [DOOR_GAP], mat.wallLow);
    strip(s, L.Z_COCKPIT, L.Z_GALLEY, 1.08, 1.5, [DOOR_GAP, ...windows.map(w => [w - 0.19, w + 0.19])], mat.wall);
    strip(s, L.Z_COCKPIT, L.Z_GALLEY, 1.5, 2.0, [DOOR_GAP], mat.wall);
    strip(s, L.Z_COCKPIT, L.Z_GALLEY, 2.0, 2.52, [], mat.wall);
    bx(stat, 0.055, 0.055, L.Z_GALLEY - L.Z_COCKPIT, mat.trim, s * 2.19, 1.06, (L.Z_COCKPIT + L.Z_GALLEY) / 2);
    // Window glass + frames.
    for (const w of windows) {
      const gl = mesh(new THREE.PlaneGeometry(0.36, 0.44), mat.glass);
      gl.position.set(s * 2.24, 1.3, w); gl.rotation.y = -s * Math.PI / 2; plane.add(gl);
      bx(stat, 0.03, 0.055, 0.42, mat.frame, s * 2.19, 1.08, w);
      bx(stat, 0.03, 0.055, 0.42, mat.frame, s * 2.19, 1.52, w);
    }
    // Galley & cargo walls.
    bx(stat, 0.11, 2.52, L.Z_CARGO - L.Z_GALLEY, mat.wall, s * 2.26, 1.26, (L.Z_GALLEY + L.Z_CARGO) / 2);
    bx(stat, 0.11, 2.52, 16.3 - L.Z_CARGO, mat.cargo, s * 2.26, 1.26, (L.Z_CARGO + 16.3) / 2);
    for (let z = L.Z_CARGO + 0.9; z < 15.8; z += 1.1) bx(stat, 0.11, 2.52, 0.11, mat.rib, s * 2.15, 1.26, z);
    // Cockpit side walls.
    bx(stat, 0.11, 1.0, 3.6, mat.cockpit, s * 1.66, 0.52, -16.3);
    bx(stat, 0.11, 0.65, 3.6, mat.cockpit, s * 1.66, 2.18, -16.3);
    bx(stat, 0.11, 0.78, 1.8, mat.cockpit, s * 1.66, 1.46, -15.5);
    // Cockpit side window.
    const sw = mesh(new THREE.PlaneGeometry(1.6, 0.76), mat.glass);
    sw.position.set(s * 1.64, 1.46, -17.1); sw.rotation.y = -s * Math.PI / 2; plane.add(sw);
  }
  // Tail, nose, cockpit partition, cargo partition.
  bx(stat, 4.6, 2.52, 0.11, mat.cargo, 0, 1.26, 16.2);
  for (const s of [-1, 1]) {
    bx(stat, 1.72, 2.52, 0.14, mat.wall, s * 1.38, 1.26, L.Z_COCKPIT);
    bx(stat, 1.52, 2.52, 0.11, mat.cargo, s * 1.52, 1.26, L.Z_CARGO);
  }
  bx(stat, 1.0, 0.44, 0.14, mat.wall, 0, 2.28, L.Z_COCKPIT);
  bx(stat, 1.5, 0.4, 0.11, mat.cargo, 0, 2.3, L.Z_CARGO);

  // Ceiling light strips.
  for (const s of [-1, 1]) {
    bx(stat, 0.09, 0.025, L.Z_GALLEY - L.Z_COCKPIT, mat.light, s * 0.84, 2.49, (L.Z_COCKPIT + L.Z_GALLEY) / 2);
    bx(stat, 0.07, 0.025, 4.5, mat.light, s * 1.0, 2.49, (L.Z_GALLEY + L.Z_CARGO) / 2);
  }
  for (let z = L.Z_CARGO + 0.5; z < 16; z += 2.2) bx(stat, 1.4, 0.025, 0.2, mat.light, 0, 2.49, z);

  // Overhead bin bodies.
  for (const b of L.BINS) {
    bx(stat, 0.98, 0.62, b.len, mat.wall, b.side * 1.74, 2.17, b.z);
    bx(stat, 1.0, 0.04, b.len, mat.trim, b.side * 1.74, 1.86, b.z);
  }

  // Galley counter.
  bx(stat, 0.5, 0.9, 1.4, mat.vinyl, -2.0, 0.45, 2.0);
  bx(stat, 0.52, 0.04, 1.42, mat.metal, -2.0, 0.92, 2.0);
  // Snack rack.
  bx(stat, 0.2, 0.3, 0.14, mat.snack_rack, L.SNACKS.x, L.SNACKS.y, L.SNACKS.z);

  // Cockpit: big windscreen frame + console.
  bx(stat, 3.1, 0.14, 0.4, mat.cockpit, 0, 1.6, -18.1);
  bx(stat, 3.1, 1.3, 0.1, mat.cockpit, 0, 0.9, -18.4);
  const wind = mesh(new THREE.PlaneGeometry(2.6, 1.2), mat.glass);
  wind.position.set(0, 1.6, -18.42); plane.add(wind);
  bx(stat, 3.1, 0.65, 0.4, mat.cockpit, 0, 2.3, -18.1);
  // Instrument console.
  bx(stat, 2.6, 0.5, 0.5, mat.cockpit, 0, 1.0, -17.5);
  bx(stat, 2.6, 0.04, 0.5, mat.metal, 0, 1.26, -17.5);
  // Pilot seat (static).
  bx(stat, 0.56, 0.12, 0.5, mat.seat, L.PILOT_SEAT.x, 0.42, L.PILOT_SEAT.z + 0.02);
  bx(stat, 0.56, 0.78, 0.1, mat.seat, L.PILOT_SEAT.x, 0.86, L.PILOT_SEAT.z + 0.26);
  bx(stat, 0.46, 0.18, 0.11, mat.seatBack, L.PILOT_SEAT.x, 1.14, L.PILOT_SEAT.z + 0.3);

  // Gauge screens.
  const gauges = [];
  for (let i = 0; i < 2; i++) {
    const gm = mesh(new THREE.PlaneGeometry(0.3, 0.26), new THREE.MeshBasicMaterial({ map: TX.gaugeTexture() }));
    gm.position.set((i - 0.5) * 0.38, 1.18, -17.44); gm.rotation.x = 0.4; plane.add(gm);
    gauges.push(gm);
  }
  // The gauge needles (dynamic, updated each frame).
  const needleGeo = B(0.015, 0.1, 0.015);
  const needleMat = new THREE.MeshBasicMaterial({ color: 0xff3030 });
  const needles = gauges.map((g, i) => {
    const n = mesh(needleGeo, needleMat);
    n.position.set(g.position.x, g.position.y + 0.04, g.position.z - 0.01);
    n.rotation.x = 0.4;
    plane.add(n);
    return n;
  });

  // Passenger seats (instanced).
  const seatPos = [];
  for (let i = 0; i < L.ROWS; i++) if (i !== L.EXIT_ROW) for (const x of L.SEAT_X) seatPos.push([x, L.rowZ(i)]);
  function inst(geo, m, fn) {
    const im = new THREE.InstancedMesh(geo, m, seatPos.length), o = new THREE.Object3D();
    seatPos.forEach(([x, z], k) => { o.position.set(x, 0, z); o.rotation.set(0, 0, 0); o.scale.set(1, 1, 1); fn(o, x, z); o.updateMatrix(); im.setMatrixAt(k, o.matrix); });
    plane.add(im);
  }
  inst(B(0.56, 0.12, 0.5), mat.seat, (o) => { o.position.y = 0.43; o.position.z += 0.02; });
  inst(B(0.56, 0.78, 0.11), mat.seat, (o) => { o.position.y = 0.86; o.position.z += 0.28; o.rotation.x = 0.1; });
  inst(B(0.44, 0.18, 0.11), mat.seatBack, (o) => { o.position.y = 1.14; o.position.z += 0.33; o.rotation.x = 0.1; });
  inst(B(0.055, 0.055, 0.46), mat.arm, (o, x) => { o.position.y = 0.62; o.position.x += (Math.abs(x) > 1.4 ? -1 : 1) * Math.sign(x) * 0.3; });
  inst(B(0.5, 0.36, 0.055), mat.metal, (o) => { o.position.y = 0.2; o.position.z += 0.04; });

  // Engine fire handle.
  bx(plane, 0.055, 0.22, 0.055, mat.red, L.ENGINE_HANDLE.x, L.ENGINE_HANDLE.y, L.ENGINE_HANDLE.z);

  // Signs.
  function sign(text, w, h, x, y, z, ry, opts) {
    const m = mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshBasicMaterial({ map: TX.label(text, opts) }));
    m.position.set(x, y, z); m.rotation.y = ry; plane.add(m);
  }
  sign('FASTEN SEATBELT', 0.72, 0.16, 0, 2.15, L.Z_COCKPIT + 0.08, 0, { bg: '#1e2230', fg: '#ffcf3a', font: 'bold 28px Arial' });
  sign('CREW ONLY', 0.5, 0.13, 0, 2.2, L.Z_CARGO - 0.07, Math.PI, { bg: '#1e2230', fg: '#fff' });
  sign('CARGO', 0.44, 0.13, 0, 2.2, L.Z_CARGO + 0.07, 0, { bg: '#f2c230', fg: '#111', font: 'bold 34px Arial' });
  sign('GALLEY', 0.4, 0.12, -2.04, 1.8, L.Z_GALLEY - 0.08, Math.PI / 2, { bg: '#1e2230', fg: '#ccc' });
  for (const s of [-1, 1]) sign('EXIT', 0.28, 0.11, s * 2.0, 2.1, L.EXIT_Z, -s * Math.PI / 2, { bg: '#0c7a3a', font: 'bold 40px Arial' });

  // ---- Dynamic door meshes ----
  const doors = {};
  for (const s of [-1, 1]) {
    const hinge = new THREE.Group(); hinge.position.set(s * 2.21, 0, L.EXIT_Z + 0.5); plane.add(hinge);
    const dg = new THREE.Group(); hinge.add(dg);
    const dp = mesh(B(0.1, 1.98, 1.0), mat.wallLow); dp.position.set(0, 0.99, -0.5); dg.add(dp);
    const dgl = mesh(new THREE.PlaneGeometry(0.3, 0.42), new THREE.MeshBasicMaterial({ color: 0x9fd4f0 }));
    dgl.position.set(-s * 0.052, 1.3, -0.5); dgl.rotation.y = -s * Math.PI / 2; dg.add(dgl);
    const dh = mesh(B(0.055, 0.055, 0.34), mat.red); dh.position.set(-s * 0.07, 1.0, -0.5); dg.add(dh);
    doors[s] = { hinge, dg, open: 0 };
  }

  // ---- Bin lid meshes (dynamic) ----
  const binLids = L.BINS.map(b => {
    const lh = new THREE.Group(); lh.position.set(b.side * 2.0, 2.3, b.z); plane.add(lh);
    const lid = mesh(B(0.78, 0.04, b.len), M(0xd4cfc4, 0.7)); lid.position.set(-b.side * 0.4, 0, 0); lh.add(lid);
    return { lh, open: 0 };
  });

  // ---- Sky ----
  const skyDome = mesh(new THREE.SphereGeometry(1200, 8, 5), mat.sky); sky.add(skyDome);
  const clouds = [];
  for (let i = 0; i < 20; i++) {
    const cg = new THREE.Group();
    const a = Math.random() * Math.PI * 2, r = 300 + Math.random() * 600;
    cg.position.set(Math.cos(a) * r, -60 + Math.random() * 50, Math.sin(a) * r);
    for (let j = 0; j < 4 + Math.floor(Math.random() * 4); j++) {
      const cm = mesh(new THREE.SphereGeometry(20 + Math.random() * 30, 5, 4), mat.cloud);
      cm.position.set((Math.random() - 0.5) * 60, (Math.random() - 0.5) * 15, (Math.random() - 0.5) * 60); cg.add(cm);
    }
    sky.add(cg); clouds.push(cg);
  }

  // ---- Dynamic object pool ----
  const objMeshes = new Map();  // id -> { group, type }
  const paxMeshes = [];
  const crewMeshes = [];
  let effects = null;

  // ---- Cockpit fire panel indicator (above engine handle) ----
  const fireHandleGlow = new THREE.PointLight(0xff4020, 0, 2.5, 2);
  fireHandleGlow.position.set(L.ENGINE_HANDLE.x, L.ENGINE_HANDLE.y + 0.3, L.ENGINE_HANDLE.z); plane.add(fireHandleGlow);

  // ---- Sparking panel overlay meshes ----
  const sparkGlow = L.PANELS.map((p) => {
    const g = new THREE.PointLight(0x80aaff, 0, 1.8, 2.2); g.position.set(p.x, p.y, p.z); plane.add(g); return g;
  });

  // ---- Door wind arrows (3 per door, animated) ----
  const windArrows = [];
  for (const s of [-1, 1]) {
    for (let k = 0; k < 4; k++) {
      const a = mesh(new THREE.ConeGeometry(0.07, 0.3, 4), new THREE.MeshBasicMaterial({ color: 0xaaeeFF, transparent: true, opacity: 0, depthWrite: false }));
      a.position.set(s * (1.0 + Math.random() * 0.8), 0.5 + Math.random() * 1.5, L.EXIT_Z - 0.5 - Math.random() * 2);
      a.rotation.z = s * Math.PI / 2; a.userData = { s, k, phase: Math.random() * Math.PI * 2 }; plane.add(a);
      windArrows.push(a);
    }
  }

  // ---- Resize handler ----
  function resize() {
    const w = canvas.clientWidth, h = canvas.clientHeight || 1;
    renderer.setSize(w, h, false);
    camera.aspect = w / h; camera.updateProjectionMatrix();
  }
  new ResizeObserver(resize).observe(canvas); resize();

  // ---- Setup per flight ----
  function setupFlight(paxArr) {
    // Clear old.
    for (const { group } of objMeshes.values()) plane.remove(group);
    objMeshes.clear();
    for (const m of paxMeshes) plane.remove(m); paxMeshes.length = 0;
    for (const m of crewMeshes) plane.remove(m); crewMeshes.length = 0;
    if (effects) { effects.dispose(); effects = null; }
    effects = createEffects(plane);

    // Passengers.
    for (let i = 0; i < paxArr.length; i++) {
      const pm = passenger(i);
      pm.position.set(paxArr[i].x, 0, paxArr[i].z);
      plane.add(pm); paxMeshes.push(pm);
    }
  }

  // ---- Draw frame ----
  let cloudT = 0;
  function draw(S, me, pax, remotes, crewList, dt) {
    cloudT += dt;

    const att = attitude(S);

    // Plane roll/pitch (felt by everyone).
    plane.rotation.z = -att.roll;
    plane.rotation.x = att.pitch;
    plane.position.y = att.heave * 0.6;
    sky.position.y = plane.position.y;

    // Camera follows local player.
    const camX = me.x, camZ = me.z;
    const eyeY = me.y + me.eye + att.heave * 0.3;
    camera.position.set(camX, eyeY, camZ);
    camera.rotation.y = me.yaw;
    camera.rotation.x = me.pitch;

    // Slight head bob when walking.
    if (me.moving && !me.seat) {
      camera.position.y += Math.sin(cloudT * 8) * 0.018;
    }

    // Gauge needles.
    const errAngle0 = S.err[0] * Math.PI * 0.72;
    const errAngle1 = S.err[1] * Math.PI * 0.72;
    needles[0].rotation.z = errAngle0 + 0.4;
    needles[1].rotation.z = errAngle1 + 0.4;
    // Needle colours: green if near zero, red otherwise.
    const needleColor0 = Math.abs(S.err[0]) < 0.25 ? 0x20ff60 : 0xff3030;
    const needleColor1 = Math.abs(S.err[1]) < 0.25 ? 0x20ff60 : 0xff3030;
    needles[0].material.color.setHex(needleColor0);
    needles[1].material.color.setHex(needleColor1);

    // Doors.
    for (const e of S.events) {
      if (e.k === 'door') {
        const d = doors[e.side];
        d.open = Math.min(1, d.open + dt * 2);
        d.hinge.rotation.y = -e.side * d.open * Math.PI * 0.75;
      }
    }
    // Close doors not in event list.
    for (const [s, d] of Object.entries(doors)) {
      if (!S.events.some(e => e.k === 'door' && e.side === +s)) {
        d.open = Math.max(0, d.open - dt * 3);
        d.hinge.rotation.y = -d.open * Math.PI * 0.75 * (+s < 0 ? -1 : 1);
      }
    }

    // Wind arrows near open door.
    const doorEvent = S.events.find(e => e.k === 'door');
    for (const a of windArrows) {
      if (doorEvent && doorEvent.side === a.userData.s) {
        a.material.opacity = 0.5 + 0.4 * Math.sin(cloudT * 3 + a.userData.phase);
        a.position.x = a.userData.s * (0.8 + ((cloudT * 1.5 + a.userData.phase) % 1.5));
      } else {
        a.material.opacity = 0;
      }
    }

    // Bin lids.
    L.BINS.forEach((b, i) => {
      const bl = binLids[i];
      const isOpen = S.events.some(e => e.k === 'bin' && e.b === i);
      bl.open = Math.max(0, Math.min(1, bl.open + dt * (isOpen ? 2 : -3)));
      bl.lh.rotation.z = b.side * bl.open * Math.PI * 0.6;
    });

    // Fire lights.
    const fires = S.events.filter(e => e.k === 'fire');
    for (let i = 0; i < fireLights.length; i++) {
      const e = fires[i];
      if (e) {
        fireLights[i].position.set(e.x, e.y + 0.5, e.z);
        fireLights[i].intensity = e.a * (0.8 + 0.4 * Math.sin(cloudT * 12 + i));
      } else {
        fireLights[i].intensity = Math.max(0, fireLights[i].intensity - dt * 4);
      }
    }

    // Alarm light pulses when hull < 30 or engine fire.
    const hasAlarm = S.hp < 30 || S.events.some(e => e.k === 'engine');
    alarmLight.intensity = hasAlarm ? 1.0 + 0.8 * Math.sin(cloudT * 8) : Math.max(0, alarmLight.intensity - dt * 3);

    // Engine fire handle glow.
    fireHandleGlow.intensity = S.events.some(e => e.k === 'engine') ? 1.5 : 0;

    // Sparking panel glow.
    for (let i = 0; i < sparkGlow.length; i++) {
      const hasEvent = S.events.some(e => e.k === 'spark' && e.p === i);
      sparkGlow[i].intensity = hasEvent ? 0.6 + 0.5 * Math.sin(cloudT * 20 + i) : Math.max(0, sparkGlow[i].intensity - dt * 3);
    }

    // Object meshes.
    const seenIds = new Set();
    for (const o of S.objs) {
      if (o.holder != null) continue;
      seenIds.add(o.id);
      let entry = objMeshes.get(o.id);
      if (!entry) {
        const factory = OBJ_MODELS[o.type];
        if (!factory) continue;
        const g = factory();
        plane.add(g); entry = { group: g, type: o.type };
        objMeshes.set(o.id, entry);
      }
      entry.group.position.set(o.x, o.y, o.z);
      entry.group.rotation.y = o.ry;
      entry.group.visible = true;
    }
    // Hide objects being held or removed.
    for (const [id, entry] of objMeshes) {
      if (!seenIds.has(id)) entry.group.visible = false;
    }
    // Show held items floating near camera.
    if (me.held != null) {
      const o = S.objs.find(x => x.id === me.held);
      if (o) {
        let entry = objMeshes.get(o.id);
        if (!entry) { const g = (OBJ_MODELS[o.type] || OBJ_MODELS.crate)(); plane.add(g); entry = { group: g, type: o.type }; objMeshes.set(o.id, entry); }
        const holdDist = 0.6, holdH = -0.25;
        const fwd = new THREE.Vector3(-Math.sin(me.yaw), 0, -Math.cos(me.yaw));
        entry.group.position.set(
          me.x + fwd.x * holdDist + Math.sin(cloudT * 3) * 0.015,
          me.y + me.eye + holdH,
          me.z + fwd.z * holdDist + Math.sin(cloudT * 2.5 + 1) * 0.012
        );
        entry.group.rotation.y = me.yaw + cloudT * 0.4;
        entry.group.visible = true;
      }
    }

    // Passenger mesh updates (positions can shift during chaos).
    for (let i = 0; i < paxMeshes.length && i < pax.length; i++) {
      const pm = paxMeshes[i];
      const p = pax[i];
      pm.position.x += (p.x - pm.position.x) * Math.min(1, dt * 8);
      pm.position.z += (p.z - pm.position.z) * Math.min(1, dt * 8);
      // Angry passengers lean/sway.
      const e = S.events.find(e => e.k === 'pax' && e.pi === p.i);
      if (e) {
        pm.rotation.z = Math.sin(cloudT * 5 + i) * 0.2 * e.a;
        pm.rotation.x = Math.sin(cloudT * 3.5 + i + 1) * 0.1 * e.a;
      } else {
        pm.rotation.z *= 0.9; pm.rotation.x *= 0.9;
      }
    }

    // Remote crew meshes.
    const seenCrew = new Set();
    for (const [cid, r] of remotes) {
      seenCrew.add(cid);
      let cm = crewMeshes.find(m => m.userData.id === cid);
      if (!cm) {
        const ci = crewList.findIndex(c => c.id === cid);
        cm = crewMember(ci >= 0 ? ci : crewMeshes.length);
        cm.userData.id = cid; plane.add(cm); crewMeshes.push(cm);
      }
      // Smooth interpolation toward received position.
      const buf = r.buf;
      let tx = r.st?.x ?? me.x, ty = r.st?.y ?? 0, tz = r.st?.z ?? me.z, tyaw = r.st?.yaw ?? 0;
      if (buf.length >= 2) {
        const now = performance.now() - 160; // 160ms interpolation delay
        const a = buf[buf.length - 2], b = buf[buf.length - 1];
        if (now >= a.t && now <= b.t) {
          const t = (now - a.t) / (b.t - a.t);
          tx = a.x + (b.x - a.x) * t; ty = a.y + (b.y - a.y) * t; tz = a.z + (b.z - a.z) * t;
          tyaw = a.yaw + (b.yaw - a.yaw) * t;
        }
      }
      cm.position.set(tx, ty, tz);
      cm.rotation.y = tyaw + Math.PI;
      cm.visible = true;
    }
    for (const cm of crewMeshes) if (!seenCrew.has(cm.userData.id)) cm.visible = false;

    // Particle effects.
    if (effects) {
      for (const e of fires) {
        effects.emitFire(e.x, e.y, e.z, e.a, dt);
      }
      for (const e of S.events.filter(ev => ev.k === 'spark')) {
        const p = L.PANELS[e.p];
        effects.emitSparks(p.x, p.y, p.z, dt);
      }
      if (doorEvent) {
        const dx = doorEvent.side * 2.15, dz = L.EXIT_Z;
        effects.emitWind(dx + (Math.random() - 0.5) * 2, 0.5 + Math.random() * 1.5, dz - 1 - Math.random() * 2,
          doorEvent.side * 4, 0, 2.5, dt);
      }
      effects.step(dt);
    }

    // Clouds drift slowly.
    for (let i = 0; i < clouds.length; i++) {
      clouds[i].position.x += dt * (5 + i * 0.3) * (Math.sin(i) > 0 ? 1 : -1);
      if (Math.abs(clouds[i].position.x) > 900) clouds[i].position.x *= -0.9;
    }

    renderer.render(scene, camera);
  }

  return { setupFlight, draw, renderer };
}
