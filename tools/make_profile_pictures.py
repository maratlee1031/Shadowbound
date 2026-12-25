# Makes the tall pictures of the Profile page, data/ui/portraits/<fighter>.jpg: each fighter's photograph (tools/portraits/,
# taken in the game) cut tall round the face, darker towards its edges and black at its foot, where the player's name stands.
#   python tools/make_profile_pictures.py
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'data', 'ui', 'portraits')
SIZE = (672, 948)      # 1.2 times what the page shows at 1080p
# the middle of the picture (a share of the photograph's width), how bright
CUTS = {'cyborg': (0.52, 1.1), 'knight': (0.48, 0.95), 'monk': (0.50, 1.15), 'murdock': (0.50, 1.2), 'oni': (0.56, 1.05), 'twinblast': (0.48, 1.0)}

os.makedirs(OUT, exist_ok=True)
for name, (middle, light) in CUTS.items():
    photo = Image.open(os.path.join(HERE, 'portraits', name + '.jpg')).convert('RGB')
    w, h = photo.size
    # its whole height in the upper seven tenths, the rest falls into the dark
    tall = int(SIZE[1] * 0.8)
    wide = int(w * tall / h)
    photo = np.asarray(photo.resize((wide, tall), Image.LANCZOS)).astype(float) / 255
    left = int(np.clip(middle * wide - SIZE[0] / 2, 0, wide - SIZE[0]))
    picture = np.zeros((SIZE[1], SIZE[0], 3))
    picture[:tall] = photo[:, left:left + SIZE[0]] * light
    y = np.linspace(0, 1, SIZE[1])[:, None, None]
    x = np.linspace(-1, 1, SIZE[0])[None, :, None]
    ease = lambda t: np.clip(t, 0, 1) ** 2 * (3 - 2 * np.clip(t, 0, 1))
    picture *= 1 - ease((y - 0.38) / 0.38)                     # to black at its foot
    picture *= 1 - 0.45 * np.abs(x) ** 3                       # ... and darker at its sides
    grey = picture.mean(-1, keepdims=True)
    picture = grey + (picture - grey) * 0.85                   # a little less colour than in the fight
    Image.fromarray((np.clip(picture, 0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, name + '.jpg'), quality=90)
    print(name)
