// Buckshot's dealer and its loads, the Wii's code against the website's own: node tests/rr_test.cjs <russian-roulette/index.html>
const fs = require('fs'), os = require('os'), path = require('path'), { execFileSync } = require('child_process');
const page = fs.readFileSync(process.argv[2], 'utf8'), c = fs.readFileSync(path.join(__dirname, '../source/rrgame.c'), 'utf8');
const cut = (s, a, b) => { const i = s.indexOf(a), j = s.indexOf(b, i); if (i < 0 || j < 0) throw Error('changed: ' + a); return s.slice(i, j); };
const KEYS = ['glass', 'cuffs', 'saw', 'beer', 'cigs'];
// every mix of shells and items, what he knows, his charges, and both ways the dice can fall
const cases = [];
for (let live = 0; live <= 7; live++) for (let blank = 0; blank <= 7; blank++) if (live + blank > 1 && live + blank <= 8) for (let it = 0; it < 32; it++) for (let m = 0; m < 48; m++) cases.push([live, blank, it, m & 1, m >> 1 & 1, m >> 2 & 1, m >> 3 & 1, m >> 4]);   // first shell, cuffed, sawn, dice, charges missing

const js = `${cut(page, 'function dealerKnows()', 'async function dealerUse')}
${cut(page, 'async function bsHisTurn()', '// he shoots (you')}`;
const run = new Function('cases', 'KEYS', `
  let BS, log, dice; const npc = { look: { set() {} } }, cam = { lookTo: {} }, setOpp = () => {}, lookAtNPC = setOpp, clamp = v => v, wait = setOpp, npcPutDown = setOpp, Math = { ...globalThis.Math, random: () => dice }; let stressTo;
  const other = 0, bsHeShoots = y => { log += y ? 'Y' : 'N'; };
  const dealerUse = k => { log += KEYS.indexOf(k); BS.items.him.splice(BS.items.him.indexOf(k), 1); if (k === 'glass') BS.knownHim = BS.shells[0]; if (k === 'cuffs') BS.cuffs.you = 1; if (k === 'saw') BS.saw = true; if (k === 'cigs') BS.hp.him++; if (k === 'beer') { if (BS.shells.shift()) BS.liveLeft--; else BS.blankLeft--; BS.knownHim = null; } };
  ${js.replace(/await |async /g, '')}
  return cases.map(([l, b, it, first, cuff, saw, d, hp]) => {
    const sh = first && l ? [true, ...Array(l - 1).fill(true), ...Array(b).fill(false)] : [...Array(b).fill(false), ...Array(l).fill(true)]; log = ''; dice = d ? .9 : .1;
    BS = { round: 1, max: 4, hp: { you: 4, him: 4 - hp }, shells: sh, liveLeft: l, blankLeft: b, knownHim: null, saw: !!saw, cuffs: { you: cuff, him: 0 }, items: { you: [], him: KEYS.filter((k, i) => it >> i & 1) }, npcHold: false };
    bsHisTurn(); return log; });`);
const want = run(cases, KEYS).join('\n');

