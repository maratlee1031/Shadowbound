# Draws the dark clouds across the blood moon's foot (ours, from numbers alone) to Saved/blood_clouds.png, over the whole sheet the
# moon hangs on (Tools/make_blood_moon.py: 1 / .36 of its radius to each side of its middle). Red: how thick they are, green: how
# much of the moon's light they catch. They are heaps of round puffs, the farther ones first, each lit from where the moon is.
#   python Tools/draw_blood_clouds.py
import os
import numpy as np
from PIL import Image, ImageFilter
from scipy.ndimage import map_coordinates

W = int(os.environ.get('W', 2048))   # (W=900 for a quick look)
REACH = 1 / .36
rng = np.random.default_rng(31)


def soft_noise(cells, seed):   # smooth noise over the sheet, 0 to 1
    g = (np.random.default_rng(seed).random((cells, cells)) * 255).astype(np.uint8)
    return np.asarray(Image.fromarray(g).resize((W, W), Image.BICUBIC)).astype(np.float32) / 255


def layers(cells, seed, n):
    out = sum(soft_noise(cells * 2 ** o, seed + o) * .5 ** o for o in range(n))
    return out / sum(.5 ** o for o in range(n))


def step(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


v, u = np.mgrid[0:W, 0:W].astype(np.float32)
u, v = ((u + .5) / W * 2 - 1) * REACH, (1 - (v + .5) / W * 2) * REACH
frayed = layers(28, 5, 5) - .5
mottle = layers(14, 50, 6) - .5
thick, lit = np.zeros((W, W), np.float32), np.zeros((W, W), np.float32)


def top(x):   # the heap's upper edge: low before the moon, higher to both sides. (The garden's hills hide what is under -.6)
    return -.36 + .60 * step(-.7, -2.1, x) + .42 * step(.6, 1.7, x) + .10 * np.sin(x * 3.1 + 1) + .07 * np.sin(x * 7.3)


puffs = []
for row in np.linspace(0, 2.0, 15):                  # from the far edge down to the near ones
    for _ in range(22):
        x = rng.uniform(-REACH, REACH); R = rng.uniform(.20, .46) * (1 + row * .25); y = top(x) - R * .75 - row + rng.normal() * .05
        puffs.append((row, x, y, R))
        for _ in range(9):                            # smaller heads on its back
            a = rng.uniform(.05, .95) * np.pi; q = R * rng.uniform(.22, .52)
            puffs.append((row + .01, x + np.cos(a) * R * .85, y + np.sin(a) * R * .85, q))
            for _ in range(3):
                b = rng.uniform(0, 1) * np.pi; puffs.append((row + .02, x + np.cos(a) * R * .85 + np.cos(b) * q * .9, y + np.sin(a) * R * .85 + np.sin(b) * q * .9, q * rng.uniform(.3, .55)))
for row, x, y, R in sorted(puffs):
    c, d = (x / REACH + 1) / 2 * W, (1 - y / REACH) / 2 * W; k = R * 1.35 / REACH / 2 * W
    x0, x1, y0, y1 = [int(np.clip(t, 0, W)) for t in (c - k, c + k + 1, d - k, d + k + 1)]
    if x1 - x0 < 2 or y1 - y0 < 2:
        continue
    w = (slice(y0, y1), slice(x0, x1)); dx, dy = (u[w] - x) / R, (v[w] - y) / R
    r = np.sqrt(dx * dx + dy * dy) + frayed[w] * .9
    a = step(1.05, .45, r) * .9
    z = np.sqrt(np.clip(1 - np.clip(r, 0, 1) ** 2, 0, 1)); mx, my = -u[w], -v[w]; far = np.sqrt(mx * mx + my * my) + 1e-3
    side = np.clip((dx * mx + dy * my) / far * .95 - z * .22 + mottle[w] * 1.3, 0, 1)
    glow = side ** 1.3 * np.exp(-np.clip(far - .75, 0, None) * 1.15) * np.exp(-row * .9)
    thick[w] = 1 - (1 - thick[w]) * (1 - a); lit[w] = lit[w] * (1 - a) + glow * a
# torn by the wind: every point taken from a little way off, by a turbulence with large and small swirls
pull = [sum((layers(c, 300 + 40 * k + i, 3) - .5) * g for i, (c, g) in enumerate(((9, .34), (26, .20), (80, .085)))) for k in (0, 1)]
at = np.mgrid[0:W, 0:W].astype(np.float32); at[1] += pull[0] * W / REACH / 2 * 1.5; at[0] += pull[1] * W / REACH / 2
thick, lit = map_coordinates(thick, at, order=1, mode='nearest'), map_coordinates(lit, at, order=1, mode='nearest')
lit *= .75 + mottle * 1.6
streaks = np.asarray(Image.fromarray((np.random.default_rng(9).random((46, 9)) * 255).astype(np.uint8)).resize((W, W), Image.BICUBIC)).astype(np.float32) / 255
wisps = step(.50, .95, streaks * .75 + (mottle + .5) * .45) * .6 * step(.8, 1.25, np.sqrt(u * u + v * v)) * step(-1.1, -.1, v) * step(2.3, 1.0, v)   # thin ones higher up
lit = lit * thick / np.maximum(1 - (1 - thick) * (1 - wisps), 1e-3); thick = 1 - (1 - thick) * (1 - wisps)
thick *= step(REACH, REACH - .9, np.abs(u) + (mottle + .1) * 1.2) * step(REACH, REACH - .5, np.abs(v))
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Saved', 'blood_clouds.png')
Image.fromarray((np.clip(np.dstack([thick, lit, np.zeros_like(lit)]), 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(W / 1400)).save(out)
print('drew', os.path.abspath(out))
