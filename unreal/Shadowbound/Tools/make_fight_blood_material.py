# Creates /Game/SD/Materials/M_Blood, the liquid of ASDBlood: deep red, darker where it is thick and seen straight on,
# red where it is thin or seen along its surface, wet. Parameter Dark: times its colour (the cut of ASDCutHead is darker).
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_fight_blood_material.py -unattended
import unreal

PATH, NAME = '/Game/SD/Materials', 'M_Blood'
lib = unreal.MaterialEditingLibrary
CODE = '''
float facing = saturate(dot(normalize(N), normalize(V)));
return lerp(float3(0.30, 0.005, 0.006), float3(0.13, 0.0018, 0.0025), smoothstep(0.1, 0.85, facing)) * Dark;
'''
if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}'):
    unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{NAME}')
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
c = lib.create_material_expression(m, unreal.MaterialExpressionCustom, -500, 0)
c.set_editor_property('code', CODE)
c.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
pins = []
for n in ('N', 'V', 'Dark'):
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', n)
    pins.append(pin)
c.set_editor_property('inputs', pins)
for k, (n, cls) in enumerate((('N', unreal.MaterialExpressionVertexNormalWS), ('V', unreal.MaterialExpressionCameraVectorWS))):
    assert lib.connect_material_expressions(lib.create_material_expression(m, cls, -800, k * 150), '', c, n)
dark = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -800, 320)
dark.set_editor_property('parameter_name', 'Dark')
dark.set_editor_property('default_value', 1.0)
assert lib.connect_material_expressions(dark, '', c, 'Dark')
P = unreal.MaterialProperty
assert lib.connect_material_property(c, '', P.MP_BASE_COLOR) or lib.connect_material_property(c, 'return', P.MP_BASE_COLOR)
for value, to in ((0.16, P.MP_ROUGHNESS), (0.0, P.MP_METALLIC), (0.6, P.MP_SPECULAR)):
    e = lib.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 300)
    e.set_editor_property('r', value)
    lib.connect_material_property(e, '', to)
lib.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log_warning(f'[SD] {NAME} saved')
