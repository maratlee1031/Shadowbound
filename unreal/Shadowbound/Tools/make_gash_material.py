# Creates /Game/SD/Materials/M_Gash, the decal ASDBlood lays on a body that is opened in an execution: a hole in it that
# has a depth. What is seen at a place is looked for along the eye's way into the opening: the skin's torn edge, the pale
# fat under it, red flesh in fibres, bone where it goes deep, and dark blood standing at the bottom. Blood runs down from it.
# Parameters: Size (cm: the decal's width, height, and how far from its top the opening is), Age (s), Seed, Kind (0 a cut,
# 1 a stab, 2 burst open by a blow, 3 a hole right through: M_Hole), Long (cm, half), Wide (cm, half), Deep (cm), Turn (radians: the way the cut goes, 0
# level), Runs (cm the longest thread goes at last), Across / Down / In (the decal's own axes in the world).
# M_Hole and M_Spatter are worn: on the same body a second time, a hair's breadth outside itself (ASDBlood::Skin). Where they are
# painted goes by the body as it was made (the pose before any bone moves it: Middle0, Across0, Down0, In0), so what is painted
# bends and folds with the clothes under it.
# M_Hole shows what is behind the body in the middle of the hole (RT_Behind, made here too: FSDSeeThrough draws it), the flesh
# round that, blood that comes down from its upper edge across it (Hang: which way down is, now), and the soaked cloth round it.
# M_Spatter is somebody else's blood on them: thick in its middle, thrown in specks round that, and running down.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_gash_material.py -unattended
import unreal

