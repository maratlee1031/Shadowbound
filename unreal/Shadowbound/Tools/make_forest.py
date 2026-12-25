"""Builds the wood of the story's films (SDPlaceStage.cpp, "forest"): /Game/ForestSet/Forest, a clearing on a path between
spruces, out of the trees, plants and stones of Epic's Medieval Village sample (brought over by the handoff's bring.py). One
walks along x (the fight) and away along -y (the path); the usual camera stands at +y. The same every time. Run it with
-run=pythonscript."""
import math
import random
import unreal

R = random.Random(7)
SET = '/Game/ForestSet'
TREES = '/Game/ThirdParty/PN_interactiveSpruceForest/Meshes'
PLANTS = '/Game/Megascans/3D_Plants'
THINGS = '/Game/Megascans/3D_Assets'
AR = unreal.AssetRegistryHelpers.get_asset_registry()
AR.scan_paths_synchronous(['/Game/ThirdParty', '/Game/Megascans'], True)
Lib = unreal.EditorAssetLibrary
Mat = unreal.MaterialEditingLibrary


def meshes(folder, *words):
    out = []
    for a in AR.get_assets_by_path(folder, True):
        if str(a.asset_class_path.asset_name) == 'StaticMesh' and (not words or any(w in str(a.asset_name) for w in words)):
            out.append(a.get_asset())
    return sorted(out, key=lambda m: m.get_name())


def ground_look():
    path = SET + '/M_ForestFloor'
    if Lib.does_asset_exist(path):
        m = unreal.load_asset(path)
        Mat.delete_all_material_expressions(m)
    else:
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_ForestFloor', SET, unreal.Material, unreal.MaterialFactoryNew())
    at = Mat.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1200, 0)
    flat = Mat.create_material_expression(m, unreal.MaterialExpressionComponentMask, -1000, 0)
    for k, v in {'r': True, 'g': True, 'b': False, 'a': False}.items():
        flat.set_editor_property(k, v)
    Mat.connect_material_expressions(at, '', flat, '')
    def custom(code, x, y, size, *inputs):
        c = Mat.create_material_expression(m, unreal.MaterialExpressionCustom, x, y)
        c.set_editor_property('code', code)
        c.set_editor_property('output_type', size)
        slots = []
        for name, _ in inputs:
            one = unreal.CustomInput()
            one.set_editor_property('input_name', name)
            slots.append(one)
        c.set_editor_property('inputs', slots)
        for name, source in inputs:
            Mat.connect_material_expressions(source[0], source[1], c, name)
        return c

    # the ground's one picture laid twice, turned and in another size, and now this, now that one seen: no pattern over the clearing
    two, one = unreal.CustomMaterialOutputType.CMOT_FLOAT2, unreal.CustomMaterialOutputType.CMOT_FLOAT1
    uvs = [custom('return P / 260.0;', -850, 0, two, ('P', (flat, ''))),
           custom('return float2(P.x * 0.7986 - P.y * 0.6018, P.x * 0.6018 + P.y * 0.7986) / 201.0 + 0.37;', -850, 200, two, ('P', (flat, '')))]
    patches = 'float2 Q = P / 97.0; float N = sin(Q.x + 1.7 * sin(Q.y * 0.83 + 0.6)) * sin(Q.y * 1.13 + 1.9 * sin(Q.x * 0.71)) + 0.45 * sin(Q.x * 2.9 + 1.3 * sin(Q.y * 2.3)) * sin(Q.y * 3.1); '
    which = custom(patches + 'return smoothstep(-0.22, 0.22, N);', -850, 400, one, ('P', (flat, '')))
    dark = custom('float2 P0 = P; { P = P0.yx * 0.31 + 170.0; ' + patches + 'return 0.62 + 0.38 * smoothstep(-0.7, 0.8, N); }', -850, 600, one, ('P', (flat, '')))
    T = '/Game/Megascans/Surfaces/ForestGround/T_ForestGround_'
    for i, (kind, prop, sampler) in enumerate((('A', unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
                                               ('N', unreal.MaterialProperty.MP_NORMAL, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
                                               ('R', unreal.MaterialProperty.MP_ROUGHNESS, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR))):
        tex = unreal.load_asset(T + kind)
        if tex.get_editor_property('virtual_texture_streaming'):
            sampler = {unreal.MaterialSamplerType.SAMPLERTYPE_COLOR: unreal.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_COLOR,
                       unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL: unreal.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_NORMAL,
                       unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR: unreal.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_LINEAR_COLOR}[sampler]
        if kind == 'R' and tex.get_editor_property('srgb'):
            sampler = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
        mix = Mat.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -300, i * 300)
        for uv, to in zip(uvs, 'AB'):
            t = Mat.create_material_expression(m, unreal.MaterialExpressionTextureSample, -600, i * 300 + (140 if to == 'B' else 0))
            t.set_editor_property('texture', tex)
            t.set_editor_property('sampler_type', sampler)
            Mat.connect_material_expressions(uv, '', t, 'UVs')
            Mat.connect_material_expressions(t, 'R' if kind == 'R' else 'RGB', mix, to)
        Mat.connect_material_expressions(which, '', mix, 'Alpha')
        if kind == 'A':
            shade = Mat.create_material_expression(m, unreal.MaterialExpressionMultiply, -100, 0)
            Mat.connect_material_expressions(mix, '', shade, 'A')
            Mat.connect_material_expressions(dark, '', shade, 'B')
            mix = shade
        Mat.connect_material_property(mix, '', prop)
    Mat.recompile_material(m)
    Lib.save_loaded_asset(m)
    return m


floor = ground_look()
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if Lib.does_asset_exist(SET + '/Forest'):
    levels.load_level(SET + '/Forest')
    actors.destroy_actors([a for a in actors.get_all_level_actors() if a.get_class().get_name() not in ('WorldSettings', 'Brush')])
else:
    levels.new_level(SET + '/Forest')


def put(mesh, x, y, z=0.0, yaw=None, scale=1.0, pitch=0.0, roll=0.0, look=None, solid=False):
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator(roll=roll, pitch=pitch, yaw=R.uniform(0, 360) if yaw is None else yaw))
    a.static_mesh_component.set_static_mesh(mesh)
    a.set_actor_scale3d(unreal.Vector(scale, scale, scale) if not isinstance(scale, tuple) else unreal.Vector(*scale))
    c = a.static_mesh_component
    if not solid:
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    if look:
        c.set_material(0, look)
    return a


