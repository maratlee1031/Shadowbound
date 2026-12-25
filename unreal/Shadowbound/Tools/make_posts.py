# The wooden posts of the practice (meshes of our own, modelled in Blender): their bark and their inside, and the meshes in /Game/SD/Posts
#   set SD_POSTS=<folder with SM_Post*.fbx>   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=<this file> -unattended -nullrhi
import glob
import os
import unreal

DEST = '/Game/SD/Posts'
L = unreal.MaterialEditingLibrary
A = unreal.EditorAssetLibrary


def fresh(name):
    path = f'{DEST}/{name}'
    if A.does_asset_exist(path):
        A.delete_asset(path)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())


def add(m, kind, x, y, **values):
    e = L.create_material_expression(m, kind, x, y)
    for key, value in values.items():
        e.set_editor_property(key, value)
    return e


# the outside: bark, darker and duller than it is in the forest
bark = fresh('M_PostBark')
colour = add(bark, unreal.MaterialExpressionTextureSample, -700, 0, texture=unreal.load_asset('/Game/ASIAN_Cave/Textures/T_Tree_Wood_BaseColor'))
bumps = add(bark, unreal.MaterialExpressionTextureSample, -700, 300, texture=unreal.load_asset('/Game/ASIAN_Cave/Textures/T_Tree_Wood_Normal'),
            sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
dark = add(bark, unreal.MaterialExpressionMultiply, -350, 0)
L.connect_material_expressions(colour, 'RGB', dark, 'A')
L.connect_material_expressions(add(bark, unreal.MaterialExpressionConstant3Vector, -700, 200, constant=unreal.LinearColor(0.62, 0.55, 0.50, 1)), '', dark, 'B')
L.connect_material_property(dark, '', unreal.MaterialProperty.MP_BASE_COLOR)
L.connect_material_property(bumps, 'RGB', unreal.MaterialProperty.MP_NORMAL)
L.connect_material_property(add(bark, unreal.MaterialExpressionConstant, -350, 500, r=0.82), '', unreal.MaterialProperty.MP_ROUGHNESS)

# the inside: pale wood with its rings round the middle
cut = fresh('M_PostCut')
rings = add(cut, unreal.MaterialExpressionCustom, -400, 0, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, code='''
float2 p = At * 100.0;     // cm from the middle
float far = length(p), way = atan2(p.y, p.x);
float ring = far * 1.9 + 0.35 * sin(3.0 * way + far * 0.4) + 0.2 * sin(7.0 * way);
float late = pow(frac(ring), 3.0);     // each year ends in a thin dark line
float grain = frac(sin(dot(floor(p * 14.0), float2(12.9898, 78.233))) * 43758.5453);
float crack = smoothstep(0.985, 1.0, cos(way * 2.0 + 0.7)) * smoothstep(0.5, 6.0, far) * 0.5;
float3 wood = lerp(float3(0.42, 0.27, 0.145), float3(0.20, 0.105, 0.05), 0.75 * late);
wood = lerp(wood, float3(0.24, 0.135, 0.07), exp(-far * far * 0.12));     // darker at its heart
return wood * (0.88 + 0.16 * grain) * (1.0 - crack);
''')
at = unreal.CustomInput()
at.set_editor_property('input_name', 'At')
rings.set_editor_property('inputs', [at])
L.connect_material_expressions(add(cut, unreal.MaterialExpressionTextureCoordinate, -700, 0), '', rings, 'At')
L.connect_material_property(rings, '', unreal.MaterialProperty.MP_BASE_COLOR)
L.connect_material_property(add(cut, unreal.MaterialExpressionConstant, -400, 300, r=0.68), '', unreal.MaterialProperty.MP_ROUGHNESS)

for m in (bark, cut):
    L.recompile_material(m)
    A.save_loaded_asset(m, False)

ui = unreal.FbxImportUI()
for key, value in (('import_mesh', True), ('import_as_skeletal', False), ('import_animations', False), ('import_materials', False), ('import_textures', False),
                   ('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)):
    ui.set_editor_property(key, value)
ui.static_mesh_import_data.set_editor_property('combine_meshes', True)
ui.static_mesh_import_data.set_editor_property('auto_generate_collision', False)
tasks = []
for f in sorted(glob.glob(os.path.join(os.environ['SD_POSTS'], 'SM_Post*.fbx'))):
    task = unreal.AssetImportTask()
    for key, value in (('filename', f), ('destination_path', DEST), ('destination_name', os.path.splitext(os.path.basename(f))[0]), ('automated', True),
                       ('replace_existing', True), ('save', False), ('options', ui)):
        task.set_editor_property(key, value)
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for task in tasks:
    mesh = unreal.load_asset(f"{DEST}/{task.get_editor_property('destination_name')}")
    for i, slot in enumerate(mesh.get_editor_property('static_materials')):
        mesh.set_material(i, cut if 'Cut' in str(slot.get_editor_property('material_slot_name')) else bark)
    box = mesh.get_bounding_box()
    unreal.log(f'[SD] {mesh.get_name()} from {box.min} to {box.max}, {len(mesh.get_editor_property("static_materials"))} slots')
    A.save_loaded_asset(mesh, False)
