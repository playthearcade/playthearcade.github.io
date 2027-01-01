#!/usr/bin/env python3
"""Makes content 0 of the channel: what the Wii Menu shows. A tile (icon), a big banner and a sound.

The layout and animation files follow the ones the Homebrew Channel builds (github.com/fail0verflow/hbc), which are known
to work on real Wiis, and use nothing that theirs don't; the pictures and the sound are our own. Everything is read back and checked afterwards, because a
broken banner can stop the Wii Menu from starting.
usage: banner.py <assets dir> <output .app> [preview .png prefix]
"""
import hashlib, io, math, os, struct, sys
import numpy as np
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFilter, ImageFont

SRC, OUT = sys.argv[1], sys.argv[2]
be = lambda f, *a: struct.pack('>' + f, *a)
pad = lambda b, n: b + bytes(-len(b) % n)


# ---------- pictures ----------
SLATE, SKY, ORANGE, DARK = (77, 88, 98), (52, 190, 237), (255, 90, 44), (26, 7, 0)


def font(weight, px):
    f = TTFont(os.path.join(SRC, 'fonts', f'm-plus-rounded-1c-latin-{weight}-normal.woff'))
    f.flavor = None
    b = io.BytesIO()
    f.save(b)
    b.seek(0)
    return ImageFont.truetype(b, px)


def over(under, mask, colour):
    """paint a colour through a mask, on a picture that may be see-through"""
    im = Image.new('RGBA', under.size, colour + (0,))
    im.putalpha(mask)
    return Image.alpha_composite(under, im)


def shape(w, h, draw, blur=0):
    """a mask, drawn four times as big and made smaller, so that its edges are smooth"""
    m = Image.new('L', (w * 4, h * 4), 0)
    draw(ImageDraw.Draw(m))
    if blur:
        m = m.filter(ImageFilter.GaussianBlur(blur * 4))
    return m.resize((w, h), Image.LANCZOS)


def box(d, x, y, w, h, r, v=255):
    d.rounded_rectangle([x * 4, y * 4, (x + w) * 4 - 1, (y + h) * 4 - 1], r * 4, v)


def plate(px, rim, room):
    """the logo without its stick: the orange square in a white rim with a soft shadow, `room` bigger all round"""
    n, k, a = px + 2 * room, px / 64, room
    im = Image.new('RGBA', (n, n), SLATE + (0,))
    im = over(im, shape(n, n, lambda d: box(d, a - rim, a - rim + room * .2, px + 2 * rim, px + 2 * rim, 15 * k + rim, 95), room * .22), SLATE)
    im = over(im, shape(n, n, lambda d: box(d, a - rim, a - rim, px + 2 * rim, px + 2 * rim, 15 * k + rim)), (255, 255, 255))
    im = over(im, shape(n, n, lambda d: box(d, a, a, px, px, 15 * k)), ORANGE)
    return over(im, shape(n, n, lambda d: box(d, a + 14 * k, a + 42 * k, 36 * k, 9 * k, 4.5 * k)), DARK)


def stick(px, n, lean):
    """the logo's stick leaning some degrees: n by n, its foot at the middle of the bottom edge"""
    k, t = px / 64, math.radians(lean)
    at = lambda u, side=0: (n / 2 + (u * math.sin(t) + side * math.cos(t)) * k, n - 6 * k - (u * math.cos(t) - side * math.sin(t)) * k)
    ball = lambda d, c, r, v=255: d.ellipse([(c[0] - r * k) * 4, (c[1] - r * k) * 4, (c[0] + r * k) * 4, (c[1] + r * k) * 4], v)

    def rod(d):
        d.polygon([tuple(v * 4 for v in at(u, s)) for u, s in ((0, -2.5), (22, -2.5), (22, 2.5), (0, 2.5))], 255)
        ball(d, at(0), 2.5)
        ball(d, at(26), 8)

    im = over(Image.new('RGBA', (n, n), DARK + (0,)), shape(n, n, rod), DARK)
    x, y = at(26)
    return over(im, shape(n, n, lambda d: ball(d, (x - 2.8 * k, y - 2.7 * k), 2.4)), (150, 54, 26))


def words(s, px, w, h, colour, lift=0):
    f = font(800, px)
    draw = lambda dy: lambda d: d.text((w * 2, h * 2 + dy * 4), s, 255, font=font(800, px * 4), anchor='mm')
    im = Image.new('RGBA', (w, h), colour + (0,))
    if lift:
        im = over(im, shape(w, h, draw(lift), lift * .8).point(lambda v: v * .38), SLATE)
    return over(im, shape(w, h, draw(0)), colour)


