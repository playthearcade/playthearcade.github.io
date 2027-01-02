// Turns the website's own games.js (titles, descriptions, controls and update notes) into source/catalog.c.
// usage: node tools/catalog.mjs <games.js> > source/catalog.c
import fs from 'fs';
const w = { addEventListener() {} };
new Function('window', 'self', 'localStorage', 'document', 'location', fs.readFileSync(process.argv[2], 'utf8'))(w, w, { getItem() { return null; } }, {}, { hostname: '', search: '' });
const clean = s => String(s || '').normalize('NFC').replace(/[^\x20-\x7e’‘“”–—…×•·©é]/gu, ' ').replace(/ +/g, ' ').replace(/ ([.,!:;])/g, '$1').trim();
const C = s => '"' + clean(s).replace(/\\/g, '\\\\').replace(/"/g, '\\"').replace(/\?\?/g, '?\\?') + '"';
const MON = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];
const day = d => { const [y, m, n] = d.slice(0, 10).split('-'); return `${+n} ${MON[m - 1]} ${y}`; };
// the games that run on the Wii: what's true of them there, and how they're played
const WII = {
  chess: ['chess_scene', 'Full chess with every rule. Play the computer on five levels, a friend on the same Wii, or people on the website and other Wiis, with real chess clocks and your Arcade Elo.',
    [['A', 'Pick up and move a piece'], ['Hold A', 'Drag a piece'], ['B', 'Put it back'], ['+ Pad', 'Move the hand without pointing'], ['2 remotes', 'One side each, and the board turns']]],
  checkers: ['checkers_scene', 'American checkers with optional jumps, multi-jumps and kings. Play the computer on five levels, a friend on the same Wii, or people on the website and other Wiis.',
    [['A', 'Pick up and move a piece'], ['Hold A', 'Drag a piece'], ['B', 'Put it back'], ['+ Pad', 'Move the hand without pointing'], ['2 remotes', 'One side each, and the board turns']]],
  'block-drop': ['tris_scene', 'Fit the falling blocks together and clear lines. Every ten lines it gets faster. Hold a piece for later, and see where yours will land.',
    [['Sideways', '2 and 1 rotate, A holds a piece'], ['Pointing', 'A and B rotate, - holds a piece'], ['+ Pad', 'Move the piece'], ['Up', 'Hard drop'], ['Down', 'Soft drop'], ['+', 'Pause']]],
  'krill-dive': ['krill_scene', 'A daily trivia game where rare answers score more. Everyone gets the same seven prompts each day, with 25 seconds for each, and every point sinks your krill deeper toward the trench floor at 7,000 m. The daily dive, its leaderboard and Versus lobbies are shared with the website.',
    [['A', 'Press a key'], ['B', 'Delete'], ['-', 'Space'], ['+', 'Send your answer'], ['+ Pad', 'Move between the keys'], ['2+ remotes', 'Dive on one Wii, each with your own keys']]],
  uno: ['uno_scene', 'The classic card game for 2 to 10 players. Match the pile by colour, number or symbol, play action cards, and call UNO on your last card. Play Classic, No Mercy or Flip against bots, or online with friends on the website and other Wiis.',
    [['A', 'Play a card, or draw from the pile'], ['B', 'Draw when nothing matches'], ['1', 'Call UNO!'], ['-', 'Sort your cards'], ['+ Pad', 'Move along your cards'], ['+', 'Menu']]],
  'snake-rush': ['snake_scene', 'Snake with ten modes: borderless, portals, poison, growing walls, night and more, or your own mix of rules. A daily challenge with star goals, the same one as on the website. Play bots, up to four on this Wii, or online with up to six snakes on one board, on the website and other Wiis.',
    [['+ Pad', 'Steer, with the remote sideways'], ['Stick', 'Steer with a Nunchuk or other controller'], ['+', 'Pause'], ['HOME', 'Leave'], ['2+ remotes', 'Versus: a snake each, on one board']]],
  'space-strike': ['space_scene', 'A top-down space shooter with ten worlds of ten levels. Formations dive at you and shoot back, and every world has three bosses. Fly alone, or together with up to four Wii Remotes.',
    [['Point', 'Your ship flies there; hold A to fire'], ['+ Pad', 'Fly with the remote sideways; hold 2 to fire'], ['Nunchuk', 'Fly with the stick; hold Z or A to fire'], ['+', 'Pause'], ['2+ remotes', 'Fly together, a ship each']]],
  sproutling: ['sprout_scene', 'A pixel platformer with fifteen worlds and a boss in each. Clear it alone, with up to four on this Wii, or online in rooms of six with people on the website. Build courses of your own, and race for the best times on everyone else\'s.',
    [['+ Pad', 'Move, with the remote sideways'], ['2', 'Jump'], ['1', 'Run, and fire when you can'], ['Nunchuk', 'Stick moves, A jumps, B runs'], ['+', 'Pause'], ['2+ remotes', 'Play together, a hero each']]],
  'cube-tower-defense': ['cube_scene', 'Cubes are marching on your base, in 3D. Place your squad along the winding road, pick one of two upgrade paths for each of 36 units, and hold out as the waves grow. Build with up to four Wii Remotes at once, or play Co-op and Versus with people on the website and other Wiis.',
    [['Point, A', 'Pick a unit, and place it on the grass'], ['B', 'Put it back'], ['-', 'Start the next wave'], ['1', 'Faster: 2× and 3×'], ['+ Pad', 'Scroll the shop; or move the hand, sideways'], ['2+ remotes', 'Build together, a hand each']]],
  'russian-roulette': ['rr_scene', 'Six chambers, one bullet and a stranger across the table. Or Buckshot Roulette: a shotgun with live and blank shells, charges and items. Play the stranger, or sit down online with people on the website and on other Wiis, up to six at one Buckshot table.',
    [['Point, A', 'Press a button'], ['Hold A or B', 'Squeeze the trigger; let go to ease off'], ['+ Pad', 'Move between buttons, also sideways'], ['2', 'Press and squeeze, sideways'], ['+', 'Menu']]],
  'card-royale': ['cr_scene', 'Drop troops, spells and buildings into the arena and knock down the enemy towers before they knock down yours. 75 cards, chests, quests, clans and eleven arenas. Battle people on the website and other Wiis, team up in 2v2, or play with two remotes on one Wii.',
    [['Point, A', 'Pick a card, then place it in the arena'], ['C, Z, + Pad', 'Pick the next card'], ['Sideways', '+ Pad moves, 1 changes card, 2 places it'], ['-', 'Emotes and chat'], ['+', 'Menu'], ['2 remotes', 'Against each other, or together against bots']]],
  'gamble-your-life-away': ['gyla_scene', 'Walk into the casino with $80,000 and pick any of 44 games: slots, roulette, blackjack, poker, horse racing, plinko, bowling and more. The house will lend you money, but end a round in debt and it’s the last thing you do. See how rich you get on the all-time leaderboard.',
    [['Point, A', 'Sit down at a game, press its buttons'], ['Hold B', 'Look around the casino'], ['+ Pad', 'Move the hand without pointing'], ['B', 'Stand up from a table'], ['+, HOME', 'Menu']]],
  'bull-run': ['stocks_scene', 'Turn $10,000 into a fortune. Buy, short and trade options on live prices and news, and decide whether to risk the shady back room. The daily challenge gives everyone the same market, here and on the website.',
    [['A', 'Press what you point at'], ['+ Pad', 'Pick a stock, and buy or sell'], ['B, 1', 'How many, or the most you can'], ['2', 'Trade'], ['+, -', 'Pause, and the back room'], ['HOME', 'Menu']]],
  2048: ['g2048_scene', 'Slide the tiles and join the matching numbers until you make 2048. Your game is kept for next time.',
    [['+ Pad', 'Slide every tile'], ['Hold A', 'Flick the Wii Remote to slide']]],
};
const ORDER = ['gamble-your-life-away', 'card-royale', 'russian-roulette', 'cube-tower-defense', 'sproutling', 'bull-run', 'space-strike', 'snake-rush', 'uno', 'krill-dive', 'chess', 'checkers', 'block-drop', '2048'];
const SHELVES = [['Ready to play', null], ['Board & puzzle', ['Board', 'Puzzle', 'Card', 'Strategy', 'Casino']], ['Racing & sports', ['Racing', 'Driving', 'Sports']],
  ['Action', ['Shooter', 'Action', 'Survival', 'Thriller', 'Platformer', 'Arcade']], ['Build & explore', ['Sandbox']]];
