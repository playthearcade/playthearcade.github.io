// Flight simulation: authoritative on the host, mirrored on guests.
// Fixed 50 Hz timestep (20 ms) so physics are FPS-independent.
// Guests receive snapshots 8×/s and interpolate between them.
import {
  CEIL, EXIT_Z, PANELS, BINS, RACKS, CRATE_SPOTS, CARGO_ZONE, GOAT_PEN,
  ENGINE_HANDLE, SNACKS, inZone, collide, groundAt, rng, areaName, Z_COCKPIT,
  ROWS, EXIT_ROW, SEAT_X, rowZ, PILOT_SEAT,
} from './layout.js';

export const DURATION = 300; // flight seconds

// Physical properties of held/loose objects.
export const OBJ = {
  ext:    { r: 0.17, h: 0.5,  slow: 1,    mass: 1.2 },
  wrench: { r: 0.16, h: 0.08, slow: 1,    mass: 0.6 },
  snack:  { r: 0.13, h: 0.12, slow: 1,    mass: 0.3 },
  crate:  { r: 0.4,  h: 0.75, slow: 0.62, mass: 8 },
  bag:    { r: 0.28, h: 0.32, slow: 0.85, mass: 2 },
  goat:   { r: 0.33, h: 0.72, slow: 0.75, mass: 25 },
};

export const EVENT_INFO = {
  fire:   { name: 'Fire',              tool: 'ext',    how: 'Spray with the extinguisher' },
  spark:  { name: 'Sparking panel',    tool: 'wrench', how: 'Fix with the wrench' },
  door:   { name: 'Exit door open',    how: 'Hold E at the door to close it' },
  pax:    { name: 'Angry passenger',   how: 'Bring a snack, or hold E to calm them' },
  cargo:  { name: 'Loose crate',       how: 'Carry it back to the cargo net' },
  goat:   { name: 'Goat on the loose', how: 'Catch it and return it to the pen' },
  engine: { name: 'Engine fire',       how: 'Hold E on the red handle in the cockpit' },
  bin:    { name: 'Bin popped open',   how: 'Hold E to close it' },
  turbulence: { name: 'Turbulence',    how: 'Hold on!' },
};

const r2 = (v) => Math.round(v * 100) / 100;
const dist2 = (ax, az, bx, bz) => (ax - bx) ** 2 + (az - bz) ** 2;
const clamp = (v, lo, hi) => Math.max(lo, Math.min(hi, v));

// Direction from player to point: { d (distance), cos (dot with look vector) }
export function aimAt(p, x, y, z) {
  const ex = p.x, ey = (p.y || 0) + (p.seat ? 1.15 : 1.6), ez = p.z;
  const fx = -Math.sin(p.yaw) * Math.cos(p.pitch);
  const fy = Math.sin(p.pitch);
  const fz = -Math.cos(p.yaw) * Math.cos(p.pitch);
  const dx = x - ex, dy = y - ey, dz = z - ez;
  const d = Math.hypot(dx, dy, dz) || 1e-6;
  return { d, cos: (dx * fx + dy * fy + dz * fz) / d };
}

// Plane bank/pitch/heave from needles + turbulence. Deterministic from state.
export function attitude(S) {
  const t = S.t, tb = S.turb;
  const w = (a, b, c) => Math.sin(t * a) * 0.6 + Math.sin(t * b + 1.3) * 0.4 + Math.sin(t * c + 2.1) * 0.25;
  return {
    roll:  S.err[1] * 0.32 + tb * 0.1 * w(2.3, 3.7, 7.1),
    pitch: S.err[0] * 0.16 + tb * 0.06 * w(1.9, 4.3, 6.3),
    heave: tb * 0.14 * w(5.1, 7.7, 11.3),
  };
}

export function createState(seed, crewCount) {
  return {
    seed, crew: crewCount, t: 0, dur: DURATION, hp: 100,
    err: [0, 0],   // [pitch error, roll error] from -1 to +1
    turb: 0,       // turbulence intensity 0-1
    pilot: null,   // id of player in pilot seat
    events: [], objs: [], over: null, msgs: [], nextId: 1,
    stats: { fixed: 0, lost: 0, goat: 0, fires: 0 },
    pax: [],       // passenger positions (set by host before start)
    paxCount: 0,
  };
}

