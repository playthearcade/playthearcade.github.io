// Mayday Air: entry point. Menus, lobby, HUD, main loop, network glue.
// Fixed 50 Hz simulation timestep; rendering runs at the display's frame rate.
import { createRenderer } from './render.js';
import { createSim, createState, applySnapshot, attitude, DURATION } from './sim.js';
import { makePassengers } from './layout.js';
import { createPlayer } from './player.js';
import { createNet, myName, cleanName } from './net.js';
import { createAudio } from './audio.js';
import { CREW_COLORS } from './models.js';

const $ = (id) => document.getElementById(id);

const canvas = $('game');
const R = createRenderer(canvas);
const audio = createAudio();
const net = createNet({
  members: (m, prevHost) => onMembers(m, prevHost),
  start: (p) => startFlight(p),
  world: (w) => onWorld(w),
  player: (p) => onRemotePlayer(p),
  action: (from, a) => { if (G.mode === 'flight' && G.host && G.sim) G.sim.action(from, a); },
  end: (p) => { if (G.mode === 'flight' && !G.host) endFlight({ win: !!p.win, stars: p.stars | 0, why: p.why || 'Flight over', t: p.t | 0 }, false); },
});
const myId = net.id;
const player = createPlayer(myId);
const me = player.me;
player.setupTouch(canvas);

// ---- Game state ----
const G = {
  mode: 'menu', online: false, host: true, sim: null, S: null,
  pax: [], crew: [], remotes: new Map(), hostId: null, paused: false,
  acc: 0, snapT: 0, sendT: 0, lastStep: 0,
  seenMsgIds: new Set(), ding: 0, overT: 0,
};
window.__game = { G, me, net, R, startSolo: () => startSolo() };

// ---- Menus ----
const SCREENS = ['menu', 'how', 'online', 'lobby', 'pause', 'results'];
let backTo = 'menu';
function show(name) {
  for (const s of SCREENS) $('scr-' + s).classList.toggle('hidden', s !== name);
  if (name) document.exitPointerLock?.();
}

// Name input.
const nameIn = $('name');
nameIn.value = myName();
nameIn.oninput = () => { try { localStorage.setItem('mayday-name', cleanName(nameIn.value)); } catch (_) {} };
const playerName = () => cleanName(nameIn.value) || 'Crew';

// Mute.
const muteLabel = () => { for (const id of ['btn-mute', 'btn-pause-mute']) $(id).textContent = 'SOUND: ' + (audio.muted ? 'OFF' : 'ON'); };
muteLabel();
for (const id of ['btn-mute', 'btn-pause-mute']) $(id).onclick = () => { audio.start(); audio.toggle(); muteLabel(); };

// Nav.
document.querySelectorAll('[data-back]').forEach(b => b.onclick = () => { audio.sfx('click'); show(backTo); });
$('btn-how').onclick = () => { audio.start(); backTo = 'menu'; show('how'); };
$('btn-solo').onclick = () => { audio.start(); startSolo(); };
$('btn-online').onclick = () => { audio.start(); backTo = 'menu'; $('online-msg').textContent = ''; show('online'); };

// Sensitivity.
const sensIn = $('sens');
try { sensIn.value = localStorage.getItem('mayday-sens') || '1'; } catch (_) {}
const applySens = () => { player.setSens(0.0022 * +sensIn.value); try { localStorage.setItem('mayday-sens', sensIn.value); } catch (_) {} };
sensIn.oninput = applySens; applySens();

function showBest() {
  try {
    const b = JSON.parse(localStorage.getItem('mayday-best') || 'null');
    $('best').textContent = b ? `Best: ${'★'.repeat(b.stars)} · Hull ${b.hp}%` : '';
  } catch (_) {}
}
showBest();
// Touch device message.
if (matchMedia('(pointer: coarse)').matches && !matchMedia('(any-pointer: fine)').matches) {
  $('best').textContent = 'Touch controls available — works best landscape!';
}

