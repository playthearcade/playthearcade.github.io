#!/usr/bin/env node
// Draws UNO!'s cards with the website's own page, as pictures for the Wii:
//   node tools/unoart.cjs <the website's uno/index.html> assets/packs/uno
// A card in a colour is one picture for every colour: white where the card is white, black where its colour goes (*.ia8.png).
'use strict';
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
const html = fs.readFileSync(process.argv[2], 'utf8'), out = process.argv[3];
const css = html.slice(html.indexOf('<style>') + 7, html.indexOf('</style>'));
const script = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m => m[1]).find(s => s.includes('function renderCardFace'));
const cut = (a, b) => { const i = script.indexOf(a), j = script.indexOf(b, i); if (i < 0 || j < 0) throw Error('the page has changed: ' + a); return script.slice(i, j); };
const code = "const el = (t, c) => { const e = document.createElement(t); if (c) e.className = c; return e; };" + cut('const LIGHT', 'function card(') + cut('const isWild', '/* ---------------- deck')
  + cut('function colorClass', 'function seatPos');
const W = 96, H = 144, faces = [];
for (let n = 0; n < 10; n++) faces.push(['n' + n, { c: 'r', k: 'num', n }]);
for (const k of ['skip', 'rev', 'skipall', 'discardall', 'flip']) faces.push([k, { c: 'r', k }]);
for (const n of [1, 2, 4, 5]) faces.push(['d' + n, { c: 'r', k: 'draw', n }]);
const wild = [['wild', { c: 'w', k: 'wild' }], ['color', { c: 'w', k: 'wildcolor' }], ['w2', { c: 'w', k: 'wilddraw', n: 2 }], ['w4', { c: 'w', k: 'wilddraw', n: 4 }], ['w6', { c: 'w', k: 'wilddraw', n: 6 }],
  ['w10', { c: 'w', k: 'wilddraw', n: 10 }], ['w4r', { c: 'w', k: 'wilddraw', n: 4, rev: true }]];
(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 700, height: 400 } });
  fs.mkdirSync(out, { recursive: true });
  await p.setContent(`<style>${css}
html,body{background:transparent!important}.card,.back{--cw:${W}px!important;box-shadow:none!important}.flat{--cc:#000!important}.flat .cnr{text-shadow:none!important}#x{position:absolute;left:0;top:0}</style><div id="x"></div><script>${code}</script>`);
  const snap = async (name, markup, w, h) => {
    await p.evaluate(m => { document.querySelector('#x').innerHTML = m; }, markup);
    await p.screenshot({ path: path.join(out, name + '.png'), omitBackground: true, clip: { x: 0, y: 0, width: w, height: h } });
  };
  const face = (f, side) => p.evaluate(([f, side]) => { const c = renderCardFace(f, side); if (f.c !== 'w') c.classList.add('flat'); return c.outerHTML; }, [f, side]);
  for (const [n, f] of faces) await snap(n + '.ia8', await face(f, 'l'), W, H);
  for (const [n, f] of wild) await snap(n, await face(f, 'l'), W, H);
  for (const [n, f] of wild.slice(0, 2)) await snap(n + 'd', await face(f, 'd'), W, H);
  await snap('back', '<div class="back"></div>', W, H);
  await snap('backd', '<div class="back dark"></div>', W, H);
  const big = (t, px) => `<div style="width:360px;height:160px;display:flex;align-items:center;justify-content:center"><span class="logo" style="font-size:${px}px;margin:0">${t}</span></div>`;
  await snap('logo', big('UN<span>O</span>!', 110), 360, 160);
  await snap('bigflip', big('FLIP!', 110), 360, 160);
  await snap('marks', '<div style="font-size:30px;line-height:40px;width:200px">' + ['🃏', '💀', '🌗', '🏆'].map(e => `<div style="position:relative;float:left;width:40px;height:40px;text-align:center">${e}</div>`).join('') + '</div>', 160, 40);
  await b.close();
})();
