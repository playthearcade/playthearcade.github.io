// Procedural canvas textures. All returned objects are THREE.CanvasTexture.
// Called once at startup; textures are reused across all materials.
import * as THREE from 'three';

function tex(w, h, draw, { repeat = false, nearestFilter = false } = {}) {
  const c = document.createElement('canvas'); c.width = w; c.height = h;
  const ctx = c.getContext('2d');
  draw(ctx, w, h);
  const t = new THREE.CanvasTexture(c);
  if (repeat) { t.wrapS = t.wrapT = THREE.RepeatWrapping; }
  if (nearestFilter) { t.magFilter = t.minFilter = THREE.NearestFilter; }
  return t;
}

export function carpet() {
  return tex(256, 256, (ctx, w, h) => {
    ctx.fillStyle = '#3a2d5a';
    ctx.fillRect(0, 0, w, h);
    for (let i = 0; i < 4000; i++) {
      const x = Math.random() * w, y = Math.random() * h;
      const br = Math.random();
      ctx.fillStyle = `rgba(${80 + br * 60},${50 + br * 40},${120 + br * 60},0.4)`;
      ctx.fillRect(x, y, 1, 1);
    }
    // Subtle pattern lines.
    ctx.strokeStyle = 'rgba(255,255,255,0.04)';
    ctx.lineWidth = 1;
    for (let x = 0; x < w; x += 32) { ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, h); ctx.stroke(); }
    for (let y = 0; y < h; y += 32) { ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke(); }
  }, { repeat: true });
}

export function vinyl() {
  return tex(256, 256, (ctx, w, h) => {
    ctx.fillStyle = '#c8c0a8';
    ctx.fillRect(0, 0, w, h);
    for (let i = 0; i < 2000; i++) {
      const x = Math.random() * w, y = Math.random() * h;
      ctx.fillStyle = `rgba(0,0,0,${Math.random() * 0.08})`;
      ctx.fillRect(x, y, 1 + Math.random(), 1 + Math.random());
    }
  }, { repeat: true });
}

export function metalFloor() {
  return tex(256, 256, (ctx, w, h) => {
    ctx.fillStyle = '#5a6068';
    ctx.fillRect(0, 0, w, h);
    // Diamond plate pattern.
    for (let yi = 0; yi < h; yi += 16) {
      for (let xi = 0; xi < w; xi += 16) {
        const ox = (yi / 16 % 2) * 8;
        ctx.fillStyle = 'rgba(255,255,255,0.07)';
        ctx.beginPath();
        ctx.moveTo(xi + ox + 4, yi);
        ctx.lineTo(xi + ox + 8, yi + 4);
        ctx.lineTo(xi + ox + 4, yi + 8);
        ctx.lineTo(xi + ox, yi + 4);
        ctx.closePath();
        ctx.fill();
      }
    }
  }, { repeat: true });
}

export function hazard() {
  return tex(64, 64, (ctx, w, h) => {
    ctx.fillStyle = '#f2c230';
    ctx.fillRect(0, 0, w, h);
    ctx.fillStyle = '#1a1a1a';
    for (let i = -2; i < 4; i++) {
      ctx.beginPath();
      ctx.moveTo(i * 24, 0); ctx.lineTo(i * 24 + 12, 0); ctx.lineTo(i * 24 + 24, h); ctx.lineTo(i * 24 + 12, h);
      ctx.closePath(); ctx.fill();
    }
  }, { repeat: true });
}

export function label(text, { w = 512, h = 64, bg = '#1c2028', fg = '#ffffff', font = 'bold 36px Arial', border = '' } = {}) {
  return tex(w, h, (ctx, cw, ch) => {
    if (bg) { ctx.fillStyle = bg; ctx.fillRect(0, 0, cw, ch); }
    if (border) { ctx.strokeStyle = border; ctx.lineWidth = 3; ctx.strokeRect(1.5, 1.5, cw - 3, ch - 3); }
    ctx.fillStyle = fg; ctx.font = font; ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
    ctx.fillText(text, cw / 2, ch / 2);
  });
}

export function cockpitScreen(text = 'ALT 32,000ft') {
  return tex(256, 128, (ctx, w, h) => {
    ctx.fillStyle = '#091420'; ctx.fillRect(0, 0, w, h);
    ctx.strokeStyle = '#1a4a2a'; ctx.lineWidth = 1;
    for (let x = 0; x < w; x += 20) { ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, h); ctx.stroke(); }
    for (let y = 0; y < h; y += 20) { ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke(); }
    ctx.fillStyle = '#3cff8a'; ctx.font = 'bold 20px monospace'; ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
    ctx.fillText(text, w / 2, h / 2);
  });
}

export function gaugeTexture() {
  return tex(128, 128, (ctx, w, h) => {
    const cx = w / 2, cy = h / 2, r = 54;
    ctx.fillStyle = '#0a0f14'; ctx.fillRect(0, 0, w, h);
    // Ring.
    ctx.strokeStyle = '#3a4a5a'; ctx.lineWidth = 4;
    ctx.beginPath(); ctx.arc(cx, cy, r, 0, Math.PI * 2); ctx.stroke();
    // Green zone (top).
    ctx.strokeStyle = '#2cba60'; ctx.lineWidth = 8;
    ctx.beginPath(); ctx.arc(cx, cy, r - 2, -Math.PI * 0.75, -Math.PI * 0.25); ctx.stroke();
    // Tick marks.
    for (let i = 0; i <= 12; i++) {
      const a = -Math.PI * 0.75 + i * Math.PI * 1.5 / 12;
      const big = i % 3 === 0, len = big ? 10 : 5;
      ctx.strokeStyle = big ? '#c0c8d0' : '#607080'; ctx.lineWidth = big ? 2 : 1;
      ctx.beginPath();
      ctx.moveTo(cx + Math.cos(a) * (r - len - 2), cy + Math.sin(a) * (r - len - 2));
      ctx.lineTo(cx + Math.cos(a) * (r - 2), cy + Math.sin(a) * (r - 2));
      ctx.stroke();
    }
    ctx.fillStyle = '#607080'; ctx.font = '10px monospace'; ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
    ctx.fillText('0', cx, cy + r - 18);
  });
}

export function windowSky() {
  return tex(64, 64, (ctx, w, h) => {
    const g = ctx.createLinearGradient(0, 0, 0, h);
    g.addColorStop(0, '#6aaff0'); g.addColorStop(1, '#c8e4ff');
    ctx.fillStyle = g; ctx.fillRect(0, 0, w, h);
    // A few clouds.
    ctx.fillStyle = 'rgba(255,255,255,0.7)';
    ctx.beginPath(); ctx.ellipse(16, 20, 12, 7, 0, 0, Math.PI * 2); ctx.fill();
    ctx.beginPath(); ctx.ellipse(44, 36, 9, 5, 0, 0, Math.PI * 2); ctx.fill();
  });
}
