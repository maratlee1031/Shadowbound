"""Makes the look of a shadow that gets up off the floor in the story's films (ASDShowcaseFighter::LieAsShadow).
M_FloorShadow: a body thrown flat on the floor away from a lamp, black and nothing else; its far end comes up as if a wall
stood there that moves in on its feet, till all of it stands. M_ShadowSoft: laid over the picture before the lens blurs it,
makes that body's outline soft and a little restless. M_FilmHaze: pale light that hangs in the air, on a plane behind
somebody who is to be seen as a black shape. Run it with the editor's -run=pythonscript."""
import unreal

PATH = '/Game/SD/Materials'
L = unreal.MaterialEditingLibrary
FLOAT = unreal.CustomMaterialOutputType


def fresh(name):
    if unreal.EditorAssetLibrary.does_asset_exist(PATH + '/' + name):
        m = unreal.load_asset(PATH + '/' + name)
        L.delete_all_material_expressions(m)
        return m
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())


def add(m, cls, x, y, **props):
    e = L.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def custom(m, x, y, code, wires, out):
    e = add(m, unreal.MaterialExpressionCustom, x, y, code=code, output_type=out)
    inputs = []
    for n, _ in wires:
        i = unreal.CustomInput()
        i.set_editor_property('input_name', n)
        inputs.append(i)
    e.set_editor_property('inputs', inputs)
    for n, src in wires:
        if not L.connect_material_expressions(src, '', e, n):
            unreal.log_error('[SD] not connected: ' + n)
    return e


def save(m, name):
    L.recompile_material(m)
    unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log('[SD] made ' + PATH + '/' + name)


M = fresh('M_FloorShadow')
M.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
M.set_editor_property('two_sided', True)
for use in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_CLOTHING, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS):
    L.set_material_usage(M, use)
