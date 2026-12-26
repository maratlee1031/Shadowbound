# Creates /Game/SD/Materials/M_Flesh: what is seen where a body has come apart, on the engine's sphere, squashed or not.
# Parameters: Kind (0 a torn piece, 1 the cut through a neck, 2 the cut through a waist, 3 a splinter of the skull),
# Seed, Lumps (how far its surface is pushed out and in, a share of its size).
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_flesh_material.py -unattended
import unreal

PATH, NAME = '/Game/SD/Materials', 'M_Flesh'
lib = unreal.MaterialEditingLibrary
NOISE = '''
struct FNoise
{
    float Hash(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
    float At(float3 p)
    {
        float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
        return lerp(lerp(lerp(Hash(i), Hash(i + float3(1,0,0)), f.x), lerp(Hash(i + float3(0,1,0)), Hash(i + float3(1,1,0)), f.x), f.y),
                    lerp(lerp(Hash(i + float3(0,0,1)), Hash(i + float3(1,0,1)), f.x), lerp(Hash(i + float3(0,1,1)), Hash(i + 1), f.x), f.y), f.z);
    }
};
FNoise N; float3 p = Local / 50.0;
'''
LOOK = NOISE + '''
float fine = N.At(p * 9.0 + Seed * 3.1), coarse = N.At(p * 3.0 + Seed);
float3 meat = lerp(float3(0.035, 0.0012, 0.0014), float3(0.11, 0.006, 0.005), fine * 0.65 + coarse * 0.35);
float3 fat = float3(0.17, 0.05, 0.024), bone = float3(0.24, 0.13, 0.075), dark = float3(0.03, 0.0008, 0.001);
float r = length(p.xy), a = atan2(p.y, p.x);
if (Kind < 0.5)
    return lerp(meat, lerp(fat, bone, step(0.8, fine)), smoothstep(0.66, 0.8, coarse) * 0.7);
if (Kind > 2.5)
    return lerp(bone, meat, smoothstep(0.45, 0.7, coarse));
float3 c = lerp(dark, meat, 0.35 + 0.65 * smoothstep(0.1, 0.55, abs(sin(a * 3.0 + 2.0 * coarse + Seed) * r * 2.0 - 0.45 + fine * 0.6)));
c = lerp(c, fat, smoothstep(0.80, 0.88, r + 0.08 * (fine - 0.5)) * 0.85);
if (Kind < 1.5)   // the spine behind, the windpipe before it
{
    float s = length(p.xy + float2(0.16, 0));
    c = lerp(c, bone, smoothstep(0.27, 0.24, s + 0.05 * (fine - 0.5))); c = lerp(c, dark, smoothstep(0.11, 0.08, s));
    float w = length((p.xy - float2(0.46, 0)) * float2(1.25, 1.0));
    c = lerp(c, fat * 1.1, smoothstep(0.21, 0.19, w)); c = lerp(c, dark, smoothstep(0.14, 0.12, w));
    return c;
}
// what a belly holds: folds of gut, one beside the other; the spine behind them
float2 g = p.xy * 4.2 + 1.3 * float2(sin(p.y * 6.0 + Seed), sin(p.x * 5.0 + Seed * 2.0));
float fold = abs(sin(g.x * 1.7 + 1.2 * sin(g.y * 1.4)));
float3 gut = lerp(dark, float3(0.2, 0.04, 0.03), smoothstep(0.12, 0.75, fold)) * (0.75 + 0.5 * fine);
c = lerp(c, gut, smoothstep(0.72, 0.62, r));
float s = length((p.xy + float2(0.56, 0)) * float2(1.0, 0.85));
c = lerp(c, bone, smoothstep(0.24, 0.20, s + 0.06 * (fine - 0.5))); c = lerp(c, dark, smoothstep(0.08, 0.05, s));
return c;
'''
PUSH = NOISE + '''
float by = (N.At(p * 2.1 + Seed * 7.0) - 0.5) * 1.5 + (N.At(p * 5.3 + Seed) - 0.5) * 0.6;
return Out * by * Lumps;
'''
full = f'{PATH}/{NAME}'
if unreal.EditorAssetLibrary.does_asset_exist(full):
    m = unreal.load_asset(full)
    lib.delete_all_material_expressions(m)
else:
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())


def add(cls, x, y, **props):
    e = lib.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def custom(code, kind, y, wires):
    c = add(unreal.MaterialExpressionCustom, -600, y, code=code, output_type=kind)
    pins = []
    for n, _ in wires:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', n)
        pins.append(pin)
    c.set_editor_property('inputs', pins)
    for n, src in wires:
        if not lib.connect_material_expressions(src, '', c, n):
            unreal.log_error(f'[SD] {NAME}: not connected: {n}')
    return c


local = add(unreal.MaterialExpressionLocalPosition, -1000, 0)
carried = add(unreal.MaterialExpressionVertexInterpolator, -820, 0)
lib.connect_material_expressions(local, '', carried, '')
scalars = {n: add(unreal.MaterialExpressionScalarParameter, -1000, 200 + 100 * k, parameter_name=n, default_value=v) for k, (n, v) in enumerate((('Kind', 0.0), ('Seed', 1.0), ('Lumps', 0.0)))}
out = add(unreal.MaterialExpressionVertexNormalWS, -1000, 560)
T, P = unreal.CustomMaterialOutputType, unreal.MaterialProperty
lib.connect_material_property(custom(LOOK, T.CMOT_FLOAT3, 0, [('Local', carried), ('Kind', scalars['Kind']), ('Seed', scalars['Seed'])]), '', P.MP_BASE_COLOR)
lib.connect_material_property(custom(PUSH, T.CMOT_FLOAT3, 400, [('Local', local), ('Out', out), ('Seed', scalars['Seed']), ('Lumps', scalars['Lumps'])]), '', P.MP_WORLD_POSITION_OFFSET)
for k, (value, to) in enumerate(((0.22, P.MP_ROUGHNESS), (0.0, P.MP_METALLIC), (0.55, P.MP_SPECULAR))):
    lib.connect_material_property(add(unreal.MaterialExpressionConstant, -300, 220 + 80 * k, r=value), '', to)
lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(full)
unreal.log_warning(f'[SD] {NAME} saved')
