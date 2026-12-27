#!/usr/bin/env python3
"""Independent PNG decoder (stdlib only) verifying test_wifi.c fixtures.

Expected pixels are derived from the fixtures in test_wifi.c:
  test_8bpp.png : 5x3, palette[i] = (i, 255-i, (i*7)&0xff), indices
                  row0: 1 2 3 4 5 ; row1: 10 11 12 13 14 ; row2: 0 0 0 0 0
  test_4bpp.png : 5x3, same palette, packed 0x12,0x34,0x50 / 0xAB,0xCD,0xEF / 0x01,0x23,0x45
                  -> indices 1,2,3,4,5 / 10,11,12,13,14 / 0,1,2,3,4
  test_16bpp.png: 2x1 RGB: (0x11,0x22,0x33) and (0,0,0)
"""
import struct, sys, zlib

def decode(path):
    data = open(path, 'rb').read()
    assert data[:8] == b'\x89PNG\r\n\x1a\n', path
    pos, idat, plte, ihdr = 8, b'', None, None
    while pos < len(data):
        ln, typ = struct.unpack('>I4s', data[pos:pos+8]); pos += 8
        chunk = data[pos:pos+ln]; pos += ln + 4
        if typ == b'IHDR': ihdr = struct.unpack('>IIBBBBB', chunk)
        elif typ == b'PLTE': plte = [tuple(chunk[i:i+3]) for i in range(0, len(chunk), 3)]
        elif typ == b'IDAT': idat += chunk
        elif typ == b'IEND': break
    w, h, depth, ctype = ihdr[0], ihdr[1], ihdr[2], ihdr[3]
    assert depth == 8, (path, depth)
    raw = zlib.decompress(idat)
    ch = 1 if ctype == 3 else 3
    stride = w * ch
    rows, prev, off = [], bytearray(stride), 0
    for _ in range(h):
        f = raw[off]; off += 1
        line = bytearray(raw[off:off+stride]); off += stride
        for i in range(stride):
            a = line[i-ch] if i >= ch else 0
            b = prev[i]
            c = prev[i-ch] if i >= ch else 0
            if f == 1: line[i] = (line[i] + a) & 0xff
            elif f == 2: line[i] = (line[i] + b) & 0xff
            elif f == 3: line[i] = (line[i] + (a + b) // 2) & 0xff
            elif f == 4:
                p = a + b - c; pa, pb, pc = abs(p-a), abs(p-b), abs(p-c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 0xff
        rows.append(bytes(line)); prev = line
    if ctype == 3:
        return w, h, [[plte[rows[y][x]] for x in range(w)] for y in range(h)]
    return w, h, [[tuple(rows[y][x*3:x*3+3]) for x in range(w)] for y in range(h)]

def pal(i): return (i, 255 - i, (i * 7) & 0xff)

def main(d):
    w, h, px = decode(f'{d}/test_8bpp.png')
    assert (w, h) == (5, 3), (w, h)
    assert px[0] == [pal(i) for i in (1, 2, 3, 4, 5)], px[0]
    assert px[1] == [pal(i) for i in (10, 11, 12, 13, 14)], px[1]
    assert px[2] == [pal(0)] * 5, px[2]
    w, h, px = decode(f'{d}/test_4bpp.png')
    assert (w, h) == (5, 3)
    assert px[0] == [pal(i) for i in (1, 2, 3, 4, 5)], px[0]
    assert px[1] == [pal(i) for i in (10, 11, 12, 13, 14)], px[1]
    assert px[2] == [pal(i) for i in (0, 1, 2, 3, 4)], px[2]
    w, h, px = decode(f'{d}/test_16bpp.png')
    assert (w, h) == (2, 1) and px[0] == [(0x11, 0x22, 0x33), (0, 0, 0)], px
    print('PNG pixel verification passed (8bpp odd pitch, 4bpp packed, 16bpp ARGB4444)')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else '.')
