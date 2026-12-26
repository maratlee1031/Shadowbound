# Shadowbound

**A dark one-on-one 3D fighting game. Six fighters, and every fight ends with an execution filmed like a scene from a movie.**

![A fight in the DOJO](docs/media/fight.gif)

**[Get it on itch.io](https://maratlee1031.itch.io/shadowbound)** or **[from GitHub](https://github.com/maratlee1031/Shadowbound/releases/latest)** · free · Windows, 64-bit

> The game shows a lot of blood and dismemberment. It is for adults.

[The fighters](#the-fighters) · [Executions](#executions) · [Stages](#stages) · [Ways to play](#ways-to-play) ·
[How to fight](#how-to-fight) · [Controls](#controls) · [Install](#install) · [How it is written](docs/CODE.md)

---

## The fighters

![The six fighters](docs/media/roster.jpg)

| Fighter | Weapon | How they fight |
|---|---|---|
| **GAUNTLET** | fists | Boxing and heavy kicks. The best guard of the six: he recovers from a block sooner and is pushed back only half as far. |
| **VAJRA** | bare hands | Kung fu and Muay Thai. The quickest on his feet, with flying knees and a low sweep. |
| **SHURA** | katana | A black and gold sword held in both hands, a golden fox mask over his face. Slow steps, long reach, one clean cut. |
| **AEGIS** | sword and shield | Catches a blow on the shield and strikes back. When it is time to finish, the shield goes and the sword is held in both hands. |
| **GEMINI** | two blades | Sunglasses, a long coat and a blade in each hand. Leaps, slides and whirls. |
| **STILETTO** | dagger | Short reach, quick feet, a blade held in reverse. Dashes in, cuts the legs and is gone. |

Each fighter has about 40 attacks, six strings, five special moves, a forward and a back throw, and two executions.

## Executions

![An execution](docs/media/execution.gif)

Win the round, and the other one stands dazed. One button starts the execution: a short film with its own cameras, light and
last words. Every fighter has two, one for each round won.

Watch three of them (no sound): [docs/media/executions.mp4](docs/media/executions.mp4)

## Stages

| | |
|---|---|
| ![DOJO](data/ui/stages/dojo.jpg) | ![BONE CRYPT](data/ui/stages/dungeon.jpg) |
| **DOJO.** Lanterns, dark wood and a golden guardian that watches. | **BONE CRYPT.** Torchlight deep under the ground. |
| ![DROWNED GATE](data/ui/stages/canal.jpg) | ![BLOOD MOON GARDEN](data/ui/stages/lotus.jpg) |
| **DROWNED GATE.** Wet stone and cold mist before a closed gate. | **BLOOD MOON GARDEN.** A pavilion by the water, under a red moon. |

## Ways to play

- **Conquest.** Ten fights in a row, and your wounds come with you. Beat an opponent and take their power: lightning in your
  fists, blood that heals you, or a step through the air to their back. Lose once and the run is over.
- **Player vs CPU.** Easy, normal or hard. The computer plays by your rules: it can only press the same buttons.
- **Player vs Player.** Two people on one computer with any two devices: two controllers, a controller and the keyboard, or
  one keyboard shared.
- **Online.** Open a room and give your friend its six-letter code.
- **How to Play and Combo Trainer.** The basics step by step, then every move of every fighter, with a pad on the screen that
  shows what to press.

There are 41 trophies to earn, a profile with your record, a friends list and a leaderboard.

| | |
|---|---|
| ![The title screen](docs/media/title.jpg) | ![The main menu](docs/media/menu.jpg) |
| ![Choosing a fighter](docs/media/select.jpg) | ![Choosing the stage](docs/media/stage.jpg) |
| ![The fight and its HUD](docs/media/hud.jpg) | ![A lesson](docs/media/lesson.jpg) |

## How to fight

- **Strings.** Attacks pressed one after another flow together. Some end with a launch: keep hitting while the other one is
  in the air.
- **Block.** Hold it for high blows, hold down as well for low ones. Block at the very last moment for a **perfect block**,
  and it is your turn.
- **Throw.** The answer to someone who only blocks. Hold back while you throw to go the other way. Grabbed yourself? Press
  throw at once to break free.
- **Power Up.** Spend a bar of meter to hit 10 % harder for ten seconds. It stacks twice.
- **Execution.** When the other one stands dazed, finish it.

## Controls

| Action | Controller (Xbox layout) | Keyboard |
|---|---|---|
| Walk / jump / crouch | left stick or D-pad | `A` `D` / `W` / `S` |
| Front punch / back punch | `X` / `Y` | `U` / `I` |
| Front kick / back kick | `A` / `B` | `J` / `K` |
| Block | `RT` or `RB` | `L` |
| Throw | `LB` | `O` |
| Dash | forward twice / back twice | `D` `D` / `A` `A` |
| Power Up | `R3` | `Y` |
| Execution | `A` | `J` |
| Pause | `Menu` | `Esc` |

Xbox-style, PlayStation and Switch 2 controllers work. Every button can be changed under **Controls**.

## Install

The same game is in two places. Take whichever is faster for you; players of both can fight each other online.

**From itch.io**

1. Open the [game's page on itch.io](https://maratlee1031.itch.io/shadowbound).
2. Best: install it with the free [itch app](https://itch.io/app). It keeps the game up to date and downloads only what has
   changed. Or download the zip, unpack it and start `Shadowbound.exe`.

**From GitHub**

1. Open the [latest release](https://github.com/maratlee1031/Shadowbound/releases/latest) and download only `install.bat`, into an empty folder.
2. Double-click it. It downloads the game, joins its parts and unpacks it. If the download breaks off, start it again and it
   goes on from there.
3. Start `Shadowbound.exe` in the new `Shadowbound` folder. This copy does not update itself.

If Windows shows "Windows protected your PC", choose **More info → Run anyway** (the files are not signed).

| You need | |
|---|---|
| Windows | 10 or 11, 64-bit |
| Graphics card | DirectX 12 with Shader Model 6 |
| Disk space | about 8 GB, and 15 GB while it is being installed |
| To play with | a keyboard, or up to two controllers |

## How it is written

Shadowbound runs on Unreal Engine 5, but the fight itself is a plain C++ core that knows nothing of the engine. How the two
work together, the object-oriented design behind it, the tests, how to build it and who wrote what:
**[docs/CODE.md](docs/CODE.md)**.

## Credits

- Characters, animations, effects and maps: packs from Fab and Epic's Paragon, used under their licences.
- BLOOD MOON GARDEN: ["KCISA - Yun Seon-do Garden: Seyeonjeong"](https://www.fab.com/listings/1b218798-b574-4353-82a7-0ae8bc253ff9) by the
  Korea Culture Information Service Agency (KCISA), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), lit anew as a
  night under a red moon.
- SHURA's fox mask: "Golden Kitsune Mask" by TavisMelancholy,
  https://sketchfab.com/3d-models/golden-kitsune-mask-a7d01a71fc574f40b4e7859eedc8be6c (Sketchfab Free Standard licence),
  reshaped to his face and recoloured. His black and gold katana and its scabbard are our own
  (`unreal/Shadowbound/Tools/make_katana.py`, `make_scabbard.py`).
- The select screen's weapon icons: Lorc, Delapouite and Skoll, https://game-icons.net,
  [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/), recoloured by `tools/make_emblems.py`.
- How the wireless Switch 2 controllers speak: [joycon2cpp](https://github.com/TheFrano/joycon2cpp) by TheFrano and
  [joycon2-connector](https://github.com/Misaka10571/joycon2-connector) by Misaka10571, MIT licence, Copyright (c) 2025 Frano.
- Music in the fights: "Incantation", "Desperation" and "Penumbra" by Scott Buckley, https://www.scottbuckley.com.au,
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), slowed down, darkened and with a drum beat of our own; the temple
  stage's is "Boss_Koto" by G_P, https://opengameart.org (CC0).
- Other music in the game's files, shortened: "The Summoning", "Juggernaut" and "A Dragon's Lullaby" by Scott Buckley and
  "Samurai" by TAD, https://opengameart.org/content/samurai (all CC BY 4.0); "Drums of Dawn" by Tomasz Kucza,
  https://opengameart.org/content/drums-of-dawn, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/); "Battle
  Percussions" by Valerio Pellegri, https://valeriopellegri.itch.io/battlepercussions; two pieces by Tozan (CC0).
- Sounds: mixed by us from CC0 recordings on https://opengameart.org, among them those of Ben Jaszczak and Brian Nelson,
  StarNinjas, qubodup, rubberduck, TinyWorlds and Kenney. Voices and a few sounds were made with https://elevenlabs.io.
- The controllers on the Controls page: TheHoodieGuy02, https://opengameart.org (CC0).
- The big words (ROUND, FIGHT, the names) are our own letters, drawn by `tools/make_lettering.py`.
- Shadowbound uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of
  America and elsewhere. Unreal® Engine, Copyright 1998 - 2026, Epic Games, Inc. All rights reserved.