export function createSim(seed, crewIds) {
  const R = rng(seed);
  const S = createState(seed, crewIds.length);
  const players = new Map();     // id -> latest player state
  // Difficulty scales with crew: more crew → events come a bit faster
  const crewF = [1.8, 1.8, 1.4, 1.2, 1.1][Math.min(4, crewIds.length)];
  let spawnT = 10, turbT = 25 + R() * 15, turbLeft = 0, lastSnap = -99;

  const say = (text, kind = 'info') => {
    S.msgs.push({ id: S.nextId++, text, kind, t: S.t });
    if (S.msgs.length > 7) S.msgs.shift();
  };
  const addObj = (type, x, y, z, extra) => {
    const o = Object.assign({ id: S.nextId++, type, x, y, z, vx: 0, vy: 0, vz: 0, ry: R() * 6.28, holder: null, loose: true }, extra);
    S.objs.push(o); return o;
  };
  const addEv = (k, extra) => { const e = Object.assign({ id: S.nextId++, k, prog: 0, t0: S.t }, extra); S.events.push(e); return e; };
  const evOf = (k) => S.events.filter(e => e.k === k);
  const objById = (id) => S.objs.find(o => o.id === id);

  // Starting objects.
  for (const p of RACKS.ext) addObj('ext', p.x, p.y, p.z, { home: p, ry: 0, loose: false });
  for (const p of RACKS.wrench) addObj('wrench', p.x, p.y, p.z, { home: p, ry: 0, loose: false });
  for (const [x, z] of CRATE_SPOTS) addObj('crate', x, 0, z, { loose: false, ry: (R() - 0.5) * 0.2 });
  const goat = addObj('goat', (GOAT_PEN.x0 + GOAT_PEN.x1) / 2, 0, (GOAT_PEN.z0 + GOAT_PEN.z1) / 2, { loose: false, ry: 1.57, wx: 0, wz: 0, wt: 0 });

  // ---- Event spawners ----
  function spawnFire(near) {
    if (evOf('fire').length >= 4) return;
    let x, z, y = 0;
    if (near) {
      x = near.x + (R() - 0.5) * 2.4;
      z = near.z + (R() - 0.5) * 2.4;
    } else {
      const spots = [
        () => [(-1 + R() * 2) * 1.6, 0, -12 + R() * 10],
        () => [(-1 + R() * 2) * 1.4, 0, 2 + R() * 5],
        () => [(-1 + R() * 2) * 1.6, 0.4, 7 + R() * 4],
        () => [0, 0, -15.3],
      ];
      [x, y, z] = spots[Math.floor(R() * spots.length)]();
    }
    const p = { x, z }; collide(p, 0.3, y);
    addEv('fire', { x: r2(p.x), y, z: r2(p.z), a: near ? 0.3 : 0.4, hot: 0 });
    S.stats.fires++;
  }

  const spawners = {
    fire:   { w: 3.0, ok: () => evOf('fire').length < 3,
      go: () => { spawnFire(); const e = S.events.at(-1); say('Fire in the ' + areaName(e.x, e.z).toLowerCase() + '!', 'bad'); } },
    spark:  { w: 2.5, ok: () => evOf('spark').length < PANELS.length,
      go: () => {
        const free = PANELS.map((_, i) => i).filter(i => !evOf('spark').some(e => e.p === i));
        const pi = free[Math.floor(R() * free.length)];
        addEv('spark', { p: pi });
        say('Electrical fault: ' + PANELS[pi].name.toLowerCase(), 'bad');
      } },
    pax:    { w: 2.5, ok: () => evOf('pax').length < 3,
      go: () => {
        const taken = new Set(evOf('pax').map(e => e.pi));
        const n = S.paxCount || 40; let pi;
        for (let i = 0; i < 15; i++) { pi = Math.floor(R() * n); if (!taken.has(pi)) break; }
        if (taken.has(pi)) return;
        addEv('pax', { pi, a: 0, spreadT: 0 });
        say('A passenger is getting angry', 'warn');
      } },
    cargo:  { w: 2.0, ok: () => S.objs.some(o => o.type === 'crate' && !o.loose),
      go: () => {
        const cs = S.objs.filter(o => o.type === 'crate' && !o.loose);
        const c = cs[Math.floor(R() * cs.length)];
        c.loose = true; c.x = 0.3 + R() * 1.2; c.z = 10.5 + R() * 0.8;
        c.y = 0.4; c.vx = (R() - 0.5) * 2; c.vz = -4 - R() * 2; c.vy = 2.5;
        addEv('cargo', { o: c.id, grace: S.t + 2 });
        say('A crate broke loose!', 'warn');
      } },
    bin:    { w: 1.8, ok: () => evOf('bin').length < BINS.length,
      go: () => {
        const free = BINS.map((_, i) => i).filter(i => !evOf('bin').some(e => e.b === i));
        const bi = free[Math.floor(R() * free.length)], b = BINS[bi];
        addEv('bin', { b: bi });
        const nbags = S.objs.filter(o => o.type === 'bag').length;
        if (nbags < 16) {
          for (let k = 0; k < 2 + Math.floor(R() * 2); k++) {
            addObj('bag', b.side * 1.1 + (R() - 0.5) * 0.3, 2.1, b.z + (k - 1) * 0.5,
              { vx: -b.side * (1.2 + R() * 1.8), vy: 1.2 + R() * 0.6, vz: (R() - 0.5) * 0.8 });
          }
        }
        say('Overhead bin popped open!', 'warn');
      } },
    door:   { w: 1.3, ok: () => S.t / S.dur > 0.15 && !evOf('door').length,
      go: () => { addEv('door', { side: R() < 0.5 ? -1 : 1, prog: 0 }); say('EXIT DOOR OPEN! Hold on!', 'bad'); } },
    goat:   { w: 1.5, ok: () => !goat.loose && !goat.gone && goat.holder == null,
      go: () => {
        goat.loose = true; goat.x = -0.5; goat.y = 0.1; goat.vy = 3.5;
        goat.vx = 2.8; goat.wt = 0;
        addEv('goat', { o: goat.id, grace: S.t + 2 });
        say('The goat escaped. Again.', 'warn');
      } },
    engine: { w: 1.0, ok: () => S.t / S.dur > 0.3 && !evOf('engine').length,
      go: () => { addEv('engine', { side: R() < 0.5 ? -1 : 1 }); say('ENGINE FIRE! Pull the cockpit handle!', 'bad'); } },
  };

  function maybeSpawn() {
    const list = Object.entries(spawners).filter(([, s]) => s.ok());
    if (!list.length) return;
    let tot = list.reduce((a, [, s]) => a + s.w, 0), pick = R() * tot;
    for (const [, s] of list) { pick -= s.w; if (pick <= 0) { s.go(); return; } }
    list[list.length - 1][1].go();
  }

  // Count of active players helping with an event.
  function helpers(e, x, y, z, range) {
    let n = 0;
    for (const p of players.values()) {
      if (p.act === e.id && !p.seat && aimAt(p, x, y, z).d < range) n++;
    }
    return n;
  }
  const holding = (p, type) => { const o = p.held != null && objById(p.held); return o && o.type === type ? o : null; };

  // ---- Object physics (Euler with wall/floor collide) ----
  function stepObj(o, dt, att) {
    if (!o.loose || o.holder != null) return;
    const { r, h, mass } = OBJ[o.type] || OBJ.crate;

    // Gravity adjusted for plane attitude.
    const gx = Math.sin(att.roll) * 9.8;
    const gz = Math.sin(att.pitch) * 9.8;
    const gy = -9.8;

    o.vx += gx * dt;
    o.vy += gy * dt;
    o.vz += gz * dt;

    // Suction from open door.
    const door = S.events.find(e => e.k === 'door');
    if (door) {
      const dx = door.side * 2.15 - o.x, dz = EXIT_Z - o.z;
      const d = Math.hypot(dx, dz) + 0.5;
      const strength = 18 / (d * d) * dt;
      o.vx += dx * strength; o.vz += dz * strength;
    }

    // Turbulence impulse.
    if (S.turb > 0.3 && Math.random() < dt * S.turb * 3) {
      o.vx += (Math.random() - 0.5) * S.turb * 5;
      o.vy += Math.random() * S.turb * 3;
      o.vz += (Math.random() - 0.5) * S.turb * 4;
    }

    // Drag.
    const drag = o.type === 'goat' ? 1.8 : 2.2;
    const fac = Math.max(0, 1 - drag * dt);
    o.vx *= fac; o.vz *= fac;

    o.x += o.vx * dt; o.y += o.vy * dt; o.z += o.vz * dt;
    o.ry += (o.vx + o.vz) * 0.3 * dt;

    // Floor.
    const floor = groundAt(o.x, o.z);
    if (o.y < floor) {
      o.y = floor;
      if (o.vy < -1) { o.vy = -o.vy * (o.type === 'goat' ? 0.3 : 0.25); }
      else o.vy = 0;
      o.vx *= 0.72; o.vz *= 0.72;
    }

    // Wall collision (simple push-out).
    const p2 = { x: o.x, z: o.z }; collide(p2, r, o.y);
    if (p2.x !== o.x) { o.vx *= -0.3; o.x = p2.x; }
    if (p2.z !== o.z) { o.vz *= -0.3; o.z = p2.z; }

    // If sucked out door, gone.
    if (door) {
      const dist = Math.hypot(o.x - door.side * 2.15, o.z - EXIT_Z);
      if (dist < 0.3 && o.y < 2.2) {
        S.objs = S.objs.filter(x => x !== o);
        S.stats.lost++;
        if (o.type !== 'bag') say((o.type === 'goat' ? 'The goat' : 'Something') + ' flew out the door!', 'bad');
      }
    }
  }

  // ---- Passenger physics (simplified spring + ragdoll) ----
  function stepPax(dt, att) {
    const door = S.events.find(e => e.k === 'door');
    for (const pax of S.pax) {
      if (pax.holder != null) continue;
      // Seated drag back to seat position.
      const homeX = pax.x, homeZ = pax.z;
      const ang = att.roll * 9.8;
      const angZ = att.pitch * 9.8;
      let pulled = false;
      if (door && !pax.standing) {
        const d = Math.hypot(pax.x - door.side * 2.15, pax.z - EXIT_Z) + 0.5;
        if (d < 8) { pax.vx += (door.side * 2.15 - pax.x) / d * 12 * dt; pax.vz += (EXIT_Z - pax.z) / d * 12 * dt; pulled = true; }
      }
      if (!pulled) {
        // Spring back to seat.
        const dx = homeX - pax.x, dz = homeZ - pax.z;
        pax.vx += dx * 4 * dt; pax.vz += dz * 4 * dt;
      }
      pax.vx += ang * 0.15 * dt;
      pax.vz += angZ * 0.1 * dt;
      if (S.turb > 0.5 && Math.random() < dt * S.turb * 2) {
        pax.vx += (Math.random() - 0.5) * S.turb * 2;
        pax.vz += (Math.random() - 0.5) * S.turb * 1.5;
      }
      pax.vx *= 0.88; pax.vz *= 0.88;
      pax.x += pax.vx * dt; pax.z += pax.vz * dt;

      // If sucked out door.
      if (door) {
        const dist = Math.hypot(pax.x - door.side * 2.15, pax.z - EXIT_Z);
        if (dist < 0.5) {
          S.stats.lost++;
          say('A passenger flew out the door!', 'bad');
          S.pax = S.pax.filter(q => q !== pax);
          S.paxCount = S.pax.length;
          S.hp = Math.max(0, S.hp - 8);
        }
      }
    }
  }

  // ---- Goat AI ----
  function stepGoat(dt, att) {
    if (!goat.loose || goat.holder != null || goat.gone) return;
    goat.wt -= dt;
    if (goat.wt <= 0) {
      // Run away from nearest player.
      let closestD = 999, closestP = null;
      for (const p of players.values()) {
        const d = Math.hypot(p.x - goat.x, p.z - goat.z);
        if (d < closestD) { closestD = d; closestP = p; }
      }
      if (closestP && closestD < 4) {
        const dx = goat.x - closestP.x, dz = goat.z - closestP.z;
        const d = Math.hypot(dx, dz) + 0.1;
        goat.wx = dx / d * (3 + Math.random()); goat.wz = dz / d * (3 + Math.random());
      } else {
        goat.wx = (R() - 0.5) * 4; goat.wz = (R() - 0.5) * 4;
      }
      goat.wt = 0.3 + R() * 0.6;
    }
    // Apply walk velocity.
    goat.vx += (goat.wx - goat.vx) * Math.min(1, dt * 6);
    goat.vz += (goat.wz - goat.vz) * Math.min(1, dt * 6);
    goat.vy -= 9.8 * dt;
    goat.x += goat.vx * dt; goat.y += goat.vy * dt; goat.z += goat.vz * dt;
    if (goat.y <= 0) { goat.y = 0; goat.vy = 0; }
    const gp = { x: goat.x, z: goat.z }; collide(gp, 0.33, goat.y); goat.x = gp.x; goat.z = gp.z;
  }

  // ---- Events step ----
  function stepEvents(dt) {
    let drain = 0;
    for (const e of [...S.events]) {
      switch (e.k) {

        case 'fire': {
          e.a = Math.min(1, e.a + 0.03 * dt);
          // Extinguisher check: any player using 'ext' and aimed close.
          for (const p of players.values()) {
            if (!p.use || !holding(p, 'ext')) continue;
            const a = aimAt(p, e.x, e.y + 0.4, e.z);
            if (a.d < 3.8 && a.cos > 0.88) e.a -= 0.65 * dt;
          }
          if (e.a <= 0) { resolve(e, 'Fire out!'); break; }
          e.hot = e.a > 0.8 ? e.hot + dt : Math.max(0, e.hot - dt * 0.5);
          if (e.hot > 10) { e.hot = 0; spawnFire(e); say('The fire is spreading!', 'bad'); }
          drain += 0.25 * e.a;
          break;
        }

        case 'spark': {
          const pn = PANELS[e.p];
          for (const p of players.values()) {
            if (!p.use || !holding(p, 'wrench')) continue;
            const a = aimAt(p, pn.x, pn.y, pn.z);
            if (a.d < 2.0 && a.cos > 0.75) e.prog += dt / 2.5;
          }
          if (e.prog >= 1) { resolve(e, 'Panel fixed'); break; }
          drain += 0.14;
          break;
        }

        case 'door': {
          const n = helpers(e, e.side * 2.15, 1.1, EXIT_Z, 2.0);
          e.prog = n ? e.prog + n * dt / 2.5 : Math.max(0, e.prog - dt * 0.12);
          if (e.prog >= 1) { resolve(e, 'Door shut. Phew.'); break; }
          drain += 0.44;
          break;
        }

        case 'pax': {
          const px = S.pax[e.pi];
          e.a = Math.min(1, e.a + dt / 28);
          if (px) {
            const n = helpers(e, px.x, 1.1, px.z, 2.6);
            e.prog = n ? e.prog + n * dt / 4 : Math.max(0, e.prog - dt * 0.25);
            if (e.prog >= 1) { resolve(e, 'Passenger calmed down'); break; }
          }
          if (e.a >= 1) {
            drain += 0.16;
            e.spreadT = (e.spreadT || 0) + dt;
            if (e.spreadT > 15 && px && evOf('pax').length < 4) {
              e.spreadT = 0;
              const nb = S.pax.find(q => q !== px && Math.abs(q.row - px.row) <= 1 && !S.events.some(x => x.k === 'pax' && x.pi === q.i));
              if (nb) { addEv('pax', { pi: nb.i, a: 0.5, spreadT: 0 }); say('The anger is spreading...', 'warn'); }
            }
          }
          break;
        }

        case 'cargo': {
          const c = objById(e.o);
          if (!c) { S.events = S.events.filter(x => x !== e); break; }
          if (c.holder == null && !(e.grace > S.t) && inZone(CARGO_ZONE, c.x, c.z) && c.y < 0.25) {
            c.loose = false; c.vx = c.vy = c.vz = 0;
            resolve(e, 'Crate secured!'); break;
          }
          drain += 0.08;
          break;
        }

        case 'goat': {
          if (goat.gone) { S.events = S.events.filter(x => x !== e); break; }
          if (goat.holder == null && !(e.grace > S.t) && inZone(GOAT_PEN, goat.x, goat.z) && goat.y < 0.3) {
            goat.loose = false; goat.vx = goat.vy = goat.vz = 0;
            S.stats.goat++;
            resolve(e, 'Goat back in the pen!'); break;
          }
          drain += 0.05;
          break;
        }

        case 'engine': {
          const n = helpers(e, ENGINE_HANDLE.x, ENGINE_HANDLE.y, ENGINE_HANDLE.z, 1.6);
          e.prog = n ? e.prog + n * dt / 3 : Math.max(0, e.prog - dt * 0.1);
          if (e.prog >= 1) { resolve(e, 'Engine fire suppressed!'); break; }
          drain += 0.4;
          break;
        }

        case 'bin': {
          const b = BINS[e.b];
          const n = helpers(e, b.side * 1.75, 2.1, b.z, 2.0);
          e.prog = n ? e.prog + n * dt / 1.8 : Math.max(0, e.prog - dt * 0.2);
          if (e.prog >= 1) { resolve(e, 'Bin latched'); break; }
          break;
        }
      }
    }
    return drain;
  }

  function resolve(e, text) {
    S.events = S.events.filter(x => x !== e);
    S.stats.fixed++;
    if (text) say(text, 'good');
  }

  // ---- Pilot input ----
  function stepPilot(dt) {
    const pilotP = players.get(S.pilot);
    if (!pilotP || !pilotP.seat) { S.pilot = null; }
    // With no pilot, needles drift off.
    const drift = S.pilot ? 0 : 0.18 * dt;
    if (pilotP && pilotP.seat) {
      const pi = pilotP.pi || [0, 0];
      S.err[0] = clamp(S.err[0] + pi[1] * dt * 1.4, -1, 1);
      S.err[1] = clamp(S.err[1] + pi[0] * dt * 1.4, -1, 1);
      // Self-centering when holding near centre.
      S.err[0] += -S.err[0] * 0.3 * dt;
      S.err[1] += -S.err[1] * 0.3 * dt;
    } else {
      S.err[0] = clamp(S.err[0] + (R() - 0.5) * drift * 2, -1, 1);
      S.err[1] = clamp(S.err[1] + (R() - 0.5) * drift * 2, -1, 1);
    }
  }

  // ---- Main fixed step (call at 50 Hz) ----
  function step(dt) {
    if (S.over) return;
    S.t += dt;
    const att = attitude(S);

    // Turbulence lifecycle.
    turbT -= dt;
    if (turbLeft > 0) {
      turbLeft -= dt;
      S.turb = Math.min(1, S.turb + dt * 1.2);
      if (turbLeft <= 0) { S.turb = Math.max(0, S.turb - 0.5); say('Turbulence easing...', 'info'); }
    } else {
      S.turb = Math.max(0, S.turb - dt * 0.4);
    }
    if (turbT <= 0) {
      turbLeft = 4 + R() * 6;
      turbT = 20 + R() * 25;
      say('TURBULENCE! Brace!', 'warn');
    }

    // Event step.
    const drain = stepEvents(dt);

    // Hull damage from active events.
    if (drain > 0) S.hp = Math.max(0, S.hp - drain * dt);

    // Pilot error damage.
    const errMag = Math.hypot(S.err[0], S.err[1]);
    if (errMag > 0.5) S.hp = Math.max(0, S.hp - (errMag - 0.5) * 0.08 * dt);

    // Object physics.
    for (const o of [...S.objs]) stepObj(o, dt, att);
    stepGoat(dt, att);
    stepPax(dt, att);
    stepPilot(dt);

    // Spawn new events.
    spawnT -= dt;
    if (spawnT <= 0) {
      maybeSpawn();
      spawnT = crewF * (8 + R() * 12) * (1 - 0.4 * S.t / S.dur);
    }

    // Check for game over.
    if (S.hp <= 0) {
      S.over = { win: false, why: 'The hull gave out', t: S.t }; return;
    }
    if (S.t >= S.dur) {
      const landing = errMag < 0.2 ? 3 : errMag < 0.5 ? 2 : 1;
      const hpBonus = S.hp > 90 ? 1 : 0;
      S.over = { win: true, stars: Math.min(3, landing + hpBonus), why: landWhy(landing, Math.ceil(S.hp)), t: S.t };
    }
  }

  function landWhy(stars, hp) {
    if (stars >= 3) return `Perfect landing! Hull at ${hp}%`;
    if (stars === 2) return `Bumpy but landed. Hull at ${hp}%`;
    return `Survived! Barely. Hull at ${hp}%`;
  }

  // ---- Player actions (sent from clients) ----
  function action(playerId, a) {
    const p = players.get(playerId);
    switch (a.k) {
      case 'pick': {
        if (p && p.held == null) {
          if (a.o === 'snacks') {
            const s = addObj('snack', SNACKS.x, SNACKS.y, SNACKS.z, {});
            s.holder = playerId; p.held = s.id;
          } else {
            const o = objById(a.o);
            if (o && o.holder == null) { o.holder = playerId; if (p) p.held = o.id; }
          }
        }
        break;
      }
      case 'drop': {
        if (p && p.held != null) {
          const o = objById(p.held);
          if (o) {
            o.holder = null; o.loose = true;
            o.vx = (a.vx || 0) * 0.9; o.vy = (a.vy || 0) * 0.9; o.vz = (a.vz || 0) * 0.9;
            if (p) { o.x = p.x; o.z = p.z; o.y = p.y + 1.2; }
          }
          if (p) p.held = null;
        }
        break;
      }
      case 'give': {
        if (p && p.held != null) {
          const o = objById(p.held);
          if (o && o.type === 'snack') {
            const e = S.events.find(e => e.k === 'pax' && e.pi === a.pi);
            if (e) {
              S.objs = S.objs.filter(x => x !== o);
              resolve(e, 'Passenger is happier now!');
              if (p) p.held = null;
            }
          }
        }
        break;
      }
      case 'seat': {
        if (p) { S.pilot = playerId; p.seat = true; p.held = null; }
        break;
      }
      case 'unseat': {
        if (p && S.pilot === playerId) { S.pilot = null; p.seat = false; }
        break;
      }
    }
  }

  function setPlayer(id, state) { players.set(id, state); }
  function removePlayer(id) { players.delete(id); if (S.pilot === id) S.pilot = null; }

  // ---- Snapshots for networking ----
  function snapshot() {
    return {
      t: r2(S.t), hp: r2(S.hp), err: S.err.map(r2), turb: r2(S.turb), pilot: S.pilot,
      events: S.events.map(e => ({ ...e })),
      objs: S.objs.filter(o => o.holder == null).map(o => ({
        id: o.id, type: o.type, x: r2(o.x), y: r2(o.y), z: r2(o.z),
        vx: r2(o.vx), vy: r2(o.vy), vz: r2(o.vz), ry: r2(o.ry), loose: o.loose, gone: !!o.gone,
      })),
      pax: S.pax.map(p => ({ i: p.i, x: r2(p.x), z: r2(p.z) })),
      msgs: S.msgs.slice(-3),
      over: S.over,
      nextId: S.nextId,
      stats: { ...S.stats },
    };
  }

  function applySnapshot(state, snap) {
    Object.assign(state, {
      t: snap.t, hp: snap.hp, err: snap.err, turb: snap.turb,
      pilot: snap.pilot, events: snap.events, over: snap.over, nextId: snap.nextId,
      stats: snap.stats || {},
    });
    if (snap.msgs) state.msgs = snap.msgs;
    // Merge objects.
    for (const so of snap.objs) {
      let o = state.objs.find(x => x.id === so.id);
      if (!o) { o = { ...so }; state.objs.push(o); }
      else Object.assign(o, so);
      if (so.gone) state.objs = state.objs.filter(x => x !== o);
    }
    // Remove objects that disappeared.
    const snapIds = new Set(snap.objs.map(o => o.id));
    state.objs = state.objs.filter(o => o.holder != null || snapIds.has(o.id));
    // Pax positions.
    if (snap.pax) for (const sp of snap.pax) { const p = state.pax[sp.i]; if (p) { p.x = sp.x; p.z = sp.z; } }
  }

  return { S, step, action, setPlayer, removePlayer, snapshot, applySnapshot };
}

// Guest-side snapshot apply (no simulation step needed).
export function applySnapshot(state, snap) {
  Object.assign(state, {
    t: snap.t, hp: snap.hp, err: snap.err, turb: snap.turb,
    pilot: snap.pilot, events: snap.events, over: snap.over,
    stats: snap.stats || {},
  });
  if (snap.msgs) state.msgs = snap.msgs;
  for (const so of snap.objs) {
    let o = state.objs.find(x => x.id === so.id);
    if (!o) { o = { ...so }; state.objs.push(o); }
    else Object.assign(o, so);
  }
  const snapIds = new Set(snap.objs.map(o => o.id));
  state.objs = state.objs.filter(o => o.holder != null || snapIds.has(o.id));
  if (snap.pax && state.pax) for (const sp of snap.pax) { const p = state.pax[sp.i]; if (p) { p.x = sp.x; p.z = sp.z; } }
}
