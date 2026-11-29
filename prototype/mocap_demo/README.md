# Mocap Silhouette Demo (prototype)

A browser prototype that plays real motion-capture fighting clips on a 3D character
and renders it from the side as a rim-lit silhouette. It checks the art direction for
Silhouette Duel before the C++17 / SFML 3 implementation.

- Each frame, the mocap skeleton's pose is retargeted onto the character in world space.
- An orthographic side camera renders the character in black with a rim light.
- The projection axis follows the direction of each clip's strikes, so kicks and punches
  stay readable in 2D.

## Assets are not in this repository

The character and motion files have use-only licenses: they can be used in a project
but not redistributed as raw files. They live in `raw_assets/` at the repository root,
which is git-ignored (along with every `*.fbx`). **Never commit them.**

Each developer downloads them once and keeps the original file names:

1. **Character (Adobe Mixamo).** On <https://www.mixamo.com>, choose character **Ch15**,
   then Download with Format **FBX Binary (.fbx)** and Pose **T-pose**. Save it as
   `raw_assets/characters/Ch15_nonPBR.fbx`.
2. **Rokoko motion (Rokoko Free Mocap Pack, 263 assets).** Download it from
   <https://www.rokoko.com/resources/download-263-rokoko-motion-capture-assets>. Copy
   every `.fbx` from both `Combat` folders (Rokoko Studio and Rokoko Studio Legacy), plus
   `Misc/WrestlingIntro` and `Sports/Cricket_PickUpandThrow`, into `raw_assets/motions/rokoko/`.
3. **KinemIQ motion (CC0).** Download the free pack from
   <https://kinemiq.itch.io/free-game-animations>. Put the clips from its `FBX` folder into
   `raw_assets/motions/kinemiq/` and `KinemIQ_Mannequin.fbx` into `raw_assets/characters/`
   (the mannequin supplies the skeleton's bind pose).

```
raw_assets/
├── characters/
│   ├── Ch15_nonPBR.fbx
│   └── KinemIQ_Mannequin.fbx
└── motions/
    ├── rokoko/      Rokoko Free Mocap Pack clips
    ├── kinemiq/     KinemIQ clips (CC0 / CC BY)
    ├── mixamo/      Mixamo animations
    └── incoming/    new downloads not sorted yet
```

If the character file is missing, the mocap demo falls back to a procedural capsule figure.

## Run

Double-click `run_demo.bat`. It serves the repository root on
<http://localhost:8770/prototype/mocap_demo/> and opens the page. Keep the console
window open while you watch.

Opening `index.html` directly (`file://`) does not work, because browsers block
loading the FBX files from disk. The page also loads three.js 0.160 from the jsDelivr
CDN, so it needs an internet connection.

**Controls**

| Key or control | Action |
|---|---|
| `1`–`9`, or the list on the left | Select a clip |
| `Space` | Pause or play |
| Speed and time sliders | Slow motion and frame stepping |
| Appearance | Switch between the 3D character and the capsule figure |
| Display options | View the other side, play in place, show the raw skeleton |

## Credits

- Motion capture: Rokoko, Free Mocap Pack (<https://www.rokoko.com>).
- Animations: KinemIQ Free Animation Pack, CC0, from the Universal Animation Library by
  Quaternius (<https://kinemiq.app>, <https://quaternius.com>).
- Character: Adobe Mixamo, Ch15 (<https://www.mixamo.com>).
- Rendering: three.js (MIT License).
