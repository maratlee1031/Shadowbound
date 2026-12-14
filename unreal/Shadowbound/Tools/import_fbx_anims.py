# Imports a folder of animation FBX files (e.g. pulled out of a Unity package) onto Frank's
# skeleton (UE4 mannequin bones), keeping the folder layout. Animations only, no meshes.
#   set SD_FBX_DIR=<folder with .fbx>   SD_FBX_DEST=/Game/Unity_Hammer   [SD_FBX_LIMIT=3]
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/import_fbx_anims.py -unattended -nullrhi
import os
import unreal

SRC = os.environ['SD_FBX_DIR']
DEST = os.environ.get('SD_FBX_DEST', '/Game/Imported')
LIMIT = int(os.environ.get('SD_FBX_LIMIT', '0'))
MESH_FBX = os.environ.get('SD_FBX_MESH', '')   # the pack's own character: imported first, its skeleton used


def run(tasks):
    try:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    except RuntimeError as e:   # missing-bone warnings come back as errors; the assets are made
        unreal.log_warning(f'[SD] import warnings: {str(e)[:200]}')


if MESH_FBX:
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', True)
    ui.set_editor_property('import_animations', False)
    ui.set_editor_property('import_as_skeletal', True)
    ui.set_editor_property('import_materials', True)
    ui.set_editor_property('import_textures', True)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', MESH_FBX)
    t.set_editor_property('destination_path', DEST + '/Model')
    t.set_editor_property('automated', True)
    t.set_editor_property('save', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('options', ui)
    run([t])
    mesh = next((unreal.load_asset(p) for p in t.get_editor_property('imported_object_paths')
                 if isinstance(unreal.load_asset(p), unreal.SkeletalMesh)), None)
    assert mesh, 'the model did not import as a skeletal mesh'
    SKEL = mesh.get_editor_property('skeleton')
    unreal.log(f'[SD] model {mesh.get_path_name()} skeleton {SKEL.get_path_name()}')
else:
    SKEL = unreal.load_asset('/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes_Skeleton')
assert SKEL, 'no skeleton'


def clean(s):
    out = ''.join(c if c.isalnum() or c == '_' else '_' for c in s)
    return out.strip('_') or 'x'


files = []
for root, _, names in os.walk(SRC):
    for n in sorted(names):
        if n.lower().endswith('.fbx'):
            files.append(os.path.join(root, n))
files.sort()
if LIMIT:
    files = files[:LIMIT]

tasks = []
for f in files:
    rel = os.path.relpath(os.path.dirname(f), SRC)
    sub = '/'.join(clean(p) for p in rel.split(os.sep) if p not in ('.', ''))
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', False)
    ui.set_editor_property('import_animations', True)
    ui.set_editor_property('import_as_skeletal', True)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('skeleton', SKEL)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_ANIMATION)
    ad = ui.get_editor_property('anim_sequence_import_data')
    ad.set_editor_property('animation_length', unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    ad.set_editor_property('remove_redundant_keys', False)
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', f)
    t.set_editor_property('destination_path', DEST + ('/' + sub if sub else ''))
    t.set_editor_property('destination_name', clean(os.path.splitext(os.path.basename(f))[0]))
    t.set_editor_property('automated', True)
    t.set_editor_property('save', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('options', ui)
    tasks.append(t)

done = 0
CHUNK = 40
for i in range(0, len(tasks), CHUNK):
    chunk = tasks[i:i + CHUNK]
    run(chunk)
    for t in chunk:
        done += 1 if t.get_editor_property('imported_object_paths') else 0
    unreal.log(f'[SD] imported {done}/{min(i + CHUNK, len(tasks))}')
unreal.log(f'[SD] FBX import done: {done} of {len(tasks)} into {DEST}')
