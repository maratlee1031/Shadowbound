# The King's throne (a mesh of our own, modelled in Blender) and what it is made of:
#   set SD_THRONE=<SM_Throne.fbx>   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=<this file> -unattended -nullrhi
import os
import unreal

DEST = '/Game/SD/Throne'
# colour in the hollows and where it is worn, roughness there, metal, how fine the wear is (1/cm)
MADE_OF = {
    'Wood': ((0.010, 0.007, 0.006), (0.040, 0.028, 0.022), (0.22, 0.50), 0.0, 0.07),
    'Iron': ((0.030, 0.028, 0.027), (0.120, 0.112, 0.104), (0.30, 0.58), 1.0, 0.11),
    'Stone': ((0.022, 0.021, 0.020), (0.060, 0.057, 0.053), (0.55, 0.85), 0.0, 0.05),
    'Cloth': ((0.030, 0.004, 0.005), (0.060, 0.009, 0.010), (0.75, 0.92), 0.0, 0.16),
}
lib = unreal.MaterialEditingLibrary


def material(name, low, high, rough, metal, fine):
    path = f'{DEST}/M_Throne{name}'
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(f'M_Throne{name}', DEST, unreal.Material, unreal.MaterialFactoryNew())
    wear = lib.create_material_expression(m, unreal.MaterialExpressionNoise, -700, 0)
    for key, value in (('scale', fine), ('levels', 4), ('output_min', 0.0), ('output_max', 1.0), ('quality', 1)):
        wear.set_editor_property(key, value)

    def between(a, b, kind, y):
        ends = []
        for i, v in enumerate((a, b)):
            e = lib.create_material_expression(m, kind, -700, y + 120 * i)
            e.set_editor_property('constant' if kind is unreal.MaterialExpressionConstant3Vector else 'r', unreal.LinearColor(*v, 1) if isinstance(v, tuple) else v)
            ends.append(e)
        mix = lib.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -350, y)
        lib.connect_material_expressions(ends[0], '', mix, 'A')
        lib.connect_material_expressions(ends[1], '', mix, 'B')
        lib.connect_material_expressions(wear, '', mix, 'Alpha')
        return mix
    lib.connect_material_property(between(low, high, unreal.MaterialExpressionConstant3Vector, 150), '', unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(between(*rough, unreal.MaterialExpressionConstant, 450), '', unreal.MaterialProperty.MP_ROUGHNESS)
    shine = lib.create_material_expression(m, unreal.MaterialExpressionConstant, -350, 700)
    shine.set_editor_property('r', metal)
    lib.connect_material_property(shine, '', unreal.MaterialProperty.MP_METALLIC)
    lib.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(path)
    return m


made = {n: material(n, *v) for n, v in MADE_OF.items()}
ui = unreal.FbxImportUI()
for key, value in (('import_mesh', True), ('import_as_skeletal', False), ('import_animations', False), ('import_materials', False), ('import_textures', False),
                   ('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)):
    ui.set_editor_property(key, value)
ui.static_mesh_import_data.set_editor_property('combine_meshes', True)
ui.static_mesh_import_data.set_editor_property('auto_generate_collision', False)
task = unreal.AssetImportTask()
for key, value in (('filename', os.environ['SD_THRONE']), ('destination_path', DEST), ('destination_name', 'SM_Throne'), ('automated', True), ('replace_existing', True),
                   ('save', True), ('options', ui)):
    task.set_editor_property(key, value)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
mesh = unreal.load_asset(f'{DEST}/SM_Throne')
for i, slot in enumerate(mesh.get_editor_property('static_materials')):
    name = str(slot.get_editor_property('material_slot_name'))
    if name in made:
        mesh.set_material(i, made[name])
    unreal.log(f'[SD] throne slot {i}: {name}')
box = mesh.get_bounding_box()
unreal.log(f'[SD] throne from {box.min} to {box.max}')
unreal.EditorAssetLibrary.save_asset(f'{DEST}/SM_Throne')
