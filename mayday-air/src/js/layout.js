// The plane, in plane-local coordinates (metres).
// x: across (left wall is -x), y: up (floor is 0), z: along (the nose is -z).
// Everything (players, objects, events) lives in this frame. The sky outside
// is what tilts when the plane banks, and gravity tilts with it.

export const CEIL = 2.5;
export const Z_NOSE = -17.9;
export const Z_TAIL = 15.9;
export const Z_COCKPIT = -14.5;   // cockpit wall
export const Z_CARGO = 9;         // cargo wall
export const HALF_W = 2.2;
export const HALF_W_COCKPIT = 1.6;
export const halfWidthAt = (z) => (z < Z_COCKPIT ? HALF_W_COCKPIT : HALF_W);

export const ROW_Z0 = -13, ROW_STEP = 1.05, ROWS = 16, EXIT_ROW = 8;
export const rowZ = (i) => ROW_Z0 + i * ROW_STEP;
export const EXIT_Z = rowZ(EXIT_ROW);
export const SEAT_X = [-1.72, -1.06, 1.06, 1.72];
export const AISLE = 0.6; // seat blocks start at |x| = AISLE

export const PILOT_SEAT = { x: -0.55, z: -16.4 };
export const COPILOT_SEAT = { x: 0.55, z: -16.4 };
export const ENGINE_HANDLE = { x: 0, y: 1.05, z: -17.25 };
export const SNACKS = { x: -1.7, y: 1.05, z: 6.2 };       // snack dispenser on the galley counter
export const CARGO_ZONE = { x0: -2.05, x1: 2.05, z0: 11.6, z1: 15.8 };
export const GOAT_PEN = { x0: -2.15, x1: -0.95, z0: 9.15, z1: 11.0 };
export const inZone = (zn, x, z) => x > zn.x0 && x < zn.x1 && z > zn.z0 && z < zn.z1;

// Electrical panels that spark (each with the way it faces).
export const PANELS = [
  { x: -1.55, y: 1.35, z: -15.6, nx: 1, nz: 0, name: 'Cockpit' },
  { x: 1.5, y: 1.35, z: -14.42, nx: 0, nz: 1, name: 'Front cabin' },
  { x: -2.15, y: 1.35, z: 4.5, nx: 1, nz: 0, name: 'Galley' },
  { x: 1.6, y: 1.35, z: 8.92, nx: 0, nz: -1, name: 'Galley' },
  { x: 2.15, y: 1.35, z: 10.3, nx: -1, nz: 0, name: 'Cargo hold' },
  { x: -2.15, y: 1.35, z: 11.4, nx: 1, nz: 0, name: 'Cargo hold' },
];

// Overhead bins: one per two rows each side (not over the exit row).
export const BINS = [];
for (let i = 0; i < ROWS; i += 2) {
  if (i === EXIT_ROW) continue;
  for (const s of [-1, 1]) BINS.push({ side: s, z: rowZ(i) + ROW_STEP * 0.5, len: ROW_STEP * 2 - 0.08 });
}

// Tool racks and starting spots for loose things.
export const RACKS = {
  ext: [{ x: 1.95, y: 0.9, z: 5.3 }, { x: 1.4, y: 0.9, z: -14.25 }],
  wrench: [{ x: 1.95, y: 1.05, z: 7.6 }, { x: -1.4, y: 0.95, z: -14.25 }],
};
export const CRATE_SPOTS = [
  [-1.3, 12.4], [0, 12.4], [1.3, 12.4], [-1.3, 13.8], [0, 13.8], [1.3, 13.8], [-0.65, 15.1], [0.65, 15.1],
];

// Static walls and furniture the player bumps into, as XZ boxes [x0, z0, x1, z1, top].
export const BOXES = [];
const box = (x0, z0, x1, z1, top = CEIL) => BOXES.push([x0, z0, x1, z1, top]);
// Cockpit wall with a doorway, cargo wall with a wider doorway.
box(-2.3, Z_COCKPIT - 0.08, -0.5, Z_COCKPIT + 0.08); box(0.5, Z_COCKPIT - 0.08, 2.3, Z_COCKPIT + 0.08);
box(-2.3, Z_CARGO - 0.06, -0.75, Z_CARGO + 0.06); box(0.75, Z_CARGO - 0.06, 2.3, Z_CARGO + 0.06);
// Seat rows.
for (let i = 0; i < ROWS; i++) {
  if (i === EXIT_ROW) continue;
  const z = rowZ(i);
  box(-2.25, z - 0.28, -AISLE, z + 0.3, 1.12);
  box(AISLE, z - 0.28, 2.25, z + 0.3, 1.12);
}
// Cockpit console and seats.
box(-1.7, -18.2, 1.7, -17.45, 1.0);
box(PILOT_SEAT.x - 0.32, PILOT_SEAT.z - 0.1, PILOT_SEAT.x + 0.32, PILOT_SEAT.z + 0.45, 1.25);
box(COPILOT_SEAT.x - 0.32, COPILOT_SEAT.z - 0.1, COPILOT_SEAT.x + 0.32, COPILOT_SEAT.z + 0.45, 1.25);
// Galley counters.
box(-2.3, 5.0, -1.45, 8.6, 1.0);
box(1.45, 5.9, 2.3, 8.6, 1.0);
// Goat pen fence (open side faces +x).
box(-2.3, 9.1, -0.95, 9.2, 1.0); box(-2.3, 10.95, -0.95, 11.05, 1.0);

