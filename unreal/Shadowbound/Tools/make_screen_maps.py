# Creates the menu screens' maps and gives each its GameMode. The maps stay empty: every screen
# spawns its own backdrop, characters and camera when it starts.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_screen_maps.py -unattended -nullrhi
import unreal

SCREENS = [
    ('/Game/SD/Maps/Title', '/Script/Shadowbound.SDTitleGameMode'),
    ('/Game/SD/Maps/Select', '/Script/Shadowbound.SDSelectGameMode'),
    ('/Game/SD/Maps/Result', '/Script/Shadowbound.SDResultGameMode'),
]

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
for path, mode in SCREENS:
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        les.load_level(path)
    else:
        les.new_level(path)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    game_mode = unreal.load_class(None, mode)
    world.get_world_settings().set_editor_property('default_game_mode', game_mode)
    les.save_current_level()
    unreal.log(f'[SD] screen map {path} -> {mode}: {game_mode is not None}')
