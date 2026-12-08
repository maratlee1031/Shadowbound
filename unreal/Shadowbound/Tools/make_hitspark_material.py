# Creates /Game/SD/Materials/M_HitSpark: the flash where a blow lands, the way MK1 has it - a small soft
# white core for the first frames, then a see-through burst of pale mist with a crumpled edge that grows and
# thins out from the middle, and a few faint short streaks at the very start. Translucent: the mist only
# lightens what is behind it a little, the core alone is bright enough to glow.
# Parameters: Age (0..1 through the flash), Seed (turns and varies it), Rays (about how many streaks),
# Tint (the colour of the mist and the streaks; the core stays white), Intensity (0 hides it).
# ASDHitSpark plays Age from 0 to 1 over the flash's life.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_hitspark_material.py -unattended
import unreal

PATH = '/Game/SD/Materials'
NAME = 'M_HitSpark'
lib = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}'):
    unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{NAME}')
tools = unreal.AssetToolsHelpers.get_asset_tools()
m = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided', True)


def node(cls, x, y, **props):
    e = lib.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def scalar(name, value, x, y):
    return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def fbm(out, p):
    """HLSL for 3 octaves of value noise at p (a float2 expression), into a new float `out` (about 0..1).
    Each octave is turned a little, so the noise's square grid doesn't show as straight lines."""
    return f'''
float {out} = 0.0;
{{
    float2 q = {p};
    float amp = 0.55;
    for (int o = 0; o < 3; o++)
    {{
        float2 i = floor(q);
        float2 f = frac(q);
        float2 u = f * f * (3.0 - 2.0 * f);
        float a00 = frac(sin(dot(i, float2(127.1, 311.7))) * 43758.5453);
        float a10 = frac(sin(dot(i + float2(1.0, 0.0), float2(127.1, 311.7))) * 43758.5453);
        float a01 = frac(sin(dot(i + float2(0.0, 1.0), float2(127.1, 311.7))) * 43758.5453);
        float a11 = frac(sin(dot(i + float2(1.0, 1.0), float2(127.1, 311.7))) * 43758.5453);
        {out} += amp * lerp(lerp(a00, a10, u.x), lerp(a01, a11, u.x), u.y);
        q = mul(float2x2(0.8, -0.6, 0.6, 0.8), q) * 2.03 + float2(17.1, 9.3);
        amp *= 0.5;
    }}
    {out} /= 0.9625;
}}
'''


# where the pixel is (r: 0 in the middle, 1 at the quad's edge), the time, and the crumple of the burst's
# edge: noise around the circle (so it has no seam)
COMMON = r'''
float2 d = UV - 0.5;
float len = length(d);
float r = len * 2.0;
float a = atan2(d.y, d.x);
float2 dir = d / (len + 0.0001);
float t = saturate(Age);
float grow = 1.0 - pow(1.0 - t, 3.0);
''' + fbm('crumple', 'dir * 4.5 + float2(Seed * 1.7, Seed * 3.1) + float2(t * 0.8, 0.0)')