PATH = '/Game/SD/Materials'
lib = unreal.MaterialEditingLibrary
COMMON = '''
struct FGash
{
    float Seed, Kind, Long, Wide, Deep; float2 Way;
    float Rnd(float n) { return frac(sin(n * 12.9898 + Seed * 78.233) * 43758.5453); }
    float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7)) + Seed) * 43758.5453); }
    float Noise(float2 p)
    {
        float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
        return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + 1), f.x), f.y);
    }
    // how deep it is open at p (cm; below 0: outside it, about so far away)
    float Open(float2 p)
    {
        float2 q = float2(dot(p, Way), dot(p, float2(-Way.y, Way.x)));
        float torn = Noise(p * 1.3) * 0.65 + Noise(p * 3.7) * 0.35 - 0.5;
        if (Kind > 1.5)   // burst: ragged all round, torn further out along a few ways
        {
            float a = atan2(q.y, q.x), r = length(q);
            float edge = Long * (0.62 + 0.38 * pow(abs(sin(a * 2.5 + Seed)), 3.0) + 0.5 * torn);
            if (Kind > 2.5)   // (right through: round, as wide as what went in, steep walls, nothing in the middle)
            {
                edge = Long * (0.90 + 0.035 * sin(a * 2.0 + Seed) + 0.02 * sin(a * 5.0 + 2.0 * Seed) + 0.05 * (Noise(p * 0.45 + 3.0) - 0.5));   // (nothing finer: straight through, it would stand on the wall as pleats)
                return r < edge ? Deep * saturate((edge - r) / 2.4) : edge - r;
            }
            return r < edge ? Deep * (1 - pow(r / edge, 1.6)) : edge - r;
        }
        float s = abs(q.x) / Long;
        float w = Wide * (Kind > 0.5 ? sqrt(saturate(1 - s * s)) : pow(saturate(1 - s * s), 0.7)) * (1 + 0.9 * torn);
        float off = abs(q.y + (Kind > 0.5 ? 0 : 0.5 * sin(q.x * 0.45 + Seed)));
        if (s >= 1) return -length(float2(abs(q.x) - Long, off));
        return off < w ? Deep * (1 - pow(off / max(w, 0.01), 2.0)) * (0.55 + 0.45 * saturate((1 - s) * 2.5)) : w - off;
    }
    // blood from the upper edge of a hole, down across it, at p: x how much of it is there, y where across the thread (-1 .. 1).
    // Every other one runs on and on; between them it hangs, draws out and falls
    float2 Falls(float2 p, float age)
    {
        float2 best = 0;
        // (the edge itself is thick with it)
        float lip = p.y + sqrt(max(0.0, Long * Long * 0.93 - p.x * p.x)), hangs = (0.5 + 2.6 * pow(Noise(float2(p.x * 0.55, 3.1)), 2.0) + 0.5 * Noise(float2(p.x * 1.9, 8.2))) * saturate(age * 3.0);
        if (abs(p.x) < 0.88 * Long && lip < hangs) best = float2(saturate((hangs - lip) / 0.12), 0.9 * (Noise(float2(p.x * 0.6, 1.7 + p.y * 0.3)) - 0.5));
        [loop] for (int k = 0; k < 9; ++k)
        {
            float x = (Rnd(k + 61) + Rnd(k + 66) - 1) * 0.86 * Long;
            float top = -sqrt(max(0.0, Long * Long * 0.93 - x * x)) - 0.6;
            float t = age - 0.06 - 0.35 * Rnd(k + 71), y = p.y - top;
            if (t <= 0 || y < 0) continue;
            float w, far;
            if (k < 3)
            {
                far = 12 * t + 300 * t * t;
                float n = Noise(float2(y * 0.55 - t * 34, k * 7.3));   // (one thread at the edge; further down it breaks up)
                w = (0.15 + 0.15 * Rnd(k + 81)) * (1 + 3.2 * exp(-y * 0.9)) * lerp(0.75 + 0.6 * n, 1.35 * smoothstep(0.28, 0.62, n), saturate((y - 2.5) / 6.0));
                x += (0.6 * sin(y * 0.23 - t * 5 + k * 2.1) + 0.25 * sin(y * 0.61 + t * 9)) * saturate(y * 0.10);
            }
            else
            {
                float each = 0.34 + 0.36 * Rnd(k + 91), c = frac(t / each + Rnd(k + 96) * step(0.3, t)), drop = max(0.0, c - 0.5) * each;
                far = 1.2 + (0.8 + 4.5 * Rnd(k + 101)) * smoothstep(0.0, 0.5, c) + 490 * drop * drop;
                w = 0.13 + (0.35 + 0.55 * Rnd(k + 106)) * exp(-y * 0.9);
                float low = (y - far + 0.6) / 1.0;
                w = max(w * step(y, far), (0.30 + 0.18 * Rnd(k + 111)) * sqrt(saturate(1 - low * low)));
            }
            float u = (p.x - x) / max(w, 0.02), there = saturate((1 - abs(u)) * w / 0.05) * saturate((far + 0.35 - y) / 0.3);
            if (there > best.x) best = float2(there, clamp(u, -1, 1));
        }
        return best;
    }
};
FGash G; G.Seed = Seed; G.Kind = Kind; G.Long = Long; G.Wide = Wide; G.Deep = Deep; G.Way = float2(cos(Turn), sin(Turn));
float2 p = float2(dot(Where - Middle.xyz, Across.xyz), dot(Where - Middle.xyz, Down.xyz));   // (not by UV: a decal's runs the other way round)
float2 UV = float2(p.x / Size.x + 0.5, (p.y + Size.z) / Size.y);
float3 eye = normalize(Eye);
float3 v = float3(dot(eye, Across.xyz), dot(eye, Down.xyz), max(0.28, -dot(eye, In.xyz)));   // (to the eye, in the decal's space)
float2 slip = -v.xy / v.z;
float open0 = G.Open(p), at = 0; float2 hit = p;
if (open0 > 0)
{
    const int kSteps = 18;
    [loop] for (int i = 1; i <= kSteps; ++i)
    {
        float d = Deep * i / kSteps; float2 pp = p + slip * d;
        if (G.Open(pp) < d) break;
        at = d; hit = pp;
    }
    // (closer to where the eye meets the wall, or the steps show as stripes)
    float half_ = 0.5 * Deep / kSteps;
    [loop] for (int j = 0; j < 5; ++j)
    {
        float2 pp = p + slip * (at + half_);
        if (at + half_ <= Deep && G.Open(pp) >= at + half_) { at += half_; hit = pp; }
        half_ *= 0.5;
    }
}
'''
LOOK = COMMON + '''
float share = saturate(at / max(0.1, Deep));
float2 q = float2(dot(hit, G.Way), dot(hit, float2(-G.Way.y, G.Way.x)));
float fibre = G.Noise(float2(q.x * 0.9, q.y * 5.5 + at * 5.0)) * 0.6 + G.Noise(float2(q.x * 2.4, q.y * 9.0 + at * 9.0)) * 0.4;
float3 fat = float3(0.50, 0.27, 0.13) * (0.7 + 0.5 * G.Noise(hit * 4.0));
float3 meat = lerp(float3(0.10, 0.004, 0.004), float3(0.36, 0.030, 0.022), fibre);
float3 pit = float3(0.022, 0.0006, 0.0008);
float skin = Kind > 0.5 && Kind < 1.5 ? 0.10 : 0.16;
float3 c = lerp(fat, meat, smoothstep(skin * 0.5, skin * 1.4, share + 0.12 * (fibre - 0.5)));
// bone, where it goes deep: ribs lie across the body
float rib = smoothstep(0.35, 0.75, sin(hit.y * 1.25 + 0.25 * hit.x + Seed)) * smoothstep(0.42, 0.62, share) * step(3.4, Deep) * step(Kind, 0.5 + 9.0 * step(1.5, Kind));
c = lerp(c, float3(0.46, 0.36, 0.23) * (0.6 + 0.6 * fibre), rib * 0.8);
c = lerp(c, pit, smoothstep(0.60, 1.0, share) * (1 - rib * 0.75));
c *= lerp(1.0, 0.55, smoothstep(0.0, 0.5, share));   // (little light gets in there)
// round it: the torn edge, then smeared thin
float wet = saturate(Age * 5.0);
float edge = smoothstep(-0.55, 0.0, open0);
float smear = smoothstep(-3.6, -0.2, open0 + 2.2 * (G.Noise(p * 0.8) - 0.5) + 1.2 * (G.Noise(p * 2.9) - 0.5)) * 0.72 * wet;
// blood running down, over what is below
float runs = 0;
[loop] for (int k = 0; k < 9; ++k)
{
    float s = (G.Rnd(k + 1) * 2 - 1) * 0.92;
    float2 from = G.Way * s * Long;
    float late = G.Rnd(k + 11) * 0.9;
    float far = Runs * (0.35 + 0.65 * G.Rnd(k + 21)) * (1 - exp(-max(0.0, Age - late) * (0.55 + 0.9 * G.Rnd(k + 31))));
    float y = p.y - from.y;
    float x = from.x + 1.1 * sin(y * 0.2 + G.Rnd(k + 41) * 6.0) * saturate(y * 0.1) + 0.3 * sin(y * 0.8 + k * 2.0);
    float w = lerp(1.0, 0.42, saturate(y / max(1.0, far))) * (0.6 + 0.8 * G.Rnd(k + 51));
    float thread = smoothstep(w + 0.25, w - 0.15, abs(p.x - x)) * step(-0.3, y) * smoothstep(far + 0.4, far - 0.4, y);
    float head = smoothstep(w * 1.7 + 0.2, w * 1.7 - 0.25, length((p - float2(x, from.y + far)) * float2(1.0, 0.6))) * step(1.0, far);
    runs = max(runs, max(thread, head));
}
float3 blood = lerp(float3(0.20, 0.0035, 0.0045), float3(0.075, 0.0014, 0.002), smoothstep(0.3, 1.0, runs));
float outside = step(open0, 0.0);
float a = max(max(1 - outside, edge), max(smear, runs * 0.96));
float3 rest = lerp(blood, float3(0.16, 0.006, 0.006), edge);
if (Kind > 2.5)   // (round a hole right through the clothes are only soaked: no torn edge)
{
    rest = float3(0.055, 0.0012, 0.0016);
    a = max(max(1 - outside, edge), max(runs * 0.94, 0.85 * wet * smoothstep(-5.0, -0.2, open0 + 3.0 * (G.Noise(p * 0.35) - 0.5))));
}
float2 rim = smoothstep(0.0, 0.05, UV) * smoothstep(0.0, 0.05, 1.0 - UV);
return float4(lerp(c, rest, outside), a * rim.x * rim.y);
'''
SHAPE = COMMON + '''
// the opening's own walls, by how the depth changes there; the skin swells up a little round it
const float e = 0.22;
float2 g = float2(G.Open(hit + float2(e, 0)) - G.Open(hit - float2(e, 0)), G.Open(hit + float2(0, e)) - G.Open(hit - float2(0, e))) / (2 * e);
g = clamp(g, -2.2, 2.2) * (open0 > 0 ? 1.0 : 0.55 * smoothstep(-1.4, 0.0, open0));
g += open0 > 0 ? (float2(G.Noise(hit * 5.0), G.Noise(hit * 5.0 + 9.0)) - 0.5) * 1.1 : 0;
float3 flat_ = normalize(cross(ddy(Where), ddx(Where)));
flat_ *= dot(flat_, eye) < 0 ? -1 : 1;
return normalize(flat_ + Across.xyz * g.x + Down.xyz * g.y);
'''
# ---- on the body's own surface
WORN = '''
float3 rest = Rest - Middle0.xyz;
float inward = dot(rest, In0.xyz) * Cm;   // (cm into the body from where it is painted: its other side has none)
float2 p = float2(dot(rest, Across0.xyz), dot(rest, Down0.xyz)) * Cm;
float grain = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy + 5.588238 * View.StateFrameIndexMod8, float2(0.06711056, 0.00583715))));
'''
# ---- the hole right through
HOLE = COMMON.replace('''float2 p = float2(dot(Where - Middle.xyz, Across.xyz), dot(Where - Middle.xyz, Down.xyz));   // (not by UV: a decal's runs the other way round)
float2 UV = float2(p.x / Size.x + 0.5, (p.y + Size.z) / Size.y);
''', WORN + '''if (Shown < 0.5 || inward > 11.0 || inward < -16.0 || abs(p.x) > 3.0 * Long || p.y < -2.4 * Long || p.y > Long + Runs + 6.0) return NOTHING;
''') + '''
float2 hang = float2(dot(p, float2(Hang.y, -Hang.x)), dot(p, Hang.xy));   // (what falls does it straight down, however the body leans by now)
float2 falls = open0 > -0.5 ? G.Falls(hang, Age) : 0;
float through = open0 > 0 ? smoothstep(0.90, 0.99, at / max(0.1, Deep)) : 0;
// the clothes round it: soaked, and what runs down them
float soaked = saturate(Age * 5.0) * smoothstep(-4.6, -0.5, open0 + 3.4 * (G.Noise(p * 0.35) - 0.5) + 1.0 * (G.Noise(p * 1.6) - 0.5));
float runs = 0;
[loop] for (int k = 0; k < 7 && open0 <= 0; ++k)
{
    float s = (G.Rnd(k + 1) * 2 - 1) * 0.86;
    float y = p.y - Long * 0.9 * sqrt(1 - s * s), late = 0.1 + G.Rnd(k + 11) * 0.8;
    float far = Runs * (0.3 + 0.7 * G.Rnd(k + 21)) * (1 - exp(-max(0.0, Age - late) * (0.55 + 0.9 * G.Rnd(k + 31))));
    float x = s * Long + 1.0 * sin(y * 0.2 + G.Rnd(k + 41) * 6.0) * saturate(y * 0.1) + 0.3 * sin(y * 0.8 + k * 2.0);
    float w = lerp(0.8, 0.34, saturate(y / max(1.0, far))) * (0.6 + 0.8 * G.Rnd(k + 51));
    float thread = smoothstep(w + 0.2, w - 0.15, abs(p.x - x)) * step(-0.6, y) * smoothstep(far + 0.4, far - 0.4, y);
    float drop = smoothstep(w * 1.6 + 0.2, w * 1.6 - 0.2, length((p - float2(x, p.y - y + far)) * float2(1.0, 0.6))) * step(1.0, far);
    runs = max(runs, max(thread, drop));
}
'''
HOLE_LOOK = HOLE.replace('NOTHING', '0') + '''
float share = saturate(at / max(0.1, Deep));
float lump = G.Noise(hit * 0.7) * 0.7 + G.Noise(hit * 1.7 + 5.0) * 0.3;
float3 c = lerp(float3(0.026, 0.0012, 0.0011), float3(0.004, 0.0002, 0.0002), smoothstep(0.0, 0.7, share)) * (0.25 + 1.4 * lump);
c = lerp(c, lerp(float3(0.020, 0.0006, 0.0007), float3(0.045, 0.0009, 0.0012), runs), step(open0, 0.0));
c = lerp(c, 0, through);
c = lerp(c, float3(0.032, 0.0005, 0.0006), falls.x);
float there = max(step(-0.45, open0), max(runs, 0.92 * soaked));
return float4(c, there > 0.999 || there > grain ? 1 : 0);
'''
HOLE_BEHIND = HOLE.replace('NOTHING', '0') + '''
return Behind.rgb * through * (1 - falls.x);
'''
HOLE_WET = HOLE.replace('NOTHING', '0.8') + '''
return lerp(open0 > 0 ? 0.85 : lerp(0.55, 0.16, runs), 0.12, falls.x);
'''
HOLE_SHINE = HOLE.replace('NOTHING', '0') + '''
return lerp(open0 > 0 ? 0.03 * (1 - through) : lerp(0.2, 0.5, runs), 0.5, falls.x);   // (under so hard a light raw flesh would shine white)
'''
HOLE_SHAPE = HOLE.replace('NOTHING', 'Out') + '''
if (open0 <= 0 && falls.x <= 0) return Out;
const float e = 0.3;
float2 g = open0 > 0 ? float2(G.Open(hit + float2(e, 0)) - G.Open(hit - float2(e, 0)), G.Open(hit + float2(0, e)) - G.Open(hit - float2(0, e))) / (2 * e) : 0;
g = clamp(g, -0.7, 0.7) + (float2(G.Noise(hit * 1.1), G.Noise(hit * 1.1 + 9.0)) - 0.5) * 0.35;
float3 flat_ = -In.xyz;   // (not the clothes': there are none any more)
float3 wall = normalize(flat_ + Across.xyz * g.x + Down.xyz * g.y);
float3 side = normalize(Across.xyz * Hang.y - Down.xyz * Hang.x);
return normalize(lerp(wall, flat_ * sqrt(saturate(1.02 - falls.y * falls.y)) + side * falls.y, falls.x));
'''
# ---- somebody else's blood
STAIN = COMMON[:COMMON.index('FGash G;')].replace('};', '''
    // how thick it lies at p (below 0: none)
    float Lies(float2 p, float Age, float Runs)
    {
        float2 q = p + 2.6 * (float2(Noise(p * 0.33), Noise(p * 0.33 + 7.0)) - 0.5) + 1.1 * (float2(Noise(p * 1.2 + 3.0), Noise(p * 1.2 + 11.0)) - 0.5);
        float h = (1 - length(q / float2(Long, Wide))) * 1.5 + 0.9 * (Noise(p * 0.6 + 2.0) - 0.5) + 0.35 * (Noise(p * 2.3) - 0.5);
        // thrown round it: the further the fewer, each drawn out the way it flew
        float away = length(p / float2(Long, Wide)); float2 way = p / max(0.1, length(p));
        [loop] for (int n = 0; n < 3; ++n)
        {
            float cell = 1.2 + 1.7 * n; float2 at = p / cell + 13.7 * n, i = floor(at);
            float2 o = (at - i - 0.35 - 0.3 * float2(Hash(i + 3.1), Hash(i + 8.7))) * cell;
            o = float2(dot(o, way) * 0.55, dot(o, float2(-way.y, way.x)));
            float big = cell * (0.06 + 0.24 * pow(Hash(i + 1.9), 2.0));
            if (Hash(i + 5.3) < 0.85 * exp(-0.62 * max(0.0, away - 0.6))) h = max(h, (big - length(o)) / 0.35);
        }
        [loop] for (int k = 0; k < 12; ++k)
        {
            float s = (Rnd(k + 1) * 2 - 1) * 0.92, late = Rnd(k + 11) * 0.5;
            float y = p.y - Wide * (0.55 * sqrt(1 - s * s) - 0.15);
            float far = Runs * (0.22 + 0.78 * pow(Rnd(k + 21), 1.5)) * (1 - exp(-(Age + 0.12 - late * 0.4) * (0.7 + 1.1 * Rnd(k + 31))));
            float x = s * Long * 0.9 + 0.8 * sin(y * 0.24 + Rnd(k + 41) * 6.0) * saturate(y * 0.12) + 0.22 * sin(y * 0.9 + k * 2.0);
            float w = lerp(0.62, 0.24, saturate(y / max(1.0, far))) * (0.55 + 0.75 * Rnd(k + 51));
            if (y > -0.5 && y < far) h = max(h, (w - abs(p.x - x)) / 0.3);
            h = max(h, far > 1 ? (w * 1.5 - length((p - float2(x, p.y - y + far)) * float2(1.0, 0.6))) / 0.3 : -1);
        }
        return h;
    }
};''') + '''FGash G; G.Seed = Seed; G.Kind = 2; G.Long = Long; G.Wide = Wide; G.Deep = 1; G.Way = float2(1, 0);
''' + WORN + '''if (Shown < 0.5 || inward > 15.0 || inward < -24.0 || abs(p.x) > 4.0 * Long || p.y < -3.0 * Wide || p.y > 5.0 * Wide + Runs) return NOTHING;
float back = 2.4 * smoothstep(1.0, 6.0, inward + 4.0 * (G.Noise(p * 0.45 + 21.0) - 0.5)) * (1 - smoothstep(3.0, 9.0, p.y));   // (it was thrown from the front: not over the crown)
float h = G.Lies(p, Age, Runs) - back;
'''
STAIN_LOOK = STAIN.replace('NOTHING', '0') + '''
return float4(lerp(float3(0.060, 0.0009, 0.0011), float3(0.020, 0.0003, 0.0004), smoothstep(0.1, 1.1, h)), h > 0.35 * grain ? 1 : 0);
'''
STAIN_SHAPE = STAIN.replace('NOTHING', 'Out') + '''
const float e = 0.12;
float2 g = float2(min(1.0, G.Lies(p + float2(e, 0), Age, Runs) - back) - min(1.0, h), min(1.0, G.Lies(p + float2(0, e), Age, Runs) - back) - min(1.0, h)) / e * 0.16;
return normalize(Out - Across.xyz * clamp(g.x, -0.6, 0.6) - Down.xyz * clamp(g.y, -0.6, 0.6));
'''
BEHIND = 'RT_Behind'
if not unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{BEHIND}'):
    unreal.AssetToolsHelpers.get_asset_tools().create_asset(BEHIND, PATH, unreal.TextureRenderTarget2D, unreal.TextureRenderTargetFactoryNew())
