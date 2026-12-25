"""Draws the pads of the Controls page and the lessons that are not Xbox ones: data/ui/pad_playstation.png and
data/ui/pad_switch.png, in the size and the look of pad.png (1570 x 1180).

The sources are data/ui/dualshock_4.svg and data/ui/switch_joycon.svg by TheHoodieGuy02, from the same collection as the
Xbox one (CC0, public domain): https://opengameart.org/content/8th-gen-console-vector-gamepad-collection
The buttons' names are drawn by the game; where they are is in SDPadPicture.cpp (this prints the numbers).

    python tools/make_pad_pictures.py
"""
import os
import xml.etree.ElementTree as ET

from PIL import Image, ImageDraw, ImageFilter

from make_pad_diagram import FILL, LINE, shapes

DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "ui")
W, H = 1570, 1180
S = 3   # drawn this many times larger, then shrunk: smooth edges


def box_of(outlines):
    xs = [x for o in outlines for x, _ in o]
    ys = [y for o in outlines for _, y in o]
    return min(xs), min(ys), max(xs), max(ys)


def make(source, out, left, top, scale, down, marks, spread=None):
    """The drawing with its corner (left, top) put 'down' from the picture's top and in its middle. spread: (x, y, how
    much, half the box): the parts round that point moved apart and made larger, for the names the game writes on them."""
    root = ET.parse(os.path.join(DIR, source)).getroot()
    image = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)

    def at(x, y):
        return (W / 2 + (x - 1024) * scale) * S, (down + (y - top) * scale) * S

    def line(points, width):
        draw.line(points + points[:2], fill=LINE, width=round(width * S), joint="curve")

    for outlines, closed, _, cls in shapes(root):
        if not closed or "str" not in cls or cls.startswith("fil0 str") and cls != "fil0 str0":
            continue   # letters and signs, the touch pad's dots: too small to read here
        x0, y0, x1, y1 = box_of(outlines)
        if spread and abs((x0 + x1) / 2 - spread[0]) < spread[3] and abs((y0 + y1) / 2 - spread[1]) < spread[3] and x1 - x0 < 90:
            sx, sy, k, _ = spread
            outlines = [[(sx + (x - sx) * k, sy + (y - sy) * k) for x, y in o] for o in outlines]
        for o in outlines:
            points = [at(x, y) for x, y in o]
            draw.polygon(points, fill=FILL)   # (hides the lines of what lies behind it)
            line(points, 5 if x1 - x0 > 250 else 4)
    for r in root.iter("{http://www.w3.org/2000/svg}rect"):
        if r.get("class") in ("fil3 str2", "fil7 str2", "fil8 str2"):
            x, y, w, h = (float(r.get(k)) for k in ("x", "y", "width", "height"))
            draw.rounded_rectangle([*at(x, y), *at(x + w, y + h)], min(20, h / 2) * scale * S, fill=FILL, outline=LINE, width=4 * S)
    image.resize((W, H), Image.LANCZOS).save(os.path.join(DIR, out))
    print(out, {name: tuple(round(v / S) for v in at(x, y)) for name, (x, y) in marks.items()})


make("dualshock_4.svg", "pad_playstation.png", 185, 496, 0.915, 130,
     dict(left_stick=(754, 1138), right_stick=(1293, 1138), face=(1554, 904), east=(1681, 904), view=(688, 742), menu=(1361, 742), l1=(506, 591), l2=(512, 536)))
make("switch_joycon.svg", "pad_switch.png", 223, 540, 0.96, 130,
     dict(left_stick=(650, 848), right_stick=(1401, 1113), face=(1401, 848), east=(1401 + 63.5 * 1.4, 848), view=(739, 678), menu=(1312, 678), l=(604, 642), zl=(617, 580)),
     spread=(1401, 848, 1.4, 90))

# small ones for the list of controllers (SDPadsPage): thick lines, as thin ones break up when a big picture is shown that small
for name in ("pad", "pad_playstation", "pad_switch"):
    big = Image.open(os.path.join(DIR, name + ".png"))
    parts = [part.filter(ImageFilter.MaxFilter(13)) for part in big.split()]
    Image.merge("RGBA", parts).resize((220, H * 220 // W), Image.BOX).save(os.path.join(DIR, name + "_small.png"))
