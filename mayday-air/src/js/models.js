// Procedural Three.js models for all objects, crew members and passengers.
// All geometry is built from primitives (BoxGeometry, CylinderGeometry, etc.)
// No external assets — everything is code.
import * as THREE from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';

export const CREW_COLORS = [0xe85d2a, 0x2a7de8, 0x2ab850, 0xe8c42a];

const M = (color, rough = 0.75, metal = 0, emissive = 0) =>
  new THREE.MeshStandardMaterial({ color, roughness: rough, metalness: metal, emissive, emissiveIntensity: emissive ? 1 : 0 });
const G = (w, h, d) => new THREE.BoxGeometry(w, h, d);
const geo = (...args) => new THREE.Mesh(...args);

function merge(...meshes) {
  const geoms = meshes.map(m => { const g = m.geometry.clone(); g.applyMatrix4(m.matrix); return g; });
  return mergeGeometries(geoms, false);
}

// ---- Shared material cache ----
const _mats = {};
const mat = (hex, r = 0.75) => { const k = `${hex}_${r}`; return _mats[k] || (_mats[k] = M(hex, r)); };

// ---- Generic body builder ----
function body(parts) {
  const group = new THREE.Group();
  for (const [geoFn, m, px, py, pz, rx = 0, ry = 0, rz = 0] of parts) {
    const mesh = new THREE.Mesh(geoFn(), m);
    mesh.position.set(px, py, pz);
    mesh.rotation.set(rx, ry, rz);
    group.add(mesh);
  }
  return group;
}

// ---- Extinguisher ----
export function extinguisher() {
  const g = new THREE.Group();
  // Red cylinder body.
  const body = new THREE.Mesh(new THREE.CylinderGeometry(0.09, 0.09, 0.42, 8), mat(0xcc2222));
  g.add(body);
  // Handle.
  const h = new THREE.Mesh(G(0.03, 0.14, 0.05), mat(0x888888, 0.4, 0.8));
  h.position.set(0, 0.22, 0.08); g.add(h);
  // Nozzle.
  const n = new THREE.Mesh(new THREE.CylinderGeometry(0.025, 0.025, 0.14, 6), mat(0x666666, 0.5, 0.6));
  n.rotation.x = Math.PI / 2.5; n.position.set(0, 0.18, -0.14); g.add(n);
  // Pin ring.
  const pin = new THREE.Mesh(new THREE.TorusGeometry(0.04, 0.008, 4, 6), mat(0xffcc00));
  pin.position.set(0.09, 0.22, 0); g.add(pin);
  g.scale.setScalar(0.95);
  return g;
}

// ---- Wrench ----
export function wrench() {
  const g = new THREE.Group();
  const handle = new THREE.Mesh(new THREE.CylinderGeometry(0.025, 0.028, 0.32, 6), mat(0x888898, 0.4, 0.7));
  g.add(handle);
  const head = new THREE.Mesh(G(0.08, 0.04, 0.025), mat(0x888898, 0.4, 0.7));
  head.position.set(0, 0.19, 0); g.add(head);
  const jaw1 = new THREE.Mesh(G(0.025, 0.07, 0.025), mat(0x888898, 0.4, 0.7));
  jaw1.position.set(0.028, 0.23, 0); g.add(jaw1);
  const jaw2 = jaw1.clone(); jaw2.position.x = -0.028; g.add(jaw2);
  return g;
}

// ---- Snack (small bag) ----
export function snack() {
  const g = new THREE.Group();
  const bag = new THREE.Mesh(G(0.1, 0.12, 0.05), mat(0xf0a830));
  g.add(bag);
  const stripe = new THREE.Mesh(G(0.08, 0.02, 0.052), mat(0xe03020));
  stripe.position.set(0, 0.02, 0); g.add(stripe);
  return g;
}

// ---- Cargo crate ----
export function crate() {
  const g = new THREE.Group();
  // Main box.
  const box = new THREE.Mesh(G(0.74, 0.74, 0.74), mat(0xc8a84a));
  g.add(box);
  // Strapping bands.
  for (const ry of [0, Math.PI / 2]) {
    const band = new THREE.Mesh(G(0.76, 0.04, 0.04), mat(0x666655, 0.6));
    band.rotation.y = ry;
    band.position.y = 0.1; g.add(band);
    const band2 = band.clone(); band2.position.y = -0.1; g.add(band2);
  }
  // Corner metal.
  for (const [sx, sz] of [[-1,-1],[-1,1],[1,-1],[1,1]]) {
    const c = new THREE.Mesh(G(0.08, 0.76, 0.08), mat(0x777788, 0.4, 0.5));
    c.position.set(sx * 0.35, 0, sz * 0.35); g.add(c);
  }
  return g;
}

