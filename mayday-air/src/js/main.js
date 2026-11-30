// Mayday Air: entry point. Game states, the main loop, menus, HUD and the
// glue between the local player, the simulation, the network and the renderer.
import { createRenderer } from './render.js';
import { createSim, createState, applySnapshot, snapshot } from './sim.js';
import { makePassengers } from './layout.js';
import { createPlayer, describeEvent } from './player.js';
import { createNet, myName, cleanName } from './net.js';
import { createAudio } from './audio.js';
import { CREW_COLORS } from './models.js';

const $ = (id) => document.getElementById(id);
const R = createRenderer($('game'));
const audio = createAudio();
const net = createNet({
  members: (m, prevHost) => onMembers(m, prevHost),
  start: (p) => startFlight(p),
  world: (w) => onWorld(w),
  player: (p) => onPlayer(p),
  action: (from, a) => { if (game.mode === 'flight' && game.host && game.sim) game.sim.action(from, a); },
});
const myId = net.id;
const player = createPlayer(myId);
const me = player.me;

const game = {
  mode: 'menu', online: false, host: true, sim: null, S: null, pax: [], crew: [], remotes: new Map(),
  acc: 0, snapT: 0, sendT: 0, seenEv: new Set(), seenMsg: new Map(), ding: 0, overT: 0, hostId: null, paused: false,
};
window.__game = { game, me, net, R, startSolo: () => startSolo() };

// ---------------- Menus ----------------
const screens = ['menu', 'how', 'online', 'lobby', 'pause', 'results'];
let backTo = 'menu';
function show(name) {
  for (const s of screens) $('scr-' + s).classList.toggle('hidden', s !== name);
  if (name) document.exitPointerLock?.();
}
document.querySelectorAll('[data-back]').forEach((b) => b.onclick = () => { audio.sfx('click'); show(backTo); });
const nameIn = $('name');
nameIn.value = myName();
nameIn.oninput = () => { try { localStorage.setItem('mayday-name', cleanName(nameIn.value)); } catch (_) {} };
const playerName = () => cleanName(nameIn.value) || 'Crew';
const muteLabel = () => { for (const id of ['btn-mute', 'btn-pause-mute']) $(id).textContent = 'SOUND: ' + (audio.muted ? 'OFF' : 'ON'); };
muteLabel();
for (const id of ['btn-mute', 'btn-pause-mute']) $(id).onclick = () => { audio.start(); audio.toggle(); muteLabel(); };
$('btn-how').onclick = () => { audio.start(); backTo = 'menu'; show('how'); };
$('btn-solo').onclick = () => { audio.start(); startSolo(); };
$('btn-online').onclick = () => { audio.start(); backTo = 'menu'; $('online-msg').textContent = ''; show('online'); };
const sensIn = $('sens');
try { sensIn.value = localStorage.getItem('mayday-sens') || '1'; } catch (_) {}
const applySens = () => { player.setSens(0.0022 * +sensIn.value); try { localStorage.setItem('mayday-sens', sensIn.value); } catch (_) {} };
sensIn.oninput = applySens; applySens();
function showBest() {
  try { const b = JSON.parse(localStorage.getItem('mayday-best') || 'null'); $('best').textContent = b ? `Best landing: ${'★'.repeat(b.stars)} with ${b.hp}% hull` : ''; } catch (_) {}
}
showBest();
if (matchMedia('(pointer: coarse)').matches && !matchMedia('(any-pointer: fine)').matches) $('best').textContent = 'Mayday Air needs a keyboard and mouse. Try it on a laptop or desktop.';

async function goOnline(how) {
  const msg = $('online-msg');
  msg.textContent = 'Connecting...';
  try {
    if (how === 'quick') { const r = await net.quick({ name: playerName() }); if (r === 'full') { msg.textContent = 'All public flights are full. Try a private room.'; return; } }
    else if (how === 'create') await net.create({ name: playerName() });
    else {
      const r = await net.join($('join-code').value, { name: playerName() });
      if (r === 'bad') { msg.textContent = 'Type a room code first.'; return; }
      if (r === 'full') { msg.textContent = 'That flight is full (4 crew).'; return; }
    }
    game.online = true; msg.textContent = '';
    show('lobby'); renderLobby();
  } catch (e) {
    msg.textContent = "Couldn't reach the server. Check your connection (some school networks block it).";
  }
}
$('btn-quick').onclick = () => goOnline('quick');
$('btn-create').onclick = () => goOnline('create');
$('btn-join').onclick = () => goOnline('join');
$('join-code').onkeydown = (e) => { if (e.key === 'Enter') goOnline('join'); };
$('btn-leave').onclick = () => { net.leave(); game.online = false; show('menu'); };
$('btn-start').onclick = () => { audio.start(); net.start(); };