def size(mesh):
    b = mesh.get_bounding_box()
    return b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z


put(unreal.load_asset('/Engine/BasicShapes/Plane'), 0, 0, 0, 0, 140.0, look=floor, solid=True)
full, half, small = meshes(TREES + '/full'), meshes(TREES + '/half'), meshes(TREES + '/small')
for m in full + half + small:
    unreal.log('[SD] tree %s %.0f x %.0f x %.0f' % ((m.get_name(),) + size(m)))


# where nothing may stand: the clearing (where one fights, and the cameras) and the path away from it
def bare(x, y, more=0.0):
    if abs(x) < 760 + more and -330 - more < y < 980 + more:
        return True
    return y <= -330 and abs(x - 60 * math.sin(y / 700.0)) < 190 + more


stand = []
tries = 0
while len(stand) < 260 and tries < 9000:
    tries += 1
    r = 5200 * math.sqrt(R.random())
    a = R.uniform(0, 2 * math.pi)
    x, y = r * math.cos(a), r * math.sin(a)
    near = 210 if r < 2200 else 330
    if bare(x, y, 60) or any(math.dist((x, y), q) < near for q in stand):
        continue
    stand.append((x, y))
    tall = r < 3000 and R.random() < .55
    put(R.choice(full if tall and full else half or full), x, y, -8, scale=R.uniform(.85, 1.25), pitch=R.uniform(-2, 2), roll=R.uniform(-2, 2))
for _ in range(70):
    x, y = R.uniform(-2200, 2200), R.uniform(-2400, 2000)
    if small and not bare(x, y, 30):
        put(R.choice(small), x, y, -4, scale=R.uniform(.7, 1.2))
