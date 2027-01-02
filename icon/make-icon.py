#!/usr/bin/env python3
"""Writes src/ControlEditor.rdef: the app icon as a Haiku vector icon (HVIF), 64x64.

Run from anywhere after changing the drawing: python3 icon/make-icon.py
"""
import os
import struct

K = 0.5523  # bezier handle length of a quarter circle


def coord(v):
    if v == int(v) and -32 <= v <= 95:
        return bytes([int(v) + 32])
    n = int(round((v + 128) * 102)) | 0x8000
    return struct.pack('>H', n)


styles, paths, shapes = [], [], []


def style(r, g, b, a=255):
    s = bytes([1, r, g, b, a])
    if s not in styles:
        styles.append(s)
    return styles.index(s)


def curve_path(points, closed=True):
    """points: (point, handle in, handle out)"""
    data = bytes([2 if closed else 0, len(points)])
    for p in points:
        for x, y in p:
            data += coord(x) + coord(y)
    paths.append(data)
    return len(paths) - 1


def line_path(points):
    data = bytes([8, len(points)])
    for x, y in points:
        data += coord(x) + coord(y)
    paths.append(data)
    return len(paths) - 1


def rounded(x0, y0, x1, y1, r):
    h = r * (1 - K)
    return curve_path([
        ((x0 + r, y0), (x0 + h, y0), (x0 + r, y0)),
        ((x1 - r, y0), (x1 - r, y0), (x1 - h, y0)),
        ((x1, y0 + r), (x1, y0 + h), (x1, y0 + r)),
        ((x1, y1 - r), (x1, y1 - r), (x1, y1 - h)),
        ((x1 - r, y1), (x1 - h, y1), (x1 - r, y1)),
        ((x0 + r, y1), (x0 + r, y1), (x0 + h, y1)),
        ((x0, y1 - r), (x0, y1 - h), (x0, y1 - r)),
        ((x0, y0 + r), (x0, y0 + r), (x0, y0 + h)),
    ])


def circle(cx, cy, r):
    h = r * K
    return curve_path([
        ((cx, cy - r), (cx - h, cy - r), (cx + h, cy - r)),
        ((cx + r, cy), (cx + r, cy - h), (cx + r, cy + h)),
        ((cx, cy + r), (cx + h, cy + r), (cx - h, cy + r)),
        ((cx - r, cy), (cx - r, cy + h), (cx - r, cy - h)),
    ])


def shape(color, path_list, stroke=0, shift=None):
    flags = (16 if stroke else 0) | (32 if shift else 0)
    data = bytes([10, color, len(path_list)] + path_list + [flags])
    if shift:
        data += coord(shift[0]) + coord(shift[1])
    if stroke:
        # one stroke transformer: round joins and caps
        data += bytes([1, 23, 128 + stroke, 2 | (2 << 4), 4])
    shapes.append(data)


OUTLINE = style(0x14, 0x21, 0x3d)
WHITE = style(0xff, 0xff, 0xff)
PAPER = style(0xf4, 0xf7, 0xfd)

track = rounded(5, 8, 57, 23, 7.5)
knob = circle(48, 15.5, 5)
box = rounded(5, 29, 22, 46, 4.5)
tick = line_path([(9, 37.5), (12.5, 41), (18.5, 34)])
radio = circle(47, 37.5, 9)
dot = circle(47, 37.5, 3.5)
rail = rounded(5, 52, 57, 59, 3.5)
handle = rounded(29, 49, 39, 62, 3)

# the soft shadow to the bottom right, under everything: two faint copies
solid = [track, box, radio, rail, handle]
for shift, alpha in (((3, 3), 32), ((1.5, 1.5), 56)):
    shade = style(0, 0, 0, alpha)
    for p in solid:
        shape(shade, [p], shift=shift)
        shape(shade, [p], stroke=2, shift=shift)

for p, color in ((track, style(0x2f, 0x7c, 0xf0)), (box, style(0xff, 0x9d, 0x1e)),
                 (radio, PAPER), (rail, PAPER)):
    shape(color, [p])
    shape(OUTLINE, [p], stroke=2)
shape(WHITE, [knob])
shape(WHITE, [tick], stroke=3)
shape(style(0x21, 0xa6, 0x7a), [dot])
shape(style(0x8b, 0x5c, 0xf6), [handle])
shape(OUTLINE, [handle], stroke=2)

icon = (b'ncif' + bytes([len(styles)]) + b''.join(styles) + bytes([len(paths)])
        + b''.join(paths) + bytes([len(shapes)]) + b''.join(shapes))

lines = ''.join('\t$"%s"\n' % icon[i:i + 32].hex().upper() for i in range(0, len(icon), 32))
rdef = '''// written by icon/make-icon.py

resource app_signature "application/x-vnd.ablyss-ControlEditor";

// more than one, so that --apply and --revert run beside an open editor; the
// editor itself sees to there being one
resource app_flags B_MULTIPLE_LAUNCH;

resource vector_icon array {
%s};
''' % lines
target = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'ControlEditor.rdef')
with open(target, 'w') as f:
    f.write(rdef)
print('%d bytes, %d styles, %d paths, %d shapes' % (len(icon), len(styles), len(paths), len(shapes)))