let news = [], rows = [];
console.log('// Generated by tools/catalog.mjs from the website\'s games.js. Do not edit.\n#include "assets.h"\n#include "board.h"\n#include "catalog.h"\n');
SHELVES.forEach(([, cats], si) => {
  const g = w.GAMES.filter(g => cats ? !WII[g.id] && cats.includes(g.category) : WII[g.id]);
  if (!cats) g.sort((a, b) => ORDER.indexOf(a.id) - ORDER.indexOf(b.id));
  for (const x of g) {
    const wii = WII[x.id], first = news.length;
    if (wii) news.push(`{"Wii", "Now on the Wii", ${C(x.title + ' is on The Arcade for Wii.')}}`);
    for (const n of w.NEWS.filter(n => n.game === x.id).slice(0, 12)) {
      let t = clean(n.text), h = clean(n.headline || '');
      if (!h) { const i = t.indexOf('. '); h = i > 0 && i < 70 ? t.slice(0, i) : x.title + ' update'; if (i > 0 && i < 70) t = t.slice(i + 2); }
      news.push(`{${C(day(n.date))}, ${C(h)}, ${C(t)}}`);
    }
    rows.push(`  {${C(x.id)}, ${C(x.title)}, ${C(x.category)}, ${C(wii ? wii[1] : x.description || x.tagline)}, thumb_${x.id.replace(/-/g, '_')}_bin, ${wii ? wii[0] : 'NULL'}, ${si}, ${first}, ${news.length - first},\n    {${(wii ? wii[2] : []).map(k => `{${C(k[0])}, ${C(k[1])}}`).join(', ') || '{0}'}}, ${C((x.updated || x.added || '').slice(0, 10))}},`);
  }
});
const left = w.GAMES.length - rows.length;
if (left) throw new Error(left + ' games are on no shelf');
console.log(`const char *const shelf_names[] = {${SHELVES.map(s => C(s[0])).join(', ')}};\nconst GameInfo games[] = {\n${rows.join('\n')}\n};\nconst int ngames = ${rows.length};\nconst News news[] = {\n  ${news.join(',\n  ')}\n};`);
