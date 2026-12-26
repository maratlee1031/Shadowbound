# Creates /Game/SD/Materials/M_Wound, the decal ASDBlood lays on a body that was hit: the opening, and the blood that
# runs down from it, each thread at its own pace, further and further as it gets older.
# Parameters: Age (seconds), Seed, Cut (cm: half the opening's length), Tilt (the opening's slope), Runs (cm the longest
# thread goes at last). The decal is 20 cm wide and 60 high, the opening 12 cm from its top.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_wound_material.py -unattended
import unreal

PATH, NAME = '/Game/SD/Materials', 'M_Wound'
lib = unreal.MaterialEditingLibrary
CODE = '''
// (a decal's U goes up it and its V across it)
float2 p = float2((UV.y - 0.5) * 20.0, (1.0 - UV.x) * 60.0 - 12.0);
#define RND(n) frac(sin((n) * 12.9898 + Seed * 78.233) * 43758.5453)
// the opening: thick in its middle, sharp at its ends
float2 along = normalize(float2(1.0, Tilt));
float t = clamp(dot(p, along), -Cut, Cut);
float wide = 0.75 * (1.0 - pow(abs(t) / Cut, 2.0)) + 0.12;
float off = length(p - along * t) + 0.25 * sin(p.x * 3.1 + Seed) * sin(p.y * 2.7);
float open = smoothstep(wide + 0.25, wide - 0.15, off);
// wet round it, thin and torn
float film = smoothstep(2.6, 0.4, off + 0.9 * sin(p.x * 1.7 + Seed * 3.0) * sin(p.y * 1.3 + Seed)) * 0.55 * saturate(Age * 6.0);
float runs = 0.0;
for (int i = 0; i < 6; ++i)
{
    float s = (RND(i + 1) * 2.0 - 1.0) * 0.9;
    float2 from = along * s * Cut;
    float late = RND(i + 11) * 1.1;
    float far = Runs * (0.3 + 0.7 * RND(i + 21)) * (1.0 - exp(-max(0.0, Age - late) * (0.35 + 0.6 * RND(i + 31))));
    float y = p.y - from.y;
    // it does not run straight: it goes round what it meets
    float x = from.x + 0.9 * sin(y * 0.22 + RND(i + 41) * 6.0) * saturate(y * 0.12) + 0.3 * sin(y * 0.9 + i * 2.0);
    float w = lerp(0.62, 0.34, saturate(y / max(1.0, far))) * (0.7 + 0.7 * RND(i + 51));
    float thread = smoothstep(w + 0.22, w - 0.12, abs(p.x - x)) * step(-0.3, y) * smoothstep(far + 0.3, far - 0.3, y);
    float drop = smoothstep(w * 1.9 + 0.2, w * 1.9 - 0.25, length((p - float2(x, from.y + far)) * float2(1.0, 0.7))) * step(1.0, far);
    runs = max(runs, max(thread, drop));
}
float a = saturate(max(max(open, runs * 0.95), film));
float3 c = lerp(float3(0.27, 0.005, 0.006), float3(0.055, 0.0012, 0.0016), open * 0.85);
float2 rim = smoothstep(0.0, 0.06, UV) * smoothstep(0.0, 0.06, 1.0 - UV);
return float4(c, a * rim.x * rim.y);
'''
if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}'):
    unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{NAME}')
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('material_domain', unreal.MaterialDomain.MD_DEFERRED_DECAL)
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
c = lib.create_material_expression(m, unreal.MaterialExpressionCustom, -500, 0)
c.set_editor_property('code', CODE)
c.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT4)
pins = []
for n in ('UV', 'Age', 'Seed', 'Cut', 'Tilt', 'Runs'):
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', n)
    pins.append(pin)
c.set_editor_property('inputs', pins)
assert lib.connect_material_expressions(lib.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, 0), '', c, 'UV')
for k, (n, v) in enumerate((('Age', 3.0), ('Seed', 1.0), ('Cut', 5.0), ('Tilt', 0.4), ('Runs', 34.0))):
    e = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, 120 + 100 * k)
    e.set_editor_property('parameter_name', n)
    e.set_editor_property('default_value', v)
    assert lib.connect_material_expressions(e, '', c, n)
P = unreal.MaterialProperty
for k, (channels, to) in enumerate((('rgb', P.MP_BASE_COLOR), ('a', P.MP_OPACITY))):
    mask = lib.create_material_expression(m, unreal.MaterialExpressionComponentMask, -250, 150 * k)
    for ch in 'rgba':
        mask.set_editor_property(ch, ch in channels)
    assert lib.connect_material_expressions(c, '', mask, '')
    assert lib.connect_material_property(mask, '', to)
for value, to in ((0.17, P.MP_ROUGHNESS), (0.0, P.MP_METALLIC), (0.6, P.MP_SPECULAR)):
    e = lib.create_material_expression(m, unreal.MaterialExpressionConstant, -250, 400)
    e.set_editor_property('r', value)
    lib.connect_material_property(e, '', to)
lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log_warning(f'[SD] {NAME} saved')
