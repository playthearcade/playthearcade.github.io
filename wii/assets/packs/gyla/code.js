'use strict';
const window = globalThis, location = { search: '' }, innerWidth = N.W, innerHeight = 480;
Number.prototype.toLocaleString = function () { let s = String(this), m = /^(-?)(\d)(?:\.(\d+))?e\+(\d+)$/.exec(s); if (m) s = m[1] + m[2] + (m[3] || '').padEnd(+m[4], '0'); return s.replace(/\B(?=(\d{3})+(?!\d))/g, ','); };
const addEventListener = () => {}, performance = { now: () => N.now() }, console = { error: e => N.log('error ' + e + (e && e.stack || '')), log: s => N.log(String(s)) };
const LATER = []; let clock_ = 0;
const setTimeout = (f, ms = 0) => { LATER.push({ at: clock_ + ms / 1000, f }); return LATER.length; }, requestAnimationFrame = f => setTimeout(f);
let keptAt = -1, kept_ = null;
const localStorage = { getItem: k => k === 'gambleLifeSave' ? N.kept() : null, setItem: (k, v) => { if (k === 'gambleLifeSave') { kept_ = v; if (keptAt < 0) keptAt = clock_ + 1.5; } }, removeItem() {} };
const keep = () => { if (kept_ != null) N.keep(kept_); kept_ = null; keptAt = -1; };
const IDS = {};
let CHANGED = 0;                                    // goes up when the panel has to be set out again
class El {
  constructor(tag) { this.tag = tag; this.kids = []; this.t_ = ''; this.h_ = false; this.c = new Set(); this.style = { setProperty() {} }; this.dataset = {}; this.disabled = false; this.up = null;
    const c = this.c; this.classList = { add: (...a) => a.forEach(x => c.add(x)), remove: (...a) => a.forEach(x => c.delete(x)), contains: x => c.has(x), toggle: (x, on) => { if (on === undefined) on = !c.has(x); if (on) c.add(x); else c.delete(x); return on; } }; }
  get t() { return this.t_; } set t(s) { if (s !== this.t_) { this.t_ = s; CHANGED++; } } get hidden() { return this.h_; } set hidden(v) { if (v !== this.h_) { this.h_ = v; CHANGED++; } }
  get id() { return this.i || ''; } set id(s) { this.i = s; if (s) IDS[s] = this; }
  get className() { return [...this.c].join(' '); } set className(s) { this.c.clear(); for (const x of s.split(' ')) if (x) this.c.add(x); }
  get textContent() { return this.kids.length ? this.kids.map(k => k.textContent).join('') : this.t.replace(/<[^>]*>/g, ''); } set textContent(s) { if (this.kids.length) { this.kids.length = 0; CHANGED++; } this.t = String(s); }
  get innerHTML() { return this.t; } set innerHTML(s) { if (this.kids.length) { this.kids.length = 0; CHANGED++; } this.t = String(s); }
  appendChild(k) { if (k.up) k.remove(); k.up = this; this.kids.push(k); CHANGED++; return k; }
  remove() { if (this.up) { const l = this.up.kids, i = l.indexOf(this); if (i >= 0) l.splice(i, 1); CHANGED++; this.up = null; } }
  get firstElementChild() { return this.kids[0] || null; }
  all(f, out = []) { for (const k of this.kids) { if (f(k)) out.push(k); k.all(f, out); } return out; }
  querySelectorAll(s) { return this.all(k => k.tag === s); } querySelector() { return null; }
  addEventListener() {} getContext() { return null; }
}
const document = { getElementById: id => IDS[id] || (IDS[id] = Object.assign(new El('div'), { id })), createElement: t => new El(t), addEventListener() {},
  querySelectorAll: s => { const g = IDS.gp ? [IDS.gpBets, IDS.gpCtl].filter(Boolean) : [], chip = s.includes('.chip'), btn_ = s.includes('.gbtn'), out = []; if (chip || btn_) for (const e of g) e.all(k => chip && k.c.has('chip') || btn_ && k.c.has('gbtn'), out); return out; } };
const node = k => function () { return N.node(k); }, geo = (k, f) => function (...a) { return N.geo(k, ...f(...a)); }, TAU = Math.PI * 2;
let NET_ = null;
const THREE = {
  Vector3: function (x, y, z) { return N.vec(x, y, z); }, Group: node(0), Scene: node(0), PerspectiveCamera: function () { const c = N.node(0); c.aspect = N.W / 480; return c; },
  Color: class { constructor(c) { this.v = typeof c === 'number' ? (c << 8 | 255) >>> 0 : N.css(c); } convertSRGBToLinear() { return this; } },
  BoxGeometry: geo('b', (w, h, d) => [w, h, d]), PlaneGeometry: geo('p', (w, h) => [w, h]), CylinderGeometry: geo('c', (a, b, h, s = 8) => [a, b, h, s]), ConeGeometry: geo('c', (r, h, s = 8) => [0, r, h, s]),
  SphereGeometry: geo('s', (r, a = 8, b = 6, c, d, e, t = Math.PI) => [r, a, b, t]), TorusGeometry: geo('t', (r, t, a = 8, b = 6) => [r, t, a, b]), CircleGeometry: geo('d', (r, s = 8) => [r, s]), RingGeometry: geo('r', (a, b, s = 8) => [a, b, s]), OctahedronGeometry: geo('o', r => [r]),
  Mesh: function (g, m) { return N.mesh(g, m); }, Sprite: function (m) { const s = N.node(2); s.material = m; return s; },
  MeshStandardMaterial: function (o) { return N.mat(false, o); }, SpriteMaterial: function (o) { if (o.sizeAttenuation === false) o.label = true; return N.mat(true, o); },
  MeshBasicMaterial: function (o = {}) { if (o.wireframe) o = Object.assign({}, o, { map: NET_ || (NET_ = canvasTex(256, 128, (g, w, h) => { g.fillStyle = '#fff'; for (let i = 0; i <= 20; i++) g.fillRect(i * (w - 1) / 20, 0, 1, h); for (let i = 0; i <= 10; i++) g.fillRect(0, i * (h - 1) / 10, w, 1); })) }); return N.mat(true, o); },
  CanvasTexture: function (c) { return N.pic(c); }, AdditiveBlending: 2, NormalBlending: 1, DoubleSide: 2, FrontSide: 0, RepeatWrapping: 1000,
  WebGLRenderer: function () { return { shadowMap: {}, setPixelRatio() {}, setSize() {}, render() {} }; },
};
for (const k of ['PointLight', 'SpotLight', 'DirectionalLight', 'HemisphereLight', 'AmbientLight']) THREE[k] = function () { const o = N.node(0); o.intensity = 0; o.target = N.node(0); o.shadow = { mapSize: { set() {} }, camera: {} }; return o; };
THREE.Fog = function () { return {}; };

const $ = id => document.getElementById(id);
const rand = (a, b) => a + Math.random() * (b - a), randi = (a, b) => Math.floor(rand(a, b + 1)), pick = a => a[Math.floor(Math.random() * a.length)];
const clamp = (v, a, b) => Math.max(a, Math.min(b, v)), lerp = (a, b, t) => a + (b - a) * t;
const ease = t => t < 0.5 ? 2 * t * t : 1 - Math.pow(-2 * t + 2, 2) / 2, easeOut = t => 1 - Math.pow(1 - t, 3);
const fmt = n => (n < 0 ? '−$' : '$') + Math.round(Math.abs(n)).toLocaleString('en-US');
const fmtK = n => n >= 1000 ? (n % 1000 ? (n / 1000).toFixed(1) : n / 1000) + 'K' : String(n);
const shuffle = a => { for (let i = a.length - 1; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [a[i], a[j]] = [a[j], a[i]]; } return a; };
const weighted = list => { let r = Math.random() * list.reduce((s, x) => s + x.w, 0); for (const x of list) { r -= x.w; if (r <= 0) return x; } return list[list.length - 1]; };
const TRAILER = /[?&]trailer\b/.test(location.search); // 1.1.1: opened by the site's Play trailer button
const START = 80000, CREDIT = 10000, VERSION = '1.2.1', SKEY = 'gambleLifeSave';
const save = Object.assign({ money: START, peak: START, rounds: 0, wins: 0, biggest: 0, deaths: 0, played: {}, bet: 1000, stress: 0, seenVersion: '', volume: 0.7, music: true, quality: 'high' },
  (() => { try { return JSON.parse(localStorage.getItem(SKEY)) || {}; } catch (e) { return {}; } })());
if (!save.rounds && save.money === 50000) save.money = START; // never played before 1.0.4: start with the new amount
const MAXM = 1e300;
function sane() { const f = (v, d) => typeof v === 'number' && !Number.isNaN(v) ? clamp(v, -MAXM, MAXM) : d;
  save.peak = f(save.peak, START); save.money = f(save.money, Math.max(START, save.peak)); save.biggest = f(save.biggest, 0); save.bet = Math.max(100, f(save.bet, 1000)); save.peak = Math.max(save.peak, save.money); }
sane();
let wiped = false;
(() => { let pb = null, px = 0, py = 0, got = false;
  document.addEventListener('pointerdown', e => { const b = e.target.closest && e.target.closest('button'); pb = b && !b.disabled ? b : null; px = e.clientX; py = e.clientY; got = false; }, true);
  document.addEventListener('click', e => { if (pb && e.target.closest && e.target.closest('button') === pb) got = true; }, true);
  document.addEventListener('pointerup', e => { const b = pb; if (!b) return; const r = b.getBoundingClientRect(), pad = 30;
    const near = e.clientX > r.left - pad && e.clientX < r.right + pad && e.clientY > r.top - pad && e.clientY < r.bottom + pad && Math.hypot(e.clientX - px, e.clientY - py) < 60;
    setTimeout(() => { if (!got && near && b.isConnected && !b.disabled && pb === b) b.click(); pb = null; }, 350); }, true);
})();
function store() { if (wiped) return; sane(); try { localStorage.setItem(SKEY, JSON.stringify(save)); } catch (e) {} }
const Sound = (() => { const last = {}; const say = n => { if (save.volume > 0) N.sfx(n, Math.min(255, 255 * Math.pow(save.volume, 0.6))); };
  return { init() {}, tone() {}, hiss(v, d) { say(d < 1.2 ? 'puffin' : 'puffout'); }, get ctx() { return null; }, setVolume() {}, play(n) { const now = performance.now(); if (last[n] && now - last[n] < 30) return; last[n] = now; say(n); } }; })();
const Music = { start() { N.music(save.music && save.volume > 0); }, stop() { N.music(false); } };

const canvas = new El('canvas');
const renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance', logarithmicDepthBuffer: true });
renderer.outputEncoding = THREE.sRGBEncoding; renderer.toneMapping = THREE.ACESFilmicToneMapping; renderer.toneMappingExposure = 1.15;
renderer.shadowMap.enabled = true; renderer.shadowMap.type = THREE.PCFSoftShadowMap;
const scene = new THREE.Scene(); scene.background = new THREE.Color(0x0a0507); scene.fog = new THREE.Fog(0x0a0507, 60, 150);
const camera = new THREE.PerspectiveCamera(55, 1, 0.08, 260);
const MATS = {};
function mat(color, o = {}) { const k = color + JSON.stringify(o); if (MATS[k]) return MATS[k]; const m = new THREE.MeshStandardMaterial(Object.assign({ color: new THREE.Color(color).convertSRGBToLinear(), roughness: 0.6, metalness: 0 }, o));
  if (o.emissive) m.emissive = new THREE.Color(o.emissive).convertSRGBToLinear(); return MATS[k] = m; }
const GOLD = () => mat('#d9a830', { metalness: 0.85, roughness: 0.3 });
function mesh(geo, m, x = 0, y = 0, z = 0, parent) { const o = new THREE.Mesh(geo, m); o.position.set(x, y, z); o.castShadow = o.receiveShadow = true; if (parent) parent.add(o); return o; }
const box = (w, h, d, c, x, y, z, p, o) => mesh(new THREE.BoxGeometry(w, h, d), typeof c === 'string' ? mat(c, o) : c, x, y, z, p);
const cyl = (rt, rb, h, seg, c, x, y, z, p, o) => mesh(new THREE.CylinderGeometry(rt, rb, h, seg), typeof c === 'string' ? mat(c, o) : c, x, y, z, p);
const sph = (r, c, x, y, z, p, o) => mesh(new THREE.SphereGeometry(r, 18, 14), typeof c === 'string' ? mat(c, o) : c, x, y, z, p);
function canvasTex(w, h, draw) { const c = document.createElement('canvas'); c.width = w; c.height = h; const g = c.getContext('2d'); draw(g, w, h); const t = new THREE.CanvasTexture(c); t.encoding = THREE.sRGBEncoding; t.anisotropy = 4; t.userData = { c, g }; return t; }
function textTex(text, o = {}) { return canvasTex(o.w || 512, o.h || 128, (g, w, h) => { if (o.bg) { g.fillStyle = o.bg; g.fillRect(0, 0, w, h); } if (o.border) { g.strokeStyle = o.border; g.lineWidth = 8; g.strokeRect(4, 4, w - 8, h - 8); }
  const font = sz => o.font && /px/.test(o.font) ? o.font.replace(/\d+px/, sz + 'px') : `${o.weight || '400'} ${sz}px ${o.font || "'Russo One', Impact, sans-serif"}`;
  let sz = o.size || 64; g.font = font(sz); const maxW = w * (o.border ? 0.86 : 0.92); while (sz > 8 && g.measureText(text).width > maxW) { sz -= 2; g.font = font(sz); }
  g.fillStyle = o.color || '#fff'; g.textAlign = 'center'; g.textBaseline = 'middle'; if (o.glow) { g.shadowColor = o.glow; g.shadowBlur = 18; }
  g.fillText(text, w / 2, h / 2 + (o.dy || 0)); }); }
function plane(w, h, tex, x, y, z, p, basic = true) { const o = { map: tex, transparent: true, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }; const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), basic ? new THREE.MeshBasicMaterial(Object.assign(o, { toneMapped: false })) : new THREE.MeshStandardMaterial(Object.assign(o, { roughness: 0.5 })));
  m.position.set(x, y, z); if (p) p.add(m); return m; }
const TW = [];
const tween = (dur, fn) => new Promise(res => TW.push({ t: 0, dur: Math.max(0.0001, dur), fn, res }));
const wait = s => tween(s, () => {});
function runTweens(dt) { for (let i = TW.length - 1; i >= 0; i--) { const w = TW[i]; w.t += dt; const k = Math.min(1, w.t / w.dur); w.fn(k); if (k >= 1) { TW.splice(i, 1); w.res(); } } }
const SUITS = ['♠', '♥', '♦', '♣'], RANKS = ['', 'A', '2', '3', '4', '5', '6', '7', '8', '9', '10', 'J', 'Q', 'K'];
const CARD_TEX = {};
function rr(g, x, y, w, h, r) { g.beginPath(); g.moveTo(x + r, y); g.arcTo(x + w, y, x + w, y + h, r); g.arcTo(x + w, y + h, x, y + h, r); g.arcTo(x, y + h, x, y, r); g.arcTo(x, y, x + w, y, r); g.closePath(); }
function cardTex(r, s) { const k = r + '-' + s; if (CARD_TEX[k]) return CARD_TEX[k];
  return CARD_TEX[k] = canvasTex(256, 356, (g, w, h) => { g.fillStyle = '#fbf8f1'; rr(g, 2, 2, w - 4, h - 4, 22); g.fill(); g.strokeStyle = '#c9c1b0'; g.lineWidth = 3; g.stroke();
    const red = s === 1 || s === 2; g.fillStyle = red ? '#c0182b' : '#14141a'; g.textAlign = 'center'; g.textBaseline = 'middle';
    g.font = "700 54px 'Barlow', Arial"; g.fillText(RANKS[r], 40, 46); g.font = '44px Arial'; g.fillText(SUITS[s], 40, 96);
    g.save(); g.translate(w - 40, h - 46); g.rotate(Math.PI); g.font = "700 54px 'Barlow', Arial"; g.fillText(RANKS[r], 0, 0); g.font = '44px Arial'; g.fillText(SUITS[s], 0, -50); g.restore();
    if (r > 10) { g.strokeStyle = red ? '#c0182b' : '#14141a'; g.lineWidth = 6; rr(g, 66, 76, 124, 204, 14); g.stroke(); g.font = "400 110px 'Russo One', Impact"; g.fillText(RANKS[r], w / 2, h / 2 - 8); g.font = '50px Arial'; g.fillText(SUITS[s], w / 2, h / 2 + 76); }
    else { g.font = r === 1 ? '150px Arial' : '120px Arial'; g.fillText(SUITS[s], w / 2, h / 2 + 6); } }); }
const BACK_TEX = canvasTex(256, 356, (g, w, h) => { g.fillStyle = '#fbf8f1'; rr(g, 2, 2, w - 4, h - 4, 22); g.fill(); g.fillStyle = '#8e1424'; rr(g, 16, 16, w - 32, h - 32, 14); g.fill();
  g.strokeStyle = 'rgba(255,215,120,.55)'; g.lineWidth = 3; for (let i = -h; i < w + h; i += 22) { g.beginPath(); g.moveTo(i, 16); g.lineTo(i + h, h); g.stroke(); g.beginPath(); g.moveTo(i + h, 16); g.lineTo(i, h); g.stroke(); }
  g.fillStyle = '#f5c04a'; g.beginPath(); g.arc(w / 2, h / 2, 46, 0, 7); g.fill(); g.fillStyle = '#8e1424'; g.font = "400 40px 'Russo One', Impact"; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText('GL', w / 2, h / 2 + 2); });
const CARD_GEO = new THREE.BoxGeometry(0.5, 0.008, 0.7), EDGE_MAT = new THREE.MeshStandardMaterial({ color: 0xf2eee4, roughness: 0.6 });
const BACK_MAT = new THREE.MeshStandardMaterial({ map: BACK_TEX, roughness: 0.55 });
function newDeck(decks = 1) { const d = []; for (let k = 0; k < decks; k++) for (let s = 0; s < 4; s++) for (let r = 1; r <= 13; r++) d.push({ r, s }); return shuffle(d); }
function makeCard(c) { const face = new THREE.MeshStandardMaterial({ map: cardTex(c.r, c.s), roughness: 0.55 }); const m = new THREE.Mesh(CARD_GEO, [EDGE_MAT, EDGE_MAT, face, BACK_MAT, EDGE_MAT, EDGE_MAT]); m.castShadow = true; m.userData.card = c; return m; }
async function deal(parent, c, x, z, { up = true, y = 0.985, from = [1.3, 1.1, -0.7], dur = 0.42, rot = 0 } = {}) { const m = makeCard(c); parent.add(m); m.position.set(...from); m.rotation.set(0, 0, Math.PI); Sound.play('card');
  await tween(dur, k => { const e = easeOut(k); m.position.set(lerp(from[0], x, e), lerp(from[1], y, e) + Math.sin(k * Math.PI) * 0.25, lerp(from[2], z, e)); m.rotation.z = up ? Math.PI * (1 - e) : Math.PI; m.rotation.y = rot * e; }); return m; }
async function flip(m) { Sound.play('card'); const y0 = m.position.y; await tween(0.3, k => { m.rotation.z = Math.PI * (1 - k); m.position.y = y0 + Math.sin(k * Math.PI) * 0.15; }); }
async function sweep(parent, list) { if (!list.length) return; const st = list.map(m => m.position.clone()); await tween(0.3, k => list.forEach((m, i) => { m.position.x = st[i].x - 2.5 * k; m.position.y = st[i].y + k * 0.1; }));
  list.forEach(m => { parent.remove(m); m.material[2].dispose(); }); list.length = 0; }
const PIPS = { 1: [[0, 0]], 2: [[-1, -1], [1, 1]], 3: [[-1, -1], [0, 0], [1, 1]], 4: [[-1, -1], [1, -1], [-1, 1], [1, 1]], 5: [[-1, -1], [1, -1], [0, 0], [-1, 1], [1, 1]], 6: [[-1, -1], [1, -1], [-1, 0], [1, 0], [-1, 1], [1, 1]] };
const DIE_MATS = (color = '#f7f3ea', pip = '#14141a') => [3, 4, 1, 6, 2, 5].map(v => new THREE.MeshStandardMaterial({ roughness: 0.35, map: canvasTex(128, 128, (g, w) => { g.fillStyle = color; g.fillRect(0, 0, w, w);
  g.fillStyle = v === 1 ? '#c0182b' : pip; for (const [a, b] of PIPS[v]) { g.beginPath(); g.arc(64 + a * 34, 64 + b * 34, v === 1 ? 20 : 13, 0, 7); g.fill(); } }) }));
const FACE_ROT = { 1: [0, 0], 2: [-Math.PI / 2, 0], 3: [0, Math.PI / 2], 4: [0, -Math.PI / 2], 5: [Math.PI / 2, 0], 6: [Math.PI, 0] };
function makeDie(size = 0.3, mats) { const outer = new THREE.Group(), inner = new THREE.Mesh(new THREE.BoxGeometry(size, size, size), mats || DIE_MATS()); inner.castShadow = true; outer.add(inner); outer.userData.inner = inner; outer.userData.size = size; return outer; }
async function rollDice(dice, values, spots, { from = [1.4, 1.5, 0.6], dur = 1.1, y = 0.98 } = {}) { Sound.play('dice');
  const st = dice.map(d => { d.visible = true; const sp = [rand(-1, 1) * 9, rand(-1, 1) * 9, rand(-1, 1) * 9]; return sp; });
  await tween(dur, k => { const e = easeOut(k); dice.forEach((d, i) => { const s = d.userData.size, [tx, tz] = spots[i], bounce = Math.abs(Math.sin(k * Math.PI * 3)) * (1 - k) * 0.5;
    d.position.set(lerp(from[0], tx, e), y + s / 2 + bounce + (1 - e) * (from[1] - y) * 0.4, lerp(from[2], tz, e)); const inn = d.userData.inner, [fx, fz] = FACE_ROT[values[i]];
    inn.rotation.x = fx + st[i][0] * (1 - e); inn.rotation.z = fz + st[i][2] * (1 - e); inn.rotation.y = st[i][1] * (1 - e); }); });
  dice.forEach(d => { d.rotation.y = rand(-0.5, 0.5); }); Sound.play('dice'); }
const WIN_RATE = 0.4; // (1.0.8: no longer used for the odds; kept for anything that still reads it)
const HOUSE_TILT = 0.05; // 1.0.8: real odds, and a win turns into a loss this often
function rigged(gen, isWin) { let o = gen(); if (isWin(o) && Math.random() < HOUSE_TILT) for (let i = 0; i < 4000 && isWin(o); i++) o = gen(); return o; }
const STEP_TILT = 0.01, riggedStep = (p = 0.5) => Math.random() < p * (1 - STEP_TILT);
const GAMES = [], STATIONS = [];
let mode = 'title', cur = null, busy = false, roundOpen = false, dead = false;
function defGame(g) { GAMES.push(g); }
const CAMS = { machine: [[0, 1.85, 3.0], [0, 1.6, 0]], table: [[0, 2.6, 2.7], [0, 0.95, -0.1]], wheel: [[0, 2.3, 5.4], [0, 2.2, 0]], track: [[0, 4.2, 6.2], [0, 0.5, 0]], small: [[0, 2.0, 2.3], [0, 1.0, 0]] };
let hudMoney = save.money;
function roll(box, text) { let s = box.firstElementChild; if (!s || !s.classList.contains('mq')) { box.textContent = ''; s = document.createElement('span'); s.className = 'mq'; box.appendChild(s); }
  if (s.textContent !== text) s.textContent = text; fitRoll(box); }
function fitRoll(box) { const s = box.firstElementChild; if (!s || !box.clientWidth) return; const was = box.classList.contains('roll'); box.classList.remove('roll');
  const d = Math.ceil(s.scrollWidth - box.clientWidth); if (d > 2) { box.style.setProperty('--d', -(d + 16) + 'px'); box.style.setProperty('--t', Math.min(14, 2.5 + d / 40).toFixed(1) + 's'); box.classList.add('roll'); if (!was) { s.style.animation = 'none'; void s.offsetWidth; s.style.animation = ''; } } }
addEventListener('resize', () => document.querySelectorAll('.rbx').forEach(fitRoll));
if (window.ResizeObserver) new ResizeObserver(() => fitRoll($('moneyV'))).observe($('moneyV')); // the top bar starts hidden: fit it once it shows
function hud() { roll($('moneyV'), fmt(save.money)); $('money').classList.toggle('debt', save.money < 0); refreshBet(); stressHud(); }
function showDelta(n) { const el = $('delta'); el.textContent = (n >= 0 ? '+' : '−') + fmt(Math.abs(n)).replace('−', ''); el.style.color = n >= 0 ? 'var(--green)' : '#ff7a7a';
  el.style.transition = 'none'; el.style.opacity = 1; el.style.transform = 'translateX(-50%)'; requestAnimationFrame(() => { el.style.transition = 'opacity 1.4s ease-in, transform 1.4s'; el.style.opacity = 0; el.style.transform = 'translate(-50%,-30px)'; });
  const m = $('money'); m.classList.remove('up', 'down'); void m.offsetWidth; m.classList.add(n >= 0 ? 'up' : 'down'); }
const CHIPS = [[100, '#ffffff', '#555'], [500, '#7b3fbf'], [1000, '#1f6fd1'], [5000, '#b4232f'], [10000, '#11804a'], [25000, '#1d1d22']];
function bet() { return save.bet; }
function refreshBet() { const v = $('betV'); if (!v) return; v.innerHTML = fmt(save.bet) + (save.bet > save.money ? '<small>on the house’s credit</small>' : '');
  document.querySelectorAll('.chip').forEach(c => c.classList.toggle('sel', +c.dataset.v === save.bet)); }
function buildBets(o = {}) { const el = $('gpBets'); el.innerHTML = ''; if (o.none) { el.hidden = true; return; } el.hidden = false;
  const lab = document.createElement('span'); lab.className = 'lbl'; lab.textContent = o.label || 'Bet'; el.appendChild(lab);
  for (const [v, bg, fg] of CHIPS) { const b = document.createElement('button'); b.className = 'chip'; b.dataset.v = v; b.textContent = fmtK(v); b.style.background = bg; if (fg) { b.style.color = fg; b.style.textShadow = 'none'; }
    b.onclick = () => { if (busy || roundOpen) return; save.bet = v; Sound.play('chip'); refreshBet(); store(); }; el.appendChild(b); }
  const mk = (t, f) => { const b = document.createElement('button'); b.className = 'gbtn small'; b.textContent = t; b.onclick = () => { if (busy || roundOpen) return; f(); save.bet = Math.max(100, Math.round(save.bet / 100) * 100); Sound.play('chip'); refreshBet(); store(); }; el.appendChild(b); };
  mk('½', () => save.bet = save.bet / 2); mk('2×', () => save.bet = Math.min(save.bet * 2, Math.max(100, save.money + CREDIT))); mk('All in', () => save.bet = Math.max(100, save.money));
  const v = document.createElement('div'); v.className = 'betv'; v.id = 'betV'; el.appendChild(v); refreshBet(); }
function canAfford(n) { if (n > save.money + CREDIT) { msg(`The house won’t lend you that much. You can bet at most ${fmt(Math.max(0, save.money + CREDIT))}.`, 'bad'); Sound.play('lose'); return false; } return true; }
function stake(n) { if ((save.stress || 0) >= 100) { cigPrompt(true); return false; } if (n <= 0 || !canAfford(n)) return false; save.money -= n; save.rounds++; save.played[cur.id] = (save.played[cur.id] || 0) + 1; hud(); Sound.play('chip'); return true; }
function stakeMore(n) { if (!canAfford(n)) return false; save.money -= n; hud(); Sound.play('chip'); return true; }
function settle(ret, put, text) { ret = Math.round(ret); save.money = clamp(save.money + ret, -MAXM, MAXM); const net = ret - put;
  if (net > 0) { save.wins++; save.biggest = Math.max(save.biggest, net); Sound.play(net >= put * 5 ? 'big' : 'win'); msg((text ? text + ' ' : '') + 'You win ' + fmt(net) + '!', 'win'); }
  else if (net === 0) { Sound.play('push'); msg((text ? text + ' ' : '') + 'Your bet comes back.', 'info'); }
  else { Sound.play('lose'); msg((text ? text + ' ' : '') + 'You lose ' + fmt(-net) + '.', 'bad'); }
  if (net) showDelta(net); save.peak = Math.max(save.peak, save.money); roundOpen = false;
  addStress(net < 0 ? Math.min(25, 5 + 40 * -net / Math.max(1, save.money - net)) : net > 0 ? -4 : 1); hud(); store(); checkDebt(); }
function msg(t, kind = 'info') { const m = $('gpMsg'); m.textContent = t; m.className = 'gmsg ' + kind; }
function ctl() { const el = $('gpCtl'); el.innerHTML = ''; return el; }
function btn(parent, label, fn, cls = '') { const b = document.createElement('button'); b.className = 'gbtn ' + cls; b.innerHTML = label; b.onclick = async () => { if (busy || dead) return; Sound.play('click'); await fn(b); }; parent.appendChild(b); return b; }
function group(parent, opts, val, onChange) { const wrap = document.createElement('div'); wrap.className = 'ctl'; const bs = [];
  for (const [v, label, cls] of opts) { const b = btn(wrap, label, () => { if (roundOpen) return; set(v); onChange(v); }, cls || ''); b.dataset.v = v; bs.push(b); }
  function set(v) { bs.forEach(b => b.classList.toggle('on', b.dataset.v === String(v))); } set(val); parent.appendChild(wrap); return { set, el: wrap }; }
function el(tag, cls, html, parent) { const e = document.createElement(tag); if (cls) e.className = cls; if (html != null) e.innerHTML = html; if (parent) parent.appendChild(e); return e; }
async function run(fn) { if (busy) return; busy = true; document.querySelectorAll('#gp .gbtn, #gp .chip').forEach(b => b.disabled = true); try { await fn(); } finally { busy = false; document.querySelectorAll('#gp .gbtn, #gp .chip').forEach(b => b.disabled = false); if (cur && cur.sync) cur.sync(); } }
function feltTable(g, w = 3.4, d = 2.0, felt = '#0e5a37') {
  box(w + 0.36, 0.14, d + 0.36, '#3b1d10', 0, 0.86, 0, g, { roughness: 0.4 }); box(w, 0.04, d, felt, 0, 0.95, 0, g, { roughness: 0.95 });
  for (const s of [-1, 1]) { box(w + 0.36, 0.1, 0.18, '#1c0d07', 0, 0.98, s * (d / 2 + 0.09), g, { roughness: 0.45 }); box(0.18, 0.1, d + 0.36, '#1c0d07', s * (w / 2 + 0.09), 0.98, 0, g, { roughness: 0.45 }); }
  cyl(0.35, 0.6, 0.8, 18, '#2a160c', 0, 0.4, 0, g); return 0.97; }
function feltText(g, text, x, z, w = 1, h = 0.3, o = {}) { const p = plane(w, h, textTex(text, Object.assign({ w: 512, h: Math.round(512 * h / w), size: Math.min(54, Math.round(512 * h / w * 0.7)), color: 'rgba(255,240,200,.85)' }, o)), x, 0.976, z, g, false); p.rotation.x = -Math.PI / 2; p.material.transparent = true; p.material.depthWrite = false; p.receiveShadow = true; return p; }
function shoe(g, x = 1.3, z = -0.7) { box(0.6, 0.22, 0.8, '#2a1a10', x, 1.08, z, g); box(0.5, 0.05, 0.7, '#8e1424', x, 1.2, z, g); }
function cabinet(g, color, { w = 1.5, h = 2.4, d = 0.95, title = '', win = null, screen = null } = {}) {
  const front = d / 2;
  if (win) { const [ww, wh, wy] = win, back = 0.28; box(w, h, d - back, color, 0, h / 2, -back / 2, g, { roughness: 0.35, metalness: 0.35 });
    box(w, wy - wh / 2, back, color, 0, (wy - wh / 2) / 2, front - back / 2, g, { roughness: 0.35, metalness: 0.35 }); box(w, h - wy - wh / 2, back, color, 0, (h + wy + wh / 2) / 2, front - back / 2, g, { roughness: 0.35, metalness: 0.35 });
    for (const s of [-1, 1]) box((w - ww) / 2, wh, back, color, s * (w + ww) / 4, wy, front - back / 2, g, { roughness: 0.35, metalness: 0.35 });
    for (const s of [-1, 1]) { box(ww + 0.12, 0.05, 0.03, GOLD(), 0, wy + s * (wh / 2 + 0.025), front + 0.01, g); box(0.05, wh + 0.12, 0.03, GOLD(), s * (ww / 2 + 0.025), wy, front + 0.01, g); }
    const glass = new THREE.Mesh(new THREE.PlaneGeometry(ww, wh), new THREE.MeshStandardMaterial({ color: 0xffffff, transparent: true, opacity: 0.08, roughness: 0.05, metalness: 0.5 })); glass.position.set(0, wy, front + 0.002); g.add(glass); }
  else box(w, h, d, color, 0, h / 2, 0, g, { roughness: 0.35, metalness: 0.35 });
  box(w + 0.1, 0.12, d + 0.1, GOLD(), 0, 0.06, 0, g); box(w + 0.06, 0.06, d + 0.06, GOLD(), 0, h + 0.03, 0, g);
  const top = box(w, 0.42, d * 0.85, '#111', 0, h + 0.27, 0, g); top.material = new THREE.MeshStandardMaterial({ color: 0x220a0a, emissive: new THREE.Color(color).convertSRGBToLinear(), emissiveIntensity: 0.9 });
  if (title) plane(w * 0.96, 0.4, textTex(title, { w: 512, h: 136, size: 70, color: '#ffe9a8', glow: '#ffb02e' }), 0, h + 0.27, d * 0.425 + 0.006, g);
  box(w, 0.07, 0.42, '#1b1b20', 0, 1.0, front + 0.18, g); for (let i = 0; i < 4; i++) box(0.16, 0.04, 0.12, ['#e33', '#fc3', '#3c6', '#39f'][i], -0.42 + i * 0.28, 1.05, front + 0.2, g, { emissive: ['#e33', '#fc3', '#3c6', '#39f'][i] });
  if (screen) { const [sw, sh, sy] = screen; box(sw + 0.1, sh + 0.1, 0.04, '#0b0b0e', 0, sy, front + 0.01, g); }
  return front + 0.035; }
function screenTex(w, h) { return canvasTex(w, h, (g) => { g.fillStyle = '#000'; g.fillRect(0, 0, w, h); }); }
function drawScreen(tex, fn) { const { g, c } = tex.userData; g.save(); fn(g, c.width, c.height); g.restore(); tex.needsUpdate = true; }
const SYMS = [{ e: '🍒', w: 30 }, { e: '🍋', w: 25 }, { e: '🔔', w: 18 }, { e: 'BAR', w: 14 }, { e: '7', w: 8 }, { e: '💎', w: 5 }];
const STRIP = [0, 1, 2, 3, 0, 4, 1, 5, 2, 0, 3, 1];
const SYM_MAT = SYMS.map(s => new THREE.MeshBasicMaterial({ toneMapped: false, map: canvasTex(128, 128, (g, w) => { const gr = g.createLinearGradient(0, 0, 0, w); gr.addColorStop(0, '#ddd6c6'); gr.addColorStop(0.5, '#fffdf6'); gr.addColorStop(1, '#ddd6c6'); g.fillStyle = gr; g.fillRect(0, 0, w, w);
  g.textAlign = 'center'; g.textBaseline = 'middle';
  if (s.e === 'BAR') { g.fillStyle = '#14141a'; rr(g, 14, 40, 100, 48, 8); g.fill(); g.fillStyle = '#fff'; g.font = "400 34px 'Russo One', Impact"; g.fillText('BAR', 64, 66); }
  else if (s.e === '7') { g.fillStyle = '#c0182b'; g.font = "400 96px 'Russo One', Impact"; g.strokeStyle = '#ffd34d'; g.lineWidth = 5; g.strokeText('7', 64, 68); g.fillText('7', 64, 68); }
  else { g.font = '78px serif'; g.fillText(s.e, 64, 70); } }) }));
function makeReel(parent, x, y, z) { const g = new THREE.Group(); g.position.set(x, y, z); parent.add(g); const R = 0.45, n = STRIP.length, fh = 2 * R * Math.tan(Math.PI / n) + 0.004;
  STRIP.forEach((si, i) => { const a = i * 2 * Math.PI / n, p = new THREE.Mesh(new THREE.PlaneGeometry(0.34, fh), SYM_MAT[si]); p.position.set(0, Math.sin(a) * R, Math.cos(a) * R); p.rotation.x = -a; g.add(p); });
  g.rotation.x = randi(0, n - 1) * 2 * Math.PI / n; return g; }
