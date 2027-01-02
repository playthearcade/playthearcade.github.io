// Plays Cube Tower Defense with the website's own code and writes down what happens: node tests/cube_ref.cjs <cube-tower-defense/index.html> <from> <to>
const fs = require('fs'), html = fs.readFileSync(process.argv[2], 'utf8'), from = +process.argv[3], to = +process.argv[4];
const three = html.slice(html.indexOf('!function(t,e){"object"=='), html.indexOf('</script>', html.indexOf('!function(t,e){"object"==')));
let src = html.slice(html.indexOf("(function () {\n'use strict';\nconst $ ="), html.lastIndexOf('})();') + 5);
const swap = (a, b) => { if (!src.includes(a)) throw Error('the page has changed: ' + a); src = src.replace(a, () => b); };
// looks only, and they roll dice: left out
swap('function addFx(obj, pos, vel, life, grow = 0, grav = 0) {', 'function addFx() { return;'); swap('function burst(p, color, n, s) {', 'function burst() { return;'); swap('function puffRing(x, z) {', 'function puffRing() { return;');
swap("for (let i = 0; i < 2; i++) { const s = sprite(Math.random()", "for (let i = 0; i < 0; i++) { const s = sprite(Math.random()"); swap('for (let i = 0; i < 7; i++) { const a = t.aim', 'for (let i = 0; i < 0; i++) { const a = t.aim');
swap('for (let i = 0; i < 8; i++) addFx(', 'for (let i = 0; i < 0; i++) addFx('); swap("if (s.kind === 'rocket' && Math.random() < 0.8)", 'if (false)');
swap('SKIN[(Math.random() * SKIN.length) | 0]', 'SKIN[0]'); swap('rand(-0.3, 0.3), rand(0.9, 1.6), rand(-0.18, 0.18)', '0, 1, 0');
swap('renderAvatars();\nbuildBoard();', ''); swap('\ntick();\n', '\n'); swap('function coinPop(p, n) {', 'function coinPop() { return;');
swap("if (/debug/.test(location.search)) window.__td =", `out({ TTYPES, ORDER, NEW_ORDER, UPG, towers, enemies, tanks, bombs, shots, OBST, profile, settings, canPlace, placeTower, buyUpgrade, sellTower, startWave, startGame, posAt, levelOf,
  get state() { return state; }, get coins() { return coins; }, set coins(v) { coins = v; }, get wave() { return wave; }, set wave(v) { wave = v; }, get hp() { return baseHp; }, get kills() { return kills; }, get inWave() { return inWave; }, get q() { return spawnQ; }, hold(v) { placing = v; }, tdn(v) { window.TDN = globalThis.TDN = v; },
  step(dt) { updateWaves(dt); updateEnemies(dt); if (state === 'play') { updateTowers(dt); updateBombs(dt); updateShots(dt); updateTanks(dt); } } }); if (/debug/.test(location.search)) window.__td =`);
