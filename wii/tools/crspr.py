# crspr.py <in> <out>: turns crart.cjs's pairs of sheets (team blue, team red) into <name>.spr: one picture of 256 colours and
# two palettes for it (RGB5A3, as the Wii reads them), so a unit's two teams share their pixels.
import glob, json, os, struct, sys
import numpy as np
from PIL import Image

def rgb5a3(c):                                     # c: n x 4, 0..255
    r, g, b, a = (c[..., i].astype(np.uint32) for i in range(4))
    return np.where(a >= 240, 0x8000 | (r >> 3) << 10 | (g >> 3) << 5 | b >> 3, (a >> 5) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | b >> 4).astype('>u2')

def shared(px, n):                                 # px: pixels x 8 -> n colours that suit both sheets, and which one each pixel gets
    u, at, cnt = np.unique(px, axis=0, return_inverse=True, return_counts=True)
    at = at.ravel()
    if len(u) <= n:
        return u, at
    f = u.astype(np.float32).copy(); w = cnt.astype(np.float32)
    f[:, :3] *= f[:, 3:4] / 255; f[:, 4:7] *= f[:, 7:8] / 255     # what's nearly see-through matters less
    boxes = [np.arange(len(u))]                    # median cut, then a few rounds of k-means
    while len(boxes) < n:
        k = max(range(len(boxes)), key=lambda i: 0 if len(boxes[i]) < 2 else float((f[boxes[i]].var(0) * w[boxes[i]].sum() ** .6).max()))
        b = boxes.pop(k); d = f[b].var(0).argmax(); o = b[f[b][:, d].argsort()]; c = np.cumsum(w[o]); m = min(max(1, int(np.searchsorted(c, c[-1] / 2))), len(o) - 1)
        boxes += [o[:m], o[m:]]
    cen = np.stack([(f[b] * w[b, None]).sum(0) / w[b].sum() for b in boxes])
    for _ in range(12):
        who = np.concatenate([((f[i:i + 2048, None] - cen[None]) ** 2).sum(2).argmin(1) for i in range(0, len(f), 2048)])
        for k in range(n):
            m = who == k
            if m.any(): cen[k] = (f[m] * w[m, None]).sum(0) / w[m].sum()
    for a, b in ((0, 3), (4, 7)):
        cen[:, a:a + 3] *= 255 / np.maximum(cen[:, b:b + 1], 1)
    return np.clip(np.round(cen), 0, 255).astype(np.uint8), who[at]

src, out = sys.argv[1:3]; total = 0
for f in sorted(glob.glob(src + '/*.json')):
    n = os.path.basename(f)[:-5]; u = json.load(open(f)); a, b = (np.asarray(Image.open(f'{src}/{n}.{k}.png').convert('RGBA')) for k in (0, 1))
    px = np.concatenate([a, b], 2).reshape(-1, 8).copy(); px[px[:, 3] == 0, :4] = 0; px[px[:, 7] == 0, 4:] = 0
    pal, at = shared(px, 256); pal = np.concatenate([pal, np.zeros((256 - len(pal), 8), np.uint8)]); w, h = u['w'], u['h']
    tiles = at.reshape(h, w).astype(np.uint8).reshape(h // 4, 4, w // 8, 8).transpose(0, 2, 1, 3).tobytes()
    head = struct.pack('>4sHHBBBBfH', b'SPR1', w, h, u['n'], u['ns'], u['na'], u['src'], u['speed'], len(u['R']))
    fr = b''.join(struct.pack('>6h', *(int(round(v)) for v in r)) for r in u['R'])
    d = head + bytes(32 - len(head)) + fr; d += bytes(-len(d) % 32) + rgb5a3(pal[:, :4]).tobytes() + rgb5a3(pal[:, 4:]).tobytes() + tiles
    open(f'{out}/{n}.spr', 'wb').write(d); total += len(d)
print('sheets', len(glob.glob(src + '/*.json')), total // 1024, 'KB')
# a smooth disc, and one that fades to its edge, for shadows and ellipses of any shape
y, x = np.mgrid[:64, :64] - 31.5; d = np.hypot(x, y)
Image.fromarray((np.clip(31.5 - d, 0, 1) * 255).astype(np.uint8)).save(out + '/disc.i8.png')
f = d / 31.5; Image.fromarray((np.where(f < .55, 1 - f / .55 * .25, np.clip((1 - f) / .45, 0, 1) * .75) * 255).astype(np.uint8)).save(out + '/soft.i8.png')
