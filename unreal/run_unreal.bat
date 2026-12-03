@echo off
rem Plays Silhouette Duel in Unreal (Frank against a dummy). Build it once first by opening
rem SilhouetteDuel\SilhouetteDuel.uproject (or run Build.bat), and copy the animation packs into
rem SilhouetteDuel\Content\ (they are not in git: see SilhouetteDuel\.gitignore).
rem Xbox pad: stick move (up: jump, down: crouch, F,F / B,B: dash), X Y A B = 1 2 3 4, RT block,
rem LB throw (back + LB: back throw), LT + RT fatal blow (below 30% health).
rem Keys: WASD move, U I J K = 1 2 3 4, L block, O throw, P fatal blow; 7/8/9 dummy stands/blocks/crouch-blocks; R reset; Esc quit.
chcp 65001 >nul
set UE=D:\Unreal Engine\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe
cd /d "%~dp0SilhouetteDuel"
"%UE%" "%CD%\SilhouetteDuel.uproject" -game -windowed -ResX=1600 -ResY=900