async function spinReels(reels, syms) { const n = STRIP.length, step = 2 * Math.PI / n;
  await Promise.all(reels.map((r, i) => { const opts = STRIP.map((s, j) => s === syms[i] ? j : -1).filter(j => j >= 0), j = pick(opts), phi0 = r.rotation.x;
    let target = j * step; while (target < phi0 + Math.PI * 6 + i * Math.PI * 2) target += Math.PI * 2; let lastI = Math.floor(phi0 / step);
    return tween(1.3 + i * 0.45, k => { r.rotation.x = lerp(phi0, target, easeOut(k)); const ii = Math.floor(r.rotation.x / step); if (ii !== lastI) { lastI = ii; if (i === reels.length - 1 || k < 0.9) Sound.play('tick'); } }).then(() => Sound.play('chip')); })); }

defGame({ id: 'slots', name: 'Lucky 7s', icon: '🎰', type: 'machine', blurb: 'Classic 3-reel slots',
  rules: 'Three of a kind on the line pays: 💎 250× · 7 100× · BAR 30× · 🔔 24× · 🍋 10× · 🍒 5×. Two cherries anywhere pay 2×.',
  build(g) { cabinet(g, '#9c1426', { title: 'LUCKY 7s', win: [1.16, 0.6, 1.6] }); this.reels = [-0.38, 0, 0.38].map(x => makeReel(g, x, 1.6, 0.475 - 0.52));
    box(0.04, 0.5, 0.04, '#bbb', 0.82, 1.6, 0.1, g, { metalness: 0.9, roughness: 0.2 }); sph(0.08, '#d0283a', 0.82, 1.88, 0.1, g); },
  enter() { buildBets(); btn(ctl(), '🎰 SPIN', () => this.spin(), 'go'); msg('Pick your chip and spin.'); },
  pay(r) { if (r[0] === r[1] && r[1] === r[2]) return [[5, 10, 24, 30, 100, 250][r[0]], `Three ${SYMS[r[0]].e}!`]; if (r.filter(x => x === 0).length === 2) return [2, 'Two cherries.']; return [0, 'No match.']; },
  spin() { return run(async () => { const b = bet(); if (!stake(b)) return; const r = rigged(() => [0, 1, 2].map(() => SYMS.indexOf(weighted(SYMS))), r => this.pay(r)[0] > 1);
    await spinReels(this.reels, r); const [m, why] = this.pay(r); settle(b * m, b, why); }); } });

defGame({ id: 'slots5', name: 'Diamond Deluxe', icon: '💎', type: 'machine', blurb: '5-reel slots, big jackpots',
  rules: 'Matching symbols from the left on the middle line. 3 / 4 / 5 in a row pay: 💎 94× / 470× / 2,350× · 7 47× / 235× / 1,175× · BAR 19× / 95× / 475× · 🔔 9× / 45× / 225× · 🍋 6× / 30× / 150× · 🍒 3.5× / 17.5× / 87.5×.',
  build(g) { cabinet(g, '#1f4fa8', { w: 2.1, title: 'DIAMOND DELUXE', win: [1.86, 0.6, 1.6] }); this.reels = [-0.74, -0.37, 0, 0.37, 0.74].map(x => makeReel(g, x, 1.6, 0.475 - 0.52)); },
  enter() { buildBets(); btn(ctl(), '💎 SPIN', () => this.spin(), 'go'); msg('Line up 3, 4 or 5 from the left.'); },
  pay(r) { let n = 1; while (n < 5 && r[n] === r[0]) n++; const base = [3.5, 6, 9, 19, 47, 94][r[0]], m = n >= 5 ? base * 25 : n === 4 ? base * 5 : n === 3 ? base : 0; return [m, m ? `${n} × ${SYMS[r[0]].e} in a row!` : 'No line.']; },
  spin() { return run(async () => { const b = bet(); if (!stake(b)) return; const r = rigged(() => [0, 1, 2, 3, 4].map(() => SYMS.indexOf(weighted(SYMS))), r => this.pay(r)[0] > 1);
    await spinReels(this.reels, r); const [m, why] = this.pay(r); settle(b * m, b, why); }); } });
const WHEEL_ORDER = [0, 32, 15, 19, 4, 21, 2, 25, 17, 34, 6, 27, 13, 36, 11, 30, 8, 23, 10, 5, 24, 16, 33, 1, 20, 14, 31, 9, 22, 18, 29, 7, 28, 12, 35, 3, 26];
const REDS = new Set([1, 3, 5, 7, 9, 12, 14, 16, 18, 19, 21, 23, 25, 27, 30, 32, 34, 36]);
const rColor = n => n === 0 ? 'green' : REDS.has(n) ? 'red' : 'black';
defGame({ id: 'roulette', name: 'Roulette', icon: '🎡', type: 'table', blurb: 'European wheel, one zero',
  rules: 'Red, Black, Odd, Even, 1–18 and 19–36 pay 2×. Dozens pay 3×. A single number pays 36×. Zero beats every outside bet.',
  cam: [[0.2, 2.6, 2.2], [-0.4, 0.95, -0.2]],
  build(g) { feltTable(g, 3.6, 2.0); const W = new THREE.Group(); W.position.set(-0.85, 0.99, -0.05); g.add(W); this.W = W;
    cyl(0.86, 0.9, 0.16, 48, '#3a1b0c', 0, 0.08, 0, W, { roughness: 0.35 });
    const track = new THREE.Mesh(new THREE.RingGeometry(0.635, 0.82, 64), mat('#c9b48a', { roughness: 0.4 })); track.rotation.x = -Math.PI / 2; track.position.y = 0.181; track.receiveShadow = true; W.add(track);
    const spin = new THREE.Group(); spin.position.y = 0.16; W.add(spin); this.spinG = spin;
    const D = Math.PI * 2 / 37, S = 1024, K = S / 2 / 0.63;
    const tex = canvasTex(S, S, (c) => { c.translate(S / 2, S / 2); c.fillStyle = '#2a140a'; c.beginPath(); c.arc(0, 0, 0.63 * K, 0, 7); c.fill();
      WHEEL_ORDER.forEach((n, i) => { const a = i * D, ph = Math.PI / 2 - a, col = rColor(n), fill = col === 'green' ? '#0f8a43' : col === 'red' ? '#b4142a' : '#16161b';
        c.beginPath(); c.arc(0, 0, 0.62 * K, ph - D / 2, ph + D / 2); c.arc(0, 0, 0.40 * K, ph + D / 2, ph - D / 2, true); c.closePath(); c.fillStyle = fill; c.fill();
        c.save(); c.rotate(ph); c.translate(0.575 * K, 0); c.rotate(Math.PI / 2); c.fillStyle = '#fff'; c.font = "700 30px 'Barlow', Arial"; c.textAlign = 'center'; c.textBaseline = 'middle'; c.fillText(String(n), 0, 0); c.restore(); });
      c.strokeStyle = '#d9a830'; c.lineWidth = 4; for (const r of [0.40, 0.52, 0.62]) { c.beginPath(); c.arc(0, 0, r * K, 0, 7); c.stroke(); } });
    const disc = new THREE.Mesh(new THREE.CircleGeometry(0.63, 96), new THREE.MeshStandardMaterial({ map: tex, roughness: 0.45 })); disc.rotation.x = -Math.PI / 2; disc.position.y = 0.025; disc.receiveShadow = true; spin.add(disc); this.wheelTex = tex;
    const sepG = new THREE.BoxGeometry(0.008, 0.022, 0.12), sepM = GOLD(); for (let i = 0; i < 37; i++) { const b = (i + 0.5) * D, m = new THREE.Mesh(sepG, sepM); m.position.set(Math.sin(b) * 0.46, 0.036, Math.cos(b) * 0.46); m.rotation.y = b; spin.add(m); }
    cyl(0.3, 0.38, 0.06, 32, GOLD(), 0, 0.055, 0, spin); cyl(0.04, 0.06, 0.25, 12, GOLD(), 0, 0.15, 0, spin); for (let i = 0; i < 4; i++) { const a2 = box(0.36, 0.03, 0.03, GOLD(), 0, 0.24, 0, spin); a2.rotation.y = i * Math.PI / 4; }
    this.ball = sph(0.028, '#f6f6f6', 0, 0.22, 0.72, W, { roughness: 0.2 });
    feltText(g, 'ROULETTE', 0.9, 0.55, 1.4, 0.3);
    const lay = canvasTex(768, 256, (c, w, h) => { c.strokeStyle = 'rgba(255,240,200,.8)'; c.lineWidth = 3; c.font = "700 34px 'Barlow', Arial"; c.textAlign = 'center'; c.textBaseline = 'middle';
      c.fillStyle = '#0f8a43'; c.fillRect(4, 4, 56, 216); c.strokeRect(4, 4, 56, 216); c.fillStyle = '#fff'; c.fillText('0', 32, 112);
      for (let i = 1; i <= 36; i++) { const col = Math.ceil(i / 3) - 1, row = 2 - ((i - 1) % 3), x = 60 + col * 58, y = 4 + row * 72; c.fillStyle = REDS.has(i) ? '#b4142a' : '#141418'; c.fillRect(x, y, 58, 72); c.strokeRect(x, y, 58, 72); c.fillStyle = '#fff'; c.fillText(i, x + 29, y + 36); } });
    const lp = plane(1.85, 0.62, lay, 0.85, 0.976, -0.25, g, false); lp.material.depthWrite = false; lp.rotation.x = -Math.PI / 2; lp.material.transparent = true;
    this.hist = []; this.ballA = 0; this.ballR = 0.72; },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice || 'red';
    this.grp = group(c, [['red', 'Red', 'red'], ['black', 'Black', 'blk'], ['odd', 'Odd'], ['even', 'Even'], ['low', '1–18'], ['high', '19–36'], ['d1', '1st 12'], ['d2', '2nd 12'], ['d3', '3rd 12'], ['num', 'Number:']], this.choice, v => { this.choice = v; });
    this.numI = el('input', 'num', null, c); this.numI.type = 'number'; this.numI.min = 0; this.numI.max = 36; this.numI.value = this.num ?? 17; this.numI.oninput = () => { this.num = clamp(Math.round(+this.numI.value || 0), 0, 36); this.choice = 'num'; this.grp.set('num'); };
    btn(c, '🎡 SPIN', () => this.spin(), 'go'); msg(this.hist.length ? 'Last numbers: ' + this.hist.join(', ') : 'Choose a bet, then spin the wheel.'); },
  mult(win) { const c = this.choice, n = this.num ?? 17, col = rColor(win);
    const ok = { red: col === 'red', black: col === 'black', odd: win && win % 2, even: win && win % 2 === 0, low: win >= 1 && win <= 18, high: win >= 19, d1: win >= 1 && win <= 12, d2: win >= 13 && win <= 24, d3: win >= 25, num: win === n }[c];
    return !ok ? 0 : c === 'num' ? 36 : c[0] === 'd' ? 3 : 2; },
  spin() { return run(async () => { const b = bet(); if (!stake(b)) return; const win = rigged(() => randi(0, 36), w => this.mult(w) > 0); await this.animate(win);
    settle(b * this.mult(win), b, `${win} ${rColor(win)}.`); }); },
  async animate(win, dur = 6) { const wi = WHEEL_ORDER.indexOf(win), aw = wi / 37 * Math.PI * 2;
    const W0 = this.spinG.rotation.y, W1 = W0 + Math.PI * 2 * 3 + rand(0, Math.PI * 2), B0 = this.ballA; let B1 = W1 + aw; while (B1 > B0 - Math.PI * 12) B1 -= Math.PI * 2;
    Sound.play('roll'); let lastP = -1;
    await tween(dur, k => { const e = easeOut(k); this.spinG.rotation.y = lerp(W0, W1, e); const ba = lerp(B0, B1, 1 - Math.pow(1 - k, 2.2)); this.ballA = ba;
      const r = lerp(0.74, 0.46, ss(0.55, 0.85, k)), hop = k > 0.55 && k < 0.85 ? Math.abs(Math.sin(k * 60)) * 0.04 * (0.85 - k) * 4 : 0; this.ballR = r;
      this.ball.position.set(Math.sin(ba) * r, 0.21 + hop, Math.cos(ba) * r); const p = Math.floor(((ba - this.spinG.rotation.y) % (Math.PI * 2) + Math.PI * 4) / (Math.PI * 2 / 37)); if (k > 0.55 && p !== lastP) { lastP = p; Sound.play('tick'); } });
    this.ballA = this.spinG.rotation.y + aw; this.hist.unshift(win); this.hist.length = Math.min(this.hist.length, 10); },
  update(dt) { if (!busy && this.spinG) { this.spinG.rotation.y += dt * 0.15; this.ballA += dt * 0.15; if (this.ballR <= 0.47) this.ball.position.set(Math.sin(this.ballA) * this.ballR, 0.21, Math.cos(this.ballA) * this.ballR); } } });
function ss(a, b, x) { x = clamp((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
const bjVal = cards => { let t = 0, a = 0; for (const c of cards) { t += Math.min(10, c.r); if (c.r === 1) a++; } const soft = a && t + 10 <= 21; return { t: soft ? t + 10 : t, soft }; };
defGame({ id: 'blackjack', name: 'Blackjack', icon: '🃏', type: 'table', blurb: 'Beat the dealer to 21',
  rules: 'Get closer to 21 than the dealer without going over. Blackjack pays 3 to 2. Dealer stands on 17. Double down on your first two cards to double your bet for one more card.',
  build(g) { feltTable(g); shoe(g); feltText(g, 'BLACKJACK PAYS 3 TO 2 · DEALER STANDS ON 17', 0, 0.05, 2.6, 0.16); this.ms = []; this.deck = newDeck(6); },
  draw() { if (this.deck.length < 60) this.deck = newDeck(6); return this.deck.pop(); },
  enter() { buildBets(); const c = ctl(); this.bDeal = btn(c, '🃏 DEAL', () => this.deal(), 'go'); this.bHit = btn(c, 'Hit', () => this.hit()); this.bStand = btn(c, 'Stand', () => this.stand()); this.bDbl = btn(c, 'Double', () => this.double());
    this.sync(); msg(roundOpen ? 'Your move.' : 'Place your bet and deal.'); },
  sync() { const open = roundOpen && cur === this; this.bDeal.disabled = open; this.bHit.disabled = this.bStand.disabled = !open; this.bDbl.disabled = !open || this.p.length !== 2; },
  async put1(who, up = true, card) { const c = card || this.draw(), arr = who === 'p' ? this.p : this.d; arr.push(c); const i = arr.length - 1;
    const m = await deal(this.g, c, -0.5 + i * 0.36, who === 'p' ? 0.6 : -0.56, { up, rot: rand(-0.05, 0.05) }); this.ms.push(m); if (who === 'd') this.dm.push(m); return m; },
  status() { return `You ${bjVal(this.p).t} · Dealer ${this.hole ? bjVal([this.d[0]]).t : bjVal(this.d).t}`; },
  deal() { return run(async () => { await sweep(this.g, this.ms); const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; this.p = []; this.d = []; this.dm = []; this.hole = true;
    await this.put1('p'); await this.put1('d'); await this.put1('p'); await this.put1('d', false);
    const pv = bjVal(this.p).t, dv = bjVal(this.d).t;
    if (pv === 21 || dv === 21) { await this.reveal(); if (pv === 21 && dv === 21) return settle(this.put, this.put, 'Both have blackjack.'); if (pv === 21) return settle(this.put * 2.5, this.put, 'Blackjack!'); return settle(0, this.put, 'Dealer has blackjack.'); }
    msg(this.status() + '. Hit, stand or double?'); }); },
  async reveal() { if (!this.hole) return; this.hole = false; await flip(this.dm[1]); },
  hit() { return run(async () => { await this.put1('p'); const v = bjVal(this.p).t; if (v > 21) { await this.reveal(); return settle(0, this.put, `Bust with ${v}.`); } if (v === 21) return this.finish(); msg(this.status() + '.'); }); },
  stand() { return run(() => this.finish()); },
  double() { return run(async () => { if (!stakeMore(this.put)) return; this.put *= 2; await this.put1('p'); const v = bjVal(this.p).t; if (v > 21) { await this.reveal(); return settle(0, this.put, `Bust with ${v}.`); } await this.finish(); }); },
  async finish() { const pv = bjVal(this.p).t;
    if (this.hole) { const h = rigged(() => { const dk = shuffle([...this.deck]), h = [this.d[0], dk.pop()]; while (bjVal(h).t === 21) h[1] = dk.pop(); while (bjVal(h).t < 17) h.push(dk.pop()); return h; }, /* 1.1: no dealer blackjack after the peek */ h => { const d = bjVal(h).t; return d > 21 || pv > d; });
      this.d[1] = h[1]; const m = this.dm[1]; m.material[2].map = cardTex(h[1].r, h[1].s); m.material[2].needsUpdate = true; this.plan = h.slice(2); } else this.plan = [];
    await this.reveal(); while (bjVal(this.d).t < 17) { await wait(0.25); await this.put1('d', true, this.plan.shift()); } const p = bjVal(this.p).t, d = bjVal(this.d).t, s = `You ${p}, dealer ${d}.`;
    if (d > 21) settle(this.put * 2, this.put, `Dealer busts with ${d}.`); else if (p > d) settle(this.put * 2, this.put, s); else if (p === d) settle(this.put, this.put, s); else settle(0, this.put, s); } });
const bacV = c => c.r >= 10 ? 0 : c.r, bacT = h => h.reduce((s, c) => s + bacV(c), 0) % 10;
defGame({ id: 'baccarat', name: 'Baccarat', icon: '🎴', type: 'table', blurb: 'Player, Banker or Tie',
  rules: 'Bet on the hand that gets closest to 9. Player pays 2×, Banker 1.95×, Tie 10×. If it ties, Player and Banker bets come back. Cards draw by the standard rules.',
  build(g) { feltTable(g, 3.6, 2.0, '#123f6e'); shoe(g, 1.45); feltText(g, 'PLAYER', -0.75, 0.62, 0.9, 0.22); feltText(g, 'BANKER', 0.65, 0.62, 0.9, 0.22); feltText(g, 'TIE PAYS 9 TO 1', 0, -0.62, 1.2, 0.16); this.ms = []; },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice || 'player'; group(c, [['player', 'Player 2×'], ['banker', 'Banker 1.95×'], ['tie', 'Tie 10×']], this.choice, v => this.choice = v); btn(c, '🎴 DEAL', () => this.deal(), 'go'); msg('Pick a side and deal.'); },
  sim() { const dk = newDeck(1), P = [dk.pop()], Bk = [dk.pop()]; P.push(dk.pop()); Bk.push(dk.pop()); const seq = [['P', P[0]], ['B', Bk[0]], ['P', P[1]], ['B', Bk[1]]]; let p = bacT(P), bk = bacT(Bk);
    if (p < 8 && bk < 8) { let p3 = null; if (p <= 5) { P.push(dk.pop()); seq.push(['P', P[2]]); p3 = bacV(P[2]); }
      const draw = p3 === null ? bk <= 5 : bk <= 2 || (bk === 3 && p3 !== 8) || (bk === 4 && p3 >= 2 && p3 <= 7) || (bk === 5 && p3 >= 4 && p3 <= 7) || (bk === 6 && (p3 === 6 || p3 === 7));
      if (draw) { Bk.push(dk.pop()); seq.push(['B', Bk[2]]); } p = bacT(P); bk = bacT(Bk); }
    return { seq, p, bk, w: p > bk ? 'player' : bk > p ? 'banker' : 'tie' }; },
  deal() { return run(async () => { await sweep(this.g, this.ms); const b = bet(); if (!stake(b)) return; const o = rigged(() => this.sim(), o => o.w === this.choice), n = { P: 0, B: 0 };
    for (const [h, c] of o.seq) { const i = n[h]++; this.ms.push(await deal(this.g, c, (h === 'P' ? -1.1 : 0.3) + i * 0.36, 0.12, { from: [1.45, 1.1, -0.7], rot: i === 2 ? Math.PI / 2 : 0 })); }
    const c = this.choice, s = `Player ${o.p}, Banker ${o.bk}.`; if (o.w === 'tie' && c !== 'tie') return settle(b, b, s + ' Tie.'); settle(c === o.w ? b * { player: 2, banker: 1.95, tie: 10 }[c] : 0, b, s); }); } });
const POINTS = [4, 5, 6, 8, 9, 10];
defGame({ id: 'craps', name: 'Craps', icon: '🎲', type: 'table', blurb: 'Pass line dice', cam: [[0, 2.6, 2.3], [0, 0.95, -0.2]],
  rules: 'First roll: 7 or 11 wins 2×, 2, 3 or 12 loses. Anything else becomes the point, and you keep rolling: hit the point again to win 2×, roll a 7 first and you lose.',
  build(g) { feltTable(g, 3.8, 2.0); POINTS.forEach((n, i) => feltText(g, String(n), -1.25 + i * 0.5, -0.6, 0.42, 0.3, { size: 120, border: 'rgba(255,240,200,.7)' })); feltText(g, 'PASS LINE', 0, 0.68, 2.2, 0.22);
    this.dice = [makeDie(), makeDie()]; this.dice.forEach((d, i) => { d.position.set(-0.2 + i * 0.4, 1.13, 0.2); this.g.add(d); });
    this.puck = cyl(0.13, 0.13, 0.04, 20, '#141418', 1.55, 0.99, -0.6, g); const on = plane(0.2, 0.1, textTex('OFF', { w: 128, h: 64, size: 40 }), 0, 0.022, 0, this.puck); on.rotation.x = -Math.PI / 2; this.puckLab = on; this.point = null; },
  enter() { buildBets(); const c = ctl(); this.bRoll = btn(c, '🎲 ROLL', () => this.roll(), 'go'); this.sync(); msg(this.point ? `The point is ${this.point}. Roll it again before a 7.` : 'Bet on the pass line and roll.'); },
  sync() { },
  setPuck(n) { this.point = n; this.puckLab.material.map = textTex(n ? 'ON' : 'OFF', { w: 128, h: 64, size: 40, color: n ? '#141418' : '#fff' }); this.puck.material = mat(n ? '#f6f6f6' : '#141418');
    const x = n ? -1.25 + POINTS.indexOf(n) * 0.5 : 1.55, z = n ? -0.38 : -0.6, x0 = this.puck.position.x, z0 = this.puck.position.z; return tween(0.35, k => { this.puck.position.x = lerp(x0, x, k); this.puck.position.z = lerp(z0, z, k); }); },
  sim() { const seq = [], r = () => { const v = [randi(1, 6), randi(1, 6)]; seq.push(v); return v[0] + v[1]; }; let s = r(); if ([7, 11, 2, 3, 12].includes(s)) return { seq, win: s === 7 || s === 11 };
    const pt = s; for (;;) { s = r(); if (s === pt) return { seq, win: true }; if (s === 7) return { seq, win: false }; } },
  roll() { return run(async () => { if (!this.point) { const b = bet(); if (!stake(b)) return; this.put = b; roundOpen = true; this.plan = rigged(() => this.sim(), o => o.win).seq; }
    const v = this.plan.shift() || [randi(1, 6), randi(1, 6)], s = v[0] + v[1]; await rollDice(this.dice, v, [[-0.32 + rand(-0.15, 0.08), rand(-0.1, 0.3)], [0.32 + rand(-0.08, 0.15), rand(-0.1, 0.3)]]);
    if (!this.point) { if (s === 7 || s === 11) return settle(this.put * 2, this.put, `${s}, a natural!`); if (s === 2 || s === 3 || s === 12) return settle(0, this.put, `${s}, craps.`);
      await this.setPuck(s); msg(`${s} is the point. Roll it again before a 7.`); }
    else { if (s === this.point) { await this.setPuck(null); return settle(this.put * 2, this.put, `${s}, you hit the point!`); } if (s === 7) { await this.setPuck(null); return settle(0, this.put, 'Seven out.'); } msg(`Rolled ${s}. The point is still ${this.point}.`); } }); } });
defGame({ id: 'sicbo', name: 'Sic Bo', icon: '🎲', type: 'table', blurb: 'Three dice, big or small',
  rules: 'Three dice. Small (4–10), Big (11–17), Odd and Even pay 2×, but all lose on a triple. Any Triple pays 34×.',
  build(g) { feltTable(g, 3.2, 2.0, '#7a1424'); feltText(g, 'SMALL 4–10', -0.9, 0.6, 1.0, 0.2); feltText(g, 'BIG 11–17', 0.9, 0.6, 1.0, 0.2); feltText(g, 'ANY TRIPLE 33 TO 1', 0, -0.65, 1.4, 0.18);
    const dome = new THREE.Mesh(new THREE.SphereGeometry(0.62, 32, 16, 0, Math.PI * 2, 0, Math.PI / 2), new THREE.MeshStandardMaterial({ color: 0xffffff, transparent: true, opacity: 0.12, roughness: 0.05, metalness: 0.4 })); dome.position.set(0, 0.98, 0); g.add(dome);
    cyl(0.64, 0.66, 0.04, 32, GOLD(), 0, 0.99, 0, g); this.dice = [0, 1, 2].map(i => { const d = makeDie(0.24); d.position.set(-0.25 + i * 0.25, 1.12, 0); g.add(d); return d; }); },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice || 'small'; group(c, [['small', 'Small'], ['big', 'Big'], ['odd', 'Odd'], ['even', 'Even'], ['triple', 'Any triple 34×']], this.choice, v => this.choice = v); btn(c, '🎲 SHAKE', () => this.roll(), 'go'); msg('Pick a bet and shake the dice.'); },
  roll() { return run(async () => { const b = bet(); if (!stake(b)) return; const ok3 = v => { const s = v[0] + v[1] + v[2], tri = v[0] === v[1] && v[1] === v[2]; return { small: !tri && s <= 10, big: !tri && s >= 11, odd: !tri && s % 2 === 1, even: !tri && s % 2 === 0, triple: tri }[this.choice]; };
    const v = rigged(() => [randi(1, 6), randi(1, 6), randi(1, 6)], ok3), s = v[0] + v[1] + v[2], tri = v[0] === v[1] && v[1] === v[2];
    const g0 = this.g.position; await tween(0.6, k => { this.dice.forEach((d, i) => { d.position.y = 1.12 + Math.abs(Math.sin(k * 20 + i)) * 0.3; d.userData.inner.rotation.x += 0.4; d.userData.inner.rotation.z += 0.3; }); }); Sound.play('dice');
    await rollDice(this.dice, v, [[-0.3, -0.1], [0.05, 0.2], [0.3, -0.15]], { from: [0, 1.4, 0], dur: 0.7 });
    const ok = { small: !tri && s <= 10, big: !tri && s >= 11, odd: !tri && s % 2 === 1, even: !tri && s % 2 === 0, triple: tri }[this.choice];
    settle(ok ? b * (this.choice === 'triple' ? 34 : 2) : 0, b, `${v.join(' · ')} = ${s}${tri ? ', a triple' : ''}.`); }); } });
const SIX = [{ k: '1', n: 24, pay: 2.1, c: '#2f7dd1' }, { k: '2', n: 15, pay: 3.4, c: '#e8b020' }, { k: '5', n: 7, pay: 7.3, c: '#b4232f' }, { k: '10', n: 4, pay: 12.8, c: '#11804a' }, { k: '20', n: 2, pay: 25.6, c: '#7b3fbf' }, { k: '★', n: 1, pay: 51, c: '#f2f2f2', t: '#c0182b' }, { k: '☠', n: 1, pay: 51, c: '#111111' }]; // 1.1: rebalanced so every symbol pays back about the same
const SIX_SEGS = (() => { const a = []; SIX.forEach((s, si) => { for (let i = 0; i < s.n; i++) a.push({ si, f: (i + 0.37 * si) / s.n }); }); a.sort((x, y) => x.f - y.f); return a.map(x => x.si); })();
defGame({ id: 'bigsix', name: 'Big Six Wheel', icon: '🎡', type: 'wheel', blurb: 'Spin the giant money wheel',
  rules: 'Bet on a symbol, then spin. Where the pointer stops pays: $1 2.1× · $2 3.4× · $5 7.3× · $10 12.8× · $20 25.6× · ★ or ☠ 51×. The bigger the payout, the fewer spaces it has on the wheel.',
  build(g) { for (const s of [-1, 1]) box(0.16, 2.2, 0.16, '#2a160c', s * 0.5, 1.1, -0.25, g); box(1.4, 0.16, 0.8, '#2a160c', 0, 0.08, -0.25, g);
    const W = new THREE.Group(); W.position.set(0, 2.25, 0); g.add(W); this.W = W; const n = SIX_SEGS.length, s = Math.PI * 2 / n;
    const tex = canvasTex(1024, 1024, (c, w) => { const R = w / 2; c.translate(R, R); SIX_SEGS.forEach((si, i) => { c.beginPath(); c.moveTo(0, 0); c.arc(0, 0, R - 4, -(i + 1) * s, -i * s); c.closePath(); c.fillStyle = SIX[si].c; c.fill(); c.strokeStyle = '#f5d48a'; c.lineWidth = 3; c.stroke();
      c.save(); c.rotate(-(i + 0.5) * s); c.fillStyle = SIX[si].t || '#fff'; c.font = "400 34px 'Russo One', Impact"; c.textAlign = 'right'; c.textBaseline = 'middle'; c.fillText(SIX[si].k === '★' || SIX[si].k === '☠' ? SIX[si].k : '$' + SIX[si].k, R - 22, 0); c.restore(); });
      c.fillStyle = '#2a160c'; c.beginPath(); c.arc(0, 0, 150, 0, 7); c.fill(); c.fillStyle = '#f5c04a'; c.font = "400 64px 'Russo One', Impact"; c.textAlign = 'center'; c.textBaseline = 'middle'; c.fillText('BIG 6', 0, 4); });
    const disc = new THREE.Mesh(new THREE.CircleGeometry(1.6, 96), new THREE.MeshStandardMaterial({ map: tex, roughness: 0.45 })); disc.position.z = 0.06; W.add(disc);
    cyl(1.66, 1.66, 0.1, 96, GOLD(), 0, 0, 0, W).rotation.x = Math.PI / 2; for (let i = 0; i < n; i++) { const a = i * s, p = cyl(0.02, 0.02, 0.12, 6, GOLD(), Math.cos(a) * 1.58, Math.sin(a) * 1.58, 0.1, W); p.rotation.x = Math.PI / 2; }
    this.flap = new THREE.Group(); this.flap.position.set(0, 2.25 + 1.78, 0.14); g.add(this.flap); const f = box(0.08, 0.3, 0.03, '#b4232f', 0, -0.12, 0, this.flap); box(0.3, 0.12, 0.2, GOLD(), 0, 0.06, -0.05, this.flap); this.n = n; this.s = s; },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice ?? 0; group(c, SIX.map((x, i) => [i, (x.k === '★' || x.k === '☠' ? x.k : '$' + x.k) + ` · ${x.pay}×`]), this.choice, v => this.choice = +v); btn(c, '🎡 SPIN', () => this.spin(), 'go'); msg('Pick a symbol and spin the wheel.'); },
  spin() { return run(async () => { const b = bet(); if (!stake(b)) return; const s = this.s, i = rigged(() => randi(0, this.n - 1), i => SIX_SEGS[i] === this.choice), R0 = this.W.rotation.z, base = Math.PI / 2 - (i + 0.5 + rand(-0.35, 0.35)) * s;
    const R1 = base - Math.PI * 2 * Math.ceil((base - (R0 - Math.PI * 7)) / (Math.PI * 2)); let last = null;
    await tween(6.5, k => { this.W.rotation.z = lerp(R0, R1, easeOut(k)); const idx = Math.floor((((Math.PI / 2 - this.W.rotation.z) % (Math.PI * 2)) + Math.PI * 2) % (Math.PI * 2) / s);
      if (idx !== last) { last = idx; Sound.play('tick'); this.flap.rotation.z = 0.35; } this.flap.rotation.z *= 0.85; });
    const si = SIX_SEGS[i], hit = SIX[si]; settle(si === this.choice ? b * hit.pay : 0, b, `It landed on ${hit.k === '★' || hit.k === '☠' ? hit.k : '$' + hit.k}.`); }); } });
function smallTable(g, color = '#0e5a37') { cyl(0.75, 0.75, 0.06, 40, '#3b1d10', 0, 0.92, 0, g); cyl(0.68, 0.68, 0.02, 40, color, 0, 0.955, 0, g, { roughness: 0.95 }); cyl(0.08, 0.1, 0.9, 12, GOLD(), 0, 0.45, 0, g); cyl(0.4, 0.45, 0.05, 24, GOLD(), 0, 0.03, 0, g); }
const coinFace = (txt, bg) => new THREE.MeshStandardMaterial({ metalness: 0.7, roughness: 0.3, map: canvasTex(256, 256, (g, w) => { g.fillStyle = bg; g.beginPath(); g.arc(128, 128, 128, 0, 7); g.fill(); g.strokeStyle = 'rgba(80,50,0,.6)'; g.lineWidth = 10; g.beginPath(); g.arc(128, 128, 110, 0, 7); g.stroke();
  g.fillStyle = 'rgba(70,40,0,.85)'; g.font = "400 110px 'Russo One', Impact"; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(txt, 128, 136); }) });
defGame({ id: 'coin', name: 'Coin Flip', icon: '🪙', type: 'small', blurb: 'Heads or tails, double or nothing',
  rules: 'Call heads or tails. Get it right and it pays 1.96×.',
  build(g) { smallTable(g); this.coin = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.28, 0.04, 48), [mat('#d9a830', { metalness: 0.9, roughness: 0.3 }), coinFace('H', '#f0c654'), coinFace('T', '#d8d8d8')]);
    this.coin.position.set(0, 0.99, 0); this.coin.castShadow = true; g.add(this.coin); },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice || 'H'; group(c, [['H', 'Heads'], ['T', 'Tails']], this.choice, v => this.choice = v); btn(c, '🪙 FLIP', () => this.flip(), 'go'); msg('Call it.'); },
  flip() { return run(async () => { const b = bet(); if (!stake(b)) return; const r = rigged(() => Math.random() < 0.5 ? 'H' : 'T', r => r === this.choice), want = r === 'H' ? 0 : Math.PI, r0 = this.coin.rotation.x;
    const r1 = r0 + Math.PI * 12 + (((want - r0) % (Math.PI * 2)) + Math.PI * 2) % (Math.PI * 2); Sound.play('coin');
    await tween(1.6, k => { this.coin.rotation.x = lerp(r0, r1, easeOut(k)); this.coin.position.y = 0.99 + Math.sin(k * Math.PI) * 1.1; }); Sound.play('chip');
    settle(r === this.choice ? b * 1.96 : 0, b, r === 'H' ? 'Heads.' : 'Tails.'); }); } });
const PLINKO = [18, 10, 3, 1.5, 1.2, 0.7, 0.3, 0.7, 1.2, 1.5, 3, 10, 18];
defGame({ id: 'plinko', name: 'Plinko', icon: '🔻', type: 'machine', blurb: 'Drop the ball, hope for the edges', cam: [[0, 1.9, 3.1], [0, 1.85, 0]],
  rules: 'The ball bounces down 12 rows of pegs into a slot. Slots pay from the middle out: 0.3× · 0.7× · 1.2× · 1.5× · 3× · 10× · 18×.',
  build(g) { const sx = 0.16, sy = 0.165, top = 3.05; this.sx = sx; this.sy = sy; this.top = top;
    box(2.5, 2.9, 0.12, '#14204a', 0, 1.95, -0.06, g, { roughness: 0.5 }); box(2.6, 0.12, 0.3, GOLD(), 0, 3.42, 0, g); for (const s of [-1, 1]) box(0.1, 3.4, 0.3, GOLD(), s * 1.3, 1.7, 0, g);
    const peg = new THREE.CylinderGeometry(0.018, 0.018, 0.12, 8); peg.rotateX(Math.PI / 2); const pm = mat('#e8e8f0', { metalness: 0.8, roughness: 0.25 });
    for (let r = 0; r < 12; r++) for (let j = 0; j <= r + 2; j++) { const p = new THREE.Mesh(peg, pm); p.position.set((j - (r + 2) / 2) * sx, top - r * sy, 0.06); g.add(p); }
    PLINKO.forEach((m, k) => { const x = (k - 6) * sx, hue = m >= 10 ? '#d0283a' : m >= 3 ? '#e8902a' : m >= 1 ? '#e8c02a' : '#3a6fd1';
      box(sx - 0.02, 0.18, 0.08, hue, x, top - 12 * sy - 0.04, 0.05, g, { emissive: hue, emissiveIntensity: 0.25 }); const l = plane(sx - 0.01, 0.11, textTex(m + '×', { w: 128, h: 88, size: m >= 10 ? 52 : 46, font: "400 52px 'Russo One', Impact", color: '#fff', glow: '#000' }), x, top - 12 * sy - 0.04, 0.1, g); });
    for (let k = 0; k <= 13; k++) box(0.012, 0.22, 0.1, '#e8e8f0', (k - 6.5) * sx, top - 12 * sy - 0.02, 0.05, g);
    plane(1.6, 0.36, textTex('PLINKO', { w: 512, h: 116, size: 84, color: '#ffe9a8', glow: '#ffb02e' }), 0, 3.2, 0.01, g);
    this.ball = sph(0.05, '#ff3b5c', 0, top + 0.18, 0.08, g, { emissive: '#ff1e48', emissiveIntensity: 0.3, roughness: 0.25 }); box(2.4, 0.14, 0.6, '#2a160c', 0, 0.07, 0, g); },
  enter() { buildBets(); btn(ctl(), '🔻 DROP BALL', () => this.drop(), 'go'); msg('Drop a ball. The edges pay big.'); },
  drop() { return run(async () => { const b = bet(); if (!stake(b)) return; const { sx, sy, top } = this, path = rigged(() => [...Array(12)].map(() => Math.random() < 0.5), p => PLINKO[p.filter(Boolean).length] > 1); let R = 0, x0 = 0, y0 = top + 0.18; this.ball.position.set(0, y0, 0.08);
    for (let r = 0; r <= 12; r++) { const x1 = (R - r / 2) * sx, y1 = r < 12 ? top - r * sy + 0.06 : top - 12 * sy + 0.02, xa = x0, ya = y0;
      await tween(r === 0 ? 0.18 : 0.13, k => { this.ball.position.x = lerp(xa, x1, k); this.ball.position.y = lerp(ya, y1, k) + Math.sin(k * Math.PI) * 0.06; }); if (r < 12) { Sound.play('tick'); if (path[r]) R++; } x0 = x1; y0 = y1; }
    const m = PLINKO[R]; await wait(0.15); this.ball.position.set(0, top + 0.18, 0.08); settle(b * m, b, `${m}× slot.`); }); } });
