# Measures animation clips for the combat core's frame data. Run headless:
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/measure_clips.py -unattended -nullrhi
# env SD_MEASURE_PACK: content folder to measure (default /Game/Unleashed_Boxer)
# Writes Saved/clip_measure.json: per clip its length, and every 1/60 s the component-space
# position (cm) of root, pelvis, both hands, both feet and the head.
import json, os
import unreal

PACK = os.environ.get('SD_MEASURE_PACK', '/Game/Unleashed_Boxer')
OUT = os.path.join(unreal.Paths.project_saved_dir(), 'clip_measure.json')
CHAINS = {
    'pelvis': ['root', 'pelvis'],
    'head': ['root', 'pelvis', 'spine_01', 'spine_02', 'spine_03', 'neck_01', 'head'],
    'hand_r': ['root', 'pelvis', 'spine_01', 'spine_02', 'spine_03', 'clavicle_r', 'upperarm_r', 'lowerarm_r', 'hand_r'],
    'hand_l': ['root', 'pelvis', 'spine_01', 'spine_02', 'spine_03', 'clavicle_l', 'upperarm_l', 'lowerarm_l', 'hand_l'],
    'foot_r': ['root', 'pelvis', 'thigh_r', 'calf_r', 'foot_r'],
    'foot_l': ['root', 'pelvis', 'thigh_l', 'calf_l', 'foot_l'],
    'root': ['root'],
}
# blade tips, for packs whose skeleton carries the blades' trail sockets (the dual-blade pack): the
# socket's offset in its hand bone's space
TIPS = {}
lib = unreal.AnimationLibrary

def pose(anim, bone, t):
    return lib.get_bone_pose_for_time(anim, bone, t, False)

def world(anim, chain, t, offset=None):
    xf = unreal.Transform()
    for b in chain:            # child * parent, walking down from the root
        xf = unreal.MathLibrary.compose_transforms(pose(anim, b, t), xf)
    v = xf.transform_location(offset) if offset is not None else xf.translation
    return [round(v.x, 1), round(v.y, 1), round(v.z, 1)]

MESH = os.environ.get('SD_MEASURE_TIPS_MESH', '')   # a skeletal mesh with Trail_Start (hand_r) / Trail_Start2 (hand_l)
if MESH:
    m = unreal.load_asset(MESH)
    for i in range(m.num_sockets()):
        s = m.get_socket_by_index(i)
        name = str(s.socket_name)
        if name in ('Trail_Start', 'Trail_Start2'):
            TIPS['blade_r' if name == 'Trail_Start' else 'blade_l'] = (CHAINS['hand_r' if str(s.bone_name) == 'hand_r' else 'hand_l'], s.relative_location)
TIP = os.environ.get('SD_MEASURE_TIP', '')   # or the blade's tip itself, in the right hand's space: "x,y,z"
if TIP:
    TIPS['blade_r'] = (CHAINS['hand_r'], unreal.Vector(*(float(v) for v in TIP.split(','))))
SKIP = [s for s in os.environ.get('SD_MEASURE_SKIP', '').split(',') if s]   # parts of names to leave out

ar = unreal.AssetRegistryHelpers.get_asset_registry()
ar.search_all_assets(True)
flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'AnimSequence')],
                      package_paths=[PACK], recursive_paths=True)
out = {}
if os.path.exists(OUT):   # several packs go into one file
    with open(OUT, encoding='utf-8') as f:
        out = json.load(f)
for a in ar.get_assets(flt):
    if str(a.asset_name).endswith('_iP') or 'Aim_Offset' in str(a.asset_name) or 'leaning_poses' in str(a.asset_name):
        continue   # in-place copies and pose sheets
    if any(s in str(a.asset_name) for s in SKIP):
        continue
    anim = unreal.load_asset(str(a.package_name))
    if anim is None:
        continue
    length = anim.get_play_length()
    n = int(length * 60) + 1
    samples = {k: [world(anim, ch, min(i / 60.0, length)) for i in range(n)] for k, ch in CHAINS.items()}
    for k, (ch, off) in TIPS.items():
        samples[k] = [world(anim, ch, min(i / 60.0, length), off) for i in range(n)]
    skel = anim.get_editor_property('skeleton')
    out[str(a.asset_name)] = {'path': str(a.package_name), 'length': round(length, 4),
                              'skeleton': skel.get_path_name() if skel else '', 'at60': samples}
with open(OUT, 'w', encoding='utf-8') as f:
    json.dump(out, f)
unreal.log(f'[SD] measured {len(out)} clips -> {OUT}')
