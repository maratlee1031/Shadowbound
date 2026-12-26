"""The pictures behind the Profile page (data/ui/heroes/<fighter>.jpg, 1920 x 1080): each fighter as the winner of a match, in
that light, taken from the game itself; darker at the foot and to the right, where the page writes.

    python tools/make_heroes.py oni=shot.png knight=shot.png ..
"""
import os
import sys

import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "ui", "heroes")


def shaded(picture):
    a = np.asarray(picture.convert("RGB").resize((1920, 1080), Image.LANCZOS)).astype(np.float32)
    x, y = np.arange(1920)[None, :] / 1920.0, np.arange(1080)[:, None] / 1080.0
    smooth = lambda v, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((v - a) / (b - a), 0, 1))
    keep = (1 - 0.8 * smooth(y, 0.6, 0.86)) * (1 - 0.9 * smooth(x, 0.42, 0.52)) * (1 - 0.85 * smooth(x, 0.4, 0.46) * (1 - smooth(y, 0.24, 0.34))) * (0.55 + 0.45 * smooth(y, 0.0, 0.14))
    return Image.fromarray(np.clip(a * keep[..., None], 0, 255).astype(np.uint8))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for one in sys.argv[1:]:
        name, path = one.split("=", 1)
        shaded(Image.open(path)).save(os.path.join(OUT, name + ".jpg"), quality=90)
        print(name)