function renderLobby() {
  if (!game.online) return;
  const ms = net.members();
  $('lobby-title').textContent = net.isPublic ? 'Public flight' : 'Private room';
  $('lobby-code').innerHTML = net.isPublic ? '' : `Room code <b>${net.room}</b><br>Share it with your crew`;
  $('lobby-list').innerHTML = ms.map((m, i) => `<li><span class="dot" style="background:${CREW_COLORS[(m.c | 0) % 4]}"></span>${esc(cleanName(m.n) || 'Crew')}${m.id === myId ? ' (you)' : ''}<small>${i === 0 ? 'Host · ' : ''}${m.s === 'flight' ? 'In flight' : 'Ready'}</small></li>`).join('');
  const busy = ms.some(m => m.s === 'flight');
  const cd = net.countdown();
  $('btn-start').classList.toggle('hidden', !net.isHost());
  $('btn-start').disabled = !net.canStart();
  $('btn-start').textContent = ms.length > 1 ? `TAKE OFF (${ms.length} CREW)` : 'TAKE OFF ALONE';
  $('lobby-msg').textContent = busy ? 'A flight is in the air. Wait for it to land.' : cd > 0 ? `Taking off in ${cd}...` : net.isHost() ? (ms.length < 2 ? 'Waiting for crew. You can also take off alone.' : 'Ready when you are.') : 'Waiting for the host to take off.';
}
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

function onMembers(ms, prevHost) {
  if (game.mode === 'flight' && game.online) {
    const ids = new Set(ms.map(m => m.id));
    if (game.hostId && !ids.has(game.hostId)) { endFlight({ win: false, why: 'The host left the flight' }, true); return; }
    for (const id of [...game.remotes.keys()]) if (!ids.has(id)) { game.remotes.delete(id); game.sim?.removePlayer(id); game.crew = game.crew.filter(c => c.id !== id); }
  }
  if (game.mode !== 'flight') renderLobby();
}

