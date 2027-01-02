#!/usr/bin/env node
// Takes Cube Tower Defense's 3D models, pictures and unit tables out of the website's own page, for the Wii:
//   node tools/cubeart.cjs <the website's cube-tower-defense/index.html> assets/packs/cube source/cubedata.c source/cubedata.h
// The .woff files in the pack are Russo One and Barlow (SIL Open Font License).
'use strict';
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
const [, , page, out, cfile, hfile] = process.argv;
let html = fs.readFileSync(page, 'utf8');
const swap = (a, b) => { if (!html.includes(a)) throw Error('the page has changed: ' + a); html = html.replace(a, () => b); };
swap("if (/debug/.test(location.search)) window.__td =", "window.X = { THREE, TTYPES, ORDER, NEW_ORDER, UPG, UP_MULT, UP_MIN, ETYPES, SKIN, AVATARS, personModel, farmModel, depotModel, tankModel, cubeModel, box, cyl, lam, scene, PATH, upCost, BASE_OF, edgeTex, glowTex }; if (/debug/.test(location.search)) window.__td =");
html = html.replace(/<script src=[^>]*><\/script>/g, '');
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] }), p = await b.newPage({ viewport: { width: 854, height: 480 } });
  p.on('pageerror', e => console.log('page error', e.message));
  fs.mkdirSync(out, { recursive: true });
  await p.route('http://game/', r => r.fulfill({ contentType: 'text/html', body: html }));
  await p.goto('http://game/');
  await p.waitForFunction(() => window.X && Object.keys(X.AVATARS).length > 40);
  const R = await p.evaluate(() => {
    const { THREE } = X, hex = c => c.getHex();
    let z = 77; const rr = Math.random; Math.random = () => { z = (z * 16807) % 2147483647; return z / 2147483647; };
    // a mesh tree as lists of quads and triangles, one for each part that moves on its own. Colours are numbers in a palette.
    const pal = []; for (let i = 0; i < 5; i++) pal.push(0xff0000 + i);          // the first five: shirt, trousers, hat, ring, skin
    const colour = h => { let i = pal.indexOf(h); if (i < 0) { i = pal.length; pal.push(h); } return i; };
    const lists = [], names = [];
    const put = (name, root, skip = []) => {
      root.updateMatrixWorld(true);
      const inv = new THREE.Matrix4().copy(root.matrixWorld).invert(), Q = [], T = [], v = new THREE.Vector3(), n = new THREE.Vector3();
      const walk = o => {
        if (skip.includes(o)) return;
        if (o.isMesh) {
          const m = new THREE.Matrix4().multiplyMatrices(inv, o.matrixWorld), nm = new THREE.Matrix3().getNormalMatrix(m), g = o.geometry, P = g.attributes.position, N = g.attributes.normal, c = colour(hex(o.material.color));
          const vert = i => { v.fromBufferAttribute(P, i).applyMatrix4(m); n.fromBufferAttribute(N, i).applyMatrix3(nm).normalize(); return [v.x, v.y, v.z, n.x, n.y, n.z, c]; };
          const ix = g.index ? [...g.index.array] : [...Array(P.count).keys()];
          for (let i = 0; i < ix.length; i += 3) {
            const [a, b2, d] = ix.slice(i, i + 3), [e, f, h] = ix.slice(i + 3, i + 6);
            if (e === b2 && h === d && f !== undefined) { Q.push(vert(a), vert(b2), vert(f), vert(d)); i += 3; } else T.push(vert(a), vert(b2), vert(d));
          }
        }
        for (const k of o.children) walk(k);
      };
      walk(root); names.push(name); lists.push({ Q, T });
    };
    // the squad: each of the nine kinds of body once, its clothes in colours to be filled in
    const BODY = X.ORDER.slice(0, 9), looks = {}, muzzle = [];
    for (const k of BODY) {
      X.TTYPES.mark = { base: k, look: ['#ff0000', '#ff0001', '#ff0002', '#ff0003'] };
      const keep = X.SKIN.slice(); X.SKIN.fill('#ff0004'); const m = X.personModel('mark'); X.SKIN.splice(0, 4, ...keep);
      put(k + '_base', m.g, [m.aim]); put(k + '_aim', m.aim, m.spin ? [m.spin] : []); if (m.spin) put(k + '_spin', m.spin);
      muzzle.push([m.muzzle.position.x, m.muzzle.position.y, m.muzzle.position.z]);
      // what this kind itself wears: the same pieces in its own colours
      const a = [], b2 = [], real = X.personModel(k); m.g.traverse(o => o.isMesh && a.push(hex(o.material.color))); real.g.traverse(o => o.isMesh && b2.push(hex(o.material.color)));
      const L = [0, 0, 0, 0]; a.forEach((h, i) => { if (h >= 0xff0000 && h < 0xff0004) L[h - 0xff0000] = b2[i]; }); looks[k] = L;
    }
    delete X.TTYPES.mark;
    for (const k of X.NEW_ORDER) looks[k] = X.TTYPES[k].look.map(s => hex(new THREE.Color(s)));
    { const m = X.farmModel(); put('farm', m.g, [m.crops]); put('crops', m.crops); }
    put('depot', X.depotModel().g);
    { const m = X.tankModel(); put('tank', m.g, [m.turret]); put('turret', m.turret); }
    { const m = X.cubeModel('king'), c = new THREE.Group(); for (const o of [...m.body.children]) if (o.material.type === 'MeshLambertMaterial' && !o.material.map) c.add(o); put('crown', c); }
    // the land: the road, the tunnel, the fort, trees and a rock, built as the page builds them
    const G = () => { const g = new THREE.Group(); return g; }, FW = 64, PW = 3.6, PATH = X.PATH, { box, cyl, lam } = X;
    { const g = G(); for (const top of [0, 1]) for (let i = 0; i < PATH.length - 1; i++) { const [ax, az] = PATH[i], [bx, bz] = PATH[i + 1], len = Math.hypot(bx - ax, bz - az), w = top ? PW : PW + .7; const m = box(w, top ? .08 : .06, len + w, top ? '#d4b27a' : '#8a6a3f', (ax + bx) / 2, top ? .05 : .03, (az + bz) / 2, g, false); m.rotation.y = Math.atan2((bx - ax) / len, (bz - az) / len); } put('road', g); }
    { const g = G(), tx = -32.5, tz = PATH[0][1]; for (const [x, z2, r] of [[-35, tz - 6, 4.2], [-35, tz + 6, 4.2], [-37, tz, 5.5], [-34, tz - 10, 3], [-34, tz + 10, 3.4]]) { const m = new THREE.Mesh(new THREE.DodecahedronGeometry(r, 0), lam('#7c7f74')); m.position.set(x, r * .55, z2); m.scale.y = .85; g.add(m); }
      box(1.2, 5.2, 1.4, '#9a9c92', tx, 2.6, tz - 2.9, g); box(1.2, 5.2, 1.4, '#9a9c92', tx, 2.6, tz + 2.9, g); box(1.4, 1.2, 7.2, '#8b8d84', tx, 5.4, tz, g); box(.3, 4.6, 4.6, '#0b0d10', tx - .6, 2.35, tz, g, false); put('tunnel', g); }
    { const g = G(); box(6, 4, 1.2, '#c9c2b0', 0, 2, -5, g); box(6, 4, 1.2, '#c9c2b0', 0, 2, 5, g); box(1.2, 4, 11, '#c9c2b0', 3, 2, 0, g); box(1.2, 4, 2.6, '#c9c2b0', -3, 2, -3.7, g); box(1.2, 4, 2.6, '#c9c2b0', -3, 2, 3.7, g); box(1.3, .9, 5.2, '#c9c2b0', -3, 3.6, 0, g);
      for (const [x, z2] of [[-3, -5], [-3, 5], [3, -5], [3, 5]]) { cyl(1.1, 1.2, 5.4, 8, '#bdb5a2', x, 2.7, z2, g); cyl(.2, 1.3, 1.4, 8, '#9b3a2e', x, 6.1, z2, g); } cyl(.08, .08, 6, 6, '#666', .5, 7, 0, g); put('fort', g); }
    { const g = G(); box(4.8, .2, 9, '#a59d8a', .5, .1, 0, g); put('floor', g); }
    for (const [i, c] of ['#3f7d36', '#4c8c3a', '#5a9a41'].entries()) { const g = G(); cyl(.18, .26, 1.4, 6, '#6b4a2c', 0, .7, 0, g); const m = new THREE.Mesh(new THREE.IcosahedronGeometry(1.3, 0), lam(c)); m.position.y = 2.2; g.add(m); put('tree' + i, g); }
    { const g = G(); cyl(.18, .26, 1.4, 6, '#6b4a2c', 0, .7, 0, g); for (let k = 0; k < 3; k++) { const c = new THREE.Mesh(new THREE.ConeGeometry(1.25 - k * .3, 1.4, 7), lam('#2f6a34')); c.position.y = 1.6 + k * .75; g.add(c); } put('fir', g); }
    { const g = G(); g.add(new THREE.Mesh(new THREE.DodecahedronGeometry(1, 0), lam('#8f9188'))); put('rock', g); }
    for (const [n2, c] of [['pebble', '#b8945c'], ['petal0', '#ffffff'], ['petal1', '#ffd34d'], ['petal2', '#f472b6'], ['flag', '#f5b82e'], ['arrow', '#8b5a2b']]) { const g = G(); box(1, 1, 1, c, 0, 0, 0, g); put(n2, g); }
    { const g = G(), geo = new THREE.CylinderGeometry(.09, .09, .5, 8); geo.rotateX(Math.PI / 2); g.add(new THREE.Mesh(geo, lam('#4b5563'))); put('rocket', g); }
    { const g = G(); g.add(new THREE.Mesh(new THREE.SphereGeometry(.22, 10, 8), lam('#1b1b1b'))); put('bomb', g); }
    Math.random = rr;
    const kinds = [...X.ORDER.slice(0, 9), ...X.NEW_ORDER, 'depot', 'farm'];
    return { pal, lists, names, muzzle, looks, kinds, T: kinds.map(k => ({ k, ...X.TTYPES[k] })), skin: X.SKIN.map(s => hex(new THREE.Color(s))),
      U: kinds.map(k => ['A', 'B'].map(b2 => ({ name: X.UPG[k][b2].name, lv: X.UPG[k][b2].lv.map(l => ({ n: l.n, d: l.d, f: l.f.toString() })) }))), cost: kinds.map(k => [0, 1, 2].map(l => X.upCost(k, l))),
      pics: { edge: X.edgeTex.image.toDataURL(), glow: X.glowTex.image.toDataURL() } };
  });
  // the 3D lists, as the Wii's graphics chip reads them: 6 bytes of place, 3 of direction, 1 of colour twice (one for each light)
  const bins = [], table = [];
  let at = 0;
  for (const l of R.lists) {
    const parts = [];
    for (const [op, V] of [[0x81, l.Q], [0x91, l.T]]) if (V.length) {
      const o = Buffer.alloc(3 + V.length * 11); o[0] = op; o.writeUInt16BE(V.length, 1);
      V.forEach((v, i) => { const q = 3 + i * 11; for (let k = 0; k < 3; k++) { const s = Math.round(v[k] * 512); if (Math.abs(s) > 32767) throw Error('too far'); o.writeInt16BE(s, q + k * 2); o.writeInt8(Math.max(-64, Math.min(64, Math.round(v[3 + k] * 64))), q + 6 + k); } o[q + 9] = o[q + 10] = v[6]; });
      parts.push(o);
    }
    let d = Buffer.concat(parts); d = Buffer.concat([d, Buffer.alloc((32 - d.length % 32) % 32)]);
    table.push([at, d.length]); bins.push(d); at += d.length;
  }
  fs.writeFileSync(path.join(out, 'models.bin'), Buffer.concat(bins));
  const save = (name, url) => fs.writeFileSync(path.join(out, name + '.png'), Buffer.from(url.split(',')[1], 'base64'));
  const draw = async (name, w, h, f, arg) => save(name, await p.evaluate(async ([w, h, f, arg]) => { const c = document.createElement('canvas'); c.width = w; c.height = h; const x = c.getContext('2d'); const pic = u => new Promise(r => { const i = new Image(); i.onload = () => r(i); i.src = u; }); await new (Object.getPrototypeOf(async function () {}).constructor)('x', 'arg', 'pic', f)(x, arg, pic); return c.toDataURL(); }, [w, h, f, arg]));
  await draw('edge.565', 64, 64, `x.drawImage(await pic(arg), 0, 0);`, R.pics.edge);
  await draw('glow.i8', 64, 64, `x.drawImage(await pic(arg), 0, 0);`, R.pics.glow);
  // the little portraits, 64 across, 8 in a row: the units in the shop's order, then the other profile pictures
  const AV = [...R.kinds, 'red', 'green', 'purple', 'tank', 'king'];
  await draw('av', 512, Math.ceil(AV.length / 8) * 64, `x.imageSmoothingQuality = 'high'; for (const [i, k] of arg.entries()) x.drawImage(await pic(X.AVATARS[k]), i % 8 * 64, (i >> 3) * 64, 64, 64);`, AV);
  await draw('coin', 48, 48, `const g = x.createRadialGradient(16.8, 16.8, 0, 16.8, 16.8, 31.2); g.addColorStop(0, '#ffe28a'); g.addColorStop(.55, '#f5b82e'); g.addColorStop(1, '#b7791f'); x.fillStyle = g; x.beginPath(); x.arc(24, 24, 24, 0, 7); x.fill(); x.strokeStyle = '#7a4f0f'; x.lineWidth = 4.4; x.beginPath(); x.arc(24, 24, 21.8, 0, 7); x.stroke();`);
  await draw('disc.i8', 64, 64, `x.fillStyle = '#fff'; x.beginPath(); x.arc(32, 32, 31, 0, 7); x.fill();`);
  // the name
  await p.addStyleTag({ content: 'body > *{display:none!important} body, html{background:transparent!important} body > #shot{display:block!important;position:absolute;left:0;top:0;width:420px;height:212px;padding:6px 8px} .title{animation:none!important;text-shadow:0 4px 0 #000,0 10px 20px rgba(0,0,0,.6)!important;font-size:68px!important}' });
  await p.evaluate(() => { const d = document.createElement('div'); d.id = 'shot'; d.innerHTML = '<div class="title">CUBE<br>TOWER <em>DEFENSE</em></div>'; document.body.appendChild(d); });
  await p.evaluate(() => document.fonts.ready);
  await p.screenshot({ path: path.join(out, 'title.png'), omitBackground: true, clip: { x: 0, y: 0, width: 420, height: 212 } });
  await b.close();

  // ---------- the tables ----------
  const s = v => JSON.stringify(String(v)), num = v => { const n = +(v || 0); return Number.isInteger(n) ? String(n) : String(n); };
  const F = ['range', 'rate', 'dmg', 'splash', 'slow', 'slowK', 'cone', 'spread', 'interest', 'tankHp', 'tankDmg', 'tankSpeed', 'multi', 'extra', 'cluster', 'maxTanks', 'income', 'intMax'];
  const op = f => { // "T.dmg *= 1.5; T.range += 1;" as steps the Wii can take
    const body = f.slice(f.indexOf('{') + 1, f.lastIndexOf('}')).trim(), st = [];
    for (const q of body.split(';').map(x => x.trim()).filter(Boolean)) {
      let m;
      if ((m = /^T\.(\w+) (\*|\+)= ([\d.]+)$/.exec(q))) st.push([m[1], m[2] === '*' ? 'CU_MUL' : 'CU_ADD', m[3]]);
      else if ((m = /^T\.(\w+) = ([\d.]+)$/.exec(q))) st.push([m[1], 'CU_SET', m[2]]);
      else if ((m = /^T\.tankHp = Math\.round\(T\.tankHp \* ([\d.]+)\)$/.exec(q))) st.push(['tankHp', 'CU_ROUND', m[1]]);
      else if ((m = /^T\.slowK = Math\.min\(T\.slowK \|\| 0\.45, ([\d.]+)\)$/.exec(q))) st.push(['slowK', 'CU_COLDER', m[1]]);
      else if ((m = /^T\.cone = Math\.min\(1\.4, T\.cone \* ([\d.]+)\)$/.exec(q))) st.push(['cone', 'CU_WIDER', m[1]]);
      else throw Error('a new kind of upgrade: ' + q);
    }
    if (st.length > 3) throw Error('four steps: ' + f);
    return '{' + st.map(([a, o, v]) => `{${F.indexOf(a)}, ${o}, ${v}}`).join(', ') + '}';
  };
  const rgba = h => '0x' + (h & 0xffffff).toString(16).padStart(6, '0') + 'ff';
  const ringOf = T => rgba(parseInt(T.ring.slice(1), 16)), BODY = R.kinds.slice(0, 9);
  let c = `// Made by tools/cubeart.cjs from the website's page: don't edit.\n#include "cubedata.h"\n`;
  c += `const CuKind cu_kinds[CU_KINDS] = {\n` + R.T.map((T, i) => `  {${s(T.k)}, ${s(T.name)}, ${s(T.short)}, ${s(T.desc)}, ${T.base ? BODY.indexOf(T.base) : i < 9 ? i : T.k === 'depot' ? 'CU_DEPOT_BODY' : 'CU_FARM_BODY'}, ${T.price}, {${R.cost[i].join(', ')}}, ${ringOf(T)}, {${(R.looks[T.k] || [0, 0, 0, 0]).map(rgba).join(', ')}},\n   {.f = {${F.map(k => num(T[k])).join(', ')}}},\n   {` + R.U[i].map(U => `{${s(U.name)}, {` + U.lv.map(l => `{${s(l.n)}, ${s(l.d)}, ${op(l.f)}}`).join(',\n     ') + `}}`).join(',\n    ') + `}},`).join('\n') + `\n};\n`;
  c += `const float cu_muzzle[9][3] = {${R.muzzle.map(m => `{${m.map(v => v.toFixed(3) + 'f').join(', ')}}`).join(', ')}};\n`;
  c += `const unsigned cu_skin[4] = {${R.skin.map(rgba).join(', ')}};\nconst unsigned cu_pal[CU_PAL] = {${R.pal.map(rgba).join(', ')}};\n`;
  c += `const unsigned cu_lists[CUL_N][2] = {${table.map(t => `{${t[0]}, ${t[1]}}`).join(', ')}};\n`;
  fs.writeFileSync(cfile, c);
  let h = `// Made by tools/cubeart.cjs from the website's page: don't edit.\n#pragma once\n#define CU_KINDS ${R.kinds.length}\n#define CU_PAL ${R.pal.length}\n`;
  h += `enum { ${R.kinds.map(k => 'CU_' + k.toUpperCase()).join(', ')} };\nenum { CUL_${R.names.map(n => n.toUpperCase()).join(', CUL_')}, CUL_N };\nenum { CU_DEPOT_BODY = 9, CU_FARM_BODY };      // after the nine kinds of soldier\n`;
  h += `enum { ${F.map(k => 'CUF_' + k.toUpperCase()).join(', ')}, CUF_N };\nenum { CU_MUL = 1, CU_ADD, CU_SET, CU_ROUND, CU_COLDER, CU_WIDER };\n`;
  h += `typedef union { double f[CUF_N]; struct { double ${F.join(', ')}; }; } CuT;\ntypedef struct { const char *name, *text; struct { unsigned char field, op; double v; } step[3]; } CuLevel;\ntypedef struct { const char *key, *name, *brief, *text; int body, price, cost[3]; unsigned ring, look[4]; CuT T; struct { const char *name; CuLevel lv[3]; } path[2]; } CuKind;\n`;
  h += `extern const CuKind cu_kinds[CU_KINDS];\nextern const float cu_muzzle[9][3];\nextern const unsigned cu_skin[4], cu_pal[CU_PAL], cu_lists[CUL_N][2];      // cu_pal's first five are for the clothes, the ring and the skin\n`;
  fs.writeFileSync(hfile, h);
  console.log(R.names.length, 'lists,', at >> 10, 'KB,', R.pal.length, 'colours');
  console.log(R.names.map((n, i) => n + ' ' + (R.lists[i].Q.length / 4 * 2 + R.lists[i].T.length / 3)).join(', '));
})();
