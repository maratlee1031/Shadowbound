# What the scripts that make a material share: an unlit one for instances, with a few lines of HLSL in it
import unreal

PATH = '/Game/SD/Materials'
L = unreal.MaterialEditingLibrary
OUT = unreal.CustomMaterialOutputType


def fresh(name, blend):
    if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{name}'):
        m = unreal.load_asset(f'{PATH}/{name}')
        L.delete_all_material_expressions(m)
    else:
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode', blend)
    L.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    return m


def add(m, cls, x, y, **props):
    e = L.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def custom(m, x, y, code, wires, out, prop):
    e = add(m, unreal.MaterialExpressionCustom, x, y, code=code, output_type=out)
    pins = []
    for n, _ in wires:
        p = unreal.CustomInput()
        p.set_editor_property('input_name', n)
        pins.append(p)
    e.set_editor_property('inputs', pins)
    for n, src in wires:
        assert L.connect_material_expressions(src, '', e, n), n
    assert L.connect_material_property(e, '', prop)


def pick(have, names):
    return [(n, have[n]) for n in names]


def save(m):
    L.recompile_material(m)
    unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log(f'[SD] {m.get_name()} saved')
