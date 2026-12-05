"""Draws the pad picture for the Controls page: data/ui/pad.png.

The source is data/ui/xbox_one.svg, an Xbox One controller by TheHoodieGuy02 from the
"8th Gen Console Vector Gamepad Collection" on OpenGameArt (CC0, public domain):
https://opengameart.org/content/8th-gen-console-vector-gamepad-collection
This script redraws it as thin light lines on a transparent background, cropped to the pad. It reads
only the few SVG shapes that file uses (path, polygon, circle, ellipse), so it needs nothing but Pillow.

    python tools/make_pad_diagram.py
"""
import math
import os
import re
import xml.etree.ElementTree as ET

from PIL import Image, ImageChops, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "..", "data", "ui", "xbox_one.svg")
OUT = os.path.join(HERE, "..", "data", "ui", "pad.png")

CROP = (240, 470, 1810, 1650)   # the pad in the SVG's own units: left, top, right, bottom
S = 2                           # drawn this many times larger, then shrunk: smooth edges
LINE = (228, 228, 232, 255)
FILL = (12, 12, 14, 110)        # the body, so the lines read over the stage behind
LETTER = (200, 200, 205, 255)
WIDTH = 5                       # line width, in SVG units
SMALL = 4                       # the small parts: sticks' caps, view / menu, the face buttons

NUMBER = r"-?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?"


def subpaths(d):
    """A path's outline as lists of points (beziers sampled), one list per subpath."""
    tokens = re.findall(r"[MmLlHhVvCcSsZz]|" + NUMBER, d)
    out, cur, i = [], [], 0
    x = y = sx = sy = 0.0
    cmd, last_ctrl = None, None

    def num():
        nonlocal i
        i += 1
        return float(tokens[i - 1])

    def bezier(p0, p1, p2, p3):
        for k in range(1, 17):
            t = k / 16
            a = (1 - t) ** 3
            b = 3 * (1 - t) ** 2 * t
            c = 3 * (1 - t) * t * t
            e = t ** 3
            cur.append((a * p0[0] + b * p1[0] + c * p2[0] + e * p3[0], a * p0[1] + b * p1[1] + c * p2[1] + e * p3[1]))

    while i < len(tokens):
        if re.fullmatch(r"[A-Za-z]", tokens[i]):
            cmd = tokens[i]
            i += 1
            if cmd in "Zz":
                if cur:
                    out.append(cur)
                cur = []
                x, y = sx, sy
                continue
        rel = cmd.islower()
        c = cmd.upper()
        if c == "M":
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            if cur:
                out.append(cur)
            cur = [(x, y)]
            sx, sy = x, y
            cmd = "l" if rel else "L"   # more pairs after a move are lines
        elif c == "L":
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            cur.append((x, y))
        elif c == "H":
            nx = num()
            x = x + nx if rel else nx
            cur.append((x, y))
        elif c == "V":
            ny = num()
            y = y + ny if rel else ny
            cur.append((x, y))
        elif c in "CS":
            if c == "C":
                x1, y1 = num(), num()
                if rel:
                    x1, y1 = x + x1, y + y1
            else:
                x1, y1 = (2 * x - last_ctrl[0], 2 * y - last_ctrl[1]) if last_ctrl else (x, y)
            x2, y2, nx, ny = num(), num(), num(), num()
            if rel:
                x2, y2, nx, ny = x + x2, y + y2, x + nx, y + ny
            bezier((x, y), (x1, y1), (x2, y2), (nx, ny))
            last_ctrl = (x2, y2)
            x, y = nx, ny
            continue
        last_ctrl = None
    if cur:
        out.append(cur)
    return out


def ellipse(cx, cy, rx, ry, n=120):
    return [(cx + rx * math.cos(2 * math.pi * k / n), cy + ry * math.sin(2 * math.pi * k / n)) for k in range(n)]


def shapes(root):
    """Every shape in the file: (outlines, closed?, the id of the group it sits in, its class)."""
    ns = "{http://www.w3.org/2000/svg}"

    def walk(node, group):
        for child in node:
            tag = child.tag.replace(ns, "")
            name = child.get("id", group)
            cls = child.get("class", "")
            if tag == "g":
                yield from walk(child, name)
            elif tag == "path":
                d = child.get("d")
                yield subpaths(d), d.rstrip().endswith(("z", "Z")), name, cls
            elif tag == "polygon":
                v = [float(t) for t in re.findall(NUMBER, child.get("points"))]
                yield [list(zip(v[0::2], v[1::2]))], True, name, cls
            elif tag == "circle":
                r = float(child.get("r"))
                yield [ellipse(float(child.get("cx")), float(child.get("cy")), r, r)], True, name, cls
            elif tag == "ellipse":
                yield [ellipse(float(child.get("cx")), float(child.get("cy")), float(child.get("rx")), float(child.get("ry")))], True, name, cls

    yield from walk(root, "")


def main():
    root = ET.parse(SOURCE).getroot()
    w, h = CROP[2] - CROP[0], CROP[3] - CROP[1]
    img = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def at(pts):
        return [((px - CROP[0]) * S, (py - CROP[1]) * S) for px, py in pts]

    def fill_evenodd(outlines, colour):
        # holes (the inside of an A, a B) cut out of the letter
        mask = Image.new("1", img.size, 0)
        for o in outlines:
            one = Image.new("1", img.size, 0)
            ImageDraw.Draw(one).polygon(at(o), fill=1)
            mask = ImageChops.logical_xor(mask, one)
        img.paste(Image.new("RGBA", img.size, colour), (0, 0), mask.convert("L"))

    body_done = False
    for outlines, closed, group, cls in shapes(root):
        if cls == "fil0" and not closed and group == "":
            continue   # the empty frame round the whole picture
        letter = cls in ("fil4", "fil5", "fil6", "fil7")
        if letter:
            fill_evenodd(outlines, LETTER)
            continue
        width = WIDTH if group in ("Body", "D-pad") or "Shoulder" in group or "Trigger" in group else SMALL
        if group == "Body" and not body_done:
            for o in outlines:
                d.polygon(at(o), fill=FILL)
            body_done = True
        for o in outlines:
            pts = at(o)
            if closed:
                pts = pts + pts[:2]
            d.line(pts, fill=LINE, width=width * S, joint="curve")

    out = os.path.normpath(OUT)
    img.resize((w, h), Image.LANCZOS).save(out)
    print("wrote", out, (w, h))


if __name__ == "__main__":
    main()
