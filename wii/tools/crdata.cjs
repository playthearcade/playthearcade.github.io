// Card Royale's cards and numbers, as C, from the website's own page: node tools/crdata.cjs card-royale.html > source/crdata.c
const fs = require('fs'), vm = require('vm');
const src = fs.readFileSync(process.argv[2], 'utf8');
const a = src.indexOf('/* ---- 10-data.js ---- */'), b = src.indexOf('/* ---- 20-sim.js ---- */');
const G = vm.runInNewContext(src.slice(a, b) + ';({CARDS,TOKENS,DEF,LV_MULT,towerStats,ARENAS,CHESTS,CHEST_CYCLE,UP_COPIES,UP_GOLD,UP_GOLD_MULT,UP_XP,UP_XP_MULT,xpNeed,MAX_KL,STARTER,SHOP_CHESTS,DEAL_PRICE})', { console });
const q = s => JSON.stringify(s).replace(/[^\x00-\x7f]/g, c => [...Buffer.from(c)].map(x => '\\' + x.toString(8).padStart(3, '0')).join(''));
const all = [...G.CARDS, ...G.TOKENS], ixOf = id => G.DEF[id].ix;
const n = v => v === undefined ? 0 : v;
let o = '// Made by tools/crdata.cjs from the website\'s own Card Royale. Don\'t edit it here.\n#include "crsim.h"\n\n';
o += `_Static_assert(CR_CARDS == ${G.CARDS.length} && CR_TOKENS == ${G.TOKENS.length} && CR_ARENAS == ${G.ARENAS.length}, "the website has more cards now: see crsim.h");\nconst CrDef crDefs[CR_CARDS + CR_TOKENS] = {\n`;
for (const c of all) {
  const f = [];
  const F = (k, v) => { if (v) f.push('.' + k + ' = ' + v); };
  f.push('.id = ' + q(c.id), '.name = ' + q(c.name), '.ix = ' + c.ix);
  F('rar', { C: 0, R: 1, E: 2, L: 3 }[c.rar]); F('cost', n(c.cost)); F('type', { troop: 0, building: 1, spell: 2 }[c.type]); F('arena', n(c.arena));
  F('count', n(c.count)); F('spread', n(c.spread)); F('hp', n(c.hp)); F('dmg', n(c.dmg)); F('hs', n(c.hs)); F('rng', n(c.rng)); F('sight', n(c.sight)); F('minRng', n(c.minRng)); F('spd', n(c.spd));
  F('tgt', { g: 'TG_G', ag: 'TG_AG', b: 'TG_B', none: 'TG_NONE' }[c.tgt || 'g']); F('r', n(c.r)); F('mass', n(c.mass)); F('splash', n(c.splash)); F('life', n(c.life));
  for (const k of ['air', 'splashSelf', 'kamikaze', 'jumpRiver', 'ramCharge', 'ramp', 'charge', 'slowHit', 'charged', 'anywhere', 'jump', 'token']) if (c[k]) f.push('.' + k + ' = true');
  F('freezeHit', n(c.freezeHit)); F('stunHit', n(c.stunHit)); F('elixirGen', n(c.elixirGen)); F('giveElixir', n(c.giveElixir)); F('towerPct', n(c.towerPct));
  f.push('.first = ' + (c.first === undefined ? -1 : c.first), '.tok = ' + (c.tok ? ixOf(c.tok) : -1));
  f.push('.spawnC = ' + (c.spawn ? ixOf(c.spawn.c) : -1)); if (c.spawn) f.push('.spawnEvery = ' + c.spawn.every, '.spawnN = ' + c.spawn.n, '.spawnFirst = ' + c.spawn.first);
  f.push('.deathC = ' + (c.deathSpawn ? ixOf(c.deathSpawn.c) : -1)); if (c.deathSpawn) f.push('.deathN = ' + c.deathSpawn.n);
  if (c.deathDmg) f.push('.deathDmg = ' + c.deathDmg.dmg, '.deathR = ' + c.deathDmg.r, '.deathSlow = ' + !!c.deathDmg.slow);
  if (c.spawnDmg) f.push('.landDmg = ' + c.spawnDmg.dmg, '.landR = ' + c.spawnDmg.r);
  if (c.heal) f.push('.healR = ' + c.heal.r, '.healAmt = ' + c.heal.amt, '.healEvery = ' + c.heal.every);
  if (c.proj) f.push('.proj = ' + q(c.proj.k), '.projSpd = ' + c.proj.spd, '.lob = ' + !!c.proj.lob);
  if (c.sp) {
    const s = c.sp, known = ['r', 'dmg', 'tower', 'fly', 'stun', 'knock', 'bolts', 'freeze', 'dot', 'dur', 'spawn', 'n', 'log', 'len', 'w', 'spd', 'push', 'heal', 'slow', 'wait', 'ground', 'noSlow'];
    for (const k in s) if (!known.includes(k)) throw new Error('a new kind of spell: ' + c.id + '.' + k);
    f.push('.sp = { ' + known.filter(k => s[k] !== undefined && k !== 'spawn').map(k => '.' + k + ' = ' + s[k]).concat('.spawn = ' + (s.spawn ? ixOf(s.spawn) : -1)).join(', ') + ' }');
  }
  const known = ['id', 'name', 'rar', 'cost', 'type', 'arena', 'count', 'spread', 'hp', 'dmg', 'hs', 'rng', 'sight', 'minRng', 'spd', 'tgt', 'r', 'mass', 'splash', 'life', 'air', 'splashSelf', 'kamikaze', 'jumpRiver', 'ramCharge', 'ramp', 'charge', 'slowHit', 'charged', 'anywhere', 'jump', 'token', 'freezeHit', 'stunHit', 'elixirGen', 'giveElixir', 'towerPct', 'first', 'tok', 'spawn', 'deathSpawn', 'deathDmg', 'spawnDmg', 'heal', 'proj', 'sp', 'desc', 'art', 'ix'];
  for (const k in c) if (!known.includes(k)) throw new Error('something new about a card: ' + c.id + '.' + k);
  f.push('.barH = ' + (c.art.barH || 0), '.desc = ' + q(c.desc || ''));
  o += '  { ' + f.join(', ') + ' },\n';
}
o += '};\n\n';
const arr = (t, name, v) => `const ${t} ${name}[] = { ${v.join(', ')} };\n`;
const d = v => String(v).includes('.') || String(v).includes('e') ? String(v) : v + '.0';
o += arr('double', 'crLvMult', Array.from({ length: 11 }, (_, i) => d(G.LV_MULT(i))));
o += 'const CrTower crTowers[16] = {\n' + Array.from({ length: 16 }, (_, i) => { const t = G.towerStats(i); return `  { ${t.php}, ${t.khp}, ${t.pdmg}, ${t.kdmg} },\n`; }).join('') + '};\n';
// where a group's troops stand: the cos and sin of each place's angle
const forms = [3, 4, 5, 6, 15];
const pts = k => { const r = []; if (k >= 12) { for (let i = 0; i < 6; i++) r.push(i / 6 * Math.PI * 2); for (let i = 0; i < k - 7; i++) r.push(i / (k - 7) * Math.PI * 2 + 0.3); } else for (let i = 0; i < k; i++) r.push(i / k * Math.PI * 2 - Math.PI / 2); return r; };
for (const c of all) for (const k of [c.count, c.spawn && c.spawn.n, c.deathSpawn && c.deathSpawn.n, c.sp && c.sp.n]) if (k > 2 && !forms.includes(k)) throw new Error('a group of ' + k);
o += `const double crForm[16][14][2] = {\n${forms.map(k => `  [${k}] = { ${pts(k).map(a => `{ ${d(Math.cos(a))}, ${d(Math.sin(a))} }`).join(', ')} },\n`).join('')}};\n`;
o += arr('u8', 'crStarter', G.STARTER.map(ixOf));
o += 'const CrArena crArenas[CR_ARENAS] = {\n' + G.ARENAS.map(a => `  { ${q(a.n)}, ${a.tr}, 0x${a.c1.slice(1)}ff, 0x${a.c2.slice(1)}ff },\n`).join('') + '};\n';
// chests: each number of a chest goes up by the same amount with every arena
o += 'const CrChest crChests[CR_CHESTS] = {\n' + Object.entries(G.CHESTS).map(([k, c]) => {
  const c0 = c.cards(0), c1 = c.cards(1) - c0, g0 = c.gold(0), g1 = c.gold(1).map((v, i) => v - g0[i]);
  for (let a = 0; a < 11; a++) if (c.cards(a) !== c0 + c1 * a || c.gold(a).some((v, i) => v !== g0[i] + g1[i] * a)) throw new Error('a chest that grows differently');
  return `  { ${q(k)}, ${q(c.n)}, ${c.time}, { ${c0}, ${c1} }, { { ${g0[0]}, ${g1[0]} }, { ${g0[1]}, ${g1[1]} } }, { ${c.gems ? c.gems.join(', ') : '0, 0'} }, ${c.rare}, ${c.epic}, ${c.leg}, ${!!c.onlyLeg}, 0x${c.col.slice(1)}ff },\n`;
}).join('') + '};\n';
const ck = Object.keys(G.CHESTS);
o += arr('u8', 'crCycle', G.CHEST_CYCLE.map(k => ck.indexOf(k))) + `const int crCycleN = ${G.CHEST_CYCLE.length};\n`;
o += 'const u16 crUpCopies[4][9] = { ' + ['C', 'R', 'E', 'L'].map(k => `{ ${G.UP_COPIES[k].join(', ')} }`).join(', ') + ' };\n';
o += arr('u16', 'crUpGold', G.UP_GOLD) + arr('u8', 'crUpGoldMult', ['C', 'R', 'E', 'L'].map(k => G.UP_GOLD_MULT[k])) + arr('u16', 'crUpXp', G.UP_XP) + arr('u8', 'crUpXpMult', ['C', 'R', 'E', 'L'].map(k => G.UP_XP_MULT[k]));
o += arr('u16', 'crXpNeed', Array.from({ length: G.MAX_KL + 1 }, (_, i) => i ? G.xpNeed(i) : 0));
o += 'const u16 crShop[5][2] = { ' + G.SHOP_CHESTS.map(([k, p]) => `{ ${ck.indexOf(k)}, ${p} }`).join(', ') + ' };\n';
o += 'const u16 crDeal[4][2] = { ' + ['C', 'R', 'E', 'L'].map(k => `{ ${G.DEAL_PRICE[k].join(', ')} }`).join(', ') + ' };\n';
process.stdout.write(o);
