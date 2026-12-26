# Creates the weapons' materials in /Game/SD/Materials (data/kombat.json "props" / "material"). The weapon packs have
# one flat colour for a whole weapon and no texture coordinates to speak of, so each pattern here is worked out from
# where a point is on the weapon's own model (cm, before its scale): the steel of the blade with its edge, the guard,
# the grip's wrapping. A height goes into the normals, so the patterns catch the light as engraving does.
# - M_Katana (SHURA's, make_katana.py): black steel, the hardened wave (hamon) and the groove's thread in gold, golden ray
#   skin under a black cord
# - M_DualBlade: damascus steel, a gold guard, a leather grip
# - M_Knife: black steel with a hexagon pattern, a ground edge, a knurled grip
# - M_KnightSword, M_KnightShield: bright steel with an inlaid golden knot, blue enamel
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_weapon_materials.py -unattended
import os

import unreal

PATH = '/Game/SD/Materials'
lib = unreal.MaterialEditingLibrary
OUT = unreal.CustomMaterialOutputType

# P: the point on the model, LN: the model's own normal there, N: its normal in the world, W: the point in the world.
# Each weapon's part sets color, rough, metal and high (cm out of the surface)
BEFORE = '''
struct FTools
{
    float hash(float3 p) { p = frac(p * 0.3183099 + 0.1); p *= 17.0; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
    float noise(float3 x)
    {
        float3 i = floor(x), f = frac(x);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(lerp(hash(i), hash(i + float3(1, 0, 0)), f.x), lerp(hash(i + float3(0, 1, 0)), hash(i + float3(1, 1, 0)), f.x), f.y),
                    lerp(lerp(hash(i + float3(0, 0, 1)), hash(i + float3(1, 0, 1)), f.x), lerp(hash(i + float3(0, 1, 1)), hash(i + float3(1, 1, 1)), f.x), f.y), f.z);
    }
    float fbm(float3 p) { return 0.5 * noise(p) + 0.3 * noise(p * 2.03 + 7.1) + 0.2 * noise(p * 4.1 + 3.7); }
    float stroke(float d, float w) { return 1.0 - smoothstep(0.5 * w, w, abs(d)); }   // a line where d is 0
    float band(float x, float a, float b, float soft) { return smoothstep(a - soft, a + soft, x) * (1.0 - smoothstep(b - soft, b + soft, x)); }
    // two strands winding round each other along s, t across (-1..1)
    float knot(float s, float t, float w) { return max(stroke(t - 0.62 * sin(s), w), stroke(t + 0.62 * sin(s), w)); }
    float hex(float2 p)   // 0 on the lines between the cells .. 0.5 in their middles
    {
        float2 s = float2(1.0, 1.7320508);
        float2 a = frac(p / s) * s - 0.5 * s, b = frac((p + 0.5 * s) / s) * s - 0.5 * s;
        float2 g = dot(a, a) < dot(b, b) ? a : b;
        g = abs(g);
        return 0.5 - max(g.x, dot(g, float2(0.5, 0.8660254)));
    }
};
FTools T;
float3 color = 0.2;
float rough = 0.4, metal = 0.72, high = 0.0;       // (not all metal: on a dark stage it would have nothing to show but black)
float pixel = length(fwidth(P));              // cm of the model in a picture's dot: the finest patterns fade out far away
float fine = saturate(1.6 - pixel * 6.0);
float3 gold = float3(0.62, 0.37, 0.10);
'''
AFTER = '''
// the height bends the normal (from its change between neighbouring dots: no texture coordinates needed)
float3 dx = ddx(W), dy = ddy(W);
float3 r1 = cross(dy, N), r2 = cross(N, dx);
float det = dot(dx, r1);
float3 bend = sign(det) * (ddx(high) * r1 + ddy(high) * r2);
Normal = normalize(abs(det) * N - bend * fine);
Rough = saturate(rough);
Metal = saturate(metal);
return saturate(color);
'''