COLOUR = COMMON + fbm('cloud', 'd * 9.0 + float2(Seed * 5.3, Seed * 2.9) + float2(0.0, -t * 1.5)') + r'''
// the core: small, soft, white, bright for the first three frames or so
float coreR = 0.08 + 0.14 * t;
float core = exp(-(r * r) / (coreR * coreR)) * (1.0 - smoothstep(0.08, 0.38, t));
// the mist: small (about half the square across at most), grows fast, its edge wavy and thin, milky
// and see-through, thinning a little from the middle out; its edge goes first, all of it in about half
// the flash
float R = 0.14 + 0.42 * grow;
float edge = R * (0.8 + 0.4 * crumple);
float fill = 1.0 - smoothstep(edge * 0.82, edge, r);
float hollow = lerp(1.0, 0.45 + 0.55 * smoothstep(0.0, edge * 0.9, r), saturate(t * 3.0));
float rimW = 0.025 + 0.035 * grow;
float rim = exp(-pow((r - edge * 0.95) / rimW, 2.0));
float mistFade = 1.0 - smoothstep(0.08, 0.55, t);
float rimFade = 1.0 - smoothstep(0.08, 0.42, t);
float fillFade = 1.0 - smoothstep(0.04, 0.38, t);
float mist = (fill * hollow * (0.3 + 0.7 * cloud) * 0.12 * fillFade + rim * (0.6 + 0.4 * cloud) * 0.4 * rimFade) * mistFade;
// a few faint short streaks shooting out at the start
float n = max(Rays, 3.0);
float k = a / 6.2831853 * n + frac(Seed * 0.123) * 3.0;
float idx = floor(k + 0.5);
float off = abs(k - idx);
float h = frac(sin(idx * 12.9898 + Seed * 78.233) * 43758.5453);
float reach = (0.45 + 0.45 * h) * (0.45 + 0.75 * grow) + 0.001;
float along = saturate(r / reach);
float streak = saturate(1.0 - off / (0.06 * (1.0 - along) + 0.004)) * (1.0 - along) * saturate(r * 12.0);
streak *= step(0.4, h) * (1.0 - smoothstep(0.08, 0.38, t)) * 0.6;
// translucent: Emissive is the colour, Opacity how much of it covers what is behind
float alpha = saturate(core * 0.75 + mist + streak);
float coreShare = core / (core + mist + streak + 0.0001);
float3 col = lerp(Tint * 1.9, float3(1.0, 1.0, 1.0) * 2.2, coreShare);
return float4(col, alpha);
'''

uv = node(unreal.MaterialExpressionTextureCoordinate, -1100, -200)
age = scalar('Age', 0.15, -1100, -80)
seed = scalar('Seed', 0.0, -1100, 20)
rays = scalar('Rays', 9.0, -1100, 120)
tint = node(unreal.MaterialExpressionVectorParameter, -1100, 220, parameter_name='Tint',
            default_value=unreal.LinearColor(0.8, 0.9, 1.0, 1.0))
intensity = scalar('Intensity', 1.0, -300, 220)


def custom(code, out_type, name, inputs, x, y):
    c = node(unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property('code', code)
    c.set_editor_property('output_type', out_type)
    c.set_editor_property('description', name)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', n)
        ins.append(ci)
    c.set_editor_property('inputs', ins)
    return c


colour = custom(COLOUR, unreal.CustomMaterialOutputType.CMOT_FLOAT4, 'HitSpark',
                ('UV', 'Age', 'Seed', 'Rays', 'Tint'), -700, 0)
for pin, src, out in (('UV', uv, ''), ('Age', age, ''), ('Seed', seed, ''), ('Rays', rays, ''), ('Tint', tint, 'RGB')):
    lib.connect_material_expressions(src, out, colour, pin)

# Intensity scales the colour; at 0 the whole flash is gone (its opacity too, or it would leave a dark smudge)
rgb = node(unreal.MaterialExpressionComponentMask, -400, 0, r=True, g=True, b=True, a=False)
lib.connect_material_expressions(colour, '', rgb, '')
glow = node(unreal.MaterialExpressionMultiply, -150, 0)
lib.connect_material_expressions(rgb, '', glow, 'A')
lib.connect_material_expressions(intensity, '', glow, 'B')
lib.connect_material_property(glow, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
alpha = node(unreal.MaterialExpressionComponentMask, -400, 140, r=False, g=False, b=False, a=True)
lib.connect_material_expressions(colour, '', alpha, '')
on = node(unreal.MaterialExpressionSaturate, -300, 300)
lib.connect_material_expressions(intensity, '', on, '')
cover = node(unreal.MaterialExpressionMultiply, -150, 140)
lib.connect_material_expressions(alpha, '', cover, 'A')
lib.connect_material_expressions(on, '', cover, 'B')
lib.connect_material_property(cover, '', unreal.MaterialProperty.MP_OPACITY)

lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log('[SD] hit spark material saved')