defGame({ id: 'hilo', name: 'High-Low', icon: '⬆️', type: 'table', blurb: 'Guess the next card, cash out any time',
  rules: 'Guess if the next card is higher or lower (Ace is low, ties lose). Every right guess multiplies your winnings by the odds. Cash out whenever you like, or lose it all on a wrong guess.',
  build(g) { feltTable(g, 3.2, 1.9, '#3a2470'); shoe(g, 1.2, -0.65); feltText(g, 'HIGHER OR LOWER', 0, 0.6, 1.4, 0.2); this.ms = []; },
  enter() { buildBets(); const c = ctl(); this.bDeal = btn(c, '🃏 DEAL', () => this.deal(), 'go'); this.bHi = btn(c, '⬆ Higher', () => this.guess(1)); this.bLo = btn(c, '⬇ Lower', () => this.guess(-1)); this.bCash = btn(c, '💰 Cash out', () => this.cash(), 'grn'); this.sync(); msg(roundOpen ? this.status() : 'Deal a card to start.'); },
  odds(d) { const r = this.card.r, n = d > 0 ? 13 - r : r - 1; return n ? Math.round(0.985 * 13 / n * 100) / 100 : 0; }, // 1.1: was 0.96
  sync() { const open = roundOpen && cur === this; this.bDeal.disabled = open; this.bCash.disabled = !open || this.steps === 0; this.bHi.disabled = !open || !this.odds(1); this.bLo.disabled = !open || !this.odds(-1);
    if (open) { this.bHi.innerHTML = `⬆ Higher ${this.odds(1) ? this.odds(1).toFixed(2) + '×' : ''}`; this.bLo.innerHTML = `⬇ Lower ${this.odds(-1) ? this.odds(-1).toFixed(2) + '×' : ''}`; } else { this.bHi.innerHTML = '⬆ Higher'; this.bLo.innerHTML = '⬇ Lower'; } },
  status() { return `Card: ${RANKS[this.card.r]}${SUITS[this.card.s]}. Winnings ${fmt(this.pot)}${this.steps ? '' : ' (make a guess first)'}.`; },
  async place(c) { const i = this.ms.length; if (i >= 6) { const m = this.ms.shift(); this.g.remove(m); this.ms.forEach(o => o.position.x -= 0.4); }
    this.ms.push(await deal(this.g, c, -1.0 + Math.min(i, 5) * 0.4, 0.05, { from: [1.2, 1.1, -0.65] })); },
  deal() { return run(async () => { await sweep(this.g, this.ms); const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; this.pot = b; this.steps = 0; this.card = { r: randi(1, 13), s: randi(0, 3) }; await this.place(this.card); msg(this.status()); }); },
  guess(d) { return run(async () => { const o = this.odds(d), cr = this.card.r, good = riggedStep((d > 0 ? 13 - cr : cr - 1) / 13); let nc; for (let i = 0; i < 200; i++) { nc = { r: randi(1, 13), s: randi(0, 3) }; if ((d > 0 ? nc.r > cr : nc.r < cr) === good) break; } await this.place(nc); const ok = d > 0 ? nc.r > this.card.r : nc.r < this.card.r; this.card = nc;
    if (!ok) return settle(0, this.put, `${RANKS[nc.r]}${SUITS[nc.s]}. Wrong guess.`); this.pot = Math.round(this.pot * o); this.steps++; Sound.play('ding'); msg('Right! ' + this.status(), 'win'); }); },
  cash() { return run(async () => settle(this.pot, this.put, `Cashed out after ${this.steps} right guess${this.steps === 1 ? '' : 'es'}.`)); } });
const VP = [['RF', 'Royal flush', 250], ['SF', 'Straight flush', 50], ['4K', 'Four of a kind', 25], ['FH', 'Full house', 9], ['FL', 'Flush', 6], ['ST', 'Straight', 4], ['3K', 'Three of a kind', 3], ['2P', 'Two pair', 2], ['JJ', 'Jacks or better', 1]];
function pokerRank(h) { const rs = h.map(c => c.r).sort((a, b) => a - b), cnt = {}; rs.forEach(r => cnt[r] = (cnt[r] || 0) + 1); const cv = Object.values(cnt).sort((a, b) => b - a), flush = h.every(c => c.s === h[0].s);
  let st = false, royal = false; if (new Set(rs).size === 5) { if (rs[4] - rs[0] === 4) st = true; if (rs.join() === '1,10,11,12,13') { st = true; royal = true; } }
  if (st && flush) return royal ? 'RF' : 'SF'; if (cv[0] === 4) return '4K'; if (cv[0] === 3 && cv[1] === 2) return 'FH'; if (flush) return 'FL'; if (st) return 'ST'; if (cv[0] === 3) return '3K'; if (cv[0] === 2 && cv[1] === 2) return '2P';
  if (cv[0] === 2) { const pr = +Object.keys(cnt).find(k => cnt[k] === 2); if (pr >= 11 || pr === 1) return 'JJ'; } return null; }
defGame({ id: 'poker', name: 'Video Poker', icon: '♠️', type: 'machine', blurb: 'Jacks or Better', cam: [[0, 1.8, 2.9], [0, 1.55, 0]],
  rules: 'Deal 5 cards, hold the ones you want, draw the rest. Pays: Royal flush 250× · Straight flush 50× · Four of a kind 25× · Full house 9× · Flush 6× · Straight 4× · Three of a kind 3× · Two pair 2× · Jacks or better 1×.',
  build(g) { const f = cabinet(g, '#123f6e', { w: 1.9, title: 'VIDEO POKER', screen: [1.7, 1.0, 1.6] });
    this.scr = screenTex(1024, 600); plane(1.7, 1.0, this.scr, 0, 1.6, f, g); this.cards = []; this.held = [false, false, false, false, false]; this.front = f;
    for (let i = 0; i < 5; i++) { const m = makeCard({ r: 1, s: 0 }); m.position.set(-0.64 + i * 0.32, 1.45, f + 0.03); m.rotation.set(-Math.PI / 2, 0, 0); m.scale.set(0.58, 1, 0.58); g.add(m); this.cards.push(m); }
    this.drawPay(); },
  drawPay(hit) { drawScreen(this.scr, (c, w, h) => { const gr = c.createLinearGradient(0, 0, 0, h); gr.addColorStop(0, '#0a1f6e'); gr.addColorStop(1, '#030a2a'); c.fillStyle = gr; c.fillRect(0, 0, w, h);
    c.font = "700 30px 'Barlow', Arial"; c.textBaseline = 'middle'; VP.forEach(([k, n, p], i) => { const x = i < 5 ? 40 : 540, y = 40 + (i % 5) * 42; c.fillStyle = hit === k ? '#ffe08a' : '#f5c04a'; if (hit === k) { c.fillStyle = 'rgba(255,224,138,.25)'; c.fillRect(x - 10, y - 18, 460, 36); c.fillStyle = '#ffe08a'; }
      c.textAlign = 'left'; c.fillText(n.toUpperCase(), x, y); c.textAlign = 'right'; c.fillText(p + '×', x + 440, y); }); }); },
  enter() { buildBets(); const c = ctl(); this.bDeal = btn(c, '🃏 DEAL', () => this.deal(), 'go'); this.holdB = [0, 1, 2, 3, 4].map(i => btn(c, 'Hold ' + (i + 1), () => { if (!roundOpen) return; this.held[i] = !this.held[i]; this.showHeld(); }));
    this.bDraw = btn(c, 'DRAW', () => this.draw(), 'go'); this.sync(); msg(roundOpen ? 'Pick the cards to hold, then draw.' : 'Deal a hand.'); },
  showHeld() { this.holdB.forEach((b, i) => { b.classList.toggle('on', this.held[i]); b.innerHTML = this.held[i] ? 'HELD' : 'Hold ' + (i + 1); this.cards[i].position.y = 1.45 + (this.held[i] ? 0.05 : 0); }); },
  sync() { const open = roundOpen && cur === this; this.bDeal.disabled = open; this.bDraw.disabled = !open; this.holdB.forEach(b => b.disabled = !open); },
  async showCard(i, c) { const m = this.cards[i]; await tween(0.12, k => m.rotation.x = -Math.PI / 2 + k * Math.PI / 2); m.material[2].map = cardTex(c.r, c.s); m.material[2].needsUpdate = true; Sound.play('card'); await tween(0.12, k => m.rotation.x = k * Math.PI / 2); },
  async hideCard(i) { const m = this.cards[i]; await tween(0.1, k => m.rotation.x = Math.PI / 2 - k * Math.PI); m.rotation.x = -Math.PI / 2; },
  deal() { return run(async () => { const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; this.deck = newDeck(1); this.held = [false, false, false, false, false]; this.showHeld(); this.drawPay();
    await Promise.all(this.cards.map((m, i) => this.hideCard(i))); this.hand = []; for (let i = 0; i < 5; i++) { this.hand.push(this.deck.pop()); await this.showCard(i, this.hand[i]); }
    const r = pokerRank(this.hand); this.drawPay(r); msg(r ? `You have ${VP.find(x => x[0] === r)[1].toLowerCase()}. Hold and draw.` : 'Pick the cards to hold, then draw.'); }); },
  draw() { return run(async () => { const pays = h => { const r = VP.find(x => x[0] === pokerRank(h)); return r ? r[2] : 0; };
    const fin = rigged(() => { const dk = shuffle([...this.deck]); return this.hand.map((c, i) => this.held[i] ? c : dk.pop()); }, h => pays(h) > 1);
    for (let i = 0; i < 5; i++) if (!this.held[i]) { await this.hideCard(i); this.hand[i] = fin[i]; await this.showCard(i, this.hand[i]); }
    const r = pokerRank(this.hand), row = VP.find(x => x[0] === r); this.drawPay(r); this.held = [false, false, false, false, false]; this.showHeld(); settle(row ? this.put * row[2] : 0, this.put, row ? row[1] + '!' : 'Nothing.'); }); } });
const C = (n, k) => { if (k < 0 || k > n) return 0; let r = 1; for (let i = 1; i <= k; i++) r = r * (n - k + i) / i; return r; };
const KENO_PAY = (() => { const t = {}; for (let k = 1; k <= 8; k++) { const minH = Math.max(1, Math.ceil(k / 2)), hs = []; for (let h = minH; h <= k; h++) hs.push(h); t[k] = {};
  for (const h of hs) { const p = C(k, h) * C(40 - k, 10 - h) / C(40, 10); let m = 0.95 / hs.length / p; m = Math.min(5000, m); t[k][h] = m >= 10 ? Math.round(m) : Math.round(m * 10) / 10; } } return t; })();
defGame({ id: 'keno', name: 'Keno', icon: '🔢', type: 'machine', blurb: 'Pick up to 8 numbers, 10 are drawn', cam: [[0.45, 1.9, 3.0], [0.45, 1.55, 0]],
  rules: 'Pick 1 to 8 numbers from 1–40. Ten balls are drawn. The more of your numbers come up, the bigger the payout (see the pay table under the grid).',
  build(g) { const f = cabinet(g, '#7b3fbf', { w: 1.7, title: 'KENO', screen: [1.5, 0.62, 1.38] }); this.scr = screenTex(768, 320); plane(1.5, 0.62, this.scr, 0, 1.38, f, g);
    const dome = new THREE.Mesh(new THREE.SphereGeometry(0.42, 28, 18), new THREE.MeshStandardMaterial({ color: 0xffffff, transparent: true, opacity: 0.15, roughness: 0.05, metalness: 0.3 })); dome.position.set(1.32, 1.62, 0.1); g.add(dome); cyl(0.3, 0.38, 1.12, 20, '#2a1a3a', 1.32, 0.56, 0.1, g); cyl(0.44, 0.44, 0.06, 24, GOLD(), 1.32, 1.15, 0.1, g);
    this.balls = []; for (let i = 0; i < 22; i++) { const b = sph(0.06, ['#f5c04a', '#e33', '#3c6', '#39f', '#fff'][i % 5], 1.32 + rand(-0.25, 0.25), 1.62 + rand(-0.25, 0.2), 0.1 + rand(-0.2, 0.2), g, { roughness: 0.3 }); b.userData.v = new THREE.Vector3(rand(-1, 1), rand(-1, 1), rand(-1, 1)); this.balls.push(b); }
    this.dome = dome; this.picks = new Set(); this.drawn = []; this.draw([]); },
  draw(list) { drawScreen(this.scr, (c, w, h) => { c.fillStyle = '#12082a'; c.fillRect(0, 0, w, h); c.fillStyle = '#f5c04a'; c.font = "400 34px 'Russo One', Impact"; c.textAlign = 'center'; c.fillText('KENO · DRAWN', w / 2, 40);
    list.forEach((n, i) => { const x = 70 + (i % 5) * 157, y = 120 + Math.floor(i / 5) * 110; c.fillStyle = this.picks.has(n) ? '#3ddc84' : '#ffffff'; c.beginPath(); c.arc(x, y, 44, 0, 7); c.fill(); c.fillStyle = '#12082a'; c.font = "700 44px 'Barlow', Arial"; c.textBaseline = 'middle'; c.fillText(n, x, y + 2); }); }); },
  enter() { buildBets(); const c = ctl(); const grid = el('div', 'grid', null, c); grid.style.gridTemplateColumns = 'repeat(10, 36px)'; this.cells = [];
    for (let n = 1; n <= 40; n++) { const b = el('button', 'cell', String(n), grid); b.onclick = () => { if (busy) return; if (this.picks.has(n)) this.picks.delete(n); else if (this.picks.size < 8) this.picks.add(n); this.paint(); Sound.play('click'); }; this.cells.push(b); }
    const side = el('div', 'ctl', null, c); btn(side, 'Quick pick', () => { this.picks = new Set(shuffle([...Array(40)].map((_, i) => i + 1)).slice(0, 6)); this.paint(); }); btn(side, 'Clear', () => { this.picks.clear(); this.paint(); }); btn(side, '🔢 PLAY', () => this.play(), 'go');
    this.pt = el('div', 'paytab', '', c); this.pt.style.width = '100%'; this.paint(); msg('Pick up to 8 numbers.'); },
  paint() { this.cells.forEach((b, i) => { const n = i + 1; b.className = 'cell' + (this.drawn.includes(n) ? (this.picks.has(n) ? ' hit' : ' miss') : this.picks.has(n) ? ' on' : ''); });
    const k = this.picks.size; this.pt.innerHTML = k ? `Pay table for ${k} pick${k > 1 ? 's' : ''}: ` + Object.entries(KENO_PAY[k]).map(([h, m]) => `<b>${h}</b> hit${h > 1 ? 's' : ''} ${m}×`).join(' · ') : 'Pick numbers to see the pay table.'; },
  play() { return run(async () => { const k = this.picks.size; if (!k) { msg('Pick at least one number first.', 'bad'); return; } const b = bet(); if (!stake(b)) return;
    this.drawn = []; this.paint(); this.draw([]); this.mixing = true; const pool = rigged(() => shuffle([...Array(40)].map((_, i) => i + 1)).slice(0, 10), pl => (KENO_PAY[k][pl.filter(n => this.picks.has(n)).length] || 0) > 1);
    for (const n of pool) { await wait(0.38); this.drawn.push(n); this.draw(this.drawn); this.paint(); Sound.play(this.picks.has(n) ? 'ding' : 'tick'); }
    this.mixing = false; const hits = pool.filter(n => this.picks.has(n)).length, m = KENO_PAY[k][hits] || 0; settle(b * m, b, `${hits} of your ${k} came up.`); }); },
  update(dt) { if (!this.balls) return; const sp = this.mixing ? 2.2 : 0.25, c = this.dome.position; for (const b of this.balls) { b.position.addScaledVector(b.userData.v, dt * sp); const d = b.position.clone().sub(c); if (d.length() > 0.34) { d.normalize(); b.userData.v.reflect(d).multiplyScalar(1); b.position.copy(c).addScaledVector(d, 0.34); } if (!this.mixing) b.userData.v.y -= dt * 2; } } });
const SCR_PRIZES = [{ m: 500, w: 2 }, { m: 50, w: 30 }, { m: 10, w: 150 }, { m: 5, w: 400 }, { m: 2, w: 1100 }, { m: 1, w: 1500 }, { m: 0, w: 6818 }];
defGame({ id: 'scratch', name: 'Scratch Cards', icon: '🎟️', type: 'small', blurb: 'Scratch 9 panels, match 3 to win', cam: [[0, 2.2, 1.9], [0, 1.0, 0]],
  rules: 'Each card costs your bet. Scratch the 9 panels: three matching amounts win that amount. Prizes go up to 500× your bet.',
  build(g) { box(1.6, 0.9, 0.9, '#3b1d10', 0, 0.45, 0, g); box(1.7, 0.06, 1.0, '#1c0d07', 0, 0.93, 0, g);
    const t = canvasTex(512, 340, (c, w, h) => { const gr = c.createLinearGradient(0, 0, w, h); gr.addColorStop(0, '#ffd34d'); gr.addColorStop(1, '#e8902a'); c.fillStyle = gr; c.fillRect(0, 0, w, h); c.fillStyle = '#8e1424'; c.font = "400 64px 'Russo One', Impact"; c.textAlign = 'center'; c.fillText('SCRATCH', w / 2, 80); c.fillText('& WIN', w / 2, 150);
      c.fillStyle = '#b8b8c0'; for (let i = 0; i < 9; i++) c.fillRect(60 + (i % 3) * 136, 180 + Math.floor(i / 3) * 50, 120, 40); });
    for (let i = 0; i < 6; i++) { const p = plane(0.5, 0.33, t, -0.45 + i * 0.18, 0.966 + i * 0.006, rand(-0.2, 0.2), g, false); p.rotation.set(-Math.PI / 2, 0, rand(-0.6, 0.6)); }
    const big = plane(0.9, 0.6, t, 0, 1.45, -0.35, g, false); big.rotation.x = -0.3; box(0.05, 0.5, 0.05, GOLD(), 0, 1.15, -0.4, g); },
  enter() { buildBets(); const c = ctl(); this.area = el('div', 'scratch', null, c); this.bBuy = btn(c, '🎟️ BUY A CARD', () => this.buy(), 'go'); this.bRev = btn(c, 'Reveal all', () => this.reveal()); this.sync(); this.render(); msg(roundOpen ? 'Scratch the panels.' : 'Buy a card for your bet amount.'); },
  sync() { const open = roundOpen && cur === this; this.bBuy.disabled = open; this.bRev.disabled = !open; },
  render() { this.area.innerHTML = ''; if (!this.vals) return; this.cv = this.vals.map((v, i) => { const cell = el('div', '', null, this.area); cell.style.cssText = 'position:relative;width:84px;height:60px;border-radius:8px;background:#fff6dc;color:#8e1424;display:grid;place-items:center;font-weight:900;font-size:17px';
    cell.textContent = fmt(v * this.put); const cv = document.createElement('canvas'); cv.width = 84; cv.height = 60; cv.style.cssText = 'position:absolute;inset:0'; cell.appendChild(cv); const g = cv.getContext('2d');
    if (!this.open[i]) { const gr = g.createLinearGradient(0, 0, 84, 60); gr.addColorStop(0, '#c9c9d2'); gr.addColorStop(0.5, '#f2f2f6'); gr.addColorStop(1, '#a9a9b4'); g.fillStyle = gr; g.fillRect(0, 0, 84, 60); g.fillStyle = '#777'; g.font = '900 13px Barlow'; g.textAlign = 'center'; g.fillText('SCRATCH', 42, 35); }
    let down = false; const scr = e => { if (!down || !roundOpen) return; const r = cv.getBoundingClientRect(); g.globalCompositeOperation = 'destination-out'; g.beginPath(); g.arc((e.clientX - r.left) * 84 / r.width, (e.clientY - r.top) * 60 / r.height, 11, 0, 7); g.fill();
      if (Math.random() < 0.3) Sound.play('card'); if (!this.open[i]) { const d = g.getImageData(0, 0, 84, 60).data; let c2 = 0; for (let j = 3; j < d.length; j += 16) if (d[j] < 50) c2++; if (c2 > d.length / 16 * 0.5) { this.open[i] = true; g.clearRect(0, 0, 84, 60); this.check(); } } };
    cv.addEventListener('pointerdown', e => { down = true; cv.setPointerCapture(e.pointerId); scr(e); }); cv.addEventListener('pointermove', scr); cv.addEventListener('pointerup', () => down = false); return cv; }); },
  buy() { return run(async () => { const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; const p = rigged(() => weighted(SCR_PRIZES).m, m => m > 1); const others = [1, 2, 3, 5, 10, 20, 50, 100, 500].filter(x => x !== p);
    const v = p ? [p, p, p] : []; const pool = shuffle(others.flatMap(x => [x, x])); while (v.length < 9) v.push(pool.pop()); this.vals = shuffle(v); this.prize = p; this.open = Array(9).fill(false); this.render(); msg('Scratch the panels (drag over them).'); }); },
  check() { if (this.open.every(x => x) && roundOpen) this.finish(); },
  reveal() { return run(async () => { this.open = Array(9).fill(true); this.render(); await wait(0.2); this.finish(); }); },
  finish() { if (!roundOpen) return; settle(this.put * this.prize, this.put, this.prize ? `Three × ${fmt(this.prize * this.put)}!` : 'No match.'); this.sync(); } });
defGame({ id: 'crash', name: 'Crash', icon: '🚀', type: 'machine', blurb: 'Cash out before the rocket blows', cam: [[0, 1.9, 3.0], [0, 1.9, 0]],
  rules: 'The rocket climbs and the multiplier rises. Cash out before it crashes to win your bet times the multiplier. Wait too long and you lose it all.',
  build(g) { const f = cabinet(g, '#0f6e5a', { w: 2.2, h: 2.6, title: 'CRASH', screen: [2.0, 1.2, 1.85] }); this.scr = screenTex(1024, 600); plane(2.0, 1.2, this.scr, 0, 1.85, f, g); this.front = f;
    const r = new THREE.Group(); this.rocket = r; r.position.set(0.85, 1.12, f + 0.35); g.add(r); cyl(0.07, 0.09, 0.4, 16, '#e8e8f0', 0, 0.2, 0, r, { metalness: 0.5, roughness: 0.3 }); const nose = mesh(new THREE.ConeGeometry(0.07, 0.16, 16), mat('#d0283a'), 0, 0.48, 0, r);
    for (let i = 0; i < 3; i++) { const fin = box(0.02, 0.12, 0.1, '#d0283a', Math.sin(i * 2.09) * 0.09, 0.05, Math.cos(i * 2.09) * 0.09, r); fin.rotation.y = i * 2.09; }
    this.flame = new THREE.Sprite(new THREE.SpriteMaterial({ map: glowTex(), color: 0xffa040, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending })); this.flame.scale.set(0.25, 0.4, 1); this.flame.position.y = -0.12; this.flame.visible = false; r.add(this.flame);
    cyl(0.16, 0.2, 0.06, 16, '#333', 0.85, 1.06, f + 0.35, g); this.m = 1; this.hist = []; this.paint(1, false); },
  paint(m, crashed) { drawScreen(this.scr, (c, w, h) => { c.fillStyle = '#04120e'; c.fillRect(0, 0, w, h); c.strokeStyle = 'rgba(61,220,132,.15)'; c.lineWidth = 2; for (let i = 0; i < 10; i++) { c.beginPath(); c.moveTo(0, i * 60); c.lineTo(w, i * 60); c.stroke(); c.beginPath(); c.moveTo(i * 110, 0); c.lineTo(i * 110, h); c.stroke(); }
    if (this.t) { c.strokeStyle = crashed ? '#ff4d5e' : '#3ddc84'; c.lineWidth = 8; c.beginPath(); const T = Math.max(this.t, 6); for (let i = 0; i <= 60; i++) { const tt = this.t * i / 60, mm = Math.exp(0.11 * tt), x = 60 + tt / T * (w - 140), y = h - 60 - Math.log(mm) / Math.log(Math.max(m, 2)) * (h - 160); if (i) c.lineTo(x, y); else c.moveTo(x, y); } c.stroke(); }
    c.fillStyle = crashed ? '#ff4d5e' : '#ffffff'; c.font = "400 130px 'Russo One', Impact"; c.textAlign = 'center'; c.textBaseline = 'middle'; c.fillText(m.toFixed(2) + '×', w / 2, h / 2 - 20); if (crashed) { c.font = "400 60px 'Russo One', Impact"; c.fillText('CRASHED', w / 2, h / 2 + 90); }
    c.font = "700 30px 'Barlow', Arial"; c.fillStyle = '#9fe8c2'; c.textAlign = 'left'; c.fillText('Last: ' + this.hist.map(x => x.toFixed(2) + '×').join('  '), 24, 34); }); },
  enter() { buildBets(); const c = ctl(); this.bGo = btn(c, '🚀 LAUNCH', () => this.launch(), 'go'); this.bOut = btn(c, '💰 CASH OUT', () => this.cashOut(), 'grn'); this.sync(); msg('Launch, then cash out before it crashes.'); },
  sync() { const f = !!this.flying; this.bGo.disabled = f || roundOpen; this.bOut.disabled = !f; },
  launch() { return run(async () => { const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; this.cp = Math.random() < 0.03 ? 1 : Math.max(1, Math.floor(100 * 0.97 / (1 - Math.random())) / 100); this.t = 0; this.m = 1; this.flying = true; this.flame.visible = true; }); },
  cashOut() { if (!this.flying) return; this.flying = false; this.flame.visible = false; const m = this.m; this.hist.unshift(this.cp); this.hist.length = Math.min(6, this.hist.length); settle(this.put * m, this.put, `Cashed out at ${m.toFixed(2)}× (it would have crashed at ${this.cp.toFixed(2)}×).`); this.land(); this.sync(); },
  land() { const r = this.rocket, y0 = r.position.y; tween(0.6, k => { r.position.y = lerp(y0, 1.12, k); r.rotation.z = 0; }); },
  update(dt) { if (!this.rocket) return; if (this.flying) { this.t += dt; this.m = Math.exp(0.11 * this.t); if (Math.random() < 0.3) Sound.play('rocket'); this.flame.scale.set(0.25 + Math.random() * 0.1, 0.4 + Math.random() * 0.2, 1);
      if (this.m >= this.cp) { this.m = this.cp; this.flying = false; this.flame.visible = false; Sound.play('boom'); this.paint(this.cp, true); this.hist.unshift(this.cp); this.hist.length = Math.min(6, this.hist.length); burstAt(this.rocket.getWorldPosition(new THREE.Vector3()), 0xff7a30);
        settle(0, this.put, `Crashed at ${this.cp.toFixed(2)}×.`); this.rocket.visible = false; setTimeout(() => { this.rocket.visible = true; this.rocket.position.y = 1.12; }, 900); this.sync(); return; }
      this.rocket.position.y = 1.12 + Math.min(1.5, Math.log(this.m) * 0.9); this.rocket.rotation.z = Math.sin(this.t * 20) * 0.03; this.paint(this.m, false); } } });
defGame({ id: 'mines', name: 'Mines', icon: '💣', type: 'table', blurb: 'Find gems, avoid the bombs', cam: [[0, 3.3, 2.2], [0, 0.95, 0]],
  rules: 'Choose how many bombs hide in the 25 tiles. Every gem you find raises the multiplier. Cash out any time. Hit a bomb and you lose your bet.',
  build(g) { feltTable(g, 2.4, 2.2, '#22303f'); this.tiles = []; for (let i = 0; i < 25; i++) { const x = -0.84 + (i % 5) * 0.42, z = -0.84 + Math.floor(i / 5) * 0.42, t = box(0.36, 0.08, 0.36, '#3a4a66', x, 1.01, z, g, { roughness: 0.4 }); t.userData.base = [x, z]; this.tiles.push(t); }
    this.mines = this.mines || 3; this.gems = []; },
  mult(n) { let m = 0.97; for (let i = 0; i < n; i++) m *= (25 - i) / (25 - this.mines - i); return n ? m : 1; },
  enter() { buildBets(); const c = ctl(); this.mg = group(c, [[3, '3 bombs'], [5, '5 bombs'], [10, '10 bombs']], this.mines, v => this.mines = +v); const grid = el('div', 'grid', null, c); grid.style.gridTemplateColumns = 'repeat(5, 44px)';
    this.cells = [...Array(25)].map((_, i) => { const b = el('button', 'cell', '', grid); b.style.height = '40px'; b.onclick = () => this.pickTile(i); return b; }); const side = el('div', 'ctl', null, c);
    this.bGo = btn(side, '💣 START', () => this.start(), 'go'); this.bCash = btn(side, '💰 Cash out', () => this.cash(), 'grn'); this.sync(); this.paint(); msg(roundOpen ? this.status() : 'Choose the bombs and start.'); },
  status() { return `${this.found} gem${this.found === 1 ? '' : 's'} · ${this.mult(this.found).toFixed(2)}× · next gem ${this.mult(this.found + 1).toFixed(2)}×`; },
  sync() { const open = roundOpen && cur === this; this.bGo.disabled = open; this.bCash.disabled = !open || !this.found; this.cells.forEach((b, i) => b.disabled = !open || (this.rev && this.rev[i])); },
  paint() { this.cells.forEach((b, i) => { const r = this.rev && this.rev[i]; b.textContent = r ? (this.bomb.has(i) ? '💣' : '💎') : ''; b.className = 'cell' + (r ? (this.bomb.has(i) ? ' miss' : ' hit') : ''); }); },
  async flipTile(i) { const t = this.tiles[i], bomb = this.bomb.has(i); Sound.play('card'); await tween(0.2, k => { t.position.y = 1.01 + Math.sin(k * Math.PI) * 0.2; t.rotation.x = k * Math.PI; });
    t.material = mat(bomb ? '#8e1424' : '#1f9a63', { roughness: 0.4 }); const gem = bomb ? sph(0.09, '#111', t.position.x, 1.1, t.position.z, this.g) : mesh(new THREE.OctahedronGeometry(0.1), mat('#5ef0ff', { metalness: 0.3, roughness: 0.1, emissive: '#1fa8c8', emissiveIntensity: 0.4 }), t.position.x, 1.14, t.position.z, this.g); this.gems.push(gem); },
  reset3d() { this.tiles.forEach(t => { t.material = mat('#3a4a66', { roughness: 0.4 }); t.rotation.x = 0; t.position.y = 1.01; }); this.gems.forEach(m => this.g.remove(m)); this.gems = []; },
  start() { return run(async () => { const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; this.found = 0; this.rev = Array(25).fill(false); this.bomb = new Set(shuffle([...Array(25)].map((_, i) => i)).slice(0, this.mines)); this.reset3d(); this.paint(); msg(this.status()); }); },
  pickTile(i) { if (!roundOpen || cur !== this || this.rev[i]) return; return run(async () => {
    const hidden = [...Array(25).keys()].filter(j => !this.rev[j]), safeLeft = hidden.filter(j => !this.bomb.has(j)).length, ok = riggedStep(safeLeft / hidden.length);
    if (!ok && !this.bomb.has(i)) { const j = [...this.bomb].find(j => !this.rev[j]); if (j != null) { this.bomb.delete(j); this.bomb.add(i); } }
    else if (ok && this.bomb.has(i)) { const j = hidden.find(j => j !== i && !this.bomb.has(j)); if (j != null) { this.bomb.delete(i); this.bomb.add(j); } }
    this.rev[i] = true; this.paint(); await this.flipTile(i);
    if (this.bomb.has(i)) { Sound.play('boom'); for (const j of this.bomb) if (!this.rev[j]) { this.rev[j] = true; this.flipTile(j); } this.paint(); return settle(0, this.put, 'Boom!'); }
    this.found++; Sound.play('ding'); if (this.found === 25 - this.mines) return settle(this.put * this.mult(this.found), this.put, 'You cleared the board!'); msg(this.status(), 'win'); }); },
  cash() { return run(async () => settle(this.put * this.mult(this.found), this.put, `Cashed out at ${this.mult(this.found).toFixed(2)}×.`)); } });
const HORSE_NAMES = ['Thunder', 'Lucky Lou', 'Red Rum', 'Dust Devil', 'Gold Rush', 'Midnight', 'Sir Bets', 'Long Shot', 'Pocket Aces', 'Broke Again', 'High Roller', 'Jackpot'];
const SILKS = ['#d0283a', '#1f6fd1', '#f5c04a', '#11804a', '#7b3fbf', '#f2f2f2'];
function horseModel(silk) { const g = new THREE.Group(), coat = pick(['#6b3e1f', '#3a2412', '#8a5a2e', '#2a2a2a', '#a8784a']); const legs = [];
  box(0.5, 0.18, 0.16, coat, 0, 0.36, 0, g); const neck = box(0.12, 0.22, 0.1, coat, 0.26, 0.48, 0, g); neck.rotation.z = -0.6; box(0.18, 0.08, 0.08, coat, 0.36, 0.56, 0, g); box(0.04, 0.04, 0.06, '#111', 0.42, 0.57, 0, g);
  box(0.12, 0.06, 0.05, '#1a1a1a', -0.28, 0.4, 0, g).rotation.z = 0.6; for (const [x, z] of [[0.18, 0.05], [0.18, -0.05], [-0.18, 0.05], [-0.18, -0.05]]) { const l = new THREE.Group(); l.position.set(x, 0.3, z); g.add(l); box(0.05, 0.28, 0.05, coat, 0, -0.14, 0, l); legs.push(l); }
  box(0.12, 0.16, 0.14, silk, 0.02, 0.54, 0, g); sph(0.05, '#e8c49a', 0.05, 0.66, 0, g); box(0.1, 0.04, 0.1, silk, 0.05, 0.7, 0, g); g.userData.legs = legs; return g; }