const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'rr')), src = path.join(dir, 't.c');
fs.writeFileSync(src, `#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
enum { IT_GLASS, IT_CUFFS, IT_SAW, IT_BEER, IT_CIGS, IT_N }; typedef unsigned char u8; typedef struct { int hp, nitems, items[8], cuffs; } Player; static float dice;
static struct { Player P[6], *me; int N, n, live, blank, known, max, rnd; bool saw, shells[8]; } B;
#define CHANCE(p) (dice < (p))
static float rnd(float a, float b) { return a + (b - a) * (rand() / (RAND_MAX + 1.0)); }
static int rnd_n(int n) { return rand() % n; }
static int has(const Player *p, int k) { for (int i = 0; i < p->nitems; i++) if (p->items[i] == k) return i; return -1; }
${cut(c, 'static const struct { int hp, items; } ROUND', '\n')}
${cut(c, 'static void roll_load(', 'static void he_puts_down')}
${cut(c, 'static int knows(void)', 'static void their_item')}
int main(int argc, char **v) {
  if (argc > 1) { B.N = 2; B.rnd = 2; static int h[9][9], bad; for (int i = 0; i < 400000; i++) { bool sh[8], no[6] = {0}; u8 add[6][8]; int n, na[6], l = 0; B.P[0].nitems = i % 9; B.P[1].nitems = 0; roll_load(sh, &n, add, na, no); for (int k = 0; k < n; k++) l += sh[k]; h[n][l]++; if (na[1] != 4 || na[0] != (8 - i % 9 < 4 ? 8 - i % 9 : 4)) bad++; } printf("%d", bad); for (int i = 0; i < 81; i++) printf(" %d", h[i / 9][i % 9]); return 0; }
  int l, b, it, first, cuff, saw, d, hp; B.me = &B.P[0];
  while (scanf("%d %d %d %d %d %d %d %d", &l, &b, &it, &first, &cuff, &saw, &d, &hp) == 8) {
    Player *A = &B.P[1]; memset(B.P, 0, sizeof B.P); B.max = 4; A->hp = 4 - hp; B.P[0].cuffs = cuff; B.n = l + b; B.live = l; B.blank = b; B.known = -1; B.saw = saw; dice = d ? .9f : .1f;
    for (int i = 0; i < B.n; i++) B.shells[i] = first && l ? i < l : i >= b;
    for (int i = 0; i < 5; i++) if (it >> i & 1) A->items[A->nitems++] = i;
    for (int st = 0;;) { const Act a = dealer(&st, A); if (a.item < 0) { putchar(a.t == B.me ? 'Y' : 'N'); break; } putchar('0' + a.item); const int i = has(A, a.item); memmove(A->items + i, A->items + i + 1, (--A->nitems - i) * sizeof(int));
      if (a.item == IT_GLASS) B.known = B.shells[0]; if (a.item == IT_CUFFS) B.me->cuffs = 1; if (a.item == IT_SAW) B.saw = true; if (a.item == IT_CIGS) A->hp++;
      if (a.item == IT_BEER) { if (B.shells[0]) B.live--; else B.blank--; memmove(B.shells, B.shells + 1, --B.n); B.known = -1; if (!B.n) break; } }
    putchar('\\n');
  }
}`);
const bin = path.join(dir, 't'); execFileSync('cc', ['-O2', '-w', '-o', bin, src, '-lm']);
const got = execFileSync(bin, { input: cases.map(q => q.join(' ')).join('\n'), maxBuffer: 1 << 26 }).toString().trim().split('\n'), w = want.split('\n');
let bad = 0; got.forEach((g, i) => { if (g !== w[i] && bad++ < 5) console.log('differs', cases[i].join(' '), 'website', w[i], 'Wii', g); });
console.log(`dealer: ${got.length} turns, ${bad} different`);
// the loads are dice, so compare how often each comes up
const line = page.split('\n').find(l => l.includes('rand(-1.49, 1.49)')), N = 400000, h = Array(81).fill(0), tot = cut(page.slice(page.indexOf(line) - 400), 'const total', ';');
const roll = new Function('clamp', 'rand', `${tot}; ${line.replace('return', '')}; return [total, live];`);
for (let i = 0; i < N; i++) { const [t, l] = roll((v, a, b) => Math.max(a, Math.min(b, v)), (a, b) => a + (b - a) * Math.random()); h[t * 9 + l]++; }
const [off, ...m] = execFileSync(bin, ['loads']).toString().split(' ').map(Number); let worst = 0; h.forEach((v, i) => { worst = Math.max(worst, Math.abs(v - m[i]) / Math.sqrt(v + m[i] + 1)); });
console.log(`loads: ${N} each, furthest apart ${worst.toFixed(1)} standard deviations; ${off} with the wrong number of items`);
fs.rmSync(dir, { recursive: true }); process.exit(bad || off || worst > 5 ? 1 : 0);
