# Copies the animations of other packs onto the skeleton of the set a character plays, into its
# Animations/Extra/<folder>/, where its fighter finds them by name:
# - other Frank packs and the boxing pack, for Murdock (Frank Fighting Set 3)
# - the dual-sword pack's attacks and Frank's knock-outs, for TwinBlast (the dual-blade pack)
# - the katana and the tachi packs for the Oni, the sword and shield packs for the knight, the spear packs for Aurora,
#   the dagger packs for the Cyborg and the kung fu pack for the monk (Frank Fighting Set 3: they share Murdock's hits
#   and falls)
# - the sword-and-shield Protector pack for the knight, the female spear and the halberd packs for Aurora (each
#   pack's root-motion clips only: its in-place ones have the same names, in a folder of their own)
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/adopt_packs.py -unattended -nullrhi
# env SD_ADOPT: comma list of content folders from PACKS (default: every one)
# Copied once by hand the same way (the skeleton swapped onto a duplicate, each clip under its own name), and used
# by the strings of data/kombat.json; this script does not make them again:
# - Extra/DualFighter (DF_*_Root, the Dual Blade Fighter pack), Extra/Glaive (Glaive_*, /Game/SpearAnimation) and
#   Extra/GhostSamurai into Frank Fighting Set 3; Extra/Frank_RPG_Dual (Frank's dual-sword root-motion clips) into
#   the dual-blade set
# - Extra/Pairs: two-person moves (PA_<key> and PA_<key>_Hit, e.g. F10 from /Game/Finisher_Animations), the string
#   enders of Murdock and the monk; Extra/Cand: C_* copies of Frank's critical hits and Sword2 grabs
# - Extra/Scenes: SC_* two-person moves made in this project from single clips (the attacker and its _Hit victim)
import os
from collections import namedtuple
import unreal

FRANK = ('/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes', '/Game/Frank_Fighting_Set3/Animations/Extra')
BLADES = ('/Game/Orientalism_Dual_Blade_Anim_Set/Animation/Skeleton/SK_Mannequin', '/Game/Orientalism_Dual_Blade_Anim_Set/Animation/Extra')
NODACHI = '/Game/Nodachi/Demo/Characters/'
SPEAR = '/Game/Spear/Demo/Characters/'
FSPEAR = '/Game/Female_Spear_WM/DEMO/Characters/'
FSPEAR_RIG = (FSPEAR + 'Mannequins/Meshes/SKM_Quinn', FSPEAR + 'Mannequin_UE4/Meshes/SK_Mannequin',
              FSPEAR + 'Mannequin_UE4/Rigs/RTG_UE5Manny_UE4Manny')