// ---- Bag ----
export function bag() {
  const g = new THREE.Group();
  const colors = [0x2a5faa, 0xaa2a2a, 0x2aaa50, 0x8a2aaa, 0xaa882a];
  const col = colors[Math.floor(Math.random() * colors.length)];
  const main = new THREE.Mesh(G(0.52, 0.32, 0.26), mat(col));
  g.add(main);
  // Pocket.
  const p = new THREE.Mesh(G(0.3, 0.2, 0.03), mat(col & 0xdddddd, 0.9));
  p.position.set(0, -0.02, 0.145); g.add(p);
  // Handle.
  const h = new THREE.Mesh(new THREE.TorusGeometry(0.1, 0.015, 4, 6, Math.PI), mat(0x222222));
  h.rotation.x = Math.PI / 2; h.position.set(0, 0.19, 0); g.add(h);
  // Wheels (bottom).
  for (const sx of [-1, 1]) {
    const w = new THREE.Mesh(new THREE.CylinderGeometry(0.04, 0.04, 0.025, 8), mat(0x111111, 0.5));
    w.rotation.z = Math.PI / 2; w.position.set(sx * 0.22, -0.19, 0.09); g.add(w);
  }
  return g;
}

// ---- Goat ----
export function goat() {
  const g = new THREE.Group();
  const woolMat = mat(0xf0ede0, 1.0);
  const darkMat = mat(0x2a2420, 0.9);
  // Body.
  const body = new THREE.Mesh(G(0.4, 0.38, 0.6), woolMat);
  body.position.y = 0.44; g.add(body);
  // Head.
  const head = new THREE.Mesh(G(0.22, 0.24, 0.26), woolMat);
  head.position.set(0, 0.72, -0.36); g.add(head);
  // Snout.
  const snout = new THREE.Mesh(G(0.14, 0.1, 0.1), mat(0xe0d0b0));
  snout.position.set(0, 0.68, -0.52); g.add(snout);
  // Eyes.
  for (const sx of [-1, 1]) {
    const eye = new THREE.Mesh(new THREE.SphereGeometry(0.025, 5, 5), mat(0xffd040));
    eye.position.set(sx * 0.09, 0.78, -0.49); g.add(eye);
    const pupil = new THREE.Mesh(G(0.006, 0.04, 0.006), mat(0x111111));
    pupil.position.set(sx * 0.09, 0.78, -0.515); g.add(pupil);
  }
  // Ears.
  for (const sx of [-1, 1]) {
    const ear = new THREE.Mesh(G(0.07, 0.11, 0.03), mat(0xe8d8c0));
    ear.position.set(sx * 0.14, 0.86, -0.34); ear.rotation.z = sx * 0.4; g.add(ear);
  }
  // Horns (small curved).
  for (const sx of [-1, 1]) {
    const horn = new THREE.Mesh(new THREE.CylinderGeometry(0.015, 0.008, 0.1, 5), mat(0xd0c098));
    horn.position.set(sx * 0.08, 0.95, -0.34); horn.rotation.z = sx * 0.3; g.add(horn);
  }
  // Legs (4).
  for (const [lx, lz] of [[-0.14,-0.18],[-0.14,0.18],[0.14,-0.18],[0.14,0.18]]) {
    const leg = new THREE.Mesh(G(0.08, 0.38, 0.08), darkMat);
    leg.position.set(lx, 0.19, lz); g.add(leg);
    const hoof = new THREE.Mesh(G(0.09, 0.07, 0.09), mat(0x111111));
    hoof.position.set(lx, 0.03, lz); g.add(hoof);
  }
  // Tail (little tuft).
  const tail = new THREE.Mesh(G(0.08, 0.1, 0.06), woolMat);
  tail.position.set(0, 0.5, 0.33); tail.rotation.x = -0.3; g.add(tail);
  // Bell.
  const bell = new THREE.Mesh(new THREE.CylinderGeometry(0.03, 0.04, 0.06, 6), mat(0xddaa20, 0.3, 0.7));
  bell.position.set(0, 0.55, -0.3); g.add(bell);
  g.scale.setScalar(0.9);
  return g;
}

