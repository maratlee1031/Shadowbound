# Draws the blood moon's face (ours, from numbers alone) to Saved/blood_moon.png: dark seas, craters with rims, bright rays,
# gold and orange, burning towards its foot. Tools/draw_blood_clouds.py draws what drifts across it, Tools/make_blood_moon.py
# brings both into the game.
#   python Tools/draw_blood_moon.py
import os
import numpy as np
from PIL import Image

N = int(os.environ.get('N', 1536))   # (N=600 for a quick look)
rng = np.random.default_rng(12)
y, x = np.mgrid[0:N, 0:N].astype(np.float32)
x, y = (x + .5) / N * 2 - 1, 1 - (y + .5) / N * 2
r = np.sqrt(x * x + y * y)
z = np.sqrt(np.clip(1 - r * r, 0, 1))
P = np.stack([x, y, z], -1)


def noise(p, seed):   # smooth noise in space, so the ball has no seam and its edge is seen aslant
    g = np.random.default_rng(seed).random((32, 32, 32)).astype(np.float32)
    i = np.floor(p).astype(int); f = p - i; f = f * f * (3 - 2 * f); out = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1):
                w = (f[..., 0] if a else 1 - f[..., 0]) * (f[..., 1] if b else 1 - f[..., 1]) * (f[..., 2] if c else 1 - f[..., 2])
                out = out + w * g[(i[..., 0] + a) % 32, (i[..., 1] + b) % 32, (i[..., 2] + c) % 32]
    return out


def fbm(p, seed, n):
    out, w = 0, 0.
    for o in range(n):
        out, w = out + noise(p * 2 ** o + 7.3 * o, seed + o) * .5 ** o, w + .5 ** o
    return out / w


def step(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


warp = np.stack([fbm(P * 2.2 + k * 9, 40 + 10 * k, 4) for k in range(3)], -1) - .5
seas = step(.44, .60, fbm(P * 1.5 + warp * 1.7 + 5.7, 5, 6))
rough = fbm(P * 9, 80, 6)
height = (fbm(P * 5, 60, 7) - .5) * .05 * (1 - .75 * seas)
albedo = .80 - .60 * seas + (rough - .5) * .95 + (fbm(P * 3 + warp, 95, 5) - .5) * .7

for k in range(1500):   # craters: a few great ones, very many small ones, fewer on the seas
    d = rng.normal(size=3); d /= np.linalg.norm(d); d[2] = abs(d[2])
    s = min(.0065 * (1 - rng.random()) ** -.5, .062)
    cx, cy = d[0], d[1]; reach = 2.2 * s
    x0, x1 = [int(np.clip((v + 1) / 2 * N, 0, N)) for v in (cx - reach, cx + reach)]
    y0, y1 = [int(np.clip((1 - v) / 2 * N, 0, N)) for v in (cy + reach, cy - reach)]
    if x1 - x0 < 3 or y1 - y0 < 3:
        continue
    w = (slice(y0, y1), slice(x0, x1)); q = np.linalg.norm(P[w] - d, axis=-1) / s
    q = q * (1 + .10 * (rough[w] - .5) * 4)
    soft = 1 - .7 * seas[min(int((1 - cy) / 2 * N), N - 1), min(int((cx + 1) / 2 * N), N - 1)]
    bowl = np.where(q < 1, (q * q - 1) * .75, 0) + np.exp(-((q - 1) / .16) ** 2) * .38
    height[w] += bowl * s * .30 * soft
    albedo[w] += (np.exp(-((q - 1) / .22) ** 2) * .16 - np.where(q < .85, .10, 0)) * soft

for cx, cy, s, amount in ((-.16, .60, .040, .62), (-.44, .22, .026, .5), (.50, .36, .018, .4)):   # young ones, with rays
    c = np.array([cx, cy, np.sqrt(1 - cx * cx - cy * cy)]); dx, dy = x - cx, y - cy
    q = np.linalg.norm(P - c, axis=-1); a = np.arctan2(dy, dx)
    streak = np.clip(sum(np.sin(a * n + f) for n, f in ((7, .4), (13, 2.), (23, 4.1), (37, 1.))) / 2.6 + .1, 0, 1)
    albedo += amount * (np.exp(-q / (s * 1.6)) + streak ** 1.5 * np.exp(-q / (s * 9)) * .7 * (rough * 2 - .35).clip(0)) * (.3 + rough)

gy, gx = np.gradient(height, 2 / N)
relief = np.clip(1 + (gx * .75 - gy * .66) * .55, .45, 1.5)   # (light from the upper left)
v = np.clip(albedo, .05, 1.3) * relief
v = .56 + (v - .50) * .40                                           # its seas a darker gold, not black
v *= .62 + .38 * step(0, .55, z)                                    # a little darker to the edge: it is a ball
hot = np.exp(-(((x - .08) / .50) ** 2 + ((y + .55) / .42) ** 2))    # and burning low in its face
v = np.clip(v * (.80 + .35 * step(-.9, .9, -y)) + hot * .55 * (.55 + .9 * v), 0, 1.35)
at = (0, .22, .45, .70, .95, 1.35)                                  # from a burnt orange over gold to a white heat
rgb = np.stack([np.interp(v, at, c) for c in ((.10, .42, .80, 1., 1., 1.), (.012, .075, .25, .47, .74, .95), (.002, .006, .018, .07, .26, .66))], -1).astype(np.float32)
rgb = np.clip(rgb, 0, 1)
srgb = np.where(rgb <= .0031308, rgb * 12.92, 1.055 * rgb ** (1 / 2.4) - .055)
edge = np.clip((1 - r) * N / 2 / 1.5, 0, 1)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Saved', 'blood_moon.png')
Image.fromarray((np.dstack([srgb, edge]) * 255).astype(np.uint8)).resize((1024, 1024), Image.LANCZOS).save(out)
print('drew', os.path.abspath(out))
