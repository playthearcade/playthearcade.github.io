#!/usr/bin/env node
// Draws Snake Rush's fruit, portals, walls, icons and emoji with the website's own page, as pictures for the Wii:
//   node tools/snakeart.cjs <the website's snake-rush/index.html> assets/packs/snake
// Its two fonts (Lilita One and Nunito, both under the SIL Open Font License) are in there too: assets.py turns them into pictures.
'use strict';
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
const html = fs.readFileSync(process.argv[2], 'utf8'), out = process.argv[3];
const cut = (a, b) => { const i = html.indexOf(a), j = html.indexOf(b, i); if (i < 0 || j < 0) throw Error('the page has changed: ' + a); return html.slice(i, j); };
const code = cut('const BOARD_A', '// snake drawn from cell-unit points');
const svg = id => { const m = html.slice(html.indexOf(`id="${id}"`)).match(/<svg[\s\S]*?<\/svg>/); if (!m) throw Error(id); return m[0]; };
// in the order source/snake.c lists them
const EMOJI = ['🍎', '🌀', '🧱', '🌌', '☠️', '🔁', '⚡', '🌙', '🌸', '⚙️', '👻', '🌫️', '🏃', '↔️', '💰', '⛰️', '⏱️', '📦', '🗺️', '🕳️', '🧪', '🎪', '🏆', '🐍', '⭐', '🔥', '🔒'];
const ICONS = ['skinBtn', 'bestBtn', 'howBtn', 'setBtn', 'quitBtn', 'pauseBtn', 'calNext', 'playBtn', 'onlineBtn', 'versusBtn', 'quickBtn'];
(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 700, height: 400 } });
  fs.mkdirSync(out, { recursive: true });
  await p.setContent(`<style>html,body{margin:0;background:transparent}#x{position:absolute;left:0;top:0}</style><div id="x"></div><script>${code}</script>`);
  const save = (name, url) => fs.writeFileSync(path.join(out, name + '.png'), Buffer.from(url.split(',')[1], 'base64'));
  const draw = async (name, w, h, js) => save(name, await p.evaluate(([w, h, js]) => { const c = document.createElement('canvas'); c.width = w; c.height = h; new Function('ctx', js)(c.getContext('2d')); return c.toDataURL(); }, [w, h, js]));
  // a cell is 32 across; t is picked so nothing is bobbing
  for (const [n, k] of [['apple', 'a'], ['poison', 'p'], ['gold', 'g']]) await draw(n, 32, 32, `drawApple(ctx, 16, 16, 32 * .38, -16 * .05 / 4, '${k}')`);
  await draw('rock', 32, 32, 'drawWall(ctx, 0, 0, 32, true)');
  await draw('wall', 32, 32, 'drawWall(ctx, 0, 0, 32, false)');
  // portals: the hole, and what turns in it, in each pair's colour
  await draw('hole', 160, 32, 'const s = ctx.stroke; ctx.stroke = () => {}; for (let i = 0; i < 5; i++) drawPortal(ctx, 16 + i * 32, 16, 32 * .42, 0, i);');
  await draw('swirl', 160, 32, 'ctx.fill = () => {}; for (let i = 0; i < 5; i++) drawPortal(ctx, 16 + i * 32, 16, 32 * .42, 0, i);');
  const snap = async (name, markup, w, h) => { await p.evaluate(m => { document.querySelector('#x').innerHTML = m; }, markup); await p.screenshot({ path: path.join(out, name + '.png'), omitBackground: true, clip: { x: 0, y: 0, width: w, height: h } }); };
  const grid = (items, s, n, css) => `<div style="width:${s * n}px;${css}">` + items.map(e => `<div style="float:left;width:${s}px;height:${s}px;display:flex;align-items:center;justify-content:center;overflow:hidden">${e}</div>`).join('') + '</div>';
  await snap('emoji', grid(EMOJI, 40, 9, "font:32px/40px 'Noto Color Emoji'"), 360, 120);
  const line = 'fill:none;stroke:#fff;stroke-width:2.3;stroke-linecap:round;stroke-linejoin:round';
  await snap('icons.i8', grid(ICONS.map((id, i) => svg(id).replace('<svg', `<svg width="30" height="30" style="${i < 7 ? line : 'fill:#fff'}"`)), 32, 11, ''), 352, 32);
  await snap('star.i8', '<svg width="32" height="32" viewBox="0 0 24 24" style="fill:#fff;display:block"><path d="M12 1.2l3.3 6.9 7.5 1-5.5 5.2 1.4 7.5-6.7-3.7-6.7 3.7 1.4-7.5L1.2 9.1l7.5-1z"/></svg>', 32, 32);
  // the page's background: faint scales, drawn here at full strength
  const scales = cut('url("data:image/svg+xml', '),').slice(5, -1).replace("stroke-opacity='.035'", '');
  await snap('scales.i8', `<style>#s{width:320px;height:192px;background:url("${scales}")}</style><div id="s"></div>`, 320, 192);
  await b.close();
})();