KATANA = '''
float x = P.x, z = P.z;
if (x > 20.0 && length(P.yz - float2(0.0, 0.9)) < 40.0 && abs(P.y) < 0.62)
{
    float mid = 0.8 + 0.0014 * pow(max(0.0, x - 24.0), 2.0), wide = 1.58 - 0.36 * (x - 20.0) / 71.5;
    float low = mid - wide, top = mid + wide;
    float t = saturate((x - 86.3) / 5.2);
    low += (top - low) * (1.0 - sqrt(max(0.0, 1.0 - pow(t, 2.2))));
    float v = saturate((z - low) / max(top - low, 0.05));                         // 0 the cutting edge .. 1 the back
    float grain = T.fbm(float3(x * 0.28, P.y, z * 5.0 + 5.0 * T.noise(float3(x * 0.1, 1.0, z * 0.7))));
    float wave = 0.27 + 0.05 * sin(x * 0.62 + 2.5 * T.noise(float3(x * 0.16, 0, 0))) + 0.08 * (T.noise(float3(x * 0.9, 4, 0)) - 0.5);
    float hard = 1.0 - smoothstep(wave - 0.04, wave + 0.02, v);
    color = lerp(float3(0.010, 0.010, 0.012), float3(0.030, 0.029, 0.031), smoothstep(0.3, 0.7, grain));   // black steel
    rough = 0.22 + 0.10 * grain; metal = 0.35;
    high = 0.010 * grain;
    color = lerp(color, float3(0.075, 0.072, 0.072) + 0.03 * (T.noise(float3(x * 3.0, 0, z * 9.0)) - 0.5), hard);
    rough = lerp(rough, 0.34, hard); metal = lerp(metal, 0.7, hard);
    float seam = T.stroke(v - wave, 0.028);                                       // the hardened wave, in gold
    color = lerp(color, gold * 1.25, seam); metal = lerp(metal, 1.0, seam); rough = lerp(rough, 0.28, seam);
    float edge = 1.0 - smoothstep(0.035, 0.07, v);
    color = lerp(color, float3(0.80, 0.66, 0.42), edge); rough = lerp(rough, 0.16, edge); metal = lerp(metal, 0.9, edge);
    float along = T.band(x, 25.5, 80.0, 0.3);                                     // the groove, a gold thread in it
    float groove = T.band(v, 0.73, 0.89, 0.02) * along;
    high -= 0.10 * groove; color = lerp(color, 0.004, groove);
    float thread = T.stroke(v - 0.81, 0.028) * along;
    color = lerp(color, gold * 1.2, thread); metal = lerp(metal, 1.0, thread); rough = lerp(rough, 0.28, thread);
    float collar = 1.0 - smoothstep(22.55, 22.65, x);
    color = lerp(color, gold * (0.85 + 0.3 * sin(x * 22.0 + z * 9.0)), collar); rough = lerp(rough, 0.32, collar); metal = lerp(metal, 1.0, collar); high = lerp(high, 0.02 * sin(x * 22.0 + z * 9.0), collar);
}
else if (x > 18.76)                                                               // the guard: black iron, a gold rim, gold waves
{
    float2 q = float2(P.y / 0.93, (z - 0.63) / 1.05);
    float a = atan2(q.y, q.x), r = length(q) / (1.0 + 0.055 * cos(4.0 * a) - 0.02 * cos(8.0 * a));
    color = float3(0.014, 0.013, 0.014) * (0.7 + 0.6 * T.noise(P * 3.0)); rough = 0.42; metal = 0.5;
    float inlay = max(max(smoothstep(3.80, 3.86, r), T.stroke(r - 2.55, 0.09)), max(T.stroke(r - 3.12 - 0.34 * cos(a * 8.0), 0.11), T.stroke(r - 3.12 + 0.34 * cos(a * 8.0), 0.11)));
    color = lerp(color, gold * 1.2, inlay); rough = lerp(rough, 0.28, inlay); metal = lerp(metal, 1.0, inlay); high = 0.05 * inlay;
}
else if (x > 16.45 || x < -16.15)                                                 // the grip's two ends
{
    float lines = T.stroke(frac(x * 0.9) - 0.5, 0.10), curl = T.stroke(T.noise(float3(P.y, z, x) * 1.6) - 0.5, 0.05);
    color = lerp(float3(0.016, 0.015, 0.016), gold * 1.1, max(lines, curl)); rough = 0.32; metal = lerp(0.5, 1.0, max(lines, curl)); high = 0.04 * max(lines, curl);
}
else                                                                              // the grip: golden ray skin, a black cord crossed over it
{
    float s = abs(z - 0.63) / 2.0;
    float d = abs(frac(x / 3.2) * 2.0 - 1.0);
    float open = smoothstep(0.0, 0.07, 0.94 - d - s * 1.15) * step(0.35, abs(LN.y));
    float beads = T.noise(P * 7.0);
    float weave = sin((x + (frac(x / 3.2) < 0.5 ? z : -z) * 0.9) * 13.0);
    color = lerp(float3(0.014, 0.013, 0.014) * (1.0 + 0.5 * weave), gold * (0.45 + 0.7 * beads), open);
    rough = lerp(0.72, 0.38, open); metal = lerp(0.0, 0.85, open);
    high = lerp(0.02 * weave, 0.05 * beads, open);
}
'''

