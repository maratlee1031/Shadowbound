"""Makes M_DarkSelf, the look of a shadow in the films and the fights: the fighter as they are, every line of what they
wear, with the colour gone and nearly all the light; only the face is black and nothing else. It is laid over the picture
where the custom stencil says a shadow stands (ASDFighterActor::kShadowMark), before the lens blurs it, so nothing of the
fighter's own materials is changed. Head: the middle of the head (xyz, cm) and how far it reaches (w).
Run it with the editor's -run=pythonscript."""
import unreal

PATH, NAME = '/Game/SD/Materials', 'M_DarkSelf'
L = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(PATH + '/' + NAME):
    M = unreal.load_asset(PATH + '/' + NAME)
    L.delete_all_material_expressions(M)
else:
    M = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
M.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
M.set_editor_property('blendable_location', unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)


def add(cls, x, y, **props):
    e = L.create_material_expression(M, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


ID = unreal.SceneTextureId
number = unreal.MaterialExpressionScalarParameter
WIRES = [
    ('C', add(unreal.MaterialExpressionSceneTexture, -900, 0, scene_texture_id=ID.PPI_POST_PROCESS_INPUT0), 'Color'),
    ('Own', add(unreal.MaterialExpressionSceneTexture, -900, 150, scene_texture_id=ID.PPI_CUSTOM_DEPTH), 'Color'),
    ('Mark', add(unreal.MaterialExpressionSceneTexture, -900, 300, scene_texture_id=ID.PPI_CUSTOM_STENCIL), 'Color'),
    ('Deep', add(unreal.MaterialExpressionSceneTexture, -900, 450, scene_texture_id=ID.PPI_SCENE_DEPTH), 'Color'),
    ('Where', add(unreal.MaterialExpressionTruncateLWC, -700, 600), ''),
    ('Head', add(unreal.MaterialExpressionVectorParameter, -900, 750, parameter_name='Head', default_value=unreal.LinearColor(0, 0, 0, 0)), 'RGBA'),
    ('Light', add(number, -900, 900, parameter_name='Light', default_value=0.16), ''),     # how much of its light is left
    ('Most', add(number, -900, 1000, parameter_name='Most', default_value=0.03), ''),      # no part of it is lighter than this on the screen
    ('Exposed', add(unreal.MaterialExpressionEyeAdaptation, -900, 1100), ''),
    ('Facing', add(unreal.MaterialExpressionSceneTexture, -900, 1200, scene_texture_id=ID.PPI_WORLD_NORMAL), 'Color'),
    ('Rough', add(unreal.MaterialExpressionSceneTexture, -900, 1350, scene_texture_id=ID.PPI_ROUGHNESS), 'Color'),
    ('Eye', add(unreal.MaterialExpressionCameraVectorWS, -900, 1500), ''),     # from the place seen to the camera
    ('Tint', add(number, -900, 1700, parameter_name='Tint', default_value=1.0), ''),     # how much the whole picture is darkened after this
    ('Soft', add(number, -900, 1800, parameter_name='Soft', default_value=1.9), ''),     # so many times the head's reach away the body is as light as it gets
    ('Line', add(number, -900, 1900, parameter_name='Line', default_value=0.03), ''),     # how light its outline is where it looks up, round the black face too
    ('Hue', add(number, -900, 2100, parameter_name='Hue', default_value=0.35), ''),     # how much of the place's own colour is left in what light it has
    ('Veil', add(number, -900, 2200, parameter_name='Veil', default_value=0.0), ''),     # the air of the place before it: how light its black is
    ('Wrap', add(number, -900, 2300, parameter_name='Wrap', default_value=0.35), ''),     # how much of the light behind it comes round its edge, as in any lens
    ('Drawn', add(number, -900, 2000, parameter_name='Drawn', default_value=0.0), ''),     # above 0: no light on it at all, only its lines, this light
    ('Relief', add(number, -900, 1600, parameter_name='Relief', default_value=0.22), ''),     # the light of its own that shows its lines where no lamp does
]
world = add(unreal.MaterialExpressionWorldPosition, -900, 600)
L.connect_material_expressions(world, '', WIRES[4][1], '')
CODE = '''
if (abs(Mark.r - 99.0) > 0.5 || Own.r > Deep.r + 4.0) return C.rgb;     // (not it, or somebody stands before it)
float seen = max(dot(C.rgb, float3(0.3, 0.55, 0.15)) * Exposed * Tint, 0.0);     // as light as it would be on the screen
float left = Light * seen;
left = left / (1.0 + left / max(Most, 0.001));     // the brightest plates come down the most: no part of it shines
// what the lamps of the place do to it is what is seen of it; and where there are none, a very weak light from the sky, so that
// what it wears is seen from every side
float3 n = normalize(Facing.rgb + 1e-4);
float3 up = normalize(Eye * 0.45 + float3(0.0, 0.0, 1.0));
float sky = saturate(0.5 + 0.5 * n.z);
float shine = pow(saturate(dot(n, up)), lerp(34.0, 9.0, saturate(Rough.r)));
float edge = pow(1.0 - saturate(dot(n, Eye)), 3.0);
float3 to = Where - Head.xyz;
// (no edge at the neck: the black of the face goes over into the body little by little, down to the chest)
float off = Head.w > 0.0 ? length(to * float3(1.0, 1.0, 0.72)) / Head.w : 9.0;
float face = 1.0 - smoothstep(1.3, Soft, off);
// a very faint line where it ends, round the head too: before black it would have none
float2 at = GetDefaultSceneTextureUV(Parameters, 25), px = View.BufferSizeAndInvSize.zw * max(1.0, View.ViewSizeAndInvSize.y / 1080.0) * 1.6;
// (drawn lines: finer and weaker the smaller it is in the picture, or it turns into a bright drawing of wires)
float near = saturate((0.5 * 1080.0 * View.ViewToClip[1][1] / max(Own.r, 1.0) - 3.0) / 6.0);
float drawn = Drawn * lerp(0.68, 1.0, near);
float outside = 0.0;
for (int i = 0; i < 8; ++i)
{
    float2 way = float2(cos(i * 0.7854), sin(i * 0.7854));
    outside += abs(SceneTextureLookup(ClampSceneTextureUV(at + way * px, 25), 25, false).r - 99.0) > 0.5 ? 0.25 : 0.0;
}
// where what it wears bends
float bend = 0.0;
for (int k = 0; k < 4; ++k)
{
    float2 way = float2(cos(k * 0.7854), sin(k * 0.7854)) * px * lerp(0.7, 1.15, near);
    float2 a = ClampSceneTextureUV(at + way, 8), b = ClampSceneTextureUV(at - way, 8);
    bool mine = abs(SceneTextureLookup(a, 25, false).r - 99.0) < 0.5 && abs(SceneTextureLookup(b, 25, false).r - 99.0) < 0.5;
    float3 na = normalize(SceneTextureLookup(a, 8, false).rgb + 1e-4), nb = normalize(SceneTextureLookup(b, 8, false).rgb + 1e-4);
    bend = max(bend, mine ? 1.0 - dot(na, nb) : 0.0);
}
// (only its ridges and folds catch it: a wide piece of cloth or a hood that looks up stays black)
left += Relief * (0.7 * shine * lerp(0.13, 1.0, smoothstep(0.01, 0.2, bend)) + 0.5 * edge * sky);
if (Drawn > 0.0)
{
    // the same thin line everywhere, whatever lamp there is
    left = drawn * smoothstep(lerp(0.24, 0.16, near), lerp(0.85, 0.7, near), bend);
}
// (its outline catches light as any round thing does: where it looks up the most, thinning out inwards; no line drawn round it)
left = left * (1.0 - face) + (Drawn > 0.0 ? drawn * saturate(outside) : Line * edge * sky * sky);
// what is bright behind it comes round its edge a little: without this it looks cut out and laid over the picture
float3 round = 0.0;
float2 px14 = View.BufferSizeAndInvSize.zw * max(1.0, View.ViewSizeAndInvSize.y / 1080.0) * 4.0;
float2 at14 = GetDefaultSceneTextureUV(Parameters, 14);
for (int r = 1; r < 4; ++r)
{
    for (int w = 0; w < 8; ++w)
    {
        float2 way = float2(cos(w * 0.7854 + r), sin(w * 0.7854 + r)) * px14 * r;
        if (abs(SceneTextureLookup(ClampSceneTextureUV(at + way, 25), 25, false).r - 99.0) > 0.5)
        {
            float3 light = max(SceneTextureLookup(ClampSceneTextureUV(at14 + way, 14), 14, false).rgb, 0.0);
            round += light / (1.0 + dot(light, 0.333) * Exposed) * (4.0 - r) / 48.0;
        }
    }
}
round *= Wrap;
left += Veil;
float3 hue = C.rgb / max(dot(C.rgb, float3(0.3, 0.55, 0.15)), 1e-6);
return left * lerp(float3(0.93, 0.97, 1.08), min(hue, 2.0), Hue * step(Drawn, 0.0) * (1.0 - face)) / max(Exposed * Tint, 1e-6) + round;
'''
look = add(unreal.MaterialExpressionCustom, -300, 0, code=CODE, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
inputs = []
for name, _, _ in WIRES:
    i = unreal.CustomInput()
    i.set_editor_property('input_name', name)
    inputs.append(i)
look.set_editor_property('inputs', inputs)
for name, source, pin in WIRES:
    if not L.connect_material_expressions(source, pin, look, name) and not L.connect_material_expressions(source, '', look, name):
        unreal.log_error('[SD] not connected: ' + name)
L.connect_material_property(look, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(M)
unreal.EditorAssetLibrary.save_loaded_asset(M)
unreal.log('[SD] made ' + PATH + '/' + NAME)
