# Builds /Game/SD/Maps/Gallery: every animation of every pack on its own character, looping, in
# one place to browse (like the packs' own overview maps, but all packs together).
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/build_gallery.py -unattended
# env SD_GALLERY_LIMIT=n: at most n clips a pack (a quick test build)
#
# Layout: the packs stand side by side along X, each on its own floor plate with its name; inside
# a pack, each folder is a block of rows (folder name on the floor in front), one character a clip
# facing the viewer (-Y), its name and length on the floor at its feet. A clip and its victim clip
# (X / Hit_X, X / X_Hit, atk / hit) play on two characters at the same spot, as the packs author them.
# Copies are shown once: in-place / root-motion twins, the JK pack's UE4/UE5 and root/no-root sets,
# and the clips already copied onto Frank (Frank_Fighting_Set3/Animations/Extra).
import os, re
import unreal

LIMIT = int(os.environ.get('SD_GALLERY_LIMIT', '0'))
MAP = '/Game/SD/Maps/Gallery'
CELL = 420.0        # cm between characters
COLS = 16           # characters a row
PACK_GAP = 900.0    # cm between packs
SKIP_ROOTS = {'SD', 'Developers', 'Collections', 'Engine', 'BloodFX_Alembic', 'RealisticBlood'}
SKIP_PATH = re.compile(r'/Frank_Fighting_Set3/Animations/Extra/|/UE5_Mannequin/|/NoRootMotion/', re.I)
SKIP_NAME = re.compile(r'(aim_?offset|_offset_|^AO_|_AO_|pose$|_poses$)', re.I)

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
sun.light_component.set_editor_property('intensity', 3.0)
sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 1000))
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
pps.set_editor_property('auto_exposure_bias', 11.0)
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


def character(mesh, anim, loc, label):
    a = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, loc, unreal.Rotator(pitch=0, yaw=180, roll=0))   # face -Y
    c = a.skeletal_mesh_component
    c.set_skinned_asset_and_update(mesh) if hasattr(c, 'set_skinned_asset_and_update') else c.set_skeletal_mesh(mesh)
    c.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    c.override_animation_data(anim, True, True, 0.0, 1.0)
    c.set_update_animation_in_editor(True)
    c.set_editor_property('visibility_based_anim_tick_option',
                          unreal.VisibilityBasedAnimTickOption.ONLY_TICK_POSE_WHEN_RENDERED)
    c.set_editor_property('cast_shadow', False)
    c.set_editor_property('ld_max_draw_distance', 9000.0)
    a.set_actor_label(label[:60])
    return a


def is_victim(name):
    n = name.lower()
    return bool(re.search(r'(^|_)hit(_|$)', n)) and not n.startswith('frank_damage') or n.endswith('_hit')


x0 = 0.0
total = 0
npack = 0
max_depth = 0.0
for pk in sorted(packs):
    items = sorted(packs[pk].values(), key=lambda v: (v[1].lower(), v[0].lower()))
    # pair attacker / victim clips anywhere in the pack (victims often sit in their own folder);
    # the pair is shown in the attacker's block
    def pair_key(p):
        n = p.rsplit('/', 1)[1].lower()
        return re.sub(r'(^|_)(hit|atk)(?=_|$)', '', n).replace('__', '_').strip('_')

    by_key = {}
    for p, f in items:
        by_key.setdefault(pair_key(p), []).append(p)
    partner = {}
    for k, ps in by_key.items():
        if len(ps) == 2:
            v = [q for q in ps if is_victim(q.rsplit('/', 1)[1])]
            if len(v) == 1:
                a = ps[0] if ps[1] == v[0] else ps[1]
                partner[a] = v[0]
                partner[v[0]] = None   # placed with its attacker
    cells = []
    for p, f in items:
        if p in partner and partner[p] is None:
            continue
        cells.append((f, [p, partner[p]] if partner.get(p) else [p]))
    if LIMIT:
        cells = cells[:LIMIT]
    if not cells:
        continue
    # place
    y = 0.0
    col = 0
    folder = None
    placed = 0
    for f, group in cells:
        if f != folder:
            if col:
                y += CELL
            col = 0
            y += CELL * 0.8
            text(f.replace('/', ' / ') or '(top)', unreal.Vector(x0 + (COLS - 1) * CELL / 2, y - CELL * 0.55, 30), 60,
                 unreal.LinearColor(1.0, 0.85, 0.3, 1.0), flat=False)
            folder = f
        loc = unreal.Vector(x0 + col * CELL, y, 0)
        names = []
        for q in group:
            anim = unreal.load_asset(q)
            if not anim:
                continue
            skel = anim.get_editor_property('skeleton')
            mp = mesh_for(q, skel.get_path_name() if skel else '')
            if not mp:
                unreal.log_warning(f'[SD] no mesh for {q}')
                continue
            character(unreal.load_asset(mp), anim, loc, q.rsplit('/', 1)[1])
            names.append(f"{q.rsplit('/', 1)[1]}  {anim.get_play_length():.1f}s")
            placed += 1
        if names:
            text('\n'.join(names), unreal.Vector(loc.x, loc.y - 110, 18 if len(names) == 1 else 30),
                 20 if len(names) == 1 else 17, unreal.LinearColor(1, 1, 1, 1), flat=False)
        col += 1
        if col == COLS:
            col = 0
            y += CELL
    depth = y + CELL
    width = COLS * CELL
    # the pack's floor and its name
    fl = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x0 + width / 2 - CELL / 2, depth / 2, 0))
    fl.static_mesh_component.set_static_mesh(plane)
    fl.static_mesh_component.set_material(0, floor_mats[npack % 2])
    fl.set_actor_location(unreal.Vector(x0 + width / 2 - CELL / 2, depth / 2, 1), False, False)
    fl.set_actor_scale3d(unreal.Vector(width / 100.0 + 2, depth / 100.0 + 6, 1))
    fl.set_actor_label('floor_' + pk)
    text(pk.replace('Frank_Pack/', '').replace('_', ' ') + f'  ({placed})',
         unreal.Vector(x0 + width / 2 - CELL / 2, -260, 2), 160, unreal.LinearColor(0.4, 1.0, 0.5, 1.0))
    unreal.log(f'[SD] gallery pack {pk}: {placed} characters, x {x0:.0f}..{x0 + width:.0f}, depth {depth:.0f}')
    total += placed
    x0 += width + PACK_GAP
    npack += 1
    max_depth = max(max_depth, depth)

# one dark ground under everything
gr = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x0 / 2, max_depth / 2, 0))
gr.static_mesh_component.set_static_mesh(plane)
gr.static_mesh_component.set_material(0, ground_mat)
gr.set_actor_scale3d(unreal.Vector(x0 / 100.0 + 60, max_depth / 100.0 + 60, 1))
gr.set_actor_label('ground')

start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(COLS * CELL / 2, -1500, 600), unreal.Rotator(pitch=-20, yaw=90, roll=0))
if os.environ.get('SD_GALLERY_SHOTCAM'):   # a fixed camera for test screenshots (Play then can't fly)
    cam = eas.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(COLS * CELL / 2, -1800, 900), unreal.Rotator(pitch=-28, yaw=90, roll=0))
    cam.set_editor_property('auto_activate_for_player', unreal.AutoReceiveInput.PLAYER0)
unreal.log(f'[SD] actors in the level: {len(eas.get_all_level_actors())}')
les.save_current_level()
unreal.log(f'[SD] gallery built: {total} characters, {len(packs)} packs -> {MAP}')
