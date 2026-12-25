"""Makes M_Stain, laid over a body (its overlay): the parts of it that have turned black (FSDStain): along up to four
stretches between two bones each, measured on the model as it was made, its edge ragged like ink that climbs up the skin. Run it with the editor's
-run=pythonscript."""
import unreal

PATH = '/Game/SD/Materials'
NAME = 'M_Stain'
L = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(PATH + '/' + NAME):
    M = unreal.load_asset(PATH + '/' + NAME)
    L.delete_all_material_expressions(M)
else:
    M = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
M.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
M.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
M.set_editor_property('translucency_pass', unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)
for use in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_CLOTHING, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS):
    L.set_material_usage(M, use)


def add(cls, x, y, **props):
    e = L.create_material_expression(M, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


wires = []
skin = add(unreal.MaterialExpressionVertexInterpolator, -950, 400)   # (known to the vertices only)
if not L.connect_material_expressions(add(unreal.MaterialExpressionPreSkinnedPosition, -1200, 400), '', skin, ''):
    unreal.log_error('[SD] not connected: skin')
wires.append(('Skin', skin, ''))
for i in range(4):
    for end in 'PQ':
        p = add(unreal.MaterialExpressionVectorParameter, -1200, 500 + 160 * (2 * i + (end == 'Q')), parameter_name=f'{end}{i}',
                default_value=unreal.LinearColor(0, 0, 0, 0))
        r = add(unreal.MaterialExpressionAppendVector, -900, 500 + 160 * (2 * i + (end == 'Q')))
        L.connect_material_expressions(p, 'RGB', r, 'A')
        L.connect_material_expressions(p, 'A', r, 'B')
        wires.append((f'{end}{i}', r, ''))
wires.append(('All', add(unreal.MaterialExpressionScalarParameter, -1200, 1900, parameter_name='All', default_value=0.0), ''))
code = '''
float Ink = 0;
float3 S = Skin * 0.32;
float N = sin(S.x * 1.7 + 2.1 * sin(S.y * 1.3)) * sin(S.y * 1.9 + 1.7 * sin(S.z * 1.1)) + 0.5 * sin(S.z * 3.7 + 1.3 * sin(S.x * 2.9)) * sin(S.y * 3.1);
float4 P[4] = {P0, P1, P2, P3};
float4 Q[4] = {Q0, Q1, Q2, Q3};
for (int i = 0; i < 4; ++i)
{
    if (P[i].w <= 0) continue;               // (w: how thick it is there; 0: nothing)
    float3 D = Q[i].xyz - P[i].xyz;
    float T = dot(Skin - P[i].xyz, D) / max(dot(D, D), 1.0);
    float Off = distance(Skin, P[i].xyz + D * saturate(T));
    float Edge = lerp(P[i].w, Q[i].w, saturate(T)) + N * 2.2;
    Ink = max(Ink, 1 - smoothstep(Edge - 2.5, Edge, Off));
}
return max(Ink * 0.965, All);
'''
c = add(unreal.MaterialExpressionCustom, -500, 300, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
inputs = []
for n, _, _ in wires:
    i = unreal.CustomInput()
    i.set_editor_property('input_name', n)
    inputs.append(i)
c.set_editor_property('inputs', inputs)
for n, src, pin in wires:
    if not L.connect_material_expressions(src, pin, c, n):
        unreal.log_error('[SD] not connected: ' + n)
L.connect_material_property(add(unreal.MaterialExpressionConstant3Vector, -300, 0, constant=unreal.LinearColor(0.0006, 0.0005, 0.0006, 1)), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.connect_material_property(c, '', unreal.MaterialProperty.MP_OPACITY)
L.recompile_material(M)
unreal.EditorAssetLibrary.save_loaded_asset(M)
unreal.log('[SD] made ' + PATH + '/' + NAME)
