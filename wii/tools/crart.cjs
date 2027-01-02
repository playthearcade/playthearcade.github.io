#!/usr/bin/env node
// Draws Card Royale's units, towers, cards, arenas, chests and emotes with the website's own code, as pictures for the Wii:
//   node tools/crart.cjs <the website's card-royale/index.html> <Lilita One .woff2> assets/packs/cr <a python with Pillow and numpy>
// Every unit becomes one sheet of frames with two palettes, one for each team (tools/crspr.py), so both teams share the pixels.
'use strict';
const fs = require('fs'), os = require('os'), path = require('path'), { execFileSync } = require('child_process'), { chromium } = require('playwright');
const [, , page_, font, out, py] = process.argv, html = fs.readFileSync(page_, 'utf8'), lilita = fs.readFileSync(font);
const S = 18;                                     // pixels for a tile of the arena
const TS = 14.5, OY = 20;                          // as source/crdraw.h
(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 900, height: 700 }, deviceScaleFactor: 1 }), tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'cr-'));
  fs.mkdirSync(out, { recursive: true });
  await p.route('**/*', r => { const u = r.request().url(); return u === 'https://a.test/' ? r.fulfill({ contentType: 'text/html', body: html }) : /fonts\.googleapis/.test(u) ? r.fulfill({ contentType: 'text/css', body: '@font-face{font-family:"Lilita One";src:url(https://a.test/f.woff2)}' }) : /f\.woff2/.test(u) ? r.fulfill({ contentType: 'font/woff2', headers: { 'access-control-allow-origin': '*' }, body: lilita }) : r.abort(); });
  await p.goto('https://a.test/'); await p.evaluate(() => document.fonts.load('20px "Lilita One"'));
  await p.addScriptTag({ content: `
    const S_ = ${S}, BOX = S_ * 7;
    const mk_ = (w, h) => { const c = document.createElement('canvas'); c.width = w; c.height = h; return [c, c.getContext('2d', { willReadFrequently: true })]; };
    const shot_ = f => { const [c, g] = mk_(BOX, BOX); g.translate(BOX / 2, BOX - S_ * 2); f(g); return g.getImageData(0, 0, BOX, BOX); };
    const same_ = (a, b) => { let n = 0; for (let i = 0; i < a.data.length; i += 4) if (Math.abs(a.data[i] - b.data[i]) + Math.abs(a.data[i + 1] - b.data[i + 1]) + Math.abs(a.data[i + 2] - b.data[i + 2]) + Math.abs(a.data[i + 3] - b.data[i + 3]) > 60) n++; return n; };
    // frames: [[team 0's picture, team 1's], ...] -> the two sheets, and where each frame is
    function sheet_(frames) {
      const R = [], W = 256; let x = 0, y = 0, rowh = 0, most = 0;
      for (const [a, b] of frames) {
        let x0 = BOX, y0 = BOX, x1 = -1, y1 = -1;
        for (const d of [a.data, b.data]) for (let j = 0; j < BOX; j++) for (let i = 0; i < BOX; i++) if (d[(j * BOX + i) * 4 + 3] > 8) { x0 = Math.min(x0, i); x1 = Math.max(x1, i); y0 = Math.min(y0, j); y1 = Math.max(y1, j); }
        if (x1 < 0) throw Error('an empty frame');
        const w = x1 - x0 + 3, h = y1 - y0 + 3; if (x + w > W) { x = 0; y += rowh; rowh = 0; }
        R.push([x, y, w, h, x0 - 1 - BOX / 2, y0 - 1 - (BOX - S_ * 2)]); x += w; rowh = Math.max(rowh, h); most = Math.max(most, x);
      }
      const w = Math.ceil(most / 8) * 8, h = Math.ceil((y + rowh) / 4) * 4;
      return { R, w, h, png: [0, 1].map(k => { const [c, g] = mk_(w, h); frames.forEach((f, i) => { const [cx, cy, fw, fh, ox, oy] = R[i], [t, tg] = mk_(BOX, BOX); tg.putImageData(f[k], 0, 0); g.drawImage(t, ox + BOX / 2, oy + BOX - S_ * 2, fw, fh, cx, cy, fw, fh); }); return c.toDataURL(); }) };
    }
    const SPEED_ = { minion: 18, bat: 22, dragon: 10, hound: 7, gryphon: 9, hornet: 40, blob: 6, spirit: 8, pylon: 2, atower: 4, totem: 3, shrine: 3, barracks: 4 }, TAU_ = Math.PI * 2;
    function unit_(id) {
      const d = DEF[id], base = { walk: 0, sw: 0, look: 0, aim: 0, heat: 0, charge: .4, gen: 0 }, at = (o, t) => shot_(g => drawThing(g, d, S_, 0, Object.assign({}, base, o), t || 0)), zero = at({});
      const moves = { walk: [1, 2, 4].some(v => same_(zero, at({ walk: v }))), sw: same_(zero, at({ sw: .7 })) > 3, aim: same_(zero, at({ aim: 1 })) > 3, heat: same_(zero, at({ heat: 2 })) > 3, charge: same_(zero, at({ charge: 1 })) > 3, gen: same_(zero, at({ gen: .5 })) > 3, t: [.13, .31, .7, 1.1].some(v => same_(zero, at({}, v)) > 3) };
      const sp = SPEED_[d.art.shape];
      let src = 0, n = 1, f = () => [{}, 0];
      if (moves.aim) { src = 3; n = 16; f = i => [{ aim: i / 16 * TAU_ }, 0]; }
      else if (moves.heat) { src = 4; n = 3; f = i => [{ heat: i }, 0]; }
      else if (moves.gen) { src = 5; n = 8; f = i => [{ gen: i / 8 }, 0]; }
      else if (sp) { src = 2; n = 6; f = i => [{}, i / 6 * TAU_ / sp]; }
      else if (moves.walk) { src = 1; n = 6; f = i => [{ walk: i / 6 * TAU_ }, 0]; }
      const ns = moves.sw && src < 3 ? 3 : 0, na = moves.charge ? 2 : 1, F = [], both = (o, t) => [0, 1].map(k => shot_(g => drawThing(g, d, S_, k, Object.assign({}, base, o), t)));
      for (let a = 0; a < na; a++) { const c = { charge: a ? 1 : .4 }; for (let i = 0; i < n; i++) { const [o, t] = f(i); F.push(both(Object.assign({}, o, c), t)); } for (let i = 1; i <= ns; i++) F.push(both(Object.assign({ sw: i / 3 }, c), 0)); }
      F.push([0, 1].map(k => shot_(g => { const o = outlineSprite(id, k, S_); g.drawImage(o.c, -o.ox, -o.oy, o.w, o.h); })));
      return Object.assign(sheet_(F), { src, n, ns, na, speed: sp || 0, moves });
    }
    function extra_(list) { return Object.assign(sheet_(list.map(f => [0, 1].map(k => shot_(g => f(g, k))))), { src: 0, n: list.length, ns: 0, na: 1, speed: 0 }); }
  ` });
  const put = (n, url) => fs.writeFileSync(path.join(out, n + '.png'), Buffer.from(url.split(',')[1], 'base64')), spr = (n, u) => { u.png.forEach((x, k) => fs.writeFileSync(path.join(tmp, `${n}.${k}.png`), Buffer.from(x.split(',')[1], 'base64'))); delete u.png; fs.writeFileSync(path.join(tmp, n + '.json'), JSON.stringify(u)); };
  const ids = await p.evaluate('CARDS.map(c => c.id).concat(Object.keys(DEF).filter(k => !CARDS.some(c => c.id === k)))'); let log = [];
  const cards = await p.evaluate('CARDS.map(c => c.id)');
  for (const [i, id] of ids.entries()) {
    if (await p.evaluate(`DEF[${JSON.stringify(id)}].type === 'spell'`)) continue;
    const u = await p.evaluate(`unit_(${JSON.stringify(id)})`), n = i < cards.length ? i : 100 + i - cards.length; log.push(`${n} ${id} src${u.src} ${u.n}+${u.ns} x${u.na} ${u.w}x${u.h} ${Object.keys(u.moves).filter(k => u.moves[k])}`); spr('u' + n, u);
  }
  // what stands on the towers: the King asleep or awake, his cannon, the Princess and her bow; and the spells that fly
  spr('king', await p.evaluate(`extra_([g => drawHuman(g, { body: TEAM[0].m, skin: '#f2c08f', beard: '#f0f0f0', helm: 'crown', w: 'none', cape: 1 }, S_ * 1.25, 0, { look: 0 })].map(() => (g, k) => drawHuman(g, { body: TEAM[k].m, skin: '#f2c08f', beard: '#f0f0f0', helm: 'crown', w: 'none', cape: 1 }, S_ * 1.25, k, { look: 0 })))`));
  spr('princess', await p.evaluate(`extra_([0, 1, 2, 3].map(i => (g, k) => drawHuman(g, { body: TEAM[k].m, skin: '#f7c9a0', hair: '#ffd34a', helm: 'hood', w: 'bow', fem: 1 }, S_ * .95, k, { look: 0, sw: i / 3 })))`));
  spr('fly', await p.evaluate(`extra_([['rocket', 1.1], ['barrel', .9], ['hive', .8], ['meteor', 1.6], ['freeze', .35 * 2], ['log', 2.2]].map(([n, k]) => g => { g.translate(0, -S_ * 1.5); drawSpellIcon(g, n, S_ * k); }))`));
  execFileSync(py, [path.join(__dirname, 'crspr.py'), tmp, out], { stdio: 'inherit' });
  // towers: every skin, both teams, and the rubble
  await p.evaluate('DPR = 1').catch(() => {});
  const size = {};
  for (const tw of ['princess', 'king']) {
    const skins = await p.evaluate('Object.keys(SKIN_PAL)');
    for (const [i, sk] of skins.entries()) for (const k of [0, 1]) {
      const r = await p.evaluate(([tw, sk, k, S]) => { TOWER_SKIN[k] = sk; const L = towerLayer(tw, k, S, 'live'), c = document.createElement('canvas'); c.width = Math.ceil(L.c.width / 4) * 4; c.height = Math.ceil(L.c.height / 4) * 4; c.getContext('2d').drawImage(L.c, 0, 0); return [c.toDataURL(), L.ox, L.oy, c.width, c.height]; }, [tw, sk, k, S]);
      put(`t${tw[0]}${i}${k}`, r[0]); size[tw] = r.slice(1);
    }
    const r = await p.evaluate(([tw, S]) => { const L = towerLayer(tw, 0, S, 'dead'), c = document.createElement('canvas'); c.width = Math.ceil(L.c.width / 4) * 4; c.height = Math.ceil(L.c.height / 4) * 4; c.getContext('2d').drawImage(L.c, 0, 0); return c.toDataURL(); }, [tw, S]); put(`t${tw[0]}x`, r);
  }
  // cards: the picture on each, 80 x 96
  for (const [i, id] of cards.entries()) put(`c${i}.565`, await p.evaluate(id => { const c = document.createElement('canvas'); c.width = 80; c.height = 96; const g = c.getContext('2d'); g.imageSmoothingQuality = 'high'; g.drawImage(portrait(id), 0, 0, 80, 96); return c.toDataURL(); }, id));
  // the arenas to fight in (a JPEG for each look) and their little islands for the menus
  for (const t of await p.evaluate('Object.keys(THEMES)')) {
    const a = await p.evaluate(t => ARENA_THEME.indexOf(t), t), u = await p.evaluate(([a, TS, OY]) => { const k = 2, c = document.createElement('canvas'), d = document.createElement('canvas'); c.width = 854 * k; c.height = 480 * k; drawArenaBG(c.getContext('2d'), TS * k, (854 - 18 * TS) / 2 * k, OY * k, 854 * k, 480 * k, a); d.width = 856; d.height = 480; const g = d.getContext('2d'); g.imageSmoothingQuality = 'high'; g.drawImage(c, 0, 0, 854, 480); g.drawImage(c, 853 * k, 0, 1, 480 * k, 854, 0, 2, 480); return d.toDataURL('image/jpeg', .88); }, [a, TS, OY]);
    fs.writeFileSync(path.join(out, 'bg.' + t + '.bin'), Buffer.from(u.split(',')[1], 'base64'));
  }
  for (let a = 0; a < 11; a++) put('isle' + a, await p.evaluate(a => { const c = document.createElement('canvas'); c.width = 200; c.height = 152; const g = c.getContext('2d'); g.imageSmoothingQuality = 'high'; g.drawImage(arenaCanvas(a), 0, 0, 200, 152); return c.toDataURL(); }, a));
  for (const [i, c] of ['free', 'silver', 'gold', 'crown', 'giant', 'magic', 'smagic', 'legend'].entries()) for (const o of [0, 1]) put(`ch${i}${o}`, await p.evaluate(([c, o]) => { const d = document.createElement('canvas'); d.width = 120; d.height = 108; d.getContext('2d').drawImage(chestCanvas(c, 240, !!o), 0, 0, 120, 108); return d.toDataURL(); }, [c, o]));
  // emoji: the emotes in order, then the menus' (source/cr.h lists them)
  const EM = (await p.evaluate('EMOTES.filter(e => e.f).map(e => e.f)')).concat(['🛒', '🃏', '⚔️', '🗺️', '📊', '👥', '🏆', '🤝', '🎯', '📺', '🏰', '📜', '🎁', '🎬', '⚙️', '🎓', '❄️', '💡', '🔒', '⭐', '🔥', '⏳', '🦁', '🦅', '🐺', '⚡', '🍀', '🏅', '🪞', '🎴', '📅', '🛣️', '🎮', '❓', '📋', '😀', '👀']);
  await p.setContent(`<style>html,body{margin:0;background:transparent}#x{width:448px}#x div{float:left;width:56px;height:56px;font:44px/56px 'Noto Color Emoji';text-align:center;overflow:hidden}</style><div id="x">${EM.map(e => `<div>${e}</div>`).join('')}</div>`);
  await p.screenshot({ path: path.join(out, 'emoji.png'), omitBackground: true, clip: { x: 0, y: 0, width: 448, height: Math.ceil(EM.length / 8) * 56 } });
  // coins, gems and the like, white shapes cut as the page's CSS cuts them: gold coin, gem, trophy, crown
  const cut = (w, h, poly, bg) => `<div style="position:absolute;left:0;top:0;width:${w}px;height:${h}px;background:${bg};clip-path:polygon(${poly})"></div>`;
  const ICON = [`<div style="position:absolute;left:1px;top:1px;width:38px;height:38px;box-sizing:border-box;border-radius:50%;background:radial-gradient(circle at 35% 30%,#fff3a0,#ffc72c 45%,#d88a00);border:3px solid #6a3c00"></div>`, `<div style="position:absolute;left:3px;top:1px">${cut(34, 38, '50% 0,100% 30%,82% 100%,18% 100%,0 30%', 'linear-gradient(135deg,#bfffd0,#2fd06a 50%,#108a3a)')}</div>`,
    `<div style="position:absolute;left:1px;top:1px">${cut(38, 38, '10% 0,90% 0,90% 18%,100% 18%,100% 40%,80% 58%,62% 62%,60% 76%,76% 84%,76% 100%,24% 100%,24% 84%,40% 76%,38% 62%,20% 58%,0 40%,0 18%,10% 18%', 'linear-gradient(#ffe57a,#f2a70f)')}</div>`].concat([['#ffe57a', '#f0a00a'], ['#8ad0ff', '#2a7ad8'], ['#ff9a8a', '#d8302a'], ['#ffffff', '#ffffff']].map(c => `<div style="position:absolute;left:0;top:4px">${cut(40, 32, '0 25%,25% 55%,50% 0,75% 55%,100% 25%,90% 100%,10% 100%', `linear-gradient(${c})`)}</div>`));
  await p.setContent(`<style>html,body{margin:0;background:transparent}</style>${ICON.map((x, i) => `<div style="position:absolute;left:${i * 40}px;top:0;width:40px;height:40px">${x}</div>`).join('')}`);
  await p.screenshot({ path: path.join(out, 'icons.png'), omitBackground: true, clip: { x: 0, y: 0, width: 280, height: 40 } });
  console.log(log.join('\n')); console.log('towers', JSON.stringify(size), 'emoji', EM.length);
  await b.close(); fs.rmSync(tmp, { recursive: true });
})().catch(e => { console.error(e); process.exit(1); });
