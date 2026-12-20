# Creates /Game/SD/Materials/M_Afterimage, the see-through body of ASDAfterimage: dark smoke in the body's shape, a
# little of Color at its outline. Parameters: Color, Strength (0: not there .. 1).
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_afterimage_material.py -unattended
import unreal

PATH, NAME = '/Game/SD/Materials', 'M_Afterimage'
lib = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}'):
    unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{NAME}')
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)


def node(cls, x, y, **props):
    e = lib.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def times(a, pin_a, b, pin_b, x, y):
    e = node(unreal.MaterialExpressionMultiply, x, y)
    assert lib.connect_material_expressions(a, pin_a, e, 'A') and lib.connect_material_expressions(b, pin_b, e, 'B')
    return e


colour = node(unreal.MaterialExpressionVectorParameter, -700, 0, parameter_name='Color', default_value=unreal.LinearColor(0.4, 0.5, 0.6, 1.0))
strength = node(unreal.MaterialExpressionScalarParameter, -700, 400, parameter_name='Strength', default_value=1.0)
edge = node(unreal.MaterialExpressionFresnel, -700, 200, exponent=2.5, base_reflect_fraction=0.02)
light = times(colour, 'RGB', edge, '', -450, 0)
flat = node(unreal.MaterialExpressionEyeAdaptationInverse, -200, 0)
assert any(lib.connect_material_expressions(light, '', flat, pin) for pin in ('LightValue', 'LightValueInput', ''))
lib.connect_material_property(flat, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
half = node(unreal.MaterialExpressionConstant, -700, 500, r=0.55)
lib.connect_material_property(times(strength, '', half, '', -450, 400), '', unreal.MaterialProperty.MP_OPACITY)
for usage in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_CLOTHING):   # (a coat too)
    lib.set_material_usage(m, usage)
lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log(f'[SD] {NAME} saved')
