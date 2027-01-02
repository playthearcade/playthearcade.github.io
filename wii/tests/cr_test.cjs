// Card Royale: whole battles, the Wii's code against the website's own: node tests/cr_test.cjs <card-royale/index.html> [battles]
const fs = require('fs'), os = require('os'), path = require('path'), vm = require('vm'), { execFileSync } = require('child_process');
const page = fs.readFileSync(process.argv[2], 'utf8'), N = +process.argv[3] || 400;
const a = page.indexOf('/* ---- 10-data.js ---- */'), b = page.indexOf('/* ---- 30-art.js ---- */');
const G = vm.runInNewContext(page.slice(a, b) + ';({CARDS,DEF,newBattle,step,mkBot,botThink,botDeck,mkRng,snapshot})', { console });
const buf = new DataView(new ArrayBuffer(8));
let h; const put = v => { buf.setFloat64(0, v || 0); for (const o of [0, 4]) { h = Math.imul(h ^ buf.getUint32(o), 16777619); h ^= h >>> 15; } };
// each battle: seed, mana speed, 2v2?, and for everyone: king level, 8 cards and their levels; then how slow each computer is
const rng = G.mkRng(20260101), lines = [], want = [];
for (let i = 0; i < N; i++) {
  const seed = 1 + Math.floor(rng() * 4e9), elx = i % 5 === 4 ? 3 : 1, duo = i % 4 === 3, who = [];
  for (let k = 0; k < (duo ? 4 : 2); k++) { const d = G.botDeck(rng, i % 11, 1 + rng() * 9); who.push({ name: 'x', kl: 1 + Math.floor(rng() * 20), ...d }); }
  const slow = who.map(() => rng() < 0.5 ? 0 : rng() * 2);
  lines.push([seed, elx, +duo, ...who.flatMap((w, k) => [w.kl, ...w.deck.map(c => G.DEF[c].ix), ...w.deck.map(c => w.lv[c]), Math.round(slow[k] * 1000)])].join(' '));
  const B = G.newBattle(who[0], who[1], seed, { rules: elx === 3 ? { elx: 3, start: 10 } : undefined, mates: duo ? [who[2], who[3]] : undefined });
  const bots = who.map((w, k) => { const t = G.mkBot(k % 2, 1, Math.round(slow[k] * 1000) / 1000); if (k > 1) t.seat = 1; return t; });
  h = 2166136261 | 0; let evs = 0, most = 0;
  const marks = [];
  while (B.phase !== 'end' && B.k < 9000) {
    for (const t of bots) G.botThink(B, t);
    G.step(B); evs += B.ev.length; B.ev.length = 0; most = Math.max(most, B.ents.length);
    for (const e of B.ents) { put(e.id); put(e.x); put(e.y); put(e.hp); put(e.cd); put(e.target); }
    put(B.elx[0]); put(B.elx[1]); put(B.clock); if (B.k % 400 === 0) marks.push(h >>> 0);
  }
  want.push([h >>> 0, B.k, B.result.winner, ...B.result.crowns, evs, most, marks.join(',')].join(' '));
}
const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'cr')), S = path.join(__dirname, '../source');
fs.writeFileSync(path.join(dir, 't.c'), `#include "crsim.h"
#include <stdio.h>
#include <string.h>
static u32 h; static void put(double v) { if (v == 0) v = 0; union { double d; unsigned long long u; } x = { v }; for (int i = 0; i < 2; i++) { h = (h ^ (u32)(i ? x.u : x.u >> 32)) * 16777619u; h ^= h >> 15; } }
static CrBattle B;
int main(void) {
  unsigned seed; int elx, duo;
  while (scanf("%u %d %d", &seed, &elx, &duo) == 3) {
    CrWho w[4] = {0}; CrBot bot[4]; int n = duo ? 4 : 2, slow[4];
    for (int k = 0; k < n; k++) { int v; scanf("%d", &w[k].kl); for (int i = 0; i < 8; i++) { scanf("%d", &v); w[k].deck[i] = v; } for (int i = 0; i < 8; i++) { scanf("%d", &v); w[k].lv[w[k].deck[i]] = v; } scanf("%d", &slow[k]); }
    cr_new(&B, &w[0], &w[1], seed, elx, elx == 3 ? 10 : 5, duo ? w + 2 : NULL);
    for (int k = 0; k < n; k++) cr_bot(&bot[k], k % 2, slow[k] / 1000.0, k > 1);
    h = 2166136261u; int evs = 0, most = 0; char marks[400] = ""; int mn = 0;
    while (B.phase != CP_END && B.k < 9000) {
      for (int k = 0; k < n; k++) cr_think(&B, &bot[k]);
      cr_step(&B); evs += B.nev; B.nev = 0; if (B.n > most) most = B.n;
      for (int i = 0; i < B.n; i++) { CrEnt *e = B.ents[i]; put(e->id); put(e->x); put(e->y); put(e->k == 's' || e->k == 'p' ? e->hp : e->hp); put(e->cd); put(e->k == 'p' ? 0 : e->target); }
      put(B.elx[0]); put(B.elx[1]); put(B.clock); if (B.k % 400 == 0) mn += sprintf(marks + mn, mn ? ",%u" : "%u", h);
    }
    printf("%u %d %d %d %d %d %d %s\\n", h, B.k, B.winner, B.crowns[0], B.crowns[1], evs, most, marks);
  }
}`);
fs.mkdirSync(path.join(dir, 'x')); fs.writeFileSync(path.join(dir, 'gctypes.h'), '#include <stdint.h>\n#include <stdbool.h>\ntypedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16; typedef uint32_t u32; typedef int32_t s32;\n');
execFileSync('gcc', ['-O2', '-Wall', '-Wno-unused-result', '-ffp-contract=off', '-fsanitize=address,undefined', '-I' + dir, '-I' + S, path.join(dir, 't.c'), path.join(S, 'crsim.c'), path.join(S, 'crdata.c'), '-lm', '-o', path.join(dir, 't')], { stdio: 'inherit' });
const got = execFileSync(path.join(dir, 't'), { input: lines.join('\n') + '\n', maxBuffer: 1 << 28 }).toString().trim().split('\n');
let bad = 0, most = 0; const wins = { '-1': 0, 0: 0, 1: 0 };
want.forEach((w, i) => { const f = w.split(' '); wins[f[2]]++; most = Math.max(most, +f[6]); if (w.trim() !== (got[i] || '').trim()) { if (bad++ < 3) { const m = f[7].split(','), g = (got[i] || '').split(' '), gm = (g[7] || '').split(','); console.log('battle', i, 'differs: website', f.slice(1, 7).join(' '), '/ Wii', g.slice(1, 7).join(' '), 'from tick', 400 * (m.findIndex((x, k) => x !== gm[k]) + 1)); } } });
console.log(`${N} battles, ${bad} different. Won by 0/1/nobody: ${wins[0]}/${wins[1]}/${wins['-1']}; most things out at once: ${most}`);
process.exit(bad ? 1 : 0);
