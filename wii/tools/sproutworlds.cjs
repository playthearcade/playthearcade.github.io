// Sproutling's fifteen worlds, out of the website's page: node tools/sproutworlds.cjs <sproutling/index.html> > source/sproutworld.c
const fs = require('fs'), html = fs.readFileSync(process.argv[2], 'utf8');
const a = html.indexOf('const BIOMES=['), b = html.indexOf('\n];', a);
if (a < 0 || b < 0) throw Error('the page has changed');
const W = new Function(html.slice(a, b + 3) + ';return BIOMES')();
const EN = ['blob', 'beetle', 'spiky', 'bat', 'hopper', 'shooter'], SEG = ['flat', 'gap', 'step', 'blocks', 'stairs', 'pillars', 'plats', 'coins', 'spikes', 'turret', 'lift', 'spring', 'icicles'];
const hex = c => '0x' + c.slice(1).toLowerCase() + 'ff', arr = (l, n) => '{' + Array.from({ length: n || l.length }, (_, i) => l[i] ? hex(l[i]) : '0').join(', ') + '}', str = JSON.stringify;
const at = (l, k) => { const i = l.indexOf(k); if (i < 0) throw Error('new: ' + k); return i; };
if (W.length !== 15) throw Error('not 15 worlds');
let o = '// Made by tools/sproutworlds.cjs from the website\'s own page. Don\'t edit.\n#include "sproutgame.h"\nconst SrWorld sr_world[SR_NW] = {\n';
for (const w of W) o += `  {.name = ${str(w.name)}, .boss = ${str(w.bossName)}, .levels = {${w.levels.map(str).join(', ')}},
   .npool = ${w.pool.length}, .pool = {${w.pool.map(k => at(EN, k)).join(', ')}}, .nsegs = ${Object.keys(w.segs).length}, .segs = {${Object.entries(w.segs).map(([k, v]) => `{${at(SEG, k)}, ${v}}`).join(', ')}},
   .ice = ${!!w.ice}, .lava = ${!!w.lava}, .grav = ${w.grav || 1},
   .sky = ${arr(w.sky)}, .dirt = ${arr(w.dirt)}, .top = ${arr(w.top)}, .brick = ${arr(w.brick)}, .bosscol = ${arr(w.boss)}, .ecol = ${arr(EN.map(k => (w.e[k] || [])[0]))}, .shot = ${hex(w.shot)},
   .namb = ${w.amb.n}, .ambc = ${w.amb.c.length}, .amb = '${{ drift: 'd', streak: 's', fall: 'f', float: 'o', rise: 'r', ember: 'e' }[w.amb.m] || (() => { throw Error(w.amb.m); })()}', .ambcol = ${arr(w.amb.c, 4)},
   .music = {${str(w.music.scale)}, ${str(w.music.lead || 'square')}, ${w.music.root}, ${w.music.bpm}, {${w.music.prog.join(', ')}}, ${w.music.seed}}},\n`;
process.stdout.write(o + '};\n');
