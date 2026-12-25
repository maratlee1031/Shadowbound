# Creates /Game/SD/Materials/M_Shield: the see-through guard shown in front of a blocking fighter
# (unlit, translucent: a bright rim, and the middle all but clear). Parameters: Color (vector), Strength (scalar, 0..1).
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_shield_material.py -unattended -nullrhi
import unreal

PATH = '/Game/SD/Materials'
NAME = 'M_Shield'
lib = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}'):
    unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{NAME}')
tools = unreal.AssetToolsHelpers.get_asset_tools()
m = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)

color = lib.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -600, -100)
color.set_editor_property('parameter_name', 'Color')
color.set_editor_property('default_value', unreal.LinearColor(0.25, 0.65, 1.0, 1.0))
strength = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -600, 150)
strength.set_editor_property('parameter_name', 'Strength')
strength.set_editor_property('default_value', 0.5)
lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)

# the engine's sphere (50 cm) pressed flat along X: how far from the middle, 0 .. 1
world = lib.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1100, 350)
local = lib.create_material_expression(m, unreal.MaterialExpressionTransformPosition, -900, 350)
local.set_editor_property('transform_source_type', unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
local.set_editor_property('transform_type', unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
lib.connect_material_expressions(world, '', local, '')
rim = lib.create_material_expression(m, unreal.MaterialExpressionCustom, -600, 350)
rim.set_editor_property('code', 'float r = length(P.yz) / 50.0; return 0.14 + 0.86 * pow(saturate(r), 7.0);')
rim.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
pin = unreal.CustomInput()
pin.set_editor_property('input_name', 'P')
rim.set_editor_property('inputs', [pin])
lib.connect_material_expressions(local, '', rim, 'P')

opacity = lib.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 200)
lib.connect_material_expressions(rim, '', opacity, 'A')
lib.connect_material_expressions(strength, '', opacity, 'B')
lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)

lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log('[SD] shield material saved')
