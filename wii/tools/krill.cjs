#!/usr/bin/env node
// Turns Krill Dive's prompts and answers into one file for the Wii, by running the website's own code, so the prompts of
// each day, what counts as an answer and what it scores are the website's. Run it again when the website's prompts change:
//   node tools/krill.cjs <the website's krill-dive/index.html> assets/packs/krill/prompts.bin [cases.json: what the website says to many answers, to test the Wii's code with]
'use strict';
const fs = require('fs'), vm = require('vm');
const html = fs.readFileSync(process.argv[2], 'utf8');
const scripts = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m => m[1]);
const main = scripts.find(s => s.includes('function pickPrompts'));
const cut = (a, b) => { const i = main.indexOf(a), j = main.indexOf(b, i); if (i < 0 || j < 0) throw Error('the page has changed: ' + a); return main.slice(i, j); };
const box = { window: {}, location: { search: '' }, console };
box.window = box; vm.createContext(box);
for (const s of scripts) { if (s === main) break; if (s.includes('KD_DATA')) vm.runInContext(s, box); }
vm.runInContext('"use strict";' + cut('const MAX_DEPTH', 'const TIERS') + cut('const norm =', '// a rough share of divers') + cut('const today =', '// 1.8: the Christmas Challenge picks') + cut('function pickPrompts', '// ---------- sound')
  + ';globalThis.K = { norm, keysOf, LISTS, answersFor, cutFor, match, score, pickPrompts, rng, hash, dayNo, STAGES, READ_S, ANSWER_S, ROUNDS };', box);
const { K, KD_DATA: D } = box;
if (K.READ_S !== 3 || K.ANSWER_S !== 25 || K.ROUNDS !== 7) throw Error('the rules have changed: source/krill.c needs to as well');

const parts = [];
let at = 0;
const put = b => { const o = at; parts.push(b); at += b.length; return o; };
const u8 = a => Buffer.from(a), u16 = a => { const b = Buffer.alloc(a.length * 2); a.forEach((v, i) => b.writeUInt16BE(v, i * 2)); return b; };
const u32 = a => { const b = Buffer.alloc(a.length * 4); a.forEach((v, i) => b.writeUInt32BE(v >>> 0, i * 4)); return b; };
const pad = () => { if (at % 4) put(Buffer.alloc(4 - at % 4)); };
// what the Wii works out from a plain name by itself (source/krilldata.c does the same)
const plain = s => /^[\x20-\x7e]*$/.test(s) ? K.norm(s) : null;

