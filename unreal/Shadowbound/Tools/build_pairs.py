# Builds /Game/SD/Maps/Pairs: every move for two in the packs (an attacker's clip and its victim's, made to play
# together: executions, finishers, counters, throws, X / Hit_X), each pair looping on two bodies side on, as far
# apart as they stand in a fight (pair_spacing.py), in step (ASDMovePair), the weapon in hand, grouped by weapon
# and numbered; and the pairs made in this project (Frank_Fighting_Set3/Animations/Extra/Scenes: an attacker's
# single clip and a victim clip made for it) in an area of their own. Writes the numbered list to
# raw_assets/move_gallery/PAIRS.md.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/build_pairs.py -unattended
# (shares the helpers of build_gallery.py, copied: that script builds its map as it runs)
# env SD_GALLERY_LIMIT=n: at most n pairs a weapon (a quick test build)
#
# Layout (X runs to the left as you look at it, so everything is placed along -X): the weapons stand side by side, each on its own floor plate with its name; inside one, rows of
# pairs seen from the front (-Y), the number and the two clips' names at their feet. Copies are shown once:
# in-place / root-motion twins, the JK pack's UE4/UE5 sets, the cinematic twins of a skill, and the clips
# already copied onto Frank (Frank_Fighting_Set3/Animations/Extra).
import json, os, re, sys
import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pair_spacing

LIMIT = int(os.environ.get('SD_GALLERY_LIMIT', '0'))
MAP = os.environ.get('SD_PAIRS_MAP', '/Game/SD/Maps/Pairs')
CELL = 620.0        # cm between pairs in a row ...
ROW = 420.0         # ... and between rows
COLS = 6            # pairs a row
PACK_GAP = 600.0    # cm between packs
SKIP_ROOTS = {'Unity_Scythe', 'SD', 'Developers', 'Collections', 'Engine', 'BloodFX_Alembic', 'RealisticBlood'}
SKIP_PATH = re.compile(r'/Animations?/Extra/(?!Scenes/)|/UE5_Mannequin/|/NoRootMotion/', re.I)
SKIP_NAME = re.compile(r'(aim_?offset|_offset_|^AO_|_AO_|pose$|_poses$|_cine$|_cine_|airborne$|moves_guard$)', re.I)   # (the last two: no move for two)

ar = unreal.AssetRegistryHelpers.get_asset_registry()
ar.search_all_assets(True)


def assets_of(cls):
    flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath('/Script/Engine', cls)],
                          package_paths=['/Game'], recursive_paths=True)
    return ar.get_assets(flt)


def pack_of(path):
    bits = path.split('/')          # '', 'Game', root, ...
    if bits[2] == 'Frank_Pack' and len(bits) > 4:
        return bits[2] + '/' + bits[3]
    return bits[2]


# ---------------------------------------------------------------- meshes by skeleton
meshes = {}   # skeleton path -> [mesh paths]
for a in assets_of('SkeletalMesh'):
    p = str(a.package_name)
    if p.split('/')[2] in SKIP_ROOTS:
        continue
    m = unreal.load_asset(p)
    s = m.get_editor_property('skeleton') if m else None
    if s:
        meshes.setdefault(s.get_path_name(), []).append(p)


def mesh_for(anim_path, skel_path):
    cands = meshes.get(skel_path, [])
    if not cands:
        return None
    pk = pack_of(anim_path)
    same = [c for c in cands if pack_of(c) == pk]
    pick = sorted(same or cands, key=lambda c: (('weapon' in c.lower()) or ('prop' in c.lower()), len(c)))
    return pick[0]


# ---------------------------------------------------------------- the clips, deduplicated
def key_of(name):
    k = name.lower()
    for s in ('ue4m_', 'ue5m_', 'root_', '_root', '_rootmotion', '_inplace', '_in_place', '_ip', '_rm', '_0h'):
        k = k.replace(s, '')
    return k


def prefer(path):   # lower is better: root motion over in place, UE4 over UE5
    p = path.lower()
    return (0 if ('_rm' in p or 'root' in p or 'rootmotion' in p) else 1, 0 if 'ue4' in p else 1, len(p))


