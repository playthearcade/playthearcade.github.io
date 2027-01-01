"""The pointer: a white glove with the player's number on its back, drawn from a distance field so it stays smooth.

hand(n) -> the picture for player n (1 to 4), shadow() -> its soft shadow. Both are SIZE pixels for UNITS screen units,
with the fingertip at TIP.
"""
import io, os
import numpy as np
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont, ImageFilter

SIZE, UNITS, TIP = (64, 80), (64, 80), (27.0, 7.0)
K = 12                                      # drawn this many times bigger, then shrunk
COLOURS = [(20, 148, 224), (226, 52, 60), (40, 168, 72), (236, 168, 0)]      # blue, red, green, yellow

yy, xx = np.mgrid[0:UNITS[1] * K, 0:UNITS[0] * K] / K + 0.5 / K


def capsule(x0, y0, x1, y1, r0, r1=None):
    """Distance to a line with round ends, r0 thick at the start and r1 at the end."""
    r1 = r0 if r1 is None else r1
    dx, dy = x1 - x0, y1 - y0
    t = np.clip(((xx - x0) * dx + (yy - y0) * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(xx - x0 - t * dx, yy - y0 - t * dy) - (r0 + (r1 - r0) * t)


def blob(x0, y0, x1, y1, r):
    qx, qy = abs(xx - (x0 + x1) / 2) - (x1 - x0) / 2 + r, abs(yy - (y0 + y1) / 2) - (y1 - y0) / 2 + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def join(a, b, k):
    """Both shapes, with the corner between them filled in softly."""
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


finger = capsule(27, 13.2, 27, 44, 5.2, 5.6)
knuckles = [capsule(36.2, 34.4, 36.2, 46, 4.9), capsule(44.6, 36.2, 44.6, 48, 4.7), capsule(52, 39.4, 51.4, 50, 4.1)]
thumb = capsule(12.6, 39.6, 24, 54, 4.6, 6.4)
palm = join(blob(21.4, 38, 55.4, 62, 10), capsule(33, 58, 44, 58, 9.5), 4)
wrist = blob(28.4, 56, 49.4, 72.4, 4.5)
body = join(join(join(palm, finger, 2.5), thumb, 5), wrist, 4)
for k in knuckles:
    body = join(body, k, 0.8)


def cover(d):
    return np.clip(0.5 - d * K, 0, 1)


def shrink(a):
    return Image.fromarray(a.round().astype(np.uint8)).resize(SIZE, Image.LANCZOS)


def hand(n, fonts):
    ink = np.array(COLOURS[n - 1], float)
    white = np.array([255, 255, 255.0])
    # white in the middle, a little of the player's colour towards the lower right edge, like a soft light from above
    edge = np.clip(1 + body / 7, 0, 1) ** 2
    side = np.clip(0.5 + ((xx - 32) / 40 + (yy - 40) / 70) * 0.6, 0.12, 1)
    shade = (edge * side * 0.42)[..., None]
    rgb = white * (1 - shade) + (ink * 0.75 + white * 0.25) * shade
    # the creases between the folded fingers
    lines = np.full(xx.shape, 99.0)
    for x, y0, y1 in ((31.9, 35, 45), (40.6, 35, 45.4), (48.4, 38.4, 47)):
        lines = np.minimum(lines, capsule(x, y0, x, y1, 0.95, 0.35))
    c = cover(lines)[..., None] * 0.85
    rgb = rgb * (1 - c) + ink * c
    # the number on its back
    f = TTFont(os.path.join(fonts, 'm-plus-rounded-1c-latin-800-normal.woff'))
    f.flavor = None
    buf = io.BytesIO()
    f.save(buf)
    num = Image.new('L', (xx.shape[1], xx.shape[0]))
    ImageDraw.Draw(num).text((38.6 * K, 57.6 * K), str(n), 255, font=ImageFont.truetype(io.BytesIO(buf.getvalue()), int(17 * K)), anchor='mm')
    c = np.asarray(num)[..., None] / 255
    rgb = rgb * (1 - c) + ink * c
    # the outline
    c = cover(body)[..., None]
    rgb = rgb * c + ink * (1 - c)
    a = cover(body - 1.9) * 255
    pre = np.dstack([rgb * a[..., None] / 255, a])             # shrink with the alpha multiplied in, or the rim goes dark
    small = np.dstack([np.asarray(shrink(pre[..., i])) for i in range(4)]).astype(float)
    al = small[..., 3:]
    out = np.where(al > 0, small[..., :3] * 255 / np.maximum(al, 1), ink)
    return Image.fromarray(np.dstack([np.clip(out, 0, 255), al[..., 0]]).round().astype(np.uint8), 'RGBA')


def shadow():
    return shrink(cover(body - 1.9) * 255).filter(ImageFilter.GaussianBlur(1.8))


if __name__ == '__main__':                  # hand.py <fonts dir> <out.png>: a look at all four
    import sys
    sheet = Image.new('RGBA', (SIZE[0] * 4, SIZE[1]), (232, 236, 239, 255))
    for i in range(4):
        black = Image.new('RGBA', SIZE)
        black.putalpha(shadow().point(lambda v: v * 0.42))
        sheet.alpha_composite(black, (i * SIZE[0] + 4, 5))
        sheet.alpha_composite(hand(i + 1, sys.argv[1]), (i * SIZE[0], 0))
    sheet.save(sys.argv[2])
