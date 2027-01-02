// Plays Space Strike with the website's own code and writes down what happens: node tests/space_ref.cjs <space-strike/index.html> <from> <to>
const fs = require('fs'), html = fs.readFileSync(process.argv[2], 'utf8'), from = +process.argv[3], to = +process.argv[4];
let src = html.slice(html.indexOf('(function(){\n  "use strict";'), html.lastIndexOf('})();') + 5);
const swap = (a, b) => { if (!src.includes(a)) throw Error('the page has changed: ' + a); src = src.replace(a, b); };
// looks only, and they roll dice: left out
swap('function boom(x, y, color, count, power){', 'function boom(){ return;'); swap('function updateStars(dt, factor){', 'function updateStars(){ return;');
swap("game.trailTimer = 0.045;", "return;"); swap('function addShake(v){', 'function addShake(){ return;');
swap("  // keep the menu looking alive", "  out({ game, save, settings, keys, pointer, LEVELS, ENEMY, startRun, startLevel, update });");
const el = new Proxy(function () {}, { get: (t, k) => k === 'length' ? 0 : k === Symbol.toPrimitive ? () => 0 : k === 'dataset' || k === 'style' || k === 'classList' ? el : el, set: () => true, apply: () => el });
let z = 1, due = [];
const rand = () => { z = (z + 0x6D2B79F5) | 0; let t = Math.imul(z ^ z >>> 15, 1 | z); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const M = Object.create(Math); for (const k of Object.getOwnPropertyNames(Math)) M[k] = Math[k]; M.random = rand;
let X;
const doc = { getElementById: () => el, querySelectorAll: () => [], createElement: () => el };
new Function('document', 'window', 'localStorage', 'requestAnimationFrame', 'performance', 'setTimeout', 'Math', 'out', src)(doc, { addEventListener() {}, devicePixelRatio: 1 }, { getItem: () => null, setItem() {} }, () => 0, { now: () => 0 }, (f, ms) => due.push({ f, t: ms / 1000 }), M, x => { X = x; });
const { game: G } = X, D = ['relaxed', 'normal', 'arcade'], STATE = { playing: 0, clear: 1, over: 2 }, ES = ['wait', 'enter', 'form', 'dive', 'return'], out = [];
const f = v => v.toFixed(4).replace(/^-(0\.0000)$/, '$1');
if (from === 0) { X.LEVELS.forEach((l, i) => out.push(`L ${i} ${l.world} ${l.name} ${l.cols} ${l.rows} ${l.speed} ${f(l.diveRate)} ${l.bullet} ${l.bg} ${l.boss} ` + l.types.map(t => { const e = X.ENEMY[t]; return [e.hp, e.r, e.score, e.color, e.bullet, e.fire === 'spread' ? 1 : 0, e.big ? 1 : 0, e.dive === 'straight' ? 1 : 0, f(e.fireMin), f(e.fireMax), f(e.drop), e.weave || 0, f(e.speedScale || 0)].join(','); }).join(' '))); }
for (let g = from; g < to; g++) {
  let q = (g * 7919 + 1) >>> 0; const lr = n => { q = (Math.imul(q, 1103515245) + 12345) >>> 0; return (q >>> 16) % n; };
  z = g * 977 + 5; X.settings.difficulty = D[g % 3]; due = [];
  X.startRun(g * 37 % 100);
  let ax = 0, ay = 0, fire = 1, aim = 0, k = 0, levels = 0;
  for (; k < 9000; k++) {
    if (lr(18) === 0) { ax = lr(3) - 1; ay = lr(3) - 1; fire = lr(8) > 0; aim = lr(5) === 0; X.pointer.x = lr(961); X.pointer.y = lr(721); }
    X.keys.clear(); if (ax < 0) X.keys.add('ArrowLeft'); if (ax > 0) X.keys.add('KeyD'); if (ay < 0) X.keys.add('ArrowUp'); if (ay > 0) X.keys.add('KeyS'); if (fire) X.keys.add('Space'); X.pointer.active = !!aim;
    const dt = lr(40) === 0 ? .05 : 1 / 60;
    X.update(dt);
    for (const o of due) o.t -= dt; for (const o of due.filter(o => o.t <= 0)) { due.splice(due.indexOf(o), 1); o.f(); }
    const p = G.player, b = G.boss;
    if (k % 20 === 0 || G.state !== 'playing') out.push(`${g} ${k} ${STATE[G.state]} ${G.score} ${G.lives} ${G.shots} ${G.hits} ${G.kills} ${f(p.x)} ${f(p.y)} ${p.power}${+p.shield}${+p.dead} ${f(p.invuln)} b${G.bullets.length} e${G.ebullets.length} u${G.powerups.length} B${b ? f(b.x) + ',' + f(b.y) + ',' + b.hp : ''} ` + G.enemies.map(e => e.alive ? ES.indexOf(e.state) + ':' + f(e.x) + ',' + f(e.y) + ',' + e.hp : '-').join(' ') + ' ' + G.ebullets.slice(0, 4).map(e => f(e.x) + ',' + f(e.y)).join(' '));
    if (G.state === 'over') break;
    if (G.state === 'clear') { if (++levels === 3) break; X.startLevel((G.levelIndex + 1) % 100); }
  }
}
process.stdout.write(out.join('\n') + '\n');