behind = unreal.load_asset(f'{PATH}/{BEHIND}')
behind.set_editor_property('render_target_format', unreal.TextureRenderTargetFormat.RTF_RGBA16F)
behind.set_editor_property('size_x', 1280)   # (the films' own shape, 2.39 : 1)
behind.set_editor_property('size_y', 536)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{BEHIND}')
for NAME in ('M_Gash', 'M_Hole', 'M_Spatter'):
    IS_HOLE, IS_WORN = NAME == 'M_Hole', NAME != 'M_Gash'
    full = f'{PATH}/{NAME}'
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        m = unreal.load_asset(full)
        lib.delete_all_material_expressions(m)
    else:
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('material_domain', unreal.MaterialDomain.MD_SURFACE if IS_WORN else unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED if IS_WORN else unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('opacity_mask_clip_value', 0.4)
    m.set_editor_property('tangent_space_normal', False)
    if IS_WORN:
        lib.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
        lib.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_CLOTHING)


    def add(cls, x, y, **props):
        e = lib.create_material_expression(m, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e


    wires = [ ('Eye', add(unreal.MaterialExpressionCameraVectorWS, -1300, 80), ''),
             ('Where', add(unreal.MaterialExpressionWorldPosition, -1300, 160), '')]
    if IS_WORN:
        rest = add(unreal.MaterialExpressionVertexInterpolator, -1300, -80)
        if not lib.connect_material_expressions(add(unreal.MaterialExpressionPreSkinnedPosition, -1600, -80), '', rest, ''):
            unreal.log_error(f'[SD] {NAME}: the body as it was made is not known')
        out = add(unreal.MaterialExpressionVertexNormalWS, -1300, 0)
        wires += [('Rest', rest, ''), ('Out', out, '')]
    for k, (n, v) in enumerate((('Age', 3.0), ('Seed', 1.0), ('Kind', 0.0), ('Long', 9.0), ('Wide', 1.8), ('Deep', 4.0), ('Turn', 0.4), ('Runs', 40.0)) + ((('Cm', 1.0), ('Shown', 0.0)) if IS_WORN else ())):
        wires.append((n, add(unreal.MaterialExpressionScalarParameter, -1300, 260 + 90 * k, parameter_name=n, default_value=v), ''))
    for k, (n, v) in enumerate((('Size', (44, 76, 18)), ('Middle', (0, 0, 0)), ('Across', (1, 0, 0)), ('Down', (0, 0, -1)), ('In', (0, 1, 0)))
                               + ((('Middle0', (0, 0, 0)), ('Across0', (1, 0, 0)), ('Down0', (0, 0, -1)), ('In0', (0, 1, 0)), ('Hang', (0, 1, 0))) if IS_WORN else ())):
        wires.append((n, add(unreal.MaterialExpressionVectorParameter, -1300, 1000 + 180 * k, parameter_name=n, default_value=unreal.LinearColor(*v, 0)), ''))


    def custom(code, kind, y):
        c = add(unreal.MaterialExpressionCustom, -700, y, code=code, output_type=kind)
        pins = []
        for n, _, _ in wires:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', n)
            pins.append(pin)
        c.set_editor_property('inputs', pins)
        for n, src, pin in wires:
            if not lib.connect_material_expressions(src, pin, c, n):
                unreal.log_error(f'[SD] {NAME}: not connected: {n}')
        return c


    P = unreal.MaterialProperty
    look = custom(HOLE_LOOK if IS_HOLE else STAIN_LOOK if IS_WORN else LOOK, unreal.CustomMaterialOutputType.CMOT_FLOAT4, 0)
    shape = custom(HOLE_SHAPE if IS_HOLE else STAIN_SHAPE if IS_WORN else SHAPE, unreal.CustomMaterialOutputType.CMOT_FLOAT3, 500)
    for k, (channels, to) in enumerate((('rgb', P.MP_BASE_COLOR), ('a', P.MP_OPACITY_MASK if IS_WORN else P.MP_OPACITY))):
        mask = add(unreal.MaterialExpressionComponentMask, -300, 150 * k, **{ch: ch in channels for ch in 'rgba'})
        lib.connect_material_expressions(look, '', mask, '')
        lib.connect_material_property(mask, '', to)
    lib.connect_material_property(shape, '', P.MP_NORMAL)
    if IS_WORN:   # (over the body itself, not in it)
        push = add(unreal.MaterialExpressionMultiply, -900, -80, const_b=0.12)
        lib.connect_material_expressions(out, '', push, 'A')
        lib.connect_material_property(push, '', P.MP_WORLD_POSITION_OFFSET)
    if IS_HOLE:
        eye = add(unreal.MaterialExpressionScreenPosition, -1700, 1900)
        seen = add(unreal.MaterialExpressionTextureSampleParameter2D, -1300, 1900, parameter_name='Behind', texture=behind, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        if not lib.connect_material_expressions(eye, 'ViewportUV', seen, 'UVs'):
            unreal.log_error(f'[SD] {NAME}: the picture behind has no place')
        wires.append(('Behind', seen, 'RGB'))
        lib.connect_material_property(custom(HOLE_BEHIND, unreal.CustomMaterialOutputType.CMOT_FLOAT3, 900), '', P.MP_EMISSIVE_COLOR)
        wires.pop()
        lib.connect_material_property(custom(HOLE_WET, unreal.CustomMaterialOutputType.CMOT_FLOAT1, 1300), '', P.MP_ROUGHNESS)
        lib.connect_material_property(custom(HOLE_SHINE, unreal.CustomMaterialOutputType.CMOT_FLOAT1, 1700), '', P.MP_SPECULAR)
    for k, (value, to) in enumerate(((None if IS_HOLE else 0.2, P.MP_ROUGHNESS), (0.0, P.MP_METALLIC), (None if IS_HOLE else 0.55, P.MP_SPECULAR))):
        if value is None:
            continue
        lib.connect_material_property(add(unreal.MaterialExpressionConstant, -300, 420 + 80 * k, r=value), '', to)
    lib.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(full)
    unreal.log_warning(f'[SD] {NAME} saved')
