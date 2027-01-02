'use strict';
// What the page finds in a browser, in as far as its casino needs it. N is the Wii (gyjs.c).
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
// three.js, as far as it goes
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
