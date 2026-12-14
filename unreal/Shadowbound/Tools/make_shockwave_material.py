# Creates /Game/SD/Materials/M_Shockwave: a ring of bent air for a blow landing, no colour at all. It only
# pushes what is behind it outwards (refraction, as a 2D screen offset), strongest on a ring.
# Parameters: Radius (0..1 of the quad's half width: where the ring is), Width (its thickness, same unit),
# Strength (how far it pushes). ASDShockwave grows Radius and fades Strength over the effect's life.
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


# where this pixel is from the quad's middle: d (-0.5..0.5 each way), r (0 middle .. 1 edge)
uv = node(unreal.MaterialExpressionTextureCoordinate, -1400, 0)
half = node(unreal.MaterialExpressionConstant2Vector, -1400, 120, r=0.5, g=0.5)
d = node(unreal.MaterialExpressionSubtract, -1250, 0)
link(uv, d, 'A'); link(half, d, 'B')
length = node(unreal.MaterialExpressionLength, -1100, 0)
link(d, length, '')
two = node(unreal.MaterialExpressionConstant, -1100, 120, r=2.0)
r = node(unreal.MaterialExpressionMultiply, -950, 0)
link(length, r, 'A'); link(two, r, 'B')

# the ring: 1 on Radius, falling to 0 over Width each side (squared: soft edges)
radius = param('Radius', 0.5, -950, 150)
width = param('Width', 0.15, -950, 250)
off = node(unreal.MaterialExpressionSubtract, -800, 0)
link(r, off, 'A'); link(radius, off, 'B')
dist = node(unreal.MaterialExpressionAbs, -650, 0)
link(off, dist, '')
over = node(unreal.MaterialExpressionDivide, -500, 0)
link(dist, over, 'A'); link(width, over, 'B')
sat = node(unreal.MaterialExpressionSaturate, -350, 0)
link(over, sat, '')
ring = node(unreal.MaterialExpressionOneMinus, -200, 0)
link(sat, ring, '')
soft = node(unreal.MaterialExpressionMultiply, -50, 0)
link(ring, soft, 'A'); link(ring, soft, 'B')

# outwards from the middle (d over its length; a hair added so the very middle doesn't divide by 0)
tiny = node(unreal.MaterialExpressionConstant, -1100, 250, r=0.0001)
safe = node(unreal.MaterialExpressionAdd, -950, 350)
link(length, safe, 'A'); link(tiny, safe, 'B')
outward = node(unreal.MaterialExpressionDivide, -800, 350)
link(d, outward, 'A'); link(safe, outward, 'B')

strength = param('Strength', 0.04, -50, 200)
amount = node(unreal.MaterialExpressionMultiply, 100, 0)
link(soft, amount, 'A'); link(strength, amount, 'B')
push = node(unreal.MaterialExpressionMultiply, 250, 200)
link(outward, push, 'A'); link(amount, push, 'B')
lib.connect_material_property(push, '', unreal.MaterialProperty.MP_REFRACTION)

# no colour: all but see-through (an opacity of exactly 0 drops the whole material, bending and all)
clear = node(unreal.MaterialExpressionConstant, 250, 400, r=0.001)
lib.connect_material_property(clear, '', unreal.MaterialProperty.MP_OPACITY)

lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log('[SD] shockwave material saved')
