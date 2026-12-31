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

# The fight core: the game's rules, with no graphics and no Unreal (and the JSON reader).
# The first, replaced core is kept apart in prototype/old_core (its own build_tests.bat).
add_library(sd_core
  src/util/Json.cpp
  src/util/Qr.cpp
  src/fight/KombatData.cpp
  src/fight/Fighter.cpp
  src/fight/FighterStates.cpp
  src/fight/Fight.cpp
  src/fight/CpuController.cpp
  src/fight/Power.cpp
  src/fight/Trial.cpp
  src/fight/MoveGuide.cpp
  src/story/StoryBook.cpp
  src/story/MatchTally.cpp
  src/story/Gauntlet.cpp
  src/story/Duels.cpp
  src/story/StoryProgress.cpp
  src/story/PlayerRecord.cpp
  src/story/Trophies.cpp
  src/story/Board.cpp
  src/story/Friends.cpp
  src/story/Cutscene.cpp
  src/story/FilmTask.cpp
  src/story/Speech.cpp
  src/story/Voices.cpp
  src/sound/SoundBook.cpp
  src/net/Wire.cpp
  src/net/Lockstep.cpp
  src/net/Session.cpp
)
target_include_directories(sd_core PUBLIC src)

enable_testing()
add_executable(core_tests tests/main.cpp tests/test_json.cpp tests/test_fight.cpp tests/test_fight_systems.cpp tests/test_cpu.cpp tests/test_move_guide.cpp tests/test_story.cpp tests/test_record.cpp tests/test_board.cpp tests/test_friends.cpp tests/test_gauntlet.cpp tests/test_net.cpp tests/test_sound.cpp tests/test_cutscene.cpp tests/test_speech.cpp tests/test_qr.cpp tests/test_duels.cpp)
target_link_libraries(core_tests PRIVATE sd_core)
target_compile_definitions(core_tests PRIVATE SD_DATA_DIR="${CMAKE_SOURCE_DIR}/data")
add_test(NAME core_tests COMMAND core_tests)
