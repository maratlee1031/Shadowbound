# Creates /Game/SD/Materials/M_BloodFloor, the sheet of USDBloodFloor: how thick the blood stands on the floor comes in a
# texture (Thick, cm), and shows where there is enough of it, smooth between the texture's squares, rounded towards its
# edge, wet: dark where it is thick, redder where it is thin.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_blood_floor_material.py -unattended
import unreal

PATH, NAME = '/Game/SD/Materials', 'M_BloodFloor'
DEFAULT = '/Engine/EngineResources/Black'
lib = unreal.MaterialEditingLibrary
# rgb: the surface's normal, a: how thick
SHAPE = '''
const float2 size = float2(1280.0, 288.0);
float2 p = UV * size;
// an edge that is never quite straight
p += 0.16 * float2(sin(p.y * 0.83 + 1.7 * sin(p.x * 0.31)), sin(p.x * 0.71 + 1.3 * sin(p.y * 0.43)));
float h[3];
const float2 off[3] = {float2(0, 0), float2(0.6, 0), float2(0, 0.6)};
for (int i = 0; i < 3; ++i)
{
    // smooth between the squares (a cubic B-spline out of four reads)
    float2 q = p + off[i] - 0.5, b = floor(q), f = q - b;
    float2 w0 = (1 - f) * (1 - f) * (1 - f) / 6, w1 = (4 - 6 * f * f + 3 * f * f * f) / 6;
    float2 w3 = f * f * f / 6, w2 = 1 - w0 - w1 - w3;
    float2 s0 = w0 + w1, s1 = w2 + w3;
    float2 u0 = (b - 0.5 + w1 / s0) / size, u1 = (b + 1.5 + w3 / s1) / size;
    float v = (Thick.SampleLevel(ThickSampler, float2(u0.x, u0.y), 0).r * s0.x + Thick.SampleLevel(ThickSampler, float2(u1.x, u0.y), 0).r * s1.x) * s0.y
            + (Thick.SampleLevel(ThickSampler, float2(u0.x, u1.y), 0).r * s0.x + Thick.SampleLevel(ThickSampler, float2(u1.x, u1.y), 0).r * s1.x) * s1.y;
    h[i] = v;
}
// the skin of the liquid holds it round at its edge, flat within
float3 r = float3(h[0], h[1], h[2]);
float3 skin = 0.17 * sqrt(saturate((r - 0.012) / 0.034)) + r * 0.8;
float2 slope = (skin.yz - skin.x) / (0.6 * 1.25);
return float4(normalize(float3(-slope * 2.4, 1.0)), h[0]);
'''
LOOK = '''
return lerp(float3(0.036, 0.0006, 0.0008), float3(0.010, 0.0002, 0.0003), smoothstep(0.016, 0.05, Shape.a));
'''
MASK = 'return smoothstep(0.0145, 0.0195, Shape.a);'


def custom(code, kind, inputs, x):
    c = lib.create_material_expression(m, unreal.MaterialExpressionCustom, x, 0)
    c.set_editor_property('code', code)
    c.set_editor_property('output_type', kind)
    pins = []
    for n in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', n)
        pins.append(pin)
    c.set_editor_property('inputs', pins)
    return c


if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}'):
    unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{NAME}')
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
m.set_editor_property('dithered_lod_transition', False)
m.set_editor_property('tangent_space_normal', False)
T = unreal.CustomMaterialOutputType
shape = custom(SHAPE, T.CMOT_FLOAT4, ('UV', 'Thick'), -900)
assert lib.connect_material_expressions(lib.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -1200, 0), '', shape, 'UV')
tex = lib.create_material_expression(m, unreal.MaterialExpressionTextureObjectParameter, -1200, 200)
tex.set_editor_property('parameter_name', 'Thick')
black = unreal.load_asset(DEFAULT)
tex.set_editor_property('texture', black)
S = unreal.MaterialSamplerType
tex.set_editor_property('sampler_type', S.SAMPLERTYPE_COLOR if black.get_editor_property('srgb') else S.SAMPLERTYPE_LINEAR_COLOR)
assert lib.connect_material_expressions(tex, '', shape, 'Thick')
look, mask = custom(LOOK, T.CMOT_FLOAT3, ('Shape',), -500), custom(MASK, T.CMOT_FLOAT1, ('Shape',), -500)
P = unreal.MaterialProperty
for c in (look, mask):
    assert lib.connect_material_expressions(shape, '', c, 'Shape')
assert lib.connect_material_property(look, '', P.MP_BASE_COLOR)
assert lib.connect_material_property(mask, '', P.MP_OPACITY_MASK)
normal = lib.create_material_expression(m, unreal.MaterialExpressionComponentMask, -500, 300)
for ch in 'rgba':
    normal.set_editor_property(ch, ch in 'rgb')
assert lib.connect_material_expressions(shape, '', normal, '')
assert lib.connect_material_property(normal, '', P.MP_NORMAL)
for value, to in ((0.07, P.MP_ROUGHNESS), (0.0, P.MP_METALLIC), (0.6, P.MP_SPECULAR)):
    e = lib.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 400)
    e.set_editor_property('r', value)
    lib.connect_material_property(e, '', to)
lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log_warning(f'[SD] {NAME} saved')
