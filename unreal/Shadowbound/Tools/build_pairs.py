# Builds /Game/SD/Maps/Pairs: the moves for two people pick throws and executions from, by number. Which ones, and
# their numbers, come from the hand-over notes' list (lists/pairs.md, the rows whose clips are still here); each pair
# loops on two bodies side on, as far apart as they stand in a fight (pair_spacing.py), in step (ASDMovePair), the
# weapon in hand, its number over its head. The attacker stands on the left. A green OTHER SIDE says that the victim
# ends up on the attacker's other side in a fight, as a throw back should ("steps behind": the attacker goes behind
# the victim first, as SHURA's does). In front of all: the moves to pick from for the fighters without a throw back.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/build_pairs.py -unattended
# env SD_PAIRS_LIST: the list; SD_PAIRS_MAP: the map to make; SD_PAIRS_OUT: a text file for what was measured
#
# Layout (X runs to the left as you look at it, so everything is placed along -X): the weapons stand side by side,
# each on its own floor plate with its name; inside one, rows of pairs seen from the front (-Y).
import json, os, re, sys
import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pair_spacing

MAP = os.environ.get('SD_PAIRS_MAP', '/Game/SD/Maps/Pairs')
LIST = os.environ.get('SD_PAIRS_LIST', 'D:/AOOP/Final_Project/Shadowbound_handoff/lists/pairs.md')
OUT = os.environ.get('SD_PAIRS_OUT', '')
CELL = 700.0        # cm between pairs in a row ...
ROW = 480.0         # ... and between rows
COLS = 6            # pairs a row
PACK_GAP = 600.0    # cm between the weapons
# the fighters without a throw back: the moves named for them (first), and the weapons whose others fit them
WANTED = (('GAUNTLET', (114, 99, 101), ('Unarmed',)), ('AEGIS', (68,), ('Sword and shield', 'Axe', 'Mace', 'Sword')),
          ('STILETTO', (133, 47), ('Dagger', 'Stealth kill')))
MOST = 9            # moves for each of them in front

ar = unreal.AssetRegistryHelpers.get_asset_registry()
ar.search_all_assets(True)

# ---------------------------------------------------------------- the level
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
# (new_level refuses an existing map: delete the old one first, or give another SD_PAIRS_MAP)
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


# ---------------------------------------------------------------- the clips of the list
where = {}   # clip name (lower case) -> its paths
for a in ar.get_assets(unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'AnimSequence')],
                                       package_paths=['/Game'], recursive_paths=True)):
    p = str(a.package_name)
    where.setdefault(p.rsplit('/', 1)[1].lower(), []).append(p)
FITTED = ('/Game/Frank_Fighting_Set3/', '/Game/Orientalism_Dual_Blade_Anim_Set/')   # the sets the fighters' bodies play


def clips_of(attacker, victim):
    """the two clips to show (from one set, the fighters' own first), and the pack's own two"""
    best = None
    for prefix in ('', 'c_'):
        for a in where.get(prefix + attacker.lower(), []):
            for vp in ('', 'c_'):
                for v in where.get(vp + victim.lower(), []):
                    if a.split('/')[2] != v.split('/')[2] or ('/Root/' in a) != ('/Root/' in v) or '/Inplace/' in a + v or '/Sample/' in a + v:
                        continue
                    order = next((i for i, f in enumerate(FITTED) if a.startswith(f)), 2), prefix != vp, prefix
                    if best is None or order < best[0]:
                        best = order, a, v
    own = [next((p for p in where.get(n.lower(), []) if '/Root/' in p and '/Extra/' not in p), None) for n in (attacker, victim)]
    return (best[1], best[2], own if all(own) else None) if best else None


WEAPONS = [('Spear', r'spear|halberd|/sc_au'), ('Unarmed', r'dualfighter|fighter_animations|finisher_animations|boxer|fighting_set'),
           ('Stealth kill', r'stealth_kill'), ('Dual blades', r'dual'), ('Katana', r'katana'), ('Dagger', r'assassin|rogue'),
           ('Axe', r'_axe_'), ('Mace', r'_mace_'), ('Sword and shield', r'protector_sword|critical_warrior'),
           ('Great sword', r'greatsword|2handed'), ('Sword', r'frank_sword2')]
