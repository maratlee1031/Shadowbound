# Makes the two clips a body knocked off its feet flies in (kombat.json, "juggle"), for each character's
# skeleton: Flight_U, face up, and Flight_Down, face down:
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=<full path of this file> -unattended -nullrhi
# then measure it (measure_clips.py with SD_MEASURE_PACK=/Game/Orientalism_Dual_Blade_Anim_Set/Animation/Extra)
# and run make_kombat_clips.py.
#
# Each starts from a bounce clip of the dual-blade pack and bends it further, the way MK's bodies bend: an
# upside-down U on the way up (face up: the back arched, the legs hanging; face down: folded over the
# blow), a U on the way down (face up: the thighs drawn in, the knees bent, the chest curled over them;
# face down: the back arched, the feet up behind it), and the legs slap down a moment after the hips. Face
# up, the arms trail like the legs: hanging on the way up, thrown up on the way down.
import math
import unreal

PACK = '/Game/Orientalism_Dual_Blade_Anim_Set/Animation'
TARGETS = {   # folder -> skeleton (a skeleton, or a mesh that has it)
    '/Game/Frank_Fighting_Set3/Animations/Extra': '/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes',
    '/Game/Orientalism_Dual_Blade_Anim_Set/Animation/Extra': '/Game/Orientalism_Dual_Blade_Anim_Set/Animation/Skeleton/UE4_Mannequin_Skeleton',
}
PARENT = {'pelvis': 'root', 'spine_01': 'pelvis', 'spine_02': 'spine_01', 'spine_03': 'spine_02',
          'thigh_l': 'pelvis', 'calf_l': 'thigh_l', 'thigh_r': 'pelvis', 'calf_r': 'thigh_r'}
ARM = ('clavicle', 'upperarm', 'lowerarm', 'hand')
# degrees each bone turns against the one above it, about the body's own left-right axis: + lifts the
# thigh to the chest; - bends the knee, curls the back forward
BONES = ('spine_01', 'spine_02', 'spine_03', 'thigh_l', 'thigh_r', 'calf_l', 'calf_r')
# `rise`: the bend on the way up, coming in and going out at the `rising` times (s); `fall`: the one on the
# way down, coming in at the `falling` times, until the hips touch the floor at `lands`
# `hang`, `raise`: how far (0..1) each arm is swung over to hanging straight down, and to pointing up (the
# face-up clip lets the left one hang by itself)
SHAPES = {
    'Flight_U': {
        'source': 'ANIM_down_bound_up_high',
        'rise': (6, 7, 7, -14, -8, -6, 0), 'rising': (0.08, 0.2, 0.28, 0.5),
        'fall': (-8, -8, -6, 24, 14, -20, -34), 'falling': (0.42, 0.66),
        'lands': 0.755, 'hang': {'l': 0.2, 'r': 0.75}, 'raise': {'l': 0.75, 'r': 0.6},
    },
    'Flight_Down': {
        'source': 'ANIM_down_bound_down_high',
        'rise': (-5, -6, -5, 8, 14, -14, -8), 'rising': (0.06, 0.16, 0.3, 0.5),
        'fall': (5, 5, 4, -6, -3, -34, -22), 'falling': (0.45, 0.68),
        'lands': 0.8, 'hang': {'l': 0.0, 'r': 0.0}, 'raise': {'l': 0.0, 'r': 0.0},
    },
}


def smooth(a, b, t):
    u = min(1.0, max(0.0, (t - a) / (b - a)))
    return u * u * (3 - 2 * u)


def rising(shape, t):
    a, b, c, d = shape['rising']
    return smooth(a, b, t) * (1 - smooth(c, d, t))


def falling(shape, t):
    if t <= shape['lands']:
        return smooth(*shape['falling'], t)
    return 1 - min(1.0, (t - shape['lands']) / 0.2) ** 2   # the legs fall, faster and faster


def hang(t):
    return smooth(0.08, 0.2, t) * (1 - smooth(0.36, 0.58, t))


def lift(shape, t):
    return smooth(0.5, 0.72, t) if t <= shape['lands'] else 1 - min(1.0, (t - shape['lands']) / 0.15) ** 2


def mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def inv(q):
    return (-q[0], -q[1], -q[2], q[3])


def about(axis, degrees):
    h = math.radians(degrees) / 2
    return (axis[0] * math.sin(h), axis[1] * math.sin(h), axis[2] * math.sin(h), math.cos(h))


