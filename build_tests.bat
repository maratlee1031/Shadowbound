@echo off
rem Builds and runs the core unit tests with g++ (MSYS2 / MinGW), without CMake.
rem Double-click it; the window stays open until you press a key.
rem With CMake or Visual Studio 2022, open the folder and build the core_tests target instead.
rem (-static: the exe carries its own C++ runtime, so an older libstdc++ on PATH, e.g. Git's, can't break it)
chcp 65001 >nul
cd /d "%~dp0"

where g++ >nul 2>nul
if errorlevel 1 (
  echo [x] g++ not found. Install MSYS2 ^(https://www.msys2.org^), run "pacman -S mingw-w64-ucrt-x86_64-gcc",
  echo     and add C:\msys64\ucrt64\bin to PATH.
  goto done
)

if not exist build mkdir build
echo Compiling the core library and tests (this takes about 30 seconds)...
g++ -std=c++17 -Wall -Wextra -Wpedantic -O1 -static -Isrc -DSD_DATA_DIR=\"data\" ^
  src/util/Json.cpp src/combat/CombatTypes.cpp src/combat/MoveData.cpp src/combat/ReactionData.cpp ^
  src/combat/GuardData.cpp src/combat/MoveLibrary.cpp src/combat/LibraryValidator.cpp src/combat/HitResolver.cpp ^
  src/combat/Controls.cpp src/combat/FightingStyle.cpp src/combat/WeaponData.cpp src/combat/MovementData.cpp src/combat/Energy.cpp ^
  src/fight/KombatData.cpp src/fight/Fighter.cpp src/fight/FighterStates.cpp src/fight/Fight.cpp src/fight/CpuController.cpp ^
  tests/main.cpp tests/test_json.cpp tests/test_moves.cpp tests/test_controls.cpp tests/test_weapons.cpp tests/test_energy.cpp tests/test_fight.cpp tests/test_fight_systems.cpp tests/test_cpu.cpp -o build/core_tests.exe
if errorlevel 1 (
  echo.
  echo [x] Compile failed, see the errors above.
  goto done
)
echo Compiled build\core_tests.exe
echo.
build\core_tests.exe
if errorlevel 1 (
  echo.
  echo [x] Some tests failed.
) else (
  echo.
  echo [ok] All tests passed.
)

:done
echo.
pause