def cover(name, w, h, side, top, foot):
    """a game's picture: white rim, soft shadow, and room all round for the shadow"""
    im = Image.new('RGBA', (w, h), SLATE + (0,))
    tw, th = w - 2 * side, h - top - foot
    im = over(im, shape(w, h, lambda d: box(d, side, top + 2, tw, th, 9, 130), side * .4), (52, 64, 74))
    im = over(im, shape(w, h, lambda d: box(d, side, top, tw, th, 9)), (255, 255, 255))
    t = Image.open(os.path.join(SRC, 'thumbs', name + '.png')).convert('RGB').resize((tw - 6, th - 6), Image.LANCZOS)
    pic = Image.new('RGBA', (w, h))
    pic.paste(t, (side + 3, top + 3))
    pic.putalpha(shape(w, h, lambda d: box(d, side + 3, top + 3, tw - 6, th - 6, 6)))
    return Image.alpha_composite(im, pic)


def column(h, stops, stripes=()):
    """a picture 16 wide to pull across the screen: colours from top to bottom, with fine stripes between some heights"""
    ys = np.arange(h) + .5
    a = np.stack([np.interp(ys, [y for y, _ in stops], [c[i] for _, c in stops]) for i in range(3)], 1)
    for y0, y1, much in stripes:
        a[(ys >= y0) & (ys < y1) & (np.arange(h) % 4 < 2)] += much
    return Image.fromarray(np.repeat(np.clip(a + .5, 0, 255).astype(np.uint8)[:, None], 16, 1)).convert('RGBA')


def glow(w, h, colour, much, lean=0):
    """light that fades out to all sides; leaning, it's a beam"""
    y, x = np.mgrid[0:h, 0:w]
    u, v = (x + .5) / w * 2 - 1, (y + .5) / h * 2 - 1
    d = np.sqrt(u * u + v * v) if not lean else np.maximum(np.abs(u + v * lean) / (1 - lean), np.abs(v) ** 6)
    a = np.zeros((h, w, 4), np.uint8)
    a[..., :3] = colour
    a[..., 3] = (np.clip(1 - d, 0, 1) ** 1.5 * much).astype(np.uint8)
    return Image.fromarray(a)


