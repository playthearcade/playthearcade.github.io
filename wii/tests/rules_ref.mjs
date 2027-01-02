// Plays random games with the website's own engine and writes every position's legal moves and result.
// usage: node rules_ref.mjs <game's index.html> <chess|checkers> <games> > ref.txt
import fs from 'node:fs';
const [, , page, kind, games] = process.argv;
const src = /<script id="engine">([\s\S]*?)<\/script>/.exec(fs.readFileSync(page, 'utf8'))[1];
const E = new Function(src + ';return { START_FEN, fromFEN, legal, make, uci, posKey, ' + (kind === 'chess' ? 'inCheck, insufficient' : 'isW') + ' };')();
let seed = 12345;
const rnd = n => { seed = (seed * 1103515245 + 12345) & 0x7fffffff; return (seed >> 8) % n; };
const out = [];
for (let g = 0; g < +games; g++) {
  const G = E.fromFEN(E.START_FEN), keys = [E.posKey(G)];
  out.push('new');
  for (let ply = 0; ply < 400; ply++) {
    const ms = E.legal(G), lim = kind === 'chess' ? 100 : 80;
    let r = 0;
    if (!ms.length) r = kind === 'chess' && !E.inCheck(G, G.w) ? 3 : G.w ? 2 : 1;
    else if (G.h >= lim || keys.filter(k => k === keys[keys.length - 1]).length >= 3 || (kind === 'chess' && E.insufficient(G))) r = 3;
    out.push('at ' + r + ' ' + ms.map(E.uci).sort().join(' '));
    if (r || ply === 399) break;
    const m = ms[rnd(ms.length)];
    out.push('do ' + E.uci(m));
    E.make(G, m); G.u.length = 0; keys.push(E.posKey(G));
  }
}
fs.writeFileSync(1, out.join('\n') + '\n');
