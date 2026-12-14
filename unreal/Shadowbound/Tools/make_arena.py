# Creates the (empty) arena map /Game/SD/Maps/Arena. Everything in it (floor, lights, fighters,
# camera) is spawned by ASDFightGameMode at the start of play, so the map holds nothing itself.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_arena.py -unattended -nullrhi
import unreal

PATH = '/Game/SD/Maps/Arena'
if unreal.EditorAssetLibrary.does_asset_exist(PATH):
    unreal.log('[SD] arena exists')
else:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    ok = les.new_level(PATH)
    les.save_current_level()
    unreal.log(f'[SD] arena created: {ok}')