ferns, grass, dead = meshes(PLANTS + '/FernA') + meshes(PLANTS + '/FernB'), meshes(PLANTS + '/GroundCoverA') + meshes(PLANTS + '/KidneyWeed') + meshes(PLANTS + '/WheatGrassA'), meshes(PLANTS + '/DeadBranches') + meshes(PLANTS + '/DryPlantSetA')
for n, kind, far, inside, low, high in ((620, ferns, 2400, 0.0, .8, 1.5), (760, grass, 1700, .3, .7, 1.3), (420, dead, 1500, .5, .7, 1.2)):
    for _ in range(n if kind else 0):
        x, y = R.gauss(0, far / 2), R.gauss(-150, far / 2)
        if bare(x, y, -90) and (R.random() > inside or (abs(x) < 560 and -110 < y < 330 and kind is not dead) or (abs(x) < 560 and -60 < y < 60)):
            continue
        put(R.choice(kind), x, y, 0, scale=R.uniform(low, high))
logs = [m for f in ('FallenPineTree', 'FallenFirTree', 'TreeLog') for m in meshes(THINGS + '/' + f)]
roots = [m for f in ('ForestRootsA', 'ForestRootsB', 'BrokenPineStump', 'MossyEmbankmentA', 'MossyEmbankmentB') for m in meshes(THINGS + '/' + f)]
rocks = meshes(THINGS + '/IcelandicMossyRock')
for m in logs + roots + rocks:
    unreal.log('[SD] thing %s %.0f x %.0f x %.0f' % ((m.get_name(),) + size(m)))
for i, (x, y, yaw) in enumerate(((-620, -470, 12), (700, -560, -28), (-1100, 300, 80), (1250, 100, 100), (420, -1300, 40), (-520, -1700, -30))):
    put(logs[i % len(logs)], x, y, 0, yaw)
for i in range(26):
    x, y = R.uniform(-1700, 1700), R.uniform(-1900, 1100)
    if not bare(x, y, 160):
        put(R.choice(roots), x, y, -6, scale=R.uniform(.8, 1.2))
for x, y, s in ((-900, -640, .8), (980, -820, 1.0), (-1500, -1400, 1.2)):
    put(rocks[0], x, y, -20, scale=s * 260 / max(size(rocks[0])[:2])) if rocks else None


def light(cls, x, y, z, pitch=0.0, yaw=0.0):
    return actors.spawn_actor_from_class(cls, unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=pitch, yaw=yaw))


# a grey morning: a low, cold sun from behind the trees, mist between them
sun = light(unreal.DirectionalLight, 0, 0, 800, -24, 62)
c = sun.light_component
c.set_mobility(unreal.ComponentMobility.MOVABLE)
for k, v in {'intensity': 15.0, 'light_color': unreal.Color(r=255, g=232, b=206, a=255), 'volumetric_scattering_intensity': 2.2, 'atmosphere_sun_light': True, 'light_source_angle': 1.2}.items():
    c.set_editor_property(k, v)
light(unreal.SkyAtmosphere, 0, 0, 0)
sky = light(unreal.SkyLight, 0, 0, 900).light_component
sky.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.set_editor_property('real_time_capture', True)
sky.set_editor_property('intensity', 3.2)
fog = light(unreal.ExponentialHeightFog, 0, 0, 40).component
for k, v in {'fog_density': .045, 'fog_height_falloff': .12, 'enable_volumetric_fog': True, 'volumetric_fog_scattering_distribution': .55, 'volumetric_fog_extinction_scale': 1.6, 'volumetric_fog_distance': 5000.0}.items():
    fog.set_editor_property(k, v)
post = light(unreal.PostProcessVolume, 0, 0, 0)
post.set_editor_property('unbound', True)
s = post.get_editor_property('settings')
for k, v in {'auto_exposure_min_brightness': 1.0, 'auto_exposure_max_brightness': 1.0, 'auto_exposure_bias': 0.0, 'color_saturation': unreal.Vector4(.82, .82, .82, 1), 'color_contrast': unreal.Vector4(1.06, 1.06, 1.06, 1)}.items():
    s.set_editor_property('override_' + k, True)
    s.set_editor_property(k, v)
post.set_editor_property('settings', s)
levels.save_current_level()
unreal.log(f'[SD] forest: {len(actors.get_all_level_actors())} actors, {len(stand)} trees')