defGame({ id: 'horses', name: 'Horse Racing', icon: '🏇', type: 'track', blurb: 'Six horses, pick a winner',
  rules: 'Back one of six horses. The odds next to each name are what a winner pays (your bet times the odds). New horses and odds every race.',
  build(g) { box(7.6, 0.3, 3.0, '#2a160c', 0, 0.15, 0, g); box(7.4, 0.04, 2.8, '#7a5a34', 0, 0.32, 0, g, { roughness: 1 });
    for (let i = 0; i <= 6; i++) box(7.4, 0.04, 0.03, '#f2f2f2', 0, 0.36, -1.2 + i * 0.4, g); for (const s of [-1, 1]) for (let x = -3.6; x <= 3.6; x += 0.6) box(0.04, 0.3, 0.04, '#f2f2f2', x, 0.48, s * 1.3, g);
    const fin = canvasTex(64, 512, (c) => { for (let y = 0; y < 16; y++) for (let x = 0; x < 2; x++) { c.fillStyle = (x + y) % 2 ? '#fff' : '#111'; c.fillRect(x * 32, y * 32, 32, 32); } }); const fp = plane(0.25, 2.4, fin, 3.0, 0.39, 0, g, false); fp.rotation.x = -Math.PI / 2;
    box(0.06, 1.2, 0.06, '#ddd', 3.0, 0.9, -1.35, g); plane(1.2, 0.3, textTex('FINISH', { w: 512, h: 128, size: 80, bg: '#d0283a', color: '#fff' }), 3.0, 1.55, -1.35, g);
    this.horses = SILKS.map((c, i) => { const h = horseModel(c); h.scale.setScalar(0.75); h.position.set(-3.2, 0.34, -1.0 + i * 0.4); g.add(h); const n = plane(0.18, 0.18, textTex(String(i + 1), { w: 64, h: 64, size: 46, bg: c, color: i === 5 ? '#111' : '#fff' }), -3.55, 0.39, -1.0 + i * 0.4, g, false); n.rotation.x = -Math.PI / 2; return h; });
    this.newRace(); },
  newRace() { const s = SILKS.map(() => rand(0.4, 2.0)), tot = s.reduce((a, b) => a + Math.exp(b), 0); this.field = s.map(v => { const p = Math.exp(v) / tot; return { name: '', p, odds: Math.max(1.3, Math.round(0.95 / p * 10) / 10) }; });
    const names = shuffle([...HORSE_NAMES]); this.field.forEach((f, i) => f.name = names[i]); this.horses.forEach((h, i) => { h.position.x = -3.2; }); },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice ?? 0; this.grp = group(c, this.field.map((f, i) => [i, `${i + 1}. ${f.name} · ${f.odds}×`]), this.choice, v => this.choice = +v); btn(c, '🏇 START RACE', () => this.race(), 'go'); msg('Pick a horse.'); },
  race() { return run(async () => { const b = bet(); if (!stake(b)) return; const win = rigged(() => weighted(this.field.map((f, i) => ({ i, w: f.p }))).i, w => w === this.choice);
    const T = this.field.map((f, i) => i === win ? 7 : 7 + rand(0.25, 1.6)), ph = this.field.map(() => rand(0, 6)); Sound.play('gallop'); let gt = 0;
    await tween(Math.max(...T) + 0.3, k => { const t = k * (Math.max(...T) + 0.3); this.horses.forEach((h, i) => { const u = Math.min(1, t / T[i]), wob = Math.sin(t * 1.3 + ph[i]) * 0.035 * (1 - u) * u * 4;
      h.position.x = -3.2 + 6.4 * clamp(u + wob, 0, 1); const run2 = u < 1 ? 1 : 0; h.userData.legs.forEach((l, j) => l.rotation.z = run2 * Math.sin(t * 18 + j * 1.6) * 0.7); h.position.y = 0.34 + run2 * Math.abs(Math.sin(t * 9 + i)) * 0.04; });
      if (t - gt > 0.45 && t < Math.min(...T)) { gt = t; Sound.play('gallop'); } });
    const f = this.field[win], mine = this.choice === win; const text = `${win + 1}. ${f.name} wins!`; const odds = this.field[this.choice].odds;
    settle(mine ? b * odds : 0, b, text); await wait(1.2); this.newRace(); this.enter(); msg(text + ' New race, new odds.'); }); } });
defGame({ id: 'ou7', name: 'Over/Under 7', icon: '7️⃣', type: 'table', blurb: 'Two dice: high, low or lucky 7',
  rules: 'Two dice. Under 7 pays 2.3×, Over 7 pays 2.3×, exactly 7 pays 5.7×.',
  build(g) { feltTable(g, 3.0, 1.9, '#5a1a6e'); feltText(g, 'UNDER 7', -0.9, 0.55, 0.8, 0.2); feltText(g, '7', 0, 0.55, 0.3, 0.26, { size: 160 }); feltText(g, 'OVER 7', 0.9, 0.55, 0.8, 0.2);
    this.dice = [makeDie(0.3, DIE_MATS('#d0283a', '#fff')), makeDie(0.3, DIE_MATS('#d0283a', '#fff'))]; this.dice.forEach((d, i) => { d.position.set(-0.2 + i * 0.4, 1.12, 0); g.add(d); }); },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice || 'under'; group(c, [['under', 'Under 7 · 2.3×'], ['seven', 'Seven · 5.7×'], ['over', 'Over 7 · 2.3×']], this.choice, v => this.choice = v); btn(c, '🎲 ROLL', () => this.roll(), 'go'); msg('High, low or seven?'); },
  roll() { return run(async () => { const b = bet(); if (!stake(b)) return; const kind = s => s < 7 ? 'under' : s > 7 ? 'over' : 'seven', v = rigged(() => [randi(1, 6), randi(1, 6)], v => kind(v[0] + v[1]) === this.choice), s = v[0] + v[1]; await rollDice(this.dice, v, [[-0.25, -0.1], [0.25, 0.05]]);
    const r = s < 7 ? 'under' : s > 7 ? 'over' : 'seven'; settle(r === this.choice ? b * (r === 'seven' ? 5.7 : 2.3) : 0, b, `Rolled ${s}.`); }); } });
const warV = c => c.r === 1 ? 14 : c.r;
defGame({ id: 'war', name: 'Casino War', icon: '⚔️', type: 'table', blurb: 'High card wins',
  rules: 'You and the dealer each get one card. Higher card wins 2× (Aces high). On a tie you get half your bet back.',
  build(g) { feltTable(g, 3.0, 1.9, '#6e1a1a'); shoe(g, 1.2, -0.6); feltText(g, 'DEALER', -0.85, -0.42, 0.9, 0.24); feltText(g, 'YOU', -0.85, 0.42, 0.9, 0.24); this.ms = []; },
  enter() { buildBets(); btn(ctl(), '⚔️ DRAW', () => this.play(), 'go'); msg('Draw a card against the dealer.'); },
  play() { return run(async () => { await sweep(this.g, this.ms); const b = bet(); if (!stake(b)) return; const [p, d] = rigged(() => { const dk = newDeck(1); return [dk.pop(), dk.pop()]; }, ([p, d]) => warV(p) > warV(d));
    this.ms.push(await deal(this.g, p, 0, 0.44, { from: [1.2, 1.1, -0.6] })); this.ms.push(await deal(this.g, d, 0, -0.44, { from: [1.2, 1.1, -0.6], up: false })); await wait(0.3); await flip(this.ms[1]);
    const s = `${RANKS[p.r]}${SUITS[p.s]} vs ${RANKS[d.r]}${SUITS[d.s]}.`; if (warV(p) === warV(d)) return settle(b / 2, b, s + ' Tie.'); settle(warV(p) > warV(d) ? b * 2 : 0, b, s); }); } });
defGame({ id: 'shell', name: 'Shell Game', icon: '🥤', type: 'table', blurb: 'Follow the ball under the cups',
  rules: 'Watch the ball go under a cup, follow the shuffle, then pick the cup. Find it and win 2.85×.',
  build(g) { feltTable(g, 2.8, 1.7, '#3b5a1a'); this.slots = [-0.6, 0, 0.6]; this.cups = this.slots.map((x, i) => { const c = cyl(0.11, 0.17, 0.32, 24, '#c0182b', x, 1.13, 0.1, g, { roughness: 0.4 }); c.userData.slot = i; return c; });
    this.ball = sph(0.06, '#f5f5f5', 0, 1.03, 0.1, g); this.ball.visible = false; },
  enter() { buildBets(); const c = ctl(); this.bGo = btn(c, '🥤 START', () => this.start(), 'go'); this.pickB = ['Left cup', 'Middle cup', 'Right cup'].map((t, i) => btn(c, t, () => this.choose(i))); this.sync(); msg(roundOpen ? 'Which cup?' : 'Place a bet and watch closely.'); },
  sync() { const open = roundOpen && cur === this; this.bGo.disabled = open; this.pickB.forEach(b => b.disabled = !open); },
  cupAt(slot) { return this.cups.find(c => c.userData.slot === slot); },
  async lift(c, up) { const y0 = c.position.y; await tween(0.25, k => c.position.y = lerp(y0, up ? 1.5 : 1.13, k)); },
  start() { return run(async () => { const b = bet(); if (!stake(b)) return; this.put = b; this.cups.forEach((c, i) => { c.userData.slot = i; c.position.x = this.slots[i]; }); this.ballCup = this.cups[randi(0, 2)];
    this.ball.visible = true; this.ball.position.x = this.ballCup.position.x; await this.lift(this.ballCup, true); await wait(0.5); await this.lift(this.ballCup, false); this.ball.visible = false;
    for (let n = 0; n < 9; n++) { const a = randi(0, 2); let bb = randi(0, 1); bb = bb >= a ? bb + 1 : bb; const A = this.cupAt(a), B = this.cupAt(bb), xa = A.position.x, xb = B.position.x, d = 0.35 - n * 0.02;
      Sound.play('tick'); await tween(d, k => { const e = ease(k); A.position.x = lerp(xa, xb, e); B.position.x = lerp(xb, xa, e); A.position.z = 0.1 + Math.sin(k * Math.PI) * 0.25; B.position.z = 0.1 - Math.sin(k * Math.PI) * 0.25; });
      A.userData.slot = bb; B.userData.slot = a; }
    roundOpen = true; msg('Which cup has the ball?'); }); },
  choose(i) { return run(async () => { const c = this.cupAt(i); this.ballCup = Math.random() < (1 - HOUSE_TILT) / this.cups.length ? c : pick(this.cups.filter(x => x !== c)); const win = c === this.ballCup; this.ball.position.x = this.ballCup.position.x; this.ball.visible = true; await this.lift(c, true); if (!win) await this.lift(this.ballCup, true);
    settle(win ? this.put * 2.85 : 0, this.put, win ? 'Found it!' : 'Wrong cup.'); await wait(0.6); this.cups.forEach(cc => this.lift(cc, false)); this.ball.visible = false; }); } });
defGame({ id: 'dragon', name: 'Dragon Tiger', icon: '🐉', type: 'table', blurb: 'One card each, bet the bigger',
  rules: 'One card to Dragon, one to Tiger. Bet the higher one for 2×, or a Tie for 16×. If they tie, Dragon and Tiger bets get half back. Aces are low.',
  build(g) { feltTable(g, 3.0, 1.9, '#7a1018'); shoe(g, 1.2, -0.6); feltText(g, '🐉 DRAGON', -0.65, 0.6, 1.0, 0.24, { font: "400 64px 'Russo One', serif" }); feltText(g, 'TIGER 🐯', 0.65, 0.6, 1.0, 0.24, { font: "400 64px 'Russo One', serif" }); feltText(g, 'TIE PAYS 15 TO 1', 0, -0.62, 1.1, 0.16); this.ms = []; },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice || 'dragon'; group(c, [['dragon', '🐉 Dragon 2×'], ['tie', 'Tie 16×'], ['tiger', '🐯 Tiger 2×']], this.choice, v => this.choice = v); btn(c, 'DEAL', () => this.play(), 'go'); msg('Dragon or Tiger?'); },
  play() { return run(async () => { await sweep(this.g, this.ms); const b = bet(); if (!stake(b)) return; const [d, t] = rigged(() => { const dk = newDeck(1); return [dk.pop(), dk.pop()]; }, ([d, t]) => (d.r > t.r ? 'dragon' : t.r > d.r ? 'tiger' : 'tie') === this.choice);
    this.ms.push(await deal(this.g, d, -0.65, 0.1, { from: [1.2, 1.1, -0.6] })); this.ms.push(await deal(this.g, t, 0.65, 0.1, { from: [1.2, 1.1, -0.6] }));
    const w = d.r > t.r ? 'dragon' : t.r > d.r ? 'tiger' : 'tie', s = `Dragon ${RANKS[d.r]}, Tiger ${RANKS[t.r]}.`;
    if (w === 'tie' && this.choice !== 'tie') return settle(b / 2, b, s + ' Tie.'); settle(w === this.choice ? b * (w === 'tie' ? 16 : 2) : 0, b, s); }); } });
defGame({ id: 'limbo', name: 'Limbo', icon: '📈', type: 'machine', blurb: 'Pick a target, hope it goes higher',
  rules: 'Pick a target of 1.5× or 2× (2× is the most you can ever win here). A random multiplier is rolled: if it reaches your target, you win your bet times the target.',
  build(g) { const f = cabinet(g, '#e8902a', { w: 1.7, title: 'LIMBO', screen: [1.5, 0.9, 1.6] }); this.scr = screenTex(768, 460); plane(1.5, 0.9, this.scr, 0, 1.6, f, g); this.target = Math.min(2, this.target || 2); this.paint(1, null); },
  paint(v, ok) { drawScreen(this.scr, (c, w, h) => { c.fillStyle = '#1a0f02'; c.fillRect(0, 0, w, h); c.fillStyle = '#f5c04a'; c.font = "700 34px 'Barlow', Arial"; c.textAlign = 'center'; c.fillText('TARGET ' + this.target.toFixed(2) + '×', w / 2, 60);
    c.fillStyle = ok == null ? '#fff' : ok ? '#3ddc84' : '#ff4d5e'; c.font = "400 150px 'Russo One', Impact"; c.textBaseline = 'middle'; c.fillText(v.toFixed(2) + '×', w / 2, h / 2 + 30); }); },
  enter() { buildBets(); const c = ctl(); el('span', 'lbl', 'Target', c); if (this.target > 2) this.target = 2; group(c, [1.5, 2].map(x => [x, x + '×']), this.target, v => { this.target = +v; this.paint(1, null); }); btn(c, '📈 ROLL', () => this.roll(), 'go'); msg('Pick a target and roll.'); },
  roll() { return run(async () => { const b = bet(); if (!stake(b)) return; const r = rigged(() => Math.max(1, Math.floor(100 * 0.97 / (1 - Math.random())) / 100), r => r >= this.target), show = Math.min(r, 10000); // 1.0.6: Limbo never pays
    await tween(0.9, k => { this.paint(1 + (show - 1) * easeOut(k) * (k < 1 ? Math.random() * 0.1 + 0.9 : 1), null); if (Math.random() < 0.4) Sound.play('tick'); }); const ok = r >= this.target; this.paint(r, ok);
    settle(ok ? b * this.target : 0, b, `Rolled ${r.toFixed(2)}×.`); }); } });
defGame({ id: 'tower', name: 'Tower', icon: '🗼', type: 'machine', blurb: 'Climb 8 floors, dodge the trap doors', cam: [[0, 2.0, 3.0], [0, 1.9, 0]],
  rules: 'Each floor has 3 doors and one is a trap. Pick a safe door to climb: every floor multiplies your winnings by 1.5 (the first floor pays 1.44×, the top pays 24.6×). Cash out whenever you like.',
  build(g) { box(1.5, 3.4, 0.6, '#2a2440', 0, 1.7, -0.1, g, { roughness: 0.5 }); this.doors = []; for (let f = 0; f < 8; f++) { const row = []; for (let d = 0; d < 3; d++) { const m = box(0.32, 0.3, 0.06, '#5a4a8a', -0.42 + d * 0.42, 0.45 + f * 0.38, 0.22, g, { roughness: 0.4 }); row.push(m); } this.doors.push(row);
      plane(0.3, 0.14, textTex(this.mult(f + 1).toFixed(2) + '×', { w: 256, h: 112, size: 64, color: '#f5c04a' }), 0.9, 0.45 + f * 0.38, 0.2, g); }
    plane(1.4, 0.36, textTex('TOWER', { w: 512, h: 128, size: 90, color: '#ffe9a8', glow: '#ffb02e' }), 0, 3.6, 0.2, g); this.climber = sph(0.08, '#f5c04a', 0, 0.2, 0.32, g, { emissive: '#f5c04a', emissiveIntensity: 0.6 }); this.floor = 0; },
  mult(n) { return n ? Math.round(0.96 * Math.pow(1.5, n) * 100) / 100 : 1; },
  enter() { buildBets(); const c = ctl(); this.bGo = btn(c, '🗼 START', () => this.start(), 'go'); this.dB = [1, 2, 3].map(i => btn(c, 'Door ' + i, () => this.pickDoor(i - 1))); this.bCash = btn(c, '💰 Cash out', () => this.cash(), 'grn'); this.sync(); msg(roundOpen ? this.status() : 'Start climbing.'); },
  status() { return `Floor ${this.floor} of 8 · ${this.mult(this.floor).toFixed(2)}× · next ${this.mult(this.floor + 1).toFixed(2)}×`; },
  sync() { const open = roundOpen && cur === this; this.bGo.disabled = open; this.dB.forEach(b => b.disabled = !open); this.bCash.disabled = !open || !this.floor; },
  reset3d() { this.doors.flat().forEach(m => m.material = mat('#5a4a8a', { roughness: 0.4 })); this.climber.position.set(0, 0.2, 0.32); },
  start() { return run(async () => { const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; this.floor = 0; this.trap = [...Array(8)].map(() => randi(0, 2)); this.reset3d(); msg(this.status()); }); },
  pickDoor(d) { return run(async () => { const f = this.floor; if (riggedStep(2 / 3)) { if (this.trap[f] === d) this.trap[f] = (d + randi(1, 2)) % 3; } else this.trap[f] = d; const safe = this.trap[f] !== d, m = this.doors[f][d], c = this.climber, x0 = c.position.x, y0 = c.position.y;
    await tween(0.35, k => { c.position.x = lerp(x0, m.position.x, k); c.position.y = lerp(y0, m.position.y, k) + Math.sin(k * Math.PI) * 0.15; });
    this.doors[f].forEach((o, i) => o.material = mat(i === this.trap[f] ? '#b4232f' : '#1f9a63', { roughness: 0.4, emissive: i === this.trap[f] ? '#5a0a10' : '#0a3a20' }));
    if (!safe) { Sound.play('boom'); await tween(0.5, k => c.position.y = lerp(m.position.y, 0.2, k * k)); return settle(0, this.put, `Trap door on floor ${f + 1}.`); }
    this.floor++; Sound.play('ding'); if (this.floor === 8) return settle(this.put * this.mult(8), this.put, 'You reached the top!'); msg(this.status(), 'win'); }); },
  cash() { return run(async () => settle(this.put * this.mult(this.floor), this.put, `Cashed out on floor ${this.floor}.`)); } });
const ballMat = n => new THREE.MeshStandardMaterial({ roughness: 0.3, map: canvasTex(256, 128, (c, w, h) => { c.fillStyle = '#fff'; c.fillRect(0, 0, w, h); c.fillStyle = '#d0283a'; c.beginPath(); c.arc(w / 4, h / 2, 40, 0, 7); c.fill(); c.beginPath(); c.arc(w * 3 / 4, h / 2, 40, 0, 7); c.fill();
  c.fillStyle = '#fff'; c.font = "700 56px 'Barlow', Arial"; c.textAlign = 'center'; c.textBaseline = 'middle'; c.fillText(n, w / 4, h / 2 + 2); c.fillText(n, w * 3 / 4, h / 2 + 2); }) });
defGame({ id: 'pick3', name: 'Pick 3 Lottery', icon: '🎱', type: 'machine', blurb: 'Pick three digits, win 600×', cam: [[0, 1.9, 2.6], [0, 1.75, 0]],
  rules: 'Choose three digits from 0 to 9. Three balls are drawn. Exact order pays 600×. All three in any other order pays 70× (175× when two of your digits are the same). Three of the same digit can only match exactly, so it pays 950×.',
  build(g) { box(1.8, 1.0, 0.9, '#123f6e', 0, 0.5, 0, g, { metalness: 0.3, roughness: 0.35 }); box(1.9, 0.06, 1.0, GOLD(), 0, 1.02, 0, g);
    const glass = new THREE.MeshStandardMaterial({ color: 0xffffff, transparent: true, opacity: 0.14, roughness: 0.05 }); this.mixer = mesh(new THREE.SphereGeometry(0.42, 28, 18), glass, -0.4, 1.5, 0, g);
    this.tubes = [0, 1, 2].map(i => { const x = 0.25 + i * 0.3; mesh(new THREE.CylinderGeometry(0.1, 0.1, 1.1, 20, 1, true), glass, x, 1.6, 0.2, g); return x; });
    this.mats = [...Array(10)].map((_, n) => ballMat(n)); this.mixBalls = [...Array(10)].map((_, n) => { const b = mesh(new THREE.SphereGeometry(0.075, 16, 12), this.mats[n], -0.4 + rand(-0.2, 0.2), 1.4 + rand(-0.1, 0.2), rand(-0.2, 0.2), g); b.userData.v = new THREE.Vector3(rand(-1, 1), rand(-1, 1), rand(-1, 1)); return b; });
    this.out = []; plane(1.6, 0.3, textTex('PICK 3', { w: 512, h: 96, size: 70, color: '#ffe9a8', glow: '#ffb02e' }), 0, 0.75, 0.46, g); this.digits = this.digits || [1, 2, 3]; },
  enter() { buildBets(); const c = ctl(); this.dEl = this.digits.map((d, i) => { const w = el('div', 'ctl', null, c); btn(w, '−', () => { this.digits[i] = (this.digits[i] + 9) % 10; this.dEl[i].textContent = this.digits[i]; }, 'small'); const s = el('b', '', String(d), w); s.style.cssText = 'font-family:var(--display);font-size:28px;width:28px;text-align:center'; btn(w, '+', () => { this.digits[i] = (this.digits[i] + 1) % 10; this.dEl[i].textContent = this.digits[i]; }, 'small'); return s; });
    btn(c, '🎱 DRAW', () => this.draw(), 'go'); msg('Pick three digits and draw.'); },
  draw() { return run(async () => { const b = bet(); if (!stake(b)) return; this.out.forEach(o => this.g.remove(o)); this.out = []; this.mixing = true; const r = rigged(() => [randi(0, 9), randi(0, 9), randi(0, 9)], r => this.digits.every((d, i) => d === r[i]) || [...this.digits].sort().join() === [...r].sort().join());
    for (let i = 0; i < 3; i++) { await wait(0.7); const m = mesh(new THREE.SphereGeometry(0.075, 16, 12), this.mats[r[i]], -0.4, 1.9, 0, this.g); this.out.push(m); Sound.play('ding');
      await tween(0.6, k => { m.position.set(lerp(-0.4, this.tubes[i], k), lerp(1.95, 1.15, k * k) + Math.sin(k * Math.PI) * 0.3, lerp(0, 0.2, k)); m.rotation.y = k * 6; }); m.rotation.set(0, -Math.PI / 2, 0); }
    this.mixing = false; const p = this.digits, exact = p.every((d, i) => d === r[i]), any = !exact && [...p].sort().join() === [...r].sort().join();
    const kinds = new Set(p).size; settle(exact ? b * (kinds === 1 ? 950 : 600) : any ? b * (kinds === 2 ? 175 : 70) : 0, b, `Drawn: ${r.join(' ')}.${exact ? ' Exact match!' : any ? ' All three, any order!' : ''}`); }); },
  update(dt) { if (!this.mixBalls) return; const c = this.mixer.position, sp = this.mixing ? 2.5 : 0.3; for (const b of this.mixBalls) { b.position.addScaledVector(b.userData.v, dt * sp); b.rotation.x += dt * sp * 3; const d = b.position.clone().sub(c); if (d.length() > 0.33) { d.normalize(); b.userData.v.reflect(d); b.position.copy(c).addScaledVector(d, 0.33); } if (!this.mixing) b.userData.v.y -= dt * 2; } } });
function screenMachine(g, color, title, { w = 1.7, h = 2.4, sw = 1.5, sh = 0.9, sy = 1.6, px = 512 } = {}) {
  const f = cabinet(g, color, { w, h, title, screen: [sw, sh, sy] }); const tex = screenTex(Math.round(sw * px), Math.round(sh * px)); plane(sw, sh, tex, 0, sy, f, g); return { f, tex }; }
const cardName = c => RANKS[c.r] + SUITS[c.s];
function setFace(m, c) { m.material[2].map = cardTex(c.r, c.s); m.material[2].needsUpdate = true; }
const pickW = list => weighted(list.map(([v, w]) => ({ v, w }))).v;
const HE_NAMES = ['High card', 'Pair', 'Two pair', 'Three of a kind', 'Straight', 'Flush', 'Full house', 'Four of a kind', 'Straight flush', 'Royal flush'];
function eval5(h) { const v = h.map(c => c.r === 1 ? 14 : c.r).sort((a, b) => b - a), cnt = {}; v.forEach(x => cnt[x] = (cnt[x] || 0) + 1);
  const gr = Object.entries(cnt).map(([k, n]) => [n, +k]).sort((a, b) => b[0] - a[0] || b[1] - a[1]), flush = h.every(c => c.s === h[0].s), u = [...new Set(v)];
  let top = 0; if (u.length === 5) { if (u[0] - u[4] === 4) top = u[0]; else if (u.join() === '14,5,4,3,2') top = 5; }
  if (top && flush) return [top === 14 ? 9 : 8, top]; if (gr[0][0] === 4) return [7, gr[0][1], gr[1][1]]; if (gr[0][0] === 3 && gr[1][0] === 2) return [6, gr[0][1], gr[1][1]];
  if (flush) return [5, ...v]; if (top) return [4, top]; if (gr[0][0] === 3) return [3, ...gr.map(x => x[1])]; if (gr[0][0] === 2 && gr[1][0] === 2) return [2, ...gr.map(x => x[1])];
  if (gr[0][0] === 2) return [1, ...gr.map(x => x[1])]; return [0, ...v]; }
const cmpHand = (a, b) => { for (let i = 0; i < Math.max(a.length, b.length); i++) { const d = (a[i] || 0) - (b[i] || 0); if (d) return d; } return 0; };
function best5(cards) { if (cards.length <= 5) return eval5(cards); let best = null;
  for (let i = 0; i < cards.length; i++) for (let j = i + 1; j < cards.length; j++) { const r = eval5(cards.filter((_, k) => k !== i && k !== j)); if (!best || cmpHand(r, best) > 0) best = r; } return best; }
const TC_NAMES = ['High card', 'Pair', 'Flush', 'Straight', 'Three of a kind', 'Straight flush'];
function eval3(h) { const v = h.map(c => c.r === 1 ? 14 : c.r).sort((a, b) => b - a), flush = h.every(c => c.s === h[0].s);
  let top = 0; if (new Set(v).size === 3) { if (v[0] - v[2] === 2) top = v[0]; else if (v.join() === '14,3,2') top = 3; }
  if (top && flush) return [5, top]; if (v[0] === v[2]) return [4, v[0]]; if (top) return [3, top]; if (flush) return [2, ...v];
  if (v[0] === v[1] || v[1] === v[2]) { const p = v[1], k = v[0] === v[1] ? v[2] : v[0]; return [1, p, k]; } return [0, ...v]; }
const HE_BONUS = { 9: 100, 8: 20, 7: 10, 6: 3, 5: 2 }; // ante pays this to 1 with these hands, 1 to 1 with anything else
defGame({ id: 'holdem', name: "Texas Hold'em", icon: '🃏', type: 'table', blurb: 'Poker against the dealer',
  rules: "Your bet is the ante. You and the dealer get two cards and the flop comes down. Call (twice your ante) to see the turn and river, or fold. Best five cards from your two and the five on the board wins. The dealer needs a pair of 4s or better to qualify: if not, your ante pays and your call comes back. Beat a qualifying dealer and the ante pays (Royal flush 100 to 1 · Straight flush 20 to 1 · Four of a kind 10 to 1 · Full house 3 to 1 · Flush 2 to 1 · anything else 1 to 1) and your call pays 1 to 1. Ties give everything back.",
  cam: [[0, 2.7, 2.6], [0, 0.95, -0.05]],
  build(g) { feltTable(g, 3.8, 2.1, '#0d4a2e'); shoe(g, 1.55, -0.72); feltText(g, "TEXAS HOLD'EM", 0, 0.95, 1.6, 0.16); feltText(g, 'DEALER QUALIFIES WITH 4s OR BETTER', 0, -0.95, 2.2, 0.11); this.ms = [];
    this.cg = new THREE.Group(); this.cg.scale.set(0.78, 1, 0.78); g.add(this.cg); },
  enter() { buildBets({ label: 'Ante' }); const c = ctl(); this.bDeal = btn(c, '🃏 DEAL', () => this.deal(), 'go'); this.bCall = btn(c, 'Call (2× ante)', () => this.call(), 'grn'); this.bFold = btn(c, 'Fold', () => this.fold());
    this.sync(); msg(roundOpen && cur === this ? this.status() : 'Put down your ante and deal.'); },
  sync() { const open = roundOpen && cur === this; this.bDeal.disabled = open; this.bCall.disabled = this.bFold.disabled = !open; },
  status() { return `You have ${HE_NAMES[best5([...this.p, ...this.board])[0]].toLowerCase()}. Call or fold?`; },
  pos: { p: [[-0.3, 0.8], [0.3, 0.8]], d: [[-0.3, -0.8], [0.3, -0.8]], b: [-1.24, -0.62, 0, 0.62, 1.24] }, // inside the 78% group
  deal() { return run(async () => { await sweep(this.cg, this.ms); const b = bet(); if (!stake(b)) return; roundOpen = true; this.ante = b; this.deck = newDeck(1); this.p = []; this.board = []; this.dm = [];
    const from = [1.99, 1.1, -0.92];
    for (let i = 0; i < 2; i++) { const c = this.deck.pop(); this.p.push(c); this.ms.push(await deal(this.cg, c, ...this.pos.p[i], { from })); const m = await deal(this.cg, { r: 1, s: 0 }, ...this.pos.d[i], { from, up: false }); this.ms.push(m); this.dm.push(m); }
    await wait(0.15); for (let i = 0; i < 3; i++) { const c = this.deck.pop(); this.board.push(c); this.ms.push(await deal(this.cg, c, this.pos.b[i], 0, { from })); } msg(this.status()); }); },
  fold() { return run(async () => settle(0, this.ante, 'You fold.')); },
  result(d, turn, river) { const board = [...this.board, turn, river], P = best5([...this.p, ...board]), D = best5([...d, ...board]), q = D[0] > 1 || (D[0] === 1 && D[1] >= 4), a = this.ante, x = HE_BONUS[P[0]] || 1;
    const cmp = cmpHand(P, D); let ret, why;
    if (!q) { ret = a * (1 + x) + a * 2; why = 'The dealer doesn’t qualify.'; } else if (cmp > 0) { ret = a * (1 + x) + a * 4; why = 'You beat the dealer!'; } else if (cmp === 0) { ret = a * 3; why = 'A tie.'; } else { ret = 0; why = 'The dealer wins.'; }
    return { ret, why, P, D }; },
  call() { return run(async () => { if (!stakeMore(this.ante * 2)) return; const put = this.ante * 3;
    const o = rigged(() => { const dk = shuffle([...this.deck]); const d = [dk.pop(), dk.pop()], turn = dk.pop(), river = dk.pop(); return { d, turn, river, r: this.result(d, turn, river) }; }, o => o.r.ret > put);
    const from = [1.99, 1.1, -0.92]; this.ms.push(await deal(this.cg, o.turn, this.pos.b[3], 0, { from })); this.ms.push(await deal(this.cg, o.river, this.pos.b[4], 0, { from }));
    await wait(0.2); for (let i = 0; i < 2; i++) { setFace(this.dm[i], o.d[i]); await flip(this.dm[i]); }
    settle(o.r.ret, put, `You: ${HE_NAMES[o.r.P[0]]}. Dealer: ${HE_NAMES[o.r.D[0]]}. ${o.r.why}`); }); } });
const TC_BONUS = { 5: 5, 4: 4, 3: 1 }; // ante bonus, paid whatever the dealer has
defGame({ id: 'threecard', name: 'Three Card Poker', icon: '♣️', type: 'table', blurb: 'Three cards each, play or fold',
  rules: 'Your bet is the ante. You and the dealer get three cards. Play (bet the same again) or fold. The dealer needs a queen high or better: if not, your ante pays 1 to 1 and your play bet comes back. Beat a qualifying dealer and both pay 1 to 1. Ante bonus whatever happens: Straight flush 5 to 1 · Three of a kind 4 to 1 · Straight 1 to 1. Hand order: Straight flush, Three of a kind, Straight, Flush, Pair, High card. Tip: play with queen-six-four or better.',
  build(g) { feltTable(g, 3.4, 2.0, '#5a1430'); shoe(g, 1.35, -0.68); feltText(g, 'THREE CARD POKER', 0, 0.8, 1.6, 0.18); feltText(g, 'DEALER PLAYS WITH QUEEN HIGH', 0, -0.84, 1.8, 0.12); this.ms = []; },
  enter() { buildBets({ label: 'Ante' }); const c = ctl(); this.bDeal = btn(c, '♣️ DEAL', () => this.deal(), 'go'); this.bPlay = btn(c, 'Play (1× ante)', () => this.play(), 'grn'); this.bFold = btn(c, 'Fold', () => this.fold());
    this.sync(); msg(roundOpen && cur === this ? this.status() : 'Put down your ante and deal.'); },
  sync() { const open = roundOpen && cur === this; this.bDeal.disabled = open; this.bPlay.disabled = this.bFold.disabled = !open; },
  status() { return `You have ${TC_NAMES[eval3(this.p)[0]].toLowerCase()}. Play or fold?`; },
  deal() { return run(async () => { await sweep(this.g, this.ms); const b = bet(); if (!stake(b)) return; roundOpen = true; this.ante = b; this.deck = newDeck(1); this.p = []; this.dm = []; const from = [1.35, 1.1, -0.68];
    for (let i = 0; i < 3; i++) { const c = this.deck.pop(); this.p.push(c); this.ms.push(await deal(this.g, c, -0.4 + i * 0.4, 0.55, { from })); }
    for (let i = 0; i < 3; i++) { const m = await deal(this.g, { r: 1, s: 0 }, -0.4 + i * 0.4, -0.5, { from, up: false }); this.ms.push(m); this.dm.push(m); } msg(this.status()); }); },
  fold() { return run(async () => settle(0, this.ante, 'You fold.')); },
  result(d) { const P = eval3(this.p), D = eval3(d), a = this.ante, bonus = a * (TC_BONUS[P[0]] || 0), q = D[0] > 0 || D[1] >= 12, cmp = cmpHand(P, D);
    if (!q) return { ret: a * 3 + bonus, why: 'The dealer doesn’t qualify.', P, D }; if (cmp > 0) return { ret: a * 4 + bonus, why: 'You win!', P, D };
    if (cmp === 0) return { ret: a * 2 + bonus, why: 'A tie.', P, D }; return { ret: bonus, why: bonus ? 'The dealer wins, but your ante bonus pays.' : 'The dealer wins.', P, D }; },
  play() { return run(async () => { if (!stakeMore(this.ante)) return; const put = this.ante * 2;
    const o = rigged(() => { const dk = shuffle([...this.deck]), d = [dk.pop(), dk.pop(), dk.pop()]; return { d, r: this.result(d) }; }, o => o.r.ret > put);
    for (let i = 0; i < 3; i++) { setFace(this.dm[i], o.d[i]); await flip(this.dm[i]); } settle(o.r.ret, put, `You: ${TC_NAMES[o.r.P[0]]}. Dealer: ${TC_NAMES[o.r.D[0]]}. ${o.r.why}`); }); } });
const RD_PAY = s => s === 1 ? 6 : s === 2 ? 5 : s === 3 ? 3 : 2; // what a win returns for each spread
const hv = c => c.r === 1 ? 14 : c.r;
defGame({ id: 'reddog', name: 'Red Dog', icon: '🐕', type: 'table', blurb: 'Will the third card land in between?',
  rules: 'Two cards are dealt (aces high). If they’re next to each other your bet comes back. If they’re a pair, a third card that makes three of a kind pays 12×, anything else gives your bet back. Otherwise the spread (how many ranks sit between them) sets the payout: spread 1 pays 6× · 2 pays 5× · 3 pays 3× · 4 or more pays 2×. You can raise (double your bet) before the third card.',
  build(g) { feltTable(g, 3.2, 1.9, '#7a1a1a'); shoe(g, 1.25, -0.62); feltText(g, 'RED DOG', 0, 0.62, 1.2, 0.22); feltText(g, '1: 5 TO 1 · 2: 4 TO 1 · 3: 2 TO 1 · 4+: 1 TO 1', 0, -0.72, 2.2, 0.12); this.ms = []; },
  enter() { buildBets(); const c = ctl(); this.bDeal = btn(c, '🐕 DEAL', () => this.deal(), 'go'); this.bRaise = btn(c, 'Raise (double)', () => this.third(true), 'grn'); this.bThird = btn(c, 'Deal the third card', () => this.third(false));
    this.sync(); msg(roundOpen && cur === this ? `Spread ${this.spread}. Raise or deal the third card?` : 'Bet and deal two cards.'); },
  sync() { const open = roundOpen && cur === this; this.bDeal.disabled = open; this.bRaise.disabled = this.bThird.disabled = !open; },
  card() { return { r: randi(1, 13), s: randi(0, 3) }; },
  deal() { return run(async () => { await sweep(this.g, this.ms); const b = bet(); if (!stake(b)) return; this.put = b; const from = [1.25, 1.1, -0.62];
    const a = this.card(), c = this.card(); this.a = a; this.c = c; this.ms.push(await deal(this.g, a, -0.6, 0.05, { from })); this.ms.push(await deal(this.g, c, 0.6, 0.05, { from }));
    const lo = Math.min(hv(a), hv(c)), hi = Math.max(hv(a), hv(c));
    if (hi - lo === 1) return settle(b, b, `${cardName(a)} and ${cardName(c)} are next to each other.`);
    if (hi === lo) { const t = rigged(() => this.card(), t => hv(t) === lo); this.ms.push(await deal(this.g, t, 0, 0.05, { from })); return settle(hv(t) === lo ? b * 12 : b, b, hv(t) === lo ? 'Three of a kind!' : 'A pair, then no match.'); }
    this.lo = lo; this.hi = hi; this.spread = hi - lo - 1; roundOpen = true; msg(`Spread ${this.spread}: a card in between pays ${RD_PAY(this.spread)}×. Raise or deal the third card?`); }); },
  third(raise) { return run(async () => { if (raise) { if (!stakeMore(this.put)) return; this.put *= 2; }
    const t = rigged(() => this.card(), t => hv(t) > this.lo && hv(t) < this.hi), inb = hv(t) > this.lo && hv(t) < this.hi;
    this.ms.push(await deal(this.g, t, 0, 0.05, { from: [1.25, 1.1, -0.62] })); settle(inb ? this.put * RD_PAY(this.spread) : 0, this.put, `${cardName(t)}${inb ? ' lands in between!' : ' is outside.'}`); }); } });
