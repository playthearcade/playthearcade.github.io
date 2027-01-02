#!/usr/bin/env python3
"""Gamble Your Life Away for the Wii, out of the website's page: python3 tools/gylaart.py path/to/gamble-your-life-away/index.html assets/packs/gyla
Its casino and its games are the page's own code; tools/gyla has what stands in for the browser. Needs fonttools, brotli, node and Playwright."""
import base64, io, json, os, re, struct, subprocess, sys
from fontTools.ttLib import TTFont
from fontTools.pens.basePen import BasePen
src, out = sys.argv[1:3]
here = os.path.dirname(os.path.abspath(__file__))
page = open(src, encoding='utf8').read()
os.makedirs(out, exist_ok=True)
put = lambda n, b: open(os.path.join(out, n), 'wb').write(b)

# ---------- the code ----------
a = page.index("'use strict';\nconst $ ="); code = page[a + len("'use strict';"):page.index('// ---------- loop ----------')]
def cut(s, frm, to):
    assert s.count(frm) == 1 and s.count(to) == 1, (frm, to)
    return s[:s.index(frm)] + s[s.index(to):]
code = cut(code, '// ---------- sound (all made in code) ----------', '// ---------- renderer / scene ----------')
code = cut(code, '// ---------- pointer: drag to look', '// ---------- debt means death ----------')
js = lambda n: open(os.path.join(here, 'gyla', n), encoding='utf8').read()
code = code.replace('// ---------- renderer / scene ----------', js('sound.js'), 1)
code = re.sub(r"(?m)^\$\('bAgain'\).*\n", 'let hover = null;\n', code)
def swap(a, b, n=1):
    global code
    assert code.count(a) == n, (a, code.count(a)); code = code.replace(a, b)
swap('const canvas = $(\'c\');', "const canvas = new El('canvas');")
swap('function build(', 'function build(', 0)
notes = re.search(r'id="m-notes">(.*?)id="notesOk"', page, re.S).group(1)
strip = lambda s: re.sub(r'\s+', ' ', re.sub(r'<[^>]*>', '', s)).strip()
list_ = [[1 if t == 'h3' else 0, strip(x).replace('&amp;', '&')] for t, x in re.findall(r'<(h3|li)>(.*?)</\1>', notes, re.S)]
code = js('before.js') + code + '\nconst NOTES = ' + json.dumps(list_, ensure_ascii=False) + ';\n' + js('after.js')
code = re.sub(r'(?m)^\s*//.*\n', '', code).strip() + '\n'
put('code.js', code.encode() + b'\0')

# ---------- the letters ----------
fonts = {}
for fam, w, data in re.findall(r"font-family: '([^']+)';\s*font-style: normal;\s*font-weight: (\d+);.*?base64,([^)]+)\)", page, re.S):
    f = TTFont(io.BytesIO(base64.b64decode(data)))
    if (fam, w) not in fonts or 65 in f.getBestCmap(): fonts[fam, w] = f
for (fam, w), name in {('Barlow', '700'): 'ui.34.woff', ('Russo One', '400'): 'big.44.woff'}.items():
    f = fonts[fam, w]; f.flavor = 'woff'; f.save(os.path.join(out, name)); f.flavor = None
class Pen(BasePen):
    def __init__(s, g): super().__init__(g); s.loops = []
    def _moveTo(s, p): s.loops.append([p])
    def _lineTo(s, p): s.loops[-1].append(p)
    def _curveToOne(s, a, b, c):
        o = s.loops[-1][-1]
        for i in range(1, 6): t = i / 5; u = 1 - t; s.loops[-1].append(tuple(u**3*o[k] + 3*u*u*t*a[k] + 3*u*t*t*b[k] + t**3*c[k] for k in (0, 1)))
    def _qCurveToOne(s, a, c):
        o = s.loops[-1][-1]
        for i in range(1, 5): t = i / 4; u = 1 - t; s.loops[-1].append(tuple(u*u*o[k] + 2*u*t*a[k] + t*t*c[k] for k in (0, 1)))
