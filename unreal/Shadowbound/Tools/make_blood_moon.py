# Brings the blood moon and its clouds in (Saved/blood_moon.png, blood_clouds.png: Tools/draw_blood_moon.py, draw_blood_clouds.py)
# as T_BloodMoon, T_BloodClouds and makes /Game/SD/Materials/M_BloodMoon of them: the moon with a red glow round it and dark clouds
# across its foot, for a plane far off in the garden's sky (FSDPlaceMap::HangMoon). Moon and clouds hide what is behind them; the
# glow is only light.
# Parameters: Bright (how bright, for the place's exposure).
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_blood_moon.py -unattended
import os
import unreal

PATH = '/Game/SD/Materials'
NAME = 'M_BloodMoon'
lib = unreal.MaterialEditingLibrary
for old in (NAME, 'T_BloodMoon', 'T_BloodClouds'):
    if unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{old}'):
        unreal.EditorAssetLibrary.delete_asset(f'{PATH}/{old}')


def bring(file, name, colour):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), file))
    task.set_editor_property('destination_path', PATH)
    task.set_editor_property('destination_name', name)
    task.set_editor_property('automated', True)
    task.set_editor_property('save', True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    t = unreal.load_asset(f'{PATH}/{name}')
    t.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    t.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    if not colour:   # (numbers, not a picture)
        t.set_editor_property('srgb', False)
        t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
    unreal.EditorAssetLibrary.save_asset(f'{PATH}/{name}')
    return t


face = bring('blood_moon.png', 'T_BloodMoon', True)
clouds = bring('blood_clouds.png', 'T_BloodClouds', False)

m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided', True)
m.set_editor_property('use_translucency_vertex_fog', False)


def node(cls, x, y, **props):
    e = lib.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def custom(code, out, x, y, **sources):
    e = node(unreal.MaterialExpressionCustom, x, y, code=code, output_type=out)
    pins = []
    for name in sources:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    e.set_editor_property('inputs', pins)
    for name, (source, output) in sources.items():
        lib.connect_material_expressions(source, output, e, name)
    return e


uv = node(unreal.MaterialExpressionTextureCoordinate, -1300, 0)
# (the moon is the middle .36 of the sheet: FSDPlaceMap::HangMoon's kDisc)
at = custom('return (UV - 0.5) / 0.36 + 0.5;', unreal.CustomMaterialOutputType.CMOT_FLOAT2, -1050, 0, UV=(uv, ''))
picture = node(unreal.MaterialExpressionTextureSample, -800, 0, texture=face)
lib.connect_material_expressions(at, '', picture, 'UVs')
cover = node(unreal.MaterialExpressionTextureSample, -800, 420, texture=clouds, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
lib.connect_material_expressions(uv, '', cover, 'UVs')
bright = node(unreal.MaterialExpressionScalarParameter, -800, 260, parameter_name='Bright', default_value=1.0)
MOON = r"""
float2 p = UV * 2 - 1;
float r = length(p), d = max((r - 0.36) / 0.36, 0);
A *= step(r, 0.359);   // (or the picture's outermost points are drawn out to the sheet's edges)
float edge = saturate((1 - r) * 3.0);
float glow = 0.30 * exp(-d * 7.0) + 0.16 * exp(-d * 2.0);
float3 c = Face * A + float3(1.0, 0.16, 0.05) * glow * (1 - A) * edge * edge;
float D = Cloud.r;   // how thick; what comes through it is redder
c = c * pow(saturate(1 - D), float3(1.0, 1.8, 2.6)) + (float3(0.010, 0.0012, 0.0015) + float3(0.62, 0.050, 0.018) * pow(Cloud.g, 1.5)) * D;
return float4(c * Bright, 1 - (1 - A) * (1 - D));
"""
moon = custom(MOON, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -450, 0, UV=(uv, ''), Face=(picture, 'RGB'), A=(picture, 'A'), Cloud=(cover, 'RGB'), Bright=(bright, ''))
rgb = node(unreal.MaterialExpressionComponentMask, -100, -60, r=True, g=True, b=True, a=False)
alpha = node(unreal.MaterialExpressionComponentMask, -100, 80, r=False, g=False, b=False, a=True)
lib.connect_material_expressions(moon, '', rgb, '')
lib.connect_material_expressions(moon, '', alpha, '')
lib.connect_material_property(rgb, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
lib.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(f'{PATH}/{NAME}')
unreal.log_warning(f'[SD] made {PATH}/{NAME}')