// ---------------- Flights ----------------
function startSolo() {
  if (game.online) { net.leave(); game.online = false; }
  startFlight({ seed: (Math.random() * 1e9) | 0, crew: [{ id: myId, name: playerName(), c: 0 }], hostId: myId });
}
function startFlight({ seed, crew, hostId }) {
  game.crew = crew; game.hostId = hostId; game.host = hostId === myId;
  game.pax = makePassengers(seed);
  R.setupFlight(game.pax);
  if (game.host) {
    game.sim = createSim(seed, crew.map(c => c.id));
    game.sim.S.pax = game.pax; game.sim.S.paxCount = game.pax.length;
    game.S = game.sim.S;
  } else { game.sim = null; game.S = createState(seed, crew.length); }
  game.remotes.clear();
  for (const c of crew) if (c.id !== myId) game.remotes.set(c.id, { id: c.id, name: c.name, c: c.c, buf: [], st: null });
  player.reset(Math.max(0, crew.findIndex(c => c.id === myId)));
  game.acc = 0; game.seenEv.clear(); game.seenMsg.clear(); game.ding = 0; game.overT = 0; game.paused = false;
  game.mode = 'flight';
  show(null);
  $('hud').classList.remove('hidden');
  $('click-to-play').classList.remove('hidden');
  audio.start(); audio.sfx('ding');
}
$('click-to-play').onclick = () => lock();
function lock() {
  audio.start();
  const p = $('game').requestPointerLock?.();
  if (p && p.catch) p.catch(() => {});
}
document.addEventListener('pointerlockchange', () => {
  const locked = !!document.pointerLockElement;
  if (game.mode !== 'flight') return;
  if (locked) { $('click-to-play').classList.add('hidden'); show(null); game.paused = false; }
  else if (!game.S?.over && !window.__testLock) { game.paused = !game.online; $('pause-title').textContent = game.online ? 'Menu (the flight keeps going!)' : 'Paused'; show('pause'); }
});
$('btn-resume').onclick = () => { show(null); lock(); };
$('btn-quit').onclick = () => { quitFlight(); };
function quitFlight() {
  game.mode = 'menu'; game.sim = null; $('hud').classList.add('hidden'); $('click-to-play').classList.add('hidden');
  if (game.online) { net.backToLobby(); show('lobby'); renderLobby(); } else show('menu');
}
function endFlight(over, early) {
  game.mode = 'results';
  $('hud').classList.add('hidden'); $('click-to-play').classList.add('hidden');
  const S = game.S;
  $('res-title').textContent = over.win ? 'Landed!' : early ? 'Flight over' : 'MAYDAY!';
  $('res-stars').innerHTML = over.win ? [0, 1, 2].map(i => `<span class="${i < over.stars ? '' : 'off'}">★</span>`).join('') : '';
  $('res-why').textContent = over.why + (over.win ? `. Hull left: ${Math.ceil(S.hp)}%.` : '.');
  const st = S.stats || {};
  $('res-stats').innerHTML = early ? '' : [
    `Flight time: ${fmt(over.t || S.t)}`, `Problems fixed: ${st.fixed || 0}`, `Fires started: ${st.fires || 0}`,
    `Things lost out the door: ${st.lost || 0}`, `Goat recaptures: ${st.goat || 0}`,
  ].map(x => `<li>${x}</li>`).join('');
  if (over.win) {
    audio.sfx('win');
    try { const b = JSON.parse(localStorage.getItem('mayday-best') || 'null'), hp = Math.ceil(S.hp); if (!b || over.stars > b.stars || (over.stars === b.stars && hp > b.hp)) localStorage.setItem('mayday-best', JSON.stringify({ stars: over.stars, hp })); } catch (_) {}
    showBest();
  }
  $('btn-again').textContent = game.online ? 'BACK TO LOBBY' : 'FLY AGAIN';
  show('results');
}
$('btn-again').onclick = () => { if (game.online) { net.backToLobby(); game.mode = 'menu'; show('lobby'); renderLobby(); } else startSolo(); };
$('btn-menu').onclick = () => { if (game.online) { net.leave(); game.online = false; } game.mode = 'menu'; show('menu'); };
const fmt = (s) => { s = Math.max(0, Math.ceil(s)); return Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0'); };

addEventListener('keydown', (e) => {
  if (e.code === 'KeyM' && document.activeElement?.tagName !== 'INPUT') { audio.toggle(); muteLabel(); }
});

// ---------------- Network glue ----------------
function onWorld(w) {
  if (game.mode !== 'flight' || game.host) return;
  applySnapshot(game.S, w);
}
function onPlayer(p) {
  if (game.mode !== 'flight') return;
  const r = game.remotes.get(p.f);
  if (!r) return;
  const ok = [p.x, p.y, p.z, p.yaw].every(Number.isFinite);
  if (!ok) return;
  const st = { x: p.x, y: p.y, z: p.z, yaw: p.yaw, pitch: +p.pt || 0, seat: !!p.s, use: !!p.u, act: p.a | 0, pi: Array.isArray(p.pi) ? p.pi.map(v => Math.max(-1, Math.min(1, +v || 0))) : [0, 0] };
  r.st = st;
  r.buf.push({ t: performance.now(), x: st.x, y: st.y, z: st.z, ry: st.yaw, yaw: st.yaw, pitch: st.pitch, seat: st.seat, use: st.use, held: p.h ?? null });
  if (r.buf.length > 20) r.buf.shift();
  if (game.host && game.sim) game.sim.setPlayer(p.f, st);
}
function sendAction(a) {
  if (game.host) game.sim?.action(myId, a);
  else net.send('a', a);
}
const r2 = (v) => Math.round(v * 100) / 100;

// ---------------- HUD ----------------
const hud = { hull: $('hull-fill'), hullN: $('hull-num'), trip: $('trip-fill'), plane: $('trip-plane'), time: $('trip-time'), alerts: $('alerts'), feed: $('feed'), held: $('held'), crew: $('crew'), prompt: $('prompt'), hold: $('hold'), pilot: $('pilot'), danger: $('danger') };
const gP = $('g-pitch').getContext('2d'), gH = $('g-head').getContext('2d');
let hudT = 0, lastAlerts = '', lastCrew = '';
const HELD_INFO = { ext: ['Extinguisher', 'Hold click to spray'], wrench: ['Wrench', 'Hold click on a sparking panel'], snack: ['Snack', 'Click an angry passenger'], crate: ['Crate', 'Carry it to the cargo net'], bag: ['Bag', 'Click to throw'], goat: ['Goat', 'Put it in its pen in the cargo hold'] };
function drawGauge(g, v, label) {
  const w = 160, c = 80; g.clearRect(0, 0, w, w);
  g.fillStyle = '#0b1424'; g.beginPath(); g.arc(c, c, 74, 0, 7); g.fill();
  g.fillStyle = 'rgba(80,220,130,0.25)'; g.beginPath(); g.moveTo(c, c); g.arc(c, c, 70, -Math.PI / 2 - 0.72, -Math.PI / 2 + 0.72); g.fill();
  g.fillStyle = 'rgba(255,70,50,0.18)'; g.beginPath(); g.moveTo(c, c); g.arc(c, c, 70, -Math.PI / 2 + 0.72, -Math.PI / 2 + 1.25); g.arc(c, c, 0, 0, 0); g.fill();
  g.beginPath(); g.moveTo(c, c); g.arc(c, c, 70, -Math.PI / 2 - 1.25, -Math.PI / 2 - 0.72); g.fill();
  const a = -Math.PI / 2 + v * 1.2, bad = Math.abs(v) > 0.6;
  g.strokeStyle = bad ? '#ff4a3a' : '#7dffb0'; g.lineWidth = 7; g.lineCap = 'round';
  g.beginPath(); g.moveTo(c, c); g.lineTo(c + Math.cos(a) * 62, c + Math.sin(a) * 62); g.stroke();
  g.fillStyle = '#fff'; g.beginPath(); g.arc(c, c, 6, 0, 7); g.fill();
}
function updateHud(S) {
  const hp = Math.max(0, S.hp);
  hud.hull.style.width = hp + '%';
  hud.hull.style.background = hp > 50 ? '#7dffb0' : hp > 25 ? '#ffcf4a' : '#ff4a3a';
  hud.hullN.textContent = Math.ceil(hp) + '%';
  const k = Math.min(1, S.t / S.dur);
  hud.trip.style.width = k * 100 + '%'; hud.plane.style.left = k * 100 + '%';
  hud.time.textContent = fmt(S.dur - S.t);
  hud.danger.classList.toggle('on', hp < 25 && Math.floor(performance.now() / 400) % 2 === 0);
  // Prompt and hold bar.
  const t = me.target;
  hud.prompt.classList.toggle('hidden', !t);
  if (t) hud.prompt.textContent = t.prompt;
  const ev = me.act && S.events.find(e => e.id === me.act);
  const sev = !ev && me.use && t && t.kind === 'spark' && t.ev;
  const pe = ev || sev;
  hud.hold.classList.toggle('hidden', !pe);
  if (pe) hud.hold.firstChild.style.width = Math.min(100, (S.events.find(e => e.id === pe.id)?.prog || 0) * 100) + '%';
  // Held item.
  const held = me.held != null && S.objs.find(o => o.id === me.held);
  hud.held.classList.toggle('hidden', !held);
  if (held) hud.held.innerHTML = `${HELD_INFO[held.type][0]}<small>${HELD_INFO[held.type][1]} · Q to drop</small>`;
  hud.pilot.classList.toggle('hidden', !me.seat);
  if (me.seat) { drawGauge(gP, S.err[0]); drawGauge(gH, S.err[1]); }
  const now = performance.now();
  if (now - hudT < 150) return;
  hudT = now;
  // Problems list.
  const list = [...S.events].sort((a, b) => b.id - a.id).slice(0, 7);
  const off = Math.max(Math.abs(S.err[0]), Math.abs(S.err[1]));
  let html = '';
  if (off > 0.6) html += `<div class="alert"><b>Off course!</b><small>${S.pilot ? 'Pilot: get the needles back in the green' : 'Nobody is flying! Get to the cockpit'}</small></div>`;
  else if (S.pilot == null && off > 0.4) html += `<div class="alert warn"><b>Drifting off course</b><small>Someone should fly the plane</small></div>`;
  for (const e of list) {
    const d = describeEvent(e);
    const warn = ['pax', 'bin', 'cargo', 'goat'].includes(e.k);
    const p = e.k === 'fire' ? 1 - e.a : e.prog;
    html += `<div class="alert ${warn ? 'warn' : ''}"><b>${d.name}${d.where ? ' · ' + d.where : ''}</b><small>${d.how}</small>${p > 0.01 ? `<div class="p"><div style="width:${Math.round(Math.min(1, p) * 100)}%"></div></div>` : ''}</div>`;
  }
  if (S.events.length > 7) html += `<div class="alert warn"><b>+${S.events.length - 7} more</b></div>`;
  if (html !== lastAlerts) { hud.alerts.innerHTML = html; lastAlerts = html; }
  // Messages.
  for (const m of S.msgs) if (!game.seenMsg.has(m.id)) {
    game.seenMsg.set(m.id, now);
    if (m.kind === 'good') audio.sfx('good');
    const div = document.createElement('div'); div.className = 'msgline ' + m.kind; div.textContent = m.text; div.dataset.t = now;
    hud.feed.appendChild(div);
  }
  for (const d of [...hud.feed.children]) if (now - d.dataset.t > 6000 || hud.feed.children.length > 5) d.remove();
  // Crew.
  const crewHtml = game.crew.map(c => `<div style="color:${CREW_COLORS[c.c % 4]}">${esc(c.name)}${c.id === myId ? ' (you)' : ''}${S.pilot === c.id ? ' ✈ flying' : ''}</div>`).join('');
  if (crewHtml !== lastCrew) { hud.crew.innerHTML = crewHtml; lastCrew = crewHtml; }
}

// ---------------- Main loop ----------------
const menuS = createState(1, 1);
const menuPax = makePassengers(7);
R.setupFlight(menuPax);
let last = performance.now();
function loop(now) {
  requestAnimationFrame(loop);
  const dt = Math.min(0.05, (now - last) / 1000); last = now;
  if (game.mode === 'flight' || (game.mode === 'results' && game.S)) flightFrame(dt);
  else menuFrame(dt, now);
}
function menuFrame(dt, now) {
  menuS.t += dt;
  const t = now / 1000;
  const view = { x: Math.sin(t * 0.07) * 0.3, y: 0, z: 2 - ((t * 0.6) % 14), eye: 1.65, yaw: Math.sin(t * 0.2) * 0.5, pitch: -0.08, id: '_', held: null, target: null };
  R.frame({ S: menuS, me: view, others: [], pax: menuPax, local: true }, dt);
  audio.ambience({ flying: false, turb: 0, door: false, fire: 0, spray: false });
}
// A hidden tab gets no animation frames. Keep the flight going anyway, so a
// host who switches tabs doesn't freeze everyone else's plane.
setInterval(() => {
  if (!document.hidden || game.mode !== 'flight') return;
  const now = performance.now(), dt = Math.min(0.1, (now - last) / 1000); last = now;
  simTick(dt);
}, 50);
function flightFrame(dt) {
  simTick(dt);
  const S = game.S;
  const others = [...game.remotes.values()].filter(r => r.buf.length).map(r => ({ id: r.id, name: r.name, c: r.c, buf: r.buf }));
  const shake = S.over && !S.over.win ? 0.15 : 0;
  R.frame({ S, me: { ...me, id: myId }, others, pax: game.pax, local: game.host, shake }, dt);
}
function simTick(dt) {
  const S = game.S;
  const flying = game.mode === 'flight';
  if (flying && !game.paused) {
    const h = S.objs.find(o => o.holder === myId);
    me.held = h ? h.id : null;
    player.update(dt, S, game.pax, sendAction, audio.sfx);
    const st = { x: r2(me.x), y: r2(me.y), z: r2(me.z), yaw: r2(me.yaw), pitch: r2(me.pitch), seat: me.seat, use: me.use, act: me.act, pi: me.pi };
    if (game.host) {
      game.sim.setPlayer(myId, st);
      game.acc += dt;
      while (game.acc >= 1 / 60) { game.sim.step(1 / 60); game.acc -= 1 / 60; }
      if (game.online && performance.now() - game.snapT > 125) { game.snapT = performance.now(); net.send('w', snapshot(S)); }
    } else S.t += dt;
    if (game.online && performance.now() - game.sendT > 100) {
      game.sendT = performance.now();
      net.send('p', { x: st.x, y: st.y, z: st.z, yaw: st.yaw, pt: st.pitch, s: st.seat ? 1 : 0, u: st.use ? 1 : 0, a: st.act, pi: me.pi, h: me.held });
    }
    sounds(S);
    if (S.over) {
      if (!game.overT) { game.overT = performance.now(); if (!S.over.win) audio.sfx('boom'); if (game.online && game.host) net.send('w', snapshot(S)); }
      else if (performance.now() - game.overT > (S.over.win ? 1200 : 2600)) endFlight(S.over);
    }
    if (!document.hidden) updateHud(S);
  }
}
let bleatT = 0;
function sounds(S) {
  for (const e of S.events) if (!game.seenEv.has(e.id)) { game.seenEv.add(e.id); audio.sfx(e.k === 'pax' || e.k === 'bin' ? 'click' : 'alarm'); }
  if ((S.ding || 0) !== game.ding) { game.ding = S.ding || 0; audio.sfx('ding'); }
  const fire = S.events.filter(e => e.k === 'fire').reduce((a, e) => a + e.a, 0);
  const spray = me.use && me.held != null && S.objs.find(o => o.id === me.held)?.type === 'ext';
  audio.ambience({ flying: true, turb: S.turb, door: S.events.some(e => e.k === 'door'), fire, spray });
  if (S.events.some(e => e.k === 'goat') && performance.now() > bleatT) { bleatT = performance.now() + 2500 + Math.random() * 4000; audio.sfx('bleat'); }
}
requestAnimationFrame(loop);
