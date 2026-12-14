# Lists every animation of some packs (name, length, skeleton) and each skeleton's bones, so the
# moves can be chosen and measured. Writes Saved/pack_survey.json.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/survey_packs.py -unattended -nullrhi
import json, os
import unreal

PACKS = os.environ.get('SD_SURVEY', '/Game/Frank_Fighting_Set3,/Game/Frank_Damages,/Game/Orientalism_Dual_Blade_Anim_Set').split(',')
OUT = os.path.join(unreal.Paths.project_saved_dir(), 'pack_survey.json')
ar = unreal.AssetRegistryHelpers.get_asset_registry()
ar.search_all_assets(True)
out = {'anims': {}, 'skeletons': {}, 'meshes': {}}
for pack in PACKS:
    flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'AnimSequence')], package_paths=[pack], recursive_paths=True)
    for a in ar.get_assets(flt):
        anim = unreal.load_asset(str(a.package_name))
        if anim is None:
            continue
        skel = anim.get_editor_property('skeleton')
        sp = skel.get_path_name() if skel else ''
        out['anims'][str(a.package_name)] = {'length': round(anim.get_play_length(), 3), 'skeleton': sp}
        if skel and sp not in out['skeletons']:
            ref = skel.get_reference_pose() if hasattr(skel, 'get_reference_pose') else None
            bones = []
            try:
                bones = [str(b) for b in unreal.AnimationLibrary.get_animation_track_names(anim)]
            except Exception as e:
                bones = ['?' + str(e)]
            out['skeletons'][sp] = bones
    flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'SkeletalMesh')], package_paths=[pack], recursive_paths=True)
    for a in ar.get_assets(flt):
        m = unreal.load_asset(str(a.package_name))
        sk = m.get_editor_property('skeleton') if m else None
        out['meshes'][str(a.package_name)] = sk.get_path_name() if sk else ''
with open(OUT, 'w', encoding='utf-8') as f:
    json.dump(out, f, indent=1)
unreal.log(f'[SD] survey: {len(out["anims"])} anims -> {OUT}')
