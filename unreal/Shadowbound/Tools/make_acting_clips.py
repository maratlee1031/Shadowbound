# Puts the acting of the story's films into the game: clips made outside (people's recorded movement on our bones, the
# hands and the head placed by hand), a file of every bone's keys:
#   set SD_ACTING=<acting.json>   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=<this file> -unattended -nullrhi
# They lie with the other clips on Frank's skeleton (the UE4 mannequin's bones), so every fighter can play them.
import json
import os
import unreal

DEST = '/Game/Frank_Fighting_Set3/Animations/Extra/Acting'
SKELETON = unreal.load_asset('/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes').get_editor_property('skeleton')
ONLY = [n for n in os.environ.get('SD_ONLY', '').split(',') if n]


def make(name, clip):
    path = f'{DEST}/{name}'
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property('target_skeleton', SKELETON)
    anim = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, DEST, unreal.AnimSequence, factory)
    control, n = anim.controller, clip['n']
    one = unreal.Vector(1, 1, 1)
    control.open_bracket('Acting')
    control.set_frame_rate(unreal.FrameRate(clip['fps'], 1))
    control.set_number_of_frames(unreal.FrameNumber(n - 1))
    ok = True
    for bone, keys in clip['bones'].items():
        at = [unreal.Vector(*p) for p in keys['p']] if isinstance(keys['p'][0], list) else [unreal.Vector(*keys['p'])] * n
        control.add_bone_curve(bone)
        ok = control.set_bone_track_keys(bone, at, [unreal.Quat(*q) for q in keys['q']], [one] * n) and ok
    control.close_bracket()
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f'[SD] {path}: {"made" if ok else "FAILED"}, {anim.get_play_length():.2f} s')


for name, clip in json.load(open(os.environ['SD_ACTING'])).items():
    if not ONLY or name in ONLY:
        make(name, clip)
