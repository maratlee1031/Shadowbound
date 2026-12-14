# Builds /Game/SD/Maps/FxGallery: every blood and hit effect of the effect packs, each playing over and
# over (ASDEffectLooper restarts it every few seconds, in the editor's viewport too), its name on the
# floor in front, to pick the fight's effects from.
#   (move an old Content/SD/Maps/FxGallery.umap away first: new_level refuses an existing asset)
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/build_fx_gallery.py -unattended
# env SD_GALLERY_SHOTCAM=1: a fixed camera for test screenshots (Play then can't fly)
#
# Layout: one block of rows a pack, the packs one behind the other along +Y, the pack's name in big
# letters on the floor before its block; the viewer looks along +Y.
import os
import unreal

MAP = '/Game/SD/Maps/FxGallery'
CELL = 360.0        # cm between effects
COLS = 10           # effects a row
PACK_GAP = 700.0    # cm between packs
HEIGHT = 120.0      # a body's chest: where a blow lands
# (pack root, asset class, folders left out, interval, orbit radius, cell, active radius)
# The impact frames fill the whole screen: far apart, each playing only while you stand in front of it.
PACKS = [
    ('RealisticBlood', 'NiagaraSystem', ('/Demo/',), 3.0, 0.0, CELL, 0.0),
    ('BloodFX_Alembic', 'GeometryCache', (), 3.0, 0.0, CELL, 0.0),
    ('Vefects', 'NiagaraSystem', ('/Demo/',), 2.0, 0.0, 900.0, 430.0),
    ('FluidAuraTrail', 'NiagaraSystem', ('/Demo/',), 4.0, 90.0, CELL, 0.0),
]
SCRIPT = {'NiagaraSystem': '/Script/Niagara', 'GeometryCache': '/Script/GeometryCache'}

ar = unreal.AssetRegistryHelpers.get_asset_registry()
ar.search_all_assets(True)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert les.new_level(MAP), 'could not make ' + MAP
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property('default_game_mode', unreal.GameModeBase.static_class())   # Play = fly around

sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 2000), unreal.Rotator(pitch=-45, yaw=60, roll=0))
sun.light_component.set_editor_property('intensity', 3.0)
sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 1000))
sky.light_component.set_editor_property('real_time_capture', True)
eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
ppv.set_editor_property('unbound', True)
pps = ppv.get_editor_property('settings')
pps.set_editor_property('override_auto_exposure_method', True)
pps.set_editor_property('auto_exposure_method', unreal.AutoExposureMethod.AEM_MANUAL)
pps.set_editor_property('override_auto_exposure_bias', True)
pps.set_editor_property('auto_exposure_bias', 11.0)
ppv.set_editor_property('settings', pps)

plane = unreal.load_asset('/Engine/BasicShapes/Plane')
floor_mat = unreal.load_asset('/Game/SD/Gallery/M_GalleryFloorA') or unreal.load_asset('/Engine/BasicShapes/BasicShapeMaterial')


def text(s, loc, size, color):
    t = eas.spawn_actor_from_class(unreal.TextRenderActor, loc, unreal.Rotator(pitch=90, yaw=-90, roll=0))   # flat, read from -Y
    c = t.text_render
    c.set_text(s)
    c.set_editor_property('world_size', size)
    c.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
    c.set_editor_property('vertical_alignment', unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    c.set_text_render_color(unreal.Color(int(color.r * 255), int(color.g * 255), int(color.b * 255), 255))
    for b in t.get_components_by_class(unreal.BillboardComponent):
        b.set_editor_property('visible', False)
    t.set_actor_label('txt_' + s[:40])
    return t


y0 = 0.0
total = 0
width = COLS * CELL
for root, cls, skip, interval, orbit, cell, near in PACKS:
    cols = max(1, int(width // cell))
    flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath(SCRIPT[cls], cls)],
                          package_paths=['/Game/' + root], recursive_paths=True)
    paths = sorted({str(a.package_name) for a in ar.get_assets(flt)} - {''})
    paths = [p for p in paths if not any(s.lower() in p.lower() for s in skip)]
    if not paths:
        unreal.log_warning(f'[SD] fx gallery: nothing in {root}')
        continue
    text(f'{root.replace("_", " ")}  ({len(paths)})', unreal.Vector(width / 2 - CELL / 2, y0 - 250, 2), 120,
         unreal.LinearColor(0.4, 1.0, 0.5, 1.0))
    for i, p in enumerate(paths):
        x = (i % cols) * cell
        y = y0 + (i // cols) * cell
        z = 0.0 if cls == 'GeometryCache' else HEIGHT
        a = eas.spawn_actor_from_class(unreal.SDEffectLooper, unreal.Vector(x, y, z))
        asset = unreal.load_asset(p)
        a.set_editor_property('system' if cls == 'NiagaraSystem' else 'cache', asset)
        # (out of step with each other, so the row isn't one flash)
        a.set_editor_property('interval', interval + 0.13 * (i % 7))
        a.set_editor_property('orbit_radius', orbit)
        a.set_editor_property('active_radius', near)
        a.set_actor_label('fx_' + p.rsplit('/', 1)[1])
        text(p.rsplit('/', 1)[1], unreal.Vector(x, y - 120, 2), 18 if near <= 0 else 40, unreal.LinearColor(1, 1, 1, 1))
        total += 1
    rows = (len(paths) + cols - 1) // cols
    depth = rows * cell
    fl = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(width / 2 - CELL / 2, y0 + depth / 2 - CELL / 2, 1))
    fl.static_mesh_component.set_static_mesh(plane)
    fl.static_mesh_component.set_material(0, floor_mat)
    fl.set_actor_scale3d(unreal.Vector(width / 100.0 + 2, depth / 100.0 + 6, 1))
    fl.set_actor_label('floor_' + root)
    unreal.log(f'[SD] fx gallery {root}: {len(paths)} effects, y {y0:.0f}..{y0 + depth:.0f}')
    y0 += depth + PACK_GAP

eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(width / 2 - CELL / 2, -1300, 500), unreal.Rotator(pitch=-20, yaw=90, roll=0))
if os.environ.get('SD_GALLERY_SHOTCAM'):
    cam = eas.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(width / 2 - CELL / 2, -650, 380), unreal.Rotator(pitch=-22, yaw=90, roll=0))
    cam.set_editor_property('auto_activate_for_player', unreal.AutoReceiveInput.PLAYER0)
les.save_current_level()
unreal.log(f'[SD] fx gallery built: {total} effects -> {MAP}')
