// stocks_ref.cjs path/to/bull-run/index.html <games from> <to>: plays the website's Stocks Game by the same dice as
// stocks_test.c and prints every day's market and money
const fs = require('fs'), vm = require('vm'), html = fs.readFileSync(process.argv[2], 'utf8');
const src = html.slice(html.lastIndexOf('<script>', html.indexOf("const SAVE_KEY = 'bullRunSave'")) + 8, html.indexOf('</script>', html.indexOf("const SAVE_KEY = 'bullRunSave'")));
let z = 1; // everything that isn't the daily's own market, and what the player does
const rnd = () => { z = (z + 0x6D2B79F5) >>> 0; let t = Math.imul(z ^ z >>> 15, 1 | z); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const el = () => new Proxy(function () {}, { get: (o, k) => k === Symbol.toPrimitive ? () => '' : k in o ? o[k] : k === 'children' || k === 'style' || k === 'dataset' ? (o[k] = el()) : o[k] = el(), set: (o, k, v) => (o[k] = v, true), apply: () => el() });
const store = {}, M2 = Object.create(Math);
for (const k of Object.getOwnPropertyNames(Math)) M2[k] = Math[k];
M2.random = rnd;
const doc = { getElementById: () => el(), querySelector: () => el(), querySelectorAll: () => [], createElement: () => el(), body: el(), addEventListener() {} };
const ctx = { document: doc, Math: M2, console, localStorage: { getItem: k => store[k] ?? null, setItem: (k, v) => { store[k] = String(v); }, removeItem: k => { delete store[k]; } }, performance: { now: () => 0 }, requestAnimationFrame() {}, setInterval() {}, setTimeout() {}, addEventListener() {}, getComputedStyle: () => el(), matchMedia: () => ({ matches: false }), navigator: {}, innerWidth: 1000, devicePixelRatio: 1, location: {}, confirm: () => true };
ctx.window = ctx; vm.createContext(ctx);
let s = src;
// nothing is drawn: a later function of the same name takes the earlier one's place
const QUIET = 'save renderAll renderHeader renderList renderSparks renderNews renderLog renderPortfolio renderTrade renderChartHead drawChart buildList toast layoutToasts setSpeed openModal closeModals setSide setQty select showTab'.split(' ');
s = s.replace(/^addEventListener\('keydown'[\s\S]*?^\}\);/m, '');
s = s.replace("'use strict';", '') + '\n' + QUIET.map(f => `function ${f}() {}`).join('\n') + '\n;globalThis.T = { M, COMPANIES, get G() { return G; }, set G(g) { G = g; }, newGame, startDay, closeDay, trade, buyTip, pumpStart, borrow, repay, bribe, worth, price, mulberry32, hashStr, setRep(r) { repBest = r; }, setSel(i) { sel = i; }, maxQ(i, how) { sel = i; side = how; return maxQty(); }, tipPrice, pumpPrice, bribePrice, loanMax };';
vm.runInContext(s, ctx);
const T = ctx.T, out = [], f = v => { const b = Buffer.alloc(8); b.writeDoubleBE(v === 0 ? 0 : v); return b.toString('hex'); };
const HOW = ['buy', 'sell', 'short', 'cover', 'call', 'put'];
for (let g = +process.argv[3]; g < +process.argv[4]; g++) {
  z = (g * 7919 + 1) >>> 0;
  const daily = g % 2 ? `2027-0${1 + g % 9}-1${g % 10}` : null;
  T.setRep(0);
  if (daily) T.M.g = T.mulberry32(T.hashStr('bull-run-' + daily)); else T.M.g = null;
  const G = T.newGame(); if (daily) { G.daily = daily; G.done = false; G.news[0].h = `Daily challenge for ${+daily.slice(8)} ${['Jan','Feb','Mar','Apr','May','Jun','Jul','Aug','Sep','Oct','Nov','Dec'][daily.slice(5,7)-1]} 2027: one year, $10,000, the same market for everyone. Make it count.`; }
  T.G = G; if (g % 3 === 0) T.setRep(200000);
  T.startDay();
  let zz = (g * 31337 + 5) >>> 0; const lr = n => { zz = (Math.imul(zz, 1103515245) + 12345) >>> 0; return (zz >>> 16) % n; };
  for (let d = 0; d < (daily ? 252 : 1600) && !G.done; d++) {
    for (let k = lr(3); k > 0; k--) {
      const a = lr(20), i = lr(14);
      if (a < 14) { const h = HOW[lr(6)], m = T.maxQ(i, h), part = 1 + lr(4); if (!(T.COMPANIES[i].unlock) || g % 3 === 0) T.trade(i, Math.floor(m / part), h); }
      else if (d % 9 === 0) { T.setSel(i); if (a === 14) T.buyTip(); else if (a === 15) T.pumpStart(); else if (a === 16) T.borrow(.25); else if (a === 17) T.borrow(1); else if (a === 18) T.repay(); else T.bribe(); if (G.done) break; }
    }
    if (G.done) break;
    T.closeDay(); T.startDay();
    out.push([g, G.day, f(G.cash), f(T.worth()), f(G.debt), G.heat, G.busts, G.news.length, G.options.length, G.pending.length, G.stats.trades, G.goals.length, f(G.mkt), f(G.worthHist[G.worthHist.length - 1]), f(G.worthHist[G.worthHist.length - 200]), f(G.tickWorth), G.stocks.map(s => Math.round(s.closes[s.closes.length - 1] * 100) + '/' + Math.round(s.closes[Math.max(0, s.closes.length - 100)] * 100) + '/' + Math.round((s.prevTick || s.closes[s.closes.length - 1]) * 100)).join(' '), G.news[0].h, (G.log[0] || { h: '' }).h.replace(/<\/?b>/g, '\x01')].join('|'));
  }
  out.push('end ' + f(G.stats.realised) + ' ' + f(G.stats.dividends) + ' ' + f(G.stats.best) + ' ' + f(G.year.start) + ' ' + f(G.year.div) + ' ' + f(G.year.fines) + ' ' + G.year.n);
}
console.log(out.join('\n'));
