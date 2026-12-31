"""Makes data/texture_limits.json (FSDTextureLimits): how many of the finest layers of each stage texture are left out of the
package. Plain python: limit_textures.py <folder>, where the files of -sdtextures= are (FSDTextureUse). A texture keeps what
was asked for at most in any of them; nothing is left out that was. One that no run saw keeps KEEP pixels."""
import glob, json, os, sys

STAGES = ('/Game/Mishima_DOJO/', '/Game/Dungeon/', '/Game/Singapore_Canal/', '/Game/YunseondoGarden/')
# layers kept beyond what a 3840x2160 screen asked for; below 0 fewer: -1 is what a 1920x1080 one asks for. The garden, one of the
# two biggest, is cut that far, but not the ground they stand on (GROUND): there it showed. (The dojo's throws, seen close, asked
# for a layer more than any run here: 0, not -1)
SPARE = {'/Game/Mishima_DOJO/': 0, '/Game/YunseondoGarden/': -1}
GROUND = ('Ground', 'Moss01')
KEEP = 1024   # never less than this, whatever was asked for: somebody may walk where no run did

full, asked, fixed = {}, {}, set()
files = glob.glob(os.path.join(sys.argv[1], '*.txt'))
for f in files:
    for line in open(f, encoding='utf8'):
        if line.startswith('#'):
            continue
        name, size, use, streams = line.rstrip('\n').split('\t')
        if name.startswith(STAGES):
            full[name] = max(full.get(name, 0), int(size))
            asked[name] = max(asked.get(name, 0), int(use))
            if streams == '0':
                fixed.add(name)   # always in memory, whole: nobody knows how much of it is needed
dropped = {}
for name, size in full.items():
    layers, spare = 0, sum(n for pack, n in SPARE.items() if name.startswith(pack) and not (n < 0 and any(g in name for g in GROUND)))
    while name not in fixed and size >> (layers + 1) >= max(KEEP, asked[name] << spare if spare >= 0 else asked[name] >> -spare):
        layers += 1
    if layers:
        dropped[name] = layers
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), *['..'] * 3, 'data', 'texture_limits.json')
note = 'the finest layers of the stages\' textures that no camera asks for at 3840x2160 (the garden, but for its ground: at 1920x1080): left out of the package (Tools/limit_textures.py)'
json.dump({'note': note, 'dropped': dict(sorted(dropped.items()))}, open(out, 'w', encoding='utf8', newline='\n'), indent=1)
print(len(files), 'runs,', len(full), 'textures,', len(dropped), 'made smaller,', len(fixed), 'left alone')
