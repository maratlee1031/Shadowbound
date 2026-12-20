# Makes AEGIS's sword from the Protector pack's (its grip is made for a polearm's reach: 33 cm) into
# SM_Sword01_Short beside it: a grip for one hand and a half, the guard just over the fist, the tip where it was.
#   UnrealEditor-Cmd Shadowbound.uproject -run=pythonscript -script=Tools/make_short_sword.py -unattended -nullrhi
import unreal

FOLDER = '/Game/Protector/Protector/Weapon/Mesh'
# along the sword (cm): where each part of it was, and where it goes
PLACES = ((-21.0, -21.0), (-16.0, -16.0), (12.0, -1.0), (25.0, 12.0), (116.0, 116.0))


def moved(x):
    for (a, to_a), (b, to_b) in zip(PLACES, PLACES[1:]):
        if x <= b:
            return to_a + (to_b - to_a) * (x - a) / (b - a)
    return x


new = f'{FOLDER}/SM_Sword01_Short'
if unreal.EditorAssetLibrary.does_asset_exist(new):
    unreal.EditorAssetLibrary.delete_asset(new)
sword = unreal.EditorAssetLibrary.duplicate_asset(f'{FOLDER}/SM_Sword01', new)
shape = sword.get_static_mesh_description(0)
count = 0
for i in range(shape.get_vertex_count()):
    v = unreal.VertexID()
    v.set_editor_property('id_value', i)
    if shape.is_vertex_valid(v):
        p = shape.get_vertex_position(v)
        shape.set_vertex_position(v, unreal.Vector(moved(p.x), p.y, p.z))
        count += 1
sword.build_from_static_mesh_descriptions([shape], True)
unreal.EditorAssetLibrary.save_asset(new)
unreal.log_warning(f'[SD] {new}: {count} points moved, {sword.get_bounding_box()}')