DUAL = '''
float s = P.z, x = P.x;                       // (3 cm to the unit: the model is drawn three times as big)
fine = saturate(1.6 - pixel * 18.0);
if (s < 8.4)
{
    float low = ((-8.065e-4 * s + 4.2625e-3) * s + 0.030977) * s - 0.73738;
    float top = ((-4.195e-4 * s + 5.0e-3) * s - 5.877e-3) * s + 0.35292;
    float v = (x - low) / max(0.05, top - low);
    float3 q = float3(x * 2.6, P.y * 2.0, s * 0.75);
    float warp = T.fbm(q + 2.2 * T.noise(q * 0.8));
    float layers = 0.5 + 0.5 * sin(warp * 24.0 + s * 0.6);
    layers = smoothstep(0.25, 0.75, layers);
    color = lerp(float3(0.085, 0.07, 0.06), float3(0.54, 0.49, 0.45), layers);
    rough = lerp(0.46, 0.27, layers); high = 0.004 * layers;
    float ground = 1.0 - smoothstep(0.20, 0.23, v);                               // the edge
    color = lerp(color, float3(0.78, 0.74, 0.70), ground); rough = lerp(rough, 0.20 + 0.1 * T.noise(float3(x * 4.0, 0, s * 30.0)), ground);
    color = lerp(color, 0.95, T.stroke(v - 0.225, 0.02));
    float groove = T.band(v, 0.76, 0.88, 0.02) * T.band(s, -8.5, 7.0, 0.1);
    color = lerp(color, float3(0.20, 0.075, 0.02), groove); high -= 0.05 * groove;
}
else if (s < 9.55 || s > 13.75)                                                   // the guard and the grip's end
{
    float lines = max(T.stroke(frac(s * 2.4) - 0.5, 0.12), T.stroke(frac(x * 1.6 + 0.25) - 0.5, 0.08));
    color = gold * lerp(1.15, 0.25, lines) * (0.8 + 0.4 * T.noise(P * 6.0)); rough = 0.33; high = -0.06 * lines;
}
else                                                                              // the grip: a leather strip wound round it
{
    float turn = s * 1.7 + 0.55 * x * sign(P.y);
    float seam = T.stroke(frac(turn) - 0.5, 0.09);
    float skin = T.fbm(P * float3(9.0, 9.0, 9.0));
    color = lerp(float3(0.070, 0.038, 0.022) * (0.6 + 0.9 * skin), 0.006, seam); metal = 0.0; rough = 0.55 + 0.2 * skin;
    high = 0.03 * skin - 0.12 * seam + 0.05 * abs(sin(frac(turn) * 3.14159));
}
'''

KNIFE = '''
float s = P.y, z = P.z;
if (s < -6.25)
{
    float low = ((-8.49e-5 * s - 1.1632e-3) * s - 5.974e-3) * s - 1.9196;
    float v = (z - low) / 4.6;
    float scratches = T.noise(float3(0, s * 1.2 + z * 0.6, z * 16.0)) * T.noise(float3(3, s * 4.0 - z * 2.0, z * 5.0));
    color = float3(0.045, 0.050, 0.055) + 0.22 * smoothstep(0.35, 0.75, scratches); rough = 0.36 + 0.15 * scratches;
    float cells = T.hex(float2(s, z) * 1.15);
    float lines = (1.0 - smoothstep(0.03, 0.07, cells)) * T.band(v, 0.50, 0.93, 0.02) * T.band(s, -23.0, -7.4, 0.6);
    color = lerp(color, float3(0.44, 0.35, 0.18), lines); high = -0.05 * lines;
    float ground = 1.0 - smoothstep(0.385, 0.40, v);                              // the edge, ground across
    float across = T.noise(float3(0, s * 14.0, z * 0.6));
    color = lerp(color, 0.50 + 0.25 * across, ground); rough = lerp(rough, 0.24 + 0.12 * across, ground); high = lerp(high, 0.01 * across, ground);
    color = lerp(color, 0.9, T.stroke(v - 0.395, 0.012));
    float edge = 1.0 - smoothstep(0.05, 0.08, v);
    color = lerp(color, 0.92, edge); rough = lerp(rough, 0.15, edge);
}
else
{
    float ring = 1.0 - smoothstep(0.24, 0.28, abs(frac((s + 2.58) / 2.265 + 0.5) - 0.5) * 2.265);
    ring = s < -5.1 || s > 8.3 ? 1.0 : s > 7.4 ? 0.0 : ring;
    float2 k = float2(s + z, s - z) * 2.6;
    float grip = max(T.stroke(frac(k.x) - 0.5, 0.16), T.stroke(frac(k.y) - 0.5, 0.16));
    color = lerp(float3(0.030, 0.034, 0.036) * (1.3 - 0.9 * grip), float3(0.36, 0.38, 0.40) * (0.7 + 0.5 * T.noise(P * float3(3, 18, 3))), ring);
    metal = ring; rough = lerp(0.68, 0.32, ring); high = -0.06 * grip * (1.0 - ring);
}
'''

