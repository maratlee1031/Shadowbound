# Makes the select screen's weapon emblems in data/ui/emblems/: a forged plaque per character (by its id) and one
# with a die for the random slot, their shapes from the icons in tools/emblem_icons/ (game-icons.net, CC BY 3.0: credited in README.md), and
# draws the pieces of their shine (a soft glow, a diagonal light sweep, a sparkle).
#   python tools/make_emblems.py
import json
import math
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy.ndimage import distance_transform_edt, gaussian_filter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data', 'ui', 'emblems')
SOURCES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'emblem_icons')
SIZE = 256     # the shine pieces
TILE = 232     # a whole plaque's size: twice what the screen shows at 1080p
WORK = 3       # drawn this many times bigger, then made smaller
ICONS = {'knight': 'lorc_swords-emblem', 'oni': 'delapouite_katana', 'cyborg': 'lorc_plain-dagger',
         'twinblast': 'lorc_crossed-swords', 'murdock': 'lorc_fist', 'monk': 'skoll_open-palm',
         'random': 'delapouite_perspective-dice-six-faces-random'}
# the ramps the metals are coloured by, from their darkest to the brightest glint
STEEL = [(0.0, (14, 16, 20)), (0.3, (70, 76, 86)), (0.55, (150, 157, 168)), (0.78, (214, 219, 226)), (1.0, (255, 255, 255))]
GOLD = [(0.0, (26, 13, 4)), (0.3, (98, 58, 20)), (0.55, (178, 122, 50)), (0.78, (236, 194, 112)), (1.0, (255, 246, 214))]
IRON = [(0.0, (3, 3, 4)), (0.5, (21, 22, 25)), (1.0, (58, 60, 66))]


def upright(shape):
    """the open hand with its fingers up: a palm strike"""
    return shape.rotate(90, expand=True)


def ramp(value, stops):
    value = np.clip(value, 0, 1)
    at = [k for k, _ in stops]
    return np.stack([np.interp(value, at, [c[i] for _, c in stops]) for i in range(3)], -1)


