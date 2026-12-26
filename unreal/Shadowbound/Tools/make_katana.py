# Makes SHURA's sword, SM_ShuraKatana in /Game/SD/Shura: modelled here from numbers, nobody else's mesh in it. Along x (cm):
# the pommel at -18.4, the grip, the guard at 19, the blade to its point at 91.5; the edge looks down (-z), y is across.
# The blade's middle line is the scabbard's (make_scabbard.py), so it goes in. Its look: M_Katana, make_weapon_materials.py.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_katana.py -unattended -nullrhi
import math
import os
import unreal

FOLDER, NAME = '/Game/SD/Shura', 'SM_ShuraKatana'
GRIP = 0.63                      # the grip's middle (z)
points, normals, faces = [], [], []


def add(p, n):
    points.append(p)
    size = math.sqrt(sum(q * q for q in n)) or 1.0
    normals.append(tuple(q / size for q in n))
    return len(points)


def skin(rings, flat=False, closed=True):    # rings of points along x, joined; flat: each side keeps its own edge
    count = len(rings[0])
    sides = range(count if closed else count - 1)
    if flat:
        for a, b in zip(rings, rings[1:]):
            for k in sides:
                q = [a[k], a[(k + 1) % count], b[(k + 1) % count], b[k]]
                u = [q[1][i] - q[0][i] + q[2][i] - q[3][i] for i in range(3)]
                v = [q[3][i] - q[0][i] + q[2][i] - q[1][i] for i in range(3)]
                n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
                if sum(c * c for c in n) > 1e-12:
                    m = [sum(p[1] for p in a) / count, sum(p[2] for p in a) / count]
                    out = 1.0 if n[1] * (q[0][1] + q[1][1] - 2 * m[0]) + n[2] * (q[0][2] + q[1][2] - 2 * m[1]) >= 0 else -1.0
                    faces.append([add(p, tuple(out * c for c in n)) for p in q])
        return
    index = []
    for i, ring in enumerate(rings):
        row = []
        for k, p in enumerate(ring):
            a, b = rings[max(0, i - 1)][k], rings[min(len(rings) - 1, i + 1)][k]
            c, d = ring[k - 1], ring[(k + 1) % count]
            u, v = [d[j] - c[j] for j in range(3)], [b[j] - a[j] for j in range(3)]
            n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            row.append(add(p, n))
        index.append(row)
    for a, b in zip(index, index[1:]):
        for k in sides:
            faces.append([a[k], a[(k + 1) % count], b[(k + 1) % count], b[k]])


def cap(ring, way):
    m = tuple(sum(p[i] for p in ring) / len(ring) for i in range(3))
    c = add(m, (way, 0, 0))
    row = [add(p, (way, 0, 0)) for p in ring]
    for k in range(len(row)):
        faces.append([c, row[k], row[(k + 1) % len(row)]])


def middle(x): return 0.8 + 0.00140 * max(0.0, x - 24.0) ** 2


def edges(x):                    # the cutting edge and the back of the blade
    half = 1.58 - 0.36 * (x - 20.0) / 71.5
    top, low = middle(x) + half, middle(x) - half
    if x > 86.3:                 # the point: the edge sweeps up to the back
        t = min(1.0, (x - 86.3) / 5.2)
        low += (top - low) * (1.0 - math.sqrt(max(0.0, 1.0 - t ** 2.2)))
    return low, top


def blade(x, thick=0.36, more=0.0):
    low, top = edges(x)
    low, top = low - more, top + more
    tall = top - low
    t = thick * min(1.0, tall / 2.0)
    return [(x, y, low + tall * v) for y, v in ((0, 0), (t * 0.93, 0.36), (t, 0.64), (t * 0.72, 0.965), (0, 1), (-t * 0.72, 0.965), (-t, 0.64), (-t * 0.93, 0.36))]


xs = [20.0 + 1.3 * i for i in range(51)] + [86.8 + 0.35 * i for i in range(13)] + [91.25, 91.42, 91.5]
skin([blade(x) for x in xs], flat=True)
collar = [blade(x, 0.50, 0.10) for x in (19.7, 22.6)]
skin(collar, flat=True)
cap(collar[-1], 1.0)


