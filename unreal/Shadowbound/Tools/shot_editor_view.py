# Opens a map in the editor, puts the viewport camera at each view in turn, saves a screenshot of
# each, quits.   UnrealEditor Shadowbound.uproject -ExecCmds="py Tools/shot_editor_view.py"
# env SD_SHOT_MAP (default /Game/SD/Maps/Gallery)
#     SD_SHOT_CAM  "name:x,y,z,pitch,yaw;name2:..."
import os
import unreal

MAP = os.environ.get('SD_SHOT_MAP', '/Game/SD/Maps/Gallery')
views = []
for v in os.environ.get('SD_SHOT_CAM', 'gallery_view:2310,-1800,900,-28,90').split(';'):
    name, nums = v.split(':')
    views.append((name, [float(x) for x in nums.split(',')]))

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(MAP)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
state = {'n': 0}
WARM, STEP = 240, 150   # ticks before the first shot (streaming, shaders), ticks between views


def tick(dt):
    state['n'] += 1
    n = state['n']
    i = max(0, (n - WARM) // STEP + 1) if n >= WARM else 0
    if i < len(views):
        c = views[i][1]
        ues.set_level_viewport_camera_info(unreal.Vector(c[0], c[1], c[2]), unreal.Rotator(pitch=c[3], yaw=c[4], roll=0))
        if n >= WARM and (n - WARM) % STEP == STEP - 20:
            unreal.SystemLibrary.execute_console_command(None, 'HighResShot 1600x900 filename=' + views[i][0])
    elif n == WARM + STEP * len(views) + 40:
        unreal.SystemLibrary.quit_editor()


unreal.register_slate_post_tick_callback(tick)