// ---- Online lobby ----
async function goOnline(how) {
  const msg = $('online-msg');
  msg.textContent = 'Connecting…';
  try {
    if (how === 'quick') {
      const r = await net.quick({ name: playerName() });
      if (r === 'full') { msg.textContent = 'All public flights are full. Try a private room.'; return; }
    } else if (how === 'create') {
      await net.create({ name: playerName() });
    } else {
      const r = await net.join($('join-code').value, { name: playerName() });
      if (r === 'bad') { msg.textContent = 'Enter a room code first.'; return; }
      if (r === 'full') { msg.textContent = 'That flight is full (4 crew).'; return; }
    }
    G.online = true; msg.textContent = '';
    show('lobby'); renderLobby();
  } catch (_) {
    msg.textContent = "Couldn't reach the server. Check your connection.";
  }
}
$('btn-quick').onclick = () => goOnline('quick');
$('btn-create').onclick = () => goOnline('create');
$('btn-join').onclick = () => goOnline('join');
$('join-code').onkeydown = (e) => { if (e.key === 'Enter') goOnline('join'); };
$('btn-leave').onclick = () => { net.leave(); G.online = false; show('menu'); };
$('btn-start').onclick = () => { audio.start(); net.start(); };

function renderLobby() {
  if (!G.online) return;
  const ms = net.members();
  $('lobby-title').textContent = net.isPublic ? 'Public flight' : 'Private room';
  $('lobby-code').innerHTML = net.isPublic ? '' : `Room code <b>${net.room}</b><br>Share with your crew`;
  $('lobby-list').innerHTML = ms.map((m, i) =>
    `<li><span class="dot" style="background:#${CREW_COLORS[m.c | 0 % 4].toString(16).padStart(6,'0')}"></span>${esc(cleanName(m.n) || 'Crew')}${m.id === myId ? ' (you)' : ''}<small>${i === 0 ? 'Host · ' : ''}${m.s === 'flight' ? 'In flight' : 'Ready'}</small></li>`
  ).join('');
  const cd = net.countdown();
  $('btn-start').classList.toggle('hidden', !net.isHost());
  $('btn-start').disabled = !net.canStart();
  $('btn-start').textContent = ms.length > 1 ? `TAKE OFF (${ms.length} CREW)` : 'TAKE OFF ALONE';
  const busy = ms.some(m => m.s === 'flight');
  $('lobby-msg').textContent = busy ? 'A flight is already in the air.' : cd > 0 ? `Taking off in ${cd}…` : net.isHost()
    ? (ms.length < 2 ? 'Waiting for crew. You can take off alone.' : 'Ready when you are.')
    : 'Waiting for the host.';
}
const esc = (s) => String(s).replace(/[&<>"]/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));

function onMembers(ms) {
  if (G.mode === 'flight' && G.online) {
    const ids = new Set(ms.map(m => m.id));
    if (G.hostId && !ids.has(G.hostId)) {
      // Host left — end the flight for guests.
      endFlight({ win: false, why: 'The host left the flight', stars: 0, t: G.S?.t | 0 }, true);
      return;
    }
    for (const id of [...G.remotes.keys()]) {
      if (!ids.has(id)) { G.remotes.delete(id); G.sim?.removePlayer(id); G.crew = G.crew.filter(c => c.id !== id); }
    }
  }
  if (G.mode !== 'flight') renderLobby();
}

// ---- Flight start ----
function startSolo() {
  if (G.online) { net.leave(); G.online = false; }
  startFlight({ seed: (Math.random() * 1e9) | 0, crew: [{ id: myId, name: playerName(), c: 0 }], hostId: myId });
}

function startFlight({ seed, crew, hostId }) {
  G.crew = crew; G.hostId = hostId; G.host = hostId === myId;
  G.pax = makePassengers(seed);
  R.setupFlight(G.pax);

  if (G.host) {
    G.sim = createSim(seed, crew.map(c => c.id));
    G.sim.S.pax = G.pax; G.sim.S.paxCount = G.pax.length;
    G.S = G.sim.S;
  } else {
    G.sim = null;
    G.S = createState(seed, crew.length);
    G.S.pax = G.pax; G.S.paxCount = G.pax.length;
  }

  G.remotes.clear();
  for (const c of crew) if (c.id !== myId) G.remotes.set(c.id, { id: c.id, name: c.name, c: c.c, buf: [], st: null });

  player.reset(Math.max(0, crew.findIndex(c => c.id === myId)));
  G.acc = 0; G.snapT = 0; G.sendT = 0; G.seenMsgIds.clear(); G.ding = 0; G.overT = 0;
  G.paused = false; G.mode = 'flight'; G.lastStep = performance.now();

  show(null);
  $('hud').classList.remove('hidden');
  $('click-to-play').classList.remove('hidden');
  audio.start();
  setTimeout(() => audio.sfx('ding'), 200);
}

$('click-to-play').onclick = () => lock();
function lock() {
  audio.start();
  const p = canvas.requestPointerLock?.();
  if (p?.catch) p.catch(() => {});
}

document.addEventListener('pointerlockchange', () => {
  const locked = !!document.pointerLockElement;
  if (G.mode !== 'flight') return;
  if (locked) {
    $('click-to-play').classList.add('hidden'); show(null); G.paused = false;
  } else if (!G.S?.over && !window.__testLock) {
    G.paused = !G.online;
    $('pause-title').textContent = G.online ? 'Menu (flight continues!)' : 'Paused';
    show('pause');
  }
});
$('btn-resume').onclick = () => { show(null); lock(); };
$('btn-quit').onclick = () => quitFlight();

function quitFlight() {
  G.mode = 'menu'; G.sim = null;
  $('hud').classList.add('hidden'); $('click-to-play').classList.add('hidden');
  if (G.online) { net.backToLobby(); show('lobby'); renderLobby(); } else show('menu');
}

function endFlight(over, early) {
  G.mode = 'results';
  $('hud').classList.add('hidden'); $('click-to-play').classList.add('hidden');
  const S = G.S;
  $('res-title').textContent = over.win ? 'Landed!' : early ? 'Flight Aborted' : 'MAYDAY!';
  $('res-stars').innerHTML = over.win ? [0,1,2].map(i => `<span class="${i < over.stars ? '' : 'off'}">★</span>`).join('') : '';
  $('res-why').textContent = over.why + '.';
  const st = S?.stats || {};
  $('res-stats').innerHTML = early ? '' : [
    `Flight time: ${fmt(over.t || S?.t)}`,
    `Problems fixed: ${st.fixed || 0}`,
    `Fires started: ${st.fires || 0}`,
    `Lost out door: ${st.lost || 0}`,
    `Goat recaptures: ${st.goat || 0}`,
  ].map(x => `<li>${x}</li>`).join('');
  if (over.win) {
    audio.sfx('win');
    try {
      const b = JSON.parse(localStorage.getItem('mayday-best') || 'null');
      const hp = Math.ceil(S?.hp || 0);
      if (!b || over.stars > b.stars || (over.stars === b.stars && hp > b.hp)) {
        localStorage.setItem('mayday-best', JSON.stringify({ stars: over.stars, hp }));
      }
    } catch (_) {}
    showBest();
  }
  $('btn-again').textContent = G.online ? 'BACK TO LOBBY' : 'FLY AGAIN';
  show('results');
  document.exitPointerLock?.();
}
$('btn-again').onclick = () => {
  if (G.online) { net.backToLobby(); G.mode = 'menu'; show('lobby'); renderLobby(); } else startSolo();
};
$('btn-menu').onclick = () => {
  if (G.online) { net.leave(); G.online = false; }
  G.mode = 'menu'; show('menu');
};
const fmt = (s) => { s = Math.max(0, Math.ceil(s || 0)); return Math.floor(s/60) + ':' + String(s%60).padStart(2,'0'); };

addEventListener('keydown', (e) => {
  if (e.code === 'KeyM' && document.activeElement?.tagName !== 'INPUT') { audio.toggle(); muteLabel(); }
  if (e.code === 'Escape' && G.mode === 'flight' && G.S?.over) quitFlight();
});

// ---- Network: receive state ----
function onWorld(w) {
  if (G.mode !== 'flight' || G.host) return;
  applySnapshot(G.S, w);
}

function onRemotePlayer(p) {
  if (G.mode !== 'flight') return;
  const r = G.remotes.get(p.f);
  if (!r) return;
  if (![p.x, p.y, p.z, p.yaw].every(Number.isFinite)) return;
  r.st = { x: p.x, y: p.y || 0, z: p.z, yaw: p.yaw, pitch: +p.pt || 0, seat: !!p.s, use: !!p.u, act: p.a | 0, pi: Array.isArray(p.pi) ? p.pi : [0,0] };
  r.buf.push({ t: performance.now(), x: p.x, y: p.y || 0, z: p.z, yaw: p.yaw, pitch: +p.pt || 0, seat: !!p.s, use: !!p.u, held: p.h ?? null });
  if (r.buf.length > 24) r.buf.shift();
  if (G.host && G.sim) G.sim.setPlayer(p.f, r.st);
}

function sendAction(a) {
  if (G.host) G.sim?.action(myId, a);
  else net.send('a', a);
}
const r2 = (v) => Math.round(v * 100) / 100;

// ---- HUD ----
function updateHUD(S, dt) {
  // Hull bar.
  const hull = Math.max(0, Math.min(100, S.hp));
  const hullBar = $('hull-bar-fill');
  hullBar.style.width = hull + '%';
  hullBar.style.background = hull > 60 ? '#3ccc60' : hull > 30 ? '#f0b040' : '#ff3030';
  $('hull-pct').textContent = Math.ceil(hull) + '%';

  // Flight progress.
  const prog = Math.min(1, S.t / (S.dur || DURATION));
  $('progress-fill').style.width = (prog * 100) + '%';
  $('time-left').textContent = fmt(Math.max(0, (S.dur || DURATION) - S.t));

  // Pilot seat warning.
  const needsPilot = !S.pilot;
  $('pilot-warn').classList.toggle('hidden', !needsPilot);

  // Event indicators.
  const evList = $('ev-list');
  const events = S.events || [];
  evList.innerHTML = events.map(e => {
    const info = {
      fire: { icon: '🔥', label: 'Fire' }, spark: { icon: '⚡', label: 'Panel fault' },
      door: { icon: '💨', label: 'Door open!' }, pax: { icon: '😤', label: 'Angry pax' },
      cargo: { icon: '📦', label: 'Loose crate' }, goat: { icon: '🐐', label: 'Goat loose' },
      engine: { icon: '🚨', label: 'Engine fire!' }, bin: { icon: '🗄️', label: 'Bin open' },
    }[e.k] || { icon: '!', label: e.k };
    const prog = e.prog != null ? Math.round(e.prog * 100) : null;
    return `<div class="ev-item ev-${e.k}${e.k === 'door' || e.k === 'engine' ? ' ev-urgent' : ''}">
      <span class="ev-icon">${info.icon}</span>
      <span class="ev-label">${info.label}</span>
      ${prog !== null ? `<span class="ev-bar"><span style="width:${prog}%"></span></span>` : ''}
    </div>`;
  }).join('');

  // Target prompt.
  const t = me.target;
  if (t && t.prompt) {
    $('prompt').textContent = t.prompt;
    $('prompt').classList.remove('hidden');
  } else {
    $('prompt').classList.add('hidden');
  }

  // Held item indicator.
  const held = me.held != null ? S.objs?.find(o => o.id === me.held) : null;
  $('held-item').textContent = held ? `Holding: ${held.type}` : '';

  // Messages feed.
  const msgs = S.msgs || [];
  G.ding = Math.max(0, G.ding - dt);
  for (const msg of msgs) {
    if (!G.seenMsgIds.has(msg.id)) {
      G.seenMsgIds.add(msg.id);
      showMsg(msg.text, msg.kind);
      if (msg.kind === 'bad') audio.sfx('bad');
    }
  }

  // Hull low warning.
  if (hull < 20) {
    const lowWarn = $('hull-warn');
    if (lowWarn) { lowWarn.style.opacity = 0.3 + 0.3 * Math.sin(performance.now() / 200); }
  }

  // Turbulence indicator.
  $('turb-warn').classList.toggle('hidden', S.turb < 0.5);
}

let msgTimeout = 0;
function showMsg(text, kind = 'info') {
  const el = $('msg-feed');
  if (!el) return;
  const div = document.createElement('div');
  div.className = 'msg msg-' + kind;
  div.textContent = text;
  el.appendChild(div);
  if (el.children.length > 5) el.removeChild(el.firstChild);
  clearTimeout(msgTimeout);
  msgTimeout = setTimeout(() => { if (el.firstChild) el.removeChild(el.firstChild); }, 4000);
}

// ---- Touch control button handlers ----
function setupTouchButtons() {
  const eBtn = $('touch-e'); if (eBtn) eBtn.addEventListener('touchstart', (e) => { e.preventDefault(); player.setTouchE(); }, { passive: false });
  const dBtn = $('touch-drop'); if (dBtn) dBtn.addEventListener('touchstart', (e) => { e.preventDefault(); player.setTouchDrop(); }, { passive: false });
  const uBtn = $('touch-use'); if (uBtn) {
    uBtn.addEventListener('touchstart', (e) => { e.preventDefault(); player.setTouchUse(); }, { passive: false });
    uBtn.addEventListener('touchend', () => {}, { passive: false });
  }
}
setupTouchButtons();

// Show touch controls only on coarse-pointer devices.
if (matchMedia('(pointer: coarse)').matches && !matchMedia('(any-pointer: fine)').matches) {
  $('touch-controls')?.classList.remove('hidden');
}

// ---- Fixed timestep loop ----
const SIM_HZ = 50, SIM_DT = 1 / SIM_HZ;
const MAX_STEPS_PER_FRAME = 5;

function loop(now) {
  requestAnimationFrame(loop);

  if (G.mode !== 'flight' || !G.S) return;
  if (G.paused) {
    // Still render so it doesn't look broken.
    R.draw(G.S, me, G.pax, G.remotes, G.crew, 0.016);
    return;
  }

  const wallDt = Math.min((now - G.lastStep) / 1000, 0.25); // cap at 250ms
  G.lastStep = now;

  // Fixed timestep accumulator for simulation.
  if (G.host && G.sim) {
    G.acc += wallDt;
    let steps = 0;
    while (G.acc >= SIM_DT && steps < MAX_STEPS_PER_FRAME) {
      G.sim.step(SIM_DT);
      G.sim.setPlayer(myId, {
        x: me.x, y: me.y, z: me.z, yaw: me.yaw, pitch: me.pitch,
        seat: me.seat, use: me.use, act: me.act, held: me.held, pi: me.pi,
      });
      G.acc -= SIM_DT; steps++;
    }
    if (G.acc >= SIM_DT) G.acc = G.acc % SIM_DT; // avoid spiral
  }

  // Player update.
  player.update(wallDt, G.S, G.pax, sendAction, (s) => audio.sfx(s));

  // Send position to others.
  if (G.online) {
    G.sendT += wallDt;
    if (G.sendT >= 0.1) {
      G.sendT = 0;
      net.send('p', { x: r2(me.x), y: r2(me.y), z: r2(me.z), yaw: r2(me.yaw), pt: r2(me.pitch), s: me.seat, u: me.use, a: me.act, h: me.held, pi: me.pi?.map(r2) });
    }
    // Host sends world snapshot 8×/s.
    if (G.host && G.sim) {
      G.snapT += wallDt;
      if (G.snapT >= 0.125) {
        G.snapT = 0;
        net.send('w', G.sim.snapshot());
        // Check for game over and broadcast.
        if (G.S.over && !G._sentOver) {
          G._sentOver = true;
          net.send('end', { win: G.S.over.win, stars: G.S.over.stars, why: G.S.over.why, t: G.S.over.t });
        }
      }
    }
  }

  // Check for game over (host-side or solo).
  if (G.S.over && G.mode === 'flight') {
    G.overT += wallDt;
    if (G.overT > 2.5) {
      endFlight(G.S.over, false);
      return;
    }
  }

  // HUD + render.
  updateHUD(G.S, wallDt);
  audio.setEngine(0.6 + Math.hypot(G.S.err[0], G.S.err[1]) * 0.2, G.S.events.some(e => e.k === 'door') ? 1 : 0);
  audio.setAlarm(G.S.hp < 25 || G.S.events.some(e => e.k === 'engine'));
  R.draw(G.S, me, G.pax, G.remotes, G.crew, wallDt);
}

requestAnimationFrame((t) => { G.lastStep = t; requestAnimationFrame(loop); });