signs = TTFont('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf')
latin = [c for c in range(32, 0x2200) if c < 0x100 or 0x2010 <= c <= 0x203a or c == 0x2212]
sets = [(fonts['Russo One', '400'], latin), (fonts['Barlow', '700'], latin), (fonts['Barlow', '400'], latin), (signs, [ord(c) for c in '♠♥♦♣★☠✕∞→←⬆⬇▲▼'])]
blob = bytearray(16); outlines = []
for i, (f, want) in enumerate(sets):
    cm, gs, k = f.getBestCmap(), f.getGlyphSet(), 1000 / f['head'].unitsPerEm
    have = sorted(c for c in want if c in cm); struct.pack_into('>I', blob, i * 4, len(blob))
    blob += struct.pack('>Hhhh', len(have), round(f['hhea'].ascent * k), round(f['hhea'].descent * k), 0)
    for c in have:
        p = Pen(gs); gs[cm[c]].draw(p); outlines.append((len(blob) + 4, [[(round(x * k), round(y * k)) for x, y in l] for l in p.loops if len(l) > 2]))
        blob += struct.pack('>IIHH', c, 0, round(f['hmtx'][cm[c]][0] * k), 0)
for at, loops in outlines:
    struct.pack_into('>I', blob, at, len(blob)); blob += struct.pack('>H', len(loops))
    for l in loops: blob += struct.pack('>H', len(l)) + b''.join(struct.pack('>hh', *q) for q in l)
put('glyphs.bin', bytes(blob))

# ---------- its emoji ----------
text = code + '⬆⬇'
emo = sorted({c for c in text if ord(c) > 0x2600 and ord(c) not in (0xfe0f, 0x2660, 0x2665, 0x2666, 0x2663, 0x2605, 0x2620, 0x2715) or c in '⬆⬇➡⬅⚽✊✋✌♣' and ord(c) > 0x2700} | set('☠♠♥♦♣'))
put('emojis.bin', b''.join(struct.pack('>I', ord(c)) for c in emo))
subprocess.run(['node', os.path.join(here, 'emoji.cjs'), os.path.join(out, 'emoji.png'), '--size=64'] + [c + '\ufe0f' for c in emo], check=True)

# ---------- its sounds, by the recipes in the page ----------
T = lambda f, d, v, kind='sine', f2=0, at=0: [f, d, kind, v, (f2 - f) if f2 else 0, at]
H = lambda v, d, f0, f1, at=0: [f0, d, 'sweep', v, f1, at]
import random; R = random.Random(4).random
S = {'click': [T(900, .04, .06, 'square')], 'chip': [H(.25, .06, 5000, 2500), T(2400, .05, .05, 'sine', 0, .02)], 'tick': [T(1500, .025, .05, 'square')], 'card': [H(.18, .09, 3000, 900)],
     'dice': [H(.18, .05, 2500, 1200, i * .07 + R() * .03) for i in range(4)], 'roll': [H(.06, 1.2, 600, 300)], 'win': [T(f, .18, .09, 'triangle', 0, i * .08) for i, f in enumerate((523, 659, 784, 1047))],
     'big': [T(f, .25, .1, 'square', 0, i * .09) for i, f in enumerate((523, 659, 784, 1047, 1319, 1568))] + [T(2000 + R() * 1500, .08, .04, 'sine', 0, .5 + i * .07) for i in range(8)],
     'lose': [T(330, .22, .09, 'sawtooth', 220), T(220, .4, .08, 'sawtooth', 140, .18)], 'push': [T(600, .15, .07, 'triangle')], 'boom': [H(.6, .9, 1200, 60), T(70, .7, .35, 'sine', 30)], 'ding': [T(1320, .5, .08), T(1980, .4, .04)],
     'coin': [T(2600, .03, .04, 'square', 0, i * .05) for i in range(6)], 'rocket': [H(.05, .3, 900, 500)], 'gallop': [T(110 + R() * 30, .06, .12, 'sine', 60, i * .11) for i in range(4)],
     'death': [T(110, 1.6, .2, 'sawtooth', 40), T(116, 1.6, .18, 'sawtooth', 42), H(.3, 1.5, 400, 80)], 'door': [T(80, .4, .3, 'square', 50), H(.3, .3, 800, 200)], 'shot': [H(.9, .35, 5000, 200), T(90, .3, .5, 'sine', 30)],
     'rope': [H(.12, .18, 1800, 600, i * .2) for i in range(3)], 'click2': [T(1800, .03, .08, 'square'), T(900, .04, .06, 'square', 0, .05)], 'puffin': [H(.05, 1.1, 900, 400)], 'puffout': [H(.08, 1.4, 600, 200)]}
put('sounds.json', json.dumps(S).encode())
print(len(code), 'of code,', len(blob), 'of letters,', len(emo), 'emoji:', ''.join(emo))
