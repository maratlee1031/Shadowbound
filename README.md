# Shadowbound

*A 3D one-on-one fighting game in Unreal Engine 5, driven by a plain C++ fight core*

Final project for **Advanced Object-Oriented Programming (AOOP)**, Group 3.

## Abstract

Shadowbound is a one-on-one fighting game in the style of modern arcade fighters. Two fighters meet on a
dark cave stage and fight best-of-three rounds with strings, specials, throws, juggles, a once-a-match
fatal blow and a fatality to end the match. Each character can be shown in several skins.

The game is split into two parts. The **fight core** (`src/fight/`) is standard C++17 with no engine
code: it steps the fight 60 times a second, decides every hit, block, juggle and knockdown, and is
unit-tested on its own. The **Unreal presenter** (`unreal/Shadowbound/`) only shows what the core
decides. It plays each fighter's animation, moves the camera, draws the HUD and runs the menu screens.
All characters, moves and timings are data in JSON files, so content changes need no recompiling.

## Features

- **Fight core:** frame data per move (wind-up, active, recovery), hit stop, block and hit stun,
  push-back, combo scaling, strings and special cancels, stick-motion specials, a meter for enhanced
  specials, throws, jumps and air attacks, juggles with wall and ground bounces, knockdowns and wake-up
  attacks.
- **Finishers:** a fatal blow when low on health, and FINISH HIM / fatality at the end of a match.
- **Roster:** seven characters. Five hero models borrow another character's move set (`"base"` in
  `data/kombat.json`) in their own body, size and skins.
- **Presentation:** paired throw and fatality animations, cinematic close-ups, the round-intro camera
  on the fighters' faces, hit effects (blood and dust; placeholders for now), and a dark stage for the
  final calls.
- **HUD:** health and meter bars, round clock, combo counter, live portraits and announcer calls.
- **Screens:** a press-any-button start, a title menu (Versus, Practice, Learn: controls, how to play,
  character pages), a character select screen with skins, and a result screen.
- **Input:** keyboard or gamepad for each player. The computer opponent (in progress) plugs into the
  core's `InputSource` interface.

## Architecture

![Module diagram](docs/diagrams/module_diagram.png)

The project has four layers. Each layer only depends on the layers below it:

- **Screens (Unreal):** one map and GameMode per screen. They hand data to each other through
  `USDGameInstance`.
- **Fight presentation (Unreal):** `ASDFightGameMode` steps the core and shows the result:
  fighter actors, camera, effects and the HUD.
- **Fight core (plain C++):** `Fight`, `Fighter` and its states, the character data and the input
  sources.
- **Data and infrastructure:** the JSON files, the JSON reader, the unit tests and the art packs.

![Class diagram](docs/diagrams/class_diagram.png)

![Fighter state diagram](docs/diagrams/state_diagram.png)

## Object-Oriented Design

| Principle / Pattern | Application | Benefit |
|---|---|---|
| Separation of concerns | The core (`src/fight/`) never includes Unreal; the presenter never decides a hit | Rules can be unit-tested; the look can change without touching them |
| State | `Fighter` holds one `FighterState`: `NeutralState`, `AttackState`, `JuggleState`, ... (15 states) | No large switch statement; a new kind of move is a new state class |
| State (title screen) | `USDTitleWidget` shows one `USDTitlePage` at a time: `USDTitleMenuPage`, `USDControlsPage`, `USDRulesPage`, `USDStoryPage`; the page shown gets the menu buttons | Each page builds and runs itself; a new page does not touch the others |
| Strategy | `InputSource` (`nextInput(fight, self)`) for players and the computer opponent | The fight does not care where a fighter's controls come from |
| Observer | `FightListener` in the core, `ISDFightObserver` in Unreal (HUD, round manager) | Hits reach the HUD, the effects and the announcer without the fight knowing them |
| Interface segregation | `ISDFightHost`: the narrow face of the fight that the HUD and the rounds see | HUD code cannot reach the fight's internals |
| Template method | `ASDMenuGameMode` and `USDScreenWidget` run the screen; subclasses fill in `CreateScreen`, `BuildLayout` and `OnMenuInput` | Each new screen only writes what is different |
| Composite | `USDFightHUDWidget` holds `USDHudPart`s (bars, clock, counter, portraits, announcer) | Every part is drawn and updated the same way |
| Data-driven / Factory | `KombatLibrary::load` builds `CharacterData` from `data/kombat.json` | New characters, moves and skins need no code |
| Encapsulation | A fighter's health, meter and state change only through `Fighter`'s methods | No other class can leave a fighter in an invalid state |

## Technology Stack

| Component | Technology |
|---|---|
| Fight core | C++17, no dependencies (own JSON reader in `src/util/`) |
| Engine | Unreal Engine 5.8: C++ GameModes, actors, animation instances and UMG widgets |
| Data | JSON: `data/kombat.json` (characters, moves), `data/kombat_clips.json` (measured clips), `data/showcase.json` (menu texts) |
| Tests | Own test runner, `tests/` (`build_tests.bat` with g++, or CMake) |
| Tools | Python scripts in `unreal/Shadowbound/Tools/` and `tools/` (clip measuring, maps, diagrams) |

Art and animation packs (Fab and Paragon assets) live in the Unreal project's `Content/` folder and are
not in the repository.

## Earlier Versions

`prototype/` keeps what came before the Unreal game: the browser prototype (`prototype/move_tester/`,
played with a phone page) and the first C++ fight core (`prototype/old_core/`, its data in
`data/moves.json`). That first version did not give good fights, so the rules were written again, a
different way, as `src/fight/`. The game does not use the old code; see
[prototype/old_core/README.md](prototype/old_core/README.md) for what went wrong and what changed.

## Building

- **Core tests:** run `build_tests.bat` (g++ from MSYS2) or build the `core_tests` target with CMake.
- **Game:** open `unreal/Shadowbound/Shadowbound.uproject` in Unreal Engine 5.8 and build the
  `ShadowboundEditor` target. The game starts on the Title map.

## Team and Responsibilities

| Member | Area | Scope |
|---|---|---|
| 李允翔 | Fight core | Moves, hit detection, supers, finishers, cinematic camera, effects (`src/fight/`, `SDFightGameMode`, `SDFighterActor`, `SDAnimInstance`, map Arena) |
| 鄭宇辰 | Screens and CPU opponent | Title, character select, result and pause screens (`SDTitleGameMode`, `SDSelectGameMode`, `SDResultGameMode`, `SDScreenWidget`); easy / normal / hard computer opponents (`InputSource`) |
| 黃雋諺 | Fight HUD | Health and meter bars, combo counter, rounds and timer, portraits, announcer and sound (`SDHUD`, `SDHudPart` and its parts, `SDRoundManager`, `SDAnnouncer`) |

More details are in [docs/TEAM.md](docs/TEAM.md).
