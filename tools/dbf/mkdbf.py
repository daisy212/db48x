#!/usr/bin/env python3
# ****************************************************************************
#  mkdbf.py                                                      DB48X project
# ****************************************************************************
#
#   File Description:
#
#     FogSans fonts for the DBxxxx file system: /fonts/FogNN.dbf, NN = line
#     height in pixels, loaded at run time by src/dmcp/dbx_fonts.cc.
#
#     Each font is rendered by tools/ttf2font from fonts/FogSans-ddd.ttf, then
#     stored with a 16-byte header (little endian):
#       0   4  magic "DBXF"
#       4   1  version (1)
#       5   1  line height (pixels)
#       6   2  reserved (0)
#       8   4  size N of the object
#       12  4  CRC32 (zlib) of the object
#       16  N  db48x sparse_font object; its first two bytes (LEB128 id) are
#              0x00 0x00, the loader writes ID_sparse_font there
#
#   Usage:
#     mkdbf.py <ttf2font> <ttf> <outdir> [heights...]    generate .dbf files
#     mkdbf.py --search <ttf2font> <ttf> <heights...>    find -s / -S / -y
#
# ****************************************************************************

import os
import re
import struct
import subprocess
import sys
import tempfile
import zlib

# ttf2font parameters per line height: (-s size, -S height %, -y offset)
# Size s ~ 0.875 * NN, -S adjusted for exactly NN pixels, -y chosen so that
# the bottom of 'g' falls on the last row (descenders not cut). --search
# recomputes them.
PARAMS = {
    15: (13, 84, -2),  16: (14, 80, -3),  17: (15, 81, -3),  18: (16, 82, -3),
    19: (17, 80, -3),  20: (18, 80, -4),  21: (18, 84, -3),  22: (19, 82, -3),
    23: (20, 83, -3),  24: (21, 80, -4),  25: (22, 81, -4),  26: (23, 80, -5),
    27: (24, 80, -5),  28: (24, 83, -4),  29: (25, 83, -4),  30: (26, 82, -4),
    31: (27, 82, -5),  32: (28, 80, -6),  33: (29, 81, -6),  34: (30, 80, -6),
    35: (31, 80, -6),  36: (32, 80, -7),  37: (32, 83, -6),  38: (33, 81, -6),
    39: (34, 82, -6),  40: (35, 80, -7),  41: (36, 81, -7),  42: (37, 80, -7),
    43: (38, 80, -8),  44: (38, 82, -7),  45: (39, 81, -7),  46: (40, 81, -7),
    47: (41, 82, -7),  48: (42, 80, -8),  49: (43, 81, -9),  50: (44, 80, -9),
    54: (47, 81, -9),
}


def leb128(data, i):
    # Decode one LEB128 value at data[i], return (value, next index)
    value = 0
    shift = 0
    while True:
        c = data[i]
        i += 1
        value |= (c & 0x7F) << shift
        shift += 7
        if not c & 0x80:
            return value, i


def font_bytes(cc):
    # Bytes of the sparse font in a ttf2font .cc file, id bytes as 0x00 0x00
    text = open(cc).read()
    start = text.index('_sparse_font_data[')
    body = text[text.index('{', start) + 1:]
    body = re.sub(r'byte\(.*?\)\s*\|\s*0x80,\s*byte\(.*?>>\s*7\)',
                  '0x00, 0x00', body, count=1)
    body = body[:body.index('}')]
    return bytes(int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]+', body))


def glyphs(data):
    # Line height and glyphs {code: (x, y, w, h, advance)} of a sparse font
    i = 2
    _, i = leb128(data, i)              # object size
    height, i = leb128(data, i)
    out = {}
    while True:
        first, i = leb128(data, i)
        count, i = leb128(data, i)
        if first == 0 and count == 0:
            return height, out
        for k in range(count):
            x, i = leb128(data, i)
            y, i = leb128(data, i)
            w, i = leb128(data, i)
            h, i = leb128(data, i)
            a, i = leb128(data, i)
            i += (w * h + 7) // 8
            out[first + k] = (x, y, w, h, a)


def render(ttf2font, ttf, nn, s, S, y, tmp):
    # Run ttf2font, return the font bytes
    cc = os.path.join(tmp, f'Fog{nn}Font.cc')
    subprocess.run([ttf2font, '-p', '-s', str(s), '-S', str(S), '-y', str(y),
                    f'Fog{nn}Font', ttf, cc],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                   check=True)
    return font_bytes(cc)


def search(ttf2font, ttf, nn, tmp):
    # Parameters giving a line height of nn and the lowest 'g' that fits
    s0 = round(nn * 0.875)
    pick = None
    for s in (s0, s0 - 1, s0 + 1):
        for S in (80, 79, 81, 78, 82, 77, 83, 76, 84):
            h, _ = glyphs(render(ttf2font, ttf, nn, s, S, -4, tmp))
            if h == nn:
                pick = (s, S)
                break
        if pick:
            break
    if not pick:
        raise SystemExit(f'Fog{nn}: no -s / -S found')
    s, S = pick
    best = None
    for y in range(-14, 4):
        h, g = glyphs(render(ttf2font, ttf, nn, s, S, y, tmp))
        bottom = g[ord('g')][1] + g[ord('g')][3]
        if bottom <= nn and (best is None or bottom > best[1]):
            best = (y, bottom)
    return s, S, best[0]


def dbf(nn, data):
    # .dbf file contents: header + object
    return b'DBXF' + struct.pack('<BBHII', 1, nn, 0,
                                 len(data), zlib.crc32(data)) + data


def main(argv):
    if len(argv) >= 4 and argv[1] == '--search':
        ttf2font, ttf = argv[2], argv[3]
        with tempfile.TemporaryDirectory() as tmp:
            for nn in map(int, argv[4:]):
                print(nn, *search(ttf2font, ttf, nn, tmp), flush=True)
        return 0
    if len(argv) < 4:
        print(__doc__ or 'Usage: mkdbf.py <ttf2font> <ttf> <outdir> [heights]')
        return 1
    ttf2font, ttf, outdir = argv[1:4]
    heights = list(map(int, argv[4:])) or sorted(PARAMS)
    os.makedirs(outdir, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        for nn in heights:
            s, S, y = PARAMS.get(nn) or search(ttf2font, ttf, nn, tmp)
            data = render(ttf2font, ttf, nn, s, S, y, tmp)
            h, _ = glyphs(data)
            if h != nn:
                raise SystemExit(f'Fog{nn}: line height {h}')
            with open(os.path.join(outdir, f'Fog{nn}.dbf'), 'wb') as f:
                f.write(dbf(nn, data))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
