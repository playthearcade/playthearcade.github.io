// The flight simulation. Only the host runs step(); everyone else mirrors the
// host's snapshots. Solo flights are a host with one player.
import {
  CEIL, EXIT_Z, PANELS, BINS, RACKS, CRATE_SPOTS, CARGO_ZONE, GOAT_PEN, ENGINE_HANDLE, SNACKS,
  inZone, collide, groundAt, rng, areaName, Z_COCKPIT,
} from './layout.js';

export const DURATION = 300;            // seconds from takeoff to landing
export const OBJ = {                    // radius, height, carry slowdown
  ext: { r: 0.17, h: 0.5, slow: 1 },
  wrench: { r: 0.16, h: 0.08, slow: 1 },
  snack: { r: 0.13, h: 0.12, slow: 1 },
  crate: { r: 0.4, h: 0.75, slow: 0.62 },
  bag: { r: 0.28, h: 0.32, slow: 0.85 },
  goat: { r: 0.33, h: 0.72, slow: 0.75 },
};
export const EVENT_INFO = {
  fire: { name: 'Fire', tool: 'ext', how: 'Spray it with an extinguisher' },
  spark: { name: 'Sparking panel', tool: 'wrench', how: 'Fix it with a wrench' },
  door: { name: 'Exit door open', how: 'Hold E at the door to shut it' },
  pax: { name: 'Angry passenger', how: 'Bring a snack, or hold E to calm them' },
  cargo: { name: 'Loose crate', how: 'Carry it back to the cargo net' },
  goat: { name: 'Goat on the loose', how: 'Catch it and put it in its pen' },
  engine: { name: 'Engine fire', how: 'Hold E on the red handle in the cockpit' },
  bin: { name: 'Bin popped open', how: 'Hold E to shut it' },
};

const r2 = (v) => Math.round(v * 100) / 100;
const dist2 = (ax, az, bx, bz) => (ax - bx) ** 2 + (az - bz) ** 2;

// Where a player is looking, and whether a point is in front of them.
export function aimAt(p, x, y, z) {
  const ex = p.x, ey = (p.y || 0) + (p.seat ? 1.15 : 1.6), ez = p.z;
  const fx = -Math.sin(p.yaw) * Math.cos(p.pitch), fy = Math.sin(p.pitch), fz = -Math.cos(p.yaw) * Math.cos(p.pitch);
  const dx = x - ex, dy = y - ey, dz = z - ez, d = Math.hypot(dx, dy, dz) || 1e-6;
  return { d, cos: (dx * fx + dy * fy + dz * fz) / d };
}

// The plane's bank and pitch (radians): from the needles plus turbulence.
// Everyone computes this from the shared state, so it's the same everywhere.
export function attitude(S) {
  const t = S.t, tb = S.turb;
  const wob = (a, b, c) => Math.sin(t * a) * 0.6 + Math.sin(t * b + 1.3) * 0.4 + Math.sin(t * c + 2.1) * 0.25;
  return {
    roll: S.err[1] * 0.3 + tb * 0.09 * wob(2.3, 3.7, 7.1),
    pitch: S.err[0] * 0.14 + tb * 0.05 * wob(1.9, 4.3, 6.3),
    heave: tb * 0.12 * wob(5.1, 7.7, 11.3),
  };
}

export function createState(seed, crew) {
  return {
    seed, crew, t: 0, dur: DURATION, hp: 100, err: [0, 0], turb: 0, pilot: null,
    events: [], objs: [], over: null, msgs: [], nextId: 1,
    stats: { fixed: 0, lost: 0, goat: 0, fires: 0 },
  };
}

