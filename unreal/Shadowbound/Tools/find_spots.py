"""Looks in a map for ground that is flat and open enough to film on (SDPlaceStage.cpp): SD_SPOTS = map|x0,x1,y0,y1,z0,z1|step
(cm), several by ;. Says for the best ones how far one sees from there, all round, 1 m up, every 30 degrees from yaw 0.
Changes nothing. Run it with -run=pythonscript."""
import math
import os
import unreal

R = 250.0   # so far round the spot nothing may stand
DIRS = [(math.cos(math.radians(a)), math.sin(math.radians(a))) for a in range(0, 360, 30)]


def hit(world, a, b):
    h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(*a), unreal.Vector(*b), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [],
                                               unreal.DrawDebugTrace.NONE, True)
    return h.to_tuple() if h else None


for job in os.environ['SD_SPOTS'].split(';'):
    path, box, step = job.split('|')
    x0, x1, y0, y1, z0, z1 = (float(v) for v in box.split(','))
    step = float(step)
    unreal.EditorLoadingAndSavingUtils.load_map(path)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    floors = {}
    nx, ny = int((x1 - x0) / step) + 1, int((y1 - y0) / step) + 1
    for i in range(nx):
        for j in range(ny):
            x, y, top = x0 + i * step, y0 + j * step, z1
            for _ in range(5):
                h = hit(world, (x, y, top), (x, y, z0))
                if not h or not h[0]:
                    break
                p, n = h[4], h[6]
                if n.z > 0.93 and not (hit(world, (x, y, p.z + 15), (x, y, p.z + 260)) or (0,))[0]:
                    floors.setdefault((i, j), []).append(p.z)
                top = p.z - 25
                if top <= z0:
                    break
    found = []
    for (i, j), zs in floors.items():
        for z in zs:
            x, y = x0 + i * step, y0 + j * step
            even = sum(1 for a in range(-2, 3) for b in range(-2, 3) if any(abs(q - z) < 14 for q in floors.get((i + a, j + b), [])))
            if even < 20:
                continue
            see = []
            for dx, dy in DIRS:
                h = hit(world, (x, y, z + 100), (x + dx * 4000, y + dy * 4000, z + 100))
                see.append(h[3] if h and h[0] else 4000.0)
            if min(see) >= R:
                found.append((even * 60 + min(see) + sum(min(s, 1500) for s in see) / 12, x, y, z, see))
    found.sort(reverse=True)
    unreal.log(f'[SD] == {path}: {len(floors)} of {nx * ny} have ground, {len(found)} open and flat')
    shown = []
    for score, x, y, z, see in found:
        if all(math.dist((x, y), q) > 450 for q in shown):
            shown.append((x, y))
            unreal.log(f'[SD] {x:.0f},{y:.0f},{z:.0f} score {score:.0f} sees ' + ' '.join(f'{s / 100:.0f}' for s in see))
        if len(shown) >= 16:
            break
