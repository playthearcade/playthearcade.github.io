#!/usr/bin/env python3
"""Makes content 0 of the channel: what the Wii Menu shows. A tile (icon), a big banner and a sound.

The layout and animation files follow the ones the Homebrew Channel builds (github.com/fail0verflow/hbc), which are known
to work on real Wiis; the pictures and the sound are our own. Everything is read back and checked afterwards, because a
broken banner can stop the Wii Menu from starting.
usage: banner.py <assets dir> <output .app> [preview .png prefix]
"""
import hashlib, io, math, os, struct, sys
import numpy as np
from fontTools.ttLib import TTFont
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

SRC, OUT = sys.argv[1], sys.argv[2]
be = lambda f, *a: struct.pack('>' + f, *a)
pad = lambda b, n: b + bytes(-len(b) % n)


# ---------- pictures ----------
def font(weight, px):
    f = TTFont(os.path.join(SRC, 'fonts', f'm-plus-rounded-1c-latin-{weight}-normal.woff'))
    f.flavor = None
    b = io.BytesIO()
    f.save(b)
    b.seek(0)
    return ImageFont.truetype(b, px)


def logo(px):
    k = px * 4 / 64
    im = Image.new('RGBA', (px * 4, px * 4), (255, 90, 44, 0))
    d = ImageDraw.Draw(im)
    box = lambda x, y, w, h: [x * k, y * k, (x + w) * k - 1, (y + h) * k - 1]
    d.rounded_rectangle(box(0, 0, 64, 64), 15 * k, (255, 90, 44, 255))
    d.rounded_rectangle(box(14, 42, 36, 9), 4.5 * k, (26, 7, 0, 255))
    d.rounded_rectangle(box(29.5, 24, 5, 20), 2.5 * k, (26, 7, 0, 255))
    d.ellipse(box(24, 12.5, 16, 16), (26, 7, 0, 255))
    d.ellipse(box(26.8, 15.4, 4.8, 4.8), (150, 54, 26, 255))
    return im.resize((px, px), Image.LANCZOS)


def words(s, px, w, h, colour):
    f = font(800, px)
    im = Image.new('RGBA', (w, h), colour + (0,))
    ImageDraw.Draw(im).text((w / 2, h / 2), s, colour + (255,), font=f, anchor='mm')
    return im