export function createSim(seed, crewIds) {
  const R = rng(seed);
  const S = createState(seed, crewIds.length);
  const players = new Map();          // id -> latest player state
  let spawnT = 8, turbT = 20 + R() * 15, turbLeft = 0, drift = [0, 0], respawns = [];
  const crewF = [1.7, 1.7, 1.3, 1.1, 1][Math.min(4, crewIds.length)];

  const say = (text, kind = 'info') => { S.msgs.push({ id: S.nextId++, text, kind, t: S.t }); if (S.msgs.length > 6) S.msgs.shift(); };
  const obj = (type, x, y, z, extra) => {
    const o = Object.assign({ id: S.nextId++, type, x, y, z, vx: 0, vy: 0, vz: 0, ry: R() * 6.28, holder: null, loose: true }, extra);
    S.objs.push(o); return o;
  };
  const addEvent = (k, extra) => { const e = Object.assign({ id: S.nextId++, k, prog: 0, t0: S.t }, extra); S.events.push(e); return e; };
  const evOf = (k) => S.events.filter(e => e.k === k);
  const objById = (id) => S.objs.find(o => o.id === id);

  // Starting objects.
  for (const p of RACKS.ext) obj('ext', p.x, p.y, p.z, { home: p, ry: 0, loose: false });
  for (const p of RACKS.wrench) obj('wrench', p.x, p.y, p.z, { home: p, ry: 0, loose: false });
  for (const [x, z] of CRATE_SPOTS) obj('crate', x, 0, z, { loose: false, ry: (R() - 0.5) * 0.2 });
  const goat = obj('goat', (GOAT_PEN.x0 + GOAT_PEN.x1) / 2, 0, (GOAT_PEN.z0 + GOAT_PEN.z1) / 2, { loose: false, ry: 1.57, wx: 0, wz: 0, wt: 0 });

  // ---- Events ----
  function spawnFire(near) {
    if (evOf('fire').length >= 4) return;
    let x, z, y = 0;
    if (near) { x = near.x + (R() - 0.5) * 2.4; z = near.z + (R() - 0.5) * 2.4; }
    else {
      const spots = [() => [-1.85, 1.0, 5.6], () => [(R() - 0.5) * 0.8, 0, -12 + R() * 15], () => [(R() - 0.5) * 3, 0, 9.6 + R() * 1.8], () => [0, 0, -15.3], () => [(R() - 0.5) * 2, 0, 4.5 + R() * 4]];
      [x, y, z] = spots[Math.floor(R() * spots.length)]();
    }
    const p = { x, z }; collide(p, 0.3, y);
    addEvent('fire', { x: r2(p.x), y, z: r2(p.z), a: near ? 0.35 : 0.45, hot: 0 });
    S.stats.fires++;
  }
  const spawners = {
    fire: { w: 3, ok: () => evOf('fire').length < 3, go: () => { spawnFire(); say('Fire in the ' + areaName(S.events.at(-1).x, S.events.at(-1).z).toLowerCase() + '!', 'bad'); } },
    spark: { w: 3, ok: () => evOf('spark').length < PANELS.length, go: () => {
      const free = PANELS.map((p, i) => i).filter(i => !evOf('spark').some(e => e.p === i));
      const p = free[Math.floor(R() * free.length)]; addEvent('spark', { p }); say('Electrical fault: ' + PANELS[p].name.toLowerCase() + ' panel', 'bad');
    } },
    pax: { w: 3, ok: () => evOf('pax').length < 3, go: () => {
      const taken = new Set(evOf('pax').map(e => e.pi));
      const n = S.paxCount || 50; let pi; for (let i = 0; i < 10; i++) { pi = Math.floor(R() * n); if (!taken.has(pi)) break; }
      if (taken.has(pi)) return;
      addEvent('pax', { pi, a: 0, spreadT: 0 }); say('A passenger is getting angry', 'warn');
    } },
    cargo: { w: 2, ok: () => S.objs.some(o => o.type === 'crate' && !o.loose), go: () => {
      const cs = S.objs.filter(o => o.type === 'crate' && !o.loose); const c = cs[Math.floor(R() * cs.length)];
      c.loose = true; c.x = 0.3 + R() * 1.5; c.z = 10.2 + R() * 1.0; c.y = 0.3; c.vx = (R() - 0.5) * 2; c.vz = -3 - R() * 2; c.vy = 2;
      addEvent('cargo', { o: c.id, grace: S.t + 2 }); say('A crate broke out of the cargo net', 'warn');
    } },
    bin: { w: 2, ok: () => evOf('bin').length < 2, go: () => {
      const free = BINS.map((b, i) => i).filter(i => !evOf('bin').some(e => e.b === i));
      const bi = free[Math.floor(R() * free.length)], b = BINS[bi];
      addEvent('bin', { b: bi });
      if (S.objs.filter(o => o.type === 'bag').length < 14) for (let k = 0; k < 2; k++) obj('bag', b.side * 1.3, 2.0, b.z + (k - 0.5) * 0.5, { vx: -b.side * (1 + R() * 1.5), vy: 0.5 });
      say('Overhead bin popped open', 'warn');
    } },
    door: { w: 1.2, ok: () => S.t / S.dur > 0.15 && !evOf('door').length, go: () => { addEvent('door', { side: R() < 0.5 ? -1 : 1 }); say('EXIT DOOR OPEN! Hold on!', 'bad'); } },
    goat: { w: 1.3, ok: () => !goat.loose && !goat.gone && goat.holder == null, go: () => {
      goat.loose = true; goat.x = -0.5; goat.vy = 3; goat.vx = 2.5; goat.wt = 0; addEvent('goat', { o: goat.id, grace: S.t + 2 }); say('The goat got out. Again.', 'warn');
    } },
    engine: { w: 1, ok: () => S.t / S.dur > 0.25 && !evOf('engine').length, go: () => { addEvent('engine', { side: R() < 0.5 ? -1 : 1 }); say('ENGINE FIRE! Pull the handle in the cockpit', 'bad'); } },
  };
  function spawnEvent() {
    const list = Object.entries(spawners).filter(([, s]) => s.ok());
    let tot = list.reduce((a, [, s]) => a + s.w, 0), pick = R() * tot;
    for (const [, s] of list) { pick -= s.w; if (pick <= 0) { s.go(); return; } }
  }
  function resolve(e, text) {
    S.events = S.events.filter(x => x !== e);
    S.stats.fixed++;
    if (text) say(text, 'good');
  }

  // Players who are holding E on an event (and close enough) speed it up.
  function helpers(e, x, y, z, range) {
    let n = 0;
    for (const p of players.values()) if (p.act === e.id && !p.seat && aimAt(p, x, y, z).d < range) n++;
    return n;
  }
  const holding = (p, type) => { const o = p.held != null && objById(p.held); return o && o.type === type ? o : null; };

  function stepEvents(dt) {
    let drain = 0;
    for (const e of [...S.events]) {
      switch (e.k) {
        case 'fire': {
          e.a = Math.min(1, e.a + 0.035 * dt);
          for (const p of players.values()) {
            if (!p.use || !holding(p, 'ext')) continue;
            const a = aimAt(p, e.x, e.y + 0.35, e.z);
            if (a.d < 3.6 && a.cos > 0.9) e.a -= 0.55 * dt;
          }
          if (e.a <= 0) { resolve(e, 'Fire out!'); break; }
          e.hot = e.a > 0.8 ? e.hot + dt : 0;
          if (e.hot > 9) { e.hot = 0; spawnFire(e); say('The fire is spreading!', 'bad'); }
          drain += 0.22 * e.a;
          break;
        }
        case 'spark': {
          const pn = PANELS[e.p];
          for (const p of players.values()) {
            if (!p.use || !holding(p, 'wrench')) continue;
            const a = aimAt(p, pn.x, pn.y, pn.z);
            if (a.d < 1.9 && a.cos > 0.75) e.prog += dt / 2.2;
          }
          if (e.prog >= 1) { resolve(e, 'Panel fixed'); break; }
          drain += 0.13;
          break;
        }
        case 'door': {
          const n = helpers(e, e.side * 2.15, 1.1, EXIT_Z, 1.9);
          e.prog = n ? e.prog + n * dt / 2.2 : Math.max(0, e.prog - dt * 0.15);
          if (e.prog >= 1) { resolve(e, 'Door shut. Phew.'); break; }
          drain += 0.42;
          break;
        }
        case 'pax': {
          const px = S.pax && S.pax[e.pi];
          e.a = Math.min(1, e.a + dt / 26);
          if (px) {
            const n = helpers(e, px.x, 1.1, px.z, 2.4);
            e.prog = n ? e.prog + n * dt / 3.5 : Math.max(0, e.prog - dt * 0.3);
            if (e.prog >= 1) { resolve(e, 'Passenger calmed down'); break; }
          }
          if (e.a >= 1) {
            drain += 0.14;
            e.spreadT += dt;
            if (e.spreadT > 14 && px && evOf('pax').length < 4) {
              e.spreadT = 0;
              const nb = S.pax.find(q => q !== px && Math.abs(q.row - px.row) <= 1 && !S.events.some(x => x.k === 'pax' && x.pi === q.i));
              if (nb) { addEvent('pax', { pi: nb.i, a: 0.5, spreadT: 0 }); say('The anger is spreading...', 'warn'); }
            }
          }
          break;
        }
        case 'cargo': {
          const c = objById(e.o);
          if (!c) { S.events = S.events.filter(x => x !== e); break; }
          if (c.holder == null && !(e.grace > S.t) && inZone(CARGO_ZONE, c.x, c.z) && c.y < 0.2) {
            c.loose = false; c.vx = c.vz = 0; resolve(e, 'Crate strapped down');
            break;
          }
          drain += c.z < 4 ? 0.12 : 0.06;
          break;
        }
        case 'goat': {
          if (goat.gone) { S.events = S.events.filter(x => x !== e); break; }
          if (goat.holder == null && !(e.grace > S.t) && inZone(GOAT_PEN, goat.x, goat.z) && goat.y < 0.2) { goat.loose = false; S.stats.goat++; resolve(e, 'Goat back in its pen'); break; }
          drain += 0.08;
          break;
        }
        case 'engine': {
          const n = helpers(e, ENGINE_HANDLE.x, ENGINE_HANDLE.y, ENGINE_HANDLE.z, 1.7);
          e.prog = n ? e.prog + n * dt / 2.4 : Math.max(0, e.prog - dt * 0.1);
          if (e.prog >= 1) { resolve(e, 'Engine fire out'); break; }
          drain += 0.28;
          break;
        }
        case 'bin': {
          const b = BINS[e.b];
          const n = helpers(e, b.side * 1.75, 2.15, b.z, 2.2);
          e.prog = n ? e.prog + n * dt / 0.9 : Math.max(0, e.prog - dt * 0.3);
          if (e.prog >= 1) { resolve(e, null); break; }
          drain += 0.04;
          break;
        }
      }
    }
    return drain;
  }

  // ---- Objects ----
  const handPos = (p) => {
    const fx = -Math.sin(p.yaw), fz = -Math.cos(p.yaw);
    return { x: p.x + fx * 0.55, y: (p.seat ? 0.6 : 0.95) + Math.sin(p.pitch) * 0.3, z: p.z + fz * 0.55 };
  };
  function stepObjects(dt, att) {
    const door = evOf('door')[0];
    const gx = Math.sin(att.roll) * 9.8, gz = Math.sin(att.pitch) * 9.8;
    for (const o of [...S.objs]) {
      const P = OBJ[o.type];
      if (o.holder != null) {
        const p = players.get(o.holder);
        if (!p) { o.holder = null; continue; }
        const h = handPos(p); o.x = h.x; o.y = Math.max(0, h.y - P.h / 2); o.z = h.z; o.vx = o.vy = o.vz = 0; o.ry = p.yaw;
        continue;
      }
      if (!o.loose) continue;
      if (o.type === 'goat') goatBrain(o, dt);
      const g = groundAt(o.x, o.z, o.y);
      const onGround = o.y <= g + 0.01;
      o.vy -= 9.8 * dt;
      if (onGround) {
        if (Math.hypot(gx, gz) > 1.2) { o.vx += gx * dt * 0.8; o.vz += gz * dt * 0.8; }
        const f = Math.exp(-(o.type === 'crate' ? 5 : 3.5) * dt);
        if (o.type !== 'goat') { o.vx *= f; o.vz *= f; }
      }
      if (S.turb > 0.3 && R() < S.turb * dt * 1.5) { o.vx += (R() - 0.5) * 3 * S.turb; o.vz += (R() - 0.5) * 3 * S.turb; o.vy += R() * 3 * S.turb; }
      if (door) {
        const dx = door.side * 2.2 - o.x, dz = EXIT_Z - o.z, d = Math.hypot(dx, dz);
        if (d < 9) { const k = (o.type === 'crate' ? 6 : 12) / (d + 1) * dt; o.vx += dx / d * k * 3; o.vz += dz / d * k * 3; }
        if (d < 0.7 && Math.abs(o.x) > 1.75) { lose(o); continue; }
      }
      o.x += o.vx * dt; o.y += o.vy * dt; o.z += o.vz * dt;
      const g2 = groundAt(o.x, o.z, o.y + 0.05);
      if (o.y < g2) { o.y = g2; o.vy = o.vy < -2 ? -o.vy * 0.25 : 0; }
      if (o.y + P.h > CEIL) { o.y = CEIL - P.h; o.vy = Math.min(0, o.vy); }
      const hit = collide(o, P.r, o.y);
      if (hit.hitX) o.vx = Math.abs(o.vx) * hit.hitX * 0.35;
      if (hit.hitZ) o.vz = Math.abs(o.vz) * hit.hitZ * 0.35;
      // Players kick things out of the way.
      for (const p of players.values()) {
        if (p.seat) continue;
        const dx = o.x - p.x, dz = o.z - p.z, d = Math.hypot(dx, dz), m = P.r + 0.3;
        if (d < m && d > 1e-4 && o.y < 1) { const k = (m - d) / d; o.x += dx * k; o.z += dz * k; o.vx += dx / d * 1.2; o.vz += dz / d * 1.2; }
      }
      if (o.type === 'snack' && (o.life = (o.life || 0) + dt) > 40) S.objs = S.objs.filter(x => x !== o);
    }
    for (const r of [...respawns]) if (S.t >= r.t) { obj(r.type, r.home.x, r.home.y, r.home.z, { home: r.home, ry: 0, loose: false }); respawns = respawns.filter(x => x !== r); }
  }
  function lose(o) {
    S.objs = S.objs.filter(x => x !== o);
    S.stats.lost++;
    if (o.home) respawns.push({ type: o.type, home: o.home, t: S.t + 10 });
    if (o.type === 'goat') { o.gone = true; say('The goat went out the door. Goodbye, goat.', 'bad'); S.hp -= 5; }
    else if (o.type === 'crate') say('A crate fell out of the plane', 'warn');
    else if (o.type === 'ext' || o.type === 'wrench') say('Lost a ' + (o.type === 'ext' ? 'extinguisher' : 'wrench') + ' out the door', 'warn');
  }
  function goatBrain(o, dt) {
    if (!o.loose) return;
    let near = null, nd = 1e9;
    for (const p of players.values()) { const d = dist2(o.x, o.z, p.x, p.z); if (d < nd) { nd = d; near = p; } }
    o.wt -= dt;
    if (near && nd < 6) { const d = Math.sqrt(nd) || 1; o.wx = (o.x - near.x) / d; o.wz = (o.z - near.z) / d; o.wt = 0.6; }
    else if (o.wt <= 0) { const a = R() * 6.28; o.wx = Math.cos(a); o.wz = Math.sin(a); o.wt = 1 + R() * 2; }
    const sp = near && nd < 6 ? 3.0 : 1.4;
    if (o.y < 0.05) {
      o.vx += (o.wx * sp - o.vx) * Math.min(1, dt * 6); o.vz += (o.wz * sp - o.vz) * Math.min(1, dt * 6);
      if (R() < dt * 0.6) o.vy = 3.2;
      o.ry = Math.atan2(-o.vx, -o.vz);
    }
  }

  // ---- Flying ----
  function stepFlight(dt) {
    const pilot = S.pilot != null && players.get(S.pilot);
    const eng = evOf('engine')[0];
    for (let i = 0; i < 2; i++) {
      drift[i] += (R() - 0.5) * dt * (0.5 + S.turb * 1.4) - drift[i] * dt * 0.08;
      drift[i] = Math.max(-0.12, Math.min(0.12, drift[i]));
    }
    let dp = drift[0], dy = drift[1] + (eng ? eng.side * 0.05 : 0);
    if (pilot && pilot.seat) { dp += (pilot.pi?.[1] || 0) * 0.45; dy += (pilot.pi?.[0] || 0) * 0.45; }
    S.err[0] = Math.max(-1, Math.min(1, S.err[0] + dp * dt));
    S.err[1] = Math.max(-1, Math.min(1, S.err[1] + dy * dt));
    let d = 0;
    for (const e of S.err) if (Math.abs(e) > 0.6) d += (Math.abs(e) - 0.6) * 0.9;
    return d;
  }

  function stepTurb(dt) {
    turbT -= dt;
    if (turbT <= 0 && turbLeft <= 0) { turbLeft = 5 + R() * 5; S.ding = (S.ding || 0) + 1; say('Turbulence! Hold on to something', 'warn'); }
    if (turbLeft > 0) { turbLeft -= dt; S.turb = Math.min(1, S.turb + dt * 0.8); if (turbLeft <= 0) turbT = 22 + R() * 22 - S.t / S.dur * 10; }
    else S.turb = Math.max(0, S.turb - dt * 0.5);
    const off = Math.max(Math.abs(S.err[0]), Math.abs(S.err[1]));
    if (off > 0.6) S.turb = Math.max(S.turb, (off - 0.6) * 1.5);
  }

  function step(dt) {
    if (S.over) return;
    S.t += dt;
    // Pilot seat: one pilot at a time; leaving the seat frees it.
    if (S.pilot != null) { const p = players.get(S.pilot); if (!p || !p.seat) S.pilot = null; }
    stepTurb(dt);
    const att = attitude(S);
    spawnT -= dt;
    if (spawnT <= 0 && S.t < S.dur - 12) {
      spawnEvent();
      const k = S.t / S.dur;
      spawnT = (19 - 12 * k) * crewF * (0.75 + R() * 0.5);
    }
    let drain = stepEvents(dt) + stepFlight(dt);
    stepObjects(dt, att);
    S.hp -= drain * dt;
    if (S.t > S.dur - 30 && !S.approach) { S.approach = true; say('Final approach! Someone fly the plane!', 'warn'); }
    if (S.hp <= 0) { S.hp = 0; S.over = { win: false, why: 'The plane fell apart', t: S.t }; return; }
    if (S.t >= S.dur) land();
  }
  function land() {
    const pilot = S.pilot != null;
    const off = Math.max(Math.abs(S.err[0]), Math.abs(S.err[1]));
    let note;
    if (!pilot) { S.hp -= 40; note = 'Nobody flew the landing'; }
    else if (off > 0.45) { S.hp -= 20; note = 'A very bumpy landing'; }
    else if (off > 0.2) { S.hp -= 6; note = 'A firm landing'; }
    else note = 'A butter-smooth landing';
    S.hp -= S.events.length * 3;
    if (S.hp <= 0) { S.hp = 0; S.over = { win: false, why: note + ', and the plane broke up', t: S.t }; return; }
    const stars = S.hp >= 70 ? 3 : S.hp >= 40 ? 2 : 1;
    S.over = { win: true, why: note, stars, t: S.t };
  }

  // ---- Actions from players ----
  function action(pid, a) {
    const p = players.get(pid);
    if (!p || S.over) return;
    if (a.k === 'pick') {
      if (objById(p.held)) return;
      if (a.o === 'snacks') {
        if (aimAt(p, SNACKS.x, SNACKS.y, SNACKS.z).d > 2.6) return;
        const s = obj('snack', SNACKS.x, SNACKS.y, SNACKS.z, { holder: pid }); p.held = s.id; return;
      }
      const o = objById(a.o);
      if (!o || o.holder != null || dist2(o.x, o.z, p.x, p.z) > 3.2 * 3.2) return;
      o.holder = pid; p.held = o.id;
      if (!o.loose) {
        o.loose = true;
        if (o.type === 'crate') addEvent('cargo', { o: o.id });
        if (o.type === 'goat') { addEvent('goat', { o: o.id }); say('Someone let the goat out', 'warn'); }
      }
    } else if (a.k === 'drop') {
      const o = objById(p.held);
      p.held = null;
      if (!o || o.holder !== pid) return;
      o.holder = null; o.loose = true;
      const h = handPos(p); o.x = h.x; o.y = Math.max(0, h.y - OBJ[o.type].h / 2); o.z = h.z;
      collide(o, OBJ[o.type].r, o.y);
      const v = Math.min(9, Math.hypot(a.vx || 0, a.vy || 0, a.vz || 0)), s = v > 0 ? v / Math.hypot(a.vx, a.vy, a.vz) : 0;
      o.vx = (a.vx || 0) * s; o.vy = (a.vy || 0) * s; o.vz = (a.vz || 0) * s;
    } else if (a.k === 'give') {
      const o = objById(p.held);
      const e = S.events.find(x => x.k === 'pax' && x.pi === a.pi);
      if (!o || o.type !== 'snack' || !e) return;
      S.objs = S.objs.filter(x => x !== o); p.held = null;
      resolve(e, 'Snack delivered. Passenger happy.');
    } else if (a.k === 'seat') {
      if (S.pilot == null || !players.get(S.pilot)?.seat) S.pilot = pid;
    }
  }

  // Keep each player's held object in step with the objects list.
  function setPlayer(id, st) {
    const p = players.get(id) || { held: null };
    Object.assign(p, st);
    const o = S.objs.find(x => x.holder === id);
    p.held = o ? o.id : null;
    players.set(id, p);
  }
  function removePlayer(id) {
    for (const o of S.objs) if (o.holder === id) o.holder = null;
    players.delete(id);
  }

  return { S, step, action, setPlayer, removePlayer, players, say, snapshot: () => snapshot(S) };
}

