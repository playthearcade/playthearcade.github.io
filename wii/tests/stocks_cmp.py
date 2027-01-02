# stocks_cmp.py a b: the same games from both, where money may differ by a rounding error (sums are added in another order)
import struct, sys
n = bad = 0
def num(x): return struct.unpack('>d', bytes.fromhex(x))[0] if len(x) == 16 and all(c in '0123456789abcdef' for c in x) else None
for a, b in zip(open(sys.argv[1]), open(sys.argv[2]), strict=True):
    n += 1
    if a == b: continue
    sep = '|' if '|' in a else ' '
    A, B = a.rstrip('\n').split(sep), b.rstrip('\n').split(sep)
    for i, (x, y) in enumerate(zip(A, B)):
        p, q = num(x), num(y)
        if x != y and x.rstrip('\x01') != y.rstrip('\x01') and not (p is not None and q is not None and abs(p - q) <= (.0101 if i in (13, 14) else 1e-9 * max(1, abs(p)))):
            bad += 1
            if bad < 6: print('line', n, A[:2], i, x if p is None else p, '|', y if q is None else q)
print(n, 'days compared,', bad, 'differences'); sys.exit(bad > 0)
