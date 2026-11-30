// Local first-person player: movement, interaction, touch controls.
// Also provides a touch joystick API for phone/tablet play.
import * as L from './layout.js';
import { OBJ, EVENT_INFO, aimAt, attitude } from './sim.js';

const OBJ_NAME = { ext: 'extinguisher', wrench: 'wrench', snack: 'snack', crate: 'crate', bag: 'bag', goat: 'goat' };

const locked = () => !!document.pointerLockElement || !!window.__testLock;

export function createPlayer(id) {
  const me = {
    id, x: 0, y: 0, z: 2, vx: 0, vy: 0, vz: 0,
    yaw: 0, pitch: 0, eye: 1.6, seat: false,
    held: null, use: false, act: 0, moving: false,
    target: null, pi: [0, 0], seatT: 0,
  };

  const keys = new Set();
  let mouseDown = false, ePressed = false, lmbPressed = false, dropPressed = false;
  let sens = 0.0022;

  // ---- Keyboard/mouse input ----
  const onKey = (e, down) => {
    const k = e.code;
    if (down) {
      if (!keys.has(k)) {
        if (k === 'KeyE') ePressed = true;
        if (k === 'KeyQ' || k === 'KeyG') dropPressed = true;
      }
      keys.add(k);
    } else {
      keys.delete(k);
    }
  };
  addEventListener('keydown', (e) => {
    if (locked()) { onKey(e, true); if (e.code === 'Space') e.preventDefault(); }
  });
  addEventListener('keyup', (e) => onKey(e, false));
  addEventListener('blur', () => { keys.clear(); mouseDown = false; });
  addEventListener('mousedown', (e) => {
    if (!locked()) return;
    if (e.button === 0) { mouseDown = true; lmbPressed = true; }
    if (e.button === 2) dropPressed = true;
  });
  addEventListener('mouseup', (e) => { if (e.button === 0) mouseDown = false; });
  addEventListener('contextmenu', (e) => e.preventDefault());
  addEventListener('mousemove', (e) => {
    if (!locked()) return;
    me.yaw -= e.movementX * sens;
    me.pitch = Math.max(-1.5, Math.min(1.5, me.pitch - e.movementY * sens));
  });

  // ---- Touch input ----
  // We build a virtual left-stick and a right-side look area.
  // Also E button, Use button, Drop button.
  const touch = { lx: 0, lz: 0, look: false, lookStartX: 0, lookStartY: 0, touchLook: null };
  let touchE = false, touchDrop = false, touchUse = false;

  function setupTouch(canvas) {
    if (!canvas) return;
    // We only use touch if no fine pointer is available.
    if (matchMedia('(any-pointer: fine)').matches) return;

    const lStick = document.getElementById('touch-lstick');
    const lKnob = document.getElementById('touch-lknob');

    let lstickId = null, lookId = null;
    let lstickOrigin = { x: 0, y: 0 };

    canvas.addEventListener('touchstart', (e) => {
      e.preventDefault();
      for (const t of e.changedTouches) {
        const rect = canvas.getBoundingClientRect();
        const x = t.clientX - rect.left, y = t.clientY - rect.top;
        const relX = x / rect.width;
        if (relX < 0.42 && lstickId === null) {
          lstickId = t.identifier;
          lstickOrigin = { x: t.clientX, y: t.clientY };
          if (lStick) { lStick.style.left = (x - 48) + 'px'; lStick.style.top = (y - 48) + 'px'; lStick.style.opacity = '1'; }
          touch.lx = 0; touch.lz = 0;
        } else if (relX >= 0.42 && lookId === null) {
          lookId = t.identifier;
          touch.lookStartX = t.clientX; touch.lookStartY = t.clientY;
        }
      }
    }, { passive: false });

    canvas.addEventListener('touchmove', (e) => {
      e.preventDefault();
      for (const t of e.changedTouches) {
        if (t.identifier === lstickId) {
          const dx = t.clientX - lstickOrigin.x, dy = t.clientY - lstickOrigin.y;
          const len = Math.hypot(dx, dy), max = 48;
          const nx = dx / Math.max(len, max), ny = dy / Math.max(len, max);
          touch.lx = nx; touch.lz = ny;
          if (lKnob) { lKnob.style.transform = `translate(${nx * max}px, ${ny * max}px)`; }
        } else if (t.identifier === lookId) {
          const dx = t.clientX - touch.lookStartX, dy = t.clientY - touch.lookStartY;
          me.yaw -= dx * sens * 0.8;
          me.pitch = Math.max(-1.5, Math.min(1.5, me.pitch - dy * sens * 0.8));
          touch.lookStartX = t.clientX; touch.lookStartY = t.clientY;
        }
      }
    }, { passive: false });

    const endTouch = (e) => {
      for (const t of e.changedTouches) {
        if (t.identifier === lstickId) { lstickId = null; touch.lx = 0; touch.lz = 0; if (lKnob) lKnob.style.transform = ''; if (lStick) lStick.style.opacity = '0.5'; }
        if (t.identifier === lookId) { lookId = null; }
      }
    };
    canvas.addEventListener('touchend', endTouch, { passive: false });
    canvas.addEventListener('touchcancel', endTouch, { passive: false });
  }

  function consumeTouchButtons() {
    const eP = touchE, dP = touchDrop, useP = touchUse;
    touchE = false; touchDrop = false; touchUse = false;
    return { eP, dP, useP };
  }

  function reset(spawnIndex) {
    Object.assign(me, {
      x: [-0.3, 0.3, -0.3, 0.3][spawnIndex % 4],
      y: 0, z: 3.0 + Math.floor(spawnIndex / 2) * 0.9,
      vx: 0, vy: 0, vz: 0, yaw: 0, pitch: -0.08,
      seat: false, held: null, use: false, act: 0, target: null,
    });
    keys.clear(); mouseDown = false;
  }

  function setSens(s) { sens = s; }

  // ---- Target detection ----
  function findTarget(S, pax) {
    const best = { score: -1, t: null };
    const consider = (t, x, y, z, range, cone = 0.9) => {
      const a = aimAt(me, x, y, z);
      if (a.d > range || a.cos < cone) return;
      const score = a.cos * 2 - a.d * 0.14;
      if (score > best.score) { best.score = score; t.pos = { x, y, z }; best.t = t; }
    };

    const held = me.held != null ? S.objs.find(o => o.id === me.held) : null;
    const ht = held?.type;

    for (const e of S.events) {
      switch (e.k) {
        case 'fire':
          consider({ kind: 'fire', ev: e, prompt: ht === 'ext' ? 'Hold [USE] to spray' : 'Fire! Grab an extinguisher', size: 2.2 },
            e.x, e.y + 0.4, e.z, 4.5, 0.82);
          break;
        case 'spark': {
          const p = L.PANELS[e.p];
          consider({ kind: 'spark', ev: e, prompt: ht === 'wrench' ? 'Hold [USE] to fix' : 'Needs a wrench', size: 1.5 },
            p.x, p.y, p.z, 2.3, 0.78);
          break;
        }
        case 'door':
          consider({ kind: 'hold', ev: e, prompt: 'Hold [E] to close the door', size: 2.5 },
            e.side * 2.15, 1.1, L.EXIT_Z, 2.4, 0.68);
          break;
        case 'engine':
          consider({ kind: 'hold', ev: e, prompt: 'Hold [E] to pull fire handle', size: 0.9 },
            L.ENGINE_HANDLE.x, L.ENGINE_HANDLE.y, L.ENGINE_HANDLE.z, 2.0, 0.78);
          break;
        case 'bin': {
          const b = L.BINS[e.b];
          consider({ kind: 'hold', ev: e, prompt: 'Hold [E] to close bin', size: 1.5 },
            b.side * 1.75, 2.15, b.z, 2.5, 0.78);
          break;
        }
        case 'pax': {
          const p = pax?.[e.pi];
          if (!p) break;
          consider({ kind: 'pax', ev: e, pi: e.pi, prompt: ht === 'snack' ? '[USE] Give snack' : 'Hold [E] to calm them (or bring a snack)', size: 1.6 },
            p.x, 1.1, p.z, 2.8, 0.82);
          break;
        }
      }
    }

    if (!held) {
      for (const o of S.objs) {
        if (o.holder != null) continue;
        const P = OBJ[o.type] || OBJ.crate;
        const strapped = (o.type === 'crate' || o.type === 'goat') && !o.loose;
        const warn = strapped && o.type === 'crate' ? ' (unstraps it!)' : strapped ? ' (lets it out!)' : '';
        consider({ kind: 'obj', o, prompt: '[E] Pick up ' + OBJ_NAME[o.type] + warn, size: P.r * 2.8 },
          o.x, o.y + P.h / 2, o.z, o.type === 'goat' ? 2.6 : 2.4, o.type === 'goat' ? 0.84 : 0.88);
      }
      consider({ kind: 'snacks', prompt: '[E] Take a snack', size: 1 }, L.SNACKS.x, L.SNACKS.y + 0.2, L.SNACKS.z, 2.6, 0.82);
    }

    if (S.pilot == null || S.pilot === me.id) {
      consider({ kind: 'seat', prompt: '[E] Fly the plane', size: 1.5 }, L.PILOT_SEAT.x, 0.9, L.PILOT_SEAT.z, 2.2, 0.72);
    }

    return best.t;
  }

  // ---- Main update (called every render frame) ----
  // dt: seconds since last frame, S: game state, pax: passenger array.
  // send(action): callback to send actions to host.
  function update(dt, S, pax, send, sfx) {
    const att = attitude(S);
    me.use = false; me.act = 0;

    const lmb = lmbPressed;
    const eP = ePressed || touchE;
    const dP = dropPressed || touchDrop;
    lmbPressed = ePressed = dropPressed = false;
    touchE = touchDrop = touchUse = false;

    if (S.over) { me.target = null; return; }

    // If someone else took the pilot seat, give it up.
    if (me.seat && S.pilot !== me.id && performance.now() - me.seatT > 800) me.seat = false;

    if (me.seat) {
      me.x = L.PILOT_SEAT.x; me.z = L.PILOT_SEAT.z; me.y = 0; me.eye = 1.18;
      const isTouch = !matchMedia('(any-pointer: fine)').matches;
      me.pi = [
        (keys.has('KeyD') || keys.has('ArrowRight') ? 1 : 0) - (keys.has('KeyA') || keys.has('ArrowLeft') ? 1 : 0) + (isTouch ? touch.lx : 0),
        (keys.has('KeyS') || keys.has('ArrowDown') ? 1 : 0) - (keys.has('KeyW') || keys.has('ArrowUp') ? 1 : 0) + (isTouch ? touch.lz : 0),
      ];
      me.target = { kind: 'unseat', prompt: 'A/D steer · W/S pitch · [E] get up' };
      if (eP) { me.seat = false; me.z = L.PILOT_SEAT.z + 0.8; me.x = -0.1; me.eye = 1.6; sfx('click'); send({ k: 'unseat' }); }
      return;
    }
    me.pi = [0, 0]; me.eye = 1.6;

    // Movement.
    const held = me.held != null ? S.objs.find(o => o.id === me.held) : null;
    const slow = held ? (OBJ[held.type]?.slow ?? 1) : 1;
    const isTouch = !matchMedia('(any-pointer: fine)').matches;
    const run = keys.has('ShiftLeft') || keys.has('ShiftRight');
    const sp = (run ? 5.4 : 3.6) * slow;

    // Input direction (keyboard or touch stick).
    let ix = 0, iz = 0;
    if (keys.has('KeyW') || keys.has('ArrowUp')) iz -= 1;
    if (keys.has('KeyS') || keys.has('ArrowDown')) iz += 1;
    if (keys.has('KeyA') || keys.has('ArrowLeft')) ix -= 1;
    if (keys.has('KeyD') || keys.has('ArrowRight')) ix += 1;
    if (isTouch) { ix += touch.lx; iz += touch.lz; }
    const il = Math.hypot(ix, iz) || 1; ix /= il; iz /= il;
    const c = Math.cos(me.yaw), s = Math.sin(me.yaw);
    const wx = (ix * c + iz * s) * sp, wz = (-ix * s + iz * c) * sp;

    const onGround = me.y <= 0.001;
    const kFric = onGround ? 14 : 2;
    me.vx += (wx - me.vx) * Math.min(1, dt * kFric);
    me.vz += (wz - me.vz) * Math.min(1, dt * kFric);

    // Gravity tilt + turbulence + door suction.
    me.vx += Math.sin(att.roll) * 9.8 * dt * 0.5;
    me.vz += Math.sin(att.pitch) * 9.8 * dt * 0.5;
    if (S.turb > 0.35 && Math.random() < dt * S.turb * 2.5) {
      me.vx += (Math.random() - 0.5) * 4.5 * S.turb;
      me.vz += (Math.random() - 0.5) * 3.5 * S.turb;
    }
    const door = S.events.find(e => e.k === 'door');
    if (door) {
      const dx = door.side * 2.2 - me.x, dz = L.EXIT_Z - me.z;
      const d = Math.hypot(dx, dz) + 0.1;
      if (d < 12) { const f = 10 / (d + 1.5) * dt; me.vx += dx / d * f; me.vz += dz / d * f; }
    }

    // Jump.
    if (onGround && (keys.has('Space') || (isTouch && touch.lz < -0.9))) {
      me.vy = 4.4; sfx('jump');
    }
    me.vy -= 9.8 * dt;
    me.x += me.vx * dt; me.z += me.vz * dt; me.y = Math.max(0, me.y + me.vy * dt);
    if (me.y <= 0) { me.vy = 0; }

    // Collision.
    L.collide(me);
    me.moving = Math.hypot(wx, wz) > 0.1;

    // Interactions.
    me.target = findTarget(S, pax);
    const t = me.target;

    function dropHeld(speed) {
      const fx = -Math.sin(me.yaw) * Math.cos(me.pitch);
      const fy = Math.sin(me.pitch) + 0.25;
      const fz = -Math.cos(me.yaw) * Math.cos(me.pitch);
      send({ k: 'drop', vx: fx * speed + me.vx * 0.5, vy: speed ? fy * speed : 0, vz: fz * speed + me.vz * 0.5 });
      sfx(speed ? 'throw' : 'drop');
    }

    if (eP) {
      if (t?.kind === 'obj') { send({ k: 'pick', o: t.o.id }); sfx('pick'); }
      else if (t?.kind === 'snacks') { send({ k: 'pick', o: 'snacks' }); sfx('pick'); }
      else if (t?.kind === 'seat') {
        if (held) dropHeld(0);
        me.seat = true; me.seatT = performance.now(); me.yaw = 0; me.pitch = -0.14; me.vx = me.vz = 0;
        send({ k: 'seat' }); sfx('click');
      } else if (held && t?.kind !== 'hold' && t?.kind !== 'pax') {
        dropHeld(0);
      }
    }

    // Hold E on events.
    if (keys.has('KeyE') && t && (t.kind === 'hold' || (t.kind === 'pax' && held?.type !== 'snack'))) {
      me.act = t.ev.id;
    }

    // Drop key.
    if (dP && held) dropHeld(0);

    // Use held item.
    if (held) {
      if (held.type === 'ext' || held.type === 'wrench') {
        me.use = mouseDown || (isTouch && touchUse);
      } else if (lmb || (isTouch && touchUse)) {
        if (held.type === 'snack' && t?.kind === 'pax') { send({ k: 'give', pi: t.pi }); sfx('ok'); }
        else dropHeld(held.type === 'crate' ? 4.5 : held.type === 'snack' ? 3.5 : 6.5);
      }
    }
  }

  return { me, reset, update, setSens, setupTouch,
    setTouchE: () => { touchE = true; }, setTouchDrop: () => { touchDrop = true; }, setTouchUse: () => { touchUse = true; }
  };
}
