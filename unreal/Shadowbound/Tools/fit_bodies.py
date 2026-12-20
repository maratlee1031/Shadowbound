"""Lets the hero models play the fight's clips (run once after copying their packs into Content).

Marks each hero's skeleton compatible with the two sets the fighters' moves are in (Frank Fighting Set 3 and
the dual-blade pack: a fighter who is thrown plays the attacker's clips, so every hero plays both), and Yin's
with the whip set's. Every bone keeps its length on the hero's own body, and the hips' height is scaled to it
(USDEditorTools::FitBodyToClips). The characters themselves are in data/kombat.json.

  UnrealEditor-Cmd.exe Shadowbound.uproject -run=pythonscript -script=Tools/fit_bodies.py -unattended -nullrhi
env SD_FIT: comma list of words; only the bodies whose path has one of them are fitted (default: every one)
"""
import os
import unreal

CLIPS = [
    '/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes',
    '/Game/Orientalism_Dual_Blade_Anim_Set/Animation/Skeleton/SK_Mannequin',
]
# more clip sets a hero plays as well: its body's path -> the meshes the clips were made for
EXTRA = {
    '/Game/ParagonYin/Characters/Heroes/Yin/Meshes/Yin': [
        '/Game/Frank_Pack/Frank_Whip_Female/Skeletal_Meshes/SK_Frank_Whip',   # the whip set
    ],
}
BODIES = [
    '/Game/ParagonCountess/Characters/Heroes/Countess/Meshes/SM_Countess',
    '/Game/ParagonGideon/Characters/Heroes/Gideon/Meshes/Gideon',
    '/Game/ParagonRevenant/Characters/Heroes/Revenant/Meshes/Revenant',
    '/Game/ParagonYin/Characters/Heroes/Yin/Meshes/Yin',
    '/Game/ParagonAurora/Characters/Heroes/Aurora/Meshes/Aurora',
    '/Game/ParagonMurdock/Characters/Heroes/Murdock/Meshes/Murdock',
    '/Game/ParagonTwinblast/Characters/Heroes/TwinBlast/Meshes/TwinBlast',
    '/Game/Oni_Samurai/Meshes/SK_Oni_Samurai_NoSword',
    '/Game/HeavyKnight/Mesh/SK_HeavyKnight',
    '/Game/G2_Monk/Meshes/Characters/Combines/SK_MaleMonk_B',   # (his looks and hers share one skeleton)
    '/Game/G2_CyborgCharacters/Meshes/Characters/Combines/SK_LP287_A4',   # (all her looks)
    # the plain UE4 mannequin the knight's moves are played on, hidden: his model (on the UE5 mannequin's bones) takes
    # its pose through a retargeter (data/kombat.json "model")
    '/Game/Female_Spear_WM/DEMO/Characters/Mannequin_UE4/Meshes/SK_Mannequin',
]
if 'SD_FIT' in os.environ:
    BODIES = [b for b in BODIES if any(w in b for w in os.environ['SD_FIT'].split(','))]

for path in BODIES:
    mesh = unreal.load_asset(path)
    if not mesh:
        unreal.log_warning('[SD] missing body %s' % path)
        continue
    skeleton = mesh.get_editor_property('skeleton')
    bones = 0
    for made_for in CLIPS + EXTRA.get(path, []):
        clips = unreal.load_asset(made_for)
        if clips:
            bones = unreal.SDEditorTools.fit_body_to_clips(skeleton, clips.get_editor_property('skeleton'))
        else:
            unreal.log_warning('[SD] missing clip body %s' % made_for)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(skeleton, only_if_is_dirty=False)
    unreal.log('[SD] %s: %d bones fitted, saved=%s' % (skeleton.get_name(), bones, saved))
