# Makes the RealisticBlood systems the fight uses keep their particles in the effect's own space instead of
# the world's, so the blood goes along with the body it came out of (the game moves the effect with the
# hit body's bone every frame: ASDFightGameMode::TickBlood). The pack ships them in world space; the
# emitters this changed are kept in Saved/blood_local_space.json, and SD_BLOOD_LOCAL=0 puts them back.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/blood_local_space.py -unattended
import json, os
import unreal

SYSTEMS = [
    '/Game/RealisticBlood/Splash/Niagara/NS_BloodSplash_Low',
    '/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_Low',
    '/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_Med',
    '/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_High',
]
LOCAL = os.environ.get('SD_BLOOD_LOCAL', '1') != '0'
record = os.path.join(unreal.Paths.project_saved_dir(), 'blood_local_space.json')
done = json.load(open(record)) if os.path.exists(record) else {}

for path in SYSTEMS:
    system = unreal.load_asset(path)
    if not system:
        unreal.log_warning(f'[SD] no {path}')
        continue
    if LOCAL:
        changed = [str(n) for n in unreal.SDEditorTools.set_emitter_local_space(system, True, [])]
        done[path] = sorted(set(done.get(path, [])) | set(changed))
    else:
        names = done.get(path, [])
        changed = [str(n) for n in unreal.SDEditorTools.set_emitter_local_space(system, False, names)] if names else []
        done.pop(path, None)
    if changed:
        unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    unreal.log(f'[SD] {path.rsplit("/", 1)[1]}: {"local" if LOCAL else "world"} space, {len(changed)} emitters changed')
json.dump(done, open(record, 'w'), indent=1)