def turn(q, v):
    x, y, z, _ = mul(mul(q, (v[0], v[1], v[2], 0.0)), inv(q))
    return (x, y, z)


def towards(v, goal, share):
    """the turn that takes direction `v` part of the way to `goal`"""
    n, m = (math.sqrt(sum(c * c for c in x)) for x in (v, goal))
    a, b = [c / n for c in v], [c / m for c in goal]
    axis = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
    size = math.sqrt(sum(c * c for c in axis))
    if size < 1e-4:
        return (0.0, 0.0, 0.0, 1.0)
    angle = math.degrees(math.atan2(size, sum(p * q for p, q in zip(a, b))))
    return about([c / size for c in axis], angle * share)


def bend(anim, shape):
    rise, fall = dict(zip(BONES, shape['rise'])), dict(zip(BONES, shape['fall']))
    lib = unreal.AnimationLibrary
    frames = lib.get_num_frames(anim)
    length = anim.get_play_length()
    keys = {b: ([], [], []) for b in [*BONES, 'upperarm_l', 'upperarm_r']}
    for i in range(frames + 1):
        t = length * i / frames
        local = {b: lib.get_bone_pose_for_time(anim, b, t, False) for b in ['root', *PARENT, *(f'{a}_{s}' for a in ARM for s in 'lr')]}
        quat = {b: (x.rotation.x, x.rotation.y, x.rotation.z, x.rotation.w) for b, x in local.items()}
        whole = {'root': quat['root']}   # in the mesh's space
        for b, p in PARENT.items():
            whole[b] = mul(whole[p], quat[b])
        # the body's left-right axis: the thighs sit on either side of the hips
        l, r = local['thigh_l'].translation, local['thigh_r'].translation
        v = turn(whole['pelvis'], (l.x - r.x, l.y - r.y, l.z - r.z))
        n = math.sqrt(sum(c * c for c in v))
        axis = tuple(c / n for c in v)
        total = {'root': 0.0, 'pelvis': 0.0}
        for b, p in PARENT.items():
            if b == 'pelvis':
                continue
            total[b] = total[p] + rise[b] * rising(shape, t) + fall[b] * falling(shape, t)
            above = mul(about(axis, total[p]), whole[p])
            q = mul(inv(above), mul(about(axis, total[b]), whole[b]))
            keys[b][0].append(local[b].translation)
            keys[b][1].append(unreal.Quat(*q))
            keys[b][2].append(local[b].scale3d)
        chest = mul(about(axis, total['spine_03']), whole['spine_03'])
        for s, side in (('l', 1), ('r', -1)):
            clavicle, upper, lower, hand = (f'{a}_{s}' for a in ARM)
            shoulder = mul(chest, quat[clavicle])
            arm = mul(shoulder, quat[upper])
            elbow, wrist = local[lower].translation, local[hand].translation
            w = turn(quat[lower], (wrist.x, wrist.y, wrist.z))
            reach = turn(arm, (elbow.x + w[0], elbow.y + w[1], elbow.z + w[2]))   # from the shoulder to the hand
            swing = towards(reach, (0.45 * side, 0.2, -1.0), shape['hang'][s] * hang(t))
            reach = turn(swing, reach)
            swing = mul(towards(reach, (0.5 * side, -0.1, 1.0), shape['raise'][s] * lift(shape, t)), swing)
            q = mul(inv(shoulder), mul(swing, arm))
            keys[upper][0].append(local[upper].translation)
            keys[upper][1].append(unreal.Quat(*q))
            keys[upper][2].append(local[upper].scale3d)
    control = anim.controller
    control.open_bracket('Bend the flight')
    ok = all(control.set_bone_track_keys(b, *k) for b, k in keys.items())
    control.close_bracket()
    return ok


def make(folder, name, source, shape=None):
    """a copy of a clip of the dual-blade pack on the folder's skeleton, bent into `shape`"""
    path = f'{folder}/{name}'
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    clip = unreal.EditorAssetLibrary.duplicate_asset(f'{PACK}/{source}', path)
    target = unreal.load_asset(TARGETS[folder])
    if not isinstance(target, unreal.Skeleton):
        target = target.get_editor_property('skeleton')
    same = clip and clip.get_editor_property('skeleton') == target
    done = clip and (same or unreal.SDEditorTools.replace_anim_skeleton(clip, target)) and (shape is None or bend(clip, shape))
    if done:
        unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f'[SD] {path}: {"made" if done else "FAILED"}')


for folder in TARGETS:
    for name, shape in SHAPES.items():
        make(folder, name, shape['source'], shape)
