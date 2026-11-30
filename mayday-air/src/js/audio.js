// Web Audio API: synthesised engine hum, wind, alarms and feedback sounds.
// All sounds are generated from oscillators and noise — no audio files.

export function createAudio() {
  let ctx = null, masterGain = null;
  let engineNode = null, engineGain = null;
  let windNode = null, windGain = null;
  let alarmNode = null, alarmGain = null;
  let _muted = false;

  function getCtx() {
    if (!ctx) {
      ctx = new (window.AudioContext || window.webkitAudioContext)();
      masterGain = ctx.createGain(); masterGain.gain.value = 0.5;
      masterGain.connect(ctx.destination);
      _buildEngine();
      _buildWind();
      _buildAlarm();
    }
    if (ctx.state === 'suspended') ctx.resume().catch(() => {});
    return ctx;
  }

  function _noise(dur = 1) {
    const sr = ctx.sampleRate, len = Math.round(sr * dur), buf = ctx.createBuffer(1, len, sr), data = buf.getChannelData(0);
    for (let i = 0; i < len; i++) data[i] = Math.random() * 2 - 1;
    const src = ctx.createBufferSource(); src.buffer = buf; src.loop = true; return src;
  }

  function _buildEngine() {
    const osc = ctx.createOscillator(); osc.type = 'sawtooth'; osc.frequency.value = 55;
    const osc2 = ctx.createOscillator(); osc2.type = 'sawtooth'; osc2.frequency.value = 110;
    const gain1 = ctx.createGain(); gain1.gain.value = 0.06;
    const gain2 = ctx.createGain(); gain2.gain.value = 0.04;
    const filter = ctx.createBiquadFilter(); filter.type = 'lowpass'; filter.frequency.value = 300;
    engineGain = ctx.createGain(); engineGain.gain.value = 0;
    osc.connect(gain1); gain1.connect(filter);
    osc2.connect(gain2); gain2.connect(filter);
    filter.connect(engineGain); engineGain.connect(masterGain);
    osc.start(); osc2.start(); engineNode = { osc, osc2, filter };
  }

  function _buildWind() {
    const noise = _noise(2);
    const filter = ctx.createBiquadFilter(); filter.type = 'bandpass'; filter.frequency.value = 600; filter.Q.value = 0.8;
    const filter2 = ctx.createBiquadFilter(); filter2.type = 'bandpass'; filter2.frequency.value = 1200; filter2.Q.value = 0.6;
    windGain = ctx.createGain(); windGain.gain.value = 0;
    noise.connect(filter); filter.connect(windGain);
    noise.connect(filter2); filter2.connect(windGain);
    windGain.connect(masterGain); noise.start(); windNode = { noise };
  }

  function _buildAlarm() {
    const osc = ctx.createOscillator(); osc.type = 'square'; osc.frequency.value = 880;
    alarmGain = ctx.createGain(); alarmGain.gain.value = 0;
    osc.connect(alarmGain); alarmGain.connect(masterGain); osc.start(); alarmNode = { osc };
  }

  function oneshot(freq, type, vol, dur, detune = 0) {
    if (!ctx || _muted) return;
    const o = ctx.createOscillator(); const g = ctx.createGain();
    o.type = type; o.frequency.value = freq; if (detune) o.detune.value = detune;
    g.gain.setValueAtTime(vol, ctx.currentTime);
    g.gain.exponentialRampToValueAtTime(0.001, ctx.currentTime + dur);
    o.connect(g); g.connect(masterGain); o.start(); o.stop(ctx.currentTime + dur);
  }

  function noiseBurst(freq, vol, dur) {
    if (!ctx || _muted) return;
    const n = _noise(dur + 0.1);
    const f = ctx.createBiquadFilter(); f.type = 'bandpass'; f.frequency.value = freq; f.Q.value = 0.5;
    const g = ctx.createGain(); g.gain.setValueAtTime(vol, ctx.currentTime);
    g.gain.exponentialRampToValueAtTime(0.001, ctx.currentTime + dur);
    n.connect(f); f.connect(g); g.connect(masterGain); n.start(); n.stop(ctx.currentTime + dur);
  }

  const sfxMap = {
    click: () => oneshot(600, 'square', 0.15, 0.08),
    pick: () => oneshot(400, 'triangle', 0.2, 0.12),
    drop: () => oneshot(200, 'triangle', 0.15, 0.1),
    throw: () => { oneshot(300, 'triangle', 0.2, 0.08); oneshot(200, 'triangle', 0.1, 0.15, -200); },
    jump: () => oneshot(220, 'sine', 0.12, 0.15),
    ok: () => { oneshot(660, 'sine', 0.15, 0.1); oneshot(880, 'sine', 0.15, 0.1); },
    bad: () => { oneshot(220, 'sawtooth', 0.2, 0.3); oneshot(180, 'sawtooth', 0.15, 0.4); },
    ding: () => { oneshot(1047, 'sine', 0.3, 0.6); oneshot(1319, 'sine', 0.25, 0.5); },
    win: () => {
      for (let i = 0; i < 6; i++) setTimeout(() => oneshot([523, 659, 784, 1047, 1175, 1319][i], 'sine', 0.3, 0.3), i * 120);
    },
    spray: () => noiseBurst(1800, 0.08, 0.5),
    fix: () => oneshot(880, 'triangle', 0.2, 0.2),
    goat: () => { oneshot(220, 'sawtooth', 0.2, 0.3); oneshot(280, 'sawtooth', 0.15, 0.4); },
    alarm: () => { oneshot(880, 'square', 0.25, 0.08); setTimeout(() => oneshot(1100, 'square', 0.2, 0.08), 120); },
    landing: () => noiseBurst(200, 0.4, 0.3),
  };

  function sfx(name) { if (!ctx || _muted) { getCtx(); return; } sfxMap[name]?.(); }

  function setEngine(rpm, door) {
    if (!engineGain) return;
    engineGain.gain.setTargetAtTime(_muted ? 0 : 0.6 + rpm * 0.4, ctx.currentTime, 0.3);
    if (engineNode) { engineNode.osc.frequency.setTargetAtTime(50 + rpm * 30, ctx.currentTime, 0.5); }
    windGain.gain.setTargetAtTime(_muted ? 0 : door * 0.35, ctx.currentTime, 0.1);
  }

  function setAlarm(on) {
    if (!alarmGain) return;
    alarmGain.gain.setTargetAtTime((!_muted && on) ? 0.12 : 0, ctx.currentTime, 0.05);
  }

  function start() {
    getCtx();
    if (!_muted) {
      engineGain?.gain.setTargetAtTime(0.5, ctx.currentTime, 1.5);
    }
  }

  function toggle() {
    _muted = !_muted;
    if (ctx) {
      masterGain.gain.setTargetAtTime(_muted ? 0 : 0.5, ctx.currentTime, 0.1);
    }
  }

  return { sfx, setEngine, setAlarm, start, toggle, get muted() { return _muted; } };
}
