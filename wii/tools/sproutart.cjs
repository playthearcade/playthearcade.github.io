#!/usr/bin/env node
// Draws Sproutling's worlds and everyone in them with the website's own page, as small pictures for the Wii:
//   node tools/sproutart.cjs <the website's sproutling/index.html> assets/packs/sprout
// The .woff files in there are Press Start 2P (SIL Open Font License), as on the website.
'use strict';
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
const out = process.argv[3];
let html = fs.readFileSync(process.argv[2], 'utf8');
const swap = (a, b) => { if (!html.includes(a)) throw Error('the page has changed: ' + a); html = html.replace(a, b); };
swap('requestAnimationFrame(frame);\ndocument', 'document');
swap('window.SPROUT={', 'window.Y={BIOMES,OL,FONT,OFF,HERO,HPAL,PCOLS,heroFor,toC,rows,whiteG,GEMS,GEMICON,LIFEICON,BERRY,FRUIT,HEART,CPON,CPOFF,CRYSTAL,PEDESTAL,SEED,SPARK,bgSet,SP,drawSky,cv,ctx,size(w,h){W=w;H=h;cv.width=w;cv.height=h},title(w,sc){const c=document.createElement("canvas");c.width=w;c.height=44;return c}};window.SPROUT={');
html = html.replace(/<script src=[^>]*><\/script>/g, '').replace(/<link[^>]*>/g, '');
(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 640, height: 480 } });
  p.on('pageerror', e => { console.error(e); process.exit(1); });
  fs.mkdirSync(out, { recursive: true });
  await p.setContent(html);
  const save = (name, url) => fs.writeFileSync(path.join(out, name + '.png'), Buffer.from(url.split(',')[1], 'base64'));
  const draw = async (name, w, h, f, arg) => save(name, await p.evaluate(([w, h, f, arg]) => {
    const c = document.createElement('canvas'); c.width = w; c.height = h; const x = c.getContext('2d'); x.imageSmoothingEnabled = false;
    new Function('x', 'arg', f)(x, arg); return c.toDataURL();
  }, [w, h, f, arg]));
  // one cell of a sheet: 34 apart, with a pixel of room; a tile's edges are repeated into it, so its neighbours never show through
  const layers = [];
  for (let w = 0; w < 15; w++) {
    await draw(`w${w}sky.pal`, 428, 240, `Y.size(428, 240); Y.drawSky(arg); x.drawImage(Y.cv, 0, 0);`, w);
    const l = await p.evaluate(w => Y.bgSet(w).map(l => ({ h: l.c.height, par: l.par, drift: l.drift || 0, top: l.top == null ? -1 : l.top, dy: l.dy || 0, fill: l.fill || null })), w);
    layers.push(l);
    for (let i = 0; i < l.length; i++) await draw(`w${w}bg${i}.pal`, 512, l[i].h + 3 & ~3, `x.drawImage(Y.bgSet(arg[0])[arg[1]].c, 0, 0);`, [w, i]);
    await draw(`w${w}t.pal`, 144, 36, `const t = Y.SP(arg).t, l = [t.top[0], t.top[1], t.fill[0], t.fill[1], t.mys[0], t.mys[1], t.mys[2], t.used, t.brick, t.solid, t.ice, t.lava[0], t.lava[1], t.lava[2], t.lava[3]];
      l.forEach((c, i) => { const X = i % 8 * 18, Y_ = (i >> 3) * 18; for (const [a, b] of [[0, 1], [2, 1], [1, 0], [1, 2], [1, 1]]) x.drawImage(c, X + a, Y_ + b); });`, w);
    await draw(`w${w}s.pal`, 272, 92, `const s = Y.SP(arg), t = s.t, l = [s.blob[0].r, s.blob[1].r, s.blobSq.r, s.beetle[0].r, s.beetle[1].r, s.shell.r, s.spiky[0].r, s.spiky[1].r, s.bat[0].r, s.bat[1].r, s.hopper[0].r, s.hopper[1].r, s.shooter[0].r, s.shooter[1].r, ...s.ember, s.icicle, s.orb,
      t.plat, t.spike, t.lavaTop[0], t.lavaTop[1], t.lavaTop[2], t.lavaTop[3], t.spring[0], t.spring[1]];
      if (l.length !== 27) throw Error('27');
      l.forEach((c, i) => { if (c.width > 16 || c.height > 20) throw Error(i + ' is ' + c.width + 'x' + c.height); const X = i % 15 * 18 + 1, Y_ = (i / 15 | 0) * 22 + 1; if (i > 18 && i < 25) { x.drawImage(c, X - 1, Y_ + 20 - c.height); x.drawImage(c, X + 1, Y_ + 20 - c.height); } x.drawImage(c, X, Y_ + 20 - c.height); });
      [s.boss[0].r, s.boss[1].r, s.bossW[0].r, s.bossW[1].r].forEach((c, i) => { if (c.width !== 32) throw Error('boss ' + c.width); x.drawImage(c, 1 + i * 34, 46 + 42 - c.height); });
`, w);
    await draw(`w${w}d.pal`, 272, 48, `Y.SP(arg).deco.forEach((c, i) => { if (i > 7 || c.width > 32 || c.height > 46) throw Error('deco ' + c.width + 'x' + c.height); x.drawImage(c, 1 + i * 34, 47 - c.height); });`, w);
  }
  const sizes = await p.evaluate(() => Y.BIOMES.map((_, w) => ({ deco: Y.SP(w).deco.map(c => [c.width, c.height]), boss: Y.SP(w).boss[0].r.height, orb: [Y.SP(w).orb.width, Y.SP(w).orb.height], ice: [Y.SP(w).icicle.width, Y.SP(w).icicle.height], em: [Y.SP(w).ember[0].width, Y.SP(w).ember[0].height], sq: Y.SP(w).blobSq.r.height, bt: Y.SP(w).beetle[0].r.height, sh: Y.SP(w).shell.r.height })));
  const common = await p.evaluate(() => Object.fromEntries(['GEMICON', 'LIFEICON', 'BERRY', 'FRUIT', 'HEART', 'CPON', 'CPOFF', 'PEDESTAL', 'SEED'].map(k => [k, [Y[k].width, Y[k].height]]).concat(['GEMS', 'CRYSTAL', 'SPARK'].map(k => [k, Y[k].map(c => [c.width, c.height])]))));
  console.error(JSON.stringify(sizes), JSON.stringify(common), await p.evaluate(() => [Y.HERO[0][0][0].r.height, Y.HERO[0][1][0].r.height]));
  // six players' colours, plain and fiery; small then big, four poses each
  await draw('hero.pal', 144, 312, `for (let k = 0; k < 12; k++) for (let s = 0; s < 2; s++) for (let f = 0; f < 4; f++) { const c = Y.heroFor(k >> 1, k & 1)[s][f].r; x.drawImage(c, (s * 4 + f) * 18 + 1, k * 26 + 25 - c.height); }`);
  // 24 x 36 each, standing on the bottom line
  await draw('bits.pal', 192, 72, `[...Y.GEMS, ...Y.CRYSTAL, Y.GEMICON, Y.LIFEICON, Y.BERRY, Y.FRUIT, Y.HEART, Y.CPON, Y.CPOFF, Y.PEDESTAL, Y.SEED].forEach((c, i) => x.drawImage(c, i % 8 * 24 + 1, (i >> 3) * 36 + 35 - c.height)); `);
  await draw('spark.pal', 24, 12, `Y.SPARK.forEach((c, i) => x.drawImage(c, i * 12 + 1, 11 - c.height));`);
  // its letters, at twice the size so they stay sharp: white with a black outline, for text one, two and three pixels thick
  const chars = await p.evaluate(() => Object.keys(Y.FONT).filter(c => c !== ' ').join(''));
  for (const s of [1, 2, 3]) { const cw = (3 * s + 2) * 2 + 2, ch = (5 * s + 3) * 2 + 2, rows = Math.ceil(chars.length / 16);
    await draw(`font${s}.ia8`, 16 * cw + 3 & ~3, rows * ch + 3 & ~3, `const [s, chars, cw, ch] = arg; [...chars].forEach((c, i) => { const g = Y.FONT[c], X = i % 16 * cw + 3, Z = (i >> 4) * ch + 3; const put = (dx, dy) => { for (let k = 0; k < 15; k++) if (g[k] === '1') x.fillRect(X + dx * 2 + k % 3 * s * 2, Z + dy * 2 + (k / 3 | 0) * s * 2, s * 2, s * 2); }; x.fillStyle = '#000'; for (const o of Y.OFF) put(...o); x.fillStyle = '#fff'; put(0, 0); });`, [s, chars, cw, ch]); }
  for (const [n, W, sc] of [['logow', 424, 7], ['logon', 320, 5]]) await draw(n + '.pal', W, 40, `Y.size(arg[0], 40); Y.ctx.clearRect(0, 0, 999, 99); SPROUT.bigTitle('SPROUTLING', arg[0] / 2, 2, arg[1], ['#eaffb8', '#b8f070', '#7ad04a', '#4aa83a', '#2a7a30', '#ffffff']); x.drawImage(Y.cv, 0, 0);`, [W, sc]);
  fs.writeFileSync('source/sproutart.h', `// Made by tools/sproutart.cjs from the website's own page. Don't edit.\n#define SA_CHARS ${JSON.stringify(chars)}\n` +
    `static const struct { short h; float par, drift, top; short dy; unsigned fill; } sa_layer[15][4] = {\n` + layers.map(l => '  {' + Array.from({ length: 4 }, (_, i) => l[i] ? `{${l[i].h}, ${l[i].par}, ${l[i].drift}, ${l[i].top}, ${l[i].dy}, ${l[i].fill ? '0x' + l[i].fill.slice(1).toLowerCase() + 'ff' : 0}}` : '{0}').join(', ') + '},\n').join('') + '};\n' +
    `static const struct { unsigned char n, w[8], h[8]; } sa_deco[15] = {\n` + sizes.map(s => `  {${s.deco.length}, {${s.deco.map(d => d[0]).join(', ')}}, {${s.deco.map(d => d[1]).join(', ')}}},\n`).join('') + '};\n');
  if (layers.some(l => l.length > 4)) throw Error('more than four layers');
  // sounds, as the page makes them: [frequency or cutoff, seconds, wave or filter, volume, slide, start]
  const src = html.slice(html.indexOf('const SFX={'), html.indexOf('const SCL={')), S = {};
  const fx = new Function('tone', 'noise', src + 'return SFX')((f, d, type = 'square', v = .2, slide = 0, when = 0) => cur.push([f, d, type + '!', +(v * .5).toFixed(4), slide ? +(f * slide - f).toFixed(2) : 0, +when.toFixed(3)]),
    (d, v = .2, when = 0, freq = 3000, type = 'lowpass') => cur.push([freq, d, type, +(v * .5).toFixed(4), 0, +when.toFixed(3)]));
  let cur; for (const k in fx) { cur = []; fx[k](); S[k === 'select' ? 'pick' : k] = cur; }
  fs.writeFileSync(path.join(out, 'sounds.json'), JSON.stringify(S).replace(/\],"/g, '],\n"'));
  await b.close();
})();