packs = {}   # pack -> {key: (path, folder)}
for a in assets_of('AnimSequence'):
    p = str(a.package_name)
    root = p.split('/')[2]
    if root in SKIP_ROOTS or SKIP_PATH.search(p):
        continue
    name = p.rsplit('/', 1)[1]
    if SKIP_NAME.search(name):
        continue
    pk = pack_of(p)
    folder = p[len('/Game/' + pk) + 1:].rsplit('/', 1)[0] if p.count('/') > len(pk.split('/')) + 2 else ''
    # the folder without in-place / root-motion variants, so twins land in the same block
    fkey = re.sub(r'(_?(ip|rm|inplace|in_place|rootmotion|root_motion))(?=/|$)', '', folder, flags=re.I)
    # shown in blocks by the top category (02_Attack, 08_Hit, Frank_Assassin ...), not every
    # small subfolder (one row each made some packs a kilometre deep)
    parts = [x for x in fkey.split('/') if x.lower() not in
             ('animations', 'animation', 'anims', 'anim', 'sequence', 'sequences', 'fbx', '')]
    group = parts[0] if parts else ''
    d = packs.setdefault(pk, {})
    k = (fkey.lower(), key_of(name))
    if k not in d or prefer(p) < prefer(d[k][0]):
        d[k] = (p, group)

# ---------------------------------------------------------------- the level
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
# (an old Gallery.umap is moved away by the caller first: new_level refuses an existing asset)
assert les.new_level(MAP), 'could not make ' + MAP
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
ws = world.get_world_settings()
ws.set_editor_property('default_game_mode', unreal.GameModeBase.static_class())   # Play = fly around

sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 2000), unreal.Rotator(pitch=-45, yaw=60, roll=0))   # light the fronts (they face -Y)
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)   # (nothing to bake)
sun.light_component.set_editor_property('intensity', 3.0)
sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 1000))
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property('real_time_capture', True)
sky.light_component.set_editor_property('intensity', 1.0)
eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
# a fixed exposure, so the floors don't blow out to white
ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
ppv.set_editor_property('unbound', True)
pps = ppv.get_editor_property('settings')
pps.set_editor_property('override_auto_exposure_method', True)
pps.set_editor_property('auto_exposure_method', unreal.AutoExposureMethod.AEM_MANUAL)
pps.set_editor_property('override_auto_exposure_bias', True)
pps.set_editor_property('auto_exposure_bias', 11.8)
ppv.set_editor_property('settings', pps)

plane = unreal.load_asset('/Engine/BasicShapes/Plane')


def flat_material(name, rgb):
    """A plain lit colour (rough, not shiny), made once under /Game/SD/Gallery."""
    path = '/Game/SD/Gallery/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    mel = unreal.MaterialEditingLibrary
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, '/Game/SD/Gallery', unreal.Material, unreal.MaterialFactoryNew())
    col = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 0)
    col.set_editor_property('constant', unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    mel.connect_material_property(col, '', unreal.MaterialProperty.MP_BASE_COLOR)
    rough = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 200)
    rough.set_editor_property('r', 0.9)
    mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(path)
    return m


floor_mats = [flat_material('M_GalleryFloorA', (0.06, 0.16, 0.06)), flat_material('M_GalleryFloorB', (0.05, 0.10, 0.16))]
ground_mat = flat_material('M_GalleryGround', (0.03, 0.03, 0.03))


