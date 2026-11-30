// Models built from primitives: tools, crates, bags, the goat, passengers and crew.
import * as THREE from 'three';
import { crateLabel, nameTag } from './textures.js';

const M = (color, o = {}) => new THREE.MeshStandardMaterial(Object.assign({ color, roughness: 0.7, metalness: 0 }, o));
const mats = {
  red: M(0xd6261e, { roughness: 0.4 }), black: M(0x1c1c1e, { roughness: 0.6 }), steel: M(0xb9c0c8, { roughness: 0.3, metalness: 0.8 }),
  white: M(0xf4f2ec), cream: M(0xe8e1d0), horn: M(0x8a7a62), pink: M(0xe7a3a0), navy: M(0x1f2c4f), gold: M(0xd9b14a, { metalness: 0.6, roughness: 0.35 }),
  shoe: M(0x141414), snack: M(0xf2b632, { roughness: 0.5 }), snackBand: M(0xd2402a),
};
function add(g, geo, mat, x = 0, y = 0, z = 0, rx = 0, ry = 0, rz = 0) {
  const m = new THREE.Mesh(geo, mat); m.position.set(x, y, z); m.rotation.set(rx, ry, rz); g.add(m); return m;
}
const box = (w, h, d) => new THREE.BoxGeometry(w, h, d);
const cyl = (rt, rb, h, s = 14) => new THREE.CylinderGeometry(rt, rb, h, s);

// Each object model has its origin at the bottom centre.
export function extinguisher() {
  const g = new THREE.Group();
  add(g, cyl(0.075, 0.075, 0.42), mats.red, 0, 0.21, 0);
  add(g, new THREE.SphereGeometry(0.075, 14, 8, 0, Math.PI * 2, 0, Math.PI / 2), mats.red, 0, 0.42, 0);
  add(g, cyl(0.02, 0.02, 0.06), mats.black, 0, 0.5, 0);
  add(g, box(0.03, 0.025, 0.14), mats.black, 0, 0.54, -0.04, 0.2);
  add(g, box(0.025, 0.02, 0.12), mats.steel, 0, 0.51, 0.05, -0.3);
  const hose = add(g, cyl(0.014, 0.014, 0.3, 8), mats.black, 0.07, 0.36, -0.03, 0.3, 0, 0.2);
  hose.name = 'hose';
  add(g, box(0.152, 0.07, 0.01), mats.white, 0, 0.24, -0.076);
  return g;
}
export function wrench() {
  const g = new THREE.Group();
  add(g, box(0.05, 0.022, 0.34), mats.steel, 0, 0.011, 0);
  const jaw = new THREE.TorusGeometry(0.045, 0.016, 6, 12, Math.PI * 1.4);
  add(g, jaw, mats.steel, 0, 0.011, -0.2, Math.PI / 2, 0, -0.7);
  add(g, box(0.06, 0.03, 0.12), mats.red, 0, 0.012, 0.1);
  return g;
}
export function snack() {
  const g = new THREE.Group();
  add(g, box(0.16, 0.12, 0.05), mats.snack, 0, 0.06, 0);
  add(g, box(0.165, 0.035, 0.055), mats.snackBand, 0, 0.065, 0);
  return g;
}
const CRATE_TEXTS = ['TOTALLY|LEGAL', 'DO NOT|OPEN', 'NOT|SNAKES', 'FRAGILE|(ISH)', 'SOCKS|PROBABLY', 'THIS WAY|UP?'];
let crateN = 0;
export function crate() {
  const g = new THREE.Group();
  const mt = new THREE.MeshStandardMaterial({ map: crateLabel(CRATE_TEXTS[crateN++ % CRATE_TEXTS.length]), roughness: 0.85 });
  const m = add(g, box(0.78, 0.75, 0.78), mt, 0, 0.375, 0);
  m.name = 'body';
  const edge = M(0x5a3d1e);
  for (const x of [-0.39, 0.39]) for (const z of [-0.39, 0.39]) add(g, box(0.06, 0.76, 0.06), edge, x, 0.375, z);
  return g;
}
const BAG_COLS = [0x2e5ea8, 0xb8342c, 0x2f8a55, 0x333333, 0xc28a2a, 0x7c3fa0, 0xe06a9a];
export function bag() {
  const g = new THREE.Group();
  const c = BAG_COLS[Math.floor(Math.random() * BAG_COLS.length)];
  add(g, box(0.5, 0.3, 0.34), M(c, { roughness: 0.55 }), 0, 0.16, 0);
  add(g, box(0.52, 0.04, 0.36), M(new THREE.Color(c).multiplyScalar(0.6)), 0, 0.16, 0);
  add(g, box(0.16, 0.04, 0.03), mats.black, 0, 0.33, 0);
  return g;
}
export function goat() {
  const g = new THREE.Group();
  const body = new THREE.Group(); g.add(body); body.name = 'body';
  add(body, box(0.34, 0.3, 0.62), mats.white, 0, 0.5, 0);
  add(body, box(0.3, 0.12, 0.5), mats.cream, 0, 0.36, 0);
  const head = new THREE.Group(); head.position.set(0, 0.7, -0.36); body.add(head); head.name = 'head';
  add(head, box(0.18, 0.2, 0.26), mats.white, 0, 0, -0.06);
  add(head, box(0.12, 0.1, 0.1), mats.pink, 0, -0.05, -0.21);
  add(head, cyl(0.015, 0.03, 0.18, 6), mats.horn, 0.06, 0.15, 0.04, -0.5);
  add(head, cyl(0.015, 0.03, 0.18, 6), mats.horn, -0.06, 0.15, 0.04, -0.5);
  add(head, box(0.12, 0.04, 0.08), mats.white, 0.12, 0.05, 0.02, 0, 0, -0.5);
  add(head, box(0.12, 0.04, 0.08), mats.white, -0.12, 0.05, 0.02, 0, 0, 0.5);
  add(head, box(0.05, 0.1, 0.04), mats.cream, 0, -0.14, -0.16);
  for (const x of [-0.05, 0.05]) add(head, new THREE.SphereGeometry(0.022, 8, 6), mats.black, x * 1.6, 0.04, -0.17);
  const legs = [];
  for (const [x, z] of [[-0.11, -0.22], [0.11, -0.22], [-0.11, 0.22], [0.11, 0.22]]) {
    const l = new THREE.Group(); l.position.set(x, 0.38, z); body.add(l); legs.push(l);
    add(l, box(0.07, 0.36, 0.07), mats.white, 0, -0.18, 0);
    add(l, box(0.075, 0.05, 0.08), mats.black, 0, -0.355, 0);
  }
  add(body, box(0.06, 0.12, 0.05), mats.white, 0, 0.66, 0.32, -0.6);
  g.userData.legs = legs;
  return g;
}
export const OBJ_MODELS = { ext: extinguisher, wrench, snack, crate, bag, goat };

