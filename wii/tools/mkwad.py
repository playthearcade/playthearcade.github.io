#!/usr/bin/env python3
"""Packs the channel into a WAD: content 0 is the tile and banner, content 1 the program.
usage: mkwad.py <certs.bin> <banner.app> <boot.dol> <out.wad> [version]
Needs pycryptodome, and libWiiPy for the Wii's common key and to read the result back."""
import hashlib, struct, sys
import libWiiPy
from Crypto.Cipher import AES

certs, banner, dol, out = sys.argv[1:5]
VERSION = int(sys.argv[5]) if len(sys.argv) > 5 else 1
TID, IOS = bytes.fromhex('0001000141524358'[:8]) + b'ARCZ', 58
be = lambda f, *a: struct.pack('>' + f, *a)
pad = lambda b, n: b + bytes(-len(b) % n)
key = hashlib.md5(b'The Arcade').digest()                      # no secret: it only has to be in the ticket
contents = [open(banner, 'rb').read(), open(dol, 'rb').read()]


def fakesign(b, at):
    """a homebrew title has no real signature: the signature is zero and the hash is made to start with zero too"""
    for n in range(65536):
        t = b[:at] + be('H', n) + b[at + 2:]
        if hashlib.sha1(t[0x140:]).digest()[0] == 0:
            return t
    raise SystemExit('could not fakesign')


sig = be('I', 0x10001) + bytes(256 + 60)
common = libWiiPy.title.get_common_key(0)
tik = sig + b'Root-CA00000001-XS00000003'.ljust(64, b'\0') + bytes(60) + bytes(3)
tik += AES.new(common, AES.MODE_CBC, TID + bytes(8)).encrypt(key) + bytes(1) + be('Q', 0x0001000141524331) + bytes(4) + TID
tik += be('HH', 0xffff, VERSION) + bytes(8) + bytes(2) + bytes(48) + b'\xff' * 64 + bytes(2) + bytes(64)
assert len(tik) == 0x2a4, hex(len(tik))
tik = fakesign(tik, 0x1f2 + 8)

tmd = sig + b'Root-CA00000001-CP00000004'.ljust(64, b'\0') + bytes(4) + be('Q', 0x0000000100000000 | IOS) + TID + be('I', 1) + b'AR'
tmd += bytes(2) + be('H', 3) + bytes(16) + bytes(12) + bytes(12) + bytes(18) + be('I', 0) + be('HHHH', VERSION, len(contents), 1, 0)
assert len(tmd) == 0x1e4, hex(len(tmd))
for i, c in enumerate(contents):
    tmd += be('IHHQ', i, i, 1, len(c)) + hashlib.sha1(c).digest()
tmd = fakesign(tmd, 0x1e2)

data = b''.join(pad(AES.new(key, AES.MODE_CBC, be('H', i) + bytes(14)).encrypt(pad(c, 16)), 64) for i, c in enumerate(contents))
cert = open(certs, 'rb').read()
head = be('I4sIIIIII', 0x20, b'Is\0\0', len(cert), 0, len(tik), len(tmd), len(data), 0)
wad = b''.join(pad(p, 64) for p in (head, cert, tik, tmd, data))
open(out, 'wb').write(wad)

# read it back with another program's code
t = libWiiPy.title.Title()
t.load_wad(wad)
assert t.tmd.title_id == TID.hex() and t.tmd.boot_index == 1 and t.tmd.ios_tid == '00000001%08x' % IOS
assert t.get_is_fakesigned()
for i, c in enumerate(contents):
    assert t.get_content_by_index(i) == c
print('wad: %s %s v%d, %d KB, reads back correctly' % (TID[:4].hex(), TID[4:].decode(), VERSION, len(wad) // 1024))