defGame({ id: 'andar', name: 'Andar Bahar', icon: '🪷', type: 'table', blurb: 'Which side gets the match?',
  rules: 'A middle card is turned up. Cards are dealt one at a time to Andar and Bahar, Andar first, until one matches the middle card’s rank. Andar pays 1.9×, Bahar pays 2×.',
  build(g) { feltTable(g, 3.6, 2.0, '#6e3a0a'); shoe(g, 1.55, -0.7); feltText(g, 'ANDAR', -1.35, -0.42, 0.7, 0.18); feltText(g, 'BAHAR', -1.35, 0.42, 0.7, 0.18); this.ms = []; },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice || 'andar'; group(c, [['andar', 'Andar 1.9×'], ['bahar', 'Bahar 2×']], this.choice, v => this.choice = v); btn(c, '🪷 DEAL', () => this.play(), 'go'); msg('Andar or Bahar?'); },
  sim() { const dk = newDeck(1), joker = dk.pop(), seq = []; for (let i = 0; dk.length; i++) { const c = dk.pop(), side = i % 2 ? 'bahar' : 'andar'; seq.push([side, c]); if (c.r === joker.r) return { joker, seq, w: side }; } return { joker, seq, w: 'bahar' }; },
  play() { return run(async () => { await sweep(this.g, this.ms); const b = bet(); if (!stake(b)) return; const o = rigged(() => this.sim(), o => o.w === this.choice), from = [1.55, 1.1, -0.7];
    this.ms.push(await deal(this.g, o.joker, 1.15, 0, { from })); await wait(0.25); const n = { andar: 0, bahar: 0 };
    for (const [side, c] of o.seq) { const i = n[side]++; this.ms.push(await deal(this.g, c, -0.85 + Math.min(i, 11) * 0.11, side === 'andar' ? -0.42 : 0.42, { from, dur: 0.16, y: 0.985 + i * 0.0015 })); }
    const w = o.w; settle(w === this.choice ? b * (w === 'andar' ? 1.9 : 2) : 0, b, `${RANKS[o.joker.r]} matched on ${w === 'andar' ? 'Andar' : 'Bahar'}.`); }); } });
defGame({ id: 'chuck', name: 'Chuck-a-Luck', icon: '🎲', type: 'small', blurb: 'Three dice in a spinning cage',
  rules: 'Pick a number from 1 to 6. Three dice tumble in the cage. One of them shows your number: 2× · two: 3× · all three: 11×.',
  cam: [[0, 2.3, 2.4], [0, 1.15, 0]],
  build(g) { smallTable(g, '#1a3a6e'); const cage = new THREE.Group(); cage.position.set(0, 1.55, -0.25); g.add(cage); this.cage = cage;
    for (const s of [-1, 1]) { const c = mesh(new THREE.ConeGeometry(0.32, 0.36, 24, 1, true), mat('#d9a830', { metalness: 0.8, roughness: 0.3, wireframe: true }), 0, s * 0.18, 0, cage); c.rotation.x = s > 0 ? Math.PI : 0; }
    cyl(0.33, 0.33, 0.03, 24, GOLD(), 0, 0.36, 0, cage); cyl(0.33, 0.33, 0.03, 24, GOLD(), 0, -0.36, 0, cage); for (const s of [-1, 1]) box(0.04, 0.9, 0.04, '#2a160c', s * 0.42, -0.15, -0.25, g).position.y = 1.4;
    const ax = cyl(0.02, 0.02, 0.9, 8, GOLD(), 0, 1.55, -0.25, g); ax.rotation.z = Math.PI / 2;
    this.dice = [0, 1, 2].map(i => { const d = makeDie(0.18, DIE_MATS('#f2d14a', '#14141a')); d.position.set(-0.22 + i * 0.22, 1.07, 0.25); g.add(d); return d; }); },
  enter() { buildBets(); const c = ctl(); this.choice = this.choice || 6; group(c, [1, 2, 3, 4, 5, 6].map(n => [n, String(n)]), this.choice, v => this.choice = +v); btn(c, '🎲 SPIN THE CAGE', () => this.roll(), 'go'); msg('Pick a number and spin the cage.'); },
  roll() { return run(async () => { const b = bet(); if (!stake(b)) return; const hits = v => v.filter(x => x === this.choice).length, v = rigged(() => [randi(1, 6), randi(1, 6), randi(1, 6)], v => hits(v) > 0);
    const r0 = this.cage.rotation.x; Sound.play('dice'); await tween(1.1, k => { this.cage.rotation.x = r0 + easeOut(k) * Math.PI * 4; });
    await rollDice(this.dice, v, [[-0.22, 0.25], [0, 0.32], [0.22, 0.25]], { from: [0, 1.5, -0.25], dur: 0.7, y: 0.965 }); const h = hits(v);
    settle(b * [0, 2, 3, 11][h], b, `${v.join(' · ')}: your ${this.choice} came up ${['no', 'once', 'twice', 'three'][h]}${h === 3 ? ' times' : h ? '' : ' times'}.`); }); } });
defGame({ id: 'duel', name: 'Dice Duel', icon: '🎯', type: 'table', blurb: 'Your two dice against the house',
  rules: 'You and the house each roll two dice. The higher total wins 2×. If it’s a tie, half your bet comes back.',
  build(g) { feltTable(g, 3.0, 1.9, '#2a2a6e'); feltText(g, 'HOUSE', 0, -0.66, 1.0, 0.2); feltText(g, 'YOU', 0, 0.68, 0.8, 0.2);
    this.dice = [makeDie(0.28, DIE_MATS('#b4232f', '#fff')), makeDie(0.28, DIE_MATS('#b4232f', '#fff')), makeDie(0.28), makeDie(0.28)]; this.dice.forEach((d, i) => { d.position.set(i % 2 ? 0.3 : -0.3, 1.12, i < 2 ? -0.3 : 0.3); g.add(d); }); },
  enter() { buildBets(); btn(ctl(), '🎲 ROLL', () => this.roll(), 'go'); msg('Roll against the house.'); },
  roll() { return run(async () => { const b = bet(); if (!stake(b)) return; const v = rigged(() => [randi(1, 6), randi(1, 6), randi(1, 6), randi(1, 6)], v => v[2] + v[3] > v[0] + v[1]);
    await rollDice(this.dice.slice(0, 2), v.slice(0, 2), [[-0.3, -0.32], [0.3, -0.25]], { from: [0, 1.5, -0.9] }); await rollDice(this.dice.slice(2), v.slice(2), [[-0.3, 0.3], [0.3, 0.25]], { from: [0, 1.5, 0.9] });
    const h = v[0] + v[1], y = v[2] + v[3], s = `You ${y}, house ${h}.`; if (y === h) return settle(b / 2, b, s + ' A tie.'); settle(y > h ? b * 2 : 0, b, s); }); } });
const D100 = [10, 25, 50, 75, 90];
defGame({ id: 'dice100', name: 'Dice 100', icon: '💯', type: 'machine', blurb: 'Roll under your number',
  rules: 'Pick your chance to win, then roll 1–100. Roll your number or under and you win: 10% pays 9.8× · 25% pays 3.92× · 50% pays 1.96× · 75% pays 1.31× · 90% pays 1.09×.',
  build(g) { const { tex } = screenMachine(g, '#0e7490', 'DICE 100'); this.scr = tex; this.chance = this.chance || 50; this.paint(null); },
  pay(c) { return Math.round(98 / c * 100) / 100; },
  paint(v, ok) { drawScreen(this.scr, (c, w, h) => { c.fillStyle = '#03141a'; c.fillRect(0, 0, w, h); const x0 = 40, x1 = w - 40, y = h - 90, cx = x0 + (x1 - x0) * this.chance / 100;
    c.fillStyle = '#16a34a'; c.fillRect(x0, y, cx - x0, 26); c.fillStyle = '#b91c1c'; c.fillRect(cx, y, x1 - cx, 26); c.fillStyle = '#fff'; c.font = "700 26px 'Barlow', Arial"; c.textAlign = 'center';
    c.fillText(`UNDER ${this.chance} · PAYS ${this.pay(this.chance)}×`, w / 2, 50);
    if (v != null) { const vx = x0 + (x1 - x0) * v / 100; c.fillStyle = '#fff'; c.beginPath(); c.moveTo(vx, y - 4); c.lineTo(vx - 14, y - 30); c.lineTo(vx + 14, y - 30); c.fill(); }
    c.fillStyle = v == null ? '#9fd' : ok == null ? '#fff' : ok ? '#3ddc84' : '#ff4d5e'; c.font = "400 130px 'Russo One', Impact"; c.textBaseline = 'middle'; c.fillText(v == null ? '--' : String(v), w / 2, h / 2 - 20); }); },
  enter() { buildBets(); const c = ctl(); el('span', 'lbl', 'Chance', c); group(c, D100.map(x => [x, x + '%']), this.chance, v => { this.chance = +v; this.paint(null); }); btn(c, '💯 ROLL', () => this.roll(), 'go'); msg('Pick your chance and roll.'); },
  roll() { return run(async () => { const b = bet(); if (!stake(b)) return; const r = rigged(() => randi(1, 100), r => r <= this.chance);
    await tween(0.8, k => { if (Math.random() < 0.5) Sound.play('tick'); this.paint(k < 1 ? randi(1, 100) : r, null); }); const ok = r <= this.chance; this.paint(r, ok);
    settle(ok ? b * this.pay(this.chance) : 0, b, `Rolled ${r}.`); }); } });
function drawSym(c, s, x, y, size, dim) { c.globalAlpha = dim ? 0.35 : 1; c.textAlign = 'center'; c.textBaseline = 'middle';
  if (s.t) { c.font = `400 ${size * 0.8}px 'Russo One', Impact`; c.fillStyle = s.c; c.strokeStyle = '#000'; c.lineWidth = 4; c.strokeText(s.t, x, y + size * 0.04); c.fillText(s.t, x, y + size * 0.04); }
  else { c.font = `${size * 0.72}px serif`; c.fillText(s.e, x, y + size * 0.06); } c.globalAlpha = 1; }
function gridSlot(o) { return Object.assign({ type: 'machine',
  build(g) { const { tex } = screenMachine(g, o.color, o.title, { w: o.cols > 3 ? 2.2 : 1.7, sw: o.cols > 3 ? 2.0 : 1.5, sh: 1.05, sy: 1.62 }); this.scr = tex; this.grid = this.rand(); this.win = []; this.paint(); },
  rand() { return [...Array(o.cols)].map(() => [...Array(3)].map(() => SYMI(o.syms))); },
  paint(stop = o.cols) { drawScreen(this.scr, (c, w, h) => { const gr = c.createLinearGradient(0, 0, 0, h); gr.addColorStop(0, o.bg[0]); gr.addColorStop(1, o.bg[1]); c.fillStyle = gr; c.fillRect(0, 0, w, h);
    const cw = (w - 40) / o.cols, ch = (h - 40) / 3, lit = new Set(this.win.flatMap(L => L.cells.map(([a, b]) => a + ',' + b)));
    for (let a = 0; a < o.cols; a++) for (let b = 0; b < 3; b++) { const x = 20 + a * cw, y = 20 + b * ch; c.fillStyle = lit.has(a + ',' + b) ? 'rgba(255,224,138,.35)' : 'rgba(0,0,0,.3)'; rr(c, x + 4, y + 4, cw - 8, ch - 8, 14); c.fill();
      drawSym(c, o.syms[a < stop ? this.grid[a][b] : SYMI(o.syms)], x + cw / 2, y + ch / 2, Math.min(cw, ch), this.win.length && !lit.has(a + ',' + b)); }
    c.lineWidth = 6; this.win.forEach((L, i) => { c.strokeStyle = ['#ffe08a', '#ff7ab6', '#7ae0ff', '#a6ff7a', '#ffb347'][i % 5]; c.beginPath(); L.cells.forEach(([a, b], j) => { const x = 20 + a * cw + cw / 2, y = 20 + b * ch + ch / 2; if (j) c.lineTo(x, y); else c.moveTo(x, y); }); c.stroke(); }); }); },
  enter() { buildBets({ label: 'Bet (all lines)' }); btn(ctl(), o.icon + ' SPIN', () => this.spin(), 'go'); msg(`${o.lines.length} lines. Your bet is split across them.`); },
  score(gd) { const per = 1 / o.lines.length, win = []; let m = 0;
    for (const L of o.lines) { const s = L.map((r, a) => gd[a][r]); if (o.scatter != null && s[0] === o.scatter) continue; let n = 1; while (n < s.length && s[n] === s[0]) n++;
      const p = o.pay(s[0], n); if (p) { m += p * per; win.push({ cells: L.slice(0, n).map((r, a) => [a, r]), s: s[0], n, p }); } }
    if (o.scatter != null) { const cells = []; gd.forEach((col, a) => col.forEach((s, b) => { if (s === o.scatter) cells.push([a, b]); })); const p = o.scat[Math.min(cells.length, 5)] || 0; if (p) { m += p; win.push({ cells, s: o.scatter, n: cells.length, p, scat: true }); } }
    return { m, win }; },
  spin() { return run(async () => { const b = bet(); if (!stake(b)) return; this.win = []; const gd = rigged(() => this.rand(), gd => this.score(gd).m > 1); this.grid = gd; let stop = 0;
    await tween(1.1 + o.cols * 0.25, k => { const s = Math.floor(clamp((k * (1.1 + o.cols * 0.25) - 0.8) / 0.25, 0, o.cols)); if (s !== stop) { stop = s; Sound.play('chip'); } else if (Math.random() < 0.4) Sound.play('tick'); this.paint(stop); });
    const r = this.score(gd); this.win = r.win; this.paint(); const best = r.win.slice().sort((a, b) => b.p - a.p)[0];
    settle(b * r.m, b, best ? (best.scat ? `${best.n} scatters!` : `${best.n} × ${o.syms[best.s].e || o.syms[best.s].t}${r.win.length > 1 ? ` and ${r.win.length - 1} more line${r.win.length > 2 ? 's' : ''}` : ''}.`) : 'No lines.'); }); } }, o); }
const SYMI = syms => syms.indexOf(weighted(syms));
const FF_PAY = [9, 14, 21, 54, 270, 1350];
defGame(gridSlot({ id: 'fruit', name: 'Fruit Frenzy', icon: '🍉', blurb: '3×3 video slot, 5 lines', color: '#15803d', title: 'FRUIT FRENZY', cols: 3, bg: ['#0b3d1f', '#03140a'],
  syms: [{ e: '🍒', w: 30 }, { e: '🍋', w: 25 }, { e: '🍊', w: 20 }, { e: '🍇', w: 14 }, { e: '🍉', w: 7 }, { e: '⭐', w: 4 }],
  lines: [[1, 1, 1], [0, 0, 0], [2, 2, 2], [0, 1, 2], [2, 1, 0]], pay: (s, n) => n === 3 ? FF_PAY[s] : 0,
  rules: 'Five lines: three rows and two diagonals. Your bet is split across them. Three in a line pays that line’s share times: 🍒 9× · 🍋 14× · 🍊 21× · 🍇 54× · 🍉 270× · ⭐ 1,350×.' }));
const PH_PAY = [[10, 25, 100], [10, 30, 125], [12, 40, 150], [25, 75, 300], [40, 125, 600], [75, 300, 2000]], PH_SCAT = { 3: 4, 4: 20, 5: 100 };
defGame(gridSlot({ id: 'pharaoh', name: "Pharaoh's Gold", icon: '👑', blurb: '5-reel, 10 lines, scatter wins', color: '#a16207', title: "PHARAOH'S GOLD", cols: 5, bg: ['#3a2a06', '#120c02'],
  syms: [{ t: 'Q', c: '#7ae0ff', w: 25 }, { t: 'K', c: '#ff7ab6', w: 22 }, { t: 'A', c: '#ffe08a', w: 20 }, { e: '🐍', w: 13 }, { e: '🪲', w: 10 }, { e: '👑', w: 6 }, { e: '👁️', w: 4 }], scatter: 6, scat: PH_SCAT,
  lines: [[1, 1, 1, 1, 1], [0, 0, 0, 0, 0], [2, 2, 2, 2, 2], [0, 1, 2, 1, 0], [2, 1, 0, 1, 2], [0, 0, 1, 2, 2], [2, 2, 1, 0, 0], [1, 0, 0, 0, 1], [1, 2, 2, 2, 1], [0, 1, 1, 1, 0]],
  pay: (s, n) => n >= 3 ? PH_PAY[s][n - 3] : 0,
  rules: 'Ten lines, your bet split across them. 3, 4 or 5 in a row from the left pay that line’s share times: Q 10/25/100 · K 10/30/125 · A 12/40/150 · 🐍 25/75/300 · 🪲 40/125/600 · 👑 75/300/2,000. 👁️ is a scatter: 3 anywhere pay 4× your whole bet, 4 pay 20×, 5 pay 100×.' }));
const BZ_PAY = [2.5, 5, 9, 15, 40];
defGame({ id: 'blazing', name: 'Blazing 7s', icon: '🔥', type: 'machine', blurb: '3 reels with wild multipliers',
  rules: 'Three of a kind on the line pays: 7 40× · BAR 15× · 🔔 9× · 🍋 5× · 🍒 2.5×. 💎 is wild: it stands in for any symbol and doubles the win (two of them quadruple it). Three 💎 pay 200×.',
  build(g) { cabinet(g, '#c2410c', { title: 'BLAZING 7s', win: [1.16, 0.6, 1.6] }); this.reels = [-0.38, 0, 0.38].map(x => makeReel(g, x, 1.6, 0.475 - 0.52));
    this.fl = [-0.6, 0.6].map(x => { const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: glowTex(), color: 0xff6a1a, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending })); s.position.set(x, 2.75, 0.5); s.scale.set(0.5, 0.7, 1); g.add(s); return s; }); },
  enter() { buildBets(); btn(ctl(), '🔥 SPIN', () => this.spin(), 'go'); msg('💎 is wild and doubles your win.'); },
  pay(r) { const w = r.filter(x => x === 5).length; if (w === 3) return [200, 'Three wild 💎!']; const s = r.filter(x => x !== 5); if (new Set(s).size !== 1) return [0, 'No match.'];
    return [BZ_PAY[s[0]] * Math.pow(2, w), `Three ${SYMS[s[0]].e}${w ? ` with ${w} wild${w > 1 ? 's' : ''} (×${Math.pow(2, w)})` : ''}!`]; },
  spin() { return run(async () => { const b = bet(); if (!stake(b)) return; const r = rigged(() => [0, 1, 2].map(() => SYMS.indexOf(weighted(SYMS))), r => this.pay(r)[0] > 1);
    await spinReels(this.reels, r); const [m, why] = this.pay(r); settle(b * m, b, why); }); },
  update() { if (this.fl) this.fl.forEach((s, i) => { s.scale.set(0.45 + Math.random() * 0.12, 0.6 + Math.random() * 0.2, 1); s.position.y = 2.75 + Math.sin(performance.now() / 120 + i) * 0.03; }); } });
const CHEST = [[0, 52], [0.5, 18], [1.5, 20], [3, 7.5], [10, 2.2], [50, 0.25]];
defGame({ id: 'chests', name: 'Treasure Chests', icon: '🧰', type: 'small', blurb: 'Pick one of five chests',
  rules: 'Five chests, one pick. Your chest pays what’s inside: nothing, 0.5×, 1.5×, 3×, 10× or the 50× treasure. The other chests open afterwards so you can see what you missed.',
  cam: [[0, 2.2, 2.6], [0, 1.05, 0]],
  build(g) { box(2.6, 0.9, 1.0, '#3b1d10', 0, 0.45, 0, g); box(2.7, 0.06, 1.1, GOLD(), 0, 0.93, 0, g); this.ch = [];
    for (let i = 0; i < 5; i++) { const x = -1.0 + i * 0.5, base = box(0.38, 0.22, 0.28, '#7a4a1e', x, 1.07, 0, g, { roughness: 0.6 }); box(0.4, 0.03, 0.3, GOLD(), x, 1.0, 0, g);
      const lid = new THREE.Group(); lid.position.set(x, 1.18, -0.14); g.add(lid); box(0.38, 0.1, 0.28, '#8a5a2e', 0, 0.05, 0.14, lid, { roughness: 0.6 }); box(0.06, 0.06, 0.03, GOLD(), 0, 0.02, 0.29, lid);
      const lab = plane(0.42, 0.16, textTex(String(i + 1), { w: 128, h: 48, size: 40, color: '#ffe9a8' }), x, 1.0, 0.16, g); this.ch.push({ lid, x, lab: null }); } },
  enter() { buildBets(); const c = ctl(); [1, 2, 3, 4, 5].forEach(i => btn(c, `🧰 Chest ${i}`, () => this.open(i - 1), i === 3 ? 'go' : '')); msg('Pick a chest.'); },
  async lid(i, open) { const l = this.ch[i].lid, a0 = l.rotation.x; await tween(0.35, k => l.rotation.x = lerp(a0, open ? -1.9 : 0, easeOut(k))); },
  showVal(i, v) { const C = this.ch[i]; if (C.lab) this.g.remove(C.lab); C.lab = plane(0.42, 0.2, textTex(v ? v + '×' : '✕', { w: 160, h: 76, size: 54, color: v >= 3 ? '#ffd34d' : v > 1 ? '#3ddc84' : v ? '#fff' : '#ff6b6b', bg: 'rgba(0,0,0,.6)' }), C.x, 1.5, 0.05, this.g); },
  open(i) { return run(async () => { this.ch.forEach((C, j) => { if (C.lab) { this.g.remove(C.lab); C.lab = null; } C.lid.rotation.x = 0; }); const b = bet(); if (!stake(b)) return;
    const v = rigged(() => pickW(CHEST), v => v > 1); Sound.play('click2'); await this.lid(i, true); this.showVal(i, v); if (v >= 3) burstAt(this.g.localToWorld(new THREE.Vector3(this.ch[i].x, 1.4, 0)), 0xffd34d);
    settle(b * v, b, v ? `Chest ${i + 1} held ${v}×.` : `Chest ${i + 1} was empty.`); await wait(0.4);
    for (let j = 0; j < 5; j++) if (j !== i) { this.lid(j, true); this.showVal(j, pickW(CHEST)); await wait(0.08); } }); } });
const BAL_Q = 0.2, BAL_MAX = 12; // each pump pops it one time in five
defGame({ id: 'balloon', name: 'Balloon Pop', icon: '🎈', type: 'machine', blurb: 'Pump it up, cash out before it pops',
  rules: 'Every pump makes the balloon bigger and your winnings 1.25× bigger (the first pump pays 1.2×). Each pump has a 1 in 5 chance of popping it, and then you lose your bet. Cash out any time, up to 12 pumps (13.97×).',
  cam: [[0, 2.0, 3.2], [0, 1.9, 0]],
  mult(n) { return n ? Math.round(0.96 * Math.pow(1.25, n) * 100) / 100 : 1; },
  build(g) { box(1.4, 1.0, 0.8, '#7b3fbf', 0, 0.5, 0, g, { metalness: 0.3, roughness: 0.4 }); box(1.5, 0.06, 0.9, GOLD(), 0, 1.02, 0, g); cyl(0.05, 0.05, 0.4, 10, '#ddd', 0, 1.25, 0, g, { metalness: 0.8 });
    this.bal = sph(0.22, '#e11d48', 0, 1.7, 0, g, { roughness: 0.25, emissive: '#5a0a1a', emissiveIntensity: 0.3 }); this.bal.scale.set(1, 1.15, 1); const knot = mesh(new THREE.ConeGeometry(0.04, 0.08, 10), mat('#e11d48'), 0, -0.24, 0, this.bal);
    const pump = new THREE.Group(); pump.position.set(0.55, 1.05, 0.15); g.add(pump); cyl(0.06, 0.06, 0.6, 12, '#333', 0, 0.3, 0, pump); this.handle = box(0.3, 0.05, 0.05, '#111', 0, 0.65, 0, pump);
    this.scr = screenTex(512, 160); plane(0.9, 0.28, this.scr, 0, 0.62, 0.41, g); this.n = 0; this.paint(); },
  paint(t) { drawScreen(this.scr, (c, w, h) => { c.fillStyle = '#120420'; c.fillRect(0, 0, w, h); c.fillStyle = t ? '#ff6b6b' : '#fff'; c.font = "400 92px 'Russo One', Impact"; c.textAlign = 'center'; c.textBaseline = 'middle'; c.fillText(t || this.mult(this.n).toFixed(2) + '×', w / 2, h / 2 + 4); }); },
  enter() { buildBets(); const c = ctl(); this.bGo = btn(c, '🎈 START', () => this.start(), 'go'); this.bPump = btn(c, '💨 PUMP', () => this.pump()); this.bCash = btn(c, '💰 Cash out', () => this.cash(), 'grn'); this.sync();
    msg(roundOpen && cur === this ? this.status() : 'Start, then pump.'); },
  status() { return `${this.n} pump${this.n === 1 ? '' : 's'} · ${this.mult(this.n).toFixed(2)}× · next pump ${this.mult(this.n + 1).toFixed(2)}×`; },
  sync() { const open = roundOpen && cur === this; this.bGo.disabled = open; this.bPump.disabled = !open; this.bCash.disabled = !open || !this.n; },
  size() { const s = 1 + this.n * 0.13; this.bal.scale.set(s, s * 1.15, s); this.bal.position.y = 1.7 + this.n * 0.035; },
  start() { return run(async () => { const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; this.n = 0; this.bal.visible = true; this.size(); this.paint(); msg(this.status()); }); },
  pump() { return run(async () => { Sound.play('rocket'); await tween(0.25, k => this.handle.position.y = 0.65 - Math.sin(k * Math.PI) * 0.25);
    if (!riggedStep(1 - BAL_Q)) { Sound.play('boom'); burstAt(this.bal.getWorldPosition(new THREE.Vector3()), 0xff2d55); this.bal.visible = false; this.paint('POP!'); setTimeout(() => { this.n = 0; this.size(); this.bal.visible = true; this.paint(); }, 1200);
      return settle(0, this.put, `It popped on pump ${this.n + 1}.`); }
    this.n++; const s0 = this.bal.scale.x; this.size(); const s1 = this.bal.scale.x; await tween(0.15, k => { const s = lerp(s0, s1, k); this.bal.scale.set(s, s * 1.15, s); }); this.paint(); Sound.play('ding');
    if (this.n >= BAL_MAX) return this.cash(true); msg(this.status(), 'win'); }); },
  cash(auto) { const go = async () => { const m = this.mult(this.n); settle(this.put * m, this.put, auto ? 'As big as it gets!' : `Cashed out at ${m.toFixed(2)}×.`); this.n = 0; this.size(); this.paint(); };
    return auto ? go() : run(go); } });
const CHK = { easy: 0.1, medium: 0.2, hard: 0.35 }, CHK_LANES = 8;
defGame({ id: 'chicken', name: 'Chicken Crossing', icon: '🐔', type: 'table', blurb: 'Cross the road, lane by lane',
  rules: 'Pick how busy the road is, then cross one lane at a time. Every lane you make it across raises your winnings. Get hit and you lose your bet. Cash out any time. Easy: a car in 1 lane out of 10 · Medium: 1 in 5 · Hard: about 1 in 3. The busier the road, the more each lane pays.',
  cam: [[0, 3.0, 2.6], [0, 0.95, 0]],
  mult(n, lv = this.lv) { return n ? Math.round(0.97 / Math.pow(1 - CHK[lv], n) * 100) / 100 : 1; },
  build(g) { box(3.9, 0.9, 2.1, '#2a2a2a', 0, 0.45, 0, g); const road = canvasTex(1024, 512, (c, w, h) => { c.fillStyle = '#3a3a40'; c.fillRect(0, 0, w, h); c.fillStyle = '#3d7a2a'; c.fillRect(0, 0, 96, h); c.fillRect(w - 96, 0, 96, h);
      c.strokeStyle = '#f5f5f5'; c.lineWidth = 6; c.setLineDash([30, 26]); for (let i = 1; i < CHK_LANES; i++) { const x = 96 + i * (w - 192) / CHK_LANES; c.beginPath(); c.moveTo(x, 0); c.lineTo(x, h); c.stroke(); } });
    const p = plane(3.8, 2.0, road, 0, 0.91, 0, g, false); p.rotation.x = -Math.PI / 2; this.lx = i => -1.9 + (96 + (i + 0.5) * (1024 - 192) / CHK_LANES) / 1024 * 3.8;
    this.labels = []; this.chick = new THREE.Group(); g.add(this.chick); sph(0.09, '#fff', 0, 0.09, 0, this.chick); sph(0.06, '#fff', 0.06, 0.18, 0, this.chick); box(0.04, 0.03, 0.03, '#f59e0b', 0.12, 0.18, 0, this.chick); box(0.02, 0.05, 0.02, '#dc2626', 0.06, 0.25, 0, this.chick);
    this.car = new THREE.Group(); g.add(this.car); box(0.3, 0.12, 0.5, '#2563eb', 0, 0.08, 0, this.car); box(0.26, 0.1, 0.26, '#93c5fd', 0, 0.18, -0.02, this.car); this.car.visible = false; this.lv = this.lv || 'medium'; this.home(); this.marks(); },
  home() { this.n = 0; this.chick.position.set(-1.72, 0.93, 0); this.chick.rotation.set(0, 0, 0); this.chick.scale.set(1, 1, 1); },
  marks() { this.labels.forEach(l => this.g.remove(l)); this.labels = []; for (let i = 0; i < CHK_LANES; i++) { const l = plane(0.36, 0.14, textTex(this.mult(i + 1).toFixed(2) + '×', { w: 192, h: 72, size: 40, color: '#ffe9a8', bg: 'rgba(0,0,0,.55)' }), this.lx(i), 0.93, 0.85, this.g, false); l.rotation.x = -Math.PI / 2; this.labels.push(l); } },
  enter() { buildBets(); const c = ctl(); this.lg = group(c, [['easy', 'Easy'], ['medium', 'Medium'], ['hard', 'Hard']], this.lv, v => { this.lv = v; this.marks(); }); this.bGo = btn(c, '🐔 START', () => this.start(), 'go');
    this.bStep = btn(c, '➡ Cross a lane', () => this.step()); this.bCash = btn(c, '💰 Cash out', () => this.cash(), 'grn'); this.sync(); msg(roundOpen && cur === this ? this.status() : 'Pick the traffic and start.'); },
  status() { return `${this.n} lane${this.n === 1 ? '' : 's'} crossed · ${this.mult(this.n).toFixed(2)}× · next ${this.mult(this.n + 1).toFixed(2)}×`; },
  sync() { const open = roundOpen && cur === this; this.bGo.disabled = open; this.bStep.disabled = !open; this.bCash.disabled = !open || !this.n; },
  start() { return run(async () => { const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; this.home(); msg(this.status()); }); },
  step() { return run(async () => { const i = this.n, ok = riggedStep(1 - CHK[this.lv]), x0 = this.chick.position.x, x1 = this.lx(i);
    await tween(0.3, k => { this.chick.position.x = lerp(x0, x1, k); this.chick.position.y = 0.93 + Math.sin(k * Math.PI) * 0.12; }); Sound.play('click');
    if (!ok) { const car = this.car; car.visible = true; car.position.set(x1, 0.93, -1.3); Sound.play('rocket'); await tween(0.35, k => car.position.z = lerp(-1.3, 1.3, k)); car.visible = false; Sound.play('boom'); this.chick.scale.set(1.4, 0.15, 1.4);
      setTimeout(() => this.home(), 1000); return settle(0, this.put, `Splat in lane ${i + 1}.`); }
    this.n++; Sound.play('ding'); if (this.n >= CHK_LANES) return this.cash(true); msg(this.status(), 'win'); }); },
  cash(auto) { const go = async () => { const m = this.mult(this.n); settle(this.put * m, this.put, auto ? 'Made it all the way across!' : `Cashed out after ${this.n} lane${this.n === 1 ? '' : 's'}.`); await wait(0.6); this.home(); };
    return auto ? go() : run(go); } });
const PEN = { low: { p: 0.6, m: 1.6, t: 'Low corner' }, top: { p: 0.4, m: 2.4, t: 'Top corner' }, panenka: { p: 0.3, m: 3.2, t: 'Panenka (chip down the middle)' } };
defGame({ id: 'penalty', name: 'Penalty Shootout', icon: '⚽', type: 'table', blurb: 'Beat the keeper',
  rules: 'Pick your shot. Low corner: scores 6 times in 10, pays 1.6× · Top corner: 4 in 10, pays 2.4× · Panenka down the middle: 3 in 10, pays 3.2×. Left or right is up to you.',
  cam: [[0, 1.7, 3.2], [0, 0.9, -0.9]],
  build(g) { box(3.6, 0.04, 2.6, '#2f7a2a', 0, 0.02, 0, g, { roughness: 1 }); for (let i = 0; i < 6; i++) box(3.6, 0.005, 0.22, '#3a8a32', 0, 0.045, -1.1 + i * 0.44, g);
    for (const s of [-1, 1]) cyl(0.04, 0.04, 1.1, 10, '#fff', s * 1.25, 0.57, -1.1, g); const bar = cyl(0.04, 0.04, 2.54, 10, '#fff', 0, 1.12, -1.1, g); bar.rotation.z = Math.PI / 2;
    const net = new THREE.Mesh(new THREE.PlaneGeometry(2.5, 1.1, 20, 10), new THREE.MeshBasicMaterial({ color: 0xffffff, wireframe: true, transparent: true, opacity: 0.35 })); net.position.set(0, 0.57, -1.3); g.add(net);
    const k = new THREE.Group(); k.position.set(0, 0.05, -1.0); g.add(k); this.keeper = k; box(0.26, 0.42, 0.14, '#facc15', 0, 0.62, 0, k); sph(0.1, '#e8c49a', 0, 0.93, 0, k); box(0.08, 0.36, 0.08, '#111', -0.07, 0.2, 0, k); box(0.08, 0.36, 0.08, '#111', 0.07, 0.2, 0, k);
    for (const s of [-1, 1]) box(0.32, 0.07, 0.07, '#facc15', s * 0.26, 0.78, 0, k);
    this.ball = sph(0.08, '#f5f5f5', 0, 0.1, 0.9, g, { roughness: 0.4 }); this.shot = this.shot || 'low'; this.side = this.side || 'L'; },
  enter() { buildBets(); const c = ctl(); group(c, Object.entries(PEN).map(([k, v]) => [k, `${v.t.split(' (')[0]} ${v.m}×`]), this.shot, v => this.shot = v); group(c, [['L', '⬅ Left'], ['R', 'Right ➡']], this.side, v => this.side = v);
    btn(c, '⚽ SHOOT', () => this.kick(), 'go'); msg('Pick your shot.'); },
  kick() { return run(async () => { const b = bet(); if (!stake(b)) return; const S = PEN[this.shot], goal = Math.random() < S.p * (1 - HOUSE_TILT), sx = this.shot === 'panenka' ? 0 : this.side === 'L' ? -0.95 : 0.95, sy = this.shot === 'top' ? 0.95 : this.shot === 'panenka' ? 0.7 : 0.18;
    const dive = goal ? (this.shot === 'panenka' ? pick([-1, 1]) : -Math.sign(sx) || 1) : (this.shot === 'panenka' ? 0 : Math.sign(sx)), K = this.keeper, B = this.ball;
    Sound.play('click2'); await wait(0.2); const kx = dive * 0.8, ky = this.shot === 'top' ? 0.35 : 0;
    await tween(0.55, k => { const e = easeOut(k); B.position.set(lerp(0, goal ? sx : sx * 0.85, e), 0.1 + (goal ? sy - 0.1 : sy * 0.9 - 0.1) * e + Math.sin(k * Math.PI) * (this.shot === 'panenka' ? 0.4 : 0.15), lerp(0.9, goal ? -1.2 : -0.95, e));
      K.position.x = lerp(0, kx, Math.min(1, k * 1.6)); K.rotation.z = -dive * Math.min(1, k * 1.6) * 1.1; K.position.y = 0.05 + ky * Math.sin(Math.min(1, k * 1.6) * Math.PI / 2); });
    if (!goal) { Sound.play('lose'); await tween(0.4, k => { B.position.z = lerp(-0.95, 0.2, k); B.position.y = 0.1 + Math.sin(k * Math.PI) * 0.3; }); } else { Sound.play('big'); burstAt(B.getWorldPosition(new THREE.Vector3()), 0xffffff); }
    settle(goal ? b * S.m : 0, b, goal ? 'GOAL!' : 'Saved!'); await wait(0.5); B.position.set(0, 0.1, 0.9); K.position.set(0, 0.05, -1.0); K.rotation.z = 0; }); } });
