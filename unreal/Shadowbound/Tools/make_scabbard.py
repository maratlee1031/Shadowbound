# Makes SHURA's scabbard, SM_KatanaSaya beside his short katana, in the sword's own space: the sword is in it when both
# are at the same place. A flat round tube along the blade's curve: black lacquer, a dark steel mouth and end, a red cord.
# Also lets his body play the quick draw's clips (the Oni Samurai pack's).
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_scabbard.py -unattended -nullrhi
import math
import os
import unreal

FOLDER = '/Game/ParagonKwang/Characters/Heroes/Kwang/SD'
NAME = 'SM_KatanaSaya'
MOUTH, END = 23.5, 95.0          # cm along the sword: just past its guard, and past its tip
CORD = (31.0, 38.0)
ROUND = 20                       # points round it


def middle(x):                   # the blade's middle line rises to the tip
    return 0.8 + 0.00140 * max(0.0, x - 24.0) ** 2


def half(x):                     # half its width (across the flat, along the blade's height)
    end = min(1.0, max(0.0, (END - x) / 3.0))
    taper = 1.0 - 0.12 * (x - MOUTH) / (END - MOUTH)
    round_end = math.sqrt(max(0.0, 1.0 - (1.0 - end) ** 2)) if end < 1.0 else 1.0
    ring = 0.22 if x < MOUTH + 2.2 or x > END - 6.0 else 0.0
    cord = 0.28 + 0.10 * math.cos((x - CORD[0]) * 2 * math.pi / 0.875) if CORD[0] <= x <= CORD[1] else 0.0
    return (1.45 * taper + ring + cord) * round_end, (2.55 * taper + ring + cord) * round_end


xs = [MOUTH + 0.01]
while xs[-1] < END:
    xs.append(min(END, xs[-1] + (0.22 if CORD[0] - 0.5 < xs[-1] < CORD[1] + 0.5 or xs[-1] > END - 6.5 or xs[-1] < MOUTH + 3 else 2.0)))
lines, faces = ['o saya'], {'Lacquer': [], 'Steel': [], 'Cord': []}
for x in xs:
    w, h = half(x)
    for k in range(ROUND):
        a = 2 * math.pi * k / ROUND
        lines.append('v %.4f %.4f %.4f' % (x, w * math.cos(a), middle(x) + h * math.sin(a)))
for i, x in enumerate(xs):
    for k in range(ROUND):
        lines.append('vt %.4f %.4f' % (k / ROUND, x / 20.0))
        a = 2 * math.pi * k / ROUND
        w, h = half(x)
        n = (0.0, math.cos(a) / max(w, 0.1), math.sin(a) / max(h, 0.1))
        s = math.sqrt(n[1] ** 2 + n[2] ** 2)
        lines.append('vn %.4f %.4f %.4f' % (0.0 if x < END - 1 else 0.7, n[1] / s, n[2] / s))
for i in range(len(xs) - 1):
    mid = (xs[i] + xs[i + 1]) / 2
    part = 'Cord' if CORD[0] <= mid <= CORD[1] else 'Steel' if mid < MOUTH + 2.2 or mid > END - 6.0 else 'Lacquer'
    for k in range(ROUND):
        a, b = i * ROUND + k + 1, i * ROUND + (k + 1) % ROUND + 1
        c, d = b + ROUND, a + ROUND
        faces[part].append('f ' + ' '.join('%d/%d/%d' % (q, q, q) for q in (a, b, c, d)))
lines.append('v %.4f 0 %.4f' % (MOUTH, middle(MOUTH))); lines.append('vt 0 0'); lines.append('vn -1 0 0')
last = len(xs) * ROUND + 1
for k in range(ROUND):
    faces['Steel'].append('f %d/%d/%d %d/%d/%d %d/%d/%d' % ((last,) * 3 + ((k + 1) % ROUND + 1,) * 3 + (k + 1,) * 3))