def text(s, loc, size, color, flat=True):
    t = eas.spawn_actor_from_class(unreal.TextRenderActor, loc,
                                   unreal.Rotator(pitch=90, yaw=-90, roll=0) if flat else unreal.Rotator(pitch=0, yaw=-90, roll=0))
    c = t.text_render
    c.set_text(s)
    c.set_editor_property('world_size', size)
    c.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
    c.set_editor_property('vertical_alignment', unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    c.set_text_render_color(unreal.Color(int(color.r * 255), int(color.g * 255), int(color.b * 255), 255))
    for b in t.get_components_by_class(unreal.BillboardComponent):   # the editor's T+ icon
        b.set_editor_property('visible', False)
    t.set_actor_label('txt_' + s[:40])
    return t


def stand(pair, distance, meshes_, loc, label):
    """the pair on two bodies at loc, the weapon in the attacker's hand"""
    a = eas.spawn_actor_from_class(unreal.SDMovePair, loc, unreal.Rotator(pitch=0, yaw=180, roll=0))   # the attacker on the left
    for k, v in (('attacker_mesh', meshes_[0]), ('victim_mesh', meshes_[1]), ('attacker_clip', pair.clips[0]), ('victim_clip', pair.clips[1]),
                 ('distance', distance), ('from_behind', pair.behind)):
        a.set_editor_property(k, v)
    if pair.held:
        a.set_editor_property('weapon', pair.held.mesh)
        a.set_editor_property('right_grip', pair.held.hands[0])
        if len(pair.held.hands) > 1:
            a.set_editor_property('two_weapons', True)
            a.set_editor_property('left_grip', pair.held.hands[1])
    a.set_actor_label(label[:60])
    return a


# ---------------------------------------------------------------- the pairs
# by what the attacker holds; the first that fits. Spears and halberds are left out (None): nobody in the game has one
WEAPONS = [(None, r'spear|glaive|halberd|/sc_au'), ('Unarmed', r'dualfighter|fighter_animations|finisher_animations|boxer|fighting_set|mixamo|paired_(?!knife)'),
           ('Dual blades', r'dual|orientalism'), ('Nodachi', r'nodachi'), ('Katana', r'katana'), ('Dagger', r'assassin|rogue|knife'),
           ('Axe', r'_axe_'), ('Mace', r'_mace_'), ('Sword and shield', r'protector_sword|critical_warrior'), ('Great sword', r'greatsword'),
           ('Sword', r'cruel_sword|frank_sword2'), ('Hammer', r'hammer'), ('Scythe', r'scythe'), ('Whip', r'whip'),
           ('Others', r'.')]   # the stealth kills, the two-handed one: the packs do not say with what


def weapon_of(path):
    p = path.lower()
    return next(w for w, rx in WEAPONS if re.search(rx, p))


# the weapons the game's own characters hold, for the packs' bare hands
PROPS = {c: pair_spacing.Held(d['props']) for c, d in json.load(open(pair_spacing.KOMBAT, encoding='utf-8'))['characters'].items()
         if c in ('aurora', 'twinblast', 'cyborg')}
ONE_BLADE = pair_spacing.Held(json.load(open(pair_spacing.KOMBAT, encoding='utf-8'))['characters']['twinblast']['props'][:1])
HELD = {w: h for w, h in {'Spear': PROPS.get('aurora'), 'Dual blades': PROPS.get('twinblast'), 'Dagger': PROPS.get('cyborg'),
        'Katana': ONE_BLADE, 'Nodachi': ONE_BLADE, 'Sword': ONE_BLADE, 'Great sword': ONE_BLADE, 'Sword and shield': ONE_BLADE,
        'Axe': ONE_BLADE, 'Mace': ONE_BLADE}.items() if h is not None}   # (Aurora, the spear's holder, left the roster)


# the bodies Aurora's own scenes were made on (the mannequin of their skeleton has other legs)
OWN_BODIES = [json.load(open(pair_spacing.KOMBAT, encoding='utf-8'))['characters'][c]['mesh'].split('.')[0] for c in ('aurora', 'murdock') if c in json.load(open(pair_spacing.KOMBAT, encoding='utf-8'))['characters']]


def held_in(weapon, path):
    own = re.search(r'/SC_(AU|TB)', path)
    return (PROPS.get('aurora') if own.group(1) == 'AU' else PROPS.get('twinblast')) if own else HELD.get(weapon)


def victim_and_key(path):
    """whether the clip is the victim's, and the key the two clips of a pair share (the packs' ways of naming one)"""
    n = re.sub(r'_seq$', '', path.rsplit('/', 1)[1].lower())
    if 'executed' in n or 'ambushed' in n:                 # GhostSamurai, Protector: X_Execution / X_Executed, X_Ambush / X_Ambushed
        return True, n.replace('executed', 'execution').replace('ambushed', 'ambush')
    if re.search(r'_(att|vic)$', n):                       # RamsterZ: X_Att / X_Vic
        return n.endswith('vic'), n[:-4]
    if re.search(r'(^|_)target_\d+$', n):                  # the AS packs: Execution_01 / Target_01 (Exeution_Target_01 in one)
        return True, re.sub(r'(^|_)target_', r'\1execution_', re.sub(r'exe(c)?ution_', '', n))
    n = n.replace('exeution', 'execution')
    if re.search(r'finisher_?\d+_[12]$', n):               # Orientalism, Rogue: finisher_N_1 / _2
        return n.endswith('_2'), n[:-2]
    if 'cruel_sword' in path.lower() and re.search(r'_[ab]$', n):   # Cruel Sword Finisher: X_A / X_B
        return n.endswith('_b'), n[:-2]
    victim = bool(re.search(r'(^|_)hit(_|$)', n)) and not n.startswith('frank_damage') or n.endswith('_hit')
    return victim, re.sub(r'(^|_)(hit|atk)(?=_|$)', '', n).replace('__', '_').strip('_')


VARIANT = re.compile(r'_(inplace|in_place|root|rootmotion|root_motion|rm|ip|sample)(?=_|$)')


def tail_of(path):   # the clip's folder and its variant (in place, root motion ...): what a pair's two clips share
    folder, name = path.rsplit('/', 1)
    return folder.lower(), VARIANT.findall(name.lower())


groups = {}   # weapon -> [(pack, attacker, victim)]
for pk in sorted(packs):
    by_key = {}   # one pair a move, whatever variants the pack has of it (in place, root motion, a sample)
    for p, f in packs[pk].values():
        v, k = victim_and_key(p)
        by_key.setdefault(VARIANT.sub('', k), ([], []))[1 if v else 0].append(p)
    for k, (atk, vic) in sorted(by_key.items()):
        if atk and vic:
            a = min(atk, key=prefer)
            v = min(vic, key=lambda q: (tail_of(q)[0] != tail_of(a)[0], tail_of(q)[1] != tail_of(a)[1], prefer(q)))
            groups.setdefault(weapon_of(a), []).append((pk, a, v))

# pairs the packs' names do not give away
EXTRA = [('Rogue', '/Game/Rogue/Anims/anim_volume2/Root/assassination/attacker_assassin%d' % n,
           '/Game/Rogue/Anims/anim_volume2/Root/assassination/hitted_assassin%d' % n) for n in (1, 2, 3)]
FRANK = '/Game/Frank_Damages/Animations/11_Critical_Attack_Set/Frank_Damage_Critical_Warrior'
EXTRA += [('Frank_Damages', FRANK, FRANK + '_Hit2')]
RAPID = '/Game/Frank_Fighting_Set3/Animations/Extra/DualFighter/DF_%s_Rapid_Combo_ALL_Root'
EXTRA += [('DualFighter', RAPID % 'Attack', RAPID % 'Damage')]
for pk, a, v in EXTRA:
    if unreal.EditorAssetLibrary.does_asset_exist(a) and unreal.EditorAssetLibrary.does_asset_exist(v):
        groups.setdefault(weapon_of(a), []).append((pk, a, v))

# a pair keeps its number for good (people pick moves by it): the ones of the list before, and new ones after them
LIST = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'raw_assets', 'move_gallery', 'PAIRS.md'))
known = {}
if os.path.exists(LIST):
    for line in open(LIST, encoding='utf-8'):
        c = [x.strip() for x in line.split('|')]
        if len(c) > 5 and c[1].isdigit():
            known[(c[2], c[3], c[4])] = int(c[1])


