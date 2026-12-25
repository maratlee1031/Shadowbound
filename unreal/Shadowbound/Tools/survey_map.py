"""Says what a map holds that helps to find a place to film in it (SDPlaceStage.cpp): its cameras, player starts, lights,
mist, volumes, and where its things stand thickest. SD_MAPS: the maps, by ;. Changes nothing. Run it with -run=pythonscript."""
import os
import unreal
from collections import Counter

for path in os.environ['SD_MAPS'].split(';'):
    unreal.EditorLoadingAndSavingUtils.load_map(path)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    kinds = Counter(a.get_class().get_name() for a in actors)
    unreal.log(f'[SD] == {path}: {len(actors)} actors, ' + ', '.join(f'{k} {n}' for k, n in kinds.most_common(14)))
    where = Counter()
    for a in actors:
        k, p, r = a.get_class().get_name(), a.get_actor_location(), a.get_actor_rotation()
        if 'Camera' in k or 'PlayerStart' in k or 'Sky' in k or 'Fog' in k or 'Directional' in k or 'PostProcess' in k:
            more = ''
            if 'PostProcess' in k:
                s = a.get_editor_property('settings')
                more = f" unbound {a.get_editor_property('unbound')} bias {s.get_editor_property('auto_exposure_bias'):.2f} min {s.get_editor_property('auto_exposure_min_brightness'):.2f} max {s.get_editor_property('auto_exposure_max_brightness'):.2f}"
            if 'Directional' in k:
                more = f" lux {a.light_component.get_editor_property('intensity'):.2f}"
            if 'Camera' in k and hasattr(a, 'get_cine_camera_component'):
                more = f" lens {a.get_cine_camera_component().get_editor_property('current_focal_length'):.0f}"
            unreal.log(f'[SD] {k} {a.get_actor_label()} at {p.x:.0f} {p.y:.0f} {p.z:.0f} pitch {r.pitch:.0f} yaw {r.yaw:.0f}{more}')
        where[(round(p.x / 1000), round(p.y / 1000))] += 1
    unreal.log('[SD] thickest (x, y in 10 m): ' + ', '.join(f'{c[0]},{c[1]}: {n}' for c, n in where.most_common(14)))
    levels = unreal.EditorLevelUtils.get_levels(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world())
    unreal.log('[SD] levels: ' + ', '.join(l.get_outermost().get_name() for l in levels))
