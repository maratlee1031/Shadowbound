# Creates /Game/SD/Materials/M_ExecutionBlood, the liquid of an execution (ASDBloodBurst): dark, nearly black where it
# is thick and deep red where it is thin or seen along its surface, wet, with small ripples running over it.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_blood_material.py -unattended
import unreal

PATH, NAME = '/Game/SD/Materials', 'M_ExecutionBlood'
lib = unreal.MaterialEditingLibrary
OUT = unreal.CustomMaterialOutputType
CODE = '''
float3 q = W * 0.16 + float3(0, 0, Time * 1.4);
float3 ripple = float3(sin(q.y * 2.1 + 1.7 * sin(q.z * 1.3)), sin(q.z * 1.9 + 1.5 * sin(q.x * 1.6)), sin(q.x * 2.3 + 1.6 * sin(q.y * 1.1)));
Normal = normalize(N + 0.16 * ripple);
float facing = saturate(dot(Normal, normalize(V)));
return lerp(float3(0.032, 0.0008, 0.0012), float3(0.009, 0.0002, 0.0004), smoothstep(0.15, 0.8, facing));
'''
if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}'):
    unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{NAME}')
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('tangent_space_normal', False)
m.set_editor_property('two_sided', True)


def node(cls, x, y, **props):
    e = lib.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


c = node(unreal.MaterialExpressionCustom, -500, 0, code=CODE, output_type=OUT.CMOT_FLOAT3, description=NAME)
pins = []
for n in ('W', 'N', 'V', 'Time'):
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', n)
    pins.append(pin)
c.set_editor_property('inputs', pins)
o = unreal.CustomOutput()
o.set_editor_property('output_name', 'Normal')
o.set_editor_property('output_type', OUT.CMOT_FLOAT3)
c.set_editor_property('additional_outputs', [o])
for k, (n, cls) in enumerate((('W', unreal.MaterialExpressionWorldPosition), ('N', unreal.MaterialExpressionVertexNormalWS),
                              ('V', unreal.MaterialExpressionCameraVectorWS), ('Time', unreal.MaterialExpressionTime))):
    assert lib.connect_material_expressions(node(cls, -800, k * 150), '', c, n)
P = unreal.MaterialProperty
assert lib.connect_material_property(c, 'return', P.MP_BASE_COLOR) or lib.connect_material_property(c, '', P.MP_BASE_COLOR)
assert lib.connect_material_property(c, 'Normal', P.MP_NORMAL)
for value, to in ((0.10, P.MP_ROUGHNESS), (0.0, P.MP_METALLIC), (0.75, P.MP_SPECULAR)):
    lib.connect_material_property(node(unreal.MaterialExpressionConstant, -300, 300, r=value), '', to)
lib.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_GEOMETRY_CACHE)
lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log_warning(f'[SD] {NAME} saved')
