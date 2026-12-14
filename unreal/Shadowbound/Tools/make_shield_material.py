# Creates /Game/SD/Materials/M_Shield: the see-through guard shown in front of a blocking fighter
# (unlit, translucent, brightest at its rim). Parameters: Color (vector), Strength (scalar, 0..1).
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
m.set_editor_property('two_sided', True)

color = lib.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -600, -100)
color.set_editor_property('parameter_name', 'Color')
color.set_editor_property('default_value', unreal.LinearColor(0.25, 0.65, 1.0, 1.0))
strength = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -600, 150)
strength.set_editor_property('parameter_name', 'Strength')
strength.set_editor_property('default_value', 0.5)
fres = lib.create_material_expression(m, unreal.MaterialExpressionFresnel, -600, 300)
fres.set_editor_property('exponent', 2.5)
fres.set_editor_property('base_reflect_fraction', 0.15)

glow = lib.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, -100)
lib.connect_material_expressions(color, '', glow, 'A')
boost = lib.create_material_expression(m, unreal.MaterialExpressionConstant, -450, 0)
boost.set_editor_property('r', 3.0)
lib.connect_material_expressions(boost, '', glow, 'B')
lib.connect_material_property(glow, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)

opacity = lib.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 200)
lib.connect_material_expressions(fres, '', opacity, 'A')
lib.connect_material_expressions(strength, '', opacity, 'B')
lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)

lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log('[SD] shield material saved')