// ---- Passenger ----
const PAX_STYLES = [
  { body: 0x2a5faa, head: 0xe8c090, hair: 0x2a1a0a },
  { body: 0xaa3030, head: 0xd4a070, hair: 0x1a0a0a },
  { body: 0x2a8a4a, head: 0xf0d0a0, hair: 0xc08030 },
  { body: 0x888898, head: 0xc09070, hair: 0x888888 },
  { body: 0x9a5a20, head: 0xe0b070, hair: 0x1a0808 },
  { body: 0x505060, head: 0xefd0a8, hair: 0x2a2a2a },
];
export function passenger(styleIndex = 0) {
  const st = PAX_STYLES[styleIndex % PAX_STYLES.length];
  const g = new THREE.Group();
  // Torso.
  const torso = new THREE.Mesh(G(0.3, 0.42, 0.22), mat(st.body));
  torso.position.y = 0.6; g.add(torso);
  // Head.
  const head = new THREE.Mesh(new THREE.SphereGeometry(0.14, 7, 7), mat(st.head));
  head.position.y = 1.08; g.add(head);
  // Hair (simple cap).
  const hair = new THREE.Mesh(new THREE.SphereGeometry(0.145, 7, 4, 0, Math.PI * 2, 0, Math.PI / 2), mat(st.hair));
  hair.position.y = 1.08; g.add(hair);
  // Eyes.
  for (const sx of [-1, 1]) {
    const eye = new THREE.Mesh(new THREE.SphereGeometry(0.022, 5, 5), mat(0x1a1a1a));
    eye.position.set(sx * 0.055, 1.1, -0.12); g.add(eye);
  }
  // Arms.
  for (const sx of [-1, 1]) {
    const arm = new THREE.Mesh(G(0.08, 0.36, 0.1), mat(st.body));
    arm.position.set(sx * 0.19, 0.6, 0); g.add(arm);
    const hand = new THREE.Mesh(new THREE.SphereGeometry(0.055, 5, 5), mat(st.head));
    hand.position.set(sx * 0.19, 0.4, 0); g.add(hand);
  }
  // Legs.
  for (const sx of [-1, 1]) {
    const leg = new THREE.Mesh(G(0.1, 0.4, 0.14), mat(0x1a1a2a));
    leg.position.set(sx * 0.09, 0.2, 0); g.add(leg);
    const shoe = new THREE.Mesh(G(0.1, 0.07, 0.17), mat(0x111111));
    shoe.position.set(sx * 0.09, 0.0, 0.03); g.add(shoe);
  }
  g.scale.setScalar(0.78);
  return g;
}

// ---- Crew member ----
export function crewMember(colorIndex = 0) {
  const g = new THREE.Group();
  const vest = CREW_COLORS[colorIndex % 4];
  // Legs.
  for (const sx of [-1, 1]) {
    const leg = new THREE.Mesh(G(0.12, 0.52, 0.16), mat(0x2a2a40));
    leg.position.set(sx * 0.1, 0.26, 0); g.add(leg);
    const boot = new THREE.Mesh(G(0.12, 0.09, 0.2), mat(0x111111));
    boot.position.set(sx * 0.1, 0.045, 0.03); g.add(boot);
  }
  // Torso (crew jacket).
  const torso = new THREE.Mesh(G(0.38, 0.5, 0.26), mat(0x1a2030));
  torso.position.y = 0.76; g.add(torso);
  // Safety vest.
  const vestMesh = new THREE.Mesh(G(0.4, 0.44, 0.1), mat(vest, 0.9));
  vestMesh.position.set(0, 0.76, -0.1); g.add(vestMesh);
  // Arms.
  for (const sx of [-1, 1]) {
    const arm = new THREE.Mesh(G(0.1, 0.44, 0.14), mat(0x1a2030));
    arm.position.set(sx * 0.24, 0.72, 0); g.add(arm);
  }
  // Head.
  const head = new THREE.Mesh(new THREE.SphereGeometry(0.16, 8, 8), mat(0xf0d4a8));
  head.position.y = 1.24; g.add(head);
  // Helmet-ish hair.
  const hair = new THREE.Mesh(new THREE.SphereGeometry(0.165, 8, 4, 0, Math.PI * 2, 0, Math.PI * 0.55), mat(0x1a0a0a));
  hair.position.y = 1.24; g.add(hair);
  // Eyes.
  for (const sx of [-1, 1]) {
    const eye = new THREE.Mesh(new THREE.SphereGeometry(0.025, 5, 5), mat(0x1a1a1a));
    eye.position.set(sx * 0.065, 1.26, -0.14); g.add(eye);
  }
  // Name badge.
  const badge = new THREE.Mesh(G(0.08, 0.04, 0.01), mat(0xffffff));
  badge.position.set(-0.1, 0.84, -0.14); g.add(badge);
  g.scale.setScalar(0.88);
  return g;
}

// ---- Object model map ----
export const OBJ_MODELS = { ext: extinguisher, wrench, snack, crate, bag, goat };