def lit(height, relief):
    """how bright a surface of this height is: metal under a light from the upper left, with the bright and dark
    bands a polished one mirrors of the room"""
    gy, gx = np.gradient(height)
    n = np.stack([-gx * relief, -gy * relief, np.ones_like(height)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    lamp = np.array([-0.5, -0.72, 0.48])
    spread = np.clip(n @ lamp, 0, 1)
    mirror = 0.5 + 0.5 * np.sin(4.6 * n[..., 1] - 2.2 * n[..., 0] + 0.5)
    glint = np.clip(n @ (lamp + np.array([0, 0, 1])) / np.linalg.norm(lamp + np.array([0, 0, 1])), 0, 1) ** 26
    return 0.12 + 0.52 * spread + 0.2 * mirror * (1 - n[..., 2] * 0.6) + 0.6 * glint


def rounded(mask, wide):
    """a height for a shape: rising from its edge like a chisel's cut, flat from `wide` inwards"""
    d = np.clip(distance_transform_edt(mask > 0.5) / wide, 0, 1)
    return gaussian_filter(wide * np.sin(d * math.pi / 2) ** 0.9, 1.1)


def grain(n, seed, along):
    """the fine lines brushing leaves"""
    g = gaussian_filter(np.random.default_rng(seed).normal(size=(n, n)), (0.6, along))
    return g / g.std()


def plaque_shape(n, inset):
    """a square with its corners cut off"""
    y, x = np.mgrid[0:n, 0:n] + 0.5
    cut = 0.13 * n
    d = np.minimum.reduce([x, y, n - x, n - y, (x + y - cut) / 2 ** .5, (n - x + y - cut) / 2 ** .5,
                           (x + n - y - cut) / 2 ** .5, (2 * n - x - y - cut) / 2 ** .5])
    return d - inset


def plaque(name, source, light):
    """a fighter's tile: its weapon forged in steel on a plate of black iron, a gold edge round it, and the
    fighter's own light (0..1, 0..1, 0..1) behind the weapon"""
    n = TILE * WORK
    edge = plaque_shape(n, 0)
    y, x = (np.mgrid[0:n, 0:n] + 0.5) / n - 0.5
    r = np.hypot(x, y)
    # the plate: brushed iron, sunk in the middle, with two engraved rings and rays between them
    groove = 0.0
    for ring in (0.405, 0.385):
        groove = groove - 3.2 * np.exp(-((r - ring) * n / (1.2 * WORK)) ** 2)
    rays = np.where((r > 0.41) & (r < 0.5), np.cos(np.arctan2(y, x) * 72), 0) * 0.8
    plate = 0.42 + (lit(groove + rays, 0.55) - 0.55) * 1.5 + 0.028 * grain(n, 5, 14) - 0.55 * r
    picture = ramp(plate, IRON)
    glow_ = np.exp(-(r / 0.27) ** 2)[..., None] * np.array(light) * 255
    picture = picture + glow_ * 0.42
    # the gold edge: a ridge, then a fine line inside it
    band, wide = 0.0, 7.2 * WORK
    t = np.clip(edge / wide, 0, 1)
    ridge = wide * 0.5 * np.sin(t * math.pi) ** 0.8
    gold = ramp(lit(gaussian_filter(ridge, 1.2), 1.15) + 0.02 * grain(n, 9, 8), GOLD)
    picture = np.where(((edge >= 0) & (edge < wide))[..., None], gold, picture)
    inner = np.exp(-((edge - wide - 4.2 * WORK) / (0.75 * WORK)) ** 2)[..., None]
    picture = picture * (1 - 0.75 * inner) + 0.75 * inner * np.array([176, 124, 56])
    shade = np.clip((edge - wide) / (7 * WORK), 0, 1)[..., None]
    picture = np.where((edge >= wide)[..., None], picture * (0.35 + 0.65 * shade), picture)
    # the weapon
    shape = Image.open(os.path.join(SOURCES, source + '.png')).convert('RGBA').getchannel('A')
    if name in CHANGES:
        shape = CHANGES[name](shape)
    shape = shape.crop(shape.getbbox())
    k = SHARE.get(name, 0.68) * n / max(shape.size)
    shape = shape.resize((round(shape.width * k), round(shape.height * k)), Image.LANCZOS)
    mask = Image.new('L', (n, n), 0)
    mask.paste(shape, ((n - shape.width) // 2, (n - shape.height) // 2))
    mask = np.asarray(mask, float) / 255
    fat = np.asarray(Image.fromarray((mask * 255).astype('uint8')).filter(ImageFilter.MaxFilter(2 * WORK + 1)), float) / 255
    fall = gaussian_filter(np.roll(fat, (4 * WORK, 3 * WORK), (0, 1)), 3.2 * WORK)
    picture = picture * (1 - 0.85 * fall[..., None])
    halo = gaussian_filter(fat, 4 * WORK)[..., None] * np.array(light) * 255
    picture = picture + halo * 0.5
    rim = ramp(lit(rounded(fat, 2.4 * WORK), 1.0), GOLD)          # a thin gold setting ...
    metal = lit(rounded(mask, 9 * WORK), 1.0) + 0.1 + 0.022 * grain(n, 3, 10)
    metal = metal * (1.06 - 0.42 * (y + 0.5))                     # ... and the steel in it, darker towards its foot
    steel = ramp(metal, STEEL)
    picture = picture * (1 - fat[..., None]) + rim * fat[..., None]
    picture = picture * (1 - mask[..., None]) + steel * mask[..., None]
    alpha = np.clip(edge / WORK + 0.5, 0, 1) * 255
    out = np.dstack([np.clip(picture, 0, 255), alpha]).astype('uint8')
    out = Image.fromarray(out).resize((TILE, TILE), Image.LANCZOS)
    out.save(os.path.join(OUT, name + '.png'))
    return out


def blank():
    """the plaque's outline filled with white: a cursor's edge behind it, and the flash over it"""
    edge = plaque_shape(TILE * WORK, 0)
    a = Image.fromarray((np.clip(edge / WORK + 0.5, 0, 1) * 255).astype('uint8')).resize((TILE, TILE), Image.LANCZOS)
    white = Image.new('L', a.size, 255)
    Image.merge('RGBA', (white, white, white, a)).save(os.path.join(OUT, 'blank.png'))


def light_of(name):
    """the light a fighter's weapon has in the fight (data/showcase.json)"""
    with open(os.path.join(OUT, '..', '..', 'showcase.json'), encoding='utf-8') as f:
        colour = json.load(f).get(name, {}).get('glow', '')
    colour = colour.lstrip('#')
    return tuple(int(colour[i:i + 2], 16) / 255 for i in (0, 2, 4)) if len(colour) >= 6 else (0.2, 0.2, 0.22)


CHANGES = {'monk': upright}
SHARE = {'murdock': 0.52, 'monk': 0.64, 'random': 0.5}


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
    icons = [plaque(name, source, light_of(name)) for name, source in ICONS.items()]
    blank()
    glow()
    sweep()
    sparkle()
    sheet = Image.new('RGBA', (TILE * len(icons), TILE), (20, 20, 24, 255))
    for k, image in enumerate(icons):
        sheet.alpha_composite(image, (k * TILE, 0))
    sheet.save(os.path.join(OUT, '..', '..', '..', 'emblems_preview.png'))
    print('emblems in', os.path.normpath(OUT))