folder = os.path.join(unreal.Paths.project_intermediate_dir(), 'SD')
os.makedirs(folder, exist_ok=True)
path = os.path.abspath(os.path.join(folder, NAME + '.obj'))
with open(path, 'w') as f:
    f.write('\n'.join(lines) + '\n')
    for part, all_of in faces.items():
        f.write('usemtl %s\n%s\n' % (part, '\n'.join(all_of)))

task = unreal.AssetImportTask()
for key, value in dict(filename=path, destination_path=FOLDER, destination_name=NAME, automated=True, replace_existing=True, save=False).items():
    task.set_editor_property(key, value)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
unreal.log_warning('[SD] imported %s' % [str(p) for p in task.get_editor_property('imported_object_paths')])
mesh = unreal.load_asset(FOLDER + '/' + NAME)

ME = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
slots = []
for slot in mesh.get_editor_property('static_materials'):
    slots.append(str(slot.material_slot_name))
for i, name in enumerate(slots):
    look = {'Lacquer': ((0.006, 0.005, 0.006), 0.16, 0.0), 'Steel': ((0.10, 0.095, 0.09), 0.32, 1.0), 'Cord': ((0.16, 0.012, 0.014), 0.75, 0.0)}
    kind = next((k for k in look if k.lower() in name.lower()), None)
    if not kind:
        unreal.log_warning('[SD] a slot of no kind: ' + name)
        continue
    asset = '/Game/SD/Materials/M_Saya' + kind
    m = unreal.load_asset(asset) if unreal.EditorAssetLibrary.does_asset_exist(asset) else tools.create_asset('M_Saya' + kind, '/Game/SD/Materials', unreal.Material, unreal.MaterialFactoryNew())
    ME.delete_all_material_expressions(m)
    colour, rough, metal = look[kind]
    c = ME.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 0)
    c.set_editor_property('constant', unreal.LinearColor(*colour, 1.0))
    ME.connect_material_property(c, '', unreal.MaterialProperty.MP_BASE_COLOR)
    for value, pin, y in ((rough, unreal.MaterialProperty.MP_ROUGHNESS, 200), (metal, unreal.MaterialProperty.MP_METALLIC, 300)):
        e = ME.create_material_expression(m, unreal.MaterialExpressionConstant, -300, y)
        e.set_editor_property('r', value)
        ME.connect_material_property(e, '', pin)
    ME.recompile_material(m)
    unreal.EditorAssetLibrary.save_loaded_asset(m, only_if_is_dirty=False)
    mesh.set_material(i, m)
unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
b = mesh.get_bounding_box()
unreal.log_warning('[SD] %s slots %s from %s to %s' % (NAME, slots, b.min.to_tuple(), b.max.to_tuple()))

# where it hangs on the hips' bone (its x is up, y ahead, z to the right): the mouth ahead of the left hip, the end behind it
body = unreal.load_asset('/Game/ParagonKwang/Characters/Heroes/Kwang/Meshes/Kwang_Skeleton')
clips = unreal.load_asset('/Game/Oni_Samurai/Meshes/SK_Oni_Samurai_Skeleton')
unreal.SDEditorTools.fit_body_to_clips(body, clips)
unreal.EditorAssetLibrary.save_loaded_asset(body, only_if_is_dirty=False)
left, ahead, up = 20.0, 12.0, 2.0
x = unreal.Vector(0.22, -0.86, -0.42).normal()
def local(v): return unreal.Vector(v.z, v.y, -v.x)
turn = unreal.MathLibrary.make_rot_from_xz(local(x), local(unreal.Vector(0.0, 0.0, -1.0)))
at = local(unreal.Vector(left, ahead, up)) - local(x) * (MOUTH * 1.2)
unreal.log_warning('[SD] pelvis: "loc": [%.1f, %.1f, %.1f], "rot": [%.1f, %.1f, %.1f]' % (at.x, at.y, at.z, turn.pitch, turn.yaw, turn.roll))