L.connect_material_property(add(M, unreal.MaterialExpressionConstant3Vector, -300, -200, constant=unreal.LinearColor(0.0, 0.0, 0.0, 1.0)), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
where = add(M, unreal.MaterialExpressionWorldPosition, -1100, 0, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
feet = add(M, unreal.MaterialExpressionVectorParameter, -1100, 150, parameter_name='Feet')
off = add(M, unreal.MaterialExpressionSubtract, -900, 0)
L.connect_material_expressions(where, '', off, 'A')
L.connect_material_expressions(feet, '', off, 'B')
near = add(M, unreal.MaterialExpressionTruncateLWC, -750, 0)
L.connect_material_expressions(off, '', near, '')
away = add(M, unreal.MaterialExpressionVectorParameter, -900, 300, parameter_name='Away', default_value=unreal.LinearColor(0.0, 1.0, 0.0, 0.0))
length = add(M, unreal.MaterialExpressionScalarParameter, -900, 500, parameter_name='Length', default_value=1.0)
rise = add(M, unreal.MaterialExpressionScalarParameter, -900, 600, parameter_name='Rise', default_value=1.0)
CODE = '''
float2 d = A.xy, q = float2(-d.y, d.x);
float s = dot(P.xy, d), w = dot(P.xy, q), h = max(P.z, 0.0);
float wall = (K * 200.0 + 40.0) * (1.0 - U);     // how far along the shadow it bends up
float R = lerp(20.0, 0.5, smoothstep(0.6, 1.0, U));
// what has come off the floor is a body again, as thick as it was; what still lies there is flat
float full = max(smoothstep(0.7, 1.0, U), smoothstep(-10.0, 45.0, h * K - wall));
float a = s * (1.0 - full) + h * K;
float e = (a - wall) / R;
float up = e > 20.0 ? a - wall : R * log(1.0 + exp(e));
up = max(0.0, up - R * log(1.0 + exp(-min(wall / R, 60.0))));
float along = a - up;
float3 to = float3((d * (along + s * full) + q * w * (1.0 + 0.0014 * max(along, 0.0))), up + 1.0 * (1.0 - full) + 0.004 * h * (1.0 - full));
return to - P;
'''
L.connect_material_property(custom(M, -400, 100, CODE, [('P', near), ('A', away), ('K', length), ('U', rise)], FLOAT.CMOT_FLOAT3), '', unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
save(M, 'M_FloorShadow')

M = fresh('M_ShadowSoft')
M.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
M.set_editor_property('blendable_location', unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_DOF)     # (what is behind it as the lens has blurred it)
ID = unreal.SceneTextureId
picture = add(M, unreal.MaterialExpressionSceneTexture, -900, 0, scene_texture_id=ID.PPI_POST_PROCESS_INPUT0)
own = add(M, unreal.MaterialExpressionSceneTexture, -900, 200, scene_texture_id=ID.PPI_CUSTOM_DEPTH)
mark = add(M, unreal.MaterialExpressionSceneTexture, -900, 300, scene_texture_id=ID.PPI_CUSTOM_STENCIL)
depth = add(M, unreal.MaterialExpressionSceneTexture, -900, 400, scene_texture_id=ID.PPI_SCENE_DEPTH)
time = add(M, unreal.MaterialExpressionTime, -900, 600)
form = add(M, unreal.MaterialExpressionScalarParameter, -900, 800, parameter_name='Form', default_value=0.0)
mist = add(M, unreal.MaterialExpressionScalarParameter, -900, 900, parameter_name='Mist', default_value=0.0)
stray = add(M, unreal.MaterialExpressionScalarParameter, -900, 1300, parameter_name='Stray', default_value=0.0)   # the fight: no edge at all; its outline drifts this far (cm)
wide = add(M, unreal.MaterialExpressionScalarParameter, -900, 700, parameter_name='Wide', default_value=13.0)   # of 720 lines
keen = add(M, unreal.MaterialExpressionScalarParameter, -900, 1500, parameter_name='Keen', default_value=1.0)     # the films: 1 where the lens is sharp on it, 0 where the lens itself blurs its outline
film = add(M, unreal.MaterialExpressionScalarParameter, -900, 1200, parameter_name='Film', default_value=0.0)     # the films: how far smoke tears its outline (cm)
# how much of the picture's light the camera leaves (a close-up's is dark): taken out with the exposure
left = add(M, unreal.MaterialExpressionScalarParameter, -900, 1100, parameter_name='Left', default_value=1.0)
shown = add(M, unreal.MaterialExpressionMultiply, -700, 1000)
L.connect_material_expressions(add(M, unreal.MaterialExpressionEyeAdaptation, -900, 1000), '', shown, 'A')
L.connect_material_expressions(left, '', shown, 'B')
CODE = '''
float2 uv = GetDefaultSceneTextureUV(Parameters, 13);
float2 one = View.BufferSizeAndInvSize.zw * View.ViewSizeAndInvSize.y / 720.0;
float2 at = uv * View.BufferSizeAndInvSize.xy / View.ViewSizeAndInvSize.y;
float live = sin(at.x * 23.0 + T * 0.9 + 2.1 * sin(at.y * 17.0 - T * 1.7)) * sin(at.y * 29.0 + T * 2.3 + 1.7 * sin(at.x * 13.0));
float wide = W * (1.0 + 0.45 * live);
float turn = 6.2832 * frac(52.9829 * frac(dot(uv * View.BufferSizeAndInvSize.xy, float2(0.06711, 0.00584)) + View.StateFrameIndexMod8 * 0.37));
if (R > 0.0)
{
    // The films': no model painted black. Its shape is whole; along its outline it thins out, inwards and outwards, what is
    // behind it coming through, and it goes up in smoke: thin threads rise from every shoulder and horn and are gone a hand
    // higher. W (the soft piece) and R (the smoke) are cm on the body.
    float4 mid = mul(float4(K, 1.0), ResolvedView.TranslatedWorldToClip);
    float deep = max(mid.w, 20.0), px = View.ViewToClip[1][1] * 360.0 / deep;
    float2 from = (at - (mid.xy / deep * float2(0.5, -0.5) + 0.5) * float2(View.ViewSizeAndInvSize.x * View.ViewSizeAndInvSize.w, 1.0)) * 720.0 / px;
    float w = clamp(W * px, clamp(9.0 * px, 8.0, 15.0), 60.0), stir = min(0.45 * R * px, 30.0), top = min(4.6 * R * px, 150.0);
    // (never beyond the picture's border: what lies there in the memory is no picture)
    float2 low = (View.ViewRectMin.xy + 1.0) * View.BufferSizeAndInvSize.zw, high = (View.ViewRectMin.xy + View.ViewSizeAndInvSize.xy - 1.0) * View.BufferSizeAndInvSize.zw;
    bool own = abs(S.r - 99.0) < 0.5 && O.r < D.r + 3.0, any = own;
    for (int j = 0; j < 18 && !any; ++j)
    {
        float a = j * 2.39996 + turn;
        any = abs(SceneTextureLookup(clamp(uv + float2(cos(a), sin(a)) * sqrt((j + 0.5) / 18.0) * (w + stir) * one, low, high), 25, false).r - 99.0) < 0.5;
    }
    for (int u = 0; u < 9 && !any; ++u)
    {
        any = abs(SceneTextureLookup(clamp(uv + float2(0.0, (u + 0.5) / 9.0 * top) * one, low, high), 25, false).r - 99.0) < 0.5;
    }
    if (!any)
    {
        return C.rgb;
    }
    float3 q = float3(from.x, from.y + T * 16.0, T * 4.0);
    float2 smoke = float2(GradientNoise3D_ALU(q / 19.0, false, 0.0), GradientNoise3D_ALU(q / 19.0 + 31.7, false, 0.0))
        + 0.5 * float2(GradientNoise3D_ALU(q / 8.0 + 11.3, false, 0.0), GradientNoise3D_ALU(q / 8.0 + 57.1, false, 0.0));
    float2 drift = (smoke + float2(0.0, 0.35)) * stir * one;
    // (as it is, and as the smoke carries it: the smoke only adds to it. Where it ate into it, a pale piece of the body showed)
    float2 sums = 0.0;
    float all = 0.0, beside = 0.0, before = 0.0, deepAll = 0.0, deepSum = 0.0;
    float3 behind = 0.0;
    for (int n = 0; n < 56; ++n)
    {
        int moved = n & 1;
        float r = sqrt((n / 2 + 0.5) / 28.0), a = (n / 2) * 2.39996 + turn + moved * 1.1, g = exp(-1.7 * r * r);
        float2 p = clamp(uv + drift * moved + float2(cos(a), sin(a)) * r * w * one, low, high);
        float z = SceneTextureLookup(p, 13, false).r, seen = SceneTextureLookup(p, 1, false).r;
        bool its = abs(SceneTextureLookup(p, 25, false).r - 99.0) < 0.5;
        // (somebody stands before it there: it goes on behind them. And beside it, before what is behind it)
        bool nearer = own ? seen < min((its ? z : O.r) - 12.0, deep - 40.0) : seen < min(D.r - 60.0, deep - 45.0) && !(its && z < seen + 3.0);
        bool counts = (own && nearer) || (its && (own || z < D.r + 3.0));     // (what stands before it is not darkened)
        sums[moved] += counts ? g : 0.0;
        all += 0.5 * g;
        before += nearer ? 0.5 * g : 0.0;
        deepSum += counts && its ? z * g : 0.0;
        deepAll += counts && its ? g : 0.0;
        if (!its && !nearer)
        {
            behind += SceneTextureLookup(p, 14, false).rgb * View.OneOverPreExposure.x * g;
            beside += g;
        }
    }
    float d = max(sums.x, sums.y) / all;
    // One must see whose it is: seen again through a narrower window, a horn and a plate stay. At its outline both say a half,
    // from inside and from outside, so no line is left there.
    float core = 0.0;
    for (int c = 0; c < 20; ++c)
    {
        float a = c * 2.39996 + turn;
        float2 p = clamp(uv + float2(cos(a), sin(a)) * sqrt((c + 0.5) / 20.0) * 0.42 * w * one, low, high);
        bool its = abs(SceneTextureLookup(p, 25, false).r - 99.0) < 0.5;
        core += its && (own || SceneTextureLookup(p, 13, false).r < D.r + 3.0) ? 0.05 : 0.0;
    }
    d = max(d, own ? max(core, 0.56) : core);
    // the smoke that rises: in a column a hand wide the body goes on upwards, as far as the smoke is thick there, ever thinner
    // and ever wider. (Little of it over the head: its horns, its hair say whose shadow it is)
    float tall = GradientNoise3D_ALU(float3(from.x / 10.0, (from.y + T * 26.0) / 36.0, T * 0.3), false, 0.0)
        + 0.35 * GradientNoise3D_ALU(float3(from.x / 5.0 + 9.0, (from.y + T * 36.0) / 22.0, T * 0.4 + 40.0), false, 0.0);
    float lift = saturate(0.25 + 1.5 * tall) * top * lerp(1.0, 0.25, smoothstep(12.0, 42.0, -from.y)), thread = 0.0;
    for (int t = 0; t < 36; ++t)
    {
        float f = (t + 0.5) / 36.0, a = t * 2.39996 + turn;
        float2 p = clamp(uv + float2(smoke.x * stir * 2.0 * f + cos(a) * w * (0.35 + 0.75 * f), lift * f + sin(a) * w * 0.4) * one, low, high);
        bool its = abs(SceneTextureLookup(p, 25, false).r - 99.0) < 0.5 && (own || SceneTextureLookup(p, 13, false).r < D.r + 3.0);
        thread += its ? (1.0 - f) / 18.0 : 0.0;
    }
    thread = smoothstep(0.1, 1.0, thread);
    float dark = 1.0 - (1.0 - smoothstep(0.12, 0.86, d)) * (1.0 - 0.85 * thread * saturate(lift / (0.8 * w)));
    // (its own surface is never shown, whatever light falls on it: at the outline there is what lies beside it, inside and
    // outside the same. What the lens has blurred over it, somebody near, stays)
    float3 around = beside > 0.0 ? behind / beside : 0.0;
    float3 back = (own ? around : lerp(C.rgb, around, smoothstep(0.2, 0.45, d) * (beside > 0.0 ? 1.0 : 0.0))) * (1.0 - dark);
    back = lerp(back, C.rgb, saturate(3.0 * before / all));
    if (!own || F <= 0.0)
    {
        return back;
    }
    // (its shape, the great turns of it only: how the depth goes over a wide piece, not what it wears)
    float here = deepSum / max(deepAll, 1.0e-4), wide3 = clamp(13.0 * px, 6.0, 110.0);
    float2 turns = 0.0;
    for (int k = 0; k < 48; ++k)
    {
        float r = sqrt((k + 0.5) / 48.0), a = k * 2.39996 + turn;
        float2 o = float2(cos(a), sin(a)) * r, p = clamp(uv + o * wide3 * one, low, high);
        bool its = abs(SceneTextureLookup(p, 25, false).r - 99.0) < 0.5;
        turns += o * (its ? clamp((SceneTextureLookup(p, 13, false).r - here) / 20.0, -1.2, 1.2) : 0.5);
    }
    turns /= 48.0 * 0.25;
    float3 way = normalize(float3(turns, 0.8));
    float light = pow(saturate(dot(way, normalize(float3(-0.8, -0.55, 0.12)))), 1.7) + 0.22 * pow(saturate(dot(way, normalize(float3(0.9, -0.4, -0.1)))), 2.0);
    return back + float3(0.93, 0.93, 1.0) * (F * light * smoothstep(0.6, 1.0, d) / max(X, 1.0e-6));
}
float breath = 42.0, reach = M > 0.0 ? breath : W * 1.5;
if (G > 0.0)
{
    // (where the body is in the picture, and how big: what is far from it is left alone at once; what is W and G wide is so
    // on the body, however near the camera is)
    float4 mid = mul(float4(K, 1.0), ResolvedView.TranslatedWorldToClip);
    float px = View.ViewToClip[1][1] * 360.0 / max(mid.w, 20.0);
    float2 off = (at - (mid.xy / max(mid.w, 20.0) * float2(0.5, -0.5) + 0.5) * float2(View.ViewSizeAndInvSize.x * View.ViewSizeAndInvSize.w, 1.0)) * 720.0;
    if (dot(off, off) > 270.0 * 270.0 * px * px)
    {
        return C.rgb;
    }
    W = clamp(W * px, 7.0, 70.0);
    G = min(G * px, 24.0);
    breath = reach = 2.2 * W;
}
// (most of the picture is nowhere near a shadow: seen from a few points, and left alone)
float near = 0.0, far = 0.0;
for (int j = 0; j < 10; ++j)
{
    float a = j * 2.39996 + turn, r = sqrt((j + 0.5) / 10.0);
    float2 p = uv + float2(cos(a), sin(a)) * r * reach * one;
    bool its = abs(SceneTextureLookup(p, 25, false).r - 99.0) < 0.5;
    near = its ? 1.0 : near;
}
bool own = abs(S.r - 99.0) < 0.5 && O.r < D.r + 3.0;     // (it is what one sees here: nobody stands before it)
if (near < 0.5 && !own)
{
    return C.rgb;
}
for (int l = 0; l < 12; ++l)
{
    float2 o = float2(cos(l * 2.39996), sin(l * 2.39996)) * sqrt((l + 0.5) / 12.0) * W * 1.5 * one;
    far = max(far, abs(SceneTextureLookup(uv + o, 25, false).r - 99.0) < 0.5 ? 1.0 : 0.0);
}
// a pale breath round it, seen only where what is behind it is as dark as it is itself (the fight: one must see it).
// Light is given here as it is to look on the screen: a stage's own exposure is taken out of it
float3 below = C.rgb;
if (M > 0.0 && !own)
{
    float body = 0.0, whole = 0.0, stands = 1.0e9;
    for (int m = 0; m < 16; ++m)
    {
        float r = sqrt((m + 0.5) / 16.0), a = m * 2.39996 + turn, g = exp(-2.0 * r * r);
        float2 p = uv + float2(cos(a), sin(a)) * r * breath * one;
        bool its = abs(SceneTextureLookup(p, 25, false).r - 99.0) < 0.5;
        body += its ? g : 0.0;
        whole += g;
        stands = its ? min(stands, SceneTextureLookup(p, 13, false).r) : stands;
    }
    if (G > 0.0 && D.r > stands - 10.0)
    {
        // (the air beside it ripples)
        float2 w = float2(sin(at.y * 95.0 + T * 5.0 + 2.0 * sin(at.x * 40.0)), sin(at.x * 80.0 - T * 4.0 + 2.0 * sin(at.y * 46.0 + T * 1.7)));
        below = SceneTextureLookup(uv + w * 3.4 * smoothstep(0.02, 0.4, body / whole) * one, 14, false).rgb * View.OneOverPreExposure.x;
    }
    if (body > 0.0 && D.r > stands + 60.0)
    {
        float lit = dot(C.rgb, float3(0.3, 0.59, 0.11)) * X;
        below += float3(0.86, 0.93, 1.0) * M * smoothstep(0.0, 0.6, body / whole) * (1.0 - smoothstep(0.0, 0.05, lit)) / max(X, 1.0e-6);
    }
}
if (far < 0.5)
{
    return below;
}
float sum = 0.0, all = 0.0;
float3 back = 0.0;
if (G > 0.0)
{
    // The fight's: nowhere a line where it ends. It thins out over a wide piece, inwards as well, what is behind it coming
    // through (taken from beside it), and its outline drifts upwards like smoke
    float2 q = at * 720.0 / max(G, 1.0) * 0.16;
    float2 drift = float2(sin(q.y * 1.9 + T * 3.1 + 1.7 * sin(q.x * 1.3)), sin(q.x * 2.3 + 1.3 * sin(q.y * 1.7 + T * 2.3)) + 0.5) * G * one;
    float core = 0.0, coreAll = 0.0, beside = 0.0;
    float3 behind = 0.0, mine = 0.0;
    for (int n = 0; n < 22; ++n)
    {
        float r = sqrt((n + 0.5) / 22.0), a = n * 2.39996 + turn, g = exp(-1.6 * r * r);
        float2 p = uv + drift + float2(cos(a), sin(a)) * r * W * one;
        bool its = abs(SceneTextureLookup(p, 25, false).r - 99.0) < 0.5;
        bool counts = its && (own || SceneTextureLookup(p, 13, false).r < D.r + 3.0);
        sum += counts ? g : 0.0;
        all += g;
        core += counts && r < 0.45 ? 1.0 : 0.0;     // (thin things, a blade: more of it near than further round)
        coreAll += r < 0.45 ? 1.0 : 0.0;
        if (own)
        {
            float3 there = SceneTextureLookup(p, 14, false).rgb * View.OneOverPreExposure.x * g;
            behind += its ? 0.0 : there;
            mine += counts ? there : 0.0;     // (its folds and plates run into each other: seen sharply, it is a model again)
        }
        beside += its ? 0.0 : g;
    }
    if (own)
    {
        below = beside > 0.0 ? behind / beside : 0.0;
        float lit = dot(below, float3(0.3, 0.59, 0.11)) * X;
        below += float3(0.86, 0.93, 1.0) * M * (1.0 - smoothstep(0.0, 0.05, lit)) / max(X, 1.0e-6);
    }
    float thin = saturate(4.0 * (core / coreAll - sum / all));
    float black = max(smoothstep(0.1, 0.82, sum / all), 0.85 * thin * smoothstep(0.1, 0.45, core / coreAll));
    black = own ? max(black, 0.5) : black;     // (about what it is where it ends: a sheath stays dark too)
    back = below * (1.0 - black) + (own && sum > 0.0 ? lerp(mine / sum, C.rgb, 0.4) * smoothstep(0.55, 1.0, sum / all) : 0.0);
}
else
{
for (int i = 0; i < 36; ++i)
{
    float r = sqrt((i + 0.5) / 36.0), a = i * 2.39996 + turn, g = exp(-2.2 * r * r);
    float2 o = float2(cos(a), sin(a)) * r * wide * one;
    float z = SceneTextureLookup(uv + o, 13, false).r;
    sum += z < D.r + 3.0 && abs(SceneTextureLookup(uv + o, 25, false).r - 99.0) < 0.5 ? g : 0.0;     // (what stands before the shadow is not darkened by it)
    all += g;
}
back = below * (1.0 - smoothstep(0.0, M > 0.0 ? 0.52 : 0.4, sum / all));
}
float here = SceneTextureLookup(uv, 13, false).r;
if (F <= 0.0 || here > D.r + 3.0 || abs(S.r - 99.0) > 0.5)
{
    return back;
}
// Its shape, without a line of what it wears: which way it turns, taken over a wide piece of it (how the depth goes, and
// where its outline is near), and the pale light behind it reaching round
float2 turns = 0.0;
float wide2 = clamp(9.5 * View.ViewToClip[1][1] * 360.0 / here, 4.0, 60.0);   // (9.5 cm of it)
for (int k = 0; k < 56; ++k)
{
    float r = sqrt((k + 0.5) / 56.0), a = k * 2.39996 + turn;
    float2 o = float2(cos(a), sin(a)) * r;
    float z = SceneTextureLookup(uv + o * wide2 * one, 13, false).r;
    bool off = z > here + 60.0;
    turns += o * (off ? 0.45 : clamp((z - here) / 12.0, -1.6, 1.6));
}
turns /= 56.0 * 0.25;
float3 way = normalize(float3(turns, 0.8));
float light = pow(saturate(dot(way, normalize(float3(-0.8, -0.55, 0.12)))), 1.7) + 0.22 * pow(saturate(dot(way, normalize(float3(0.9, -0.4, -0.1)))), 2.0);
return back + float3(0.93, 0.93, 1.0) * (F * light * smoothstep(G > 0.0 ? 0.7 : 0.45, 1.0, sum / all) / max(X, 1.0e-6));     // (its edge stays dark: no line round it)
'''
body = add(M, unreal.MaterialExpressionVectorParameter, -1100, 1400, parameter_name='Body')     # its middle, in the world
from_eye = add(M, unreal.MaterialExpressionSubtract, -900, 1400)
L.connect_material_expressions(body, '', from_eye, 'A')
L.connect_material_expressions(add(M, unreal.MaterialExpressionCameraPositionWS, -1100, 1550), '', from_eye, 'B')
seen = add(M, unreal.MaterialExpressionTruncateLWC, -750, 1400)
L.connect_material_expressions(from_eye, '', seen, '')
L.connect_material_property(custom(M, -400, 100, CODE, [('K', seen), ('C', picture), ('O', own), ('S', mark), ('D', depth), ('T', time), ('W', wide), ('F', form), ('M', mist), ('X', shown), ('G', stray), ('R', film), ('N', keen)], FLOAT.CMOT_FLOAT3), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
save(M, 'M_ShadowSoft')

M = fresh('M_FilmHaze')
M.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
M.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
M.set_editor_property('translucency_pass', unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)     # (M_ShadowSoft has to see it)
M.set_editor_property('two_sided', True)
at = add(M, unreal.MaterialExpressionTextureCoordinate, -900, 0)
time = add(M, unreal.MaterialExpressionTime, -900, 150)
glow = add(M, unreal.MaterialExpressionScalarParameter, -900, 250, parameter_name='Glow', default_value=0.3)
colour = add(M, unreal.MaterialExpressionVectorParameter, -900, 350, parameter_name='Colour', default_value=unreal.LinearColor(1.0, 0.93, 0.82, 1.0))
CODE = '''
float2 p = (UV - 0.5) * 2.0;
float r = length(p * float2(1.0, 1.0));
float soft = pow(saturate(1.0 - r), 1.6);
float2 q = p * 3.1 + float2(T * 0.035, -T * 0.02);
float mist = 0.0, size = 1.0;
for (int i = 0; i < 4; ++i)     // (waves over waves, each turned a little: no grain, no edges)
{
    q = float2(q.x * 0.8 - q.y * 0.6, q.x * 0.6 + q.y * 0.8);
    mist += size * sin(q.x + 1.3 * sin(q.y * 1.1 + T * 0.11)) * sin(q.y + 1.1 * sin(q.x * 0.9 - T * 0.07));
    q *= 1.9;
    size *= 0.55;
}
return C.rgb * G * soft * (0.8 + 0.28 * mist);
'''
L.connect_material_property(custom(M, -400, 100, CODE, [('UV', at), ('T', time), ('G', glow), ('C', colour)], FLOAT.CMOT_FLOAT3), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
save(M, 'M_FilmHaze')

M = fresh('M_FilmBeam')     # (on a cone, its point up: the light of one lamp in the dust)
M.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
M.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
M.set_editor_property('translucency_pass', unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)     # (M_ShadowSoft has to see it)
normal = add(M, unreal.MaterialExpressionPixelNormalWS, -900, 0)
view = add(M, unreal.MaterialExpressionCameraVectorWS, -900, 100)
high = add(M, unreal.MaterialExpressionSubtract, -750, 250)
L.connect_material_expressions(add(M, unreal.MaterialExpressionWorldPosition, -1000, 200), '', high, 'A')
L.connect_material_expressions(add(M, unreal.MaterialExpressionObjectPositionWS, -1000, 300), '', high, 'B')
up = add(M, unreal.MaterialExpressionTruncateLWC, -600, 250)
L.connect_material_expressions(high, '', up, '')
glow = add(M, unreal.MaterialExpressionScalarParameter, -900, 450, parameter_name='Glow', default_value=0.03)
time = add(M, unreal.MaterialExpressionTime, -900, 550)
CODE = '''
float f = saturate(dot(normalize(N), normalize(V)));
float dust = 0.85 + 0.15 * sin(P.x * 0.021 + T * 0.23 + 1.4 * sin(P.z * 0.017 - T * 0.31)) * sin(P.y * 0.019 - T * 0.17);
return float3(1.0, 0.9, 0.76) * (G * pow(f, 2.6) * lerp(0.25, 1.0, saturate(P.z / 420.0 + 0.5)) * dust);
'''
L.connect_material_property(custom(M, -400, 100, CODE, [('N', normal), ('V', view), ('P', up), ('G', glow), ('T', time)], FLOAT.CMOT_FLOAT3), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
save(M, 'M_FilmBeam')

M = fresh('M_ShadowBody')     # (a shadow in the fight: black, no light falls on it; of the plates and folds only a breath)
M.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
M.set_editor_property('two_sided', True)
for use in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_CLOTHING, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS):
    L.set_material_usage(M, use)
relief = add(M, unreal.MaterialExpressionTextureSampleParameter2D, -900, 0, parameter_name='Relief', texture=unreal.load_asset('/Engine/EngineMaterials/DefaultNormal'),
             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
turned = add(M, unreal.MaterialExpressionTransform, -650, 0, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT,
             transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_VIEW)
L.connect_material_expressions(relief, 'RGB', turned, '')
smooth = add(M, unreal.MaterialExpressionTransform, -650, 200, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
             transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_VIEW)
L.connect_material_expressions(add(M, unreal.MaterialExpressionVertexNormalWS, -900, 200), '', smooth, '')
lines = add(M, unreal.MaterialExpressionScalarParameter, -650, 400, parameter_name='Lines', default_value=0.03)
CODE = '''
// (seen from the camera: x right, y up, z away) a weak light from above and behind on either side, on the plates and folds
float3 n = normalize(N), s = normalize(S);
float a = pow(saturate(dot(n, normalize(float3(-0.55, 0.8, -0.15)))), 2.2) + 0.5 * pow(saturate(dot(n, normalize(float3(0.8, 0.45, 0.0)))), 2.5);
float b = pow(saturate(dot(s, normalize(float3(-0.55, 0.8, -0.15)))), 2.2) + 0.5 * pow(saturate(dot(s, normalize(float3(0.8, 0.45, 0.0)))), 2.5);
return float3(0.93, 0.95, 1.0) * F * (0.4 * a + 1.3 * max(0.0, a - b)) / max(X, 1.0e-6);
'''
L.connect_material_property(custom(M, -400, 0, CODE, [('N', turned), ('S', smooth), ('F', lines), ('X', add(M, unreal.MaterialExpressionEyeAdaptation, -650, 500))], FLOAT.CMOT_FLOAT3), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
save(M, 'M_ShadowBody')
