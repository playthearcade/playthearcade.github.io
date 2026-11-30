// A small particle system: one draw call per texture, each particle with its
// own size, colour, fade and velocity.
import * as THREE from 'three';

const VS = `
attribute float size; attribute float alpha; attribute vec3 tint;
varying float vA; varying vec3 vC;
uniform float scale;
void main() {
  vA = alpha; vC = tint;
  vec4 mv = modelViewMatrix * vec4(position, 1.0);
  gl_PointSize = size * scale / -mv.z;
  gl_Position = projectionMatrix * mv;
}`;
const FS = `
uniform sampler2D map; varying float vA; varying vec3 vC;
void main() {
  vec4 t = texture2D(map, gl_PointCoord);
  gl_FragColor = vec4(t.rgb * vC, t.a * vA);
  if (gl_FragColor.a < 0.01) discard;
}`;

export function createParticles(scene, map, { max = 400, additive = false } = {}) {
  const geo = new THREE.BufferGeometry();
  const pos = new Float32Array(max * 3), size = new Float32Array(max), alpha = new Float32Array(max), tint = new Float32Array(max * 3);
  geo.setAttribute('position', new THREE.BufferAttribute(pos, 3));
  geo.setAttribute('size', new THREE.BufferAttribute(size, 1));
  geo.setAttribute('alpha', new THREE.BufferAttribute(alpha, 1));
  geo.setAttribute('tint', new THREE.BufferAttribute(tint, 3));
  const mat = new THREE.ShaderMaterial({
    uniforms: { map: { value: map }, scale: { value: 600 } }, vertexShader: VS, fragmentShader: FS,
    transparent: true, depthWrite: false, blending: additive ? THREE.AdditiveBlending : THREE.NormalBlending,
  });
  const pts = new THREE.Points(geo, mat); pts.frustumCulled = false; pts.renderOrder = 5;
  scene.add(pts);
  const P = [];
  const col = new THREE.Color();
  return {
    mat,
    spawn(o) {
      if (P.length >= max) P.shift();
      P.push({ x: o.x, y: o.y, z: o.z, vx: o.vx || 0, vy: o.vy || 0, vz: o.vz || 0, life: o.life || 1, age: 0, s0: o.size || 0.2, s1: o.grow ?? (o.size || 0.2), a: o.alpha ?? 1, c: col.set(o.color ?? 0xffffff).clone(), drag: o.drag ?? 0, g: o.g ?? 0 });
    },
    update(dt) {
      for (let i = P.length - 1; i >= 0; i--) {
        const p = P[i]; p.age += dt;
        if (p.age >= p.life) { P.splice(i, 1); continue; }
        const f = Math.exp(-p.drag * dt); p.vx *= f; p.vy = p.vy * f - p.g * dt; p.vz *= f;
        p.x += p.vx * dt; p.y += p.vy * dt; p.z += p.vz * dt;
      }
      const n = P.length;
      for (let i = 0; i < n; i++) {
        const p = P[i], k = p.age / p.life;
        pos[i * 3] = p.x; pos[i * 3 + 1] = p.y; pos[i * 3 + 2] = p.z;
        size[i] = p.s0 + (p.s1 - p.s0) * k;
        alpha[i] = p.a * (k < 0.15 ? k / 0.15 : 1 - (k - 0.15) / 0.85);
        tint[i * 3] = p.c.r; tint[i * 3 + 1] = p.c.g; tint[i * 3 + 2] = p.c.b;
      }
      geo.setDrawRange(0, n);
      for (const k of ['position', 'size', 'alpha', 'tint']) geo.attributes[k].needsUpdate = true;
    },
    resize(h) { mat.uniforms.scale.value = h * 0.65; },
  };
}
