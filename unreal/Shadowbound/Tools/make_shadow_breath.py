# Creates the two materials of USDShadowBreath, both drawn on many small spheres (instances) that are soft all round:
# - /Game/SD/Materials/M_ShadowPuff: black smoke. It covers what is behind it; where that is black as well, the smoke
#   itself is just light enough to be seen (custom data 1).
# - /Game/SD/Materials/M_EyeLight: light that is added, white-hot in its middle where it is strong.
# Each instance's own number (custom data 0): how thick, or how bright, it is. Left: how much of the picture's light the
# camera leaves (a close-up's is dark): taken out with the exposure, so both look the same everywhere.
#   Tools of the handoff: mat.sh make_shadow_breath.py
import unreal

PATH = '/Game/SD/Materials'
L = unreal.MaterialEditingLibrary
OUT = unreal.CustomMaterialOutputType


def fresh(name, blend):
    if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{name}'):
        m = unreal.load_asset(f'{PATH}/{name}')
        L.delete_all_material_expressions(m)
    else:
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode', blend)
    L.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    return m


def add(m, cls, x, y, **props):
    e = L.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def custom(m, x, y, code, wires, out, prop):
    e = add(m, unreal.MaterialExpressionCustom, x, y, code=code, output_type=out)
    pins = []
    for n, _ in wires:
        p = unreal.CustomInput()
        p.set_editor_property('input_name', n)
        pins.append(p)
    e.set_editor_property('inputs', pins)
    for n, src in wires:
        assert L.connect_material_expressions(src, '', e, n), n
    assert L.connect_material_property(e, '', prop)


def common(m):
    X = unreal
    return {'N': add(m, X.MaterialExpressionVertexNormalWS, -900, 0), 'V': add(m, X.MaterialExpressionCameraVectorWS, -900, 100),
            'P': add(m, X.MaterialExpressionWorldPosition, -900, 200), 'T': add(m, X.MaterialExpressionTime, -900, 300),
            'I': add(m, X.MaterialExpressionPerInstanceCustomData, -900, 400, data_index=0, const_default_value=1.0),
            'E': add(m, X.MaterialExpressionEyeAdaptation, -900, 500),
            'K': add(m, X.MaterialExpressionScalarParameter, -900, 600, parameter_name='Left', default_value=1.0)}


def pick(have, names):
    return [(n, have[n]) for n in names]


M = fresh('M_ShadowPuff', unreal.BlendMode.BLEND_TRANSLUCENT)
c = common(M)
c['B'] = add(M, unreal.MaterialExpressionPerInstanceCustomData, -900, 700, data_index=1, const_default_value=0.006)
custom(M, -500, -200, 'return float3(0.62, 0.6, 1.0) * (B / max(E * K, 1.0e-6));', pick(c, 'BEK'), OUT.CMOT_FLOAT3, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
custom(M, -500, 100, '''
float round = saturate(dot(normalize(N), normalize(V)));
// (torn into thin threads that lie along its way up)
float3 q = P * float3(0.15, 0.15, 0.07) - float3(0.0, 0.0, T * 3.4);
float torn = 0.5 + 0.5 * sin(q.x * 1.5 + 1.8 * sin(q.z * 1.3 + q.y * 0.7) + q.z);
torn *= 0.55 + 0.45 * sin(q.x * 2.9 - q.z * 1.7 + 1.5 * sin(q.z * 0.9 + q.x));
return saturate(I * round * round * (0.4 + 0.9 * torn));
''', pick(c, 'NVPTI'), OUT.CMOT_FLOAT1, unreal.MaterialProperty.MP_OPACITY)
L.recompile_material(M)
unreal.EditorAssetLibrary.save_loaded_asset(M)
unreal.log('[SD] M_ShadowPuff saved')

M = fresh('M_EyeLight', unreal.BlendMode.BLEND_ADDITIVE)
c = common(M)
# (it stands a little out of the face, towards the camera, and where it meets the face it has no edge)
c['Z'] = add(M, unreal.MaterialExpressionSceneDepth, -900, 800)
c['Q'] = add(M, unreal.MaterialExpressionPixelDepth, -900, 900)
apart = add(M, unreal.MaterialExpressionSubtract, -700, 1000)
L.connect_material_expressions(add(M, unreal.MaterialExpressionCameraPositionWS, -900, 1000), '', apart, 'A')
L.connect_material_expressions(c['P'], '', apart, 'B')
way = add(M, unreal.MaterialExpressionNormalize, -600, 1000)
assert L.connect_material_expressions(apart, '', way, '')
out = add(M, unreal.MaterialExpressionMultiply, -500, 1000, const_b=3.2)
L.connect_material_expressions(way, '', out, 'A')
assert L.connect_material_property(out, '', unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
custom(M, -500, 0, '''
float round = saturate(dot(normalize(N), normalize(V)));
float on = I * round * round * round * saturate((Z - Q) / 1.2);
return (float3(1.0, 0.022, 0.012) * on + float3(1.0, 0.42, 0.3) * 0.5 * on * on * step(1.5, I)) / max(E * K, 1.0e-6);
''', pick(c, 'NVIEKZQ'), OUT.CMOT_FLOAT3, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(M)
unreal.EditorAssetLibrary.save_loaded_asset(M)
unreal.log('[SD] M_EyeLight saved')