def oval(x, y, z, n=40, at=GRIP): return [(x, y * math.cos(2 * math.pi * k / n), at + z * math.sin(2 * math.pi * k / n)) for k in range(n)]


def guard(x, r):                 # four soft lobes, a little taller than wide
    ring = []
    for k in range(64):
        a = 2 * math.pi * k / 64
        s = r * (1.0 + 0.055 * math.cos(4 * a) - 0.02 * math.cos(8 * a))
        ring.append((x, 0.93 * s * math.cos(a), GRIP + 1.05 * s * math.sin(a)))
    return ring


R = 4.25
face = [guard(x, r) for x, r in ((18.95, 1.4), (18.95, R - 0.55), (18.80, R - 0.42), (18.74, R - 0.2), (18.84, R - 0.03), (19.05, R), (19.35, R), (19.56, R - 0.03),
                                 (19.66, R - 0.2), (19.60, R - 0.42), (19.45, R - 0.55), (19.45, 1.4))]
skin(face)
for x in (18.72, 19.50):         # a thin washer on either side of it
    w = [oval(x, 1.5, 2.45), oval(x + 0.2, 1.5, 2.45)]
    skin(w)
    cap(w[0], -1.0)
    cap(w[1], 1.0)


def waist(x): return 1.0 - 0.07 * math.sin(math.pi * min(1.0, max(0.0, (x + 16.4) / 33.0)))


def grip(x, n=72):               # the cord crossed over it, standing out of the ray skin between
    ring = []
    for k in range(n):
        a = 2 * math.pi * k / n
        y, z = 1.05 * math.cos(a), 1.98 * math.sin(a)
        d = abs((x / 3.2) % 1.0 * 2.0 - 1.0)
        window = 0.94 - d - abs(z) / 2.0 * 1.15
        cord = 1.0 - min(1.0, max(0.0, window / 0.10)) if abs(math.cos(a)) > 0.35 else 1.0
        round_ = 0.10 + 0.13 * cord
        s = waist(x)
        ring.append((x, y * s + round_ * math.cos(a), GRIP + z * s + round_ * math.sin(a)))
    return ring


skin([grip(-16.4 + 33.0 * i / 165) for i in range(166)])
for part in (((16.5, 1.30, 2.22), (16.6, 1.38, 2.30), (18.6, 1.42, 2.36), (18.75, 1.34, 2.28)),                       # the collar under the guard
             ((-16.2, 1.28, 2.2), (-16.3, 1.40, 2.34), (-17.4, 1.36, 2.28), (-18.0, 1.10, 1.95), (-18.3, 0.65, 1.3), (-18.4, 0.05, 0.1))):   # the pommel
    skin([oval(*p) for p in part])

lines = ['v %.4f %.4f %.4f' % p for p in points] + ['vt %.4f %.4f' % (p[0] / 20.0, p[2] / 20.0) for p in points] + ['vn %.4f %.4f %.4f' % n for n in normals]
for q in faces:                  # each face turned to agree with its points' normals
    a, b, c = (points[i - 1] for i in q[:3])
    u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    m = [sum(normals[i - 1][k] for i in q) for k in range(3)]
    if sum(n[k] * m[k] for k in range(3)) < 0:
        q = q[::-1]
    lines.append('f ' + ' '.join('%d/%d/%d' % (i, i, i) for i in q))
if __name__ == '__main__':
    folder = os.path.join(unreal.Paths.project_intermediate_dir(), 'SD')
    os.makedirs(folder, exist_ok=True)
    path = os.path.abspath(os.path.join(folder, NAME + '.obj'))
    with open(path, 'w') as f:
        f.write('usemtl Katana\n' + '\n'.join(lines) + '\n')
    task = unreal.AssetImportTask()
    for key, value in dict(filename=path, destination_path=FOLDER, destination_name=NAME, automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = unreal.load_asset(FOLDER + '/' + NAME)
    mesh.set_material(0, unreal.load_asset('/Game/SD/Materials/M_Katana'))
    unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
    b = mesh.get_bounding_box()
    unreal.log_warning('[SD] %s from %s to %s, %d triangles' % (NAME, b.min.to_tuple(), b.max.to_tuple(), mesh.get_num_triangles(0)))