SWORD = '''
float x = P.x, z = P.z;
if (x > 6.55)
{
    float u = max(0.0, (x - 90.0) / 22.0);
    float low = -5.74 + min(x - 8.0, 82.0) * 0.0308 + 0.5 * u + 4.4 * u * u * u;
    float v = (z - low) / (4.35 - low);
    float brushed = T.noise(float3(x * 0.5, P.y, z * 22.0));
    float cloud = T.fbm(float3(x * 0.12, 0, z * 0.5));
    color = float3(0.42, 0.44, 0.48) * (0.72 + 0.3 * brushed + 0.25 * cloud); rough = 0.27 + 0.12 * brushed + 0.08 * cloud; high = 0.006 * brushed;
    float inside = T.band(v, 0.44, 0.80, 0.012) * T.band(x, 9.5, 80.0, 0.25);     // a wide groove, a golden knot laid into it
    float rim = max(T.stroke(v - 0.44, 0.02), T.stroke(v - 0.80, 0.02)) * T.band(x, 9.5, 80.0, 0.25);
    float braid = T.knot(x * 0.85, (v - 0.62) / 0.16, 0.26) * T.band(x, 11.0, 78.0, 0.2);
    color = lerp(color, float3(0.055, 0.065, 0.10), inside); rough = lerp(rough, 0.42, inside); high -= 0.14 * inside;
    color = lerp(color, gold * 1.25, braid * inside); rough = lerp(rough, 0.28, braid * inside); high += 0.10 * braid * inside;
    color = lerp(color, 0.80, rim);
    float edge = 1.0 - smoothstep(0.235, 0.25, v);
    color = lerp(color, 0.72 + 0.1 * brushed, edge); rough = lerp(rough, 0.2, edge);
    color = lerp(color, 0.95, T.stroke(v - 0.243, 0.012));
}
else if (x > 2.3)                                                                 // the guard
{
    float braid = T.knot(z * 1.3, (x - 4.45) / 1.5, 0.28) * step(0.3, abs(LN.y));
    float rim = max(T.stroke(x - 2.75, 0.22), T.stroke(x - 6.1, 0.22));
    color = lerp(float3(0.10, 0.10, 0.12), gold * 1.15, max(braid, rim)); rough = lerp(0.5, 0.28, max(braid, rim)); high = 0.12 * max(braid, rim);
}
else if (x < -15.9 || x > -0.7)
{
    float lines = T.stroke(frac(x * 0.7) - 0.5, 0.1);
    color = gold * (1.0 - 0.7 * lines); rough = 0.33; high = -0.08 * lines;
}
else                                                                              // the grip: leather, a golden wire wound over it
{
    float turn = x / 2.3 + atan2(P.z + 2.0, P.y) / 6.2831853;
    float wire = T.stroke(frac(turn) - 0.5, 0.07);
    float skin = T.fbm(P * 3.0);
    color = lerp(float3(0.045, 0.022, 0.014) * (0.6 + 0.9 * skin), gold, wire); metal = wire; rough = lerp(0.6 + 0.15 * skin, 0.3, wire);
    high = 0.03 * skin + 0.1 * wire;
}
'''

