# Shadowbound

**A 3D one-on-one fighting game in Unreal Engine 5, driven by a plain C++ fight core.**
Final project for *Advanced Object-Oriented Programming* (AOOP), Group 3.

![A fight in the DOJO](docs/media/fight.gif)

| | |
|---|---|
| **Play it** | [Download the game](#download-the-game) (Windows, 64-bit) |
| **Understand it** | [Architecture](#architecture) · [One button press, followed through the code](#one-button-press-followed-through-the-code) · [OOP, feature by feature](#oop-feature-by-feature) |
| **Build it** | [Building](#building) · [Repository layout](#repository-layout) · [Team](#team-and-responsibilities) |

## Contents

1. [Download the game](#download-the-game)
2. [The game](#the-game)
3. [Architecture](#architecture)
4. [One button press, followed through the code](#one-button-press-followed-through-the-code)
5. [OOP, feature by feature](#oop-feature-by-feature)
6. [Principles and patterns at a glance](#principles-and-patterns-at-a-glance)
7. [Tests](#tests)
8. [Repository layout](#repository-layout)
9. [Building](#building)
10. [Team and responsibilities](#team-and-responsibilities)
11. [Credits](#credits)

---

## Download the game

1. Download [`install.bat`](https://github.com/maratlee1031/Shadowbound/releases/latest/download/install.bat) from the
   [latest release](https://github.com/maratlee1031/Shadowbound/releases/latest) into an empty folder.
2. Run it. It downloads the game (four parts, 6.4 GB in total), verifies them and unpacks the game into a `Shadowbound`
   folder. An interrupted download resumes when the installer is run again.
3. Start `Shadowbound\Shadowbound.exe`.

If Windows SmartScreen appears, select **More info → Run anyway** (the files are not signed).

| Requirement | |
|---|---|
| Operating system | Windows 10 / 11, 64-bit |
| Graphics | DirectX 12 with Shader Model 6 |
| Disk space | 6.3 GB (13 GB free during installation) |
| Input | Keyboard, or up to two Xbox-compatible controllers |

### Controls

| Action | Controller | Keyboard |
|---|---|---|
| Walk / jump / crouch | D-pad or left stick | `A` `D` / `W` / `S` |
| Front punch / back punch | `X` / `Y` | `U` / `I` |
| Front kick / back kick | `A` / `B` | `J` / `K` |
| Block (hold down as well: crouching block) | `RT` or `RB` | `L` |
| Throw (hold back: back throw; when grabbed: break free) | `LB` | `O` |
| Dash | forward twice / back twice | `D D` / `A A` |
| Power up (one bar of meter: +10 % damage for 10 s, stacks twice) | `R3` | `Y` |
| Execution, when the other one stands dazed | `A` | `J` |
| Pause | `Menu` | `Esc` |

Every move of every character is taught in the game under **Learn > How to Play**.

---

## The game

Two fighters meet in a best-of-three match. The fighting system covers strings, special moves, throws, juggles and a
perfect block; each round ends with an **execution**, presented shot by shot as a short film.

| | |
|---|---|
| ![The title screen](docs/media/title.jpg) | ![Choosing a fighter](docs/media/select.jpg) |
| **Title.** Any button opens the main menu; the camera circles the statue of the DOJO. | **Select.** Six fighters, grouped by the weapon they carry. |
| ![Choosing the difficulty](docs/media/difficulty.jpg) | ![Choosing the stage](docs/media/stage.jpg) |
| **Difficulty.** Easy, normal or hard. | **Stage.** The DOJO, the BONE CRYPT, the DROWNED GATE in its cold mist, or the BLOOD MOON GARDEN. |
| ![The fight and its HUD](docs/media/hud.jpg) | ![How to Play](docs/media/lesson.jpg) |
| **Fight.** Health, meter, clock, rounds, combo counter and live portraits. | **How to Play.** An on-screen pad shows the inputs; the lesson completes when the move is performed. |

### The six fighters

![The six fighters](docs/media/roster.jpg)

| Name | Weapon | Style | Id in the code |
|---|---|---|---|
| **Gauntlet** | fists | boxing and kicks | `murdock` |
| **Vajra** | fists | kung fu and Muay Thai | `monk` |
| **Shura** | katana | one sword, held in both hands | `oni` |
| **Aegis** | sword and shield | can catch a blow on the shield and strike back | `knight` |
| **Gemini** | two blades | fast, a blade in each hand | `twinblast` |
| **Stiletto** | dagger | short reach, quick feet | `cyborg` |

Each fighter has about 40 attacks, 6 strings, 5 special moves, a forward and a back throw, and 2 executions (one for each
round won). All of it is **data** in [`data/kombat.json`](data/kombat.json); no fighter has a class of its own.

### Executions

![An execution](docs/media/execution.gif)

Full video (no sound): [docs/media/executions.mp4](docs/media/executions.mp4)

---

## Architecture

The game consists of two parts:

- The **fight core** ([`src/fight/`](src/fight)) is standard C++17 and **never includes an Unreal header**. It steps the
  fight 60 times a second and decides every hit, block, juggle, throw and knockdown.
- The **presenter** ([`unreal/Shadowbound/Source/Shadowbound/`](unreal/Shadowbound/Source/Shadowbound)) is an Unreal
  module. It only *shows* what the core decided: bodies, camera, effects, HUD, menus.

This separation keeps the rules testable without Unreal and allows the three members to work on separate files in
parallel.

![Module diagram](docs/diagrams/module_diagram.png)

Each layer depends only on the layers below it:

| Layer | What is in it |
|---|---|
| **Screens** (Unreal) | one map and one GameMode per screen; they hand data on through `USDGameInstance` |
| **Fight presentation** (Unreal) | `ASDFightGameMode` steps the core and lets its parts show it |
| **Fight core** (C++17) | `Fight`, `Fighter` and its states, the characters' data, the input sources |
| **Data and infrastructure** | JSON files, our JSON reader, the unit tests, the art packs (not in git) |

![Class diagram](docs/diagrams/class_diagram.png)

---

## One button press, followed through the code

The sequence below traces a single attack from the button press to the opponent's health bar:

```mermaid
sequenceDiagram
    participant GM as ASDFightGameMode
    participant In as InputSource
    participant F as Fight
    participant A as Fighter (attacker)
    participant D as Fighter (defender)
    participant Cam as USDFightCamera / USDFightFx
    participant HUD as USDFightHUDWidget

    GM->>In: nextInput(fight, side)
    In-->>GM: FrameInput {x, y, held}
    GM->>F: step(left, right)
    F->>A: readInput(in), update()
    A->>A: NeutralState::update → AttackState
    Note over A: some frames later the blow is live
    F->>F: checkHits(): liveHit(), inReach(), blocks()
    F->>D: takeHit(hit)
    D->>D: setState(HitstunState or JuggleState)
    F-->>Cam: FightListener::onFightEvent(e)
    F-->>GM: FightListener::onFightEvent(e)
    GM-->>HUD: ISDFightObserver::OnFightEvent(e, status)
    HUD->>HUD: USDComboCounter::Hit()
    HUD->>GM: GetFightStatus() every frame
    HUD->>HUD: USDHealthBar::Show()
```

1. **Where the press comes from does not matter.** `InputSource` may be a pad, the computer, a script or the training dummy.
2. **The state decides what a press means.** Standing, it starts an attack; reeling from a blow, it does nothing.
3. **The fight decides whether it lands.** Both fighters are checked before either blow is dealt, so two blows can trade.
4. **Nobody calls the HUD.** The fight announces a `FightEvent`; camera, effects, HUD and round manager are listeners.

---

## OOP, feature by feature

Each section follows the same order: the feature, the design problem, the object-oriented solution, the code, and the benefit.

### 1. What a fighter is doing: the State pattern

![Fighter state diagram](docs/diagrams/state_diagram.png)

**Problem.** A fighter can stand, walk, crouch, attack, block, reel, fly, lie down, get up or be thrown, and the same
button means something different in each case. A single class with a `switch` over all of them would be hard to maintain.

**Solution.** [`Fighter`](src/fight/Fighter.h) owns exactly one [`FighterState`](src/fight/FighterStates.h). There are 16 of
them, and each answers the same questions in its own way.

```cpp
class FighterState {
public:
    virtual void enter(Fighter&) {}
    virtual void update(Fighter& f) = 0;                       // one frame of it
    virtual bool canAct() const { return false; }
    virtual bool blocking() const { return false; }
    virtual const AttackData* liveAttack() const { return nullptr; }
    virtual bool takeHit(Fighter&, const HitInfo&) { return false; }
    // ...
};

void Fighter::update() {
    state_->update(*this);   // which update() runs depends on the object, not on an if
    applyNext();             // a state asked for meanwhile takes over now
}
```

**Benefit.** New behaviour is a new class; the throw escape was added late as `ThrowBreakState`. `std::unique_ptr` makes the ownership clear: the old state is gone when the new one enters.

### 2. Who is holding the controller: Strategy

**Problem.** The same side of the fight can be a person, the computer, a training dummy that only blocks, a partner that
attacks on cue, or a script that plays a test.

**Solution.** [`InputSource`](src/fight/InputSource.h) has one question, `nextInput()`. The fight gets a `FrameInput` and
never learns who gave it.

| Implementation | Who |
|---|---|
| `FSDPadInput` | a player: keyboard and first pad, or second pad |
| `CpuController` | the computer opponent |
| `FSDDummyInput` | the training dummy: stands, blocks, blocks crouching |
| `LessonPartner` | the partner that attacks while a lesson teaches the guard |
| `FSDScriptInput` | a scripted run, for checks without a player |

**Benefit.** The computer cannot cheat: like a player, it can only return a stick direction and buttons.

### 3. A computer opponent with three levels, and one class

![The computer fighting back](docs/media/cpu.gif)

**Problem.** Easy, normal and hard behave the same way but differ in how fast and how well.

**Solution.** [`CpuController`](src/fight/CpuController.h) holds the behaviour, `CpuProfile` (a value object) the numbers.
Each frame it *looks* (`CpuView`), *decides* (block, punish, anti-air, throw, approach) and fills a short *plan* of inputs.
It sees the other fighter `reactFrames` late, as a person does.

| | easy | normal | hard |
|---|---|---|---|
| reacts after (frames) | 28 | 16 | 8 |
| blocks a blow it sees | 20 % | 50 % | 85 % |
| punishes a miss | 15 % | 45 % | 85 % |
| finishes its strings | 20 % | 55 % | 90 % |

It reads its moves from the fighter's own data, so it plays all six characters with no extra code.

### 4. Telling everyone what happened: Observer, twice

**Problem.** One blow has to shake the camera, splash blood, ring the combo counter, stop the clock. If `Fight` called all
of those it would depend on all of those, and on Unreal.

**Solution.** Two narrow interfaces. [`FightListener`](src/fight/Fight.h) in the core, heard by the camera
(`USDFightCamera`) and the effects (`USDFightFx`); [`ISDFightObserver`](unreal/Shadowbound/Source/Shadowbound/SDFightInterfaces.h)
in Unreal, heard by the HUD and the round manager.

```cpp
void Fight::emit(const FightEvent& e) {
    events_.push_back(e);
    for (FightListener* l : listeners_) l->onFightEvent(e);
}
```

**Benefit.** The unit tests are a listener as well: they record the events and check them.

### 5. The fight's picture in parts: composition

**Problem.** A fight GameMode tends to accumulate every responsibility: camera, blood, opening shot, stage, loading and input.

**Solution.** [`ASDFightGameMode`](unreal/Shadowbound/Source/Shadowbound/SDFightGameMode.h) only puts the parts together and
calls them in order. Camera, effects and opening shot derive from `USDFightPart`; they may look at the fight (`const Fight*`)
and can't change it.

Smaller objects, each with a single responsibility, handle the details:

| Class | Its one job |
|---|---|
| `FSDKillFilm` | plays an execution as a film: shots, lenses, focus and slow motion from `data/films.json` |
| `FSDFootPlant` | keeps each foot planted, or stepping; feet never slide |
| `FSDHandGrip` | keeps the left hand on the grip of a two-handed sword |
| `USDWeaponGlow`, `USDSwingTrail` | the light on a blade and the arc it leaves |
| `USDBoostAura` | the light round a fighter who has powered up |
| `ASDBloodBurst` | the liquid blood of an execution |
| `ASDShockwave` | the ripple of bent air where a blow lands |
| `FSDPreload` | reads everything a fight will show before it starts, so nothing stutters |

### 6. Where the fight is: polymorphism and a factory method

| | |
|---|---|
| ![DOJO](data/ui/stages/dojo.jpg) | ![BONE CRYPT](data/ui/stages/dungeon.jpg) |
| ![DROWNED GATE](data/ui/stages/canal.jpg) | ![BLOOD MOON GARDEN](data/ui/stages/lotus.jpg) |

`FSDFightStage::Make(world, id)` returns an `FSDPlaceFightStage` (a place in a bought map) or an `FSDArenaStage` (the plain
one, when the map is not there). The GameMode only calls `HalfWidth`, `GetShot` and `Follow`. **A new stage is one line in a
table.**

### 7. Screens that share their skeleton: Template Method

**Problem.** Title, select, pause and result all read two pads and a keyboard, draw text the same way and have the same
confirm and back.

**Solution.** [`ASDMenuGameMode`](unreal/Shadowbound/Source/Shadowbound/SDMenuGameMode.h) runs a screen and
[`USDScreenWidget`](unreal/Shadowbound/Source/Shadowbound/SDScreenWidget.h) draws one. A subclass fills in what is its own:
`CreateScreen()`, `BuildLayout()`, `OnMenuInput()`.

The strips at the foot of the select screen go one step further. `USDSelectStrip` slides, fades and draws the frame; the
difficulty and the stages only say what they are:

```cpp
class USDLevelPicker : public USDSelectStrip {
    virtual int32 Count() const override { return kLevels; }
    virtual FString Title() const override { return TEXT("DIFFICULTY"); }
    virtual void DrawChoices(const FSDHudCanvas& Canvas) const override;
};
```

The title screen is a State pattern of its own: one `USDTitlePage` at a time (`USDTitleMenuPage`, `USDControlsPage`) gets
the buttons. The menus over the fight, `ASDPauseMenu` and `ASDResultMenu`, share `ASDFightMenu`.

### 8. A HUD made of parts: Composite and method overriding

![The HUD](docs/media/hud_parts.jpg)

**Problem.** Bars, clock, combo counter, portraits and announcer all move, shake and fade; the right side is the left one
mirrored.

**Solution.** Every piece is a [`USDHudPart`](unreal/Shadowbound/Source/Shadowbound/SDHudPart.h) that overrides `Advance()`
(its own movement) and `Draw()` (how it looks). [`USDFightHUDWidget`](unreal/Shadowbound/Source/Shadowbound/SDFightHUDWidget.h)
holds them in one array and treats them all alike:

```cpp
for (USDHudPart* Part : Parts)
{
    Part->Advance(InDeltaTime);
}
```

**Benefit.** The move list and the pad of *How to Play* are `USDHudPart`s too: the same drawing tools, no new base class.

### 9. Rounds that only know an interface

[`USDRoundManager`](unreal/Shadowbound/Source/Shadowbound/SDRoundManager.h) runs the match: ROUND, the opening shot, FIGHT,
the clock, EXECUTION, WINS, the next round. It reaches the fight only through `ISDFightHost` (interface segregation) and is
told of it as an observer. It is a small state machine: `Intro → Fight → RoundOver → MatchOver`.

### 10. Lessons that know when you have done it

![A lesson](docs/media/lesson.gif)

**Problem.** "Done" means something else for each kind of move: an attack came out, a throw reaches, a blow was caught on the
guard, the fighter is in the air.

**Solution.** [`MoveGuide`](src/fight/MoveGuide.h) makes the lessons from the character's data. Each `MoveLesson` holds a
`LessonGoal`, and each kind of goal answers one question its own way:

```cpp
class LessonGoal {
public:
    virtual bool reachedBy(const Fighter& f) const = 0;
};   // AttackGoal, StateGoal, CrouchGoal, GuardGoal, ThrowGoal, ExecutionGoal, BoostGoal
```

`LessonDrill` keeps the fight ready for the lesson: a full meter for the power-up, a dazed opponent for an execution, a
`LessonPartner` that attacks or throws for a defence. A unit test plays **every lesson of every character** into a fight and checks
that the move really comes out.

### 11. Moves are data, not code

```json
"kicks_low": {
  "clip": "Frank_FS3_Combo11_2", "frames": [10, 3, 16],
  "hit": { "limb": "foot_r", "height": "low", "damage": 36, "hitstun": 26, "blockstun": 10 }
}
```

`KombatLibrary::load()` turns [`kombat.json`](data/kombat.json) into `CharacterData`, `AttackData` and `KomboString`
objects, and `validate()` lists what does not fit. `frames` is wind-up, active and recovery, in 1/60 s. A new move or a new
fighter needs no recompiling. (The example is shortened.)

### 12. Packing the game

Most assets are loaded by name, so Unreal's packager would not find them, while packing all of `Content/` would include
every pack on disk. `FSDCookList` asks the same `KombatLibrary` what the six fighters need and packs exactly that. `FSDFiles` hides
where the data files are: the repository in the editor, beside the program in the packed game.

---

## Principles and patterns at a glance

| Principle / pattern | Where | What it gives |
|---|---|---|
| **Encapsulation** | a fighter's health, meter and state are private to `Fighter`; `FSDFootPlant`, `FSDHandGrip`, `FSDBlackCut` keep their own timing | nobody else can leave a fighter in an invalid state |
| **Abstraction** | `InputSource`, `FightListener`, `ISDFightHost`, `ISDFightObserver`, `FSDFightStage`, `LessonGoal` | callers know *what*, not *how* |
| **Inheritance** | `FighterState` → 16 states; `USDHudPart` → bars, clock, counter ...; `USDScreenWidget` → the screens | shared work is written once |
| **Polymorphism, overriding** | `state_->update()`, `Part->Advance()`, `Stage->Follow()`, `goal_->reachedBy()` | no `switch` over kinds |
| **Composition** | `Fight` owns two `Fighter`s; `ASDFightGameMode` owns camera, effects, shots, inputs, stage | parts are exchanged, not subclassed |
| **Single responsibility** | `MoveGuide` (what to press), `LessonPlayback` (when), `USDMovePicker` (the list), `USDPadLesson` (the pad) | each changes for one reason |
| **Open / closed** | a new state, HUD part, stage or input source is a new class | the code that uses them stays as it is |
| **Liskov substitution** | the fight runs the same with any `InputSource`, also in the tests | computer against computer is a test |
| **Interface segregation** | `ISDFightHost` shows the HUD only what it needs | HUD code can't reach the fight's inside |
| **Dependency inversion** | the core defines `FightListener` and `InputSource`; Unreal implements them | the core never depends on the engine |
| **State** | `Fighter` / `FighterState`; `USDTitleWidget` / `USDTitlePage` | |
| **Strategy** | `InputSource`; `LessonGoal` | |
| **Observer** | `FightListener`; `ISDFightObserver` | |
| **Template method** | `ASDMenuGameMode`, `USDScreenWidget`, `USDSelectStrip` | |
| **Factory method** | `FSDFightStage::Make`, `KombatLibrary::load`, `CpuProfile::forLevel` | |
| **Composite** | `USDFightHUDWidget` and its `USDHudPart`s | |
| **Value object** | `FrameInput`, `FightEvent`, `CpuProfile`, `FSDPlace`, `FSDPlaceTuning` | |

## Tests

92 unit tests run in a few seconds, without Unreal: hits, blocks, juggles, throws and escapes, executions, the meter, the
JSON reader, the computer's levels, every lesson.

```
build_tests.bat
```

## Repository layout

| Path | What it is |
|---|---|
| [`src/fight/`](src/fight) | the fight core: `Fight`, `Fighter`, `FighterStates`, `KombatData`, `CpuController`, `MoveGuide` |
| [`src/util/`](src/util) | our JSON reader |
| [`tests/`](tests) | the unit tests and their small runner |
| [`data/`](data) | `kombat.json` (characters, moves), `kombat_clips.json` (measured clips), `films.json` (execution films), `showcase.json` (menu poses and texts), `ui/` (pictures) |
| [`unreal/Shadowbound/`](unreal/Shadowbound) | the Unreal project; `Source/` the C++ classes, `Tools/` the editor scripts |
| [`tools/`](tools) | Python scripts for the diagrams, the lettering and the emblems |
| [`docs/`](docs) | [team notes](docs/TEAM.md), diagrams and pictures |
| [`prototype/`](prototype) | what came before: a browser prototype and the [first fight core](prototype/old_core/README.md) |

**Not included:** the licensed animation, effect, character and map packs. Their licences allow use inside the game but not
redistribution of the source files, so they ship only in packed form. Without them the project compiles and the tests
run, but the fighters have no models.

## Building

- **Core tests:** `build_tests.bat` (g++ from MSYS2), or the `core_tests` target with CMake.
- **Game:** Unreal Engine 5.8 and Visual Studio 2022. Open `unreal/Shadowbound/Shadowbound.uproject` and build
  `ShadowboundEditor`; the game starts on the Title map.
- **After adding the packs,** run these scripts of `unreal/Shadowbound/Tools/` once: `fit_bodies.py`, `adopt_packs.py`,
  `make_flight_clip.py`, `make_stance_clips.py`, `make_pair_clips.py`, `make_short_sword.py`. They make the clips no pack
  has and fit the others to our characters.

| Component | Technology |
|---|---|
| Fight core | C++17, no dependencies |
| Engine | Unreal Engine 5.8 (C++, UMG, Niagara) |
| Data | JSON |
| Tools | Python |

## Team and responsibilities

| Member | Area | Scope |
|---|---|---|
| **李允翔** | Fight core | Moves, hit detection, supers, finishers, cinematic camera, effects (`src/fight/`, `SDFightGameMode`, `SDFighterActor`, `SDAnimInstance`, map Arena) |
| **鄭宇辰** | Screens and CPU opponent | Title, character select, result and pause menus (`SDTitleGameMode`, `SDSelectGameMode`, `SDFightMenu`, `SDScreenWidget`); easy / normal / hard computer opponents (`InputSource`) |
| **黃雋諺** | Fight HUD | Health and meter bars, combo counter, rounds and timer, portraits, announcer and sound (`SDHUD`, `SDHudPart` and its parts, `SDRoundManager`, `SDAnnouncer`) |

Who owns which file, and how the interfaces between them work: [docs/TEAM.md](docs/TEAM.md).

## Credits

- Characters, animations, effects and maps: packs from Fab and Epic's Paragon, used under their licences.
- The select screen's weapon icons: Lorc, Delapouite and Skoll, https://game-icons.net,
  [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/), recoloured by `tools/make_emblems.py`.
- How the wireless Switch 2 controllers speak: [joycon2cpp](https://github.com/TheFrano/joycon2cpp) by TheFrano and
  [joycon2-connector](https://github.com/Misaka10571/joycon2-connector) by Misaka10571, MIT licence, Copyright (c) 2025 Frano.
- Music in the fights: "Incantation", "Desperation" and "Penumbra" by Scott Buckley, https://www.scottbuckley.com.au,
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), slowed down, darkened and with a drum beat of our own; the temple
  stage's from https://opengameart.org (CC0). What is said over an execution: voices made with https://elevenlabs.io.
- The big words (ROUND, FIGHT, the names) are our own letters, drawn by `tools/make_lettering.py`.