// A seated passenger. Origin at the seat cushion.
export function passenger(p) {
  const g = new THREE.Group();
  const shirt = M(p.shirt), skin = M(p.skin), hair = M(p.hair), pants = M(0x2b2f3a);
  const torso = new THREE.Group(); g.add(torso); torso.name = 'torso';
  add(torso, box(0.38, 0.5, 0.24), shirt, 0, 0.25 * p.h + 0.22, 0.02);
  const head = new THREE.Group(); head.position.set(0, 0.62 * p.h + 0.22, 0); torso.add(head); head.name = 'head';
  add(head, new THREE.SphereGeometry(0.12, 14, 10), skin, 0, 0.08, 0);
  if (!p.bald) add(head, new THREE.SphereGeometry(0.125, 14, 10, 0, Math.PI * 2, 0, Math.PI * 0.55), hair, 0, 0.1, 0.01);
  for (const s of [-1, 1]) {
    const a = new THREE.Group(); a.position.set(s * 0.23, 0.42 * p.h + 0.22, 0); torso.add(a); a.name = s < 0 ? 'armL' : 'armR';
    add(a, box(0.1, 0.42, 0.1), shirt, 0, -0.18, -0.04, 0.35);
    add(a, new THREE.SphereGeometry(0.05, 8, 6), skin, 0, -0.38, -0.12);
  }
  add(g, box(0.36, 0.14, 0.42), pants, 0, 0.12, -0.18);
  add(g, box(0.32, 0.42, 0.12), pants, 0, -0.12, -0.38);
  return g;
}

// A crew member (another player). Origin at the feet.
export const CREW_COLORS = ['#ff6b5a', '#4fb3ff', '#7ee07a', '#ffc94a'];
export function crewMember(name, ci) {
  const g = new THREE.Group();
  const col = new THREE.Color(CREW_COLORS[ci % 4]);
  const suit = M(0x1f2c4f), skin = M(0xe9b994), accent = M(col, { roughness: 0.5 });
  const body = new THREE.Group(); g.add(body); body.name = 'body';
  for (const s of [-1, 1]) {
    const l = new THREE.Group(); l.position.set(s * 0.1, 0.82, 0); body.add(l); l.name = s < 0 ? 'legL' : 'legR';
    add(l, box(0.14, 0.8, 0.16), suit, 0, -0.4, 0);
    add(l, box(0.15, 0.08, 0.26), mats.shoe, 0, -0.78, -0.05);
  }
  add(body, box(0.44, 0.6, 0.26), suit, 0, 1.12, 0);
  add(body, box(0.2, 0.3, 0.02), mats.white, 0, 1.25, -0.135);
  add(body, box(0.05, 0.24, 0.02), accent, 0, 1.22, -0.147);
  add(body, box(0.46, 0.06, 0.28), accent, 0, 0.86, 0);
  const head = new THREE.Group(); head.position.set(0, 1.52, 0); body.add(head); head.name = 'head';
  add(head, new THREE.SphereGeometry(0.14, 16, 12), skin, 0, 0.06, 0);
  add(head, cyl(0.15, 0.15, 0.08, 16), suit, 0, 0.17, 0);
  add(head, box(0.2, 0.025, 0.12), mats.black, 0, 0.14, -0.15);
  add(head, box(0.12, 0.04, 0.01), mats.gold, 0, 0.18, -0.152);
  for (const s of [-1, 1]) {
    const a = new THREE.Group(); a.position.set(s * 0.28, 1.38, 0); body.add(a); a.name = s < 0 ? 'armL' : 'armR';
    add(a, box(0.12, 0.56, 0.14), suit, 0, -0.26, 0);
    add(a, new THREE.SphereGeometry(0.06, 8, 6), skin, 0, -0.56, 0);
  }
  const hand = new THREE.Group(); hand.position.set(0.18, 0.95, -0.42); g.add(hand); hand.name = 'hand';
  const tag = new THREE.Sprite(new THREE.SpriteMaterial({ map: nameTag(name, CREW_COLORS[ci % 4]), depthTest: false, transparent: true }));
  tag.scale.set(0.9, 0.225, 1); tag.position.y = 2.05; tag.renderOrder = 10; g.add(tag);
  return g;
}
