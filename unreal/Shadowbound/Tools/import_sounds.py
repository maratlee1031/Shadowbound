# Brings the game's sounds (made by the sound maker, .wav) into the project as /Game/SD/Sounds; the music goes round.
#   set SD_SOUNDS=<folder with .wav>
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/import_sounds.py -unattended -nullrhi -nosound
import glob
import os
import unreal

SRC = os.environ['SD_SOUNDS']
DEST = '/Game/SD/Sounds'

names = {os.path.splitext(os.path.basename(f))[0]: f for f in sorted(glob.glob(os.path.join(SRC, '*.wav')))}
tasks = []
for name, f in names.items():
    t = unreal.AssetImportTask()
    for key, value in {'filename': f, 'destination_path': DEST, 'destination_name': name, 'automated': True,
                       'replace_existing': True, 'save': False}.items():
        t.set_editor_property(key, value)
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

bad = []
for name in names:
    wave = unreal.load_asset(f'{DEST}/{name}')
    if not isinstance(wave, unreal.SoundWave):
        bad.append(name)
        continue
    music, voice = name.startswith('Mu'), name.startswith('Vo_')
    wave.set_editor_property('looping', music)
    wave.set_editor_property('sound_group', unreal.SoundGroup.SOUNDGROUP_MUSIC if music else unreal.SoundGroup.SOUNDGROUP_VOICE if voice else unreal.SoundGroup.SOUNDGROUP_EFFECTS)
    wave.set_editor_property('compression_quality', 80)   # (at 40, as it comes in, the top of a blow goes dull)
    unreal.EditorAssetLibrary.save_loaded_asset(wave, False)
unreal.log(f'[SD] {len(names) - len(bad)} sounds in, not in: {bad}')
