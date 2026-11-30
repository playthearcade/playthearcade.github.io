// Particle systems: fire, smoke, spray, sparks, wind sucking near the door.
// Each system manages its own pool of sprites. Rendering is done by the caller
// (the renderer imports and drives these).
import * as THREE from 'three';

// A pooled particle emitter using Points.
export function createParticleSystem(scene, maxCount = 300) {
  const positions = new Float32Array(maxCount * 3);
  const colors = new Float32Array(maxCount * 3);
  const sizes = new Float32Array(maxCount);
  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.BufferAttribute(positions, 3));
  geo.setAttribute('color', new THREE.BufferAttribute(colors, 3));
  geo.setAttribute('size', new THREE.BufferAttribute(sizes, 1));

  const mat = new THREE.PointsMaterial({
    size: 0.3, vertexColors: true, transparent: true, opacity: 0.85,
    sizeAttenuation: true, depthWrite: false, blending: THREE.AdditiveBlending,
  });
  const pts = new THREE.Points(geo, mat);
  pts.frustumCulled = false;
  scene.add(pts);

  const particles = [];
  for (let i = 0; i < maxCount; i++) {
    particles.push({ alive: false, x: 0, y: 0, z: 0, vx: 0, vy: 0, vz: 0, life: 0, maxLife: 1, r: 1, g: 1, b: 1, size: 0.3 });
  }
  let writeHead = 0;

  function emit(count, opts) {
    for (let i = 0; i < count; i++) {
      let p = particles[writeHead]; writeHead = (writeHead + 1) % maxCount;
      // Skip alive ones if pool is full — just clobber the oldest.
      p.alive = true;
      p.x = opts.x + (Math.random() - 0.5) * (opts.spread || 0.1);
      p.y = opts.y + (Math.random() - 0.5) * (opts.spread || 0.1);
      p.z = opts.z + (Math.random() - 0.5) * (opts.spread || 0.1);
      p.vx = (opts.vx || 0) + (Math.random() - 0.5) * (opts.jitter || 0.5);
      p.vy = (opts.vy || 0) + (Math.random() - 0.5) * (opts.jitter || 0.5);
      p.vz = (opts.vz || 0) + (Math.random() - 0.5) * (opts.jitter || 0.5);
      p.life = 0; p.maxLife = opts.life || 1.0;
      p.r = opts.r ?? 1; p.g = opts.g ?? 0.5; p.b = opts.b ?? 0.1;
      p.size = (opts.size || 0.25) * (0.6 + Math.random() * 0.8);
      p.dr = opts.dr ?? 0; p.dg = opts.dg ?? 0; p.db = opts.db ?? 0;
    }
  }

  function step(dt) {
    let alive = 0;
    for (const p of particles) {
      if (!p.alive) continue;
      p.life += dt;
      if (p.life >= p.maxLife) { p.alive = false; continue; }
      p.x += p.vx * dt; p.y += p.vy * dt; p.z += p.vz * dt;
      p.vy -= 1.5 * dt; // light upward drift for smoke, gravity for others.
      alive++;
      const i = particles.indexOf(p) * 3;
      const t = p.life / p.maxLife;
      const a = t < 0.1 ? t / 0.1 : t > 0.7 ? (1 - t) / 0.3 : 1;
      positions[i] = p.x; positions[i + 1] = p.y; positions[i + 2] = p.z;
      colors[i] = (p.r + p.dr * t) * a;
      colors[i + 1] = (p.g + p.dg * t) * a;
      colors[i + 2] = (p.b + p.db * t) * a;
      sizes[particles.indexOf(p)] = p.size * (1 + t * 0.5);
    }
    geo.attributes.position.needsUpdate = true;
    geo.attributes.color.needsUpdate = true;
    geo.attributes.size.needsUpdate = true;
    return alive;
  }

  function dispose() {
    scene.remove(pts);
    geo.dispose(); mat.dispose();
  }

  return { emit, step, dispose, pts };
}

// Higher-level emitter presets called each frame with active events.
export function createEffects(scene) {
  const fire = createParticleSystem(scene, 600);
  const smoke = createParticleSystem(scene, 400);
  const spray = createParticleSystem(scene, 300);
  const sparks = createParticleSystem(scene, 200);
  const wind = createParticleSystem(scene, 150);

  // Emitter rates (per second, fractional accumulator).
  const acc = { fire: 0, smoke: 0, spray: 0, sparks: 0, wind: 0 };

  function emitFire(x, y, z, intensity, dt) {
    acc.fire += 60 * intensity * dt;
    while (acc.fire > 1) {
      acc.fire--;
      fire.emit(1, { x, y, z, vx: (Math.random() - 0.5) * 1.2, vy: 2.5 + Math.random() * 1.5, vz: (Math.random() - 0.5) * 1.2,
        r: 1.0, g: 0.5 + Math.random() * 0.3, b: 0.0, dr: 0, dg: -0.4, db: 0,
        life: 0.3 + Math.random() * 0.4, size: 0.2 + intensity * 0.3, spread: 0.15, jitter: 0.3 });
    }
    acc.smoke += 15 * intensity * dt;
    while (acc.smoke > 1) {
      acc.smoke--;
      smoke.emit(1, { x, y: y + 0.3, z, vx: (Math.random() - 0.5) * 0.6, vy: 1.5 + Math.random(), vz: (Math.random() - 0.5) * 0.6,
        r: 0.2, g: 0.2, b: 0.2, life: 1.4 + Math.random(), size: 0.4 + intensity * 0.5, spread: 0.2, jitter: 0.2 });
    }
  }

  function emitSpray(x, y, z, fx, fy, fz, dt) {
    acc.spray += 90 * dt;
    while (acc.spray > 1) {
      acc.spray--;
      spray.emit(1, { x, y, z, vx: fx * 6 + (Math.random() - 0.5) * 2, vy: fy * 6 + (Math.random() - 0.5) * 2, vz: fz * 6 + (Math.random() - 0.5) * 2,
        r: 0.8, g: 0.9, b: 1.0, life: 0.4 + Math.random() * 0.3, size: 0.1, spread: 0.05 });
    }
  }

  function emitSparks(x, y, z, dt) {
    acc.sparks += 25 * dt;
    while (acc.sparks > 1) {
      acc.sparks--;
      sparks.emit(1, { x, y, z, vx: (Math.random() - 0.5) * 2.5, vy: 2 + Math.random() * 1.5, vz: (Math.random() - 0.5) * 2.5,
        r: 1.0, g: 0.9, b: 0.3, dr: 0, dg: -0.8, db: -0.3, life: 0.3 + Math.random() * 0.3, size: 0.08, jitter: 0 });
    }
  }

  function emitWind(x, y, z, vx, vy, vz, dt) {
    acc.wind += 20 * dt;
    while (acc.wind > 1) {
      acc.wind--;
      wind.emit(1, { x: x + (Math.random() - 0.5) * 1.5, y: y + (Math.random() - 0.5) * 0.8, z: z + (Math.random() - 0.5) * 1.5,
        vx, vy, vz, r: 0.9, g: 0.95, b: 1.0, life: 0.5 + Math.random() * 0.4, size: 0.12, spread: 0 });
    }
  }

  function step(dt) {
    fire.step(dt);
    smoke.step(dt);
    spray.step(dt);
    sparks.step(dt);
    wind.step(dt);
  }

  function dispose() {
    fire.dispose(); smoke.dispose(); spray.dispose(); sparks.dispose(); wind.dispose();
  }

  return { emitFire, emitSpray, emitSparks, emitWind, step, dispose };
}
