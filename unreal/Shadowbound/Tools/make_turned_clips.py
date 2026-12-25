# AEGIS's back throw (data/kombat.json): the pack's Protector_Sword_Ambush flings its victim away to the side, past the one
# who throws. Here is a copy of the two clips that flings it straight ahead of him, along the stage: from the moment it is
# flung both are turned about the one who throws, and he turns back as he straightens up.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=<full path of this file> -unattended -nullrhi
# then measure them (measure_clips.py with SD_MEASURE_PACK=.../Extra/Pairs) and run make_kombat_clips.py.
import math
import unreal

EXTRA = '/Game/Frank_Fighting_Set3/Animations/Extra/'
SOURCE = EXTRA + 'Protector/Protector_Sword_Ambush'
INTO = EXTRA + 'Pairs/Front_Sword_Ambush'
APART = 85.0            # cm from the one to the other as the clips begin (kombat.json, "distance")
FLUNG = (0.80, 0.98)    # s: the turn comes in
UP = (1.85, 2.35)       # s: he straightens up, and turns back

assets = unreal.EditorAssetLibrary
lib = unreal.AnimationLibrary


def smooth(a, b, t):
    u = min(1.0, max(0.0, (t - a) / (b - a)))
    return u * u * (3 - 2 * u)


def copy(source, into):
    if assets.does_asset_exist(into):
        assets.delete_asset(into)
    return assets.duplicate_asset(source, into)


def root_of(clip):
    n = lib.get_num_frames(clip)
    length = clip.get_play_length()
    return [(length * i / n, lib.get_bone_pose_for_time(clip, 'root', length * i / n, False)) for i in range(n + 1)]


def turned(at, degrees):
    a = math.radians(degrees)
    return (at[0] * math.cos(a) - at[1] * math.sin(a), at[0] * math.sin(a) + at[1] * math.cos(a))


def write(clip, places, turns):
    control = clip.controller
    control.open_bracket('turn')
    ok = control.set_bone_track_keys('root', places, turns, [unreal.Vector(1, 1, 1)] * len(places))
    control.close_bracket()
    return ok


giver, taker = copy(SOURCE, INTO), copy(SOURCE + 'ed', INTO + 'ed')
one, two = root_of(giver), root_of(taker)


def middle(t):   # where the one who throws is
    i = min(range(len(one)), key=lambda k: abs(one[k][0] - t))
    v = one[i][1].translation
    return (v.x, v.y)


# how far round him the victim is (degrees, 90: straight ahead), going on past 180
last = None
way = []
for t, pose in two:
    m = middle(t)
    a = math.degrees(math.atan2(pose.translation.y + APART - m[1], pose.translation.x - m[0]))
    while last is not None and a - last > 180: a -= 360
    while last is not None and a - last < -180: a += 360
    way.append((t, a))
    last = a


def turn_at(t):
    a = min(way, key=lambda w: abs(w[0] - t))[1]
    return smooth(*FLUNG, t) * (90.0 - a)


def about(degrees, q):
    return unreal.MathLibrary.compose_rotators(q.rotator(), unreal.Rotator(roll=0, pitch=0, yaw=degrees)).quaternion()


places, turns = [], []
for t, pose in two:
    m = middle(t)
    x, y = turned((pose.translation.x - m[0], pose.translation.y + APART - m[1]), turn_at(t))
    places.append(unreal.Vector(x + m[0], y + m[1] - APART, pose.translation.z))
    turns.append(about(turn_at(t), pose.rotation))
ok = write(taker, places, turns)
ok = write(giver, [p.translation for _, p in one], [about(turn_at(t) * (1 - smooth(*UP, t)), p.rotation) for t, p in one]) and ok
for path in (INTO, INTO + 'ed'):
    assets.save_asset(path, only_if_is_dirty=False)
end = lib.get_bone_pose_for_time(taker, 'root', taker.get_play_length(), False).translation
unreal.log_warning(f'[SD] {"made" if ok else "FAILED"}: turned by {turn_at(9):.0f} in the end, the victim ends at {end.x:.0f}, {end.y:.0f}')