# target: whose set it joins. folder: under its Extra. prefix: put in front of the clips' names (packs with plain
# ones: attack01, AS_Combo_Attack_01_01, ...). retargeter: for packs on the UE5 mannequin, which has other bones
# (source mesh, target mesh, IK retargeter); the others have the same bones and only change skeleton.
# weapon_rig: its only clips are on a body with weapon bones (otherwise those are skipped: there is a plain copy)
Pack = namedtuple('Pack', 'target folder prefix retargeter weapon_rig', defaults=('', None, False))
PACKS = {
    '/Game/Frank_Damages': Pack(FRANK, 'Frank_Damages'),
    '/Game/Frank_Pack/Frank_RPG_Fighter': Pack(FRANK, 'Frank_RPG_Fighter'),
    '/Game/Frank_Pack/Frank_Stealth_Kill': Pack(FRANK, 'Frank_Stealth_Kill'),
    '/Game/Unleashed_Boxer/Animation': Pack(FRANK, 'Animation', 'Boxer_'),
    '/Game/Frank_Pack/Frank_Slash_Pack/Frank_RPG_Katana': Pack(FRANK, 'Frank_RPG_Katana', weapon_rig=True),
    '/Game/Frank_Pack/Frank_Sword2/Animations/Sword2_Female_Mannequin': Pack(FRANK, 'Frank_Sword2'),
    '/Game/Frank_Pack/Frank_RPG_Sword1/Animations/Mannequin': Pack(FRANK, 'Frank_RPG_Sword1'),
    '/Game/Nodachi/Animations/Sequence': Pack(FRANK, 'Nodachi', 'Nodachi_', (
        NODACHI + 'Mannequins/Meshes/SKM_Manny', NODACHI + 'Mannequin_UE4/Meshes/SK_Mannequin',
        NODACHI + 'Mannequin_UE4/Rigs/RTG_UE5Manny_UE4Manny')),
    '/Game/Frank_Pack/Frank_Slash_Pack/Frank_RPG_Warrior': Pack(FRANK, 'Frank_RPG_Warrior', weapon_rig=True),
    '/Game/Frank_Pack/Frank_Slash_Pack/Frank_RPG_Spear': Pack(FRANK, 'Frank_RPG_Spear', weapon_rig=True),
    '/Game/Frank_Pack/Frank_Slash_Pack/Frank_Assassin': Pack(FRANK, 'Frank_RPG_Assassin', weapon_rig=True),
    '/Game/Rogue/Anims': Pack(FRANK, 'Rogue', 'Dagger_'),
    '/Game/Fighter_Animations/Animation/Sequence': Pack(FRANK, 'Kungfu', 'Kungfu_'),
    '/Game/Spear/Animation/Sequence': Pack(FRANK, 'Spear', 'Spear_', (
        SPEAR + 'Mannequins/Meshes/SKM_Manny', SPEAR + 'Mannequin_UE4/Meshes/SK_Mannequin',
        SPEAR + 'Mannequin_UE4/Rigs/RTG_UE5Manny_UE4Manny')),
    '/Game/Dual_Sword/Animations/Sequence/02_Attack': Pack(BLADES, 'Dual_Sword'),
    '/Game/Dual_Sword/Animations/Sequence/01_Idle': Pack(BLADES, 'Dual_Sword'),   # its upright idles, for the select screen
    '/Game/Frank_Damages/Animations/07_KnockOut': Pack(BLADES, 'Frank_KnockOut', 'Blades_'),
    '/Game/Protector/Protector/Battle/Root': Pack(FRANK, 'Protector'),
    '/Game/Protector/Protector/Hit/Root': Pack(FRANK, 'Protector'),
    '/Game/Protector/Protector/Battle/Execution/Sword/Root': Pack(FRANK, 'Protector'),
    '/Game/Female_Spear_WM/Female_Spear/Attack/Root': Pack(FRANK, 'Female_Spear', '', FSPEAR_RIG),
    '/Game/Female_Spear_WM/Female_Spear/Execution/Root': Pack(FRANK, 'Female_Spear', '', FSPEAR_RIG),
    '/Game/Female_Spear_WM/Female_Spear/Hit/Root': Pack(FRANK, 'Female_Spear', '', FSPEAR_RIG),
    '/Game/Female_Spear_WM/Female_Spear/Dodge/Root': Pack(FRANK, 'Female_Spear', '', FSPEAR_RIG),
    '/Game/Female_Spear_WM/Female_Spear/Defense/Root': Pack(FRANK, 'Female_Spear', '', FSPEAR_RIG),   # Aurora's guard stance and walks
    '/Game/Female_Spear_WM/Female_Spear/Movement/Walk/Root': Pack(FRANK, 'Female_Spear', '', FSPEAR_RIG),
    '/Game/Female_Spear_WM/Female_Spear/Movement/Crouch/Root': Pack(FRANK, 'Female_Spear', '', FSPEAR_RIG),
    '/Game/ARPG_Pack/ARPG_Halberd/Animations': Pack(FRANK, 'Halberd'),
}
if 'SD_ADOPT' in os.environ:
    PACKS = {p: PACKS[p] for p in os.environ['SD_ADOPT'].split(',')}
SKIP = ('_iP', '_IP', 'Inplace', 'in_Place', 'Montage', 'Offset', '_Idle_0_', '_Idle_Down', '_Idle_Up', '_Idle_L_', '_Idle_R_')
WEAPON_RIGS = ('2Handed', 'Assassin', 'Dual', 'GreatSword', 'Katana', 'Spear', 'Warrior')

assets = unreal.EditorAssetLibrary
ar = unreal.AssetRegistryHelpers.get_asset_registry()
ar.search_all_assets(True)
done = failed = 0
for path, pack in PACKS.items():
    mesh, extra = pack.target
    target = unreal.load_asset(mesh).get_editor_property('skeleton')
    into = f'{extra}/{pack.folder}'
    flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'AnimSequence')],
                          package_paths=[path], recursive_paths=True)
    found = []
    for a in ar.get_assets(flt):
        name = str(a.asset_name)
        if any(s in name for s in SKIP) or '/Frank_Fighter_IP' in str(a.package_path):
            continue
        skel = unreal.load_asset(str(a.package_name)).get_editor_property('skeleton')
        if not skel or (not pack.weapon_rig and any(w in skel.get_name() for w in WEAPON_RIGS)):
            continue
        dest = f'{into}/{pack.prefix}{name}'
        if assets.does_asset_exist(dest):
            assets.delete_asset(dest)
        found.append((a, dest))
    if pack.retargeter:
        source, like, rig = (unreal.load_asset(p) for p in pack.retargeter)
        unreal.IKRetargetBatchOperation.duplicate_and_retarget([a for a, _ in found], source, like, rig,
                                                               prefix=pack.prefix, target_path=into,
                                                               include_referenced_assets=False)
    else:
        for a, dest in found:
            assets.duplicate_asset(str(a.package_name), dest)
    for a, dest in found:
        copy = unreal.load_asset(dest) if assets.does_asset_exist(dest) else None
        if copy and unreal.SDEditorTools.replace_anim_skeleton(copy, target):
            assets.save_asset(dest, only_if_is_dirty=False)
            done += 1
        else:
            failed += 1
            unreal.log_warning(f'[SD] could not adopt {a.asset_name}')
unreal.log(f'[SD] adopted {done} clips, {failed} failed')