// ---- Snapshots: the host sends these; everyone else applies them. ----
const TYPES = ['ext', 'wrench', 'snack', 'crate', 'bag', 'goat'];
const EKS = Object.keys(EVENT_INFO);
export function snapshot(S) {
  return {
    t: r2(S.t), hp: r2(S.hp), e: [r2(S.err[0]), r2(S.err[1])], tb: r2(S.turb), pl: S.pilot, dg: S.ding || 0,
    ev: S.events.map(e => [e.id, EKS.indexOf(e.k), r2(e.prog), r2(e.a ?? e.side ?? 0), e.x ?? e.p ?? e.pi ?? e.b ?? e.o ?? 0, e.z ?? 0, e.y ?? 0]),
    o: S.objs.map(o => [o.id, TYPES.indexOf(o.type), r2(o.x), r2(o.y), r2(o.z), r2(o.ry), o.holder, o.loose ? 1 : 0]),
    m: S.msgs.map(m => [m.id, m.text, m.kind]),
    ov: S.over, st: S.stats,
  };
}
export function applySnapshot(S, w) {
  S.t = w.t; S.hp = w.hp; S.err = w.e; S.turb = w.tb; S.pilot = w.pl; S.ding = w.dg; S.over = w.ov; S.stats = w.st || S.stats;
  S.events = (w.ev || []).map(([id, ki, prog, a, b, z, y]) => {
    const k = EKS[ki], e = { id, k, prog };
    if (k === 'fire') Object.assign(e, { a, x: b, z, y });
    else if (k === 'spark') e.p = b;
    else if (k === 'door' || k === 'engine') e.side = a;
    else if (k === 'pax') Object.assign(e, { pi: b, a });
    else if (k === 'bin') e.b = b;
    else e.o = b;
    return e;
  });
  const now = performance.now();
  const old = new Map(S.objs.map(o => [o.id, o]));
  S.objs = (w.o || []).map(([id, ti, x, y, z, ry, holder, loose]) => {
    const o = old.get(id) || { id, buf: [] };
    o.type = TYPES[ti]; o.holder = holder; o.loose = !!loose;
    o.buf.push({ t: now, x, y, z, ry });
    if (o.buf.length > 8) o.buf.shift();
    if (o.x === undefined) { o.x = x; o.y = y; o.z = z; o.ry = ry; }
    return o;
  });
  S.msgs = (w.m || []).map(([id, text, kind]) => ({ id, text, kind }));
}
