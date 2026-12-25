"""Makes /Game/SD/Materials/M_Shadow: the body of a shadow in the story mode, black all over, only its edge caught by a cold
light (ASDFighterActor::TurnIntoShadow). Run it with the editor's -run=pythonscript."""
import unreal

PATH, NAME = '/Game/SD/Materials', 'M_Shadow'
L = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(PATH + '/' + NAME):
    M = unreal.load_asset(PATH + '/' + NAME)
    L.delete_all_material_expressions(M)
else:
    M = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
M.set_editor_property('two_sided', True)
for use in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_CLOTHING, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS):
    L.set_material_usage(M, use)


def add(cls, x, y, **props):
    e = L.create_material_expression(M, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


body = add(unreal.MaterialExpressionConstant3Vector, -500, -200, constant=unreal.LinearColor(0.004, 0.004, 0.005, 1.0))
rough = add(unreal.MaterialExpressionConstant, -500, 0, r=0.42)
colour = add(unreal.MaterialExpressionVectorParameter, -900, 200, parameter_name='Edge', default_value=unreal.LinearColor(0.36, 0.4, 0.48, 1.0))
edge = add(unreal.MaterialExpressionFresnel, -900, 400, exponent=3.2, base_reflect_fraction=0.0)
# (the scene's exposure is taken out: as bright on one stage as on another)
exposure = add(unreal.MaterialExpressionEyeAdaptationInverse, -900, 600)
lit = add(unreal.MaterialExpressionMultiply, -600, 300)
out = add(unreal.MaterialExpressionMultiply, -400, 400)
L.connect_material_expressions(colour, '', lit, 'A')
L.connect_material_expressions(edge, '', lit, 'B')
L.connect_material_expressions(lit, '', out, 'A')
L.connect_material_expressions(exposure, '', out, 'B')
L.connect_material_property(body, '', unreal.MaterialProperty.MP_BASE_COLOR)
L.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
L.connect_material_property(out, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(M)
unreal.EditorAssetLibrary.save_loaded_asset(M)
unreal.log('made ' + PATH + '/' + NAME)