const DARTS = [[0, 70.2, 'single'], [1.5, 18, 'double'], [3, 8, 'treble'], [8, 3, 'outer bull'], [25, 0.8, 'bullseye']];
defGame({ id: 'darts', name: 'Darts', icon: '🎯', type: 'machine', blurb: 'Hit the rings, hit the bull',
  rules: 'Throw a dart. Where it lands pays: bullseye 25× · outer bull 8× · treble ring 3× · double ring (the outer edge) 1.5×. Anywhere else misses.',
  cam: [[0, 1.7, 3.0], [0, 1.65, 0]],
  build(g) { box(1.6, 2.6, 0.12, '#1c0d07', 0, 1.3, -0.1, g); const R = 0.6, tex = canvasTex(1024, 1024, (c, w) => { const K = w / 2 / 0.62; c.translate(w / 2, w / 2); c.fillStyle = '#111'; c.beginPath(); c.arc(0, 0, 0.62 * K, 0, 7); c.fill();
      for (let i = 0; i < 20; i++) { const a0 = (i - 0.5) * Math.PI / 10, a1 = a0 + Math.PI / 10, ring = (r0, r1, col) => { c.beginPath(); c.arc(0, 0, r1 * K, a0, a1); c.arc(0, 0, r0 * K, a1, a0, true); c.closePath(); c.fillStyle = col; c.fill(); };
        ring(0.07, 0.6, i % 2 ? '#f1e6c8' : '#141414'); ring(0.33, 0.36, i % 2 ? '#1a7a3a' : '#b4142a'); ring(0.56, 0.6, i % 2 ? '#1a7a3a' : '#b4142a'); }
      c.fillStyle = '#1a7a3a'; c.beginPath(); c.arc(0, 0, 0.07 * K, 0, 7); c.fill(); c.fillStyle = '#b4142a'; c.beginPath(); c.arc(0, 0, 0.03 * K, 0, 7); c.fill(); });
    const board = new THREE.Mesh(new THREE.CircleGeometry(R * 0.62 / 0.6, 64), new THREE.MeshStandardMaterial({ map: tex, roughness: 0.8 })); board.position.set(0, 1.65, 0); g.add(board); this.R = R; this.darts = []; },
  enter() { buildBets(); btn(ctl(), '🎯 THROW', () => this.throw(), 'go'); msg('Aim for the bull.'); },
  spot(kind) { const R = this.R, a = rand(0, Math.PI * 2), r = { bullseye: rand(0, 0.025), 'outer bull': rand(0.035, 0.065), treble: rand(0.335, 0.355), double: rand(0.565, 0.595), single: Math.random() < 0.15 ? rand(0.63, 0.75) : pick([rand(0.09, 0.32), rand(0.37, 0.55)]) }[kind];
    return [Math.cos(a) * r * R / 0.6, 1.65 + Math.sin(a) * r * R / 0.6]; },
  throw() { return run(async () => { const b = bet(); if (!stake(b)) return; this.darts.forEach(d => this.g.remove(d)); this.darts = [];
    const hit = rigged(() => weighted(DARTS.map(([m, w, k]) => ({ m, w, k }))), h => h.m > 1), [x, y] = this.spot(hit.k);
    const d = new THREE.Group(); this.g.add(d); this.darts.push(d); const shaft = cyl(0.008, 0.008, 0.22, 6, '#ddd', 0, 0, 0.11, d, { metalness: 0.8 }); shaft.rotation.x = Math.PI / 2; box(0.06, 0.002, 0.06, '#e11d48', 0, 0, 0.2, d).rotation.z = 0.78;
    Sound.play('rocket'); await tween(0.4, k => { d.position.set(lerp(0.2, x, k), lerp(1.4, y, k) + Math.sin(k * Math.PI) * 0.15, lerp(2.2, 0.01, k)); }); Sound.play('chip');
    settle(b * hit.m, b, hit.m ? `${hit.k[0].toUpperCase() + hit.k.slice(1)}!` : x * x + (y - 1.65) * (y - 1.65) > this.R * this.R ? 'Off the board.' : 'Just a single.'); }); } });
const BINGO_PAY = { 1: 2.2, 2: 7, 3: 25, 4: 80 }, BINGO_BALLS = 35;
defGame({ id: 'bingo', name: 'Bingo Blitz', icon: '🅱️', type: 'machine', blurb: '35 balls, how many lines?',
  rules: 'You get a new 5×5 card each game (the middle is free). 35 of the 75 balls are drawn. Complete lines across, down or corner to corner: 1 line pays 2.2× · 2 lines 7× · 3 lines 25× · 4 or more 80×.',
  build(g) { const { tex } = screenMachine(g, '#be185d', 'BINGO BLITZ', { w: 1.8, sw: 1.6, sh: 1.1, sy: 1.62 }); this.scr = tex; this.newCard(); this.marks = new Set(); this.last = null; this.paint(); },
  newCard() { this.card = [0, 1, 2, 3, 4].map(c => shuffle([...Array(15)].map((_, i) => c * 15 + i + 1)).slice(0, 5)); },
  lines(m) { const on = (c, r) => (c === 2 && r === 2) || m.has(this.card[c][r]), L = []; for (let r = 0; r < 5; r++) if ([0, 1, 2, 3, 4].every(c => on(c, r))) L.push([0, 1, 2, 3, 4].map(c => [c, r]));
    for (let c = 0; c < 5; c++) if ([0, 1, 2, 3, 4].every(r => on(c, r))) L.push([0, 1, 2, 3, 4].map(r => [c, r])); if ([0, 1, 2, 3, 4].every(i => on(i, i))) L.push([0, 1, 2, 3, 4].map(i => [i, i])); if ([0, 1, 2, 3, 4].every(i => on(i, 4 - i))) L.push([0, 1, 2, 3, 4].map(i => [i, 4 - i])); return L; },
  paint(L = []) { drawScreen(this.scr, (c, w, h) => { c.fillStyle = '#2a0614'; c.fillRect(0, 0, w, h); const cs = (h - 40) / 6, x0 = 30, y0 = 20 + cs; c.textAlign = 'center'; c.textBaseline = 'middle';
    'BINGO'.split('').forEach((t, i) => { c.fillStyle = ['#f43f5e', '#f59e0b', '#22c55e', '#3b82f6', '#a855f7'][i]; c.font = `400 ${cs * 0.7}px 'Russo One', Impact`; c.fillText(t, x0 + i * cs + cs / 2, 20 + cs / 2); });
    const lit = new Set(L.flat().map(([a, b]) => a + ',' + b));
    for (let a = 0; a < 5; a++) for (let b = 0; b < 5; b++) { const free = a === 2 && b === 2, n = this.card[a][b], on = free || this.marks.has(n); c.fillStyle = lit.has(a + ',' + b) ? '#facc15' : on ? '#f472b6' : '#fdf2f8'; rr(c, x0 + a * cs + 3, y0 + b * cs + 3, cs - 6, cs - 6, 10); c.fill();
      c.fillStyle = '#2a0614'; c.font = `700 ${cs * (free ? 0.3 : 0.42)}px 'Barlow', Arial`; c.fillText(free ? 'FREE' : n, x0 + a * cs + cs / 2, y0 + b * cs + cs / 2 + 2); }
    const rx = x0 + 5 * cs + 30, rw = w - rx - 20; c.fillStyle = '#fff'; c.font = "700 28px 'Barlow', Arial"; c.fillText(`BALLS ${this.marks.drawn || 0} / ${BINGO_BALLS}`, rx + rw / 2, 50);
    if (this.last) { c.fillStyle = '#fff'; c.beginPath(); c.arc(rx + rw / 2, h / 2, Math.min(rw, h) * 0.28, 0, 7); c.fill(); c.fillStyle = '#be185d'; c.font = `400 ${Math.min(rw, h) * 0.28}px 'Russo One', Impact`; c.fillText(this.last, rx + rw / 2, h / 2 + 4); }
    c.fillStyle = '#ffe08a'; c.font = "700 26px 'Barlow', Arial"; c.fillText(L.length ? `${L.length} LINE${L.length > 1 ? 'S' : ''}` : '', rx + rw / 2, h - 50); }); },
  enter() { buildBets(); const c = ctl(); btn(c, '🅱️ PLAY', () => this.play(), 'go'); msg('A new card and 35 balls every game.'); },
  play() { return run(async () => { const b = bet(); if (!stake(b)) return; this.newCard(); this.marks = new Set(); this.marks.drawn = 0; this.last = null; this.paint();
    const balls = rigged(() => shuffle([...Array(75)].map((_, i) => i + 1)).slice(0, BINGO_BALLS), bs => this.lines(new Set(bs)).length > 0);
    for (const n of balls) { await wait(0.07); this.marks.add(n); this.marks.drawn++; this.last = n; const on = this.card.some(col => col.includes(n)); if (on) Sound.play('ding'); else if (this.marks.drawn % 3 === 0) Sound.play('tick'); this.paint(this.lines(this.marks)); }
    const L = this.lines(this.marks).length, m = BINGO_PAY[Math.min(L, 4)] || 0; settle(b * m, b, L ? `${L} line${L > 1 ? 's' : ''}!` : 'No lines this time.'); }); } });
const BOWL = [[4, 18, 10], [1.5, 10, 9], [1, 8, 8], [0, 64, -1]]; // [pays, weight, pins down (-1 = 0 to 7)]
defGame({ id: 'bowling', name: 'Lucky Bowling', icon: '🎳', type: 'track', blurb: 'One ball, ten pins',
  rules: 'One roll. A strike pays 4× · 9 pins pay 1.5× · 8 pins give your bet back. Fewer than 8 loses.',
  cam: [[-4.6, 1.6, 1.4], [1.5, 0.4, 0]],
  build(g) { box(7.8, 0.3, 1.6, '#2a160c', 0, 0.15, 0, g); const lane = canvasTex(1024, 128, (c, w, h) => { for (let i = 0; i < 24; i++) { c.fillStyle = i % 2 ? '#d9a86a' : '#cf9c5c'; c.fillRect(0, i * h / 24, w, h / 24); } c.fillStyle = '#7a3a1a'; for (let i = 0; i < 7; i++) { c.beginPath(); c.moveTo(250, 20 + i * 14); c.lineTo(280, 26 + i * 14); c.lineTo(250, 32 + i * 14); c.fill(); } });
    const L = plane(7.4, 1.0, lane, 0, 0.31, 0, g, false); L.rotation.x = -Math.PI / 2; for (const s of [-1, 1]) box(7.4, 0.08, 0.2, '#333', 0, 0.3, s * 0.62, g);
    this.pins = []; const rows = [[0], [-1, 1], [-2, 0, 2], [-3, -1, 1, 3]]; rows.forEach((r, i) => r.forEach(z => { const p = new THREE.Group(); p.position.set(2.6 + i * 0.22, 0.32, z * 0.12); g.add(p); cyl(0.04, 0.05, 0.3, 12, '#f5f5f5', 0, 0.15, 0, p); cyl(0.045, 0.045, 0.03, 12, '#d0283a', 0, 0.22, 0, p); sph(0.04, '#f5f5f5', 0, 0.31, 0, p); p.userData.home = p.position.clone(); this.pins.push(p); }));
    this.ball = sph(0.11, '#1e3a8a', -3.4, 0.43, 0, g, { roughness: 0.15, metalness: 0.3 }); },
  reset() { this.pins.forEach(p => { p.position.copy(p.userData.home); p.rotation.set(0, 0, 0); }); this.ball.position.set(-3.4, 0.43, 0); },
  enter() { buildBets(); btn(ctl(), '🎳 BOWL', () => this.roll(), 'go'); msg('Strike pays 4×.'); },
  roll() { return run(async () => { this.reset(); const b = bet(); if (!stake(b)) return; const o = rigged(() => weighted(BOWL.map(([m, w, n]) => ({ m, w, n }))), o => o.m > 1), down = o.n >= 0 ? o.n : randi(0, 7);
    const order = shuffle(this.pins.map((_, i) => i)), fall = new Set(order.slice(0, down)), aimZ = down >= 8 ? rand(-0.05, 0.05) : down === 0 ? pick([-0.5, 0.5]) : rand(-0.3, 0.3); Sound.play('roll');
    await tween(1.6, k => { this.ball.position.set(lerp(-3.4, 3.4, k), 0.43, lerp(0, aimZ, k)); this.ball.rotation.z = -k * 20; });
    Sound.play('boom'); await tween(0.5, k => this.pins.forEach((p, i) => { if (!fall.has(i)) return; const d = p.userData.home, dir = (i % 3) - 1; p.rotation.z = -k * 1.5; p.rotation.x = dir * k * 0.8; p.position.set(d.x + k * 0.25, d.y, d.z + dir * k * 0.15); }));
    settle(b * o.m, b, down === 10 ? 'STRIKE!' : `${down} pin${down === 1 ? '' : 's'} down.`); }); } });
const RPS = ['rock', 'paper', 'scissors'], RPS_E = { rock: '✊', paper: '✋', scissors: '✌️' };
defGame({ id: 'rps', name: 'Rock Paper Scissors', icon: '✊', type: 'small', blurb: 'Beat the dealer’s hand',
  rules: 'Pick rock, paper or scissors against the dealer. Win and it pays 1.92×. A draw gives your bet back.',
  cam: [[0, 2.1, 2.3], [0, 1.25, 0]],
  build(g) { smallTable(g, '#4c1d95'); this.a = plane(0.45, 0.45, textTex('✊', { w: 256, h: 256, size: 190, font: '190px serif' }), -0.3, 1.45, 0, g); this.b = plane(0.45, 0.45, textTex('✊', { w: 256, h: 256, size: 190, font: '190px serif' }), 0.3, 1.45, 0, g);
    plane(0.4, 0.1, textTex('YOU', { w: 256, h: 64, size: 44 }), -0.3, 1.15, 0, g); plane(0.4, 0.1, textTex('DEALER', { w: 256, h: 64, size: 44 }), 0.3, 1.15, 0, g); this.choice = this.choice || 'rock'; },
  show(m, k) { m.material.map = textTex(RPS_E[k], { w: 256, h: 256, size: 190, font: '190px serif' }); m.material.needsUpdate = true; },
  enter() { buildBets(); const c = ctl(); group(c, RPS.map(k => [k, RPS_E[k] + ' ' + k[0].toUpperCase() + k.slice(1)]), this.choice, v => this.choice = v); btn(c, 'SHOOT!', () => this.play(), 'go'); msg('Rock, paper or scissors?'); },
  play() { return run(async () => { const b = bet(); if (!stake(b)) return; const beats = (x, y) => (RPS.indexOf(x) + 2) % 3 === RPS.indexOf(y), d = rigged(() => pick(RPS), d => beats(this.choice, d));
    this.show(this.a, 'rock'); this.show(this.b, 'rock'); for (let i = 0; i < 3; i++) { Sound.play('click2'); await tween(0.22, k => { this.a.position.y = this.b.position.y = 1.45 + Math.sin(k * Math.PI) * 0.12; }); }
    this.show(this.a, this.choice); this.show(this.b, d); const s = `${RPS_E[this.choice]} vs ${RPS_E[d]}.`;
    if (d === this.choice) return settle(b, b, s + ' A draw.'); settle(beats(this.choice, d) ? b * 1.92 : 0, b, s); }); } });
const SAFE = [[0, 47.8], [0.1, 20], [0.25, 12], [0.5, 12], [1, 7], [3, 2.5], [10, 0.6]];
defGame({ id: 'safe', name: 'Safe Cracker', icon: '🔐', type: 'machine', blurb: 'Crack three of nine safes',
  rules: 'Nine safes. Crack any three: each holds nothing, 0.1×, 0.25×, 0.5×, 1×, 3× or 10× your bet, and you win the three added together.',
  cam: [[0, 1.9, 3.0], [0, 1.65, 0]],
  build(g) { box(2.0, 2.6, 0.5, '#3a3f47', 0, 1.3, -0.15, g, { metalness: 0.6, roughness: 0.4 }); this.doors = []; this.labs = [];
    for (let i = 0; i < 9; i++) { const x = -0.6 + (i % 3) * 0.6, y = 2.2 - Math.floor(i / 3) * 0.62, d = new THREE.Group(); d.position.set(x - 0.25, y, 0.11); g.add(d);
      box(0.5, 0.52, 0.06, '#6b7280', 0.25, 0, 0, d, { metalness: 0.8, roughness: 0.3 }); cyl(0.09, 0.09, 0.04, 20, '#d1d5db', 0.25, 0, 0.05, d, { metalness: 0.9 }).rotation.x = Math.PI / 2; plane(0.14, 0.1, textTex(String(i + 1), { w: 64, h: 48, size: 34, color: '#111' }), 0.25, 0.18, 0.035, d);
      this.doors.push(d); } plane(1.6, 0.3, textTex('SAFE CRACKER', { w: 640, h: 120, size: 76, color: '#ffe9a8', glow: '#ffb02e' }), 0, 2.78, 0.11, g); },
  enter() { buildBets(); const c = ctl(); this.bGo = btn(c, '🔐 START', () => this.start(), 'go'); const grid = el('div', 'grid', null, c); grid.style.gridTemplateColumns = 'repeat(3, 56px)';
    this.cells = [...Array(9)].map((_, i) => { const b = el('button', 'cell', String(i + 1), grid); b.style.height = '40px'; b.onclick = () => this.crack(i); return b; }); this.sync(); msg(roundOpen && cur === this ? this.status() : 'Start, then crack three safes.'); },
  status() { return `${this.picked.length} of 3 cracked · ${+this.sum.toFixed(2)}× so far`; },
  sync() { const open = roundOpen && cur === this; this.bGo.disabled = open; if (this.cells) this.cells.forEach((b, i) => { b.disabled = !open || (this.picked && this.picked.includes(i)); b.className = 'cell' + (this.picked && this.picked.includes(i) ? ' hit' : ''); }); },
  reset3d() { this.doors.forEach(d => d.rotation.y = 0); this.labs.forEach(l => this.g.remove(l)); this.labs = []; },
  async open(i, v, dim) { const d = this.doors[i]; await tween(0.3, k => d.rotation.y = -k * 1.9); const x = -0.6 + (i % 3) * 0.6, y = 2.2 - Math.floor(i / 3) * 0.62;
    this.labs.push(plane(0.42, 0.22, textTex(v ? v + '×' : '✕', { w: 160, h: 84, size: 56, color: dim ? 'rgba(255,255,255,.45)' : v >= 1 ? '#ffd34d' : v ? '#3ddc84' : '#ff6b6b', bg: 'rgba(0,0,0,.65)' }), x, y, 0.06, this.g)); },
  start() { return run(async () => { this.reset3d(); const b = bet(); if (!stake(b)) return; roundOpen = true; this.put = b; this.picked = []; this.sum = 0;
    this.vals = rigged(() => [pickW(SAFE), pickW(SAFE), pickW(SAFE)], v => v[0] + v[1] + v[2] > 1); msg(this.status()); }); },
  crack(i) { if (!roundOpen || cur !== this || this.picked.includes(i)) return; return run(async () => { const v = this.vals[this.picked.length]; this.picked.push(i); this.sum += v; Sound.play('click2'); await this.open(i, v); if (v >= 1) Sound.play('coin');
    if (this.picked.length < 3) { msg(this.status(), v ? 'win' : 'info'); return; }
    for (let j = 0; j < 9; j++) if (!this.picked.includes(j)) { this.open(j, pickW(SAFE), true); await wait(0.05); } settle(this.put * this.sum, this.put, `Three safes: ${+this.sum.toFixed(2)}×.`); }); } });
defGame({ id: 'fantan', name: 'Fan Tan', icon: '🥢', type: 'table', blurb: 'Count the beads by fours',
  rules: 'A handful of beads goes under the bowl. The croupier takes them away four at a time. Bet on what’s left at the end, 1, 2, 3 or 4. The right number pays 3.85×.',
  build(g) { feltTable(g, 3.0, 1.9, '#1a4a3a'); [1, 2, 3, 4].forEach((n, i) => feltText(g, String(n), -1.05 + i * 0.7, 0.66, 0.36, 0.3, { size: 120, border: 'rgba(255,240,200,.7)' })); feltText(g, 'FAN TAN', 0, -0.72, 1.2, 0.2);
    this.beads = [...Array(60)].map(() => { const b = sph(0.035, '#f8fafc', 0, 1.0, 0, g, { roughness: 0.3 }); b.visible = false; return b; });
    this.bowl = mesh(new THREE.SphereGeometry(0.35, 28, 14, 0, Math.PI * 2, 0, Math.PI / 2), mat('#b45309', { roughness: 0.35, metalness: 0.4 }), 0, 0.97, 0, g); this.bowl.material.side = THREE.DoubleSide; this.choice = this.choice || 1; },
  enter() { buildBets(); const c = ctl(); group(c, [1, 2, 3, 4].map(n => [n, `${n} · 3.85×`]), this.choice, v => this.choice = +v); btn(c, '🥢 REVEAL', () => this.play(), 'go'); msg('Pick 1, 2, 3 or 4.'); },
  play() { return run(async () => { const b = bet(); if (!stake(b)) return; const n = rigged(() => randi(24, 60), n => (n % 4 || 4) === this.choice), res = n % 4 || 4;
    const spots = []; for (let i = 0; i < n; i++) { const a = rand(0, Math.PI * 2), r = Math.sqrt(Math.random()) * 0.28; spots.push([Math.cos(a) * r, Math.sin(a) * r * 0.8]); }
    this.beads.forEach((bd, i) => { bd.visible = i < n; if (i < n) bd.position.set(spots[i][0], 0.995, spots[i][1] - 0.1); });
    this.bowl.position.set(0, 0.97, -0.1); await tween(0.5, k => { this.bowl.position.y = 0.97 + k * 0.7; this.bowl.position.x = k * 1.0; }); Sound.play('chip');
    let left = n; while (left > 4) { await wait(left > 16 ? 0.08 : 0.22); for (let j = 0; j < 4; j++) { const bd = this.beads[--left]; bd.visible = false; } Sound.play('tick'); msg(`${left} beads left…`); }
    await wait(0.3); settle(res === this.choice ? b * 3.85 : 0, b, `${n} beads: ${res} left over.`); await wait(0.4); await tween(0.4, k => { this.bowl.position.y = 1.67 - k * 0.7; this.bowl.position.x = 1.0 - k; }); this.beads.forEach(bd => bd.visible = false); }); } });
let _glow = null;
function glowTex() { return _glow || (_glow = canvasTex(64, 64, (g) => { const gr = g.createRadialGradient(32, 32, 0, 32, 32, 32); gr.addColorStop(0, 'rgba(255,255,255,1)'); gr.addColorStop(0.4, 'rgba(255,255,255,.45)'); gr.addColorStop(1, 'rgba(255,255,255,0)'); g.fillStyle = gr; g.fillRect(0, 0, 64, 64); })); }
const FX = [];
function burstAt(p, color) { for (let i = 0; i < 18; i++) { const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: glowTex(), color, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending })); s.position.copy(p); s.scale.setScalar(0.4); scene.add(s);
  FX.push({ s, v: new THREE.Vector3(rand(-2, 2), rand(0.5, 3), rand(-2, 2)), life: 0.8, max: 0.8 }); } }
function runFx(dt) { for (let i = FX.length - 1; i >= 0; i--) { const f = FX[i]; f.life -= dt; f.s.position.addScaledVector(f.v, dt); f.v.y -= dt * 3; f.s.material.opacity = f.life / f.max; f.s.scale.setScalar(0.4 + (1 - f.life / f.max) * 0.6); if (f.life <= 0) { scene.remove(f.s); f.s.material.dispose(); FX.splice(i, 1); } } }
const HALL = { x: 43, z0: -27, z1: 54, h: 8.5 }; // 1.1: bigger, for 44 games
const LIGHTS = [];
function buildHall() {
  const W = HALL.x * 2, D = HALL.z1 - HALL.z0, cz = (HALL.z0 + HALL.z1) / 2;
  const carpet = canvasTex(256, 256, (g, w) => { g.fillStyle = '#5a0d16'; g.fillRect(0, 0, w, w); g.strokeStyle = '#b8862a'; g.lineWidth = 5; g.beginPath(); g.moveTo(w / 2, 10); g.lineTo(w - 10, w / 2); g.lineTo(w / 2, w - 10); g.lineTo(10, w / 2); g.closePath(); g.stroke();
    g.fillStyle = '#7a1422'; g.beginPath(); g.arc(w / 2, w / 2, 40, 0, 7); g.fill(); g.fillStyle = '#d9a830'; for (const [x, y] of [[0, 0], [w, 0], [0, w], [w, w]]) { g.beginPath(); g.arc(x, y, 18, 0, 7); g.fill(); } g.fillStyle = '#3a060c'; g.beginPath(); g.arc(w / 2, w / 2, 14, 0, 7); g.fill(); });
  carpet.wrapS = carpet.wrapT = THREE.RepeatWrapping; carpet.repeat.set(W / 2.5, D / 2.5);
  const floor = new THREE.Mesh(new THREE.PlaneGeometry(W, D), new THREE.MeshStandardMaterial({ map: carpet, roughness: 0.95 })); floor.rotation.x = -Math.PI / 2; floor.position.z = cz; floor.receiveShadow = true; scene.add(floor);
  const paper = canvasTex(256, 512, (g, w, h) => { g.fillStyle = '#3a0a12'; g.fillRect(0, 0, w, h); for (let x = 0; x < w; x += 64) { g.fillStyle = '#2c060c'; g.fillRect(x, 0, 30, h); } g.fillStyle = 'rgba(217,168,48,.25)'; for (let y = 32; y < h; y += 96) for (let x = 47; x < w; x += 64) { g.beginPath(); g.arc(x, y, 7, 0, 7); g.fill(); } });
  paper.wrapS = paper.wrapT = THREE.RepeatWrapping;
  const wall = (len, x, z, ry) => { const t = paper.clone(); t.needsUpdate = true; t.repeat.set(len / 3, 2); const m = new THREE.Mesh(new THREE.PlaneGeometry(len, HALL.h), new THREE.MeshStandardMaterial({ map: t, roughness: 0.8 })); m.position.set(x, HALL.h / 2, z); m.rotation.y = ry; m.receiveShadow = true; scene.add(m);
    const dx = Math.sin(ry) * 0.15, dz = Math.cos(ry) * 0.15; const wain = box(len, 1.3, 0.1, '#2a140a', x + dx * 0.3, 0.65, z + dz * 0.3, scene, { roughness: 0.5 }); wain.rotation.y = ry; wain.material.side = THREE.FrontSide;
    const trim = box(len, 0.1, 0.12, GOLD(), x + dx * 0.4, 1.32, z + dz * 0.4, scene); trim.rotation.y = ry; const trim2 = box(len, 0.2, 0.12, GOLD(), x + dx * 0.4, HALL.h - 0.3, z + dz * 0.4, scene); trim2.rotation.y = ry; return m; };
  wall(W, 0, HALL.z0, 0); wall(W, 0, HALL.z1, Math.PI); wall(D, -HALL.x, cz, Math.PI / 2); wall(D, HALL.x, cz, -Math.PI / 2);
  const ceil = new THREE.Mesh(new THREE.PlaneGeometry(W, D), new THREE.MeshStandardMaterial({ color: 0x1a0809, roughness: 0.9 })); ceil.rotation.x = Math.PI / 2; ceil.position.set(0, HALL.h, cz); scene.add(ceil);
  box(25.5, 4.4, 0.16, '#120509', 0, 5.6, HALL.z0 + 0.1, scene, { roughness: 0.6 }); for (const [w, h, x, y] of [[25.3, 0.08, 0, 7.72], [25.3, 0.08, 0, 3.48], [0.08, 4.3, -12.65, 5.6], [0.08, 4.3, 12.65, 5.6]]) { const t = box(w, h, 0.06, '#ff2e6e', x, y, HALL.z0 + 0.21, scene); t.material = new THREE.MeshBasicMaterial({ color: 0xff4f8e, toneMapped: false }); t.castShadow = false; }
  const sign = canvasTex(2048, 360, (g, w, h) => { g.textAlign = 'center'; g.textBaseline = 'middle'; let fs = 190; g.font = `400 ${fs}px 'Russo One', Impact`; while (g.measureText('GAMBLE YOUR LIFE AWAY').width > w * 0.9) { fs -= 4; g.font = `400 ${fs}px 'Russo One', Impact`; } g.shadowColor = '#ff2e6e'; g.shadowBlur = 40; g.strokeStyle = '#ff6e9e'; g.lineWidth = 10; g.strokeText('GAMBLE YOUR LIFE AWAY', w / 2, h / 2);
    g.shadowColor = '#ffb02e'; g.shadowBlur = 30; g.fillStyle = '#ffe9a8'; g.fillText('GAMBLE YOUR LIFE AWAY', w / 2, h / 2); });
  const sp = plane(24, 4.2, sign, 0, 5.6, HALL.z0 + 0.2, scene);
  const sl = new THREE.PointLight(0xff4f8e, 1.6, 22, 2); sl.position.set(0, 5.6, HALL.z0 + 2.5); scene.add(sl);
  for (const x of [-HALL.x + 0.6, HALL.x - 0.6]) for (const z of [-18, -6, 6, 18, 30, 42]) { cyl(0.45, 0.5, HALL.h, 16, '#2a140a', x, HALL.h / 2, z, scene); cyl(0.6, 0.6, 0.3, 16, GOLD(), x, 0.15, z, scene); cyl(0.6, 0.5, 0.3, 16, GOLD(), x, HALL.h - 0.4, z, scene); }
  const bulb = new THREE.MeshBasicMaterial({ color: 0xfff2cc });
  for (const [x, z] of [[-20, -10], [20, -10], [-20, 14], [20, 14], [-20, 38], [20, 38]]) { const c = new THREE.Group(); c.position.set(x, HALL.h - 1.4, z); scene.add(c); cyl(0.02, 0.02, 1.4, 6, GOLD(), 0, 0.7, 0, c);
    const ring = mesh(new THREE.TorusGeometry(0.9, 0.05, 8, 32), GOLD(), 0, 0, 0, c); ring.rotation.x = Math.PI / 2; const ring2 = mesh(new THREE.TorusGeometry(0.55, 0.04, 8, 24), GOLD(), 0, -0.35, 0, c); ring2.rotation.x = Math.PI / 2;
    for (let i = 0; i < 12; i++) { const a = i / 12 * Math.PI * 2; const b = new THREE.Mesh(new THREE.SphereGeometry(0.07, 8, 6), bulb); b.position.set(Math.cos(a) * 0.9, 0.08, Math.sin(a) * 0.9); c.add(b); }
    for (let i = 0; i < 20; i++) { const d = new THREE.Mesh(new THREE.OctahedronGeometry(0.05), new THREE.MeshStandardMaterial({ color: 0xffffff, metalness: 0.2, roughness: 0.05, transparent: true, opacity: 0.8 })); d.position.set(Math.cos(i) * rand(0.2, 0.8), -rand(0.1, 0.8), Math.sin(i) * rand(0.2, 0.8)); c.add(d); }
    const L = new THREE.PointLight(0xffc27a, 1.15, 34, 1.6); L.position.set(x, HALL.h - 1.8, z); scene.add(L); LIGHTS.push(L); }
  for (const [x, z] of [[-HALL.x + 3, HALL.z1 - 3], [HALL.x - 3, HALL.z1 - 3], [-HALL.x + 3, HALL.z0 + 3], [HALL.x - 3, HALL.z0 + 3]]) { cyl(0.45, 0.35, 0.8, 12, GOLD(), x, 0.4, z, scene); for (let i = 0; i < 7; i++) sph(rand(0.35, 0.55), '#1f5a2a', x + rand(-0.4, 0.4), 1.0 + rand(0, 0.9), z + rand(-0.4, 0.4), scene, { roughness: 0.9 }); }
  for (let i = -3; i <= 3; i++) { cyl(0.06, 0.06, 1.0, 8, GOLD(), i * 1.6, 0.5, HALL.z1 - 4, scene); sph(0.09, GOLD(), i * 1.6, 1.05, HALL.z1 - 4, scene); if (i < 3) { const r = cyl(0.04, 0.04, 1.6, 8, '#8e1424', i * 1.6 + 0.8, 0.82, HALL.z1 - 4, scene); r.rotation.z = Math.PI / 2; } }
  const hemi = new THREE.HemisphereLight(0xffe2bf, 0x2a080c, 0.55); scene.add(hemi); scene.add(new THREE.AmbientLight(0x3a1a14, 0.4));
  const sun = new THREE.DirectionalLight(0xffe2bf, 0.55); sun.position.set(10, 30, 14); sun.castShadow = true; sun.shadow.mapSize.set(2048, 2048); sun.target.position.set(0, 0, 13); scene.add(sun.target); sun.position.set(10, 30, 27); Object.assign(sun.shadow.camera, { left: -48, right: 48, top: 46, bottom: -46, near: 1, far: 90 }); sun.shadow.bias = -0.0005; scene.add(sun); scene.userData.sun = sun;
  const spot = new THREE.SpotLight(0xfff0d8, 0, 14, 0.75, 0.6, 1.2); spot.position.set(0, 6, 0); scene.add(spot); scene.add(spot.target); scene.userData.spot = spot;
}
const HIT = { machine: [2.4, 3.2, 1.6], table: [4.4, 1.4, 2.8], wheel: [3.8, 4.6, 1.4], track: [8, 1.6, 3.4], small: [2, 2, 2] };
const LABEL_Y = { machine: 3.6, table: 2.3, wheel: 4.6, track: 2.3, small: 2.4 };
const ORDER_IDS = ['slots', 'roulette', 'blackjack', 'bigsix', 'holdem', 'blazing', 'craps', 'slots5', 'poker', 'baccarat', 'coin', 'plinko', 'threecard', 'fruit', 'hilo', 'crash', 'keno', 'sicbo', 'horses', 'scratch', 'pharaoh', 'reddog',
  'mines', 'limbo', 'tower', 'war', 'shell', 'ou7', 'dragon', 'pick3', 'balloon', 'chicken', 'dice100', 'andar', 'chuck', 'duel', 'bowling', 'darts', 'chests', 'bingo', 'penalty', 'rps', 'safe', 'fantan'];
function buildStations() {
  const ord = ORDER_IDS.map(id => GAMES.find(g => g.id === id)).filter(Boolean).concat(GAMES.filter(g => !ORDER_IDS.includes(g.id)));
  ord.forEach((game, i) => { const col = i % 8, row = Math.floor(i / 8), x = -35 + col * 10, z = -17 + row * 11.5; /* 1.1: 8 across */ const root = new THREE.Group(); root.position.set(x, 0, z); scene.add(root); game.g = root; game.build(root);
    const [hw, hh, hd] = HIT[game.type]; const hit = new THREE.Mesh(new THREE.BoxGeometry(hw, hh, hd), new THREE.MeshBasicMaterial({ visible: false })); hit.position.set(0, hh / 2, 0); hit.userData.game = game; root.add(hit);
    const lt = textTex(`${game.icon} ${game.name}`, { w: 640, h: 128, size: 60, color: '#ffe9a8', bg: 'rgba(20,6,10,.82)', border: '#d9a830', font: "400 60px 'Russo One', Impact, sans-serif" });
    const lab = new THREE.Sprite(new THREE.SpriteMaterial({ map: lt, transparent: true, depthWrite: false, toneMapped: false, sizeAttenuation: false })); lab.scale.set(0.2, 0.04, 1); lab.position.set(0, LABEL_Y[game.type], 0); root.add(lab); game.label = lab;
    const ring = new THREE.Mesh(new THREE.RingGeometry(Math.max(hw, hd) * 0.62, Math.max(hw, hd) * 0.66, 64), new THREE.MeshBasicMaterial({ color: 0xffd36a, transparent: true, opacity: 0, depthWrite: false, toneMapped: false }));
    ring.rotation.x = -Math.PI / 2; ring.position.y = 0.02; root.add(ring); game.ring = ring; STATIONS.push(hit); });
  root0 = ord; }
