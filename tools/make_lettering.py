"""Draws the announcer's big letters (ROUND, FIGHT, EXECUTION, the fighters' names): tall slab capitals with
flared stems and cut corners, a bright edge, a fine line running inside it and a dark body.
Writes data/ui/lettering/: edge.png, body.png and glow.png (white, the shape in the alpha; the game gives the
colours) and letters.json (where each letter stands in them), and the same in data/ui/lettering/tall/ for the
letters of EXECUTION, drawn as tall as the screen. Needs numpy, scipy and Pillow."""
import json
import os

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

OUT = os.path.join(os.path.dirname(__file__), '..', 'data', 'ui', 'lettering')
CAP = 256          # pixels from the top of a capital to its foot
PAD = 44           # empty room round each letter, for the glow
OVER = 4           # drawn this many times as large, then shrunk
STEM = 17.0        # a stem's width (a capital is 100 tall)
TALL = 300.0       # a tall letter's height, as wide as it was
TALL_CAP = 800     # ... in pixels


def stem(x, y0=0.0, y1=100.0, w=STEM, flare=4.5, top=True, foot=True):
    """an upright, its ends spreading in a curve"""
    deep = 13.0
    side = []
    for i in range(9):
        t = i / 8.0
        side.append((flare * (1 - t) ** 2, t * deep))
    left, right = [], []
    for out, d in side:
        left.append((x - (out if top else 0), y0 + d))
        right.append((x + w + (out if top else 0), y0 + d))
    for out, d in reversed(side):
        left.append((x - (out if foot else 0), y1 - d))
        right.append((x + w + (out if foot else 0), y1 - d))
    return left + right[::-1]


def swoop(x0, y0, x1, y1, t):
    """a bar rising from (x0, y0) to (x1, y1) in an S curve, t thick"""
    top, low = [], []
    for i in range(17):
        s = i / 16.0
        e = s * s * (3 - 2 * s)
        x, y = x0 + (x1 - x0) * s, y0 + (y1 - y0) * e
        top.append((x, y - t / 2))
        low.append((x, y + t / 2))
    return top + low[::-1]


def arm(x0, x1, y, up):
    """E's, F's and T's arm: a bar with a hooked end (up: the hook points up, at a letter's foot)"""
    s = -1 if up else 1
    return [(x0, y), (x1 + 2, y), (x1 - 2, y + 25 * s), (x1 - 8, y + 14 * s), (x0, y + 13 * s)]


RING = [(0, 13), (13, 0), (41, 0), (54, 13), (54, 87), (41, 100), (13, 100), (0, 87)]
HOLE = [(17, 19), (23, 13), (31, 13), (37, 19), (37, 81), (31, 87), (23, 87), (17, 81)]
MID = [(8, 56), (8, 43), (33, 43), (42, 38), (38, 60), (33, 56)]   # the short arm, its end cut to a point

