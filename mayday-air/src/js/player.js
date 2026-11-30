// The local crew member: first-person movement, what you're looking at, and
// what pressing E or clicking does.
import * as L from './layout.js';
import { OBJ, EVENT_INFO, aimAt, attitude } from './sim.js';

const OBJ_NAME = { ext: 'extinguisher', wrench: 'wrench', snack: 'snack', crate: 'crate', bag: 'bag', goat: 'goat' };

const locked = () => !!document.pointerLockElement || !!window.__testLock;

export function createPlayer(id) {
  const me = {
    id, x: 0, y: 0, z: -2, vx: 0, vy: 0, vz: 0, yaw: 0, pitch: 0, eye: 1.6, seat: false, held: null,
    use: false, act: 0, moving: false, target: null, pi: [0, 0], seatT: 0,
  };
  const keys = new Set();
  let mouseDown = false, ePressed = false, lmbPressed = false, dropPressed = false, sens = 0.0022;
  const onKey = (e, down) => {
    const k = e.code;
    if (down) { if (!keys.has(k)) { if (k === 'KeyE') ePressed = true; if (k === 'KeyQ' || k === 'KeyG') dropPressed = true; } keys.add(k); }
    else keys.delete(k);
  };
  addEventListener('keydown', (e) => { if (locked()) { onKey(e, true); if (e.code === 'Space') e.preventDefault(); } });
  addEventListener('keyup', (e) => onKey(e, false));
  addEventListener('blur', () => { keys.clear(); mouseDown = false; });
  addEventListener('mousedown', (e) => { if (!locked()) return; if (e.button === 0) { mouseDown = true; lmbPressed = true; } if (e.button === 2) dropPressed = true; });
  addEventListener('mouseup', (e) => { if (e.button === 0) mouseDown = false; });
  addEventListener('contextmenu', (e) => e.preventDefault());
  addEventListener('mousemove', (e) => {
    if (!locked()) return;
    me.yaw -= e.movementX * sens; me.pitch -= e.movementY * sens;
    me.pitch = Math.max(-1.45, Math.min(1.45, me.pitch));
  });

  function reset(spawnIndex) {
    Object.assign(me, { x: [-0.25, 0.25, -0.25, 0.25][spawnIndex % 4], y: 0, z: 5.2 + Math.floor(spawnIndex / 2) * 0.8, vx: 0, vy: 0, vz: 0, yaw: 0, pitch: -0.05, seat: false, held: null, use: false, act: 0, target: null });
    keys.clear(); mouseDown = false;
  }

  // What's under the crosshair that you can do something with.
  function findTarget(S, pax) {
    const best = { score: -1, t: null };
    const consider = (t, x, y, z, range, cone = 0.9) => {
      const a = aimAt(me, x, y, z);
      if (a.d > range || a.cos < cone) return;
      const score = a.cos * 2 - a.d * 0.15;
      if (score > best.score) { best.score = score; t.pos = { x, y, z }; best.t = t; }
    };
    const held = me.held != null ? S.objs.find(o => o.id === me.held) : null;
    const ht = held && held.type;
    for (const e of S.events) {
      if (e.k === 'fire') consider({ kind: 'fire', ev: e, prompt: ht === 'ext' ? 'Hold click to spray' : 'Fire! Grab an extinguisher', size: 2.2 }, e.x, e.y + 0.4, e.z, 4, 0.85);
      else if (e.k === 'spark') { const p = L.PANELS[e.p]; consider({ kind: 'spark', p: e.p, ev: e, prompt: ht === 'wrench' ? 'Hold click to fix' : 'Sparking panel: needs a wrench', size: 1.4 }, p.x, p.y, p.z, 2.2, 0.8); }
      else if (e.k === 'door') consider({ kind: 'hold', ev: e, prompt: 'Hold E to shut the door', size: 2.5 }, e.side * 2.15, 1.1, L.EXIT_Z, 2.2, 0.7);
      else if (e.k === 'engine') consider({ kind: 'hold', ev: e, prompt: 'Hold E to pull the fire handle', size: 0.8 }, L.ENGINE_HANDLE.x, L.ENGINE_HANDLE.y, L.ENGINE_HANDLE.z, 1.8, 0.8);
      else if (e.k === 'bin') { const b = L.BINS[e.b]; consider({ kind: 'hold', ev: e, prompt: 'Hold E to shut the bin', size: 1.5 }, b.side * 1.75, 2.15, b.z, 2.3, 0.8); }
      else if (e.k === 'pax' && pax[e.pi]) {
        const p = pax[e.pi];
        consider({ kind: 'pax', ev: e, pi: e.pi, prompt: ht === 'snack' ? 'Click to give the snack' : 'Hold E to calm them down (or bring a snack)', size: 1.6 }, p.x, 1.2, p.z, 2.6, 0.85);
      }
    }
    if (!held) {
      for (const o of S.objs) {
        if (o.holder != null) continue;
        const P = OBJ[o.type];
        const strapped = (o.type === 'crate' || o.type === 'goat') && !o.loose;
        consider({ kind: 'obj', o, prompt: 'E  Pick up ' + OBJ_NAME[o.type] + (strapped && o.type === 'crate' ? ' (unstraps it!)' : strapped ? ' (lets it out!)' : ''), size: P.r * 2.6 }, o.x, o.y + P.h / 2, o.z, o.type === 'goat' ? 2.4 : 2.2, o.type === 'goat' ? 0.86 : 0.9);
      }
      consider({ kind: 'snacks', prompt: 'E  Take a snack', size: 1 }, L.SNACKS.x, L.SNACKS.y + 0.2, L.SNACKS.z, 2.4, 0.85);
    }
    if (S.pilot == null || S.pilot === me.id) consider({ kind: 'seat', prompt: 'E  Fly the plane', size: 1.4 }, L.PILOT_SEAT.x, 0.9, L.PILOT_SEAT.z, 2.0, 0.75);
    return best.t;
  }

  function update(dt, S, pax, send, sfx) {
    const att = attitude(S);
    me.use = false; me.act = 0;
    const lmb = lmbPressed, eP = ePressed, dP = dropPressed;
    lmbPressed = ePressed = dropPressed = false;
    if (S.over) { me.target = null; return; }

    // Lose the seat if someone else got it first.
    if (me.seat && S.pilot !== me.id && performance.now() - me.seatT > 800) me.seat = false;
    if (me.seat) {
      me.x = L.PILOT_SEAT.x; me.z = L.PILOT_SEAT.z; me.y = 0; me.eye = 1.18;
      me.pi = [(keys.has('KeyD') || keys.has('ArrowRight') ? 1 : 0) - (keys.has('KeyA') || keys.has('ArrowLeft') ? 1 : 0),
        (keys.has('KeyS') || keys.has('ArrowDown') ? 1 : 0) - (keys.has('KeyW') || keys.has('ArrowUp') ? 1 : 0)];
      me.target = { kind: 'unseat', prompt: 'A/D steer, W/S pitch · E to get up' };
      if (eP) { me.seat = false; me.z = L.PILOT_SEAT.z + 0.75; me.x = -0.1; me.eye = 1.6; sfx('click'); }
      return;
    }
    me.pi = [0, 0]; me.eye = 1.6;

    // Walking.
    const held = me.held != null ? S.objs.find(o => o.id === me.held) : null;
    const slow = held ? OBJ[held.type].slow : 1;
    const run = keys.has('ShiftLeft') || keys.has('ShiftRight');
    const sp = (run ? 5.2 : 3.4) * slow;
    let ix = 0, iz = 0;
    if (keys.has('KeyW') || keys.has('ArrowUp')) iz -= 1;
    if (keys.has('KeyS') || keys.has('ArrowDown')) iz += 1;
    if (keys.has('KeyA') || keys.has('ArrowLeft')) ix -= 1;
    if (keys.has('KeyD') || keys.has('ArrowRight')) ix += 1;
    const il = Math.hypot(ix, iz) || 1; ix /= il; iz /= il;
    const c = Math.cos(me.yaw), s = Math.sin(me.yaw);
    const wx = (ix * c + iz * s) * sp, wz = (-ix * s + iz * c) * sp;
    const onGround = me.y <= 0.001;
    const k = onGround ? 12 : 2;
    me.vx += (wx - me.vx) * Math.min(1, dt * k); me.vz += (wz - me.vz) * Math.min(1, dt * k);
    // The plane leans, bumps and sucks you towards an open door.
    me.vx += Math.sin(att.roll) * 9.8 * dt * 0.55; me.vz += Math.sin(att.pitch) * 9.8 * dt * 0.55;
    if (S.turb > 0.35 && Math.random() < dt * S.turb * 2) { me.vx += (Math.random() - 0.5) * 4 * S.turb; me.vz += (Math.random() - 0.5) * 3 * S.turb; }
    const door = S.events.find(e => e.k === 'door');
    if (door) {
      const dx = door.side * 2.2 - me.x, dz = L.EXIT_Z - me.z, d = Math.hypot(dx, dz);
      if (d < 10) { const f = 10 / (d + 1.5) * dt; me.vx += dx / d * f; me.vz += dz / d * f; }
    }
    if (onGround && keys.has('Space')) { me.vy = 4.2; sfx('jump'); }
    me.vy -= 9.8 * dt;
    me.x += me.vx * dt; me.z += me.vz * dt; me.y = Math.max(0, me.y + me.vy * dt);
    if (me.y <= 0) me.vy = 0;
    collide(me);
    me.moving = Math.hypot(wx, wz) > 0.1;

    // Interacting.
    me.target = findTarget(S, pax);
    const t = me.target;
    if (eP) {
      if (t && t.kind === 'obj') { send({ k: 'pick', o: t.o.id }); sfx('pick'); }
      else if (t && t.kind === 'snacks') { send({ k: 'pick', o: 'snacks' }); sfx('pick'); }
      else if (t && t.kind === 'seat') {
        if (held) { send({ k: 'drop' }); }
        me.seat = true; me.seatT = performance.now(); me.yaw = 0; me.pitch = -0.12; me.vx = me.vz = 0; send({ k: 'seat' }); sfx('click');
      } else if (held && !(t && (t.kind === 'hold' || t.kind === 'pax'))) { drop(0); }
    }
    if (keys.has('KeyE') && t && (t.kind === 'hold' || (t.kind === 'pax' && !(held && held.type === 'snack')))) me.act = t.ev.id;
    if (dP && held) drop(0);
    if (held) {
      if (held.type === 'ext' || held.type === 'wrench') me.use = mouseDown;
      else if (lmb) {
        if (held.type === 'snack' && t && t.kind === 'pax') { send({ k: 'give', pi: t.pi }); sfx('ok'); }
        else drop(held.type === 'snack' ? 4 : held.type === 'crate' ? 4.5 : 6.5);
      }
    }
    function drop(v) {
      const fx = -Math.sin(me.yaw) * Math.cos(me.pitch), fy = Math.sin(me.pitch) + 0.25, fz = -Math.cos(me.yaw) * Math.cos(me.pitch);
      send({ k: 'drop', vx: fx * v + me.vx * 0.5, vy: v ? fy * v : 0, vz: fz * v + me.vz * 0.5 });
      sfx(v ? 'throw' : 'drop');
    }
  }

  function collide(p) { L.collide(p, 0.3, p.y); }

  return { me, reset, update, keys, setSens: (v) => { sens = v; } };
}

export function describeEvent(e) {
  const info = EVENT_INFO[e.k];
  let where = '';
  if (e.k === 'fire') where = L.areaName(e.x, e.z);
  else if (e.k === 'spark') where = L.PANELS[e.p].name;
  else if (e.k === 'door') where = (e.side < 0 ? 'Left' : 'Right') + ' exit';
  else if (e.k === 'engine') where = (e.side < 0 ? 'Left' : 'Right') + ' engine';
  else if (e.k === 'bin') where = L.areaName(0, L.BINS[e.b].z);
  return { name: info.name, where, how: info.how };
}
