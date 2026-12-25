"""What lights a map: its fogs, sky lights, suns, skies and strongest looks. SD_MAPS=<map>;<map>. Run it with the editor's -run=pythonscript."""
import os
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for path in os.environ['SD_MAPS'].split(';'):
    levels.load_level(path)
    for a in actors.get_all_level_actors():
        for c in a.get_components_by_class(unreal.SceneComponent):
            show = {unreal.ExponentialHeightFogComponent: ('fog_density', 'fog_height_falloff', 'start_distance', 'enable_volumetric_fog', 'fog_max_opacity'),
                    unreal.SkyLightComponent: ('intensity', 'source_type', 'real_time_capture', 'affects_world'),
                    unreal.DirectionalLightComponent: ('intensity', 'atmosphere_sun_light', 'atmosphere_sun_light_index', 'cast_shadows'),
                    unreal.SkyAtmosphereComponent: (), unreal.VolumetricCloudComponent: ()}.get(type(c))
            if show is not None:
                unreal.log('[SD] %s %s %s level %s z %.0f visible %s %s' % (path.split('/')[-1], a.get_name(), type(c).__name__, a.get_outer().get_outer().get_name(), a.get_actor_location().z, c.is_visible(), ' '.join('%s=%s' % (p, c.get_editor_property(p)) for p in show)))
    for a in actors.get_all_level_actors():
        if isinstance(a, unreal.PostProcessVolume):
            s = a.get_editor_property('settings')
            unreal.log('[SD] %s volume %s level %s unbound %s priority %s enabled %s gi %s %s' % (path.split('/')[-1], a.get_name(), a.get_outer().get_outer().get_name(),
                a.get_editor_property('unbound'), a.get_editor_property('priority'), a.get_editor_property('enabled'),
                s.get_editor_property('override_dynamic_global_illumination_method'), s.get_editor_property('dynamic_global_illumination_method')))
