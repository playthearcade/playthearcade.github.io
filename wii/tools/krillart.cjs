#!/usr/bin/env node
// Draws Krill Dive's krill and sea creatures with the website's own drawing code, as pictures for the Wii:
//   node tools/krillart.cjs <the website's krill-dive/index.html> assets/packs/krill
'use strict';
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
const html = fs.readFileSync(process.argv[2], 'utf8'), out = process.argv[3];
const cut = (a, b) => { const i = html.indexOf(a), j = html.indexOf(b, i); if (i < 0 || j < 0) throw Error('the page has changed: ' + a); return html.slice(i, j); };
const code = cut('function drawCreature(', 'let lastT = performance.now()');
// what, left, top, width, height (in the drawing's own units), pixels per unit, frames, which way time moves it
const LIST = [['fish', -18, -8, 32, 16, 2, 5, 'sway'], ['turtle', -24, -16, 56, 40, 1.5, 5, 'sway'], ['jelly', -20, -16, 40, 56, 1.5, 5, 'sway'], ['whale', -100, -24, 176, 48, 1, 3, 'sway'],
  ['lantern', -16, -8, 28, 16, 2, 6, 3], ['squid', -68, -32, 104, 64, 1, 5, 'sway'], ['angler', -16, -36, 56, 56, 1.5, 5, 'sway'], ['eel', -44, -12, 96, 24, 1.5, 6, 2], ['isopod', -20, -12, 40, 24, 2, 1, 'sway'], ['krill', -30, -16, 68, 32, 2, 8, 14]];
(async () => {
  const b = await chromium.launch(), p = await b.newPage();
  fs.mkdirSync(out, { recursive: true });
  for (const [k, x, y, w, h, s, n, mv] of LIST) {
    const url = await p.evaluate(([code, k, x, y, w, h, s, n, mv]) => {
      const cv = document.createElement('canvas'), W = 840;      // W: what the krill is sized for
      cv.width = w * s; cv.height = h * s * n;
      const cx = cv.getContext('2d');
      const draw = new Function('cx', 'W', code + ';return { drawCreature, drawKrill }')(cx, W);
      for (let i = 0; i < n; i++) {
        cx.setTransform(s, 0, 0, s, -x * s, (-y + h * i) * s);
        cx.save(); cx.beginPath(); cx.rect(x, y, w, h); cx.clip();
        if (k === 'krill') { cx.scale(.5, .5); draw.drawKrill(0, 0, i / n * Math.PI * 2 / mv, 0); }      // it draws itself twice the size
        else draw.drawCreature({ k, dir: 1, s: 1, ph: 0 }, 0, 0, mv === 'sway' ? (n > 1 ? Math.asin(-1 + 2 * i / (n - 1)) : 0) / 1.3 : i / n * Math.PI * 2 / mv);
        cx.restore();
      }
      return cv.toDataURL('image/png');
    }, [code, k, x, y, w, h, s, n, mv]);
    fs.writeFileSync(path.join(out, k + '.png'), Buffer.from(url.split(',')[1], 'base64'));
  }
  await b.close();
})();
