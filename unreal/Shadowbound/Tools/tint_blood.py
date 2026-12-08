# Brightens (or darkens) the RealisticBlood pack's blood: its liquid materials' MainColor and SecondaryColor
# (the splashes, bursts, drops and the decals on the floor) times SD_BLOOD_BRIGHT (default 1.4; 1 = as shipped).
# The shipped colours are written to Saved/blood_tint_base.json the first time and always used as the base,
# so running it again never compounds.
#   set SD_BLOOD_BRIGHT=1.4
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/tint_blood.py -unattended
import json, os
import unreal

BRIGHT = float(os.environ.get('SD_BLOOD_BRIGHT', '1.4'))
PARAMS = ('MainColor', 'SecondaryColor')
PARENTS = ('M_LiquidBase', 'M_LiquidBase_Masked', 'M_LiquidDecalBase', 'M_LiquidDecal_Puddle')
base_file = os.path.join(unreal.Paths.project_saved_dir(), 'blood_tint_base.json')
mel = unreal.MaterialEditingLibrary

ar = unreal.AssetRegistryHelpers.get_asset_registry()
flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'MaterialInstanceConstant')],
                      package_paths=['/Game/RealisticBlood'], recursive_paths=True)
base = json.load(open(base_file)) if os.path.exists(base_file) else {}
changed = 0
for a in ar.get_assets(flt):
    path = str(a.package_name)
    mi = unreal.load_asset(path)
    parent = mi.get_editor_property('parent')
    if not parent or parent.get_name() not in PARENTS:
        continue
    names = [str(n) for n in mel.get_vector_parameter_names(mi)]
    for p in PARAMS:
        if p not in names:
            continue
        key = f'{path}:{p}'
        if key not in base:
            c = mel.get_material_instance_vector_parameter_value(mi, p)
            base[key] = [c.r, c.g, c.b, c.a]
        r, g, b, al = base[key]
        mel.set_material_instance_vector_parameter_value(mi, p, unreal.LinearColor(r * BRIGHT, g * BRIGHT, b * BRIGHT, al))
    mel.update_material_instance(mi)
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    changed += 1
json.dump(base, open(base_file, 'w'), indent=1)
unreal.log(f'[SD] blood x{BRIGHT}: {changed} materials (shipped colours kept in {base_file})')
