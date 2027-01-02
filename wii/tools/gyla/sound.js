// the sounds were made on a computer (sounds.json), by the page's own recipes
const Sound = (() => { const last = {}; const say = n => { if (save.volume > 0) N.sfx(n, Math.min(255, 255 * Math.pow(save.volume, 0.6))); };
  return { init() {}, tone() {}, hiss(v, d) { say(d < 1.2 ? 'puffin' : 'puffout'); }, get ctx() { return null; }, setVolume() {}, play(n) { const now = performance.now(); if (last[n] && now - last[n] < 30) return; last[n] = now; say(n); } }; })();
const Music = { start() { N.music(save.music && save.volume > 0); }, stop() { N.music(false); } };