ORDER = ['Unarmed', 'Sword and shield', 'Dagger', 'Stealth kill', 'Dual blades', 'Katana', 'Sword', 'Great sword', 'Axe', 'Mace', 'Spear']


def weapon_of(pack, name):
    p = (pack + '/' + name).lower().replace('orientalism_dual_blade_anim_set', 'dual')
    return next(w for w, rx in WEAPONS if re.search(rx, p))


# ---------------------------------------------------------------- the bodies and what they hold
FIGHTERS = json.load(open(pair_spacing.KOMBAT, encoding='utf-8'))['characters']
body = {c: unreal.load_asset(d['mesh'].split('.')[0]) for c, d in FIGHTERS.items()}   # (the knight's: the mannequin he is played on)
# bodies without a gun of their own (MURDOCK's, TWINBLAST's and WRAITH's fly about: the game hides them)
body['frank'] = unreal.load_asset('/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes')
body['blades'] = unreal.load_asset('/Game/Orientalism_Dual_Blade_Anim_Set/Animation/Skeleton/SK_Mannequin')


def held(fighter, count=1, mesh=None):
    props = [dict(p, **({'mesh': mesh} if mesh else {})) for p in FIGHTERS[fighter]['props'][:count]]
    return pair_spacing.Held(props)


PROTECTOR = '/Game/Protector/Protector/Weapon/Mesh/'
BY = {'Unarmed': ('frank', None), 'Sword and shield': ('knight', held('knight')), 'Dagger': ('cyborg', held('cyborg')),
      'Stealth kill': ('cyborg', held('cyborg')), 'Dual blades': ('blades', held('twinblast', 2)), 'Katana': ('oni', held('oni')),
      'Sword': ('oni', held('oni')), 'Great sword': ('knight', held('knight', mesh=PROTECTOR + 'SM_Sword01')),
      'Axe': ('knight', held('knight', mesh=PROTECTOR + 'SM_Axe01')), 'Mace': ('knight', held('knight', mesh=PROTECTOR + 'SM_Mace01')),
      'Spear': ('frank', None)}   # (nobody in the game holds a spear)
OWN = {'Protector': '/Game/Protector/Mannequin/Character/Mesh/SK_Mannequin',
       'Unleashed_Boxer': '/Game/Unleashed_Boxer/Demo/UEmannequin/Skeleton/SK_Mannequin'}   # clips no fighter's body plays

rows, seen = [], set()
for line in open(LIST, encoding='utf-8'):
    c = [x.strip() for x in line.split('|')]
    if len(c) > 6 and c[1].isdigit() and c[5] == '\u5728' and int(c[1]) not in seen:   # ("still here")
        seen.add(int(c[1]))
        rows.append((int(c[1]), c[2], c[3], c[4]))
pairs, lost = [], []
for number, pack, an, vn in rows:
    found = clips_of(an, vn)
    if not found:
        lost.append(number)
        continue
    a, v, source = found
    pair = pair_spacing.Pair(pack, a, v, BY[weapon_of(pack, an)][1], name=an, source=source)
    pair.number, pair.vname, pair.weapon = number, vn, weapon_of(pack, an)
    fitted = a.startswith(FITTED)
    who = BY[pair.weapon][0]
    pair.bodies = [body[who], body[{'knight': 'frank', 'blades': 'oni'}.get(who, 'knight')]] if fitted else [unreal.load_asset(OWN[a.split('/')[2]])] * 2
    pairs.append(pair)
for pair, d in zip(pairs, pair_spacing.space(pairs)):
    pair.distance = d
    pair.other = pair.swaps(d) != pair.behind   # (one from behind starts with the attacker going behind the victim)
by_number = {p.number: p for p in pairs}


def show(pair, x, y, wanted=False):
    pair.at = x, y
    if wanted:
        log.append(f'front #{pair.number} at {x:.0f}:{y:.0f}')
    stand(pair, pair.distance, pair.bodies, unreal.Vector(x, y, 0), f'#{pair.number} {pair.name}')
    text(f'#{pair.number}', unreal.Vector(x, y + 90, 330), 90 if wanted else 70, unreal.LinearColor(1.0, 0.85, 0.3, 1.0), flat=False)
    if pair.other:
        text('OTHER SIDE' + (' (steps behind)' if pair.behind else ''), unreal.Vector(x, y + 90, 268), 32, unreal.LinearColor(0.3, 1.0, 0.4, 1.0), flat=False)
    text(f'{pair.name}\n{pair.vname}', unreal.Vector(x, y - 190, 17), 16, unreal.LinearColor(1, 1, 1, 1), flat=False)