# letter: its width, then shapes added (+) and cut away (-) in turn
LETTERS = {
    'A': (58, ['+', [(0, 100), (14, 10), (22, 0), (36, 0), (44, 10), (58, 100), (39, 100), (36, 76), (22, 76), (19, 100)],
               '-', [(24, 63), (27.5, 18), (30.5, 18), (34, 63)]]),
    'B': (55, ['+', stem(0), [(6, 0), (42, 0), (53, 11), (53, 40), (45, 49), (55, 58), (55, 88), (43, 100), (6, 100)],
               '-', [(17, 13), (31, 13), (36, 18), (36, 38), (31, 43), (17, 43)], [(17, 56), (32, 56), (38, 62), (38, 82), (33, 87), (17, 87)]]),
    'C': (54, ['+', RING, '-', HOLE, [(30, 40), (60, 30), (60, 70), (30, 60)]]),
    'D': (54, ['+', stem(0), [(6, 0), (41, 0), (54, 13), (54, 87), (41, 100), (6, 100)],
               '-', [(17, 13), (31, 13), (37, 19), (37, 81), (31, 87), (17, 87)]]),
    'E': (48, ['+', stem(0), arm(8, 48, 0, False), arm(8, 48, 100, True), MID]),
    'F': (48, ['+', stem(0), arm(8, 48, 0, False), MID]),
    'G': (54, ['+', RING, '-', HOLE, [(30, 40), (60, 28), (60, 50), (30, 50)],
               '+', [(26, 60), (34, 47), (54, 47), (54, 70), (37, 70), (37, 60)]]),
    'H': (58, ['+', stem(0), stem(41), swoop(12, 60, 46, 42, 14)]),
    'I': (17, ['+', stem(0)]),
    'J': (44, ['+', stem(27, foot=False), [(27, 60), (44, 60), (44, 87), (31, 100), (12, 100), (0, 88), (0, 68), (16, 62), (16, 82), (21, 87), (27, 82)]]),
    'K': (56, ['+', stem(0), [(14, 60), (14, 44), (34, 0), (54, 0), (35, 42), (57, 100), (37, 100), (23, 58)]]),
    'L': (46, ['+', stem(0), arm(8, 46, 100, True)]),
    'M': (74, ['+', stem(0, w=15), stem(59, w=15), [(3, 0), (19, 0), (37, 50), (55, 0), (71, 0), (59, 30), (43, 84), (31, 84), (15, 30)]]),
    'N': (59, ['+', stem(0, w=15), stem(44, w=15), [(2, 0), (18, 0), (57, 100), (41, 100)]]),
    'O': (54, ['+', RING, '-', HOLE]),
    'P': (53, ['+', stem(0), [(6, 0), (41, 0), (53, 12), (53, 48), (41, 60), (6, 60)], '-', [(17, 13), (31, 13), (36, 18), (36, 42), (31, 47), (17, 47)]]),
    'Q': (56, ['+', RING, '-', HOLE, '+', [(26, 70), (40, 70), (60, 108), (44, 108)]]),
    'R': (56, ['+', stem(0), [(6, 0), (41, 0), (53, 12), (53, 44), (43, 54), (57, 100), (39, 100), (26, 60), (6, 60)],
               '-', [(17, 13), (31, 13), (36, 18), (36, 42), (31, 47), (17, 47)]]),
    'S': (52, ['+', [(12, 0), (52, 0), (52, 32), (36, 26), (36, 13), (21, 13), (17, 17), (17, 31), (52, 60), (52, 88), (40, 100), (0, 100),
                     (0, 68), (16, 74), (16, 87), (31, 87), (35, 83), (35, 67), (0, 38), (0, 12)]]),
    'T': (56, ['+', stem(19.5, top=False), [(0, 0), (56, 0), (54, 26), (46, 14), (10, 14), (2, 26)]]),
    'U': (56, ['+', stem(0, foot=False), stem(39, foot=False), [(0, 60), (17, 60), (17, 81), (23, 87), (33, 87), (39, 81), (39, 60), (56, 60), (56, 87), (43, 100), (13, 100), (0, 87)]]),
    'V': (58, ['+', [(-3, 0), (20, 0), (29, 66), (38, 0), (61, 0), (56, 12), (38, 100), (20, 100), (2, 12)]]),
    'W': (84, ['+', [(-3, 0), (19, 0), (26, 62), (35, 18), (49, 18), (58, 62), (65, 0), (87, 0), (82, 12), (66, 100), (51, 100), (42, 56), (33, 100), (18, 100), (2, 12)]]),
    'X': (58, ['+', [(-2, 0), (19, 0), (29, 32), (39, 0), (60, 0), (40, 50), (60, 100), (39, 100), (29, 68), (19, 100), (-2, 100), (18, 50)]]),
    'Y': (58, ['+', [(-3, 0), (18, 0), (29, 40), (40, 0), (61, 0), (37.5, 60), (20.5, 60)], stem(20.5, y0=50, top=False)]),
    'Z': (52, ['+', [(0, 0), (52, 0), (52, 14), (21, 86), (44, 86), (50, 74), (52, 100), (0, 100), (0, 86), (31, 14), (8, 14), (2, 26)]]),
    '0': (54, ['+', RING, '-', HOLE]),
    '1': (26, ['+', stem(9, top=False), [(-2, 14), (14, 0), (26, 0), (26, 16), (9, 16), (2, 24)]]),
    '2': (52, ['+', [(0, 34), (0, 12), (12, 0), (40, 0), (52, 12), (52, 40), (21, 86), (42, 86), (48, 72), (52, 100), (0, 100), (0, 84), (35, 36), (35, 18), (30, 13), (21, 13), (16, 18), (16, 28)]]),
    '3': (52, ['+', [(0, 32), (0, 12), (12, 0), (40, 0), (51, 11), (51, 40), (43, 49), (53, 58), (53, 88), (41, 100), (12, 100), (0, 88), (0, 68), (16, 74),
                     (16, 82), (21, 87), (31, 87), (36, 82), (36, 62), (30, 56), (16, 56), (16, 43), (29, 43), (34, 38), (34, 18), (29, 13), (21, 13), (16, 18), (16, 26)]]),
}


