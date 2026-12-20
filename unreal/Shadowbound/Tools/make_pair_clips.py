# The clips of the throws and executions (data/kombat.json) that the packs do not have ready, into
# Frank_Fighting_Set3/Animations/Extra/Pairs:
# - the katana pack's two-person moves, put on the skeleton the characters' clips are on;
# - Frank's great-sword skills (Sword2_Skill01..03), whose attacker walks with its hips while its root stays where it
#   was: a copy whose root goes with the hips, so that the fight's own place of the fighter does too.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=<full path of this file> -unattended -nullrhi
# then measure them (measure_clips.py with SD_MEASURE_PACK=.../Extra/Pairs) and run make_kombat_clips.py.
import unreal

EXTRA = '/Game/Frank_Fighting_Set3/Animations/Extra/'
INTO = EXTRA + 'Pairs/'
SKELETON = unreal.load_asset('/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes').get_editor_property('skeleton')
KATANA = '/Game/GhostSamurai_katana/GhostSamurai_katana/Animation/Apose/Execution/Root/GhostSamurai_'
COPIES = {INTO + 'GhostSamurai_' + n: KATANA + n for n in ('Ambush02', 'Ambushed02', 'Execution06', 'Executed06')}
WALKED = {INTO + f'PA_Sword2_Skill0{n}': EXTRA + f'Frank_Sword2/Frank_Sword2_Skill0{n}' for n in (1, 2, 3)}
FPS = 60.0

assets = unreal.EditorAssetLibrary
lib = unreal.AnimationLibrary


def smoothed(values, reach):
    """each value the mean of those up to `reach` frames from it (the root glides; the hips keep their own sway)"""
    out = []
    for i in range(len(values)):
        near = min(reach, i, len(values) - 1 - i)
        out.append(sum(values[i - near:i + near + 1]) / (2 * near + 1))
    return out


def walk_the_root(clip):
    frames = lib.get_num_frames(clip)
    length = clip.get_play_length()
    times = [length * i / frames for i in range(frames + 1)]
    root = [lib.get_bone_pose_for_time(clip, 'root', t, False) for t in times]
    hips = [lib.get_bone_pose_for_time(clip, 'pelvis', t, False) for t in times]
    way = smoothed([h.translation.y for h in hips], max(1, frames // 40))
    one = unreal.Vector(1, 1, 1)
    control = clip.controller
    control.open_bracket('walk the root')
    ok = control.set_bone_track_keys('root', [unreal.Vector(r.translation.x, y, r.translation.z) for r, y in zip(root, way)],
                                     [r.rotation for r in root], [one] * len(root))
    ok = control.set_bone_track_keys('pelvis', [unreal.Vector(h.translation.x, h.translation.y - y, h.translation.z) for h, y in zip(hips, way)],
                                     [h.rotation for h in hips], [one] * len(hips)) and ok
    control.close_bracket()
    return ok


for into, source in {**COPIES, **WALKED}.items():
    if assets.does_asset_exist(into):
        assets.delete_asset(into)
    clip = assets.duplicate_asset(source, into)
    ok = unreal.SDEditorTools.replace_anim_skeleton(clip, SKELETON) if into in COPIES else walk_the_root(clip)
    assets.save_asset(into, only_if_is_dirty=False)
    end = lib.get_bone_pose_for_time(clip, 'root', clip.get_play_length(), False).translation
    unreal.log_warning(f'[SD] {into.rsplit("/", 1)[1]}: {"made" if ok else "FAILED"}, root ends at {end.y:.0f}')
