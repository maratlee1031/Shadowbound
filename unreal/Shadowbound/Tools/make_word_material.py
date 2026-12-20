# Creates /Game/SD/Materials/M_WordBoard: the announcer's words standing in the world (USDWordBoard), the same
# brightness on every stage: the scene's exposure, which differs from map to map, is taken out of them.
# Parameters: SlateUI (the widget's picture, set by UWidgetComponent), Light (how bright).
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_word_material.py -unattended -nullrhi
import unreal

PATH = '/Game/SD/Materials'
NAME = 'M_WordBoard'
lib = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}'):
    unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{NAME}')
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided', True)
picture = lib.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
picture.set_editor_property('parameter_name', 'SlateUI')
picture.set_editor_property('texture', unreal.load_asset('/Engine/EngineResources/DefaultTexture'))
light = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -700, 300)
light.set_editor_property('parameter_name', 'Light')
light.set_editor_property('default_value', 1.0)
exposure = lib.create_material_expression(m, unreal.MaterialExpressionEyeAdaptation, -700, 400)
level = lib.create_material_expression(m, unreal.MaterialExpressionDivide, -450, 300)
lib.connect_material_expressions(light, '', level, 'A')
lib.connect_material_expressions(exposure, '', level, 'B')
lit = lib.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 0)
lib.connect_material_expressions(picture, 'RGB', lit, 'A')
lib.connect_material_expressions(level, '', lit, 'B')
lib.connect_material_property(lit, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.connect_material_property(picture, 'A', unreal.MaterialProperty.MP_OPACITY)
lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log('[SD] word board material saved')
