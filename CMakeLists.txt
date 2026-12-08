cmake_minimum_required(VERSION 3.16)
project(Shadowbound LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4 /utf-8 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Game logic that does not depend on graphics: move data, combat rules, JSON.
add_library(sd_core
  src/util/Json.cpp
  src/combat/CombatTypes.cpp
  src/combat/MoveData.cpp
  src/combat/ReactionData.cpp
  src/combat/GuardData.cpp
  src/combat/MoveLibrary.cpp
  src/combat/LibraryValidator.cpp
  src/combat/HitResolver.cpp
  src/combat/Controls.cpp
  src/combat/FightingStyle.cpp
  src/combat/WeaponData.cpp
  src/combat/MovementData.cpp
  src/combat/Energy.cpp
  src/fight/KombatData.cpp
  src/fight/Fighter.cpp
  src/fight/FighterStates.cpp
  src/fight/Fight.cpp
  src/fight/CpuController.cpp
)
target_include_directories(sd_core PUBLIC src)

enable_testing()
add_executable(core_tests tests/main.cpp tests/test_json.cpp tests/test_moves.cpp tests/test_controls.cpp tests/test_weapons.cpp tests/test_energy.cpp tests/test_fight.cpp tests/test_fight_systems.cpp tests/test_cpu.cpp)
target_link_libraries(core_tests PRIVATE sd_core)
target_compile_definitions(core_tests PRIVATE SD_DATA_DIR="${CMAKE_SOURCE_DIR}/data")
add_test(NAME core_tests COMMAND core_tests)