def id_of(pair):
    return pair[0], pair[1].rsplit('/', 1)[1], pair[2].rsplit('/', 1)[1]


groups.pop(None, None)
new = set()
order = [w for w, _ in WEAPONS if w and w != 'Unarmed' and w != 'Others'] + ['Unarmed', 'Others']
for w in order:
    for pair in groups.get(w, []):
        if id_of(pair) not in known:
            known[id_of(pair)] = max(known.values(), default=0) + 1
            new.add(id_of(pair))
    groups.get(w, []).sort(key=lambda pair: known[id_of(pair)])
TITLES = {'SC_TB%d' % (i + 1): t for i, t in enumerate((
    'video 1: wild cuts, pulled down', 'video 2: fast cuts, dash through', 'video 3: spinning rising slash',
    'video 4: launched, cut in the air, slammed', 'video 5: thrown up, storm of thrusts', 'cut to the knees, both blades down',
    'run through, held up, drilled', 'wheel of blades', 'flies right through'))}
x0 = 0.0
made = 0
max_depth = 0.0
lines = ['# Moves for two in the packs', '', 'Built by unreal/Shadowbound/Tools/build_pairs.py into /Game/SD/Maps/Pairs. '
         'Each number stands on the floor in front of its pair.', '']
for npack, w in enumerate(x for x in order if groups.get(x)):
    cells = groups[w][:LIMIT] if LIMIT else groups[w]
    lines += ['## ' + w, '', '| # | pack | attacker | victim | apart | length |', '|---|---|---|---|---|---|']
    y = ROW * 0.8
    col = 0
    pairs = [pair_spacing.Pair(pk, a, v, held_in(weapon_of(a), a)) for pk, a, v in cells]
    for pair, distance in zip(pairs, pair_spacing.space(pairs)):
        bodies = []
        for clip, path in zip(pair.clips, (pair.attacker, pair.victim)):
            skel = clip.get_editor_property('skeleton')
            m = mesh_for(path, skel.get_path_name() if skel else '')
            bodies.append(unreal.load_asset(m) if m else None)
        if '/SC_AU' in pair.attacker:
            bodies = [unreal.load_asset(b) for b in (OWN_BODIES * 2)[:2]]   # (one body twice, now Aurora is gone)
        number = known[id_of((pair.pack, pair.attacker, pair.victim))]
        made += 1
        loc = unreal.Vector(x0 - col * CELL, y, 0)
        an, vn = pair.name, pair.victim.rsplit('/', 1)[1]
        stand(pair, distance, bodies, loc, f'{number} {an}')
        text(f'#{number}' + (' NEW' if id_of((pair.pack, pair.attacker, pair.victim)) in new else ''), unreal.Vector(loc.x, loc.y - 190, 66), 60, unreal.LinearColor(1.0, 0.85, 0.3, 1.0), flat=False)
        text(f'{TITLES.get(an, an)}\n{vn}', unreal.Vector(loc.x, loc.y - 190, 17), 16, unreal.LinearColor(1, 1, 1, 1), flat=False)
        length = max(c.get_play_length() for c in pair.clips)
        lines.append(f'| {number} | {pair.pack} | {an} | {vn} | {distance} cm | {length:.1f}s |')
        col += 1
        if col == COLS:
            col = 0
            y += ROW
    lines.append('')
    depth = y + ROW
    width = min(COLS, len(cells)) * CELL
    fl = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x0 - width / 2 + CELL / 2, depth / 2, 1))
    fl.static_mesh_component.set_static_mesh(plane)
    fl.static_mesh_component.set_material(0, floor_mats[npack % 2])
    fl.set_actor_scale3d(unreal.Vector(width / 100.0 + 2, depth / 100.0 + 6, 1))
    fl.set_actor_label('floor_' + w)
    text(f'{w}  ({len(cells)})', unreal.Vector(x0 - width / 2 + CELL / 2, -260, 2), min(160, width / 12), unreal.LinearColor(0.4, 1.0, 0.5, 1.0))
    unreal.log(f'[SD] pairs {w}: {len(cells)}')
    x0 -= width + PACK_GAP
    max_depth = max(max_depth, depth)

gr = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x0 / 2, max_depth / 2, 0))
gr.static_mesh_component.set_static_mesh(plane)
gr.static_mesh_component.set_material(0, ground_mat)
gr.set_actor_scale3d(unreal.Vector(-x0 / 100.0 + 60, max_depth / 100.0 + 60, 1))
gr.set_actor_label('ground')
eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-(COLS - 1) * CELL / 2, -1000, 450), unreal.Rotator(pitch=-16, yaw=90, roll=0))
les.save_current_level()
os.makedirs(os.path.dirname(LIST), exist_ok=True)
open(LIST, 'w', encoding='utf-8').write('\n'.join(lines))
unreal.log(f'[SD] pairs built: {made} pairs -> {MAP}, list {LIST}')
