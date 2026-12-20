# Creates /Game/SD/Materials/M_Shockwave: ripples of bent air for a blow landing, no colour at all. It only
# pushes what is behind it out and in (refraction, as a 2D screen offset): an uneven ring and two weaker ones after it.
# Parameters: Radius (0..1 of the quad's half width: where the ring is), Width (its thickness, same unit),
# Strength (how far it pushes), Seed (how it is uneven). ASDShockwave grows Radius and fades Strength over the effect's life.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_shockwave_material.py -unattended
import unreal

PATH = '/Game/SD/Materials'
NAME = 'M_Shockwave'
lib = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}'):
    unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{NAME}')
tools = unreal.AssetToolsHelpers.get_asset_tools()
m = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided', True)
mode = getattr(unreal.RefractionMode, 'RM_2D_OFFSET', None) or getattr(unreal.RefractionMode, 'RM_2DOFFSET')
m.set_editor_property('refraction_method', mode)


def node(cls, x, y, **props):
    e = lib.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def link(a, b, pin):
    lib.connect_material_expressions(a, '', b, pin)


def param(name, value, x, y):
    return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


uv = node(unreal.MaterialExpressionTextureCoordinate, -900, 0)
RIPPLES = r"""
float2 d = UV - 0.5;
float len = length(d);
float r = len * 2.0;
float2 dir = d / (len + 0.0001);
// uneven round the ring, so it looks like air and not like glass
float a = atan2(d.y, d.x);
float bend = 0.5 * sin(a * 5.0 + Seed) + 0.3 * sin(a * 9.0 - Seed * 1.7) + 0.2 * sin(a * 14.0 + Seed * 2.3);
float R = Radius * (1.0 + 0.07 * bend);
// the front, and two weaker ripples behind it, pushing out and in by turns
float w = 0.0;
for (int i = 0; i < 3; i++)
{
    float ring = saturate(1.0 - abs(r - R * (1.0 - 0.3 * i)) / Width);
    w += ring * ring * (i == 0 ? 1.0 : (i == 1 ? -0.65 : 0.4));
}
// nothing at the square's edge
return dir * (w * (1.0 + 0.35 * bend) * Strength * saturate((1.0 - r) * 6.0));
"""
push = node(unreal.MaterialExpressionCustom, -300, 0, code=RIPPLES, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT2)
pins = {'UV': uv, 'Radius': param('Radius', 0.5, -900, 150), 'Width': param('Width', 0.17, -900, 250),
        'Strength': param('Strength', 0.04, -900, 350), 'Seed': param('Seed', 0.0, -900, 450)}
inputs = []
for name in pins:
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', name)
    inputs.append(pin)
push.set_editor_property('inputs', inputs)
for name, source in pins.items():
    link(source, push, name)
lib.connect_material_property(push, '', unreal.MaterialProperty.MP_REFRACTION)

# no colour: all but see-through (an opacity of exactly 0 drops the whole material, bending and all)
clear = node(unreal.MaterialExpressionConstant, 250, 400, r=0.001)
lib.connect_material_property(clear, '', unreal.MaterialProperty.MP_OPACITY)

lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log('[SD] shockwave material saved')