let root0 = [];
const orbit = { yaw: 0.35, pitch: 0.62, dist: 52, target: new THREE.Vector3(0, 0, 12), auto: true };
const look = new THREE.Vector3(0, 0, 0); let camTween = null, viewOff = 0;
function orbitPos(o = orbit) { return new THREE.Vector3(o.target.x + Math.sin(o.yaw) * Math.cos(o.pitch) * o.dist, o.target.y + Math.sin(o.pitch) * o.dist, o.target.z + Math.cos(o.yaw) * Math.cos(o.pitch) * o.dist); }
function flyTo(pos, tgt, dur = 1.3) { const p0 = camera.position.clone(), l0 = look.clone(); camTween = true; return tween(dur, k => { const e = ease(k); camera.position.lerpVectors(p0, pos, e); look.lerpVectors(l0, tgt, e); camera.lookAt(look); }).then(() => { camTween = null; }); }
function gameView(g) { const [p, t] = g.cam || CAMS[g.type], T = new THREE.Vector3(...t), P = new THREE.Vector3(...p), k = Math.max(1, 1.45 / camera.aspect); P.sub(T).multiplyScalar(k).add(T); return [g.g.localToWorld(P), g.g.localToWorld(T)]; }
async function enterGame(g) { if (dead) return; while (camTween) await wait(0.05); if (cur === g) return; if (cur) { if (roundOpen || busy) { msg('Finish this round first.', 'bad'); return; } }
  cur = g; mode = 'game'; hideMenus(); $('hint').hidden = true; $('tag').hidden = true; canvas.classList.remove('hot'); roundOpen = false;
  const spot = scene.userData.spot; spot.position.copy(g.g.localToWorld(new THREE.Vector3(0, 6, 2.5))); spot.target.position.copy(g.g.localToWorld(new THREE.Vector3(0, 1, 0))); spot.intensity = 1.4;
  $('gpName').textContent = `${g.icon} ${g.name}`; $('gpDesc').textContent = g.rules; $('gpDesc').hidden = true; $('gp').hidden = false; g.enter();
  const [p, t] = gameView(g); await flyTo(p, t); }
async function leaveGame() { if (!cur || dead) return; if (roundOpen || busy) { msg('Finish this round first.', 'bad'); Sound.play('lose'); return; }
  if (cur.leave) cur.leave(); cur = null; mode = 'floor'; $('gp').hidden = true; scene.userData.spot.intensity = 0; $('hint').hidden = false; await flyTo(orbitPos(), orbit.target, 1.2); }
$('gpBack').onclick = () => { Sound.play('click'); leaveGame(); };
$('gpRules').onclick = () => { Sound.play('click'); const d = $('gpDesc'); d.hidden = !d.hidden; };
function checkDebt() { if (save.money < 0 && !dead) setTimeout(() => lastChance(-save.money), 900); else if (save.money === 0 && !dead) setTimeout(() => lastChance(0), 900); }
function die() { lastChance(Math.max(1, -save.money)); }
function sub(t) { const s = $('sub'); if (!t) { s.style.opacity = 0; return; } s.innerHTML = t; s.style.opacity = 1; }
let hover = null;
function worker() { const g = new THREE.Group(), legs = [];
  box(0.56, 0.75, 0.3, '#f2f2f2', 0, 1.45, 0, g); box(0.6, 0.58, 0.34, '#8e1424', 0, 1.38, 0, g); box(0.18, 0.07, 0.04, '#111', 0, 1.78, 0.18, g); box(0.2, 0.12, 0.2, '#e0ac7e', 0, 1.86, 0, g);
  box(0.32, 0.34, 0.3, '#e0ac7e', 0, 2.06, 0, g); box(0.34, 0.1, 0.32, '#2a1a10', 0, 2.26, -0.01, g); for (const s of [-1, 1]) box(0.05, 0.035, 0.02, '#111', s * 0.07, 2.08, 0.155, g);
  for (const x of [-0.15, 0.15]) { const l = new THREE.Group(); l.position.set(x, 1.07, 0); g.add(l); box(0.22, 1.0, 0.24, '#141418', 0, -0.5, 0, l); box(0.24, 0.08, 0.32, '#050505', 0, -1.0, 0.04, l); legs.push(l); }
  const arm = s => { const a = new THREE.Group(); a.position.set(s * 0.37, 1.76, 0); g.add(a); box(0.16, 0.66, 0.18, '#f2f2f2', 0, -0.33, 0, a); box(0.13, 0.13, 0.14, '#e0ac7e', 0, -0.72, 0, a); return a; };
  const armL = arm(1), armR = arm(-1), gun = new THREE.Group(); armR.add(gun); box(0.05, 0.12, 0.08, '#1b1b1f', 0, -0.76, 0.06, gun); box(0.045, 0.24, 0.05, '#2a2a30', 0, -0.88, 0, gun); gun.visible = false;
  const flash = new THREE.Sprite(new THREE.SpriteMaterial({ map: glowTex(), color: 0xffd27a, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending })); flash.position.set(0, -1.05, 0); flash.scale.setScalar(0.5); flash.visible = false; armR.add(flash);
  g.traverse(o => { if (o.isMesh) o.castShadow = true; }); return { g, legs, armL, armR, gun, flash }; }
function makeHands() { const g = new THREE.Group(), rings = []; g.position.set(0, -0.27, -0.62);
  for (const s of [-1, 1]) { const a = new THREE.Group(); a.position.set(s * 0.17, -0.03, 0.18); a.rotation.y = s * 0.42; g.add(a); box(0.12, 0.12, 0.36, '#2a2a30', 0, 0, -0.06, a); box(0.1, 0.07, 0.13, '#e0ac7e', 0, 0, -0.29, a); }
  for (let i = 0; i < 4; i++) { const r = new THREE.Mesh(new THREE.TorusGeometry(0.12, 0.016, 8, 24).scale(1.12, 0.78, 1), mat('#c8a46a', { roughness: 0.9 })); r.position.set(0, -0.03, -0.035 - i * 0.032); r.scale.setScalar(0.001); g.add(r); rings.push(r); }
  g.traverse(o => { if (o.isMesh) { o.castShadow = false; o.renderOrder = 2; } }); g.visible = false; camera.add(g); return { g, rings }; }
let HANDS = null, lcOn = false;
function walk(w, to, dur) { const from = w.g.position.clone(); return tween(dur, k => { w.g.position.lerpVectors(from, to, ease(k)); w.legs.forEach((l, j) => l.rotation.x = Math.sin(k * dur * 9 + j * Math.PI) * 0.45 * (1 - k * k)); }); }
function pickColour() { const el = $('lc'); el.hidden = false; return new Promise(res => el.querySelectorAll('button').forEach(b => b.onclick = () => { Sound.init(); Sound.play('chip'); el.hidden = true; res(b.dataset.c); })); }
async function lastChance(debt = 0) { if (dead || lcOn) return; lcOn = true; dead = true; busy = true; mode = 'cine'; $('cig').hidden = true; $('stressFx').style.opacity = 0;
  if (cur) { if (cur.leave) cur.leave(); cur = null; } hideMenus(); $('gp').hidden = true; $('top').hidden = true; $('hint').hidden = true; $('tag').hidden = true; Music.stop(); scene.userData.spot.intensity = 0;
  if (!HANDS) HANDS = makeHands(); const R = GAMES.find(g => g.id === 'roulette'), L = (x, y, z) => R.g.localToWorld(new THREE.Vector3(x, y, z));
  $('red').style.opacity = 0.55; Sound.play('door'); sub(debt ? `<em>Casino worker:</em> “You owe the house ${fmt(debt)}. You know what happens now.”` : '<em>Casino worker:</em> “Zero dollars? You know the house rules.”');
  const [p, t] = gameView(R); await flyTo(p, t, 1.8);
  const w = worker(); w.g.position.copy(L(2.8, 0, 2.6)); scene.add(w.g); const face = () => w.g.lookAt(camera.position.x, 0, camera.position.z);
  face(); await walk(w, L(1.25, 0, 1.15), 1.8); face();
  HANDS.g.visible = true; sub('<em>Casino worker:</em> “Hands where I can see them.”');
  for (let i = 0; i < HANDS.rings.length; i++) { Sound.play('rope'); const r = HANDS.rings[i]; await tween(0.45, k => { r.scale.setScalar(Math.max(0.001, easeOut(k))); r.rotation.z = k * 3; w.armL.rotation.x = w.armR.rotation.x = -1.1 - Math.sin(k * Math.PI * 2) * 0.25; }); }
  w.armL.rotation.x = w.armR.rotation.x = 0;
  sub(debt ? '<em>Casino worker:</em> “Nobody walks out owing the house.”' : '<em>Casino worker:</em> “One spin. Red or black. Win and you walk out with $5,000.”'); w.g.lookAt(L(-0.6, 0, -3).x, 0, L(-0.6, 0, -3).z); await walk(w, L(-0.6, 0, -1.8), 1.8); face();
  w.armL.rotation.set(-1.25, 0, -0.75); w.armR.rotation.set(-1.25, 0, 0.75);
  if (!debt) {
  const pickC = await pickColour(); sub(`You picked <em>${pickC.toUpperCase()}</em>. Nobody breathes.`);
  const survive = /debug/.test(location.search) && window.__lcForce != null ? window.__lcForce : Math.random() < 0.5, colour = survive ? pickC : pickC === 'red' ? 'black' : 'red', nums = []; for (let n = 1; n <= 36; n++) if (rColor(n) === colour) nums.push(n); const win = pick(nums);
  await R.animate(win, 6); sub(`${win} ${colour.toUpperCase()}.`); await wait(1.3);
  if (survive) { Sound.play('big'); sub('<em>Casino worker:</em> “Lucky. Here’s $5,000. Don’t let me see you at zero again.”'); w.armL.rotation.set(0, 0, 0); w.armR.rotation.set(-1.4, 0, 0);
    await Promise.all(HANDS.rings.map(r => tween(0.5, k => r.scale.setScalar(Math.max(0.001, 1 - k))))); HANDS.g.visible = false;
    save.money = 5000; save.peak = Math.max(save.peak, save.money); store(); hud(); showDelta(5000); await wait(2.6); scene.remove(w.g); sub(''); $('red').style.opacity = 0;
    dead = false; busy = false; lcOn = false; mode = 'floor'; $('top').hidden = false; $('hint').hidden = false; Music.start(); await flyTo(orbitPos(), orbit.target, 1.4); return; } } else await wait(1.2);
  sub('<em>Casino worker:</em> “The house always wins.”'); w.armL.rotation.set(0, 0, 0); w.gun.visible = true; Sound.play('click2');
  const aim = Math.PI / 2 + Math.atan2(camera.position.y - 1.76, Math.hypot(camera.position.x - w.g.position.x, camera.position.z - w.g.position.z)); await tween(0.8, k => { w.armR.rotation.set(-aim * ease(k), 0, 0); }); await wait(0.9);
  Sound.play('shot'); w.flash.visible = true; const bl = $('black'); bl.style.transition = 'none'; bl.style.opacity = 1; sub(''); HANDS.g.visible = false; HANDS.rings.forEach(r => r.scale.setScalar(0.001));
  await wait(1.2); $('gameover').style.opacity = 1; await wait(2.6);
  scene.remove(w.g); $('red').style.opacity = 0; save.deaths++; save.money = START; save.stress = 0; store(); hud();
  camera.position.copy(orbitPos()); look.copy(orbit.target); camera.lookAt(look); dead = false; busy = false; lcOn = false; toTitle();
  $('mainSub').textContent = debt ? `Game over. You ended up ${fmt(debt)} in debt. You start again with ${fmt(START)}.` : `Game over. You hit $0 and lost the last spin. You start again with ${fmt(START)}.`;
  $('gameover').style.opacity = 0; await wait(0.3); bl.style.transition = 'opacity 1.2s'; bl.style.opacity = 0; }
const CIG_PRICE = 100;
let smoking = false, CIG = null; const SMOKE = [];
function stressHud() { const s = clamp(save.stress || 0, 0, 100), f = $('stressFill'); f.style.width = s + '%'; f.style.background = s >= 85 ? '#ff4d5e' : s >= 60 ? '#f5a524' : '#3ddc84';
  $('stressBox').classList.toggle('hi', s >= 70); $('stressFx').style.opacity = !$('top').hidden && s > 70 ? ((s - 70) / 45).toFixed(2) : 0; }
function addStress(n) { const before = save.stress || 0; save.stress = Math.round(clamp(before + n, 0, 100)); stressHud(); if (dead) return;
  if (save.stress >= 100) setTimeout(() => cigPrompt(true), 1400); else if (before < 70 && save.stress >= 70) setTimeout(() => cigPrompt(false), 1400); }
function cigPrompt(forced) { if (dead || lcOn || smoking || save.money <= 0) return; $('cigNo').hidden = forced; $('cigTitle').textContent = forced ? 'Too stressed to gamble' : 'You’re getting stressed';
  $('cigText').textContent = forced ? 'Your hands are shaking too much to place another bet. Buy a pack of cigarettes for $100 and have a smoke first.' : 'All this losing is getting to you. A pack of cigarettes is $100. Have a smoke and your stress goes back to zero.';
  $('cigBuy').textContent = `Buy cigarettes · ${fmt(Math.min(CIG_PRICE, save.money))}`; $('cig').hidden = false; }
$('cigNo').onclick = () => { Sound.play('click'); $('cig').hidden = true; };
$('cigBuy').onclick = () => { $('cig').hidden = true; smoke(); };
$('bSmoke').onclick = () => { Sound.init(); if (busy || roundOpen || dead) { msg('Finish this round first.', 'bad'); return; } smoke(); };
function makeCig() { const g = new THREE.Group(); box(0.085, 0.06, 0.13, '#e0ac7e', 0.035, -0.035, 0.05, g); box(0.11, 0.11, 0.3, '#2a2a30', 0.06, -0.06, 0.24, g);
  const c = new THREE.Group(); g.add(c); const body = cyl(0.011, 0.011, 0.15, 12, '#f4f1ea', 0, 0, -0.085, c); body.rotation.x = Math.PI / 2; const filt = cyl(0.0115, 0.0115, 0.045, 12, '#d98a3a', 0, 0, 0.02, c); filt.rotation.x = Math.PI / 2;
  const ember = sph(0.0115, '#ff5a1a', 0, 0, -0.162, c, { emissive: '#ff3a00', emissiveIntensity: 0.4 }); const glow = new THREE.Sprite(new THREE.SpriteMaterial({ map: glowTex(), color: 0xff6a20, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending })); glow.position.copy(ember.position); glow.scale.setScalar(0.03); c.add(glow);
  const flame = new THREE.Sprite(new THREE.SpriteMaterial({ map: glowTex(), color: 0xffb040, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending })); flame.position.set(0, -0.03, -0.18); flame.scale.set(0.04, 0.07, 1); flame.visible = false; c.add(flame);
  g.traverse(o => { if (o.isMesh) o.castShadow = false; }); g.visible = false; camera.add(g); return { g, ember, glow, flame }; }
function puff(n = 7) { for (let i = 0; i < n; i++) { const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: glowTex(), color: 0xd8d8d8, transparent: true, opacity: 0, depthWrite: false })); s.position.set(rand(-0.03, 0.03), -0.12, -0.28); s.scale.setScalar(0.05); camera.add(s);
  SMOKE.push({ s, v: new THREE.Vector3(rand(-0.06, 0.06), rand(0.05, 0.12), rand(-0.18, -0.08)), t: -i * 0.08, life: 2.2 }); } }
function runSmoke(dt) { for (let i = SMOKE.length - 1; i >= 0; i--) { const p = SMOKE[i]; p.t += dt; if (p.t < 0) continue; const k = p.t / p.life; p.s.position.addScaledVector(p.v, dt); p.s.scale.setScalar(0.05 + k * 0.5); p.s.material.opacity = 0.42 * Math.sin(Math.min(1, k) * Math.PI);
  if (k >= 1) { camera.remove(p.s); p.s.material.dispose(); SMOKE.splice(i, 1); } } }
async function smoke() { if (smoking || dead || busy) return; smoking = true; busy = true; try { await smokeAnim(); } catch (e) { console.error(e); } finally { if (CIG) CIG.g.visible = false; sub(''); save.stress = 0; stressHud(); store();
  smoking = false; busy = false; document.querySelectorAll('#gp .gbtn, #gp .chip').forEach(b => b.disabled = false); if (cur && cur.sync) cur.sync(); checkDebt(); } }
async function smokeAnim() { const price = Math.min(CIG_PRICE, Math.max(0, save.money));
  document.querySelectorAll('#gp .gbtn, #gp .chip').forEach(b => b.disabled = true); save.money -= price; hud(); if (price) showDelta(-price); store(); Sound.play('chip');
  if (!CIG) CIG = makeCig(); const { g, ember, glow, flame } = CIG, P = (x, y, z) => new THREE.Vector3(x, y, z), rest = P(0.32, -0.55, -0.5), low = P(0.17, -0.27, -0.5), mouth = P(0.005, -0.1, -0.11);
  const move = (a, b, d, rot = 0) => tween(d, k => { g.position.lerpVectors(a, b, ease(k)); g.rotation.z = rot * ease(k); }); g.visible = true; g.position.copy(rest);
  sub('<em>You:</em> “I need a smoke.”'); await move(rest, low, 0.6);
  Sound.play('click2'); flame.visible = true; await tween(0.9, k => { flame.scale.set(0.035 + Math.random() * 0.01, 0.06 + Math.random() * 0.02, 1); ember.material.emissiveIntensity = 0.4 + k * 1.6; glow.scale.setScalar(0.03 + k * 0.03); }); flame.visible = false;
  for (let n = 0; n < 2; n++) { await move(low, mouth, 0.55); Sound.hiss(0.05, 1.1, 900, 400);
    await tween(1.1, k => { ember.material.emissiveIntensity = 2 + Math.sin(k * Math.PI) * 3; glow.scale.setScalar(0.06 + Math.sin(k * Math.PI) * 0.05); });
    await move(mouth, low, 0.5); Sound.hiss(0.08, 1.4, 600, 200); puff(); save.stress = Math.max(0, (save.stress || 0) - 50); stressHud(); sub(n ? '<em>You:</em> “Much better. Time to gamble.”' : ''); await wait(1.4); }
  await move(low, rest, 0.6); }


const NOTES = [[1, "v1.2.1 Leaderboard fixes"], [0, "The leaderboard is in the right order. The richest players (40 digits and up) were cut short by the server and ranked 100 to 1,000 times lower than they really were. Their amounts are now sent in full and ranked correctly. If someone hasn’t played since, their amount shows as the least it can be, with a +, until they play again."], [0, "Rolling amounts. When an amount is too long to fit, it slides along by itself so you can read every digit, instead of being cut off or pushing the board off the screen. Your money at the top does the same."], [0, "The board shows everyone on it, with a count of how many players there are, and (you) next to your name."], [0, "Fixed: on phones and narrow windows, big amounts made the leaderboard wider than the screen."], [0, "Fixed: money past about $1.8e308 turned into “$NaN” after going all in, and the player vanished from the leaderboard. Money now tops out at $1e300, and broken saves get their richest amount back."], [0, "Fixed: opening the leaderboard twice quickly could show the older list, and finding your spot no longer scrolls the whole menu."], [0, "Fixed: very long win and loss messages now wrap instead of running off the panel."], [1, "v1.2 All-time leaderboard"], [0, "🏆 Leaderboard on the main menu and the pause menu: every player ranked by the most money they’ve ever had, from first to last."], [0, "Sign in to an Arcade account on the site to get on it. Your spot is highlighted."], [1, "v1.1 20 new games"], [0, "20 new games, all on the floor next to the old ones: Texas Hold’em, Three Card Poker, Red Dog, Andar Bahar, Blazing 7s, Fruit Frenzy, Pharaoh’s Gold, Dice 100, Balloon Pop, Chicken Crossing, Treasure Chests, Safe Cracker, Lucky Bowling, Darts, Penalty Shootout, Rock Paper Scissors, Chuck-a-Luck, Dice Duel, Fan Tan and Bingo Blitz."], [0, "A bigger casino. The floor is wider and deeper, with 8 games to a row, more chandeliers and columns."], [0, "Balance pass. Every game was checked so none pays far more or far less than the others. Big Six pays more on every symbol: $1 2.1× · $2 3.4× · $5 7.3× · $10 12.8× · $20 25.6× · ★ and ☠ 51×."], [0, "Tower, Mines and High-Low no longer pay worse the higher you climb. Tower now pays 1.5× a floor (24.6× at the top), and High-Low’s odds went up."], [0, "Pick 3 pays fairly when you pick repeated digits: 175× in any order with a pair, 950× for a triple."], [0, "Fixed: Dragon Tiger’s tie showed three different payouts (11 to 1, 12× and 15×). It’s 16× everywhere now."], [0, "Fixed: in Blackjack the dealer could turn up a blackjack after already checking for one."], [1, "v1.1.1 Update"], [0, "Video trailer has been removed."], [1, "v1.0.8 Update"], [0, "Bug fixes, improvements and an enhanced user experience."], [1, "v1.0.7 Opening cinematic"], [0, "A new opening cinematic plays as you walk in: the roulette ball racing round the wheel, dice cracking off the craps rail, 7-7-7 on the Lucky 7s, a Plinko ball dropping into the 18× slot, a photo finish at the horse track, and the house shoving every chip it has across the blackjack table."], [0, "Watch it again any time with Watch the intro on the main menu. Skip, Esc, Enter or Space skips it, and a tap turns the sound on."], [1, "v1.0.6 Urgent update"], [0, "Limbo: the highest target is now 2× (1.5× or 2×), and Limbo never pays out. The house always wins at Limbo."], [0, "Big Six Wheel nerfed: payouts roughly halved ($1 1.5× · $2 2× · $5 4× · $10 7× · $20 12× · ★ or ☠ 25×, was 2.2× up to 52×), and your symbol now comes up only about 1 spin in 5."], [1, "v1.0.5 Critical bug fixes"], [0, "Buttons always work now. The message under the buttons used to change between one and two lines, which made every button jump up and down so clicks often missed. The message now always takes the same space, so buttons never move."], [0, "Every press counts: if you press and let go on a button and the browser somehow loses the click, the game clicks it for you. Buttons also react straight away on iPads and phones (no double-tap zoom, no text getting selected)."], [0, "On iPads, phones and smaller windows the stress meter used to sit on top of the Menu button, so pressing Menu did nothing. It now sits just under the top bar."], [0, "The $0 scene: the casino worker’s rope now goes all the way round your wrists. Your hands come together in the middle, inside the loops, instead of the rope floating between them."], [1, "v1.0.4 Better odds"], [0, "Every game now wins 40% of the time and loses 60%, on every machine and table and every bet, including the slot machines, Keno, Scratch Cards and Pick 3. What you see is still exactly what you’re paid."], [0, "You now start with $80,000."], [0, "The stress meter moved to the top right corner."], [0, "Smoking: no more “Ahh…”. After your drags you just say “Much better. Time to gamble.”"], [1, "v1.0.3 The house always wins"], [0, "Go into debt and the casino worker now takes you to the roulette wheel, ties your hands and shoots you: no last spin, just “The house always wins.” Game over, back to the menu with $50,000. (The bouncers are retired.)"], [0, "Hit exactly $0 and you still get the one 50/50 spin for $5,000."], [0, "The house now wins about 3 rounds in 4. In every game where you used to win more than 1 round in 4 (coin flips, roulette colours, blackjack, baccarat, Plinko, Mines, Tower, High-Low and more), you now win only about 25% of the time. Payouts are the same, so the odds are firmly against you. What you see is still exactly what you’re paid."], [0, "New: stress. Every loss raises it (big losses more), wins calm you down a little. Your stress meter sits under your money."], [0, "At 70% stress you’re offered a pack of cigarettes for $100. At 100% your hands shake too much to bet until you buy a pack. Press 🚬 any time to buy one."], [0, "Smoking plays a first-person animation: light up, bring it to your face, two drags and a cloud of smoke, and your stress drops back to zero."], [0, "Fixed: the game-name tooltip could stay on screen after opening a menu."], [0, "Fixed: reloading the page while in debt or at $0 now plays the right scene instead of letting you keep playing."], [1, "v1.0.2 Last chance"], [0, "Hit exactly $0 and the casino doesn’t let you walk away. A casino worker ties your hands at the roulette wheel and gives you one last spin: pick red or black, a true 50/50 (no green zero)."], [0, "Land on your colour and you survive with $5,000 to keep going. Miss, and he shoots. The screen goes black, it’s game over, and you start again from the menu with $50,000."], [0, "Going into debt is still fatal straight away: the bouncers still come for you."], [0, "Roulette: the wheel is rebuilt. The red and black pockets no longer flicker or overlap, the numbers sit neatly on their pockets, and gold dividers separate every pocket."], [0, "Roulette: the ball track no longer covers the wheel, and the ball now settles in the middle of its pocket."], [1, "v1.0.1 The big fix-up"], [0, "Fixed textures overlapping and flickering on every table and machine: felt markings, card tables, the horse track, scratch cards and the signs on top of the machines."], [0, "Text on signs and tables now always fits instead of getting cut off (Diamond Deluxe, the Blackjack table and more)."], [0, "The big neon sign on the back wall now shows the whole name on its own glowing panel."], [0, "Game name tags no longer float over the game you’re playing."], [0, "Fairer chances: many games paid out far too little, so losing streaks felt broken. Every game now gives back roughly 95–98% of what’s bet over time, like a real casino: Over/Under 7 now pays 2.3× and 5.7× (was 2× and 5×), the Big Six Wheel pays 2.2× up to 52× (was 2× up to 41×), Lucky 7s, Diamond Deluxe, Plinko, Keno, Scratch Cards, Horse Racing and Pick 3 all pay more, and the Tie bets in Baccarat (10×), Dragon Tiger (12×) and Sic Bo’s Any Triple (34×) pay more."], [0, "What you see is what you’re paid: the dice faces, roulette pocket, Big Six pointer and coin were all tested against the payouts."], [0, "Big Six Wheel: the ★ segment is now white, so you can tell it apart from the ☠."], [0, "Keno: the ball dome stands next to the machine instead of inside it."], [0, "Craps: the two dice no longer land on top of each other."], [0, "Clicking a game while the camera is still moving now works."], [1, "v1.0 Grand opening"], [0, "24 games: Lucky 7s and Diamond Deluxe slots, Roulette, Blackjack, Baccarat, Craps, Sic Bo, Big Six Wheel, Coin Flip, Plinko, High-Low, Video Poker, Keno, Scratch Cards, Crash, Mines, Horse Racing, Over/Under 7, Casino War, Shell Game, Dragon Tiger, Limbo, Tower and Pick 3."], [0, "A 3D casino floor with chandeliers, a neon sign and every game as its own table or machine."], [0, "Start with $50,000. The house lends up to $10,000 on credit, but ending a round in debt is fatal."], [0, "Your money is saved, so you can leave and come back."]];
function canvasTex(w, h, draw) { const g = N.canvas(w, h); draw(g, w, h); const t = N.pic(g); t.userData = { c: g, g }; return t; }
function roll() {} function fitRoll() {} function resize() {}
let dl = null; function showDelta(n) { dl = { t: 0, n, s: (n >= 0 ? '+' : '−') + fmt(Math.abs(n)) }; }
const G_ = 0xf5c04aff, GH_ = 0xffe08aff, FG = 0xfff6e8ff, MU = 0xc9b9a6ff, GN = 0x3ddc84ff, LN = 0xffd78c2e, PN = 0x140a0ce6, W = N.W, wide = W > 700;
const al = (c, a) => ((c & 0xffffff00) >>> 0) + Math.round((c & 255) * clamp(a, 0, 1));
const LAB = new Map();
function lab(s, px, font) { const k = font + '|' + px + '|' + s; let l = LAB.get(k); if (l) return l; if (LAB.size > 500) LAB.clear();
  const p = []; let w = 0, run = ''; const flush = () => { if (run) { const q = N.wide(font, px, run); p.push([w, run, 0]); w += q; run = ''; } };
  for (const ch of String(s).replace(/<[^>]*>/g, '')) { let c = ch.codePointAt(0); if (c === 0x2605) c = 0x2b50; if (c === 0xfe0f || c === 0x20e3) continue; if (c > 0x2100 && N.has(c) >= 0) { flush(); p.push([w, '', c]); w += px * 1.25; } else run += ch; } flush();
  l = { w, p }; LAB.set(k, l); return l; }
function put(l, px, x, y, c, font = 0, a = 0) { if (a) x -= a === 1 ? l.w / 2 : l.w; for (const [dx, t, e] of l.p) if (e) N.emo(e, x + dx + px * 0.6, y, px * 1.15, (c & 255) / 255); else N.text(font, px, x + dx, y, 0, c, t); return l.w; }
const say = (s, px, x, y, c, font, a) => put(lab(s, px, font || 0), px, x, y, c, font, a);
const FLOW = new Map();
function lines(s, px, w) { const k = px + '|' + w + '|' + s; let o = FLOW.get(k); if (o) return o; if (FLOW.size > 120) FLOW.clear(); o = []; let l = ''; for (const q of String(s).split(' ')) { const t = l ? l + ' ' + q : q; if (l && lab(t, px, 0).w > w) { o.push(lab(l, px, 0)); l = q; } else l = t; } o.push(lab(l, px, 0)); FLOW.set(k, o); return o; }
function flow(s, px, x, y, w, step, most, c, mid) { const o = lines(s, px, w), n = Math.min(o.length, most); for (let i = 0; i < n; i++) put(o[i], px, mid ? x + w / 2 : x, y + i * step, c, 0, mid ? 1 : 0); return n; }
function sayFit(s, px, x, y, c, font, a, max) { const w = lab(s, px, font).w; if (w > max) px = Math.max(8, Math.floor(px * max / w * 2) / 2); return say(s, px, x, y, c, font, a); }
function slide(s, px, x, y, c, font, max) { const l = lab(s, px, font); if (l.w <= max) return say(s, px, x + max / 2, y, c, font, 1); // too long to fit: it slides along, as on the page
  const d = l.w - max + 16, T = Math.min(14, 2.5 + d / 40), k = (clock_ % (T * 2)) / T, e = clamp((k < 1 ? k : 2 - k) * 1.3 - 0.15, 0, 1); N.clipx(x, x + max); say(s, px, x - d * e, y, c, font); N.clip(0, 480); }
const SCALE = {}; let busyUI = false;
const isOff = e => e.disabled;
function size(e, max) { // how big it is, and where its children go
  if (e.hidden) return e.q = { w: 0, h: 0, none: true };
  if (e.c.has('chip')) return e.q = { w: 40, h: 40, l: lab(e.t, 12.5, 0), bg: N.css(e.style.background) };
  if (e.c.has('num')) return e.q = { w: 132, h: 34, step: true };
  if (e.c.has('betv')) { const t = e.t.split('<small>'); return e.q = { w: Math.min(190, Math.max(96, lab(t[0], 18, 1).w + 6)), h: 40, a: t[0], b: (t[1] || '').replace(/<[^>]*>/g, '') }; }
  if (e.c.has('paytab')) { const t = e.textContent; return e.q = { w: max, h: 17 * lines(t, 13, max).length + 4, para: t }; }
  if (e.c.has('gbtn')) { const sm = e.c.has('small'), px = sm ? 13.5 : 15; const l = lab(e.t, px, 0); return e.q = { w: Math.round(l.w) + (sm ? 18 : 26), h: sm ? 30 : 35, px, l }; }
  if (e.c.has('cell')) { const h = parseFloat(e.style.height) || 0; return e.q = { w: 0, h: h ? Math.min(30, h * 0.72) : 24, px: 14, l: e.t ? lab(e.t, 14, 0) : null }; }
  if (e.c.has('scratch')) return e.q = { w: 3 * 104 + 12, h: e.cards ? 3 * 38 + 8 : 0, none: !e.cards };
  if (e.c.has('grid')) { const m = /repeat\((\d+), *(\d+)px\)/.exec(e.style.gridTemplateColumns || '') || [0, 5, 44], n = +m[1], cw = +m[2]; let y = 0, rh = 0; e.kids.forEach((k, i) => { size(k, cw); rh = k.q.h; k.q.w = cw; k.q.x = (i % n) * (cw + 4); k.q.y = Math.floor(i / n) * (rh + 4); }); return e.q = { w: n * (cw + 4) - 4, h: Math.ceil(e.kids.length / n) * (rh + 4) - 4 }; }
  if (e.kids.length) { const gap = 6; let x = 0, y = 0, rh = 0, w = 0, row = []; const end = () => { row.forEach(k => { k.q.y = y + (rh - k.q.h) / 2; }); w = Math.max(w, x - gap); y += rh + gap; x = rh = 0; row = []; };
    for (const k of e.kids) { size(k, max); if (k.q.none) continue; if (x && x + k.q.w > max + 0.5) end(); k.q.x = x; x += k.q.w + gap; rh = Math.max(rh, k.q.h); row.push(k); } if (row.length) end(); return e.q = { w, h: Math.max(0, y - gap) }; }
  const px = /28px/.test(e.style.cssText || '') ? 24 : 14; return e.q = { w: lab(e.t, px, px > 20 ? 1 : 0).w + (px > 20 ? 8 : 2), h: px + 8, px };
}
let hotGo = false;
function tap(e, x, y, w, h) { const r = N.hot(x, y, w, h); if (r & 2 && e.onclick) { const f = e.onclick; f({}); } return r & 1; }
function draw(e, x, y) { const q = e.q; if (q.none) return; x += q.x || 0; y += q.y || 0;
  const off = isOff(e), a = off ? 0.4 : 1;
  if (e.c.has('chip')) { const cx = x + 20, cy = y + 20, bg = q.bg, dark = e.style.color; const h = off ? 0 : tap(e, x, y, 40, 40); if (e.c.has('sel')) N.line(x - 3.5, y - 3.5, 47, 47, 23.5, 3, al(GH_, a)); N.disc(cx, cy + 2.5, 20, 0x00000080); N.disc(cx, cy, 20, al(bg, a)); if (h) N.disc(cx, cy, 20, 0xffffff30);
    N.dots(cx, cy, 17.6, 10, 2.3, al(dark ? 0xc8c8c8ff : 0xffffffd0, a)); put(q.l, 12.5, cx, cy, al(dark ? 0x555555ff : 0xffffffff, a), 0, 1); return; }
  if (q.step) { const v = clamp(Math.round(+e.value || 0), e.min, e.max), go = d => { e.value = e.min + (v - e.min + d + (e.max - e.min + 1)) % (e.max - e.min + 1); if (e.oninput) e.oninput(); Sound.play('click'); }; N.rect(x, y, 132, 34, 0x00000066, 0x00000066, 9); N.line(x, y, 132, 34, 9, 1.4, LN);
    for (const s of [-1, 1]) { const bx = s < 0 ? x + 3 : x + 91, h = off ? 0 : N.hot(bx, y + 3, 38, 28); N.rect(bx, y + 3, 38, 28, h & 1 ? 0xffffff40 : 0xffffff1c, undefined, 7); say(s < 0 ? '−' : '+', 20, bx + 19, y + 16, al(FG, a), 0, 1); if (h & 2) { go(s); rep = { f: () => go(s), t: 0.4 }; } } say(String(v), 18, x + 66, y + 17, al(FG, a), 1, 1); return; }
  if (e.c.has('betv')) { const b = lab(q.a, 18, 1).w; if (b > q.w) slide(q.a, 18, x, y + (q.b ? 14 : 20), GH_, 1, q.w); else say(q.a, 18, x + 3, y + (q.b ? 13 : 20), GH_, 1); if (q.b) say(q.b, 11, x + 3, y + 31, 0xff8a8aff); return; }
  if (q.para) { flow(q.para, 13, x, y + 8, q.w, 17, 9, MU); return; }
  if (e.c.has('gbtn')) { const go = e.c.has('go'), red = e.c.has('red'), blk = e.c.has('blk'), grn = e.c.has('grn'); if (go && !off && !hotGo) { N.first(); hotGo = true; } const h = off ? 0 : tap(e, x, y, q.w, q.h);
    const t = go ? [0xffd56aff, 0xe8a92bff] : red ? [0xb4232fff, 0xb4232fff] : blk ? [0x1d1d22ff, 0x1d1d22ff] : grn ? [0x11804aff, 0x11804aff] : [0xffffff18, 0xffffff18];
    N.rect(x, y, q.w, q.h, al(t[0], a), al(t[1], a), 10); N.line(x, y, q.w, q.h, 10, 1.2, al(go ? 0xffe9a8ff : 0xffffff22, a)); if (h) N.rect(x, y, q.w, q.h, 0xffffff26, undefined, 10); if (e.c.has('on')) N.line(x - 2.5, y - 2.5, q.w + 5, q.h + 5, 12, 2.6, al(GH_, off ? 0.6 : 1));
    put(q.l, q.px, x + q.w / 2, y + q.h / 2, al(go ? 0x2a1604ff : FG, a), 0, 1); return; }
  if (e.c.has('cell')) { const on = e.c.has('on'), hit = e.c.has('hit'), miss = e.c.has('miss'), h = off ? 0 : tap(e, x, y, q.w, q.h); N.rect(x, y, q.w, q.h, on ? G_ : hit ? GN : miss ? 0x4a1820ff : al(0xffffff14, off ? 0.6 : 1), undefined, 7); N.line(x, y, q.w, q.h, 7, 1, 0xffffff24); if (h) N.rect(x, y, q.w, q.h, 0xffffff40, undefined, 7); if (q.l) put(q.l, q.px, x + q.w / 2, y + q.h / 2, on ? 0x241404ff : hit ? 0x005522ff : al(FG, off ? 0.55 : 1), 0, 1); return; }
  if (e.c.has('scratch')) { e.cards.forEach((v, i) => { const X = x + (i % 3) * 110, Y = y + Math.floor(i / 3) * 40; N.rect(X, Y, 104, 36, 0xfff6dcff, undefined, 7); sayFit(v.s, 16, X + 52, Y + 18, 0x8e1424ff, 0, 1, 96); const g = e.game; if (!g.open[i]) { const k = v.k; // it comes off in strips as you rub it
        const r = N.hot(X, Y, 104, 36); if (roundOpen && !busy) { if (r & 2) v.k = Math.min(1, v.k + 0.55); else if (r & 1 && pad.held & 1 && (Math.abs(pad.x - pad.lx) + Math.abs(pad.y - pad.ly)) > 1) v.k = Math.min(1, v.k + 0.06); if (v.k > k && Math.random() < 0.4) Sound.play('card'); }
        for (let j = 0; j < 8; j++) if (j % 2 === 0 ? k < 0.15 + j * 0.05 : k < 0.5 + j * 0.06) N.rect(X + j * 13, Y, 13, 36, j % 3 ? 0xe2e2eaff : 0xc4c4ceff, j % 3 ? 0xb4b4bfff : 0xa9a9b4ff); if (k < 0.15) say('SCRATCH', 13, X + 52, Y + 18, 0x777777ff, 0, 1);
        if (v.k >= 1 && !g.open[i]) { g.open[i] = true; g.check(); } } }); return; }
  if (e.kids.length) { for (const k of e.kids) draw(k, x, y); return; }
  if (e.c.has('grid')) return; say(e.t, q.px, x, y + q.h / 2, e.c.has('lbl') ? MU : q.px > 20 ? GH_ : FG, q.px > 20 ? 1 : 0);
}
{ const S = GAMES.find(g => g.id === 'scratch'); S.render = function () { const e = this.area; if (!this.vals) { e.cards = null; CHANGED++; return; } e.game = this; e.cards = this.vals.map((v, i) => ({ s: fmt(v * this.put), k: this.open[i] ? 1 : 0 })); CHANGED++; }; }
let laid = -1, laidFor = null, rulesOn = false, panelH = 0, rep = null, lastCur = null;
const PW = Math.min(W - (wide ? 24 : 8), 800), PX = (W - PW) / 2;
function panel() { const g = cur; if (!g || $('gp').hidden || smoking) { panelH = 0; return; } const inW = PW - 28;
  const bets = $('gpBets'), c = $('gpCtl'); if (laid !== CHANGED || laidFor !== g) { size(bets, inW); size(c, inW); laid = CHANGED; laidFor = g; } const rh = rulesOn ? 17 * lines(g.rules, 13, inW).length + 6 : 0; const m = $('gpMsg'), ml = Math.min(2, lines(m.textContent || ' ', 16, inW).length);
  const h = 40 + rh + bets.q.h + 7 + c.q.h + 6 + Math.max(1, ml) * 19 + 16; panelH = h; let y = 480 - h;
  N.rect(PX, y, PW, h + 24, 0x1a0d0ff0, 0x120709f4, 16); N.line(PX, y, PW, h + 24, 16, 1.2, LN);
  say(`${g.icon} ${g.name}`.toUpperCase(), 19, PX + 14, y + 20, GH_, 1); hotGo = false;
  const bw = lab('Casino floor', 13.5, 0).w + 20, rw = lab('How it works', 13.5, 0).w + 20; let bx = PX + PW - 12 - bw; if (small('Casino floor', bx, y + 7, bw)) { Sound.play('click'); leaveGame(); } bx -= rw + 6; if (small('How it works', bx, y + 7, rw, rulesOn)) { Sound.play('click'); rulesOn = !rulesOn; }
  y += 40; if (rulesOn) { flow(g.rules, 13, PX + 14, y + 7, inW, 17, 9, MU); y += rh; }
  draw(bets, PX + 14, y); y += bets.q.h + 7; draw(c, PX + 14, y); y += c.q.h + 6; const k = m.c; flow(m.textContent, 16, PX + 14, y + 9, inW, 19, 2, k.has('win') ? GN : k.has('bad') ? 0xff7a7aff : MU); }
