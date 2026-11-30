// Cabin floor plan: walls, zones, seats, panels, bins, spawn points.
// Coordinate system: X = side (port=-2.2 to starboard=+2.2), Y = up, Z = aft (rear=+16, nose=-18).
// Everything uses these constants for collision, event placement, and rendering.

export const CEIL = 2.5;
export const HALF_W = 2.2;      // half-width of cabin
export const Z_NOSE = -18.5;    // front of cockpit
export const Z_COCKPIT = -14.5; // cockpit/cabin partition
export const Z_GALLEY = 3.8;    // galley/passenger partition
export const Z_CARGO = 9.5;     // passenger/cargo partition
export const Z_TAIL = 16.2;     // tail wall

export const ROWS = 11;          // passenger rows in cabin
export const EXIT_ROW = 5;       // row index with exit door (0-indexed)
export const SEAT_X = [-1.75, -0.9, 0.9, 1.75]; // 4 seats per row

export function rowZ(i) { return Z_GALLEY - 0.9 - i * 0.85; }

export const EXIT_Z = rowZ(EXIT_ROW);  // Z of the exit door row

// Cockpit pilot seat.
export const PILOT_SEAT = { x: 0, z: -16.6 };

// Tool rack positions.
export const RACKS = {
  ext: [
    { x: -2.0, y: 1.1, z: 0.5 },
    { x: 2.0, y: 1.1, z: 0.5 },
  ],
  wrench: [
    { x: -2.0, y: 1.1, z: -1.0 },
    { x: 2.0, y: 1.1, z: -1.0 },
  ],
};

// Galley snack dispenser.
export const SNACKS = { x: -2.0, y: 1.0, z: 2.5 };

// Electrical panels (sparking event targets).
export const PANELS = [
  { x: -2.1, y: 1.4, z: -4.0, name: 'Port forward' },
  { x: 2.1, y: 1.4, z: -4.0, name: 'Starboard forward' },
  { x: -2.1, y: 1.4, z: 1.5, name: 'Port mid' },
  { x: 2.1, y: 1.4, z: 1.5, name: 'Starboard mid' },
  { x: 0, y: 2.3, z: Z_COCKPIT + 0.1, name: 'Overhead' },
];

// Overhead bins (one per pair of rows, alternating sides).
export const BINS = [
  { side: -1, z: rowZ(1), len: 1.6 },
  { side: 1, z: rowZ(2), len: 1.6 },
  { side: -1, z: rowZ(4), len: 1.6 },
  { side: 1, z: rowZ(7), len: 1.6 },
  { side: -1, z: rowZ(9), len: 1.6 },
];

// Cargo crate initial positions.
export const CRATE_SPOTS = [
  [-1.4, 11.5], [0.0, 11.5], [1.4, 11.5],
  [-1.4, 13.5], [0.0, 13.5], [1.4, 13.5],
];

// Cargo zone (crates are "secured" when in here and on the floor).
export const CARGO_ZONE = { x0: -1.9, x1: 1.9, z0: 10.5, z1: 15.0 };

// Goat pen (rear cargo).
export const GOAT_PEN = { x0: -1.4, x1: 1.4, z0: 10.6, z1: 12.6 };

// Cockpit engine fire handle.
export const ENGINE_HANDLE = { x: 0.5, y: 1.4, z: -16.8 };

// ---- Collision ----
// Walls: list of AABB segments that block movement.
// Each is [x0, x1, z0, z1] in XZ plane (infinite Y).
const WALLS_XZ = [
  // Outer hull sides.
  [-HALF_W - 0.3, -HALF_W, Z_NOSE, Z_TAIL],
  [HALF_W, HALF_W + 0.3, Z_NOSE, Z_TAIL],
  // Tail/nose caps.
  [-HALF_W, HALF_W, Z_TAIL, Z_TAIL + 0.3],
  [-HALF_W, HALF_W, Z_NOSE - 0.3, Z_NOSE],
  // Cockpit partition (doorway at x in [-0.7,0.7]).
  [-HALF_W, -0.7, Z_COCKPIT - 0.1, Z_COCKPIT + 0.1],
  [0.7, HALF_W, Z_COCKPIT - 0.1, Z_COCKPIT + 0.1],
  // Cargo partition (central doorway at x in [-0.7,0.7]).
  [-HALF_W, -0.7, Z_CARGO - 0.1, Z_CARGO + 0.1],
  [0.7, HALF_W, Z_CARGO - 0.1, Z_CARGO + 0.1],
];

// Push p (with radius r) out of walls. p.x and p.z are updated in place.
export function collide(p, r = 0.28, _y = 0) {
  for (const [x0, x1, z0, z1] of WALLS_XZ) {
    const cx = (p.x > x0 && p.x < x1), cz = (p.z > z0 && p.z < z1);
    if (!cx || !cz) continue;
    const dl = p.x - x0 - r, dr = x1 - p.x - r;
    const df = p.z - z0 - r, db = z1 - p.z - r;
    const best = Math.min(dl, dr, df, db);
    if (best === dl) p.x = x0 - r;
    else if (best === dr) p.x = x1 + r;
    else if (best === df) p.z = z0 - r;
    else p.z = z1 + r;
  }
  // Clamp to hull bounds.
  p.x = Math.max(-HALF_W + r, Math.min(HALF_W - r, p.x));
  p.z = Math.max(Z_NOSE + r, Math.min(Z_TAIL - r, p.z));
}

// Floor Y at a given XZ position (steps in cockpit, cargo ramp, etc.)
export function groundAt(_x, z) {
  if (z < Z_COCKPIT) return 0;    // cockpit level
  if (z > Z_CARGO) return 0;      // cargo level (same)
  return 0;
}

// Which named area a point is in (for event messages).
export function areaName(x, z) {
  if (z < Z_COCKPIT + 2) return 'Cockpit';
  if (z < Z_GALLEY) return 'Forward cabin';
  if (z < 0) return 'Mid-cabin';
  if (z < Z_CARGO) return 'Rear cabin';
  return 'Cargo hold';
}

// Is point (x, z) inside a zone rect?
export function inZone(zone, x, z) {
  return x >= zone.x0 && x <= zone.x1 && z >= zone.z0 && z <= zone.z1;
}

// Generate passengers: { x, z, row, seat, i } array seeded by seed.
export function makePassengers(seed) {
  const pax = [];
  let s = seed | 0;
  const r = () => { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >>> 0) / 0xFFFFFFFF; };
  for (let row = 0; row < ROWS; row++) {
    if (row === EXIT_ROW) continue;
    const count = row === 0 ? 2 : (r() < 0.7 ? 4 : (r() < 0.6 ? 3 : 2));
    const seats = [...SEAT_X].sort(() => r() - 0.5).slice(0, count);
    for (const x of seats) {
      pax.push({ i: pax.length, x, z: rowZ(row), row, seat: x < 0 ? 'L' : 'R', vy: 0, vx: 0, vz: 0, standing: false });
    }
  }
  return pax;
}

// Seeded RNG (Marsaglia xorshift32) for deterministic simulation.
export function rng(seed) {
  let s = (seed | 0) || 1;
  return () => { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >>> 0) / 0xFFFFFFFF; };
}
