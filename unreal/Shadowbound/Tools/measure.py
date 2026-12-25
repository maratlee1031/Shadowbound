# How high the floor is and how far the walls are at some spots of a map, also of one whose meshes are not solid (nothing is
# saved): SD_MEASURE=<map>|x,y,z;x,y,z... (z: about breast height), several maps with "||" between them
import math
import os
import unreal

world_of = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for job in os.environ['SD_MEASURE'].split('||'):
    path, spots = job.split('|')
    levels.load_level(path)
    for a in actors.get_all_level_actors():
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            c.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
            c.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_BLOCK)
    w = world_of.get_editor_world()

    def hit(a, b):
        h = unreal.SystemLibrary.line_trace_single(w, a, b, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
        if not h:
            return None
        t = h.to_tuple()
        c = t[10]
        mesh = c.static_mesh.get_name() if isinstance(c, unreal.StaticMeshComponent) and c.static_mesh else (c.get_name() if c else '?')
        return t[4], mesh   # (where it was hit; what)

    unreal.log('[SD] ' + path)
    for s in spots.split(';'):
        x, y, z = map(float, s.split(','))
        down = hit(unreal.Vector(x, y, z), unreal.Vector(x, y, z - 1500))
        up = hit(unreal.Vector(x, y, z), unreal.Vector(x, y, z + 1500))
        around = []
        for a in range(0, 360, 45):
            h = hit(unreal.Vector(x, y, z), unreal.Vector(x + 3000 * math.cos(math.radians(a)), y + 3000 * math.sin(math.radians(a)), z))
            around.append('%d: %s' % (a, '%.0f %s' % (math.dist((x, y), (h[0].x, h[0].y)), h[1]) if h else 'open'))
        unreal.log('[SD]  %.0f,%.0f floor %s, above %s | %s' % (x, y, '%.1f %s' % (down[0].z, down[1]) if down else 'none', '%.0f' % up[0].z if up else 'open', ', '.join(around)))