put(Buffer.alloc(32));
// each list: its entries' names, "Name\0Other name\0\0"; a name with letters the Wii doesn't fold is "\1key\0Name\0"
const names = [], index = {}, lists = Object.keys(K.LISTS);
let most = 0;
for (const k of lists) {
  const off = [];
  for (const e of K.LISTS[k]) {
    const ns = e.raw.split('/').map(s => s.trim()).filter(Boolean);
    most = Math.max(most, ns.length);
    off.push(put(Buffer.concat([...ns.map(n => {
      if (n.includes('\0') || n[0] === '\x01') throw Error(n);
      if (plain(n) !== null) return Buffer.from(n + '\0');
      const ks = [K.norm(n), K.norm(n.replace(/\s*\([^)]*\)/g, ''))];
      return Buffer.from('\x01' + ks[0] + '\0' + (ks[1] === ks[0] ? '' : ks[1]) + '\0' + n + '\0');
    }), Buffer.from('\0')])));
  }
  index[k] = { off, n: off.length };
}
if (most > 16) throw Error(most + ' names in one entry');
pad();
for (const k of lists) index[k].at = put(u32(index[k].off));
// each prompt's answers: what each scores, and for a filtered one which entry it is and which of its names count
const rows = [];
D.prompts.forEach((P, i) => {
  const A = K.answersFor(P), c = K.cutFor(P), n = A.length, L = K.LISTS[P.list];
  const pts = A.map((e, j) => K.score(j, n, c).pts);
  A.forEach((e, j) => { const t = K.score(j, n, c); if (t.tier !== (t.pts < 20 ? 0 : t.pts < 50 ? 1 : t.pts < 75 ? 2 : t.pts < 100 ? 3 : 4)) throw Error('tiers'); });
  const p = put(u8(pts)); pad();
  let who = 0;
  if (P.filter) {
    const pos = new Map(L.map((e, j) => [e.raw, j]));
    who = put(u16(A.flatMap(e => {
      const ns = e.raw.split('/').map(s => s.trim()).filter(Boolean);
      const mask = P.filter.whole ? 0xffff : ns.reduce((m, x, b) => m | (P.filter(x) ? 1 << b : 0), 0);
      return [pos.get(e.raw), mask];
    })));
  }
  const q = put(Buffer.from(P.q + '\0')); pad();
  const from = K.STAGES.reduce((m, [i0, d]) => i >= i0 ? Math.max(m, K.dayNo(d)) : m, 0);
  rows.push([q, index[P.list].at, who, p, n << 16 | from, lists.indexOf(P.list) << 8 | (P.xmas ? 1 : 0) | (n >= 6 ? 2 : 0)]);
});
const table = put(u32(rows.flat()));
const out = Buffer.concat(parts);
out.write('KRL1', 0); u32([rows.length, table, out.length]).copy(out, 4);
fs.writeFileSync(process.argv[3], out);
console.log(`${rows.length} prompts, ${lists.length} lists, ${lists.reduce((n, k) => n + index[k].n, 0)} entries, ${out.length} bytes`);

// ---------- what the website says, for the test ----------
if (process.argv[4]) {
  const days = {}, cases = [];
  for (let n = 0; n < 2200; n++) { const d = new Date(Date.UTC(2026, 10, 6) + n * 864e5).toISOString().slice(0, 10); days[d] = K.pickPrompts(K.rng(K.hash('krill-dive:' + d)), d); }
  const r = K.rng(5), pick = n => Math.floor(r() * n), AZ = 'abcdefghijklmnopqrstuvwxyz';
  const typed = s => s.normalize('NFD').replace(/[^\x20-\x7e]/g, '');       // the Wii's keyboard only has plain letters
  const typo = s => { const i = pick(s.length), c = AZ[pick(26)]; return [s.slice(0, i) + s.slice(i + 1), s.slice(0, i) + c + s.slice(i), s.slice(0, i) + c + s.slice(i + 1), s.slice(0, i) + (s[i + 1] || '') + s[i] + s.slice(i + 2)][pick(4)]; };
  D.prompts.forEach((P, i) => {
    const A = K.answersFor(P), L = K.LISTS[P.list];
    for (let k = 0; k < +(process.argv[5] || 60); k++) {
      const e = pick(4) ? A[pick(A.length)] : L[pick(L.length)], ns = e.raw.split('/').map(s => s.trim()).filter(Boolean);
      let t = typed(ns[pick(ns.length)]);
      const how = pick(8);
      if (how === 1) t += 's'; else if (how === 2) t += 'es'; else if (how === 3) t = typo(t); else if (how === 4) t = typo(typo(t)); else if (how === 5) t = 'the ' + t.toLowerCase(); else if (how === 6) t = t.toUpperCase().replace(/ /g, ''); else if (how === 7) t = t.slice(0, 1 + pick(t.length)).replace('Saint', 'St');
      t = t.slice(0, 40).trim(); if (!t || /\t/.test(t)) continue;
      const m = K.match(P, t);
      cases.push([i, t, m ? m.i : -1, m ? m.e.show : '', m ? K.score(m.i, m.n, K.cutFor(P)).pts : 0]);
    }
  });
  fs.writeFileSync(process.argv[4], [...Object.entries(days).map(([d, ids]) => 'D\t' + K.dayNo(d) + '\t' + d + '\t' + ids.join(',')), ...cases.map(c => 'M\t' + c.join('\t'))].join('\n') + '\n');
  console.log(Object.keys(days).length + ' days, ' + cases.length + ' answers');
}
