# Where the meshes with these words in their names stand: SD_FIND=<map>|word,word|x0,x1,y0,y1
import os
import unreal

path, words, box = os.environ['SD_FIND'].split('|')
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(path)
x0, x1, y0, y1 = map(float, box.split(','))
for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    for c in a.get_components_by_class(unreal.MeshComponent):
        mesh = c.get_editor_property('static_mesh') if isinstance(c, unreal.StaticMeshComponent) else None
        name = mesh.get_name() if mesh else c.get_name()
        o, e, _ = unreal.SystemLibrary.get_component_bounds(c)
        if any(w in name.lower() for w in words.lower().split(',')) and x0 <= o.x <= x1 and y0 <= o.y <= y1:
            unreal.log('[SD] %s (%s): x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f' % (a.get_name(), name, o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z))
