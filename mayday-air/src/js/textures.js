// Procedural canvas textures. Nothing is downloaded.
import * as THREE from 'three';

function canvas(w, h, draw) {
  const c = document.createElement('canvas'); c.width = w; c.height = h;
  draw(c.getContext('2d'), w, h);
  return c;
}
function tex(c, rx = 1, ry = 1) {
  const t = new THREE.CanvasTexture(c);
  t.wrapS = t.wrapT = THREE.RepeatWrapping; t.repeat.set(rx, ry);
  t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4;
  return t;
}
const noise = (g, w, h, n, a, col = '0,0,0') => {
  for (let i = 0; i < n; i++) { g.fillStyle = `rgba(${col},${Math.random() * a})`; g.fillRect(Math.random() * w, Math.random() * h, 1 + Math.random() * 2, 1 + Math.random() * 2); }
};

export function carpet() {
  return tex(canvas(256, 256, (g, w, h) => {
    g.fillStyle = '#2f3d5c'; g.fillRect(0, 0, w, h);
    noise(g, w, h, 6000, 0.25); noise(g, w, h, 2500, 0.12, '255,255,255');
    g.strokeStyle = 'rgba(214,170,80,0.35)'; g.lineWidth = 3;
    for (let y = 0; y < h; y += 64) for (let x = 0; x < w; x += 64) {
      g.beginPath(); g.moveTo(x + 32, y + 12); g.lineTo(x + 52, y + 32); g.lineTo(x + 32, y + 52); g.lineTo(x + 12, y + 32); g.closePath(); g.stroke();
    }
  }), 3, 12);
}
export function vinyl() {
  return tex(canvas(256, 256, (g, w, h) => {
    g.fillStyle = '#c9c6bd'; g.fillRect(0, 0, w, h);
    g.strokeStyle = 'rgba(0,0,0,0.12)'; g.lineWidth = 2;
    for (let i = 0; i <= w; i += 64) { g.beginPath(); g.moveTo(i, 0); g.lineTo(i, h); g.stroke(); g.beginPath(); g.moveTo(0, i); g.lineTo(w, i); g.stroke(); }
    noise(g, w, h, 3000, 0.08);
  }), 2, 3);
}
export function metalFloor() {
  return tex(canvas(256, 256, (g, w, h) => {
    g.fillStyle = '#6d7278'; g.fillRect(0, 0, w, h);
    g.fillStyle = 'rgba(255,255,255,0.12)';
    for (let y = 8; y < h; y += 24) for (let x = (y / 24 % 2) * 12 + 6; x < w; x += 24) { g.save(); g.translate(x, y); g.rotate(0.6); g.fillRect(-7, -2, 14, 4); g.restore(); }
    noise(g, w, h, 3000, 0.15);
  }), 2, 4);
}
export function hazard() {
  return tex(canvas(128, 32, (g, w, h) => {
    g.fillStyle = '#f2c230'; g.fillRect(0, 0, w, h);
    g.fillStyle = '#1b1b1b';
    for (let x = -h; x < w + h; x += 32) { g.beginPath(); g.moveTo(x, h); g.lineTo(x + 16, h); g.lineTo(x + 16 + h, 0); g.lineTo(x + h, 0); g.fill(); }
  }), 8, 1);
}
export function wood() {
  return tex(canvas(128, 128, (g, w, h) => {
    g.fillStyle = '#a5743f'; g.fillRect(0, 0, w, h);
    for (let y = 0; y < h; y += 32) {
      g.fillStyle = y % 64 ? '#b07e47' : '#9a6a38'; g.fillRect(0, y + 1, w, 30);
      g.strokeStyle = 'rgba(60,35,10,0.25)';
      for (let i = 0; i < 5; i++) { g.beginPath(); g.moveTo(0, y + 4 + Math.random() * 24); g.bezierCurveTo(40, y + Math.random() * 32, 80, y + Math.random() * 32, w, y + 4 + Math.random() * 24); g.stroke(); }
    }
    g.fillStyle = '#3a2a18'; for (const [x, y] of [[8, 16], [w - 8, 16], [8, 80], [w - 8, 80], [8, 48], [w - 8, 112]]) { g.beginPath(); g.arc(x, y, 2.5, 0, 7); g.fill(); }
  }));
}
export function crateLabel(text) {
  return tex(canvas(256, 256, (g, w, h) => {
    g.drawImage(wood().image, 0, 0, w, h);
    g.save(); g.translate(w / 2, h / 2); g.rotate(-0.12);
    g.strokeStyle = 'rgba(30,20,10,0.7)'; g.lineWidth = 6; g.strokeRect(-100, -44, 200, 88);
    g.fillStyle = 'rgba(30,20,10,0.75)'; g.font = 'bold 40px Impact, Arial Black, sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle';
    const [a, b] = text.split('|'); g.fillText(a, 0, b ? -16 : 0); if (b) { g.font = 'bold 26px Impact, Arial Black, sans-serif'; g.fillText(b, 0, 22); }
    g.restore();
  }));
}
export function label(text, { w = 256, h = 64, bg = '#0c6b3a', fg = '#fff', font = 'bold 36px Arial, sans-serif' } = {}) {
  return tex(canvas(w, h, (g) => {
    g.fillStyle = bg; g.fillRect(0, 0, w, h);
    g.fillStyle = fg; g.font = font; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(text, w / 2, h / 2 + 2);
  }));
}
export function flame() {
  const t = tex(canvas(64, 128, (g, w, h) => {
    const gr = g.createRadialGradient(w / 2, h * 0.72, 2, w / 2, h * 0.6, h * 0.55);
    gr.addColorStop(0, 'rgba(255,255,220,1)'); gr.addColorStop(0.2, 'rgba(255,220,90,0.95)'); gr.addColorStop(0.5, 'rgba(255,120,20,0.7)'); gr.addColorStop(1, 'rgba(200,30,0,0)');
    g.fillStyle = gr;
    g.beginPath(); g.moveTo(w / 2, 0); g.bezierCurveTo(w * 0.95, h * 0.45, w, h * 0.9, w / 2, h); g.bezierCurveTo(0, h * 0.9, w * 0.05, h * 0.45, w / 2, 0); g.fill();
  }));
  t.wrapS = t.wrapT = THREE.ClampToEdgeWrapping; return t;
}
export function puff(r = 255, gC = 255, b = 255) {
  const t = tex(canvas(64, 64, (g, w, h) => {
    const gr = g.createRadialGradient(w / 2, h / 2, 0, w / 2, h / 2, w / 2);
    gr.addColorStop(0, `rgba(${r},${gC},${b},1)`); gr.addColorStop(0.5, `rgba(${r},${gC},${b},0.45)`); gr.addColorStop(1, `rgba(${r},${gC},${b},0)`);
    g.fillStyle = gr; g.fillRect(0, 0, w, h);
  }));
  t.wrapS = t.wrapT = THREE.ClampToEdgeWrapping; return t;
}
export function cloud() {
  const t = tex(canvas(256, 128, (g, w, h) => {
    for (let i = 0; i < 26; i++) {
      const x = w * (0.2 + Math.random() * 0.6), y = h * (0.45 + Math.random() * 0.25), r = 20 + Math.random() * 34;
      const gr = g.createRadialGradient(x, y, 0, x, y, r);
      gr.addColorStop(0, 'rgba(255,255,255,0.9)'); gr.addColorStop(0.6, 'rgba(250,250,255,0.5)'); gr.addColorStop(1, 'rgba(240,244,255,0)');
      g.fillStyle = gr; g.beginPath(); g.arc(x, y, r, 0, 7); g.fill();
    }
  }));
  t.wrapS = t.wrapT = THREE.ClampToEdgeWrapping; return t;
}
export function fields() {
  return tex(canvas(512, 512, (g, w, h) => {
    const cols = ['#5e8a3a', '#7aa04a', '#a7a35a', '#4f7a34', '#8c9c4c', '#6b8f45', '#b5a868'];
    for (let i = 0; i < 90; i++) { g.fillStyle = cols[i % cols.length]; g.fillRect(Math.random() * w, Math.random() * h, 30 + Math.random() * 120, 30 + Math.random() * 120); }
    g.strokeStyle = 'rgba(80,70,50,0.5)'; g.lineWidth = 3;
    for (let i = 0; i < 6; i++) { g.beginPath(); g.moveTo(0, Math.random() * h); g.bezierCurveTo(w * 0.3, Math.random() * h, w * 0.7, Math.random() * h, w, Math.random() * h); g.stroke(); }
    g.fillStyle = '#3d6a8a'; g.beginPath(); g.ellipse(w * 0.7, h * 0.3, 50, 28, 0.4, 0, 7); g.fill();
  }), 40, 40);
}
export function bang() {
  const t = tex(canvas(64, 64, (g, w, h) => {
    g.fillStyle = '#ff3b2f'; g.beginPath(); g.arc(32, 32, 28, 0, 7); g.fill();
    g.strokeStyle = '#fff'; g.lineWidth = 4; g.stroke();
    g.fillStyle = '#fff'; g.font = 'bold 44px Arial Black, Arial, sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText('!', 32, 35);
  }));
  t.wrapS = t.wrapT = THREE.ClampToEdgeWrapping; return t;
}
export function nameTag(text, color) {
  const c = canvas(256, 64, (g, w, h) => {
    g.font = 'bold 30px Arial, sans-serif'; const tw = Math.min(w - 8, g.measureText(text).width + 28);
    g.fillStyle = 'rgba(10,14,30,0.65)'; g.beginPath(); g.roundRect((w - tw) / 2, 8, tw, 46, 14); g.fill();
    g.fillStyle = color; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(text, w / 2, 32);
  });
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; return t;
}
