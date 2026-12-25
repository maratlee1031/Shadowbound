# Makes the select screen's tiles in data/ui/emblems/: each fighter's face (tools/portraits/, photographed in the game
# with -sdportraits: SDPhotoGameMode) in a thin edge, one with a die for an empty slot (its icon in tools/emblem_icons/
# is from game-icons.net, CC BY 3.0: credited in README.md), and the pieces of their shine (a soft glow, a diagonal
# light sweep, a sparkle).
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
ICONS = {'random': 'delapouite_perspective-dice-six-faces-random'}
PORTRAITS = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'portraits')
# each fighter's face in its photograph: its middle, how wide the cut is, how bright
FACES = {'cyborg': ((0.52, 0.40), 0.86, 1.25), 'knight': ((0.48, 0.38), 0.90, 0.95), 'monk': ((0.50, 0.36), 0.80, 1.25),
         'murdock': ((0.50, 0.44), 0.88, 1.3), 'oni': ((0.56, 0.42), 0.88, 1.15), 'twinblast': ((0.48, 0.42), 0.84, 1.05)}
# the ramps the metals are coloured by, from their darkest to the brightest glint
STEEL = [(0.0, (14, 16, 20)), (0.3, (70, 76, 86)), (0.55, (150, 157, 168)), (0.78, (214, 219, 226)), (1.0, (255, 255, 255))]
GOLD = [(0.0, (26, 13, 4)), (0.3, (98, 58, 20)), (0.55, (178, 122, 50)), (0.78, (236, 194, 112)), (1.0, (255, 246, 214))]
IRON = [(0.0, (3, 3, 4)), (0.5, (21, 22, 25)), (1.0, (58, 60, 66))]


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
    """a square: how far each point is inside it"""
    y, x = np.mgrid[0:n, 0:n] + 0.5
    return np.minimum.reduce([x, y, n - x, n - y]) - inset


def framed(picture, edge):
    """a thin dark edge round a tile, and a finer light one inside it"""
    dark = np.clip(1 - (edge - 1.6 * WORK) / WORK, 0, 1)[..., None]
    light = np.exp(-((edge - 3.4 * WORK) / (0.6 * WORK)) ** 2)[..., None]
    return picture * (1 - 0.92 * dark) + (255 - picture) * 0.16 * light


def portrait(name, middle, wide, light=1.0):
    """a fighter's tile: its face (tools/portraits/<name>.jpg, photographed in the game: -sdportraits) in a thin
    dark edge. middle, wide: the square cut out of the photograph (shares of it); light: how bright it is kept"""
    n = TILE * WORK
    photo = Image.open(os.path.join(PORTRAITS, name + '.jpg')).convert('RGB')
    w = photo.width
    x, y = (min(max(m * w - wide * w / 2, 0), w - wide * w) for m in middle)
    face = np.asarray(photo.crop((round(x), round(y), round(x + wide * w), round(y + wide * w))).resize((n, n), Image.LANCZOS), float) / 255
    picture = face ** (1 / light) * 255
    edge = plaque_shape(n, 0)
    picture = framed(picture, edge)
    out = np.dstack([np.clip(picture, 0, 255), np.clip(edge / WORK + 0.5, 0, 1) * 255]).astype('uint8')
    out = Image.fromarray(out).resize((TILE, TILE), Image.LANCZOS)
    out.save(os.path.join(OUT, name + '.png'))
    return out


def plaque(name, source, light):
    """a slot without a fighter: a sign forged in steel on a plate of black iron, a thin edge round it, and the
    light (0..1, 0..1, 0..1) behind it"""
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
    picture = framed(picture, edge)
    # the weapon
    shape = Image.open(os.path.join(SOURCES, source + '.png')).convert('RGBA').getchannel('A')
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


SHARE = {'random': 0.5}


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
    icons = [portrait(name, *cut) for name, cut in FACES.items()]
    icons += [plaque(name, source, light_of(name)) for name, source in ICONS.items()]
    blank()
    glow()
    sweep()
    sparkle()
    sheet = Image.new('RGBA', (TILE * len(icons), TILE), (20, 20, 24, 255))
    for k, image in enumerate(icons):
        sheet.alpha_composite(image, (k * TILE, 0))
    sheet.save(os.path.join(OUT, '..', '..', '..', 'emblems_preview.png'))
    print('emblems in', os.path.normpath(OUT))
