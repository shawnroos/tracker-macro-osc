#!/usr/bin/env python3
"""Draws the two wavetable tile icons for the Tracker's synth patch editor and writes them
as L4 bitmaps (4 bits per pixel, two pixels per byte, high nibble first), the format of
core/libs/images/synth_*.h in polyend/tracker-ce. Also writes preview.png.

Idea: the stock icons are line drawings (ADSR outline, smooth wave). Wavetable shapes are
128 stored points, so these two draw the same subjects as bar graphs of samples.

  python3 firmware/icons.py <output dir for the .h files>
"""
import math, os, struct, sys, zlib

FULL = 15

def wt_env():
    """18x14: six bars tracing an envelope (rise, peak, decay, hold, hold, release)."""
    w, h = 18, 14
    px = [[0] * w for _ in range(h)]
    for i, height in enumerate([8, 14, 10, 7, 7, 3]):
        for y in range(h - height, h):
            px[y][i * 3] = px[y][i * 3 + 1] = FULL
    return px

def wt_lfo():
    """20x13: seven bars sampling one cycle of a sine around the centre line."""
    w, h, mid = 20, 13, 6
    px = [[0] * w for _ in range(h)]
    for i in range(7):
        reach = round(6 * math.sin(2 * math.pi * (i + 0.5) / 7))
        for y in range(min(mid, mid - reach), max(mid, mid - reach) + 1):
            px[y][i * 3] = px[y][i * 3 + 1] = FULL
    return px

ICONS = {'synth_wtenv_18x14_L4': wt_env(), 'synth_wtlfo_20x13_L4': wt_lfo()}

def header(name, px):
    h, w = len(px), len(px[0])
    stride = (w + 1) // 2
    data = []
    for row in px:
        row = row + [0] * (stride * 2 - w)
        data += [(row[2 * b] << 4) | row[2 * b + 1] for b in range(stride)]
    lines = [','.join(str(v) for v in data[i:i + 16]) + ',' for i in range(0, len(data), 16)]
    return (f"/*('file properties: ', 'resolution ', {w}, 'x', {h}, 'format ', 'L4', 'stride ', {stride}, "
            f"' total size ', {len(data)})*/ \nconst uint8_t {name}[] = {{\n" + '\n'.join(lines) + '\n};'), len(data)

def png(path, rows, scale=12):
    h, w = len(rows), len(rows[0])
    raw = b''.join(b'\x00' + bytes(rows[y // scale][x // scale] * 17 for x in range(w * scale)) for y in range(h * scale))
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w * scale, h * scale, 8, 0, 0, 0, 0)) +
                           chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else None
    sheet = []
    for name, px in ICONS.items():
        text, size = header(name, px)
        if out:
            open(os.path.join(out, name + '.h'), 'w').write(text)
        print(name, f'{len(px[0])}x{len(px)}', size, 'bytes')
        for row in px:
            print('  ' + ''.join('#' if v else '.' for v in row))
        sheet += [row + [0] * (24 - len(row)) for row in px] + [[0] * 24] * 3
    png(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'preview.png'), sheet)
