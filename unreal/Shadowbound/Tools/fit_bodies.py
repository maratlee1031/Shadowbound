"""Lets the Paragon hero models play Frank's clips (run once after copying the Paragon packs into Content).

Marks each hero's skeleton compatible with Frank's (TwinBlast's with Blade's too, which it plays; Yin's with the whip set's), takes every bone length from the hero's own body, and
scales the hips' height to the hero (USDEditorTools::FitBodyToClips). The characters themselves are in
data/kombat.json ("base": "frank").

  UnrealEditor-Cmd.exe Shadowbound.uproject -run=pythonscript -script=Tools/fit_bodies.py -unattended -nullrhi
"""
import unreal

FRANK = '/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes'
# more clip sets a hero plays as well: its body's path -> the meshes the clips were made for
EXTRA = {
    '/Game/ParagonYin/Characters/Heroes/Yin/Meshes/Yin': [
        '/Game/Frank_Pack/Frank_Whip_Female/Skeletal_Meshes/SK_Frank_Whip',   # the whip set
    ],
    '/Game/ParagonTwinblast/Characters/Heroes/TwinBlast/Meshes/TwinBlast': [
        '/Game/Orientalism_Dual_Blade_Anim_Set/Animation/Skeleton/SK_Mannequin',   # Blade's moves
    ],
}
BODIES = [
    '/Game/ParagonCountess/Characters/Heroes/Countess/Meshes/SM_Countess',
    '/Game/ParagonGideon/Characters/Heroes/Gideon/Meshes/Gideon',
    '/Game/ParagonRevenant/Characters/Heroes/Revenant/Meshes/Revenant',
    '/Game/ParagonYin/Characters/Heroes/Yin/Meshes/Yin',
    '/Game/ParagonAurora/Characters/Heroes/Aurora/Meshes/Aurora',
    '/Game/ParagonMurdock/Characters/Heroes/Murdock/Meshes/Murdock',            # Frank's body
    '/Game/ParagonTwinblast/Characters/Heroes/TwinBlast/Meshes/TwinBlast',      # Blade's body
]

frank = unreal.load_asset(FRANK).get_editor_property('skeleton')
for path in BODIES:
    mesh = unreal.load_asset(path)
    if not mesh:
        unreal.log_warning('[SD] missing body %s' % path)
        continue
    skeleton = mesh.get_editor_property('skeleton')
    bones = unreal.SDEditorTools.fit_body_to_clips(skeleton, frank)
    for extra in EXTRA.get(path, []):
        clips = unreal.load_asset(extra)
        if clips:
            unreal.SDEditorTools.fit_body_to_clips(skeleton, clips.get_editor_property('skeleton'))
        else:
            unreal.log_warning('[SD] missing clip body %s' % extra)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(skeleton, only_if_is_dirty=False)
    unreal.log('[SD] %s: %d bones fitted, saved=%s' % (skeleton.get_name(), bones, saved))
