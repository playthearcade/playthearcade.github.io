#!/usr/bin/env node
// Takes Russian Roulette's 3D models, its room (with the lamp's light already on it) and its pictures out of the website's page:
//   node tools/rrart.cjs <the website's russian-roulette/index.html> assets/packs/rr source/rrdata.c source/rrdata.h
'use strict';
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
const [, , page, out, cfile, hfile] = process.argv;
const html = fs.readFileSync(page, 'utf8').replace(/<script src=[^>]*><\/script>/g, '');
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] }), p = await b.newPage({ viewport: { width: 854, height: 480 } });
  p.on('pageerror', e => console.log('page error', e.message)); p.on('console', m => console.log(m.text()));
  fs.mkdirSync(out, { recursive: true });
  await p.addInitScript(() => { let z = 4242; Math.random = () => { z = (z * 16807) % 2147483647; return z / 2147483647; }; window.requestAnimationFrame = () => 0; });
  await p.route('http://game/', r => r.fulfill({ contentType: 'text/html', body: html }));
  await p.goto('http://game/'); await p.waitForTimeout(1500);
  const R = await p.evaluate(() => {
    const lists = [], models = [], pics = {};
    const keys = new Map(Object.entries(MAT).map(([k, m]) => [m, k]));
    const key = (m, over) => (over && over.get(m)) || keys.get(m) || (() => { throw Error('an unknown material ' + m.color.getHexString()); })();
    const shrink = (f) => {                       // fewer corners for what's small on the screen
      const C = THREE.CylinderGeometry, S = THREE.SphereGeometry, r = roundBox;
      THREE.CylinderGeometry = function (a, b2, h, n, hs, open, ...x) { return new C(a, b2, h, Math.min(n || 8, 7), 1, h === 1 || !!open, ...x); };
      THREE.SphereGeometry = function (a, w, h, ...x) { return new S(a, Math.min(w || 8, 7), Math.min(h || 6, 5), ...x); };
      roundBox = (w, h, d, q) => r(w, h, d, q, 1);
      try { return f(); } finally { THREE.CylinderGeometry = C; THREE.SphereGeometry = S; roundBox = r; }
    };
    const V = (...a) => new THREE.Vector3(...a);
    const gather = (root, skip, f) => { root.updateMatrixWorld(true); const inv = new THREE.Matrix4().copy(root.matrixWorld).invert();
      const walk = o => { if (skip.includes(o)) return; if (o.isMesh) f(o, new THREE.Matrix4().multiplyMatrices(inv, o.matrixWorld)); for (const k of o.children) walk(k); }; walk(root); };
    // a mesh tree: lists of triangles with their directions, one for each material
    const put = (name, root, { skip = [], over, pick } = {}) => {
      const by = new Map();
      gather(root, skip, (o, m) => {
        if (pick && !pick(o)) return;
        const g = o.geometry, P = g.attributes.position, N = g.attributes.normal, nm = new THREE.Matrix3().getNormalMatrix(m), mats = Array.isArray(o.material) ? o.material : [o.material];
        const ix = g.index ? [...g.index.array] : [...Array(P.count).keys()], at = i => V().fromBufferAttribute(P, i).applyMatrix4(m), nr = i => V().fromBufferAttribute(N, i).applyMatrix3(nm).normalize();
        const flip = m.determinant() < 0;
        for (let i = 0; i < ix.length; i += 3) {
          const gi = g.groups.find(q => i >= q.start && i < q.start + q.count), mat = mats[mats.length > 1 && gi ? gi.materialIndex : 0], k = key(mat, over);
          const t = [ix[i], ix[i + 1], ix[i + 2]]; if (flip) t.reverse();
          const a = t.map(at), cr = V().subVectors(a[1], a[0]).cross(V().subVectors(a[2], a[0])); if (cr.length() < 1e-12) continue;
          const n = mat.flatShading ? Array(3).fill(cr.normalize()) : t.map(nr);
          if (!by.has(k)) by.set(k, []); a.forEach((q, j) => by.get(k).push([q.x, q.y, q.z, n[j].x, n[j].y, n[j].z]));
        }
      });
      models.push({ name, parts: [...by].map(([k, v]) => { lists.push({ v, lit: true }); return [k, lists.length - 1]; }) });
    };
    const only = (name, o, over, keep) => { const g = new THREE.Group(); const c = o.clone(); if (!keep) { c.position.set(0, 0, 0); c.rotation.set(0, 0, 0); c.scale.set(1, 1, 1); } c.visible = true; g.add(c); put(name, g, { over }); };

    // ---------- the revolver, the shotgun and what goes with them ----------
    const G = makeRevolver(), [cyl, hammer, trig] = [G.cyl, G.hammer, G.trig];
    put('gun', G.g, { skip: [cyl, hammer, trig] }); put('gun_cyl', cyl); put('gun_hammer', hammer); put('gun_trig', trig);
    const S = makeShotgun(), wood = []; S.g.traverse(o => { if (o.isMesh && !keys.has(o.material)) wood.push(o.material); });
    const sgM = new Map(wood.map(m => [m, m.map ? 'sgWood' : 'rubber']));
    S.anchorR.remove(S.trig); S.trig.position.set(0, 0, 0); S.g.remove(S.barrel); put('sg', S.g, { over: sgM }); S.barrel.position.set(0, 0, 0); put('sg_barrel', S.barrel, { over: sgM }); put('sg_trig', S.trig);
    for (const k of BS_KINDS) { const g = itemMesh(k), o = new Map(); g.traverse(m => { if (m.isMesh && !keys.has(m.material)) o.set(m.material, k + 'Red'); }); put('it_' + k, g, { over: o }); }
    put('shell', shellMesh(true), { over: new Map([[SHELL_MAT[true], 'live']]) });
    { const c = makeCig(), m = new Map(); m.set(c.children[1].material, 'filter'); m.set(c.userData.ember.material, 'glow'); put('cig', c, { over: m, skip: [c.userData.ember] }); put('ember', (() => { const g = new THREE.Group(); g.add(c.userData.ember); return g; })(), { over: m }); }
    { const g = new THREE.Group(); g.add(new THREE.Mesh(coin.mesh.geometry, coinMat)); put('coin', g, { over: new Map([[coinMat, 'coin']]) }); }

    // ---------- hands: each in the frame of what it holds ----------
    // (the index finger is left out: it moves, so the Wii puts it together from its three bones and four joints)
    const hands = (tail, sk, nails, scale) => {
      const o = new Map([[sk, 'skin']]), before = new Set();
      const h = buildHand(sk, { nails, scale }); const kids = h.g.children.filter(c => c.isMesh);
      const idx = kids.slice(-8, -1);                     // ... three bones, four joints, then the wrist
      put('hand' + tail, h.g, { over: o, skip: idx });
      for (let i = 0; i < 7; i++) only((i < 3 ? 'bone' : 'joint') + (i < 3 ? i : i - 3) + tail, idx[i], o);
      put('pump' + tail, buildBarHand(sk, 0.022, { nails, scale }).g, { over: o }); put('bar' + tail, buildBarHand(sk, 0.0135, { nails, scale }).g, { over: o });
      return h;
    };
    const mine = hands('', skinYou, true, 1);
    const W = h => [h.g.userData.wrist, h.g.userData.wrist0].map(v => [v.x, v.y, v.z]);
    const wrist = [W(mine), W(buildBarHand(skinYou, 0.022, {})), W(buildBarHand(skinYou, 0.0135, {})), W(buildHand(skinYou, { scale: 1.08 })), W(buildBarHand(skinYou, 0.022, { scale: 1.08 })), W(buildBarHand(skinYou, 0.0135, { scale: 1.08 }))];
    const flatSm = std({ color: 0xffffff }); shrink(() => hands('_n', flatSm, false, 1.08));
    { const m = new Map([[skinYou, 'skin']]); only('my_arm', fp.arm, m); only('my_cuff', fp.cuff, m); only('my_sleeve', fp.sleeve, m); }

    // ---------- the stranger ----------
    const look = (style, facial) => ({ name: 'X', skin: 0xffffff, shirt: 0xffffff, hair: 0xffffff, style, facial });
    const one = f => { const r = Math.random; const n = f(); Math.random = r; return n; };
    const N = one(() => makeNPC(look('bald', 'none'))), T = N.torso.children, H = N.head.children;
    const M = n => { const m = new Map([[n.skin, 'skin'], [n.shirt, 'shirt'], [n.brows[0].material, 'hair'], [n.mouth.material, 'mouth']]); n.eyes[0].children.forEach((c, i) => m.set(c.material, i ? 'iris' : 'white')); n.torso.children.forEach(c => { if (c.isMesh && !m.has(c.material) && !keys.has(c.material)) m.set(c.material, 'dark'); }); return m; };
    const nm = M(N), grp = (name, arr, m) => { const g = new THREE.Group(); for (const o of arr) g.add(o.clone()); put(name, g, { over: m }); };
    const stain = new Set(N.stains);
    grp('torso', T.filter(o => o.isMesh && o !== N.neck && !stain.has(o)), nm); only('neck', N.neck, nm);
    const iMouth = H.indexOf(N.mouth), iSweat = H.indexOf(N.sweat[0]);
    grp('head', H.slice(0, iMouth).filter(o => o.isMesh && !N.brows.includes(o)), nm);
    only('eye', N.eyes[0].children[0], nm); only('pupil', N.pupils[0], nm); only('brow', N.brows[0], nm); only('mouth', N.mouth, nm);
    for (const s of STYLES) { const n = makeNPC(look(s, 'none')), h = n.head.children, a = h.slice(h.indexOf(n.mouth) + 1, h.indexOf(n.sweat[0])), m = M(n); for (const o of a) if (!m.has(o.material)) m.set(o.material, 'hat'); grp('hair_' + s, a, m); scene.remove(n.root); }
    for (const f of ['stubble', 'beard', 'moustache']) { const n = makeNPC(look('bald', f)), h = n.head.children, a = [h[h.indexOf(n.sweat[0]) - 1]], m = M(n); if (!m.has(a[0].material)) m.set(a[0].material, 'stubble'); grp(f, a, m); scene.remove(n.root); }
    { const g = new THREE.Group(), w = std({ color: 0xffffff, flatShading: true, side: THREE.DoubleSide }); const m = new THREE.Mesh(new THREE.LatheGeometry([[0.155, 0.06], [0.168, 0.08], [0.161, 0.2], [0.178, 0.33], [0.196, 0.42], [0.17, 0.47]].map(q => new THREE.Vector2(...q)), 12), w); m.scale.set(1.01, 1, 0.64); g.add(m); put('waist', g, { over: new Map([[w, 'waist']]) }); }
    only('arm_up', N.R.up, nm); only('arm_fo', N.R.fo, nm); only('arm_sh', N.R.sh, nm); only('arm_el', N.R.el, nm);
    { const g = new THREE.Group(); g.add(new THREE.Mesh(new THREE.SphereGeometry(1, 8, 6), MAT.gore)); put('ball', g); const q = new THREE.Group(); q.add(new THREE.Mesh(new THREE.BoxGeometry(1, 1, 1), MAT.gore)); put('cube', q); }
    scene.remove(N.root);
    { const g = new THREE.Group(); makeChair(g, 0); put('chair', g); }

    // ---------- the room, as the lamp lights it ----------
    dropNPC(npc); npc = null; tgun.g.visible = false; sg.g.visible = false; coin.g.visible = false;
    for (const o of [...smokeP, dust.p, glowS, tableBlood.m, gore.mist, gore.wall, gore.pool, fp.rig, fps.rig]) o.visible = false;
    for (const s of spray) s.m.visible = false; camera.visible = false; scene.fog = null; lamp.rotation.set(0, 0, 0); spot.intensity = 3.4; fill.intensity = 0.2; hemi.intensity = 0.07;
    const lin = new THREE.Vector3(), enc = c => c <= 0.0031308 ? 12.92 * c : 1.055 * Math.pow(c, 1 / 2.4) - 0.055;
    const aces = c => { const a = [0.59719 * c[0] + 0.35458 * c[1] + 0.04823 * c[2], 0.076 * c[0] + 0.90834 * c[1] + 0.01566 * c[2], 0.0284 * c[0] + 0.13383 * c[1] + 0.83777 * c[2]].map(v => (v * (v + 0.0245786) - 0.000090537) / (v * (0.983729 * v + 0.432951) + 0.238081));
      return [1.60475 * a[0] - 0.53108 * a[1] - 0.07367 * a[2], -0.10208 * a[0] + 1.10813 * a[1] - 0.00605 * a[2], -0.00327 * a[0] - 0.07276 * a[1] + 1.07602 * a[2]].map(v => Math.max(0, Math.min(1, v))); };
    const show = c => aces(c.map(v => v / 0.6)).map(v => Math.round(255 * enc(v)));
    lamp.updateMatrixWorld(true); const bulb = V(0, -LAMP_LEN, 0).applyMatrix4(lamp.matrixWorld), fillAt = V(0, -LAMP_LEN + 0.06, 0).applyMatrix4(lamp.matrixWorld);
    const ss = (a, b2, x) => { const t = Math.max(0, Math.min(1, (x - a) / (b2 - a))); return t * t * (3 - 2 * t); }, far = d => Math.pow(Math.max(0, 1 - d / 6), 1.5);
    const ray = new THREE.Raycaster();
    const light = (P, n, block) => {
      const sp = V().subVectors(bulb, P), d = sp.length(); sp.normalize(); const fl = V().subVectors(fillAt, P), df = fl.length(); fl.normalize();
      let e = Math.max(0, n.dot(sp)) * far(d) * ss(Math.cos(spot.angle), Math.cos(spot.angle * (1 - 0.55)), sp.y) * 3.4;
      if (e > 0.001 && block) { ray.set(P.clone().addScaledVector(n, 0.004), sp); ray.near = 0.01; ray.far = d - 0.25; if (ray.intersectObjects(block, false).length) e = 0; }
      const f = Math.max(0, n.dot(fl)) * far(df) * 0.2, h = 0.5 * n.y + 0.5, sc = spot.color, fc = fill.color, a = hemi.groundColor, c = hemi.color;
      return [sc.r * e + fc.r * f + 0.07 * (a.r + (c.r - a.r) * h), sc.g * e + fc.g * f + 0.07 * (a.g + (c.g - a.g) * h), sc.b * e + fc.b * f + 0.07 * (a.b + (c.b - a.b) * h)];
    };
    const ground = new Set([MAT.wall, MAT.floor, MAT.ceil, MAT.door]);
    // everything that never moves, its light worked out at every corner
    const still = (name, roots, block, glass, skip = []) => {
      const v = [], tmp = V();
      for (const root of roots) { root.updateMatrixWorld(true); root.traverse(o => {
        if (!o.isMesh || skip.includes(o)) return; const mats = Array.isArray(o.material) ? o.material : [o.material], g = o.geometry, P = g.attributes.position, N2 = g.attributes.normal, nmx = new THREE.Matrix3().getNormalMatrix(o.matrixWorld);
        const ix = g.index ? [...g.index.array] : [...Array(P.count).keys()];
        for (let i = 0; i < ix.length; i += 3) {
          const gi = g.groups.find(q => i >= q.start && i < q.start + q.count), mat = mats[mats.length > 1 && gi ? gi.materialIndex : 0];
          if (ground.has(mat) || !!mat.transparent !== glass || (mat === MAT.table && Math.abs(V().fromBufferAttribute(N2, ix[i]).y) > 0.9)) continue; if (mat.map && mat !== MAT.table) continue;
          const tri = [0, 1, 2].map(j => ({ p: V().fromBufferAttribute(P, ix[i + j]).applyMatrix4(o.matrixWorld), n: V().fromBufferAttribute(N2, ix[i + j]).applyMatrix3(nmx).normalize() }));
          const split = t => { let m = 0, k = 0; for (let j = 0; j < 3; j++) { const d = t[j].p.distanceTo(t[(j + 1) % 3].p); if (d > m) { m = d; k = j; } } if (m < 0.5) return [t];
            const a = t[k], c = t[(k + 1) % 3], e = t[(k + 2) % 3], mid = { p: a.p.clone().lerp(c.p, 0.5), n: a.n.clone().add(c.n).normalize() }; return [...split([a, mid, e]), ...split([mid, c, e])]; };
          const met = mat.metalness || 0, al = mat === MAT.table ? [0.085, 0.04, 0.018] : [mat.color.r, mat.color.g, mat.color.b];
          for (const t of split(tri)) for (const c of t) { const L = mat.isMeshBasicMaterial ? [1, 1, 1] : light(c.p, c.n, mat.transparent ? null : block); const shine = met * 0.06 + (mat.transparent ? 0.05 : 0); v.push([c.p.x, c.p.y, c.p.z, ...show(al.map((q, j) => q * (L[j] * (1 - met * 0.75) + shine))), mat.transparent ? Math.round(mat.opacity * 255) : 255]); }
        } }); }
      lists.push({ v, lit: false }); models.push({ name, parts: [['vtx', lists.length - 1]] });
    };
    const blockers = roots => { const a = []; for (const r of roots) r.traverse(o => { if (o.isMesh && o.castShadow && o.visible && !o.material.transparent) a.push(o); }); return a; };
    const clockHands = [CLOCK.h, CLOCK.m, CLOCK.s].map(g => g.children[0]);
    const grab = (w, h, cam2) => { renderer.setPixelRatio(1); renderer.setSize(w, h, false); renderer.render(scene, cam2); return canvas.toDataURL(); };
    // straight at one surface, from just in front of it
    const shot = (name, at, n, up, w, h, pw, ph) => { const c = new THREE.OrthographicCamera(-w / 2, w / 2, h / 2, -h / 2, 0.0001, 0.02); c.position.copy(at).addScaledVector(n, 0.004); c.up.copy(up); c.lookAt(at); c.updateMatrixWorld(true); pics[name] = grab(pw, ph, c); };
    const hw = ROOM.w / 2, hd = ROOM.d / 2, up = V(0, 1, 0);
    const surfaces = t => {
      shot('floor' + t, V(0, 0, 0), up, V(0, 0, -1), ROOM.w, ROOM.d, 64, 64); shot('ceil' + t, V(0, ROOM.h, 0), V(0, -1, 0), V(0, 0, 1), ROOM.w, ROOM.d, 64, 64);
      shot('wall0' + t, V(0, 1.5, -hd), V(0, 0, 1), up, ROOM.w, 3, 64, 32); shot('wall1' + t, V(0, 1.5, hd), V(0, 0, -1), up, ROOM.w, 3, 64, 32); shot('wall2' + t, V(-hw, 1.5, 0), V(1, 0, 0), up, ROOM.d, 3, 64, 32); shot('wall3' + t, V(hw, 1.5, 0), V(-1, 0, 0), up, ROOM.d, 3, 64, 32);
      shot('door' + t, V(-1.25, 1.025, -hd + 0.05), V(0, 0, 1), up, 0.9, 2.05, 64, 128);
    };
    const mapOf = m => { const t = m.map; m.map = null; const c = m.color.getHex(); m.needsUpdate = true; return () => { m.map = t; m.color.setHex(c); m.needsUpdate = true; }; };
    const flat = f => { // the light alone: every surface in its picture's average colour
      const back = [MAT.wall, MAT.floor, MAT.ceil, MAT.table].map(m => { const im = m.map.image, c = document.createElement('canvas'); c.width = c.height = 1; const x = c.getContext('2d'); x.imageSmoothingQuality = 'high'; const t = document.createElement('canvas'); t.width = t.height = 64; const y = t.getContext('2d'); y.drawImage(im, 0, 0, 64, 64); const d = y.getImageData(0, 0, 64, 64).data; let s = [0, 0, 0]; for (let i = 0; i < d.length; i += 4) for (let j = 0; j < 3; j++) s[j] += Math.pow(d[i + j] / 255, 2.2); const r = mapOf(m); m.color.setRGB(...s.map(v => v / 4096)); return r; });
      f(); for (const r of back) r();
    };
    renderer.shadowMap.enabled = true; spot.castShadow = true;
    const all0 = [room, table, ...TABLE.props], bl0 = blockers([table, room]);
    flat(() => { surfaces('a'); shot('tablea', V(0, TOP, 0), up, V(0, 0, -1), 1.3, 0.84, 64, 64); });
    still('room_a', all0.filter(o => o !== table).concat([table]), bl0, false, clockHands); still('glass_a', [table, scene].map((q, i) => i ? (() => { const g = new THREE.Group(); for (const o of TABLE.props) if (o.isMesh) g.add(o.clone()); return g; })() : room), null, true);
    { const c = new THREE.Group(); for (const o of TABLE.props) c.add(o.clone()); still('props_a', [c], null, false); }
    PB.R = 0.62; setPartyTable(true);
    flat(() => { surfaces('b'); const c = new THREE.OrthographicCamera(-0.62, 0.62, 0.62, -0.62, 0.0001, 0.02); shot('tableb', V(0, TOP, 0), up, V(0, 0, -1), 1.24, 1.24, 64, 64); });
    still('room_b', [room], blockers([PB.top, room]), false, clockHands); still('glass_b', [room], null, true); still('round', [PB.top], blockers([PB.top]), false);
    setPartyTable(false);
    { lamp.updateMatrixWorld(true); const g = new THREE.Group(); for (const o of lamp.children) if (o.isMesh && o !== bulbM) g.add(o.clone()); const v = [];   // the lamp, hanging from its own point
      gather(g, [], (o, m) => { const P = o.geometry.attributes.position, N2 = o.geometry.attributes.normal, ix = o.geometry.index ? [...o.geometry.index.array] : [...Array(P.count).keys()], sh = o.material === MAT.shade, nmx = new THREE.Matrix3().getNormalMatrix(m);
        for (const inside of sh ? [0, 1] : [0]) for (let i = 0; i < ix.length; i += 3) for (const j of inside ? [2, 1, 0] : [0, 1, 2]) { const q = V().fromBufferAttribute(P, ix[i + j]).applyMatrix4(m), n = V().fromBufferAttribute(N2, ix[i + j]).applyMatrix3(nmx); const a = o.material.color, k = inside ? 1.5 + (q.y + 1.13) * -6 : 0.012 + 0.02 * Math.max(0, n.y); v.push([q.x, q.y, q.z, ...show([a.r * k, a.g * k * 0.72, a.b * k * 0.44]), 255]); } });
      lists.push({ v, lit: false }); models.push({ name: 'lamp', parts: [['vtx', lists.length - 1]] }); }
    shot('clock', CLOCK.h.parent.localToWorld(V(0, 0, 0.0352)), V(-1, 0, 0), up, 0.34, 0.34, 64, 64);

    // ---------- shiny things: a ball of each metal and glass, seen from your seat ----------
    for (const o of scene.children) if (!o.isLight && o !== lamp) o.visible = false;
    const ball = (name, mat, at, over) => { const m = new THREE.Mesh(new THREE.SphereGeometry(0.02, 64, 48), mat); m.position.copy(at); m.receiveShadow = false; scene.add(m); const c = new THREE.PerspectiveCamera(2, 1, 0.01, 30), e = V(0, 1.24, 0.8).sub(at).normalize(); c.position.copy(at).addScaledVector(e, 0.02 / Math.sin(Math.PI / 180) ); c.lookAt(at); c.updateMatrixWorld(true); const bg = scene.background; scene.background = new THREE.Color(0); pics[name] = grab(64, 64, c); scene.background = bg; scene.remove(m); };
    shadeM.visible = false; const tb = V(0, TOP + 0.03, -0.02), hd2 = V(0.12, 1.14, 0.5);
    for (const k of ['steel', 'steelDk', 'bright', 'brass']) ball('cap_' + k, MAT[k], tb); ball('cap_coin', coinMat, tb); ball('cap_glass', MAT.clearGlass, tb); const beer = []; itemMesh('beer').traverse(o => { if (o.isMesh && !keys.has(o.material)) beer.push(o.material); }); ball('cap_beer', beer[0], tb);
    ball('cap_fsteel', MAT.steel, hd2); ball('cap_fsteelDk', MAT.steelDk, hd2);
    // the surfaces' own pictures
    for (const k of ['wall', 'floor', 'ceil', 'table']) pics['map_' + k] = TEX[k].image.toDataURL();
    pics.heads = coinFace(true).image.toDataURL(); pics.tails = coinFace(false).image.toDataURL(); pics.smoke = TEX.smoke.image.toDataURL(); pics.glow = TEX.glow.image.toDataURL();
    gore.show(V(0, 1, 0)); tableBlood.show(); pics.bwall = gore.wall.material.map.image.toDataURL(); pics.bpool = gore.pool.material.map.image.toDataURL(); pics.btable = tableBlood.m.material.map.image.toDataURL();
    const col = {}; for (const [k, m] of Object.entries(MAT)) col[k] = m.color.getHex(); col.gripWood = 0x150d06; col.sgWood = 0x110a05; col.rubber = 0x141414; col.sawRed = 0x9a1f1a; col.cigsRed = 0xb01c1c; col.beerRed = 0x1f5a2a; col.live = 0xb3202a; col.blank = 0x2557c4; col.filter = 0xc98a3c;
    return { lists, models, pics, col, wrist, skinYou: skinYou.color.getHex(), styles: STYLES, names: NAMES, skins: SKINS, hairs: HAIRS, shirts: SHIRTS, lines: LINES, lampLen: LAMP_LEN };
  });
  // the lists as the Wii's chip reads them, squeezed: each corner its place in 16 bits, then a direction or a colour
  const bins = [], table = []; let at = 0;
  for (const l of R.lists) {
    let m = 1e-6; for (const v of l.v) for (let k = 0; k < 3; k++) m = Math.max(m, Math.abs(v[k]));
    const frac = Math.min(20, Math.floor(Math.log2(32767 / m))), st = l.lit ? 9 : 10, parts = [];
    for (let i = 0; i < l.v.length; i += 60000) { const c = l.v.slice(i, i + 60000), o = Buffer.alloc(3 + c.length * st); o[0] = 0x90 | (l.lit ? 1 : 2); o.writeUInt16BE(c.length, 1);
      c.forEach((v, j) => { const q = 3 + j * st; for (let k = 0; k < 3; k++) o.writeInt16BE(Math.round(v[k] * 2 ** frac), q + k * 2); for (let k = 3; k < v.length; k++) if (l.lit) o.writeInt8(Math.max(-64, Math.min(64, Math.round(v[k] * 64))), q + 3 + k); else o[q + 3 + k] = v[k]; }); parts.push(o); }
    let d = Buffer.concat(parts); d = Buffer.concat([d, Buffer.alloc((32 - d.length % 32) % 32)]); table.push([at, d.length, frac, l.v.length / 3]); bins.push(d); at += d.length;
  }
  fs.writeFileSync(path.join(out, 'models.bin'), Buffer.concat(bins));
  const save = (name, url) => fs.writeFileSync(path.join(out, name + '.png'), Buffer.from(url.split(',')[1], 'base64'));
  const draw = async (name, w, h, f, arg) => save(name, await p.evaluate(async ([w, h, f, arg, stencil]) => { const c = document.createElement('canvas'); c.width = w; c.height = h; const x = c.getContext('2d', { willReadFrequently: true }); const pic = u => new Promise(r => { const i = new Image(); i.onload = () => r(i); i.src = u; }); await (0, eval)(`(async (x, w, h, arg, pic) => { ${f} })`)(x, w, h, arg, pic); if (stencil) { const d = x.getImageData(0, 0, w, h), q = d.data; for (let i = 0; i < q.length; i += 4) { q[i + 3] = q[i]; q[i] = q[i + 1] = q[i + 2] = 255; } const o = document.createElement('canvas'); o.width = w; o.height = h; o.getContext('2d').putImageData(d, 0, 0); return o.toDataURL(); } return c.toDataURL(); }, [w, h, f, arg, name.endsWith('.i8')]));
  // light and detail go apart: the detail is how much brighter or darker than its average each spot is, half being the same
  const DETAIL = `x.drawImage(await pic(arg), 0, 0, w, h); const d = x.getImageData(0, 0, w, h), q = d.data, L = i => (.3 * q[i] + .59 * q[i + 1] + .11 * q[i + 2]); let s = 0; for (let i = 0; i < q.length; i += 4) s += Math.pow(L(i) / 255, 2.2); const av = 255 * Math.pow(s / (w * h), 1 / 2.2); for (let i = 0; i < q.length; i += 4) { const v = Math.min(255, L(i) / av * 127.5); q[i] = q[i + 1] = q[i + 2] = v; q[i + 3] = 255; } x.putImageData(d, 0, 0);`;
  await draw('m_table.i8', 1024, 512, DETAIL, R.pics.map_table); await draw('m_wall.i8', 512, 256, DETAIL, R.pics.map_wall); await draw('m_floor.i8', 512, 512, DETAIL, R.pics.map_floor); await draw('m_ceil.i8', 128, 128, DETAIL, R.pics.map_ceil);
  const PLAIN = `x.drawImage(await pic(arg), 0, 0, w, h);`;
  for (const t of ['a', 'b']) for (const k of ['floor', 'ceil', 'wall0', 'wall1', 'wall2', 'wall3', 'table', 'door']) await draw('l_' + k + t, 64, k === 'door' ? 128 : k.startsWith('wall') ? 32 : 64, PLAIN, R.pics[k + t]);
  for (const k of Object.keys(R.pics).filter(k => k.startsWith('cap_'))) await draw(k, 64, 64, PLAIN, R.pics[k]);
  await draw('clock', 64, 64, PLAIN, R.pics.clock); await draw('heads', 128, 128, PLAIN, R.pics.heads); await draw('tails', 128, 128, PLAIN, R.pics.tails);
  const ALPHA = `x.drawImage(await pic(arg), 0, 0, w, h); const d = x.getImageData(0, 0, w, h), q = d.data; for (let i = 0; i < q.length; i += 4) { q[i] = q[i + 1] = q[i + 2] = q[i + 3]; q[i + 3] = 255; } x.putImageData(d, 0, 0);`;
  await draw('smoke.i8', 32, 32, ALPHA, R.pics.smoke); await draw('glow.i8', 64, 64, ALPHA, R.pics.glow); await draw('b_wall.i8', 256, 256, ALPHA, R.pics.bwall); await draw('b_pool.i8', 128, 128, ALPHA, R.pics.bpool); await draw('b_table.i8', 256, 256, ALPHA, R.pics.btable);
  await draw('grain.i8', 128, 128, `const d = x.createImageData(w, h); for (let i = 0; i < w * h; i++) { const v = 128 + (Math.random() + Math.random() + Math.random() - 1.5) * 110; d.data[i * 4] = d.data[i * 4 + 1] = d.data[i * 4 + 2] = v; d.data[i * 4 + 3] = 255; } x.putImageData(d, 0, 0);`);
  await draw('icons', 192, 64, `x.textAlign = 'center'; x.textBaseline = 'middle'; x.font = '26px "Noto Color Emoji"'; ['🔍', '⛓️', '🪚', '🍺', '🚬', '⚡', '☠️', '💥', '👥', '🎯', '🔑', '💀'].forEach((e, i) => x.fillText(e, i % 6 * 32 + 16, (i / 6 | 0) * 32 + 18));`);
  // splashes for the screen, as masks
  await draw('spat.i8', 128, 128, `x.fillStyle = '#000'; x.fillRect(0, 0, w, h); x.fillStyle = '#fff'; const R = (a, b) => a + Math.random() * (b - a), B = (X, Y, r) => { x.beginPath(); for (let i = 0; i <= 30; i++) { const a = i / 30 * Math.PI * 2, q = r * R(.8, 1.15); x.lineTo(X + Math.cos(a) * q, Y + Math.sin(a) * q); } x.fill(); }; B(64, 64, 30); for (let i = 0; i < 12; i++) { const a = R(0, 7), d = 30 * R(.7, 1.05); B(64 + Math.cos(a) * d, 64 + Math.sin(a) * d, 30 * R(.12, .3)); } for (let i = 0; i < 70; i++) { const a = R(0, 7), d = 30 * (1 + Math.random() ** 2 * 1); B(64 + Math.cos(a) * d, 64 + Math.sin(a) * d, Math.max(.7, 30 * R(.006, .05))); }`);
  await b.close();

  // ---------- the tables ----------
  const rgb = h => '0x' + (h & 0xffffff).toString(16).padStart(6, '0'), s = JSON.stringify, MATS = [];
  for (const m of R.models) for (const [k] of m.parts) if (!MATS.includes(k)) MATS.push(k);
  for (const k of ['blank', 'nail', 'skin2', 'cap_x']) if (!MATS.includes(k) && k !== 'cap_x') MATS.push(k);
  let c = `// Made by tools/rrart.cjs from the website's page: don't edit.\n#include "rrdata.h"\n`;
  c += `const RrList rr_lists[] = {${table.map(t => `{${t[0]}, ${t[1]}, ${t[2]}}`).join(', ')}};\n`;
  const parts = []; c += `const RrModel rr_models[RM_N] = {${R.models.map(m => { const a = parts.length; for (const [k, l] of m.parts) parts.push(`{RC_${k.toUpperCase()}, ${l}}`); return `{${a}, ${m.parts.length}}`; }).join(', ')}};\n`;
  c += `const RrPart rr_parts[] = {${parts.join(', ')}};\n`;
  c += `const unsigned rr_col[RC_N] = {${MATS.map(k => rgb(k === 'skin' ? R.skinYou : R.col[k] ?? 0xffffff)).join(', ')}};\n`;
  c += `const float rr_wrist[6][2][3] = {${R.wrist.map(w => `{${w.map(v => `{${v.map(q => q.toFixed(5) + 'f').join(', ')}}`).join(', ')}}`).join(', ')}};\n`;
  const arr = (n, t, a) => { c += `const ${t} ${n}[] = {${a.join(', ')}};\n`; };
  arr('rr_names', 'char *const', R.names.map(s)); arr('rr_skins', 'unsigned', R.skins.map(rgb)); arr('rr_hairs', 'unsigned', R.hairs.map(rgb)); arr('rr_shirts', 'unsigned', R.shirts.map(rgb));
  for (const [k, a] of Object.entries(R.lines)) arr('rr_' + k.toLowerCase(), 'char *const', [...a.map(s), 'NULL']);
  fs.writeFileSync(cfile, c);
  let h = `// Made by tools/rrart.cjs from the website's page: don't edit.\n#pragma once\n#include <stddef.h>\n`;
  h += `enum { ${R.models.map(m => 'RM_' + m.name.toUpperCase()).join(', ')}, RM_N };\nenum { ${MATS.map(k => 'RC_' + k.toUpperCase()).join(', ')}, RC_N };      // what things are made of\n`;
  h += `typedef struct { unsigned at, len; int frac; } RrList;\ntypedef struct { unsigned short first, n; } RrModel;\ntypedef struct { unsigned short mat, list; } RrPart;\n`;
  h += `extern const RrList rr_lists[];\nextern const RrModel rr_models[RM_N];\nextern const RrPart rr_parts[];\nextern const unsigned rr_col[RC_N];\nextern const float rr_wrist[6][2][3];      // yours: grip, pump, barrel; then the strangers'. Each the wrist's end, then its start\n`;
  h += `#define RR_NAMES ${R.names.length}\n#define RR_SKINS ${R.skins.length}\n#define RR_HAIRS ${R.hairs.length}\n#define RR_SHIRTS ${R.shirts.length}\nextern const char *const rr_names[];\nextern const unsigned rr_skins[], rr_hairs[], rr_shirts[];\nextern const char *const ${Object.keys(R.lines).map(k => 'rr_' + k.toLowerCase() + '[]').join(', *const ')};\n`;
  fs.writeFileSync(hfile, h);
  console.log(R.lists.length, 'lists,', at >> 10, 'KB,', MATS.join(' ')); console.log(R.models.map(m => m.name + ' ' + m.parts.reduce((a, [, l]) => a + R.lists[l].v.length / 3, 0)).join(', '));
})();
