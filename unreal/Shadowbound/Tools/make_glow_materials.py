# Creates the two materials of USDWeaponGlow (both unlit, they only add light, and the camera's exposure is taken
# out: they look the same on every stage):
# - /Game/SD/Materials/M_WeaponGlow: the faint light a weapon always has, drawn over its own material, strongest
#   at its outline. Ball 1: a soft round light instead (a sphere at a bare fist), strongest in its middle.
# - /Game/SD/Materials/M_SwingTrail: the band of light behind a swing (USDSwingTrail): U 0 now .. 1 its old end,
#   V 0 the weapon's middle .. 1 its tip; brightest along the tip's path, with streaks along the way it went.
#   The vertices' red: how bright that moment of the swing was.
# Parameters: Color, Strength.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_glow_materials.py -unattended
import unreal

PATH = '/Game/SD/Materials'
lib = unreal.MaterialEditingLibrary
OUT = unreal.CustomMaterialOutputType
GAIN = 1.2   # what a light of 1 comes to with the exposure taken out


def make(name, code, inputs):
    """an additive unlit material whose light is `code` (a float) x Color x Strength; inputs: name -> its node's maker"""
    if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{name}'):
        unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{name}')
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided', name == 'M_SwingTrail')

    def node(cls, x, y, **props):
        e = lib.create_material_expression(m, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    c = node(unreal.MaterialExpressionCustom, -500, 0, code=code, output_type=OUT.CMOT_FLOAT1, description=name)
    pins = []
    for n in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', n)
        pins.append(pin)
    c.set_editor_property('inputs', pins)
    for k, (n, (cls, props)) in enumerate(inputs.items()):
        lib.connect_material_expressions(node(cls, -800, k * 120, **props), '', c, n)
    colour = node(unreal.MaterialExpressionVectorParameter, -500, 200, parameter_name='Color', default_value=unreal.LinearColor(0.4, 0.8, 1.0, 1.0))
    strength = node(unreal.MaterialExpressionScalarParameter, -500, 400, parameter_name='Strength', default_value=1.0)
    out = node(unreal.MaterialExpressionMultiply, -350, 0, const_b=GAIN)
    lib.connect_material_expressions(c, '', out, 'A')
    for k, (src, pin) in enumerate(((colour, 'RGB'), (strength, ''))):
        mul = node(unreal.MaterialExpressionMultiply, -250 + k * 120, 0)
        lib.connect_material_expressions(out, '', mul, 'A')
        lib.connect_material_expressions(src, pin, mul, 'B')
        out = mul
    flat = node(unreal.MaterialExpressionEyeAdaptationInverse, 0, 0)
    assert any(lib.connect_material_expressions(out, '', flat, pin) for pin in ("LightValue", "LightValueInput", ""))
    lib.connect_material_property(flat, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    for usage in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_STATIC_LIGHTING):
        lib.set_material_usage(m, usage)
    lib.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(f'{PATH}/{name}')
    unreal.log(f'[SD] {name} saved')


make('M_WeaponGlow', '''
float facing = saturate(abs(dot(normalize(N), normalize(V))));
float rim = 0.015 + 0.985 * pow(1.0 - facing, 3.0);   // (the flat of the blade keeps its own look)
float ball = pow(facing, 9.0);
return lerp(rim, ball, saturate(Ball));
''', {'N': (unreal.MaterialExpressionPixelNormalWS, {}), 'V': (unreal.MaterialExpressionCameraVectorWS, {}),
      'Ball': (unreal.MaterialExpressionScalarParameter, {'parameter_name': 'Ball', 'default_value': 0.0})})
make('M_SwingTrail', '''
float age = saturate(UV.x);
float along = saturate(UV.y);
float fade = pow(1.0 - age, 1.6);
float streaks = 0.75 + 0.25 * sin(along * 47.0) * sin(along * 19.0 + 1.3);
float body = smoothstep(0.0, 0.8, along) * 0.22 * streaks;
float tip = exp(-pow((along - 0.93) / 0.055, 2.0)) * (1.0 - 0.5 * age);
return (body + tip) * fade * smoothstep(1.0, 0.985, along) * Light.r;
''', {'UV': (unreal.MaterialExpressionTextureCoordinate, {}), 'Light': (unreal.MaterialExpressionVertexColor, {})})