// Push a circle (x, z, r) out of the walls and boxes. Objects higher than a
// box's top pass over it. Returns which way it was pushed (for bounces).
export function collide(p, r, y = 0) {
  let hitX = 0, hitZ = 0;
  const minZ = Z_NOSE + r, maxZ = Z_TAIL - r;
  if (p.z < minZ) { p.z = minZ; hitZ = 1; } else if (p.z > maxZ) { p.z = maxZ; hitZ = -1; }
  const hw = halfWidthAt(p.z) - r;
  if (p.x < -hw) { p.x = -hw; hitX = 1; } else if (p.x > hw) { p.x = hw; hitX = -1; }
  for (const b of BOXES) {
    if (y >= b[4]) continue;
    const cx = Math.max(b[0], Math.min(p.x, b[2])), cz = Math.max(b[1], Math.min(p.z, b[3]));
    const dx = p.x - cx, dz = p.z - cz, d2 = dx * dx + dz * dz;
    if (d2 >= r * r) continue;
    if (d2 > 1e-8) {
      const d = Math.sqrt(d2), k = (r - d) / d;
      p.x += dx * k; p.z += dz * k;
      if (Math.abs(dx) > Math.abs(dz)) hitX = Math.sign(dx); else hitZ = Math.sign(dz);
    } else {
      // Centre is inside the box: leave by the nearest side.
      const o = [p.x - b[0] + r, b[2] - p.x + r, p.z - b[1] + r, b[3] - p.z + r];
      const m = Math.min(...o);
      if (m === o[0]) { p.x = b[0] - r; hitX = -1; } else if (m === o[1]) { p.x = b[2] + r; hitX = 1; }
      else if (m === o[2]) { p.z = b[1] - r; hitZ = -1; } else { p.z = b[3] + r; hitZ = 1; }
    }
  }
  return { hitX, hitZ };
}

// The top of whatever is under (x, z): the floor, or a counter or seat.
export function groundAt(x, z, y) {
  let g = 0;
  for (const b of BOXES) {
    if (b[4] >= CEIL) continue;
    if (x > b[0] && x < b[2] && z > b[1] && z < b[3] && y >= b[4] - 0.05) g = Math.max(g, b[4]);
  }
  return g;
}

export function areaName(x, z) {
  if (z < Z_COCKPIT) return 'Cockpit';
  if (z < -5.5) return 'Front cabin';
  if (z < -3.7) return 'Exit row';
  if (z < 4) return 'Rear cabin';
  if (z < Z_CARGO) return 'Galley';
  return 'Cargo hold';
}

export function rng(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6D2B79F5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

// Passengers: which seats are taken and how each looks, from the flight seed.
export function makePassengers(seed) {
  const R = rng(seed ^ 0x51ab);
  const skins = [0xf1c7a5, 0xd9a07a, 0xa86f4c, 0x6e4630, 0xffdbbd, 0xc68d62];
  const shirts = [0x3f7cc4, 0xc44b4b, 0x4f9a5a, 0xd9a43a, 0x7a55b8, 0x2d8f8f, 0xe07a3c, 0x555c66, 0xd96aa0, 0x9aa83c];
  const hairs = [0x2b1d14, 0x5a3b22, 0xb08a4a, 0x111111, 0x8a8a8a, 0x7a2e1a];
  const out = [];
  for (let i = 0; i < ROWS; i++) {
    if (i === EXIT_ROW) continue;
    for (let s = 0; s < 4; s++) {
      if (R() < 0.18) continue;
      out.push({
        i: out.length, x: SEAT_X[s], z: rowZ(i), row: i, seat: s,
        skin: skins[Math.floor(R() * skins.length)], shirt: shirts[Math.floor(R() * shirts.length)],
        hair: hairs[Math.floor(R() * hairs.length)], h: 0.92 + R() * 0.16, bald: R() < 0.15,
      });
    }
  }
  return out;
}
