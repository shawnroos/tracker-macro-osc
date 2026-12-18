#!/usr/bin/env python3
"""Draws the two wavetable tile icons for the Tracker's synth patch editor and writes them
as L4 bitmaps (4 bits per pixel, two pixels per byte, high nibble first), the format of
core/libs/images/synth_*.h in polyend/tracker-ce. Also writes preview.png.

Style: the stock icons are antialiased line drawings with a 2-pixel stroke (ADSR outline,
smooth wave, square wave). These match that stroke. Wavetable shapes are stored points, so
the lines are stepped: the envelope's decay falls in steps, and the LFO is a stepped wave.

  python3 firmware/icons.py <output dir for the .h files>
"""
import math, os, struct, sys, zlib

# The stock strokes measure about 1.6 pixels: one fully lit pixel and a neighbour at about 60%
# (for example the verticals of synth_osc_20x12_L4.h). A stroke centred 0.8 px past a pixel's
# left or top edge reproduces that, so the shapes below are given in whole pixels and offset.
STROKE = 1.6
OFFSET = 0.8
SUB = 8        # supersampling per axis for the antialiased edges

def stroke(w, h, points):
    """Rasterises a polyline with round joins and caps to 4-bit coverage."""
    points = [(x + OFFSET, y + OFFSET) for x, y in points]
    def dist(px, py, ax, ay, bx, by):
        dx, dy = bx - ax, by - ay
        t = 0.0 if dx == dy == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy)))
        return math.hypot(px - (ax + t * dx), py - (ay + t * dy))
    rows = []
    for y in range(h):
        row = []
        for x in range(w):
            inside = 0
            for sy in range(SUB):
                for sx in range(SUB):
                    px, py = x + (sx + 0.5) / SUB, y + (sy + 0.5) / SUB
                    if any(dist(px, py, *points[i], *points[i + 1]) <= STROKE / 2 for i in range(len(points) - 1)):
                        inside += 1
            row.append(round(15 * inside / (SUB * SUB)))
        rows.append(row)
    return rows

def wt_env():
    """18x14: the stock envelope's diagonal attack, then a decay that falls in steps."""
    return stroke(18, 14, [(0, 12), (2, 0), (6, 0), (6, 4), (10, 4), (10, 8), (14, 8), (14, 12), (16.4, 12)])

def wt_lfo():
    """20x13: a wave like the stock LFO's, but stepped through three levels."""
    return stroke(20, 13, [(0, 11), (3, 11), (3, 6), (6, 6), (6, 1), (10, 1), (10, 6), (13, 6), (13, 11), (17, 11), (17, 6), (18.4, 6)])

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
            print('  ' + ''.join(' .:-=+*#%@'[min(9, v * 10 // 16)] for v in row))
        sheet += [row + [0] * (24 - len(row)) for row in px] + [[0] * 24] * 3
    png(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'preview.png'), sheet)
