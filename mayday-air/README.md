# Mayday Air

A first-person co-op chaos game for the browser. You're the crew of the
world's worst airline: keep the plane in the air from takeoff to landing
while fires break out, doors fly open, passengers lose it and the goat
escapes. Play solo or online with up to 4 crew. Built with
[Three.js](https://threejs.org/).

Inspired by the "friendslop" airline games going around, with its own
mechanics, art and name. No assets, logos or characters from other games.

## Play

`index.html` is the whole game in one self-contained file, the same way Cube
Assault and Throttle Ridge are shipped. Open it in Chrome, Edge, Firefox or
Safari. Solo works offline. Online co-op uses the arcade's realtime server
(`rt.js`, the same one Throttle Ridge uses). You need a keyboard and mouse.

Don't edit `index.html` by hand. It's generated from `src/` (see below).

## How it plays

A flight lasts 5 minutes. If the hull hits 0%, the plane goes down. Problems
come faster as the flight goes on, and faster still with more crew.

| Problem | Fix |
| --- | --- |
| Fire | Grab an extinguisher, hold click to spray. Big fires spread. |
| Sparking panel | Hold click on it with a wrench |
| Exit door open | Hold E at the door. It sucks people and things towards it; whatever goes through is gone. |
| Angry passenger | Bring a snack from the galley and click them, or hold E to calm them. Ignored anger spreads to the next row. |
| Loose crate | Carry it back to the cargo net |
| Goat on the loose | Catch it (it runs away) and drop it in its pen |
| Engine fire | Hold E on the red handle in the cockpit |
| Bin popped open | Hold E to shut it. The bags that fell out stay on the floor. |

**Someone has to fly.** Sit in the captain's seat and keep both needles in
the green with WASD. With nobody flying, the needles drift. Off course, the
plane banks: gravity tilts, and everything loose (people included) slides
across the cabin. Turbulence shakes things around every so often. At
landing, the needles and the pilot decide how hard you hit the runway.

Several crew holding E on the same thing fix it faster.

## Controls

| Action | Key |
| --- | --- |
| Move / run / jump | WASD / Shift / Space |
| Pick up, hold to fix | E |
| Use held item, or throw it | Left click |
| Drop | Q or right click |
| Fly (in the captain's seat) | W/S pitch, A/D heading, E to get up |
| Pause | Esc |
| Mute | M |

## Online

Online co-op works like Throttle Ridge: **Quick flight** puts you in a public
room that takes off by itself 20 seconds after two crew are waiting. **Create
private room** gives a 4-letter code to share. The host can also take off
alone.

The host (whoever joined first) runs the simulation and sends world snapshots
8 times a second. Everyone else sends their own position 10 times a second
and sends actions (pick up, drop, give, sit) to the host. If the host leaves
mid-flight, the flight ends for everyone. The host's simulation keeps running
in a background tab.

Add `?room=anything` to the URL to use a separate set of test rooms.

## Develop

Source is plain ES modules in `src/`. Serve the `mayday-air` folder and open
`src/index.html` (three.js loads from jsDelivr through the import map while
developing):

```bash
python3 -m http.server 8765
```

To rebuild the single-file `index.html`:

```bash
cd tools && npm install && npm run build
```

| File (in `src/js/`) | What it does |
| --- | --- |
| `main.js` | Entry point: menus, lobby, HUD, main loop, network glue, test hook (`window.__game`) |
| `layout.js` | The plane's floor plan: walls, seats, panels, bins, zones, collision, passengers |
| `sim.js` | The flight simulation (host only): events, objects, goat, flying, hull, landing; snapshots |
| `player.js` | Local first-person movement, targeting and interactions |
| `net.js` | Rooms, presence, host election and messages over `rt.js` |
| `render.js` | Builds the cabin and draws everything: events, objects, passengers, crew, sky |
| `models.js` | Tools, crates, bags, goat, passengers and crew built from primitives |
| `textures.js` | Procedural canvas textures |
| `particles.js` | Fire, smoke, spray, sparks and wind |
| `audio.js` | Engine, wind, fire, alarms and the goat, synthesised with Web Audio |
