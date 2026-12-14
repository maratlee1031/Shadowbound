# Copies the animations of other Frank packs onto Frank Fighting Set 3's skeleton (same bone names),
# into /Game/Frank_Fighting_Set3/Animations/Extra/<pack>/, so Frank's mesh can play them.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/adopt_packs.py -unattended -nullrhi
# env SD_ADOPT: comma list of content folders (default: Frank_Damages, Frank_RPG_Fighter, Frank_Stealth_Kill)
import os
import unreal

PACKS = os.environ.get('SD_ADOPT', '/Game/Frank_Damages,/Game/Frank_RPG_Fighter,/Game/Frank_Stealth_Kill').split(',')
TARGET = unreal.load_asset('/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes').get_editor_property('skeleton')
DEST = '/Game/Frank_Fighting_Set3/Animations/Extra'
PREFIX = os.environ.get('SD_ADOPT_PREFIX', '')   # for packs with plain clip names (attack01, ...)
SKIP = ('_iP', '_IP', 'Inplace', 'in_Place', 'Montage')

ar = unreal.AssetRegistryHelpers.get_asset_registry()
ar.search_all_assets(True)
done = failed = 0
for pack in PACKS:
    flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'AnimSequence')],
                          package_paths=[pack], recursive_paths=True)
    for a in ar.get_assets(flt):
        name = str(a.asset_name)
        if any(s in name for s in SKIP) or '/Frank_Fighter_IP' in str(a.package_path):
            continue
        anim = unreal.load_asset(str(a.package_name))
        skel = anim.get_editor_property('skeleton')
        # not the weapon characters' clips (their rigs carry weapon bones)
        if not skel or any(w in skel.get_name() for w in ('2Handed', 'Assassin', 'Dual', 'GreatSword', 'Katana', 'Spear', 'Warrior')):
            continue
        dest = f'{DEST}/{pack.split("/")[-1]}/{PREFIX}{name}'
        if unreal.EditorAssetLibrary.does_asset_exist(dest):
            unreal.EditorAssetLibrary.delete_asset(dest)
        copy = unreal.EditorAssetLibrary.duplicate_asset(str(a.package_name), dest)
        if copy and unreal.SDEditorTools.replace_anim_skeleton(copy, TARGET):
            unreal.EditorAssetLibrary.save_asset(dest)
            done += 1
        else:
            failed += 1
            unreal.log_warning(f'[SD] could not adopt {name}')
unreal.log(f'[SD] adopted {done} clips onto {TARGET.get_name()}, {failed} failed')
