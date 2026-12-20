@echo off
rem Starts the game full screen from the title, without the editor.
set ENGINE=D:\Unreal Engine\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe
if not exist "%ENGINE%" (
  echo Unreal Engine 5.8 is not at "%ENGINE%": change the path in this file.
  pause
  exit /b 1
)
start "" "%ENGINE%" "%~dp0unreal\Shadowbound\Shadowbound.uproject" /Game/SD/Maps/Title -game -fullscreen -ResX=1920 -ResY=1080