src = src.slice(0, src.indexOf('// 1.3: online co-op and versus')) + '})();';
const el = new Proxy(function () {}, { get: (t, k) => k === 'length' ? 0 : k === Symbol.toPrimitive ? () => 1 : k === Symbol.iterator ? function* () {} : el, set: () => true, apply: () => el, construct: () => el });
let z = 1; const rand = () => { z = (z + 0x6D2B79F5) | 0; let t = Math.imul(z ^ z >>> 15, 1 | z); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const mod = { exports: {} }; new Function('exports', 'module', 'define', three)(mod.exports, mod, undefined); const T = { ...mod.exports, WebGLRenderer: class { constructor() { return el; } }, CanvasTexture: T0(mod.exports.Texture) };
function T0(Tx) { return class extends Tx { constructor() { super(); } }; }
const M = Object.create(Math); for (const k of Object.getOwnPropertyNames(Math)) M[k] = Math[k]; M.random = rand; M.hypot = (a, b) => Math.sqrt(a * a + b * b);
const doc = { getElementById: () => el, querySelectorAll: () => [], querySelector: () => el, createElement: () => el, body: el }, win = { addEventListener() {}, devicePixelRatio: 1 };
let X; const quiet = () => 0;
new Function('document', 'window', 'localStorage', 'requestAnimationFrame', 'performance', 'setTimeout', 'clearTimeout', 'Math', 'THREE', 'addEventListener', 'location', 'devicePixelRatio', 'out', src)(doc, win, { getItem: () => null, setItem() {} }, quiet, { now: () => 0 }, quiet, quiet, M, T, quiet, { search: '' }, 1, x => { X = x; });
const KINDS = [...X.ORDER.slice(0, 9), ...X.NEW_ORDER, 'depot', 'farm'], EK = ['red', 'green', 'purple', 'king'], f = v => (v + 1e-9).toFixed(4).replace(/^-(0\.0000)$/, '$1'), out = [];
const mulberry = a => () => { a |= 0; a = a + 0x6D2B79F5 | 0; let t = Math.imul(a ^ a >>> 15, 1 | a); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
if (from === 0) for (const k of KINDS) for (const b of ['A', 'B']) { const q = { ...X.TTYPES[k] }, F = ['range', 'rate', 'dmg', 'splash', 'slow', 'slowK', 'cone', 'spread', 'interest', 'tankHp', 'tankDmg', 'tankSpeed', 'multi', 'extra', 'cluster', 'maxTanks', 'income', 'intMax']; for (let l = 0; l < 3; l++) { X.UPG[k][b].lv[l].f(q); out.push(`U ${k} ${b} ${l} ` + F.map(n => f(q[n] || 0)).join(' ')); } }
for (let g = from; g < to; g++) {
  let q = (g * 7919 + 1) >>> 0; const lr = n => { q = (Math.imul(q, 1103515245) + 12345) >>> 0; return (q >>> 16) % n; };
  z = g * 977 + 5; const vs = g % 4 === 1, coop = g % 4 === 2, seed = g * 31337;
  X.tdn(vs ? { on: true, mode: 'vs', waveRand: w => mulberry(seed + w * 9973), placed() {}, upgrade: () => false, upgraded() {}, sell: () => false, sold() {}, cleared() {}, onOver() {} } : coop ? { on: true, mode: 'coop', gc: 0, side: () => 'h', placed(t) { t.o = 'h'; }, upgrade: () => false, upgraded() {}, sell: () => false, sold() {}, cleared() {}, onOver() {} } : undefined);
  X.settings.autoWave = g % 3 === 0;
  X.OBST.length = 0; for (let i = 0; i < 30; i++) X.OBST.push({ x: lr(620) / 10 - 31, z: lr(340) / 10 - 17, r: .5 + lr(9) / 10 });
  X.profile.xp = X.profile.best = 0; X.startGame(); if (g % 5 === 4) X.wave = 12 + lr(6);
  const dt = [1 / 60, 2 / 60, 3 / 60, .05][g % 4], rich = g % 3;
  for (let k = 0; k < 7000 && X.state === 'play'; k++) {
    if (lr(25) === 0) {
      const a = lr(10), i = X.towers.length ? lr(X.towers.length) : 0;
      if (a < 6) { const kind = KINDS[lr(36)], x = lr(640) / 10 - 32, y = lr(360) / 10 - 18; if (X.coins >= X.TTYPES[kind].price) { X.hold(kind); X.placeTower(kind, x, y); X.hold(null); } }
      else if (a < 8 && X.towers.length) X.buyUpgrade(X.towers[i], lr(2) ? 'B' : 'A'); else if (a === 8 && X.towers.length && lr(3) === 0) X.sellTower(X.towers[i]); else if (a === 9) X.startWave();
      if (rich && lr(4) === 0) X.coins += 150 * rich;
    }
    X.step(dt);
    if (k % 30 === 0 || X.state !== 'play') out.push(`${g} ${k} w${X.wave} ${X.inWave ? 1 : 0} ${f(X.hp)} c${X.coins} k${X.kills} q${X.q.length} x${X.profile.xp} T${X.towers.length} b${X.bombs.length} s${X.shots.length} t` + X.tanks.map(t => f(t.d) + ',' + f(t.hp)).join(' ') + ' | ' + X.enemies.slice(0, 12).map(e => `${EK.indexOf(e.key)}:${f(e.d)},${f(e.hp)},${f(e.slow)}`).join(' ') + ' | ' + X.towers.slice(0, 8).map(t => `${KINDS.indexOf(t.kind)}:${f(Math.atan2(Math.sin((t.aim || t.g).rotation.y), Math.cos((t.aim || t.g).rotation.y)) * ('depot farm'.includes(t.kind) ? 0 : 1))},${f(t.cd)},${t.kills},${t.spent},${t.up.lvl}`).join(' '));
  }
}
process.stdout.write(out.join('\n') + '\n');
