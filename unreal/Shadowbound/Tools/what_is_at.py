# What stands at some spots of a map, by the boxes round its meshes: SD_AT=<map>|x,y;x,y..., several maps with "||" between them
import os
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for job in os.environ['SD_AT'].split('||'):
    path, spots = job.split('|')
    levels.load_level(path)
    boxes = []
    for a in actors.get_all_level_actors():
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if not c.static_mesh:
                continue
            o, e, _ = unreal.SystemLibrary.get_component_bounds(c)
            boxes.append((c.static_mesh.get_name() + '=' + a.get_name(), o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z))
    unreal.log('[SD] ' + path)
    for s in spots.split(';'):
        x, y = map(float, s.split(','))
        here = sorted((b for b in boxes if b[1] <= x <= b[2] and b[3] <= y <= b[4]), key=lambda b: b[6])
        unreal.log('[SD]  %.0f,%.0f: ' % (x, y) + ', '.join('%s %.0f..%.0f' % (b[0].replace('SM_', ''), b[5], b[6]) for b in here[:16]))