# ---------- textures ----------
def tiles(a, tw, th):
    h, w = a.shape[:2]
    return a.reshape(h // th, th, w // tw, tw, *a.shape[2:]).swapaxes(1, 2)


def tpl(img, fmt, wrap=0):
    w, h = img.size
    a = np.asarray(img.convert('RGBA')).astype(np.uint16)
    r, g, b, al = a[..., 0], a[..., 1], a[..., 2], a[..., 3]
    if fmt == 4:          # RGB565
        data = tiles((r >> 3) << 11 | (g >> 2) << 5 | b >> 3, 4, 4).astype('>u2').tobytes()
    elif fmt == 6:        # RGBA8
        t = tiles(a.astype(np.uint8), 4, 4)
        data = np.concatenate([t[..., [3, 0]].reshape(*t.shape[:2], 32), t[..., [1, 2]].reshape(*t.shape[:2], 32)], axis=2).tobytes()
    head = be('IIIII', 0x0020AF30, 1, 12, 0x14, 0)
    head += be('HHIIIIIIfBBBB', h, w, fmt, 0x40, wrap, wrap, 1, 1, 0.0, 0, 0, 0, 0)
    return pad(head, 0x40) + data


# ---------- archives ----------
def u8(files):
    """files: {'dir/name': bytes}"""
    nodes, names = [], b'\0'
    tree = {}
    for p, d in files.items():
        t = tree
        *ds, f = p.split('/')
        for x in ds:
            t = t.setdefault(x, {})
        t[f] = d

    def walk(t, parent):
        nonlocal names
        for name in sorted(t):
            off, v = len(names), t[name]
            names += name.encode() + b'\0'
            i = len(nodes) + 1                      # 0 is the root
            if isinstance(v, dict):
                nodes.append([1, off, parent, 0])
                walk(v, i)
                nodes[i - 1][3] = len(nodes) + 1
            else:
                nodes.append([0, off, v, len(v)])

    walk(tree, 0)
    table = 12 * (len(nodes) + 1) + len(names)
    start = (0x20 + table + 31) & ~31
    body, out = b'', be('BBHII', 1, 0, 0, 0, len(nodes) + 1)
    for kind, off, v, n in nodes:
        if kind:
            out += be('HHII', 0x100, off, v, n)
        else:
            out += be('HHII', 0, off, start + len(body), n)
            body = pad(body + v, 32)
    return pad(be('IIII16x', 0x55AA382D, 0x20, table, start) + out + names, 32) + body


imd5 = lambda d: b'IMD5' + be('I8x', len(d)) + hashlib.md5(d).digest() + d


# ---------- layouts ----------
def items(fourcc, head, entries, lsize=4, offset=0):
    """a section (or part of one): a header, a table of offsets, then the entries"""
    h = (8 if len(fourcc) == 4 and fourcc[:2] not in (b'RL', b'') else 0)
    first = h + len(head) + lsize * len(entries)
    table, data = b'', b''
    for e in entries:
        table += be('I', first + len(data) - offset) + bytes(lsize - 4)
        data += e
    out = head + table + data
    if h:
        out = pad(out, 4)
        return fourcc + be('I', len(out) + 8) + out
    return pad(out, 4)


class Pic:
    def __init__(s, name, mat, x, y, w, h, alpha=255, uv=(0, 0, 1, 1)):
        s.__dict__.update(locals())


class Box:
    """things that move together"""
    def __init__(s, name, x, y, inside):
        s.__dict__.update(locals())


def pane(kind, name, x, y, w, h, alpha, flags):
    return be('HH24s10f', flags, alpha * 256, name.encode(), x, y, 0, 0, 0, 0, 1, 1, w, h)


def brlyt(w, h, textures, pics):
    sec = [b'lyt1' + be('IB3xff', 20, 1, w, h)]
    sec.append(items(b'txl1', be('HH', len(textures), 0), [t.encode() + b'\0' for t in textures], 8, 12))
    mats = []
    for i, t in enumerate(textures):
        m = t[:-4].encode().ljust(20, b'\0') + be('4H4H4H4I', 0, 0, 0, 0, *(255,) * 8, *(0xffffffff,) * 4)
        m += be('I', 1 | 1 << 4 | 1 << 8 | 1 << 23) + be('HBB', i, 0, 0) + be('5f', 0, 0, 0, 1, 1) + be('II', 0x01041e00, 0x77000000)
        mats.append(m)
    sec.append(items(b'mat1', be('HH', len(mats), 0), mats))
    names = {t[:-4]: i for i, t in enumerate(textures)}
    sec.append(b'pan1' + be('I', 76) + pane('pan1', 'RootPane', 0, 0, w, h, 255, 0x104))
    sec.append(b'pas1' + be('I', 8))
    def put(what):
        for p in what:
            if isinstance(p, Box):
                sec.extend([b'pan1' + be('I', 76) + pane('pan1', p.name, p.x, p.y, 0, 0, 255, 0x104), b'pas1' + be('I', 8)])
                put(p.inside)
                sec.append(b'pae1' + be('I', 8))
            else:
                a, b, c, d = p.uv
                sec.append(b'pic1' + be('I', 128) + pane('pic1', p.name, p.x, p.y, p.w, p.h, p.alpha, 0x504) + be('4IHH8f', *(0xffffffff,) * 4, names[p.mat], 0x100, a, b, c, b, a, d, c, d))

    put(pics)
    sec.append(b'pae1' + be('I', 8))
    sec.append(b'grp1' + be('I16sHH', 28, b'RootGroup', 0, 0))
    body = b''.join(sec)
    return b'RLYT' + be('IIHH', 0xfeff0008, len(body) + 16, 16, len(sec)) + body


X, Y, ALPHA = (b'RLPA', 0), (b'RLPA', 1), (b'RLVC', 16)        # the Homebrew Channel's banner moves with these three, so only these


def brlan(frames, anims):
    """anims: {pane: {what: [(frame, value, slope)]}}"""
    sets = []
    for name, tracks in anims.items():
        classes = []
        for cls in (b'RLPA', b'RLVC'):
            keys = [(k[1], v) for k, v in tracks.items() if k[0] == cls]
            if keys:
                classes.append(items(cls, cls + be('B3x', len(keys)), [be('HHHHI', t, 0x200, len(v), 0, 12) + b''.join(be('fff', *k) for k in v) for t, v in keys]))
        sets.append(items(b'', name.encode().ljust(20, b'\0') + be('B3x', len(classes)), classes))
    body = items(b'pai1', be('HHII', frames, 0x100, len(sets), 20), sets)
    return b'RLAN' + be('IIHH', 0xfeff0008, len(body) + 16, 16, 1) + body


# ---------- sound ----------
COEF = (674, 1040, 3598, -1738, 2270, -583, 3967, -1969, 1516, 381, 3453, -1468, 2606, -617, 3795, -1759)


def adpcm(s):
    """the Wii's own 4-bit sound format: 14 samples in every 8 bytes"""
    out, h1, h2 = bytearray(), 0, 0
    s = [int(x) for x in np.pad(s, (0, -len(s) % 14))]
    for at in range(0, len(s), 14):
        block, best = s[at:at + 14], None
        for t in range(8):
            a, b = COEF[2 * t], COEF[2 * t + 1]
            p1, p2, top = h1, h2, 0
            for x in block:
                top = max(top, abs(x - (p1 * a + p2 * b >> 11)))
                p2, p1 = p1, x
            e = 0
            while top > 7.5:
                e, top = e + 1, top / 2
            while e <= 12:
                p1, p2, nyb, err = h1, h2, [], 0
                for x in block:
                    g = p1 * a + p2 * b >> 11
                    n = (x - g + (1 << e >> 1)) >> e
                    if not -8 <= n <= 7:
                        break
                    v = max(-32768, min(32767, g + (n << e)))
                    nyb.append(n & 15)
                    err += (v - x) ** 2
                    p2, p1 = p1, v
                if len(nyb) == 14:
                    if best is None or err < best[0]:
                        best = (err, t, e, nyb, p1, p2)
                    break
                e += 1
        _, t, e, nyb, h1, h2 = best
        out.append(t << 4 | e)
        out += bytes(nyb[i] << 4 | nyb[i + 1] for i in range(0, 14, 2))
    return bytes(out)


def bns(s, rate=32000):
    d = adpcm(s)
    coef = be('16h', *COEF) + bytes(16)
    info = b'INFO' + be('IHHHHII', 0xA0, 0, 0x200, rate, 0, 0, len(s)) + be('6I', 0x18, 0, 0x20, 0x2c, 0, 0x38) + be('IIII', 0, len(d), 0x68, 0) + coef + coef
    assert len(info) == 0xA0, len(info)
    data = b'DATA' + be('I', len(d) * 2 + 8) + d + d
    return b'BNS ' + be('IIHHIIII', 0xfeff0100, 0x20 + len(info) + len(data), 32, 2, 0x20, len(info), 0x20 + len(info), len(data)) + info + data


def chime():
    R, n = 32000, int(32000 * 3.4)
    s, t = np.zeros(n), np.arange(n) / R
    for at, m, v in ((0, 65, .5), (.14, 69, .5), (.28, 72, .5), (.42, 76, .55), (.62, 79, .7), (.62, 53, .6), (1.0, 77, .35), (1.14, 81, .5), (1.14, 65, .3)):
        f, u = 440 * 2 ** ((m - 69) / 12), np.maximum(0, t - at)
        s += (t >= at) * v * np.minimum(1, u / .004) * np.exp(-u * 2.3) * (np.sin(2 * np.pi * f * u) + .28 * np.sin(4 * np.pi * f * u) * np.exp(-u * 4) + .12 * np.sin(6.02 * np.pi * f * u) * np.exp(-u * 9))
    s *= np.clip((t[-1] - t) / .5, 0, 1)
    return (s / np.abs(s).max() * 19000).astype(int)


# ---------- the tile and the banner ----------
# On a wide TV the Wii Menu keeps pictures in shape, but may set their middles further apart. So everything that has to
# line up is in the middle (x = 0), and games may stand closer together or further apart.
LEANS = [-18, -9, 0, 9, 18]


def wiggle(loop, starts):
    """the stick is pushed left and right: its five pictures take turns. A new one is there before the old one goes."""
    turns = [(0, 2)]
    for at in starts:
        for i, pose in enumerate((1, 0, 1, 2, 3, 4, 3, 2, 1, 0, 1, 2)):
            at += 14 if i and (1, 0, 1, 2, 3, 4, 3, 2, 1, 0, 1, 2)[i - 1] in (0, 4) else 7
            turns.append((at, pose))
    out = {'stick%d' % p: [(0, 255 if p == 2 else 0, 0)] for p in range(5)}
    for i, (at, pose) in enumerate(turns):
        if i:
            out['stick%d' % pose] += [(at, 0, 0), (at + 3, 255, 0)]
            out['stick%d' % turns[i - 1][1]] += [(at + 3, 255, 0), (at + 6, 0, 0)]
    return {k: {ALPHA: v + [(loop, v[-1][1], 0)]} for k, v in out.items()}


def sticks(px, n, x, y):
    return [Pic('stick%d' % p, 'stick%d' % p, x, y + n / 2 - 6 * px / 64, n, n, 255 if p == 2 else 0) for p in range(5)]


WHITE = (255, 255, 255)
icon_tex = {'back.tpl': (column(96, [(0, (252, 253, 254)), (66, (222, 233, 240)), (96, (206, 221, 231))], [(0, 96, 3)]), 6), 'plate.tpl': (plate(50, 3, 9), 6), 'title.tpl': (words('The Arcade', 20, 120, 28, SLATE), 6)}
icon_tex |= {'stick%d.tpl' % i: (stick(50, 36, a), 6) for i, a in enumerate(LEANS)}
FOOT = (32 - 45.5) / 64                            # the stick's foot, from the logo's middle
icon_pics = [Pic('back', 'back', 0, 0, 176, 96), Pic('plate', 'plate', 0, 14, 68, 68), *sticks(50, 36, 0, 14 + 50 * FOOT), Pic('title', 'title', 0, -31, 120, 28)]
ICON_LOOP = 480
icon_anim = wiggle(ICON_LOOP, [150])

GAMES = ['chess', 'block-drop', 'checkers', '2048', 'sproutling', 'cube-assault', 'rocket-rivals']
STEP, CW, CH, UNDER, FLOOR, LOGO = 172, 176, 112, 12, -114, (150, 100)
LOOP, START = STEP * len(GAMES), 110               # the shelf moves one dot a frame, and is back where it began after all the games
# heights are from the top of a picture 464 high: 232 is the middle
ban_tex = {'back.tpl': (column(464, [(0, (253, 254, 255)), (120, (246, 249, 251)), (226, (222, 232, 239)), (226.01, (150, 162, 170)), (229, (172, 183, 190)), (242, (196, 205, 211)), (346, (222, 228, 232)),
                                      (346.01, (206, 211, 214)), (464, (232, 235, 237))], [(0, 226, 3)]), 6),
           'glow.tpl': (glow(64, 32, WHITE, 255), 6), 'plate.tpl': (plate(LOGO[1], 5, 20), 6), 'title.tpl': (words('The Arcade', 72, 408, 80, SLATE, 3), 6),
           'board.tpl': (column(24, [(0, WHITE), (13, (226, 231, 234)), (13.01, (158, 169, 176)), (16, (172, 182, 188)), (16.01, SKY), (20, SKY), (20.01, (190, 198, 203)), (24, (206, 211, 214))]), 6),
           'shine.tpl': (glow(64, 64, WHITE, 235, .45), 6)}
ban_tex |= {'stick%d.tpl' % i: (stick(LOGO[1], 68, a), 6) for i, a in enumerate(LEANS)}
ban_tex |= {g + '.tpl': (cover(g, CW - 32, CH - 20, 7, 7, 9), 6) for g in GAMES}
spots = [i * STEP for i in range(-3, len(GAMES) + 4)]
row = [Pic('game%d' % i, GAMES[(i - 3) % len(GAMES)], x, FLOOR - UNDER + CH / 2, CW, CH) for i, x in enumerate(spots)]
ban_pics = [Pic('back', 'back', 0, 0, 832, 464), Pic('glow', 'glow', 0, 118, 760, 330), Box('shelf', 0, 0, row), Pic('board', 'board', 0, FLOOR - 9, 832, 24),
            Pic('title', 'title', 0, 49, 408, 80), Pic('plate', 'plate', 0, LOGO[0], LOGO[1] + 40, LOGO[1] + 40), *sticks(LOGO[1], 68, 0, LOGO[0] + LOGO[1] * FOOT), Pic('shine', 'shine', -520, 104, 150, 216)]


def hump(x):
    """games rise a little as they pass the middle: height and slope"""
    u = min(1, abs(x) / (STEP * .9))
    return 13 * (1 - u * u * (3 - 2 * u)), (13 * 6 * u * (1 - u) / (STEP * .9)) * (1 if x > 0 else -1)


ban_loop = {'shelf': {X: [(0, 0, -1), (LOOP, -LOOP, -1)]}, 'shine': {X: [(0, -520, 0), (420, -520, 0), (490, 520, 0), (LOOP, 520, 0)]}} | wiggle(LOOP, [150, 760])
ban_start = {'shelf': {X: [(0, 1000, -17), (START, 0, -1)]}, 'shine': {X: [(0, -520, 0), (START, -520, 0)]},
             'title': {ALPHA: [(0, 0, 0), (34, 0, 0), (62, 255, 0), (START, 255, 0)], Y: [(0, 39, 0), (34, 39, 0), (66, 49, 0), (START, 49, 0)]}}
for n, (p, y) in {q.name: (q, q.y) for q in ban_pics if not isinstance(q, Box) and q.name[:5] in ('plate', 'stick')}.items():
    ban_start[n] = {Y: [(0, y + 190, 0), (22, y, -13), (32, y + 22, 0), (42, y, -4), (48, y + 5, 0), (54, y, 0), (START, y, 0)]}
for p, x in zip(row, spots):                       # where each game is at the start, and the frames at which it's on its way past the middle
    keys = sorted({0, LOOP} | {t for t in (x - STEP * .9, x, x + STEP * .9) if 0 < t < LOOP})
    ban_loop[p.name] = {Y: [(t, p.y + hump(x - t)[0], hump(x - t)[1]) for t in keys]}
    ban_start[p.name] = {Y: [(0, p.y, 0), (70, p.y, 0), (START, p.y + hump(x)[0], hump(x)[1])]}


def section(kind, w, h, tex, pics, anims):
    f = {f'arc/timg/{n}': tpl(im, fmt) for n, (im, fmt) in tex.items()}
    f[f'arc/blyt/{kind}.brlyt'] = brlyt(w, h, list(tex), pics)
    for n, (frames, a) in anims.items():
        f[f'arc/anim/{n}.brlan'] = brlan(frames, a)
    return u8(f)


icon = section('icon', 170, 96, icon_tex, icon_pics, {'icon': (ICON_LOOP, icon_anim)})
banner = section('banner', 810, 456, ban_tex, ban_pics, {'banner_Start': (START, ban_start), 'banner_Loop': (LOOP, ban_loop)})
sound = bns(chime())
arc = u8({'meta/icon.bin': imd5(icon), 'meta/banner.bin': imd5(banner), 'meta/sound.bin': imd5(sound)})
imet = bytes(0x40) + b'IMET' + be('6I', 0x600, 3, len(icon), len(banner), len(sound), 1)
for lang in range(10):                             # Japanese, English, German, French, Spanish, Italian, Dutch, Chinese x2, Korean
    imet += 'The Arcade'.encode('utf-16-be').ljust(0x54, b'\0')
imet = imet.ljust(0x5f0, b'\0') + bytes(16)
imet = imet[:0x5f0] + hashlib.md5(imet).digest()
tag = b'TheArcadeWii'.ljust(0x1e, b'\0') + b'\x02\0' + bytes(12) + b'\x01\x01\0\0' + bytes(16)
app = tag + imet + arc
open(OUT, 'wb').write(pad(app, 16))


# ---------- read it all back ----------
def check(app):
    up = lambda f, d, o: struct.unpack_from('>' + f, d, o)
    assert app[0x80:0x84] == b'IMET' and up('I', app, 0x84)[0] == 0x600
    h = app[0x40:0x640]
    assert hashlib.md5(h[:0x5f0] + bytes(16)).digest() == h[0x5f0:], 'IMET hash'

    def unpack(d):
        magic, root, size, start = up('4I', d, 0)
        assert magic == 0x55AA382D and root == 0x20 and start % 32 == 0 and start >= 0x20 + size
        n = up('I', d, root + 8)[0]
        names, files, stack = root + 12 * n, {}, [('', n)]
        assert up('H', d, root)[0] == 0x100
        for i in range(1, n):
            kind, off, a, b = up('HHII', d, root + 12 * i)
            while i >= stack[-1][1]:
                stack.pop()
            name = d[names + off:d.index(b'\0', names + off)].decode()
            if kind:
                assert i < b <= stack[-1][1]
                stack.append((stack[-1][0] + name + '/', b))
            else:
                assert kind == 0 and a % 32 == 0 and a >= start and a + b <= len(d)
                files[stack[-1][0] + name] = d[a:a + b]
        return files

    meta = unpack(app[0x640:])
    sizes = up('3I', app, 0x8c)
    res = {}
    for kind, size in zip(('icon', 'banner', 'sound'), sizes):
        b = meta[f'meta/{kind}.bin']
        assert b[:4] == b'IMD5' and up('I', b, 4)[0] == len(b) - 32 == size and hashlib.md5(b[32:]).digest() == b[16:32], kind
        res[kind] = b[32:]
    s = res['sound']
    size, hlen, nsec, io_, il, do, dl = up('IHHIIII', s, 8)
    assert s[:4] == b'BNS ' and size == len(s) and s[io_:io_ + 4] == b'INFO' and s[do:do + 4] == b'DATA' and do + dl == len(s)
    for kind in ('icon', 'banner'):
        f = unpack(res[kind])
        ly = f[f'arc/blyt/{kind}.brlyt']
        magic, bom, size, hlen, n = up('4sIIHH', ly, 0)
        assert (magic, bom, size, hlen) == (b'RLYT', 0xfeff0008, len(ly), 16)
        at, texs, mats, panes, inside, last, seen = 16, [], [], {}, [], None, []
        for _ in range(n):
            cc, ln = up('4sI', ly, at)
            assert ln % 4 == 0 and at + ln <= len(ly)
            sec = ly[at:at + ln]
            seen.append(cc)
            if cc == b'txl1':
                for i in range(up('H', sec, 8)[0]):
                    o = 12 + up('I', sec, 12 + 8 * i)[0]
                    texs.append(sec[o:sec.index(b'\0', o)].decode())
            elif cc == b'mat1':
                for i in range(up('H', sec, 8)[0]):
                    o = up('I', sec, 12 + 4 * i)[0]
                    assert o + 0x60 <= ln and up('I', sec, o + 0x3c)[0] == 0x00800111
                    t = up('H', sec, o + 0x40)[0]
                    assert t < len(texs)
                    mats.append(t)
            elif cc in (b'pan1', b'pic1'):
                name = sec[12:36].rstrip(b'\0').decode()
                flags, alpha = up('HH', sec, 8)
                assert ln == (128 if cc == b'pic1' else 76) and name not in panes and len(name) < 16 and bool(inside) == (name != 'RootPane')
                assert flags == (0x504 if cc == b'pic1' else 0x104) and alpha % 256 == 0
                tex = None
                if cc == b'pic1':
                    m = up('H', sec, 0x5c)[0]
                    assert m < len(mats) and sec[0x4c:0x5c] == b'\xff' * 16 and up('8f', sec, 0x60) == (0, 0, 1, 0, 0, 1, 1, 1)
                    tex = texs[mats[m]]
                panes[name] = dict(up=list(inside), alpha=alpha // 256, at=up('10f', sec, 36), tex=tex)
                last = name
            elif cc == b'pas1':
                assert panes[last]['tex'] is None
                inside.append(last)
            elif cc == b'pae1':
                inside.pop()
            at += ln
        assert at == len(ly) and not inside and seen[:3] == [b'lyt1', b'txl1', b'mat1'] and seen[-1] == b'grp1' and len(panes) < 64
        assert len(set(texs)) == len(texs) and {'arc/timg/' + t for t in texs} == {n for n in f if n.startswith('arc/timg/')}
        pictures, moves = {}, {}
        for t in texs:
            d = f['arc/timg/' + t]
            hh, ww, fmt, o = up('HHII', d, 0x14)
            assert up('5I', d, 0) == (0x0020AF30, 1, 12, 0x14, 0) and ww % 4 == hh % 4 == 0 and o % 32 == 0 and fmt == 6 and len(d) == o + ww * hh * 4 and max(ww, hh) <= 1024
            q = np.frombuffer(d, np.uint8, offset=o).reshape(hh // 4, ww // 4, 2, 4, 4, 2)          # to pixels again
            q = np.concatenate([q[:, :, 0, ..., 1:], q[:, :, 1], q[:, :, 0, ..., :1]], -1)
            pictures[t] = Image.fromarray(q.swapaxes(1, 2).reshape(hh, ww, 4).copy())
        for name, d in f.items():
            if not name.endswith('.brlan'):
                continue
            magic, bom, size, hlen, n = up('4sIIHH', d, 0)
            assert (magic, bom, size, hlen, n) == (b'RLAN', 0xfeff0008, len(d), 16, 1)
            p = d[16:]
            assert p[:4] == b'pai1' and up('I', p, 4)[0] == len(p)
            frames, flag, cnt, off = up('HHII', p, 8)
            move = moves[name[9:-6]] = {'frames': frames}
            for i in range(cnt):
                so = up('I', p, off + 4 * i)[0]
                who = p[so:so + 20].rstrip(b'\0').decode()
                assert who in panes and who not in move, who
                move[who] = {}
                for j in range(p[so + 20]):
                    co = so + up('I', p, so + 24 + 4 * j)[0]
                    assert p[co:co + 4] in (b'RLPA', b'RLVC')
                    for k in range(p[co + 4]):
                        eo = co + up('I', p, co + 8 + 4 * k)[0]
                        t, typ, nk, _, ko = up('HHHHI', p, eo)
                        keys = [up('fff', p, eo + ko + 12 * q) for q in range(nk)]
                        assert t == 16 and p[co:co + 4] == b'RLVC' or t in (0, 1) and p[co:co + 4] == b'RLPA'        # alpha, x and y
                        assert typ == 0x200 and nk and eo + ko + 12 * nk <= len(p)
                        assert all(a[0] < b[0] for a, b in zip(keys, keys[1:])) and 0 <= keys[0][0] and keys[-1][0] == frames, (who, keys)
                        move[who][t] = keys
        res[kind] = panes, pictures, moves
        for a, b in (('banner_Start', 'banner_Loop'), ('banner_Loop', 'banner_Loop')) if kind == 'banner' else (('icon', 'icon'),):
            one, two = (draw(res[kind], n, t, 405 if kind == 'banner' else 85, 228 if kind == 'banner' else 48, 1) for n, t in ((a, moves[a]['frames']), (b, 0)))
            assert np.abs(np.asarray(one, int) - np.asarray(two, int)).max() <= 3, (a, b, 'jumps')
    return res


def track(keys, t):
    """what the Wii makes of keys: a curve through each, with its slope"""
    if t >= keys[-1][0]:
        return keys[-1][1]
    for (a, v, m), (b, w, n) in zip(keys, keys[1:]):
        if a <= t < b:
            d = b - a
            u = (t - a) / d
            return v + (w - v) * u * u * (3 - 2 * u) + d * u * (1 - u) * (m * (1 - u) - n * u)
    return keys[0][1]


def draw(section, name, t, half, tall, k, spread=1, squash=1):
    """a picture of the section at a frame of one of its animations, from what's in the file"""
    panes, pictures, moves = section
    im, m = Image.new('RGBA', (round(half * 2 * k), tall * 2 * k), (0, 0, 0, 255)), moves[name]
    val = lambda n, what, v: track(m[n][what], t) if what in m.get(n, {}) else v
    for n, p in panes.items():
        al = val(n, 16, p['alpha'])
        if p['tex'] is None or al <= 0:
            continue
        x, y = (sum(val(q, i, panes[q]['at'][i]) for q in [*p['up'], n]) for i in (0, 1))
        w, h = p['at'][8:]
        x0, y0, w, h = (half + x * spread - w * squash / 2) * k, (tall - y - h / 2) * k, w * squash * k, h * k
        if x0 > im.width or x0 + w < 0 or y0 > im.height or y0 + h < 0:
            continue
        src = pictures[p['tex']]
        lay = src.transform(im.size, Image.AFFINE, (src.width / w, 0, -x0 * src.width / w, 0, src.height / h, -y0 * src.height / h), Image.BILINEAR)
        if al < 255:
            lay.putalpha(lay.getchannel('A').point(lambda v: v * al / 255))
        im = Image.alpha_composite(im, lay)
    return im.convert('RGB')


res = check(open(OUT, 'rb').read())
print('channel tile: %d KB (banner %d, tile %d, sound %d), all checks passed' % (len(app) // 1024, len(banner) // 1024, len(icon) // 1024, len(sound) // 1024))

if len(sys.argv) > 3:                              # roughly what the Wii Menu will draw
    draw(res['banner'], 'banner_Loop', 86, 405, 228, 2).save(sys.argv[3] + '-banner.png')
    draw(res['icon'], 'icon', 0, 85, 48, 2).save(sys.argv[3] + '-icon.png')
