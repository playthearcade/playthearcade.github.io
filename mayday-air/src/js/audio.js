// Sound, all synthesised with Web Audio.
export function createAudio() {
  let ctx = null, master = null, muted = false;
  try { muted = localStorage.getItem('mayday-mute') === '1'; } catch (_) {}
  const loops = {};

  function noiseBuf(sec = 2) {
    const b = ctx.createBuffer(1, ctx.sampleRate * sec, ctx.sampleRate), d = b.getChannelData(0);
    let last = 0;
    for (let i = 0; i < d.length; i++) { const w = Math.random() * 2 - 1; last = (last + 0.02 * w) / 1.02; d[i] = last * 3.5; }
    return b;
  }
  function whiteBuf(sec = 2) {
    const b = ctx.createBuffer(1, ctx.sampleRate * sec, ctx.sampleRate), d = b.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    return b;
  }
  function loop(name, buf, type, freq, q = 1) {
    const src = ctx.createBufferSource(); src.buffer = buf; src.loop = true;
    const f = ctx.createBiquadFilter(); f.type = type; f.frequency.value = freq; f.Q.value = q;
    const g = ctx.createGain(); g.gain.value = 0;
    src.connect(f); f.connect(g); g.connect(master); src.start();
    loops[name] = { g, f };
  }
  function start() {
    if (ctx) { if (ctx.state === 'suspended') ctx.resume(); return; }
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return;
    ctx = new AC();
    master = ctx.createGain(); master.gain.value = muted ? 0 : 0.6; master.connect(ctx.destination);
    const brown = noiseBuf(3), white = whiteBuf(2);
    loop('engine', brown, 'lowpass', 220, 0.7);
    loop('wind', white, 'bandpass', 700, 0.4);
    loop('fire', white, 'bandpass', 1800, 0.8);
    loop('spray', white, 'highpass', 2500, 0.5);
    loop('rumble', brown, 'lowpass', 90, 1);
  }
  const set = (n, v, k = 0.15) => { const l = loops[n]; if (l) l.g.gain.setTargetAtTime(v, ctx.currentTime, k); };
  function tone(freq, dur, { type = 'sine', vol = 0.3, slide = 0, delay = 0, vib = 0 } = {}) {
    if (!ctx || muted) return;
    const t = ctx.currentTime + delay, o = ctx.createOscillator(), g = ctx.createGain();
    o.type = type; o.frequency.setValueAtTime(freq, t);
    if (slide) o.frequency.exponentialRampToValueAtTime(Math.max(30, freq + slide), t + dur);
    if (vib) { const l = ctx.createOscillator(), lg = ctx.createGain(); l.frequency.value = 22; lg.gain.value = vib; l.connect(lg); lg.connect(o.frequency); l.start(t); l.stop(t + dur); }
    g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(vol, t + 0.01); g.gain.exponentialRampToValueAtTime(0.001, t + dur);
    o.connect(g); g.connect(master); o.start(t); o.stop(t + dur + 0.05);
  }
  function thump(vol = 0.5) {
    if (!ctx || muted) return;
    const s = ctx.createBufferSource(); s.buffer = noiseBuf(0.4);
    const f = ctx.createBiquadFilter(); f.type = 'lowpass'; f.frequency.value = 300;
    const g = ctx.createGain(); g.gain.setValueAtTime(vol, ctx.currentTime); g.gain.exponentialRampToValueAtTime(0.001, ctx.currentTime + 0.4);
    s.connect(f); f.connect(g); g.connect(master); s.start();
  }
  const sfx = {
    click: () => tone(900, 0.05, { type: 'square', vol: 0.08 }),
    pick: () => tone(520, 0.08, { type: 'triangle', vol: 0.15, slide: 200 }),
    drop: () => thump(0.25),
    throw: () => tone(300, 0.15, { type: 'triangle', vol: 0.12, slide: -150 }),
    jump: () => tone(200, 0.08, { type: 'sine', vol: 0.05 }),
    ok: () => { tone(660, 0.12, { vol: 0.15 }); tone(990, 0.2, { vol: 0.13, delay: 0.1 }); },
    good: () => { tone(523, 0.12, { vol: 0.12 }); tone(784, 0.25, { vol: 0.12, delay: 0.1 }); },
    alarm: () => { tone(880, 0.14, { type: 'square', vol: 0.09 }); tone(660, 0.14, { type: 'square', vol: 0.09, delay: 0.16 }); },
    ding: () => { tone(1320, 0.9, { vol: 0.18 }); tone(1046, 1.1, { vol: 0.16, delay: 0.35 }); },
    bleat: () => tone(520, 0.45, { type: 'sawtooth', vol: 0.08, vib: 60, slide: -120 }),
    boom: () => { thump(0.9); tone(60, 1.2, { type: 'sawtooth', vol: 0.2, slide: -30 }); },
    win: () => [523, 659, 784, 1046].forEach((f, i) => tone(f, 0.3, { vol: 0.14, delay: i * 0.12 })),
  };
  return {
    start,
    sfx: (n) => sfx[n] && sfx[n](),
    ambience(a) {
      if (!ctx) return;
      set('engine', a.flying ? 0.55 : 0); set('rumble', a.flying ? 0.25 + a.turb * 0.7 : 0);
      set('wind', a.door ? 0.9 : 0.04 * (a.flying ? 1 : 0)); loops.wind && (loops.wind.f.frequency.value = a.door ? 500 : 900);
      set('fire', Math.min(0.5, a.fire * 0.35)); set('spray', a.spray ? 0.25 : 0, 0.04);
    },
    get muted() { return muted; },
    toggle() {
      muted = !muted; try { localStorage.setItem('mayday-mute', muted ? '1' : '0'); } catch (_) {}
      if (master) master.gain.value = muted ? 0 : 0.6; return muted;
    },
  };
}
