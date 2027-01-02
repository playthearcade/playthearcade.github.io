// Plays Sproutling with the website's own code and writes down what happens: node tests/sprout_ref.cjs <sproutling/index.html> <from> <to>
const fs = require('fs'), html = fs.readFileSync(process.argv[2], 'utf8'), from = +process.argv[3], to = +process.argv[4];
const a = html.indexOf('const T=16'), blocks = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m => m[1]);
let src = blocks.find(s => s.includes('function genLevel'));
const swap = (x, y) => { if (!src.includes(x)) throw Error('the page has changed: ' + x); src = src.replace(x, y); };
swap('function burst(x,y,n,cols,sp=2,grav=.15,life=30){', 'function burst(){return;');            // looks only, and they roll dice
swap('function renderPlay(){', 'function renderPlay(){return;');
swap('const ov=(a,b)=>', 'window.hook={BIOMES,genLevel,courseLevel,G,cam,ENT_OK:()=>ENT_OK,start:startLevel,setW:w=>{W=w},step(i){inp=i;updPlay()},after(){stT++;updClear()},get state(){return state},set state(v){state=v},get L(){return L},get P(){return P}};const ov=(a,b)=>');
const ctx2 = new Proxy(function () {}, { get: (t, k) => k === Symbol.toPrimitive ? () => 0 : k === 'length' ? 0 : k === 'width' || k === 'height' ? 16 : k === 'data' ? new Uint8ClampedArray(4096) : ctx2, set: () => true, apply: () => ctx2 });
const el = new Proxy(function () {}, { get: (t, k) => k === Symbol.toPrimitive ? () => 0 : k === 'width' ? 320 : k === 'height' ? 224 : k === 'length' ? 0 : k === 'getContext' ? () => ctx2 : ctx2, set: () => true, apply: () => ctx2 });
let z = 1;
const rand = () => { z = (z + 0x6D2B79F5) | 0; let t = Math.imul(z ^ z >>> 15, 1 | z); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const M = Object.create(Math); for (const k of Object.getOwnPropertyNames(Math)) M[k] = Math[k]; M.random = rand;
const win = { addEventListener() {}, innerWidth: 320, innerHeight: 224, devicePixelRatio: 1, __noAutoPause: 1 };
const doc = { getElementById: () => el, createElement: () => el, querySelector: () => el, querySelectorAll: () => [], addEventListener() {}, body: el, head: el };
new Function('document', 'window', 'localStorage', 'requestAnimationFrame', 'performance', 'Math', 'addEventListener', 'matchMedia', 'navigator', 'innerWidth', 'innerHeight', 'fetch', src)(doc, win, { getItem: () => null, setItem() {} }, () => 0, { now: () => 0 }, M, () => 0, () => ({ matches: false }), {}, 320, 224, () => Promise.reject());
const X = win.hook, { G } = X, out = [], f = v => v.toFixed(4).replace(/^-(0\.0000)$/, '$1');
const KIND = ['blob', 'beetle', 'spiky', 'bat', 'hopper', 'shooter', 'ember', 'icicle', 'shell', 'boss', 'cp', 'plath', 'platv'], IN = { coin: 1, pow: 2, life: 3, multi: 4 }, MODE = ['story', 'test', 'course'];
const level = (L, t) => {
  let h = 7; for (const v of L.map) h = (Math.imul(h, 31) + v) >>> 0;
  let c = 0; for (const [i, k] of [...L.contents].sort((p, q) => p[0] - q[0])) c = (Math.imul(c, 31) + i * 5 + IN[k]) >>> 0;
  out.push(`V ${t} ${L.w} ${h} ${c} ${L.arena ? L.arena.x0 : -1} ${L.goalDef ? L.goalDef.tx + ',' + L.goalDef.ty : ''} s ` + L.spawns.map(s => KIND.indexOf(s.type) + ',' + s.tx + ',' + s.ty).join(' ') + ' d ' + L.deco.map(d => d.x + ',' + d.y + ',' + d.k).join(' ') + ' p ' + L.platDefs.map(p => p.kind === 'h' ? `h${p.x0},${p.x1},${p.y}` : `v${p.x},${p.y0},${p.y1}`).join(' '));
};
if (from === 0) for (let i = 0; i < 60; i++) level(X.genLevel(i >> 2, i & 3), i);
for (let g = from; g < to; g++) {
  let q = (g * 7919 + 1) >>> 0; const lr = n => { q = (Math.imul(q, 1103515245) + 12345) >>> 0; return (q >>> 16) % n; };
  z = g * 977 + 5;
  X.setW([320, 416, 300][g % 3]);
  Object.assign(G, { lives: 5, score: 0, gems: lr(100), power: lr(3), cp: null, mode: 'story', runT: 0, wi: (g >> 2) % 15, li: g & 3 });
  if (g % 5 === 4) {                                                                            // a made-up course
    const w = 40 + lr(80), map = new Uint8Array(w * 14), ents = [];
    for (let x = 0; x < w; x++) { if (lr(9) || x < 6) { map[12 * w + x] = lr(6) ? 1 : 10; map[13 * w + x] = 1; } else if (lr(2)) map[13 * w + x] = 8; }
    for (let i = 0; i < w; i++) { const x = 5 + lr(w - 5), y = 4 + lr(8); map[y * w + x] = [2, 14, 3, 12, 13, 4, 5, 6, 10, 9, 7, 11][lr(12)]; }
    let cp = 0;
    for (let i = 0; i < w / 4; i++) { const k = ['blob', 'beetle', 'spiky', 'hopper', 'bat', 'shooter', 'ember', 'icicle', 'plath', 'platv', 'cp'][lr(11)], x = 6 + lr(w - 6), y = 3 + lr(9); if (k === 'cp' && cp++) continue; map[y * w + x] = 0; ents.push([k, x, y]); }
    map[11 * w + w - 3] = 0;
    const C = { name: 'x', t: lr(15), w, map, ents, s: [2, 11], g: [w - 3, 11], verified: false };
    out.push('C ' + C.t + ' ' + w + ' ' + [...map].join(',') + ' ' + ents.map(e => KIND.indexOf(e[0]) + ',' + e[1] + ',' + e[2]).join(' '));
    G.mode = g % 2 ? 'course' : 'test'; G.course = { C, n: 'x' }; level(X.courseLevel(C), 'c');
  }
  X.start(false); X.state = 'play';
  // somewhere else in the level, to see all of it
  if (g % 4 && !X.L.custom) { const tx = lr(X.L.w - 30); for (let ty = 0; ty < 13; ty++) if (!X.L.map[ty * X.L.w + tx] && [1, 5, 10].includes(X.L.map[(ty + 1) * X.L.w + tx])) { X.P.x = tx * 16; X.P.y = (ty + 1) * 16 - X.P.h; X.cam.x = Math.max(0, X.P.x - 60); break; } }
  if (g % 4 === 3 && X.L.arena) X.P.x = (X.L.arena.x0 + 1) * 16, X.P.y = 190 - X.P.h, X.cam.x = X.P.x - 100;
  let dir = 1, jump = 0, run = 0, pj = false, pr = false, deaths = 0;
  for (let k = 0; k < 4000; k++) {
    if (lr(50) === 0) dir = lr(7) ? 1 : -1; if (lr(200) === 0) dir = 0; if (lr(14) === 0) jump = 4 + lr(24); if (lr(40) === 0) run = lr(3) ? 1 : 0; if (X.P.power === 2 && lr(20) === 0) run ^= 1;
    if (X.L.bossOn && lr(12) === 0) dir = lr(3) - 1;
    if (lr(900) === 0) X.P.power < 2 && (G.lives += 0);
    const j = jump-- > 0;
    if (X.state === 'play') X.step({ l: dir < 0, r: dir > 0, J: j, run: !!run, p: { J: j && !pj, run: !!run && !pr } }); else X.after();
    pj = j; pr = !!run;
    const { P, L } = X;
    if (k % 15 === 0 || X.state !== 'play') out.push(`${g} ${k} ${G.score} ${G.lives} ${G.gems} ${G.time} ${f(P.x)} ${f(P.y)} ${f(P.vx)} ${f(P.vy)} ${P.power}${+P.dead}${+P.onGround} ${P.inv} c${f(X.cam.x)} f${L.fires.length} s${L.shots.map(s => f(s.x) + ',' + f(s.y)).join(';')} i${L.items.map(s => f(s.x) + ',' + f(s.y)).join(';')} p${L.plats.slice(0, 4).map(s => f(s.x) + ',' + f(s.y)).join(';')} e ` + L.enemies.filter(e => e.active).map(e => KIND.indexOf(e.type) + ',' + f(e.x) + ',' + f(e.y) + (e.type === 'boss' ? ',' + e.hp : '')).join(' '));
    if (P.gone) { if (++deaths > 3) break; G.power = lr(3); G.mode === 'story' ? 0 : 0; X.start(G.cp != null); X.state = 'play'; out.push('again'); }
    if (X.state === 'clear' && !(k % 7)) { out.push('clear ' + L.endT); break; }
  }
}
process.stdout.write(out.join('\n') + '\n');
