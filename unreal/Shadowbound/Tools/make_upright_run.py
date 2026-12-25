# The story's run: the pack's (Frank_RPG_Katana_Unequip_Run), but the runner looks where it goes. There the trunk hangs so far over
# that the face looks at the ground: here the back is raised and the head held level; legs, hips and the arms' swing stay as they were.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=<this file> -unattended -nullrhi
import math
import unreal

SOURCE = '/Game/Frank_Fighting_Set3/Animations/Extra/Frank_RPG_Katana/Frank_RPG_Katana_Unequip_Run'
DEST = '/Game/Frank_Fighting_Set3/Animations/Extra/Acting/Run_On'
LEAN = 23.0     # how far the trunk hangs over, on average
ARMS = 0.35     # so much of that the arms are raised with it (all of it: a hand before the face)
GAZE = -4.0     # where the face looks: a little down
STILL = 0.75    # so much of the head's nodding and turning is taken out
SPINE = (('spine_01', .6), ('spine_02', .85), ('spine_03', 1.0))
Pose, Space = unreal.AnimPoseExtensions, unreal.AnimPoseSpaces


def mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def inv(q): return (-q[0], -q[1], -q[2], q[3])
def spin(q, v): return mul(mul(q, (*v, 0.0)), inv(q))[:3]
def about_x(deg): return (math.sin(math.radians(deg) / 2), 0.0, 0.0, math.cos(math.radians(deg) / 2))


def between(a, b, share):   # so much of the shortest turn from direction a to direction b
    c = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
    n = math.sqrt(sum(x * x for x in c))
    if n < 1e-6:
        return (0.0, 0.0, 0.0, 1.0)
    angle = math.atan2(n, sum(x * y for x, y in zip(a, b))) * share / 2
    return (*(x / n * math.sin(angle) for x in c), math.cos(angle))


def at(pose, bone):
    t = Pose.get_bone_pose(pose, bone, Space.WORLD)
    r, p = t.rotation, t.translation
    return (r.x, r.y, r.z, r.w), (p.x, p.y, p.z)


def lean_of(pose):
    a, b = at(pose, 'pelvis')[1], at(pose, 'neck_01')[1]
    return math.degrees(math.atan2(b[1] - a[1], b[2] - a[2]))


def pitch(g): return math.degrees(math.atan2(g[2], math.hypot(g[0], g[1])))
def yaw(g): return math.degrees(math.atan2(g[0], g[1]))


if unreal.EditorAssetLibrary.does_asset_exist(DEST):
    unreal.EditorAssetLibrary.delete_asset(DEST)
anim = unreal.EditorAssetLibrary.duplicate_asset(SOURCE, DEST)
options = unreal.AnimPoseEvaluationOptions()
options.set_editor_property('evaluation_type', unreal.AnimDataEvalType.RAW)
n = unreal.AnimationLibrary.get_num_frames(anim) + 1
poses = [Pose.get_anim_pose_at_frame(anim, i, options) for i in range(n)]
ref = Pose.get_reference_pose(anim.get_editor_property('target_skeleton') if hasattr(anim, 'target_skeleton') else unreal.load_asset('/Game/Frank_Fighting_Set3/Skeletal_Meshes/Frank_Fighting_Set3_SK_Meshes').get_editor_property('skeleton'))
own = spin(inv(at(ref, 'head')[0]), (0.0, 1.0, 0.0))      # the face, as the head's own bone has it
faces = [spin(at(p, 'head')[0], own) for p in poses]
leans = [lean_of(p) for p in poses]
raise_by = (sum(leans) / n - LEAN) * 1.2   # (the lowest of the back stays where it is)
unreal.log(f'[SD] {n} pictures; trunk over {min(leans):.0f}..{max(leans):.0f}, face up {min(map(pitch, faces)):.0f}..{max(map(pitch, faces)):.0f}, aside {min(map(yaw, faces)):.0f}..{max(map(yaw, faces)):.0f}; raised by {raise_by:.0f}')
keys = {b: [] for b in (*(b for b, _ in SPINE), 'neck_01', 'head', 'upperarm_l', 'upperarm_r')}
new = []
for p in poses:
    parent = at(p, 'pelvis')[0]
    for b, share in SPINE:
        q = mul(about_x(raise_by * share), at(p, b)[0])
        keys[b].append(mul(inv(parent), q))
        parent = q
    raised = about_x(raise_by)
    for side in 'lr':
        keys[f'upperarm_{side}'].append(mul(inv(mul(raised, at(p, f'clavicle_{side}')[0])), mul(about_x(raise_by * ARMS), at(p, f'upperarm_{side}')[0])))
    face = spin(mul(raised, at(p, 'head')[0]), own)
    up, aside = math.radians(GAZE + (1 - STILL) * (pitch(face) - raise_by - sum(map(pitch, faces)) / n)), math.radians((1 - STILL) * yaw(face))
    goal = (math.sin(aside) * math.cos(up), math.cos(aside) * math.cos(up), math.sin(up))
    for b, share in (('neck_01', .45), ('head', 1.0)):
        q = mul(between(face, goal, share), mul(raised, at(p, b)[0]))
        keys[b].append(mul(inv(parent), q))
        parent = q
    new.append(spin(parent, own))
control = anim.controller
control.open_bracket('Upright')
ok = True
for b, turns in keys.items():
    local = [Pose.get_bone_pose(p, b, Space.LOCAL) for p in poses]
    ok = control.set_bone_track_keys(b, [t.translation for t in local], [unreal.Quat(*q) for q in turns], [t.scale3d for t in local]) and ok
control.close_bracket()
unreal.EditorAssetLibrary.save_asset(DEST)
after = [Pose.get_anim_pose_at_frame(anim, i, options) for i in range(n)]
seen = [spin(at(p, 'head')[0], own) for p in after]
unreal.log(f'[SD] {DEST}: {"made" if ok else "FAILED"}, {anim.get_play_length():.2f} s; trunk over {min(map(lean_of, after)):.0f}..{max(map(lean_of, after)):.0f}, face up {min(map(pitch, seen)):.0f}..{max(map(pitch, seen)):.0f}, aside {min(map(yaw, seen)):.0f}..{max(map(yaw, seen)):.0f}')