def drawn_out(y):
    """how far down a tall letter this height is: its bars and corners as they were, only the uprights between longer"""
    more = (TALL - 100.0) / 24.0
    return y + more * (min(max(y - 26, 0), 12) + min(max(y - 62, 0), 12))


def shape(parts, width, cap=CAP, high=100.0):
    u = cap * OVER / high
    size = (int(width * u) + 2 * PAD * OVER, (cap + 2 * PAD) * OVER)
    at = drawn_out if high > 100.0 else float
    img = Image.new('L', size, 0)
    d = ImageDraw.Draw(img)
    on = 255
    for p in parts:
        if isinstance(p, str):
            on = 255 if p == '+' else 0
        else:
            d.polygon([(x * u + PAD * OVER, at(y) * u + PAD * OVER) for x, y in p], fill=on)
    return np.asarray(img) > 127


def small(a):
    h, w = a.shape[0] // OVER, a.shape[1] // OVER
    return a[:h * OVER, :w * OVER].reshape(h, OVER, w, OVER).mean(axis=(1, 3))


def make(out, letters, cap, high, wide):
    os.makedirs(out, exist_ok=True)
    u = cap * OVER / high
    drawn = {}
    for c in letters:
        w, parts = LETTERS[c]
        mask = shape(parts, w, cap, high)
        deep = ndimage.distance_transform_edt(mask) / u   # how far inside the letter, of its 100
        edge = mask & (deep < 2.7)
        fine = (np.abs(deep - 5.6) < 0.45) * 0.75
        tall = np.linspace(1.0, 0.72, mask.shape[0])[:, None]   # the edge a little duller towards the foot
        line = small(np.maximum(edge, fine) * tall)
        drawn[c] = (line, small(mask.astype(float)), ndimage.gaussian_filter(small(edge.astype(float)), 11) * 2.2)
    rows, x, y = {}, 0, 0
    high = cap + 2 * PAD
    for c, (line, _, _) in drawn.items():
        if x + line.shape[1] > wide:
            x, y = 0, y + high
        rows[c] = (x, y, line.shape[1])
        x += line.shape[1]
    for k, name in enumerate(('edge', 'body', 'glow')):
        sheet = np.zeros((y + high, wide))
        for c, (cx, cy, cw) in rows.items():
            sheet[cy:cy + high, cx:cx + cw] = drawn[c][k]
        a = (np.clip(sheet, 0, 1) * 255).astype(np.uint8)
        Image.fromarray(np.dstack([np.full_like(a, 255)] * 3 + [a]), 'RGBA').save(os.path.join(out, name + '.png'), optimize=True)
    with open(os.path.join(out, 'letters.json'), 'w', newline='\n') as f:
        json.dump({'cap': cap, 'pad': PAD, 'width': wide, 'height': y + high,
                   'letters': {c: list(r) for c, r in rows.items()}}, f, indent=1)
        f.write('\n')


def main():
    make(OUT, LETTERS, CAP, 100.0, 2048)
    make(os.path.join(OUT, 'tall'), 'EXCUTION', TALL_CAP, TALL, 2048)


if __name__ == '__main__':
    main()