def plate(name, title, x_right, width, y_from, y_to, mat):
    fl = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x_right - width / 2, (y_from + y_to) / 2, 1))
    fl.static_mesh_component.set_static_mesh(plane)
    fl.static_mesh_component.set_material(0, mat)
    fl.set_actor_scale3d(unreal.Vector(width / 100.0, (y_to - y_from) / 100.0, 1))
    fl.set_actor_label('floor_' + name)
    text(title, unreal.Vector(x_right - width / 2, y_from + 130, 2), min(150, width / (0.62 * len(title))), unreal.LinearColor(0.4, 1.0, 0.5, 1.0))


# in front: what to pick a throw back from, one plate a fighter, side by side
log = []
FRONT = -3200.0
x0 = 0.0
for i, (fighter, named, weapons) in enumerate(WANTED):
    more = sorted((p for p in pairs if p.weapon in weapons and p.other and p.number not in named
                   and not re.search(r'_(Ledge|Top)_', p.name)),
                  key=lambda p: (p.behind, p.number))   # (Ledge, Top: from a height, no use on a flat floor)
    picks = [by_number[n] for n in named if n in by_number] + more
    picks = picks[:MOST]
    log.append(f'{fighter}: ' + ' '.join(f"#{p.number}{'' if p.other else '(same side)'}{'(behind)' if p.behind else ''}" for p in picks))
    for j, p in enumerate(picks):   # (every other row aside, so that no number hides another)
        show(p, x0 - (j % 3 + (0.4, 0.8)[j // 3 % 2]) * CELL * 1.2, FRONT + 500 + (j // 3) * ROW * 1.2, True)
    plate(fighter, f'{fighter}: THROW BACK', x0, CELL * 3.6, FRONT, FRONT + 500 + 2.7 * ROW * 1.2, floor_mats[i % 2])
    x0 -= CELL * 3.6 + 300
right, x0 = x0, 0.0

# behind them: every pair, by weapon
deepest = 0.0
for i, w in enumerate(ORDER):
    cells = sorted((p for p in pairs if p.weapon == w), key=lambda p: p.number)
    if not cells:
        continue
    for j, p in enumerate(cells):
        show(p, x0 - (j % COLS + (0.3, 0.7)[j // COLS % 2]) * CELL, 500 + (j // COLS) * ROW)
    width, depth = max(2, min(COLS, len(cells))) * CELL, 500 + ((len(cells) - 1) // COLS + 0.7) * ROW
    plate(w, f'{w}  ({len(cells)})', x0, width, 0, depth, floor_mats[i % 2])
    x0 -= width + PACK_GAP
    deepest = max(deepest, depth)

left = min(right, x0)
gr = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(left / 2, (FRONT + deepest) / 2, 0))
gr.static_mesh_component.set_static_mesh(plane)
gr.static_mesh_component.set_material(0, ground_mat)
gr.set_actor_scale3d(unreal.Vector(-left / 100.0 + 60, (deepest - FRONT) / 100.0 + 60, 1))
gr.set_actor_label('ground')
START = unreal.Vector(-CELL * 1.8, FRONT - 700, 420), unreal.Rotator(pitch=-16, yaw=90, roll=0)
eas.spawn_actor_from_class(unreal.PlayerStart, *START)
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(*START)   # where the map opens
assert les.save_current_level(), 'not saved: ' + MAP
log += [f"#{p.number} {p.name} | {p.weapon} | {p.distance} cm | {'other side' if p.other else '-'} | {'behind' if p.behind else ''} | "
        f"{max(c.get_play_length() for c in p.clips):.1f}s | {p.attacker} | {p.at[0]:.0f}:{p.at[1]:.0f}" for p in pairs]
log.append(f'{len(pairs)} pairs of {len(rows)}; not found: {lost}')
if OUT:
    open(OUT, 'w', encoding='utf-8').write('\n'.join(log))
unreal.log('[SD] pairs built: ' + log[-1])
