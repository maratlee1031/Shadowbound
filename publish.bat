@echo off
setlocal
rem Packs the game as it is now and sends what has changed to its page on itch.io.
rem Whoever has it through the itch app then gets the new version by itself.
rem   publish.bat        packs and sends
rem   publish.bat pack   only packs, to try it first (D:\ShadowboundBuild\Itch\Windows\Shadowbound.exe)
rem   publish.bat send   only sends what was packed last
rem   publish.bat login  once on each computer: opens itch.io in the browser, where you allow butler to send for you

rem the page: name/game, as in https://name.itch.io/game
set PAGE=maratlee1031/shadowbound
set BUTLER=D:\ShadowboundBuild\butler\butler.exe

set UAT=D:\Unreal Engine\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat
set PROJECT=%~dp0unreal\Shadowbound\Shadowbound.uproject
set OUT=D:\ShadowboundBuild\Itch
set LOG=D:\ShadowboundBuild\Itch.log
set WHAT=%~1

if /i "%WHAT%"=="pack" goto pack
if /i "%WHAT%"=="login" goto login
if "%PAGE%"=="" (
  echo PAGE is still empty: open publish.bat with Notepad and write name/game there.
  goto stop
)
if not exist "%BUTLER%" (
  echo butler, which sends the game, is not at "%BUTLER%".
  goto stop
)
if /i "%WHAT%"=="send" goto send

:pack
tasklist /fi "imagename eq UnrealEditor.exe" | find /i "UnrealEditor.exe" >nul
if not errorlevel 1 (
  echo Unreal is open. Close it first, then start this again.
  goto stop
)
echo Packing the game. This takes a while...
set UE-LocalDataCachePath=D:\UE_Cache
set TEMP=D:\UE_Cache\Temp
set TMP=D:\UE_Cache\Temp
if exist "%OUT%\Windows" rmdir /s /q "%OUT%\Windows"
call "%UAT%" BuildCookRun -project="%PROJECT%" -noP4 -utf8output -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -compressed -prereqs -nodebuginfo -archive -archivedirectory="%OUT%" > "%LOG%" 2>&1
if errorlevel 1 (
  echo It could not be packed. What went wrong is at the end of "%LOG%".
  goto stop
)
if not exist "%OUT%\Windows\Shadowbound.exe" (
  echo There is no Shadowbound.exe in "%OUT%\Windows": see "%LOG%".
  goto stop
)
echo Packed: "%OUT%\Windows"
if /i "%WHAT%"=="pack" goto done

:send
if not exist "%OUT%\Windows\Shadowbound.exe" (
  echo Nothing is packed yet: start publish.bat without a word after it.
  goto stop
)
echo Sending what has changed to https://itch.io (%PAGE%)...
"%BUTLER%" push "%OUT%\Windows" %PAGE%:windows --if-changed --ignore "*.pdb" --ignore "Manifest_*.txt"
if errorlevel 1 (
  echo It was not sent. Start "publish.bat send" to try again.
  goto stop
)
echo Sent. Players can have it in a few minutes.

goto done

:login
if not exist "%BUTLER%" (
  echo butler, which sends the game, is not at "%BUTLER%".
  goto stop
)
"%BUTLER%" login
if errorlevel 1 goto stop

:done
if "%SD_NOPAUSE%"=="" pause
exit /b 0

:stop
if "%SD_NOPAUSE%"=="" pause
exit /b 1
