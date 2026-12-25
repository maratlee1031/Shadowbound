"""Makes the boost's look (USDBoostAura), drawn on copies of a body pushed out of it and wavering:
/Game/SD/Materials/M_BoostAura, the rim drawn as light.
Run it with the editor's -run=pythonscript."""
import unreal

PATH, NAME = '/Game/SD/Materials', 'M_BoostAura'
L = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(PATH + '/' + NAME):
    M = unreal.load_asset(PATH + '/' + NAME)
    L.delete_all_material_expressions(M)
else:
    M = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
M.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
M.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
L.set_material_usage(M, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
L.set_material_usage(M, unreal.MaterialUsage.MATUSAGE_CLOTHING)


def add(cls, x, y, **props):
    e = L.create_material_expression(M, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def custom(x, y, code, names, out):
    e = add(unreal.MaterialExpressionCustom, x, y, code=code, output_type=out)
    inputs = []
    for n in names:
        i = unreal.CustomInput()
        i.set_editor_property('input_name', n)
        inputs.append(i)
    e.set_editor_property('inputs', inputs)
    return e


push = add(unreal.MaterialExpressionScalarParameter, -900, 300, parameter_name='Push', default_value=2.0)
strength = add(unreal.MaterialExpressionScalarParameter, -900, 0, parameter_name='Strength', default_value=1.0)
colour = add(unreal.MaterialExpressionVectorParameter, -900, -200, parameter_name='Color', default_value=unreal.LinearColor(0.3, 0.7, 1.0, 1.0))
time = add(unreal.MaterialExpressionTime, -900, 500)
where = add(unreal.MaterialExpressionWorldPosition, -900, 600)
normal = add(unreal.MaterialExpressionVertexNormalWS, -900, 400)
pixel = add(unreal.MaterialExpressionPixelNormalWS, -900, 100)
eye = add(unreal.MaterialExpressionCameraVectorWS, -900, 200)

# only what is seen edge on: thin lines round the body; nothing over the body itself (its own pixels, marked with
# Stencil in the custom depth's stencil, are left out), so it keeps its own colours
# (the scene's exposure is taken out: as bright on one stage as on another)
exposure = add(unreal.MaterialExpressionEyeAdaptation, -900, -600)
own = add(unreal.MaterialExpressionScalarParameter, -900, -300, parameter_name='Stencil', default_value=10.0)
mark = add(unreal.MaterialExpressionSceneTexture, -900, -450, scene_texture_id=unreal.SceneTextureId.PPI_CUSTOM_STENCIL)
rim = custom(-500, 0, 'float e = 1.0 - abs(dot(normalize(N), normalize(V)));\n'
             'float line1 = smoothstep(0.62, 0.9, e);\n'
             'float live = 0.75 + 0.25 * sin(P.z * 0.11 - T * 7.0 + P.x * 0.05);\n'
             'float outside = step(0.5, abs(M.r - O));\n'
             'return C * (line1 * live * S * outside * 0.9 / max(X, 0.001));', ['N', 'V', 'P', 'T', 'C', 'S', 'M', 'O', 'X'], unreal.CustomMaterialOutputType.CMOT_FLOAT3)
for src, name in ((pixel, 'N'), (eye, 'V'), (where, 'P'), (time, 'T'), (colour, 'C'), (strength, 'S'), (own, 'O'), (exposure, 'X')):
    L.connect_material_expressions(src, '', rim, name)
L.connect_material_expressions(mark, 'Color', rim, 'M')
L.connect_material_property(rim, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)

# out along the body's surface, more here and less there, the further out the more it wavers and rises
wave = custom(-500, 400, 'float a = sin(P.z * 0.13 - T * 5.0) + sin(P.x * 0.17 + P.z * 0.07 - T * 3.3);\n'
              'return N * (D * (1.0 + 0.28 * a)) + float3(0.0, 0.0, D * 0.45 * (1.0 + 0.3 * a));', ['N', 'P', 'T', 'D'], unreal.CustomMaterialOutputType.CMOT_FLOAT3)
for src, name in ((normal, 'N'), (where, 'P'), (time, 'T'), (push, 'D')):
    L.connect_material_expressions(src, '', wave, name)
L.connect_material_property(wave, '', unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
L.recompile_material(M)
unreal.EditorAssetLibrary.save_loaded_asset(M)
unreal.log('made ' + PATH + '/' + NAME)