def cover(name, w, h, r):
    """a game's picture in the Wii Menu's rounded grey frame"""
    im = Image.new('RGBA', (w * 3, h * 3), (185, 193, 198, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([0, 0, w * 3 - 1, h * 3 - 1], r * 3, (185, 193, 198, 255))
    t = Image.open(os.path.join(SRC, 'thumbs', name + '.png')).convert('RGBA').resize((w * 3 - 24, h * 3 - 24), Image.LANCZOS)
    m = Image.new('L', t.size, 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, t.width - 1, t.height - 1], (r - 4) * 3, 255)
    im.paste(t, (12, 12), m)
    return im.resize((w, h), Image.LANCZOS)


def back(w, h):
    a = np.zeros((h, w, 3), np.uint8)
    a[:] = (237, 239, 240)
    a[np.arange(h) % 8 < 4] = (246, 248, 249)
    return Image.fromarray(a).convert('RGBA')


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
    def __init__(s, name, mat, x, y, w, h, alpha=255, colours=(0xffffffff,) * 4, uv=(0, 0, 1, 1), flags=0x504):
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
    sec.append(b'pan1' + be('I', 76) + pane('pan1', 'RootPane', 0, 0, w, h, 255, 0x104))
    sec.append(b'pas1' + be('I', 8))
    for p in pics:
        a, b, c, d = p.uv
        sec.append(b'pic1' + be('I', 128) + pane('pic1', p.name, p.x, p.y, p.w, p.h, p.alpha, p.flags) + be('4IHH8f', *p.colours, p.mat, 0x100, a, b, c, b, a, d, c, d))
    sec.append(b'pae1' + be('I', 8))
    sec.append(b'grp1' + be('I16sHH', 28, b'RootGroup', 0, 0))
    body = b''.join(sec)
    return b'RLYT' + be('IIHH', 0xfeff0008, len(body) + 16, 16, len(sec)) + body


X, Y, SX, SY, ALPHA = (b'RLPA', 0), (b'RLPA', 1), (b'RLPA', 6), (b'RLPA', 7), (b'RLVC', 16)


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
LOOP = 480
bob = lambda y, a, n=LOOP: [(0, y, 0), (n / 4, y + a, 0), (n / 2, y, 0), (3 * n / 4, y - a, 0), (n, y, 0)]
GAMES = ['chess', 'block-drop', 'checkers', '2048', 'cube-assault', 'sproutling']

icon_tex = {'back.tpl': (back(176, 96), 4), 'logo.tpl': (logo(64), 6), 'title.tpl': (words('The Arcade', 25, 144, 32, (77, 88, 98)), 6)}
icon_pics = [Pic('back', 0, 0, 0, 176, 96), Pic('logo', 1, 0, 12, 52, 52), Pic('title', 2, 0, -31, 144, 32)]
icon_anim = {'logo': {Y: bob(12, 2)}}

ban_tex = {'back.tpl': (back(408, 232), 4), 'logo.tpl': (logo(128), 6), 'title.tpl': (words('The Arcade', 74, 420, 92, (77, 88, 98)), 6)}
ban_pics = [Pic('back', 0, 0, 0, 832, 464), Pic('board', 3, 0, -129, 832, 16, colours=(0xffffffff, 0xffffffff, 0xe3e8eaff, 0xe3e8eaff)),
            Pic('edge', 3, 0, -139, 832, 4, colours=(0xaab3b8ff,) * 4), Pic('logo', 1, -208, 92, 124, 124), Pic('title', 2, 74, 92, 420, 92)]
ban_tex['white.tpl'] = (Image.new('RGBA', (8, 8), (255, 255, 255, 255)), 4)
ban_start = {'logo': {ALPHA: [(0, 0, 0), (24, 255, 0)], SX: [(0, .6, 0), (30, 1.06, 0), (44, 1, 0)], SY: [(0, .6, 0), (30, 1.06, 0), (44, 1, 0)]}, 'title': {ALPHA: [(0, 0, 0), (20, 0, 0), (50, 255, 0)]}}
ban_loop = {'logo': {Y: bob(92, 4)}}
for i, g in enumerate(GAMES):
    x = -250 + i * 100                         # all inside a 4:3 TV's picture too
    ban_tex[g + '.tpl'] = (cover(g, 128, 76, 12), 6)
    ban_pics.append(Pic('game%d' % i, 4 + i, x, -90, 94, 56))
    a = 40 + i * 8
    ban_start['game%d' % i] = {Y: [(0, 330, 0), (a, 330, 0), (a + 26, -90, 0), (a + 34, -82, 0), (a + 42, -90, 0)]}
    ban_loop['game%d' % i] = {Y: [(0, -90, 0)] + ([(40 + i * 60, -90, 0), (54 + i * 60, -78, 0), (68 + i * 60, -90, 0)]) + [(LOOP, -90, 0)]}
START = 130
for a in ban_start.values():                       # every track ends where the loop begins
    for k in a.values():
        k.append((START, k[-1][1], 0))


def section(kind, w, h, tex, pics, anims):
    f = {f'arc/timg/{n}': tpl(im, fmt) for n, (im, fmt) in tex.items()}
    f[f'arc/blyt/{kind}.brlyt'] = brlyt(w, h, list(tex), pics)
    for n, (frames, a) in anims.items():
        f[f'arc/anim/{n}.brlan'] = brlan(frames, a)
    return u8(f)


icon = section('icon', 170, 96, icon_tex, icon_pics, {'icon': (LOOP, icon_anim)})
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
        at, texs, mats, pics, depth, seen = 16, [], [], {}, 0, []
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
            elif cc == b'pic1':
                assert depth == 1 and ln == 128
                name = sec[12:36].rstrip(b'\0').decode()
                m = up('H', sec, 0x5c)[0]
                assert m < len(mats) and len(name) < 16
                pics[name] = (up('H', sec, 10)[0] / 256, up('10f', sec, 36), up('4I', sec, 0x4c), texs[mats[m]])
            depth += (cc == b'pas1') - (cc == b'pae1')
            at += ln
        assert at == len(ly) and depth == 0 and seen[:3] == [b'lyt1', b'txl1', b'mat1'] and seen[-1] == b'grp1'
        for t in texs:
            d = f['arc/timg/' + t]
            hh, ww, fmt, o = up('HHII', d, 0x14)
            assert up('5I', d, 0) == (0x0020AF30, 1, 12, 0x14, 0) and ww % 4 == hh % 4 == 0 and o % 32 == 0 and len(d) == o + ww * hh * (4 if fmt == 6 else 2)
        for name, d in f.items():
            if not name.endswith('.brlan'):
                continue
            magic, bom, size, hlen, n = up('4sIIHH', d, 0)
            assert (magic, bom, size, hlen, n) == (b'RLAN', 0xfeff0008, len(d), 16, 1)
            p = d[16:]
            assert p[:4] == b'pai1' and up('I', p, 4)[0] == len(p)
            frames, flag, cnt, off = up('HHII', p, 8)
            for i in range(cnt):
                so = up('I', p, off + 4 * i)[0]
                who = p[so:so + 20].rstrip(b'\0').decode()
                assert who in pics, who
                for j in range(p[so + 20]):
                    co = so + up('I', p, so + 24 + 4 * j)[0]
                    assert p[co:co + 4] in (b'RLPA', b'RLVC')
                    for k in range(p[co + 4]):
                        eo = co + up('I', p, co + 8 + 4 * k)[0]
                        t, typ, nk, _, ko = up('HHHHI', p, eo)
                        keys = [up('fff', p, eo + ko + 12 * q) for q in range(nk)]
                        assert typ == 0x200 and nk and eo + ko + 12 * nk <= len(p)
                        assert all(a[0] < b[0] for a, b in zip(keys, keys[1:])) and 0 <= keys[0][0] and keys[-1][0] <= frames, (who, keys)
    return res


res = check(open(OUT, 'rb').read())
print('channel tile: %d KB, all checks passed' % (len(app) // 1024))

if len(sys.argv) > 3:                              # roughly what the Wii Menu will draw
    for kind, w, h, tex, pics, anim, fr in (('icon', 170, 96, icon_tex, icon_pics, icon_anim, 0), ('banner', 810, 456, ban_tex, ban_pics, ban_loop, 54)):
        k = 2
        im = Image.new('RGBA', (w * k, h * k))
        names = list(tex)
        for p in pics:
            t = tex[names[p.mat]][0].convert('RGBA').resize((int(p.w * k), int(p.h * k)), Image.BICUBIC)
            if p.colours[0] != 0xffffffff:
                t = ImageChops.multiply(t, Image.new('RGBA', t.size, tuple(p.colours[0].to_bytes(4, 'big'))))
            y = p.y
            for key, v in anim.get(p.name, {}).items():
                if key == Y:
                    y = next((b for a, b, _ in reversed(v) if a <= fr), y)
            im.alpha_composite(Image.new('RGBA', im.size), (0, 0))
            layer = Image.new('RGBA', im.size)
            layer.paste(t, (int((w / 2 + p.x - p.w / 2) * k), int((h / 2 - y - p.h / 2) * k)))
            im = Image.alpha_composite(im, layer)
        im.convert('RGB').save(f'{sys.argv[3]}-{kind}.png')
