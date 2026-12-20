# Makes the select screen's weapon emblems in data/ui/emblems/: one white icon per character (by its id) and the
# random slot's die, from the icons in tools/emblem_icons/ (game-icons.net, CC BY 3.0: credited in README.md), and
# draws the pieces of their shine (a soft glow, a diagonal light sweep, a sparkle).
#   python tools/make_emblems.py
import math
import os
from PIL import Image, ImageDraw, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data', 'ui', 'emblems')
SOURCES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'emblem_icons')
SIZE = 256     # the shine pieces
ICON = 128     # an icon's size (a tile shows it about 90 pixels across: near its own size, it stays sharp)
EDGE = 8       # and the clear edge its glow needs
ICONS = {'knight': 'lorc_swords-emblem', 'oni': 'delapouite_katana', 'cyborg': 'lorc_plain-dagger',
         'twinblast': 'lorc_crossed-swords', 'murdock': 'lorc_fist', 'monk': 'skoll_open-palm',
         'random': 'delapouite_perspective-dice-six-faces-random'}


def upright(shape):
    """the open hand with its fingers up: a palm strike"""
    return shape.rotate(90, expand=True)


def icon(name, source):
    """a source's shape (its transparency), white at the top to a soft silver at the bottom like polished metal;
    and its light, the shape grown and blurred, tinted with a side's colour behind it in the game"""
    shape = Image.open(os.path.join(SOURCES, source + '.png')).convert('RGBA').getchannel('A')
    if name in CHANGES:
        shape = CHANGES[name](shape)
    shape = shape.crop(shape.getbbox())
    k = (ICON - 2 * EDGE) / max(shape.size)
    shape = shape.resize((round(shape.width * k), round(shape.height * k)), Image.LANCZOS)
    mask = Image.new('L', (ICON, ICON), 0)
    mask.paste(shape, ((ICON - shape.width) // 2, (ICON - shape.height) // 2))
    shade = Image.linear_gradient('L').resize((ICON, ICON)).point(lambda v: 255 - v * 60 // 255)
    out = Image.merge('RGBA', (shade, shade, shade, mask))
    out.save(os.path.join(OUT, name + '.png'))
    light = mask.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(5)).point(lambda v: min(255, v * 2))
    white = Image.new('L', (ICON, ICON), 255)
    Image.merge('RGBA', (white, white, white, light)).save(os.path.join(OUT, name + '_glow.png'))
    return out


CHANGES = {'monk': upright}


def glow():
    """a soft round light, its middle the brightest"""
    g = Image.new('L', (SIZE, SIZE), 0)
    for y in range(SIZE):
        for x in range(SIZE):
            d = math.hypot(x - SIZE / 2 + 0.5, y - SIZE / 2 + 0.5) / (SIZE / 2)
            g.putpixel((x, y), int(255 * max(0.0, 1 - d) ** 2.2))
    white = Image.new('L', (SIZE, SIZE), 255)
    Image.merge('RGBA', (white, white, white, g)).save(os.path.join(OUT, 'glow.png'))


def sweep():
    """a band of light across a square, from its lower left to its upper right"""
    a = Image.new('L', (SIZE, SIZE), 0)
    for y in range(SIZE):
        for x in range(SIZE):
            d = (x + y - SIZE) / math.sqrt(2) / (SIZE * 0.06)
            a.putpixel((x, y), int(255 * math.exp(-d * d) * 0.9 + 255 * math.exp(-d * d / 9) * 0.1))
    white = Image.new('L', (SIZE, SIZE), 255)
    Image.merge('RGBA', (white, white, white, a)).save(os.path.join(OUT, 'sweep.png'))


def sparkle():
    """a four-pointed star with a little glow"""
    n = 128
    a = Image.new('L', (n * 4, n * 4), 0)
    pen = ImageDraw.Draw(a)
    c = n * 2
    pen.polygon([(c, 10), (c + 26, c - 26), (n * 4 - 10, c), (c + 26, c + 26), (c, n * 4 - 10), (c - 26, c + 26), (10, c), (c - 26, c - 26)], fill=255)
    a = a.resize((n, n), Image.LANCZOS)
    a = Image.composite(a, a.filter(ImageFilter.GaussianBlur(8)).point(lambda v: min(255, v * 3)), a)
    white = Image.new('L', (n, n), 255)
    Image.merge('RGBA', (white, white, white, a)).save(os.path.join(OUT, 'sparkle.png'))


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    icons = [icon(name, source) for name, source in ICONS.items()]
    glow()
    sweep()
    sparkle()
    sheet = Image.new('RGBA', (ICON * len(icons), ICON), (20, 20, 24, 255))
    for k, image in enumerate(icons):
        sheet.alpha_composite(image, (k * ICON, 0))
    sheet.save(os.path.join(OUT, '..', '..', '..', 'emblems_preview.png'))
    print('emblems in', os.path.normpath(OUT))
