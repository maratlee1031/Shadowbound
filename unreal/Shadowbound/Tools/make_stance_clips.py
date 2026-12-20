# Makes the stances that no pack has for a weapon: standing, crouching and blocking with a shield (kombat.json,
# knight "anims"), crouching with a katana, a spear, a dagger and two blades (oni, aurora, cyborg and twinblast
# "anims"), and standing with the spear held the way the spear pack's moves hold it (aurora, whose pack only stands
# in a deep lunge):
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=<full path of this file> -unattended -nullrhi
# env SD_STANCE: comma list of the clips to make (default: every one)
# then measure them (measure_clips.py with SD_MEASURE_PACK=/Game/Frank_Fighting_Set3/Animations/Extra/Stance) and
# run make_kombat_clips.py.
#
# The sword pack's fighting stance was made for an empty left hand, so a shield on it hangs flat, and the only
# crouch is a boxer's. Each clip here keeps the hips and the legs of one clip, and stands the upper body on them
# the way another clip, one made with the weapon, holds it. The first clip's breathing goes on in the spine; its
# empty hands' swinging does not.
import os
import unreal

TARGET = '/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes'
FOLDER = '/Game/Frank_Fighting_Set3/Animations/Extra/Stance'
# name: (the legs' clip, the upper body's clip, at what time of it[, how many degrees to straighten its back])
CLIPS = {
    'Shield_Idle': ('03_Frank_ActionRPG_Sword_Combat_Idle', 'Frank_Sword2_8Way_Walk_Guard_F', 0.0),
    'Shield_Block': ('03_Frank_ActionRPG_Sword_Combat_Idle', 'Frank_Sword2_Guard', 0.5),
    'Shield_Crouch': ('Frank_FS3_Crouch_Idle', 'Frank_Sword2_8Way_Walk_Guard_F', 0.0),
    'Shield_Crouch_Block': ('Frank_FS3_Crouch_Idle', 'Frank_Sword2_Guard', 0.5),
    'Katana_Crouch': ('Frank_FS3_Crouch_Idle', 'Frank_RPG_Katana_Stance1_Idle', 0.0),
    'Katana_Crouch_Block': ('Frank_FS3_Crouch_Idle', 'Frank_RPG_Katana_Guard', 0.25),
    'Spear_Crouch': ('Frank_FS3_Crouch_Idle', 'Frank_RPG_Spear_Equip_Idle', 0.0),
    'Spear_Crouch_Block': ('Frank_FS3_Crouch_Idle', 'Frank_RPG_Spear_Guard', 0.5),
    'Spear_Stand': ('Spear_AS_Idle_Combat_Seq', 'Frank_RPG_Spear_Equip_Idle', 0.0, -30.0),
    'Spear_Stand_Block': ('Spear_AS_Idle_Combat_Seq', 'Frank_RPG_Spear_Guard', 0.5, -30.0),
    'Dagger_Crouch': ('Frank_FS3_Crouch_Idle', 'Frank_RPG_Assassin_Equip_Idle', 0.0),
    'Dagger_Crouch_Block': ('Frank_FS3_Crouch_Idle', 'Frank_RPG_Assassin_Guard', 0.5),
    # the dual-blade pack's low guard is a dodge leaning back: crouched, its blades held up the way it guards standing
    'DualBlade_Crouch_Block': ('Frank_FS3_Crouch_Idle', 'ANIM_defence_01', 0.12),
}
SPINE = ['root', 'pelvis', 'spine_01']   # down to the first bone of the upper body
BREATHES = ('spine_01', 'spine_02', 'spine_03', 'neck_01', 'head')
UPPER = [*BREATHES,
         *(f'{b}_{s}' for s in 'lr' for b in ('clavicle', 'upperarm', 'lowerarm', 'hand')),
         *(f'{f}_0{n}_{s}' for s in 'lr' for f in ('thumb', 'index', 'middle', 'ring', 'pinky') for n in (1, 2, 3))]

lib = unreal.AnimationLibrary
assets = unreal.EditorAssetLibrary


# where the clips are: adopt_packs.py put the other packs' clips in the first; the dual-blade pack keeps its own
SOURCES = ('/Game/Frank_Fighting_Set3/Animations', '/Game/Orientalism_Dual_Blade_Anim_Set/Animation')


def find(name):
    for root in SOURCES:
        for path in assets.list_assets(root, recursive=True):
            if path.split('.')[-1] == name:
                return unreal.load_asset(path)
    return None


def local(anim, bone, t):
    return lib.get_bone_pose_for_time(anim, bone, t, False)


def whole(anim, t):
    """how the upper body's first bone is turned in the mesh's space, and the hips under it"""
    turn = unreal.Quat(0, 0, 0, 1)
    hips = turn
    for bone in SPINE:
        hips = turn
        turn = turn * local(anim, bone, t).rotation
    return turn, hips


def stand(clip, upper, at, straighten=0.0):
    frames, length = lib.get_num_frames(clip), clip.get_play_length()
    held, _ = whole(upper, at)
    # a clip made for a deep lunge leans far forward: on straight legs it would bow (about the body's side axis)
    held = unreal.MathLibrary.quat_make_from_euler(unreal.Vector(straighten, 0.0, 0.0)) * held
    _, hips = whole(clip, 0.0)
    pose = {b: local(upper, b, at).rotation for b in UPPER}
    pose['spine_01'] = hips.inversed() * held   # it faces the way the weapon's clip does, however the hips stand
    first = {b: local(clip, b, 0.0).rotation.inversed() for b in UPPER}
    keys = {b: ([], [], []) for b in UPPER}
    for i in range(frames + 1):
        t = length * i / frames
        for b in UPPER:
            was = local(clip, b, t)
            turned = pose[b] * (first[b] * was.rotation) if b in BREATHES else pose[b]
            keys[b][0].append(was.translation)
            keys[b][1].append(turned.normalized())
            keys[b][2].append(was.scale3d)
    control = clip.controller
    control.open_bracket('Hold the weapon')
    ok = all(control.set_bone_track_keys(b, *k) for b, k in keys.items())
    control.close_bracket()
    return ok


def make(name, legs, upper, at, straighten=0.0):
    path = f'{FOLDER}/{name}'
    source, held = find(legs), find(upper)
    if not source or not held:
        unreal.log_error(f'[SD] {name}: no {legs if not source else upper}')
        return
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    clip = assets.duplicate_asset(source.get_path_name().split('.')[0], path)
    target = unreal.load_asset(TARGET).get_editor_property('skeleton')
    done = clip and (clip.get_editor_property('skeleton') == target or unreal.SDEditorTools.replace_anim_skeleton(clip, target))
    done = done and stand(clip, held, at, straighten)
    if done:
        assets.save_asset(path)
    unreal.log(f'[SD] {path}: {"made" if done else "FAILED"}')


only = [c for c in os.environ.get('SD_STANCE', '').split(',') if c]
for clip_name, how in CLIPS.items():
    if not only or clip_name in only:
        make(clip_name, *how)
