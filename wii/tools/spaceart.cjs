#!/usr/bin/env node
// Draws Space Strike's ships, bosses, shots and title with the website's own page, as pictures for the Wii:
//   node tools/spaceart.cjs <the website's space-strike/index.html> assets/packs/space
// The two .woff files in there are Inter (SIL Open Font License); the titles are drawn with its heaviest weight.
'use strict';
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
const out = process.argv[3];
let html = fs.readFileSync(process.argv[2], 'utf8');
const swap = (a, b) => { if (!html.includes(a)) throw Error('the page has changed: ' + a); html = html.replace(a, b); };
swap("const ctx = canvas.getContext('2d', { alpha: false });", "let ctx = canvas.getContext('2d');");
swap('requestAnimationFrame(frame);\n\n', '\n\n');
swap("  // keep the menu looking alive", "  window.X = { game, ENEMY, WORLDS, draw(c, f) { const o = ctx; ctx = c; f(); ctx = o; }, drawEnemyShip, drawBoss, drawPlayer, drawPowerups, drawBullets, drawBlob };");
html = html.replace(/<script src=[^>]*><\/script>/g, '');
// in the order source/spacegame.c has them
const SHAPES = ['grunt', 'wasp', 'tank', 'drone', 'slicer', 'orb', 'wraith', 'spitter', 'jugg', 'hexpad', 'dart', 'diamond', 'crescent', 'manta', 'claw', 'blade', 'pod', 'ringed', 'star', 'chevron'];
(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 640, height: 480 } });
  fs.mkdirSync(out, { recursive: true });
  await p.setContent(html);
  const save = (name, url) => fs.writeFileSync(path.join(out, name + '.png'), Buffer.from(url.split(',')[1], 'base64'));
  const draw = async (name, w, h, f, arg) => save(name, await p.evaluate(([w, h, f, arg]) => {
    const c = document.createElement('canvas'); c.width = w; c.height = h; const x = c.getContext('2d');
    X.draw(x, () => new Function('x', 'arg', 'const { game, ENEMY, WORLDS } = X;' + f)(x, arg)); return c.toDataURL();
  }, [w, h, f, arg]));
  const at = (i, n, s) => `x.setTransform(${s}, 0, 0, ${s}, 0, 0);`;
  // every kind of enemy, 72 units across, 14 in a row
  await draw('enemy', 1008, 216, `Object.keys(ENEMY).forEach((k, i) => { const e = ENEMY[k]; x.save(); x.beginPath(); x.rect(i % 14 * 72, Math.floor(i / 14) * 72, 72, 72); x.clip();
    X.drawEnemyShip({ ...e, x: i % 14 * 72 + 36, y: Math.floor(i / 14) * 72 + 36, angle: 0, flash: 0, maxHp: 1, hp: 1 }); x.restore(); });`);
  // the same shapes lit up when they're hit: black is the glow's colour
  await draw('flash.ia8', 1008, 144, `arg.forEach((s, i) => X.drawEnemyShip({ shape: s, r: 10, glow: 'rgba(0,0,0,.55)', color: '#fff', x: i % 14 * 72 + 36, y: Math.floor(i / 14) * 72 + 36, angle: 0, flash: 1, maxHp: 1, hp: 1 }));`, SHAPES);
  // the ten bosses, 164 units across at three quarters, 8 in a row, and one lit up. Their core pulses: that's drawn on top
  const boss = (pal, x, y, flash) => `x.setTransform(.75, 0, 0, .75, ${x}, ${y}); game.time = 0; game.boss = { alive: true, x: 82, y: 82, flash: ${flash}, palette: ${pal} }; X.drawBoss();`;
  await draw('boss', 992, 248, Array.from({ length: 10 }, (_, i) => boss(`WORLDS[${i}].boss`, i % 8 * 124, Math.floor(i / 8) * 124, 0)).join(''));
  await draw('bosslit.ia8', 124, 124, boss("{ glow: 'rgba(0,0,0,0)', core: '#fff', ring: '#fff' }", 0, 0, 1));
  // one ship for each player: the website's, and three in other colours
  await draw('ship', 320, 80, `[0, 165, 290, 215].forEach((h, i) => { const c = document.createElement('canvas'); c.width = c.height = 80; const y = c.getContext('2d'); const t = y.fill, r = Math.random; Math.random = () => 0; let n = 0;
    y.fill = function () { if (n++) t.call(this); }; game.player = { x: 40, y: 40, r: 13, invuln: 0 }; X.draw(y, X.drawPlayer); Math.random = r; x.filter = 'hue-rotate(' + h + 'deg)'; x.drawImage(c, i * 80, 0); });`);
  await draw('flame', 16, 24, `const g = x.createLinearGradient(0, 0, 0, 24); g.addColorStop(0, 'rgba(180,245,255,.95)'); g.addColorStop(.5, 'rgba(90,200,255,.5)'); g.addColorStop(1, 'rgba(60,120,255,0)'); x.fillStyle = g; x.beginPath(); x.moveTo(2, 0); x.lineTo(14, 0); x.lineTo(8, 24); x.fill();`);
  await draw('shot', 32, 48, `game.bullets = [{ x: 16, y: 26 }]; game.ebullets = []; X.drawBullets();`);
  await draw('eshot.ia8', 40, 40, `x.setTransform(1.25, 0, 0, 1.25, 0, 0); game.bullets = []; game.ebullets = [{ x: 16, y: 16, r: 5, color: '#000' }]; X.drawBullets();`);
  await draw('power', 192, 64, `x.scale(1, 1); game.powerups = ['power', 'shield', 'life'].map((t, i) => ({ type: t, x: 32 + i * 64, y: 32, t: 0 })); X.drawPowerups();`);
  await draw('blob.i8', 128, 128, `const g = x.createRadialGradient(64, 64, 0, 64, 64, 64); for (let i = 0; i <= 16; i++) g.addColorStop(i / 16, 'rgba(255,255,255,' + (1 - i / 16) ** 1.35 + ')'); x.fillStyle = g; x.fillRect(0, 0, 128, 128);`);
  await draw('vig.i8', 160, 120, `x.scale(1 / 6, 1 / 6); const g = x.createRadialGradient(480, 360, 180, 480, 360, 612); g.addColorStop(0, 'rgba(0,0,0,0)'); g.addColorStop(1, 'rgba(0,0,0,1)'); x.fillStyle = g; x.fillRect(0, 0, 960, 720);`);
  await draw('ring.i8', 64, 64, `x.strokeStyle = '#fff'; x.lineWidth = 2.5; x.beginPath(); x.arc(32, 32, 29, 0, 7); x.stroke();`);
  // the big words
  const font = fs.readFileSync(process.env.INTER900).toString('base64');
  await p.addStyleTag({ content: `@font-face{font-family:I9;src:url(data:font/woff2;base64,${font})} html,body,#stage,.screen,.panel{background:transparent!important;border:0!important;box-shadow:none!important;backdrop-filter:none!important} canvas,#hud{display:none!important} .title,.headline{font-family:I9!important;width:max-content;margin:0!important} .screen,.panel{padding:0!important;max-height:none!important;overflow:visible!important}` });
  await p.evaluate(() => document.fonts.load('40px I9'));
  const word = async (name, markup, w, h, css) => { await p.evaluate(([m, css]) => { document.body.innerHTML = `<div id="stage" style="width:640px;height:480px"><div style="position:absolute;left:0;top:0;${css}">${m}</div></div>`; }, [markup, css]); await p.evaluate(() => document.fonts.ready); await p.screenshot({ path: path.join(out, name + '.png'), omitBackground: true, clip: { x: 0, y: 0, width: w, height: h } }); };
  const mid = 'display:flex;align-items:center;justify-content:center;text-align:center;';
  await word('title', '<div class="title">SPACE<span>STRIKE</span></div>', 340, 132, mid + 'width:340px;height:132px;');
  for (const [n, t, c] of [['win', 'Sector secure', 'win'], ['final', 'Galaxy secured', 'win'], ['lose', 'Game over', 'lose']]) await word(n, `<div class="headline ${c}" style="white-space:nowrap">${t}</div>`, 372, 44, mid + 'width:372px;height:44px;');
  await b.close();
})();
