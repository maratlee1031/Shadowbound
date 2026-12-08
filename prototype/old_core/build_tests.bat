@echo off
rem Builds and runs the tests of the first, replaced fight core (see README.md) with g++ (MSYS2 / MinGW).
rem The game does not use this code; the current core's tests are build_tests.bat in the top folder.
rem Double-click it; the window stays open until you press a key.
chcp 65001 >nul
cd /d "%~dp0..\.."

where g++ >nul 2>nul
if errorlevel 1 (
  echo [x] g++ not found. Install MSYS2 ^(https://www.msys2.org^), run "pacman -S mingw-w64-ucrt-x86_64-gcc",
  echo     and add C:\msys64\ucrt64\bin to PATH.
  goto done
)

if not exist build mkdir build
echo Compiling the old core and its tests (this takes about 20 seconds)...
g++ -std=c++17 -Wall -Wextra -Wpedantic -O1 -static -Isrc -Iprototype/old_core -Itests -DSD_DATA_DIR=\"data\" ^
  src/util/Json.cpp prototype/old_core/combat/CombatTypes.cpp prototype/old_core/combat/MoveData.cpp ^
  prototype/old_core/combat/ReactionData.cpp prototype/old_core/combat/GuardData.cpp prototype/old_core/combat/MoveLibrary.cpp ^
  prototype/old_core/combat/LibraryValidator.cpp prototype/old_core/combat/HitResolver.cpp prototype/old_core/combat/Controls.cpp ^
  prototype/old_core/combat/FightingStyle.cpp prototype/old_core/combat/WeaponData.cpp prototype/old_core/combat/MovementData.cpp ^
  prototype/old_core/combat/Energy.cpp ^
  tests/main.cpp prototype/old_core/tests/test_moves.cpp prototype/old_core/tests/test_controls.cpp ^
  prototype/old_core/tests/test_weapons.cpp prototype/old_core/tests/test_energy.cpp -o build/old_core_tests.exe
if errorlevel 1 (
  echo.
  echo [x] Compile failed, see the errors above.
  goto done
)
echo Compiled build\old_core_tests.exe
echo.
build\old_core_tests.exe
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