SHIELD = '''
float r = length(P.xy), a = atan2(P.y, P.x);
float blows = T.fbm(P * 0.55);
float3 pale = float3(0.80, 0.80, 0.79) * (0.82 + 0.25 * blows);                   // black and white: silvered steel on black
if (FRONT)
{
    color = float3(0.10, 0.10, 0.105) * (0.65 + 0.6 * blows); rough = 0.30 + 0.15 * blows; high = 0.10 * T.noise(P * 0.9);
    float field = T.band(r, 8.2, 23.2, 0.08);                                     // black enamel, eight white rays on it
    float ray = abs(frac(a / 6.2831853 * 8.0) - 0.5) * 2.0;                       // 1 at a ray's middle
    float rays = smoothstep(0.0, 0.05, ray - 0.35 - 0.62 * (r - 8.2) / 15.0);
    color = lerp(color, float3(0.008, 0.008, 0.009) * (0.7 + 0.7 * blows), field); rough = lerp(rough, 0.26, field); metal = lerp(metal, 0.3, field);
    color = lerp(color, pale * 1.1, field * rays); metal = lerp(metal, 1.0, field * rays); high += 0.12 * field * rays;
    float braid = T.knot(a * 14.0, (r - 26.9) / 2.5, 0.24) * T.band(r, 24.0, 29.8, 0.1);   // a white knot round it
    float dark = T.band(r, 24.0, 29.8, 0.1);
    color = lerp(color, lerp(float3(0.012, 0.012, 0.013), pale * 1.2, braid), dark); rough = lerp(rough, lerp(0.5, 0.28, braid), dark);
    high += dark * (0.14 * braid - 0.1);
    float rings = max(max(T.stroke(r - 8.2, 0.35), T.stroke(r - 23.6, 0.3)), T.stroke(r - 30.2, 0.3));
    color = lerp(color, pale * 1.25, rings); metal = lerp(metal, 1.0, rings); rough = lerp(rough, 0.25, rings); high += 0.15 * rings;
    float star = smoothstep(0.0, 0.05, 0.62 - r / 8.0 + 0.30 * cos(a * 8.0));
    color = lerp(color, pale, star * step(r, 8.0)); high += 0.1 * star * step(r, 8.0);
    float along = (frac(a / 6.2831853 * 24.0) - 0.5) * 6.2831853 / 24.0 * 32.4;   // rivets round the rim
    float rivet = length(float2(along, r - 32.4));
    color = lerp(color, pale * 1.2, 1.0 - smoothstep(0.75, 0.85, rivet)); high += 0.5 * sqrt(saturate(1.0 - rivet * rivet / 0.72));
}
else                                                                              // the back: leather
{
    float skin = T.fbm(P * 1.6);
    color = float3(0.022, 0.022, 0.023) * (0.6 + 0.9 * skin); metal = 0.0; rough = 0.65; high = 0.04 * skin;
    float iron = smoothstep(30.0, 30.3, r) + step(0.5, P.z - 2.5);
    color = lerp(color, 0.22, saturate(iron)); metal = saturate(iron); rough = lerp(rough, 0.4, saturate(iron));
}
'''.replace('FRONT', 'LN.z < 0.15 && P.z < 1.5')


def make(name, code):
    if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{name}'):
        unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{name}')
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('tangent_space_normal', False)

    def node(cls, x, y, **props):
        e = lib.create_material_expression(m, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    c = node(unreal.MaterialExpressionCustom, -500, 0, code=BEFORE + code + AFTER, output_type=OUT.CMOT_FLOAT3, description=name)
    pins = []
    for n in ('P', 'LN', 'N', 'W'):
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', n)
        pins.append(pin)
    c.set_editor_property('inputs', pins)
    more = []
    for n, kind in (('Normal', OUT.CMOT_FLOAT3), ('Rough', OUT.CMOT_FLOAT1), ('Metal', OUT.CMOT_FLOAT1)):
        o = unreal.CustomOutput()
        o.set_editor_property('output_name', n)
        o.set_editor_property('output_type', kind)
        more.append(o)
    c.set_editor_property('additional_outputs', more)
    for k, (n, cls) in enumerate((('P', unreal.MaterialExpressionPreSkinnedPosition), ('LN', unreal.MaterialExpressionPreSkinnedNormal))):
        carry = node(unreal.MaterialExpressionVertexInterpolator, -800, k * 150)   # (known to the vertices only)
        assert lib.connect_material_expressions(node(cls, -1050, k * 150), '', carry, '')
        assert lib.connect_material_expressions(carry, '', c, n)
    assert lib.connect_material_expressions(node(unreal.MaterialExpressionVertexNormalWS, -800, 300), '', c, 'N')
    assert lib.connect_material_expressions(node(unreal.MaterialExpressionWorldPosition, -800, 450), '', c, 'W')
    P = unreal.MaterialProperty
    for pin, to in (('return', P.MP_BASE_COLOR), ('Normal', P.MP_NORMAL), ('Rough', P.MP_ROUGHNESS), ('Metal', P.MP_METALLIC)):
        assert lib.connect_material_property(c, pin, to) or lib.connect_material_property(c, '', to), (name, pin)
    for usage in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_NANITE):
        lib.set_material_usage(m, usage)
    lib.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(f'{PATH}/{name}')
    unreal.log_warning(f'[SD] {name} saved')


for name, code in (('M_Katana', KATANA), ('M_DualBlade', DUAL), ('M_Knife', KNIFE), ('M_KnightSword', SWORD), ('M_KnightShield', SHIELD)):
    if os.environ.get('SD_ONLY', name) == name:   # (SD_ONLY=M_KnightShield: only that one)
        make(name, code)
