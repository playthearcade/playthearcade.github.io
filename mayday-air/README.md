# Mayday Air

First-person co-op airline chaos game. You're the crew of the world's worst airline — keep the plane in the air for 5 minutes while everything breaks.

**Play:** [playthearcade.github.io/mayday-air](https://playthearcade.github.io/mayday-air/)

---

## How to play

**Someone must fly.** Sit in the cockpit seat and keep both gauge needles in the green zone. Off-course flying tilts the plane — everything slides around.

| Problem | Fix |
|---|---|
| 🔥 Fire | Grab an extinguisher, hold **[USE]** to spray |
| ⚡ Sparking panel | Grab a wrench, hold **[USE]** on the panel |
| 💨 Exit door open | Hold **[E]** at the door to close it |
| 😤 Angry passenger | Bring a snack from the galley, or hold **[E]** |
| 📦 Loose crate | Carry it back to the yellow-outlined cargo zone |
| 🐐 Goat on the loose | Catch it and drop it in the pen |
| 🚨 Engine fire | Hold **[E]** on the red handle in the cockpit |
| 🗄️ Bin popped open | Hold **[E]** to close it |

Multiple crew fixing the same problem work **faster together**. Hull health drains while problems go unfixed — reach zero and it's over.

### Controls (keyboard + mouse)

| Action | Key |
|---|---|
| Move | WASD / Arrow keys |
| Run | Shift + WASD |
| Jump | Space |
| Pick up / Interact | E |
| Use item / Throw | Left click (hold for spray/fix) |
| Drop item | Q or right click |
| Fly (cockpit) | A/D = steer, W/S = pitch |
| Leave cockpit | E |
| Pause | Esc |
| Mute | M |

**Touch:** virtual joystick (left half) + drag to look (right half) + E / USE / DROP buttons. Best played landscape.

### Online co-op

Up to 4 crew. Use **Quick Flight** to join a public room, or **Create Private Room** for a code to share. Host is authoritative — guests receive snapshots 8×/s and send their position 10×/s.

---

## Development

```
mayday-air/
  src/
    index.html          HTML template
    style.css           All styles
    icon.svg            App icon
    js/
      main.js           Entry point, menus, HUD, fixed-timestep loop
      sim.js            Flight simulation (events, physics, passengers, goat)
      render.js         Three.js scene (cabin, objects, particles, crew)
      player.js         First-person movement, interaction, touch controls
      net.js            rt.js realtime co-op (presence + broadcast)
      layout.js         Cabin floor plan constants and helpers
      textures.js       Procedural canvas textures (no image files)
      models.js         Procedural 3D models (no external assets)
      particles.js      Fire, smoke, spray, sparks, wind particle systems
      audio.js          Web Audio API synthesis (no audio files)
  tools/
    build.mjs           esbuild bundler → single self-contained index.html
    package.json        { esbuild 0.24.2, three 0.170.0 }
  index.html            Built output (single file, ~560 KB)
```

### Build

```
cd mayday-air/tools
npm install
npm run build
```

Output: `mayday-air/index.html` — a single self-contained HTML file with all JS, CSS and Three.js inlined.

### Technical notes

- **Fixed 50 Hz simulation timestep** with render-rate interpolation. `MAX_STEPS_PER_FRAME = 5` prevents spiral-of-death at low FPS.
- **All assets are procedural** — no image files, no audio files, no 3D model files. Everything is generated from code (canvas textures, Three.js geometry primitives, Web Audio synthesis).
- **Host-authoritative co-op** — the host runs the full simulation and sends snapshots 8×/s. Guests apply snapshots and send their position 10×/s. Actions go to host.
- **Verlet physics** for loose objects: gravity tilt, door suction, turbulence impulses, floor/wall collision.
- **Realtime server** uses the same `rt.js` backend as Throttle Ridge (Supabase Realtime channels).