function small(t, x, y, w, on) { const h = N.hot(x, y, w, 27); N.rect(x, y, w, 27, on ? 0xffffff38 : 0xffffff18, undefined, 8); N.line(x, y, w, 27, 8, 1, 0xffffff24); if (h & 1) N.rect(x, y, w, 27, 0xffffff26, undefined, 8); say(t, 13.5, x + w / 2, y + 13.5, FG, 0, 1); return h & 2; }
function big(t, x, y, w, kind, h = 38, px = 17) { const r = N.hot(x, y, w, h); N.rect(x, y, w, h, kind === 1 ? 0xffd56aff : kind === 2 ? 0x7a1826ff : 0xffffff16, kind === 1 ? 0xe8a92bff : kind === 2 ? 0x5a101aff : 0xffffff16, 11); N.line(x, y, w, h, 11, 1.2, kind === 1 ? 0xffe9a8ff : 0xffffff26); if (r & 1) N.rect(x, y, w, h, 0xffffff26, undefined, 11); sayFit(t, px, x + w / 2, y + h / 2, kind === 1 ? 0x2a1604ff : FG, 0, 1, w - 12); if (r & 2) { Sound.play('click'); return true; } return false; }
const TOP = wide ? { m: 322, mw: 210, g: 226, me: 540, s: 664, sw: 172 } : { m: 104, mw: 196, g: 14, me: 308, s: 424, sw: 204 };
let moneyT = 0, moneyUp = 0;
function topBar() { if ($('top').hidden) return; const y = 12, T = TOP;
  N.rect(T.m, y, T.mw, 46, 0x281214eb, 0x10080aeb, 13); N.line(T.m, y, T.mw, 46, 13, 1.3, moneyT > 0 ? al(moneyUp > 0 ? GN : 0xff4d5eff, moneyT) : 0xf5c04a73); say('YOUR MONEY', 10, T.m + T.mw / 2, y + 11, MU, 0, 1); slide(fmt(save.money), 22, T.m + 10, y + 29, save.money < 0 ? 0xff6b6bff : GH_, 1, T.mw - 20);
  const stop = () => { if (mode === 'game' && (busy || roundOpen)) { msg('Finish this round first.', 'bad'); return true; } if (mode === 'game') mode = 'paused'; return false; };
  for (const [t, i, x, f] of [['Games', '🎰', T.g, 'list'], ['Menu', '', T.me, 'pause']]) { const h = N.hot(x, y, 84, 46); N.rect(x, y, 84, 46, 0x140a0ce6, undefined, 13); N.line(x, y, 84, 46, 13, 1.2, LN); if (h & 1) N.rect(x, y, 84, 46, 0xffffff20, undefined, 13); if (i) say(i, 15, x + 42, y + 15, FG, 0, 1); else for (let k = 0; k < 3; k++) N.rect(x + 34, y + 10 + k * 5, 16, 2, FG); say(t, 13.5, x + 42, y + 34, FG, 0, 1); if (h & 2) { Sound.play('click'); if (!stop()) showMenu(f); } }
  const s = clamp(save.stress || 0, 0, 100), hi = s >= 70, x = T.s, c = s >= 85 ? 0xff4d5eff : s >= 60 ? 0xf5a524ff : GN; N.rect(x, y + 6, T.sw, 32, 0x140a0cd0, undefined, 16); N.line(x, y + 6, T.sw, 32, 16, 1.2, hi ? al(0xff4d5eff, 0.6 + 0.4 * Math.sin(clock_ * 6)) : LN);
  say('😰', 15, x + 8, y + 22, FG); const bw = T.sw - 108; N.rect(x + 31, y + 18, bw, 8, 0xffffff1c, undefined, 4); if (s > 3) N.rect(x + 31, y + 18, bw * s / 100, 8, c, undefined, 4);
  const h = N.hot(x + T.sw - 72, y + 9, 68, 26); N.rect(x + T.sw - 72, y + 9, 68, 26, h & 1 ? 0xffffff40 : 0xffffff1c, undefined, 13); say('🚬 $100', 12.5, x + T.sw - 38, y + 22, FG, 0, 1); if (h & 2) $('bSmoke').onclick();
  if (dl) { const k = dl.t / 1.4; say(dl.s, 24, W / 2, 92 - 30 * easeOut(Math.min(1, k)) * 0.6, al(dl.n >= 0 ? GN : 0xff7a7aff, 1 - k * k), 1, 1); } }
let menu = null, menuStack = [], scrollY = 0, scrollTo = 0, asked = null, notes = 0;
function showMenu(name) { menu = name; menuStack.push(name); scrollY = scrollTo = 0; N.refocus(); $('cig').hidden = true; if (mode === 'floor') mode = 'paused'; if (name === 'board') Board.show(); }
function hideMenus() { menu = null; menuStack = []; N.refocus(); }
function back() { menuStack.pop(); const p = menuStack.pop(); if (p) showMenu(p); else resume(); }
function resume() { hideMenus(); if (mode === 'paused') mode = cur ? 'game' : 'floor'; }
function toTitle() { mode = 'title'; $('top').hidden = true; menuStack = []; showMenu('main'); mode = 'title'; $('mainSub').textContent = save.money !== START || save.rounds ? `You have ${fmt(save.money)}. Don’t end up in debt.` : `${GAMES.length} casino games. ${fmt(START)} to start. Don’t end up in debt.`; }
async function play() { Music.start(); Sound.play('chip'); hideMenus(); mode = 'floor'; $('top').hidden = false; orbit.auto = true; await flyTo(orbitPos(), orbit.target, 1.4); if (save.money < 0) lastChance(-save.money); else if (save.money === 0) lastChance(0); else if ((save.stress || 0) >= 100) cigPrompt(true); }
function title(t, y) { say(t, 26, W / 2, y, GH_, 1, 1); }
function scrolls(top, bottom, full) { const most = Math.max(0, full - (bottom - top)); scrollTo = clamp(scrollTo + ((pad.held & 8 || pad.sy > 0.5) && most ? 320 * pad.dt : 0) - ((pad.held & 4 || pad.sy < -0.5) && most ? 320 * pad.dt : 0), 0, most); // the + Control Pad, a stick, or pointing at the arrows
  if (most) { const x = W - (wide ? 62 : 30), on = (y, up, ok) => { const h = N.over(x - 20, y - 20, 40, 40) && ok; N.disc(x, y, 17, h ? 0xffffff50 : ok ? 0xffffff24 : 0xffffff0c); say(up ? '⬆' : '⬇', 15, x, y, al(FG, ok ? 1 : 0.3), 0, 1); if (h && pad.held & 1) scrollTo = clamp(scrollTo + (up ? -380 : 380) * pad.dt, 0, most); }; on(top + 30, true, scrollTo > 0); on(bottom - 30, false, scrollTo < most); }
  scrollY += (scrollTo - scrollY) * Math.min(1, pad.dt * 14); return scrollY; }
const MENUS = {
  main() { const cx = W / 2; ['#b4232f', '#1f6fd1', '#11804a', '#1d1d22'].forEach((c, i) => { const x = cx - 57 + i * 38, y = 40 - Math.abs(Math.sin(clock_ * 1.75 - i * 0.35)) * 7; N.disc(x, y, 14, N.css(c)); for (let j = 0; j < 8; j++) N.disc(x + Math.cos(j * TAU / 8) * 12, y + Math.sin(j * TAU / 8) * 12, 1.7, 0xffffffc0); });
    say('GAMBLE', 56, cx + 2, 89, 0x3a0008ff, 1, 1); say('GAMBLE', 56, cx, 86, GH_, 1, 1); say('YOUR LIFE AWAY', 27, cx + 1, 130, 0x3a0008ff, 1, 1); say('YOUR LIFE AWAY', 27, cx, 128, 0xff5a7aff, 1, 1); say($('mainSub').textContent, 15, cx, 159, FG, 0, 1);
    N.first(); if (big(save.rounds ? 'Continue' : 'Play', cx - 150, 180, 300, 1, 44, 20)) play(); const two = [['Your stats', 'stats'], ['🏆 Leaderboard', 'board'], ['How to play', 'how'], ['Controls', 'pads'], ['Settings', 'settings'], ['Back to the Arcade', '']];
    two.forEach(([t, g], i) => { if (big(t, cx - 205 + (i % 2) * 210, 236 + Math.floor(i / 2) * 46, 200)) { if (g) showMenu(g); else { keep(); N.leave(); } } }); if (big(`v${VERSION} · Patch notes`, cx - 100, 380, 200, 0, 30, 14)) showMenu('notes'); },
  pause() { title('PAUSED', 62); const cx = W / 2; N.first(); if (big('Resume', cx - 150, 92, 300, 1)) return resume(); [['Your stats', 'stats'], ['🏆 Leaderboard', 'board'], ['How to play', 'how'], ['Controls', 'pads'], ['Settings', 'settings'], ['Patch notes', 'notes']].forEach(([t, g], i) => { if (big(t, cx - 205 + (i % 2) * 210, 144 + Math.floor(i / 2) * 46, 200)) showMenu(g); });
    if (big('Title screen', cx - 205, 290, 200)) { if (cur) { if (cur.leave) cur.leave(); cur = null; $('gp').hidden = true; scene.userData.spot.intensity = 0; } toTitle(); return; } if (big('Back to the Arcade', cx + 5, 290, 200)) { keep(); N.leave(); } },
  list() { title('PICK A GAME', 38); const n = wide ? 4 : 3, gap = 8, w = ((wide ? 700 : 560) - gap * (n - 1)) / n, x0 = (wide ? W - 700 : W - 30 - 560) / 2, h = 62, rows = Math.ceil(root0.length / n), y0 = 62 - scrolls(62, 418, rows * (h + gap)); N.clip(60, 418);
    root0.forEach((g, i) => { const x = x0 + (i % n) * (w + gap), y = y0 + Math.floor(i / n) * (h + gap); if (y > 418 || y < 60 - h) return; const r = y > 40 && y < 400 ? N.hot(x, y, w, h) : 0; N.rect(x, y, w, h, r & 1 ? 0xffffff34 : 0xffffff12, undefined, 11); N.line(x, y, w, h, 11, 1.1, r & 1 ? GH_ : 0xffffff22); say(g.icon, 22, x + 8, y + 20, FG); sayFit(g.name, 15, x + 42, y + 20, GH_, 0, 0, w - 48); flow(g.blurb, 11.5, x + 10, y + 39, w - 16, 13, 2, MU);
      if (r & 2) { Sound.play('click'); hideMenus(); if (cur) { if (cur.leave) cur.leave(); cur = null; } $('top').hidden = false; mode = 'floor'; enterGame(g); } }); N.clip(0, 480); if (big('Back', W / 2 - 100, 426, 200, 0, 36)) back(); },
  stats() { title('YOUR STATS', 44); const fav = Object.entries(save.played).sort((a, b) => b[1] - a[1])[0], fg = fav && GAMES.find(g => g.id === fav[0]), R = [['Money', fmt(save.money)], ['Richest ever', fmt(save.peak)], ['Biggest win', fmt(save.biggest)], ['Rounds played', save.rounds.toLocaleString()], ['Rounds won', save.wins.toLocaleString()], ['Killed by the casino', String(save.deaths)], ['Favourite game', fg ? fg.name : '–'], ['Games tried', Object.keys(save.played).length + ' / ' + GAMES.length]], w = wide ? 250 : 230;
    R.forEach(([a, b], i) => { const x = W / 2 - w - 5 + (i % 2) * (w + 10), y = 72 + Math.floor(i / 2) * 68; N.rect(x, y, w, 60, 0xffffff12, undefined, 11); say(a, 12.5, x + w / 2, y + 16, MU, 0, 1); slide(b, 20, x + 10, y + 39, GH_, 1, w - 20); });
    if (big(asked ? 'Press again to start over' : `Start over with ${fmt(START)}`, W / 2 - 150, 352, 300, 2)) { if (asked) { save.money = START; store(); hud(); Sound.play('chip'); asked = null; } else asked = clock_; } if (asked && clock_ - asked > 4) asked = null; say('Your stats stay, your money resets.', 12.5, W / 2, 401, MU, 0, 1); N.first(); if (big('Back', W / 2 - 100, 420, 200, 0, 36)) back(); },
  board() { title('🏆 ALL-TIME LEADERBOARD', 34); say('The richest anyone has ever been in the casino.', 13, W / 2, 59, MU, 0, 1); const B = Board, w = wide ? 620 : 540, x = (wide ? W : W - 30) / 2 - w / 2; if (B.me) say(B.me, 15, W / 2, 80, GH_, 0, 1); N.rect(x, 94, w, 300, 0x00000050, undefined, 12);
    if (!B.rows) say(B.note, 15, W / 2, 240, MU, 0, 1); else { const o = scrolls(98, 390, B.rows.length * 30); if (B.goto != null) { scrollTo = scrollY = clamp(B.goto * 30 - 130, 0, Math.max(0, B.rows.length * 30 - 292)); B.goto = null; } N.clip(98, 390);
      for (let i = Math.max(0, Math.floor(o / 30)); i < B.rows.length && i * 30 - o < 292; i++) { const r = B.rows[i], y = 98 + i * 30 - o; if (r.me) N.rect(x + 4, y + 1, w - 8, 28, 0xf5c04a38, undefined, 8); const c = r.r === 1 ? 0xffd34dff : r.r === 2 ? 0xd8dce4ff : r.r === 3 ? 0xe0935aff : FG; say('#' + r.r, 15, x + 14, y + 15, c); sayFit(r.n + (r.me ? ' (you)' : ''), 15, x + 74, y + 15, FG, 0, 0, w * 0.4); const v = fmt(r.v) + (r.cut ? '+' : ''), vw = lab(v, 15, 0).w, mx = w * 0.42; if (vw <= mx) say(v, 15, x + w - 14, y + 15, GH_, 0, 2); else { const d = vw - mx + 16, T = Math.min(14, 2.5 + d / 40), k = (clock_ % (T * 2)) / T, e = clamp((k < 1 ? k : 2 - k) * 1.3 - 0.15, 0, 1), lx = x + w - 14 - mx; N.clipx(lx, lx + mx); say(v, 15, lx - d * e, y + 15, GH_); N.clip(98, 390); } }
      N.clip(0, 480); say(B.rows.length === 1 ? '1 player on the board.' : B.rows.length + ' players on the board, from first to last.', 12.5, W / 2, 406, MU, 0, 1); } if (big('Back', W / 2 - 100, 424, 200, 0, 36)) back(); },
  how() { title('HOW TO PLAY', 44); const w = wide ? 620 : 560, x = W / 2 - w / 2; N.rect(x, 68, w, 316, 0xffffff10, undefined, 14); let y = 90; for (const t of ['You walk in with $80,000. Look around the casino floor and pick any game to sit down, or open the Games list.', 'Pick your chip at the bottom, then play. Every game has a How it works button with the rules and payouts.', 'You win about 4 rounds in 10. It will let you bet up to $10,000 more than you have, but end a round in debt and the casino worker ties you up and shoots you. Hit exactly $0 and you get one last 50/50 spin at the roulette wheel.', 'Losing raises your stress. Buy a pack of cigarettes for $100 to calm down. If your stress maxes out, you can’t bet again until you’ve had a smoke.']) y += flow(t, 16, x + 18, y, w - 36, 21, 8, FG) * 21 + 11; if (big('Back', W / 2 - 100, 404, 200)) back(); },
  pads() { title('CONTROLS', 44); const w = wide ? 640 : 590, x = W / 2 - w / 2; N.rect(x, 68, w, 322, 0xffffff10, undefined, 14); let y = 90; for (const [a, t] of [['Pointing', 'Point at a game or a button and press A. Hold B and move the remote to look around the casino. 1 and 2 go closer and further away.'], ['Nunchuk', 'The stick looks around, C and Z go closer and further away.'], ['Remote held sideways', 'The + Control Pad moves the hand from button to button. 2 presses, 1 goes back.'], ['Classic or GameCube controller', 'The + Control Pad moves the hand, A presses, B goes back. The left stick looks around, L and R go closer and further away.'], ['At a table', 'B stands up, + or Home opens the menu. The button to play with is already picked, so you can keep pressing A.'], ['Scratch cards', 'Hold A and rub, or press A on a panel.']]) { say(a, 15, x + 18, y, GH_); y += 18; y += flow(t, 14, x + 18, y, w - 36, 17, 4, FG) * 17 + 7; } if (big('Back', W / 2 - 100, 404, 200)) back(); },
  settings() { title('SETTINGS', 60); const w = 460, x = W / 2 - w / 2; N.rect(x, 96, w, 150, 0xffffff10, undefined, 14); say('Volume', 17, x + 20, 132, FG); say(Math.round(save.volume * 100) + '%', 17, x + w - 100, 132, GH_, 1, 1); for (const s of [-1, 1]) if (big(s < 0 ? '−' : '+', s < 0 ? x + w - 190 : x + w - 58, 114, 42, 0, 36, 20)) { save.volume = clamp(Math.round(save.volume * 10 + s) / 10, 0, 1); store(); Music.start(); }
    say('Lounge music', 17, x + 20, 202, FG); if (big(save.music ? 'On' : 'Off', x + w - 190, 184, 174, save.music ? 1 : 0, 36)) { save.music = !save.music; store(); Music.start(); } N.first(); if (big('Back', W / 2 - 100, 290, 200)) back(); },
  notes() { title('PATCH NOTES', 36); const w = wide ? 680 : 560, x = (wide ? W : W - 30) / 2 - w / 2; N.rect(x - 8, 58, w + 16, 358, 0x00000050, undefined, 12); const o = scrolls(64, 410, notes || 4000); N.clip(64, 410); let y = 76 - o; for (const [k, t] of NOTES) { const px = k ? 19 : 14, lh = k ? 24 : 18; if (k) y += 10; const n = y > 430 && notes ? 0 : y < -200 ? lines(t, px, w - 12).length : flow(t, px, x + (k ? 0 : 14), y, w - 12, lh, 12, k ? GH_ : FG); if (!k && y > -20) N.disc(x + 4, y, 2.5, G_); if (!n && notes) break; y += n * lh + 4; } if (!notes) notes = y + o - 64; N.clip(0, 480); if (big(menuStack.length > 1 ? 'Back' : 'Let’s play', W / 2 - 100, 426, 200, 0, 36)) { save.seenVersion = VERSION; store(); if (menuStack.length > 1) back(); else toTitle(); } },
};
const Board = (() => { const G = 'gamble-your-life-away', CAP = 60; let at = -1e9, got = null; const B = { rows: null, note: '', me: '', goto: null };
  function parse(t) { const s = String(t || ''), m = /\$\s*(∞|\d(?:\.\d+)?e\+?\d+|[\d,]+)/i.exec(s); if (!m) return { v: 0 }; const x = m[1]; if (x === '∞') return { v: Infinity }; if (/e/i.test(x)) return { v: +x };
    const gs = x.split(','), lastGroup = gs[gs.length - 1], cut = s.length >= CAP && m.index + m[0].length === s.length && gs.length > 1 && lastGroup.length < 3; if (cut) gs[gs.length - 1] = (lastGroup + '000').slice(0, 3); return { v: +gs.join(''), cut }; }
  function fill(list) { const me = N.me(), seen = new Set(), rows = []; for (const x of list || []) { const n = String(x.n || ''), k = n.toLowerCase(), p = parse(x.s); if (!n || seen.has(k) || !(p.v > 0)) continue; seen.add(k); rows.push({ n, v: p.v, cut: !!p.cut }); }
    if (me && save.rounds) { const k = me.toLowerCase(), o = rows.find(x => x.n.toLowerCase() === k), p = Math.round(save.peak) || 0; if (o) { if (p >= o.v) { o.v = p; o.cut = false; } } else if (p > 0) rows.push({ n: me, v: p }); }
    rows.sort((a, b) => (b.v > a.v) - (b.v < a.v) || a.n.localeCompare(b.n)); let rank = 0, last = null; rows.forEach((x, i) => { if (x.v !== last) { rank = i + 1; last = x.v; } x.r = rank; x.me = !!me && x.n.toLowerCase() === me.toLowerCase(); });
    const mine = rows.findIndex(x => x.me); B.me = mine >= 0 ? `You’re #${rows[mine].r} of ${rows.length} with ${fmt(rows[mine].v)}${rows[mine].cut ? '+' : ''}.` : me ? 'Play a round to get on the board.' : 'Sign in to your Arcade account in Settings to get on the board.'; B.goto = mine >= 0 ? mine : null; if (rows.length) B.rows = rows; else { B.rows = null; B.note = 'Nobody is on the board yet.'; } }
  B.show = () => { B.rows = null; B.me = ''; B.note = 'Loading the leaderboard…'; if (clock_ - at < 120 && got) return fill(got); if (!N.ask('/acct/top?g=' + G, (st, t) => { const j = st === 200 ? JSON.parse(t) : null; if (!j) { B.note = 'Couldn’t load the leaderboard. Check your connection and try again.'; return; } got = j.top || []; at = clock_; fill(got); })) B.note = 'Couldn’t load the leaderboard. Check your connection and try again.'; };
  B.fill = fill; return B; })();
function cigBox() { const w = 420, x = W / 2 - w / 2, y = 90; N.rect(0, 0, W, 480, 0x050203b3); N.rect(x, y, w, 300, 0x1a0d0ffa, undefined, 18); N.line(x, y, w, 300, 18, 1.5, 0xff4d5eff); say('🚬', 42, W / 2, y + 42, FG, 0, 1); say($('cigTitle').textContent.toUpperCase(), 21, W / 2, y + 88, 0xffb3b9ff, 1, 1); flow($('cigText').textContent, 15, x + 24, y + 116, w - 48, 20, 5, MU); N.first();
  if (big($('cigBuy').textContent, x + 50, y + 196, w - 100, 1)) $('cigBuy').onclick(); else if (!$('cigNo').hidden && big('Not now', x + 50, y + 244, w - 100)) $('cigNo').onclick(); }
function pickColour() { lcPick = null; $('lc').hidden = false; N.refocus(); return new Promise(res => { lcPick = c => { Sound.play('chip'); $('lc').hidden = true; res(c); }; }); }
let lcPick = null;
function lcBox() { say('One spin. Pick your colour.', 22, W / 2, 150, FG, 0, 1); N.first(); for (const [c, x, k] of [['red', W / 2 - 170, 0xb4232fff], ['black', W / 2 + 10, 0x1d1d22ff]]) { const h = N.hot(x, 180, 160, 70); N.rect(x, 180, 160, 70, k, undefined, 14); N.line(x, 180, 160, 70, 14, h & 1 ? 3.5 : 1.5, GH_); say(c.toUpperCase(), 26, x + 80, 215, FG, 1, 1); if (h & 2 && lcPick) { const f = lcPick; lcPick = null; f(c); return; } } }
function subs() { const s = $('sub'), t = s.t; if (!t || +s.style.opacity === 0) return; const m = /^<em>(.*?)<\/em>(.*)$/.exec(t), y = 408, full = t.replace(/<[^>]*>/g, ''); const px = lab(full, 20, 0).w > W - 50 ? 16 : 20; for (const [o, c1, c2] of [[1.5, 0x000000ff, 0x000000ff], [0, 0xff8a8aff, FG]]) if (m && lab(full, px, 0).w <= W - 30) { const w0 = lab(m[1], px, 0).w, x = W / 2 - lab(full, px, 0).w / 2; say(m[1], px, x + o, y + o, c1); say(m[2], px, x + w0 + o, y + o, c2); } else flow(full, px, 25 + o, y + o, W - 50, 22, 3, c2, true); }
function gameView(g) { const [p, t] = g.cam || CAMS[g.type], T = new THREE.Vector3(...t), P = new THREE.Vector3(...p), k = Math.max(1, 1.45 / camera.aspect) * (g.type === 'machine' || g.type === 'wheel' ? 1.16 : 1); P.sub(T).multiplyScalar(k).add(T); return [g.g.localToWorld(P), g.g.localToWorld(T)]; } // (a little further from the tall ones: the money's in front of their tops)
const pad = { dt: 0, x: 0, y: 0, lx: 0, ly: 0, ptr: 0, down: 0, held: 0, rep: 0, sx: 0, sy: 0 };
function floorUI() { let on = null; if (camTween || menu || dead || smoking || !$('cig').hidden) { hover = null; return; } const grab = pad.held & 2;
  const P = new THREE.Vector3(), list = []; for (const g of root0) { const p = g.g.position; P.set(p.x, HIT[g.type][1] * 0.4, p.z); const s = N.screen(P); if (!s) continue; P.set(p.x, LABEL_Y[g.type], p.z); const q = N.screen(P); if (!q || s[0] < 20 || s[0] > W - 20 || s[1] < 62 || s[1] > 470) continue; P.copy(p).sub(camera.position); list.push([P.length(), g, s, q]); }
  list.sort((a, b) => a[0] - b[0]); for (const [d, g, s, q] of list) { const r = clamp(Math.max(HIT[g.type][0], HIT[g.type][2]) / 2 * 430 / d, 13, 60), top = q[1] - 9, hh = Math.max(20, s[1] + r * 0.6 - top); if (on || grab) continue; const h = N.hot(s[0] - r, top, r * 2, hh); if (h & 1) on = g; if (h & 2) { Sound.play('click'); hover = null; enterGame(g); return; } }
  if (on !== hover) hover = on; if (on) { const t = `${on.icon} ${on.name} · ${on.blurb}`, w = lab(t, 14.5, 0).w + 24, p = on.g.position; P.set(p.x, LABEL_Y[on.type], p.z); const s = N.screen(P); if (s) { const x = clamp(s[0] - w / 2, 10, W - w - 10), y = clamp(s[1] - 46, 62, 430); N.rect(x, y, w, 28, 0x0a0506ee, undefined, 9); N.line(x, y, w, 28, 9, 1.3, G_); say(t, 14.5, x + 12, y + 14, FG); } }
  else { const t = 'Pick a game to sit down · hold B to look around', w = lab(t, 13.5, 0).w + 30; N.rect(W / 2 - w / 2, 440, w, 27, 0x0a0506c0, undefined, 13); N.line(W / 2 - w / 2, 440, w, 27, 13, 1, LN); say(t, 13.5, W / 2, 453.5, MU, 0, 1); } }
let wantMenu = false;                              // + or Home, remembered until the camera has arrived
function floorPad(dt) { if (mode !== 'floor' || camTween || dead || busy) return; if (wantMenu) { wantMenu = false; Sound.play('click'); showMenu('pause'); return; }
  let dx = 0, dy = 0; if (pad.held & 2 && pad.ptr && !(pad.down & 2)) { dx = pad.x - pad.lx; dy = pad.y - pad.ly; } dx -= Math.abs(pad.sx) > 0.15 ? pad.sx * 260 * dt : 0; dy -= Math.abs(pad.sy) > 0.15 ? pad.sy * 200 * dt : 0;
  if (dx || dy) { orbit.auto = false; orbit.yaw -= dx * 0.005; orbit.pitch = clamp(orbit.pitch + dy * 0.004, 0.25, 1.35); } const z = (pad.held & 4096 || (pad.held & 1025) === 1024 ? 1 : 0) - (pad.held & 2048 || (pad.held & 514) === 512 ? 1 : 0); if (z) { orbit.dist = clamp(orbit.dist + z * 30 * dt, 18, 80); orbit.auto = false; } if (pad.down) orbit.auto = false; }
let gone = 0;
globalThis.FRAME = (dt, x, y, ptr, down, held, r, sx, sy) => { dt = Math.min(0.05, dt); clock_ += dt; Object.assign(pad, { dt, lx: pad.x, ly: pad.y, x, y, ptr, down, held, rep: r, sx, sy }); moneyT = Math.max(0, moneyT - dt / 0.6);
  for (let i = 0; i < LATER.length; i++) if (LATER[i].at <= clock_) { const f = LATER.splice(i--, 1)[0].f; f(clock_ * 1000); } if (keptAt >= 0 && clock_ > keptAt) keep(); if (rep) { if (!(held & 1)) rep = null; else if ((rep.t -= dt) < 0) { rep.t = 0.09; rep.f(); } } if (dl && (dl.t += dt) > 1.4) dl = null;
  if (down & 2 && !dead && !busy && $('cig').hidden) { if (menu && menu !== 'main') { Sound.play('click'); if (menu === 'notes') { save.seenVersion = VERSION; store(); } if (menuStack.length > 1 || mode !== 'title') back(); else toTitle(); } else if (!menu && mode === 'game' && !camTween) leaveGame(); } if (down & 320) wantMenu = true; if (menu || dead || mode === 'title' || !$('cig').hidden) { if (wantMenu && menu === 'pause') resume(); wantMenu = false; } else if (wantMenu && mode === 'game' && !camTween) { wantMenu = false; if (busy || roundOpen) msg('Finish this round first.', 'bad'); else { mode = 'paused'; showMenu('pause'); } } else floorPad(dt);
  runTweens(dt); runFx(dt); runSmoke(dt); if (cur) { if (cur.update) cur.update(dt); } else if (mode === 'floor') for (const g of GAMES) if (g.update && g.id !== 'keno' && g.id !== 'pick3') g.update(dt);
  if ((mode === 'floor' || mode === 'title' || mode === 'paused') && !camTween && !dead && !cur) { if (orbit.auto || mode !== 'floor') orbit.yaw += dt * 0.05; camera.position.copy(orbitPos()); look.copy(orbit.target); camera.lookAt(look); }
  if (cur !== lastCur) { lastCur = cur; rulesOn = false; N.refocus(); } viewOff = lerp(viewOff, mode === 'game' ? panelH : 0, 1 - Math.exp(-dt * 8)); if (viewOff < 1) viewOff = 0;
  const near = !!cur || dead || camera.position.y < 9; for (const g of GAMES) { g.ring.material.opacity = g === hover && mode === 'floor' ? 0.75 + Math.sin(clock_ * 6.7) * 0.2 : 0; g.ring.visible = g === hover; g.label.visible = mode === 'floor' && !camTween && !dead && !smoking; }
  N.view(!near, viewOff, scene.userData.spot.intensity / 1.4, scene.userData.spot.position); };
globalThis.UI = () => { const st = $('top').hidden ? 0 : Math.max(0, ((save.stress || 0) - 70) / 45) * (0.8 + 0.2 * Math.sin(clock_ * 5.7)); if (st > 0 && !dead) { const c = 0x78000000 + Math.round(st * 130) >>> 0, z = 0x78000000; N.grad(0, 0, W * 0.3, 480, c, z, z, c); N.grad(W * 0.7, 0, W * 0.3, 480, z, c, c, z); N.grad(0, 0, W, 130, c, c, z, z); N.grad(0, 350, W, 130, z, z, c, c); }
  const r = +$('red').style.opacity || 0; if (r) { const c = 0x8c000000 + Math.round(r * 150) >>> 0, z = 0x50000000 + Math.round(r * 40) >>> 0; N.grad(0, 0, W, 240, c, c, z, z); N.grad(0, 240, W, 240, z, z, c, c); }
  const cig = !$('cig').hidden; N.block(!!menu || cig); N.nav(!(mode === 'paused' && menu && /notes|board/.test(menu))); if (!menu && !cig && mode === 'floor') floorUI(); topBar(); if (mode === 'game' || mode === 'paused' && cur) panel(); else panelH = 0; N.block(false);
  if (menu) { N.rect(0, 0, W, 480, menu === 'main' ? 0x0a050660 : 0x0a0506d8); const m = MENUS[menu]; if (m) m(); } if (cig) cigBox(); if (!$('lc').hidden && lcPick) lcBox(); subs();
  const b = $('black'), bo = +b.style.opacity || 0; gone += clamp(bo - gone, -pad.dt / 1.2, bo > gone && /none/.test(b.style.transition || 'none') ? 1 : pad.dt); if (gone > 0.01) N.rect(0, 0, W, 480, Math.round(gone * 255)); if (+$('gameover').style.opacity) say('GAME OVER', 64, W / 2, 230, 0xd0283aff, 1, 1); };
$('cig').hidden = $('lc').hidden = $('gp').hidden = $('top').hidden = true; $('gpCtl'); $('gpBets'); $('gpMsg');
buildHall(); N.got(0.45); buildStations(); N.got(0.95); for (const g of GAMES) { g.label.far = true; } scene.add(camera); N.world(scene, camera); camera.position.copy(orbitPos()); look.copy(orbit.target); hud();
if (save.seenVersion !== VERSION) { mode = 'title'; toTitle(); menuStack = []; showMenu('notes'); mode = 'title'; } else toTitle(); Music.start();
 