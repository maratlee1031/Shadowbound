# Team and Work Split

## Game flow

```
Title -> Select -> Arena (one or more rounds, then the result over the last picture)
           ^                                       |
           +---------- rematch / back to select ---+
```

Each screen is a map under `/Game/SD/Maps/` with its own GameMode. Screens are changed with
`USDGameInstance::OpenScreen(...)`.

## Areas

| Area | Owner | Scope | Files and maps | Design |
|---|---|---|---|---|
| Fight core | 李允翔 | moves, hit detection, supers, finisher, cinematic camera, effects | `src/fight/*`, `data/kombat*.json`, `SDFightGameMode.*` (puts the parts together), `SDFightPart.*`, `SDFightCamera.*`, `SDFightFx.*`, `SDIntroShot.*`, `SDKillFilm.*` (`data/films.json`), `SDAfterimage.*`, `SDInputSources.*`, `SDArenaStage.*`, `SDStageWarmup.*`, `SDScriptedRun.*`, `SDFighterActor.*`, `SDBlade.*`, `SDWeaponGlow.*`, `SDSwingTrail.*`, `SDAnimInstance.*`, `SDFootPlant.*`, `SDHandGrip.*`, `SDRetargetLook.*`, `SDBoostAura.*`, `SDBloodBurst.*`, `SDShockwave.*`, `SDFightStage.*`, `SDPlaceStage.*`, `SDMovePair.*`, `SDPhotoGameMode.*`, the packing (`SDFiles.*`, `SDCookList.*`, `Shadowbound.Build.cs`), the move lessons (`src/fight/MoveGuide.*`, `tests/test_move_guide.cpp`, `SDMoveCoach.*`, `SDMovePicker.*`, `SDPadLesson.*`), the powers and the gauntlet, "Conquest" on the screen (`src/fight/Power.*`, `src/story/Gauntlet.*`, `tests/test_gauntlet.cpp`, `SDGauntlet.*`, `SDGauntletPage.*`, `SDGauntletCard.*`, `SDGauntletResult.*`, `SDPowerFx.*`, `SDPowerMarks.*`), map `Arena` | State pattern for fighter states; each power is a class of its own (`ThunderPower`, `LeechPower`, `BlinkPower` from `Power`) that a fighter is given a list of; data-driven moves; each side's controls are an `InputSource` (Strategy); the camera and the effects listen to the fight (Observer); each part of the picture is a `USDFightPart` component |
| Screens | 鄭宇辰 | title, character select, result, pause menu | `SDTitleGameMode.*`, `SDSelectGameMode.*`, `SDFightMenu.*` (`SDPauseMenu.*`, `SDResultMenu.*`), `SDLoadingScreen.*`, `SDLoadingRing.*`, `SDPreload.*`, `SDSelectStrip.*` (`SDLevelPicker.*`, `SDStagePicker.*`), `SDEmblemColumn.*`, `SDShowcaseFighter.*`, `SDMenuGameMode.*`, `SDTitlePage.*` (`SDTitleMenuPage.*`, `SDControlsPage.*`, `SDProfilePage.*`, `SDProfileSheet.*`, `SDPicturePage.*`, `SDPhoto.*`, `SDNamePage.*`), what each player has done (`src/story/PlayerRecord.*`, `tests/test_record.cpp`, `SDProfile.*`), `SDScreenWidget.*` and the screen widgets; maps `Title`, `Select` | Screen widgets derive from `USDScreenWidget`, which handles move / confirm / back |
| Fight HUD | 黃雋諺 | health and meter bars, combo counter, rounds and timer, round announcements, sound | `SDHUD.*`, `SDFightHUDWidget.*`, `SDHudPart.*`, `SDHealthBar.*`, `SDMeterBar.*`, `SDComboCounter.*`, `SDRoundClock.*`, `SDPortrait.*`, `SDPortraitStudio.*`, `SDRoundManager.*`, `SDAnnouncer.*`, `SDSubtitle.*` (what a fighter says, `words` in `data/sounds.json`), `SDLettering.*` (`tools/make_lettering.py`), `SDWordBoard.*`, `SDFateStage.*` | Observer pattern via `ISDFightObserver`; every HUD piece derives from `USDHudPart` |
| CPU opponent | 鄭宇辰 | easy / normal / hard AI | `src/fight/CpuController.*`, `tests/test_cpu.cpp` | Strategy pattern via `InputSource` |

Every file and map has one owner. The shared interfaces below are changed only when all three agree.

## Shared interfaces

### USDGameInstance (`Source/Shadowbound/SDGameInstance.h`)

Survives map changes and carries data between screens: the match setup from Select to Arena.

```cpp
USDGameInstance* GI = USDGameInstance::Get(this);

// Select
for (const FSDCharacterInfo& C : GI->GetRoster()) { /* C.Id, C.Name */ }
FSDMatchSetup Setup;
Setup.Characters[0] = TEXT("murdock");
Setup.Characters[1] = TEXT("murdock");
GI->SetMatchSetup(Setup);
GI->OpenScreen(ESDScreen::Fight);
```

The fight reads the setup when it starts. Opened directly from the editor, Arena uses Murdock vs Murdock.
The characters are the ones in `data/kombat.json` (`murdock`, `monk`, `oni`, `knight`, `twinblast`, `cyborg`, and the hidden ones with a `"base"`).

### ISDFightHost / ISDFightObserver (`Source/Shadowbound/SDFightInterfaces.h`)

`ASDFightGameMode` implements `ISDFightHost`: current status (health, meter, combo), start a round,
pause, end the match. Anything that needs fight events implements `ISDFightObserver` and registers
with the host.

```cpp
UCLASS()
class USDFightHUDWidget : public UUserWidget, public ISDFightObserver
{
	GENERATED_BODY()
protected:
	virtual void NativeConstruct() override
	{
		Super::NativeConstruct();
		if (ISDFightHost* Host = ISDFightHost::Get(this)) Host->AddFightObserver(this);
	}
	virtual void NativeDestruct() override   // must unregister: the host holds a raw pointer
	{
		if (ISDFightHost* Host = ISDFightHost::Get(this)) Host->RemoveFightObserver(this);
		Super::NativeDestruct();
	}
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override
	{
		Super::NativeTick(Geometry, DeltaTime);
		if (ISDFightHost* Host = ISDFightHost::Get(this))
		{
			const FSDFightStatus S = Host->GetFightStatus();   // S.Fighters[i].HealthFraction(), ...
		}
	}
	virtual void OnFightEvent(const FSDFightEvent& E, const FSDFightStatus& S) override
	{
		// E.Type: Hit, Block, Launch, Knockdown, Throw, ThrowEscape, FinishHim, Fatality, KO
	}
};
```

Round flow (`USDRoundManager`):

1. On start, call `Host->SetAutoRestart(false)`. Without a round manager the host restarts the fight 7 s after a KO.
2. Round intro: `SetFightPaused(true)`, show ROUND n / FIGHT, then `SetFightPaused(false)`.
3. `FinishHim` calls the EXECUTION, in every round. A `Fatality` event (the execution, played while the status
   says `bExecuting`) or a `KO` gives the round to the attacker. The execution's last picture stays up till the next round.
4. If nobody has `RoundsToWin` yet, call `Host->StartRound()` after a short delay (meter carries over).
5. Otherwise fill an `FSDMatchResult` and call `Host->EndMatch(Result)`; the fight stands still and the result
   (`ASDResultMenu`) comes up over it.
6. On time-out the higher health wins, with `Finish = ESDFinishKind::TimeOver`.

The pause menu uses `SetFightPaused` as well.

### InputSource (`src/fight/InputSource.h`)

Plain C++, no Unreal needed. Returns one fighter's input for each frame (1/60 s).

```cpp
class CpuEasy : public sd::fight::InputSource {
public:
    sd::fight::FrameInput nextInput(const sd::fight::Fight& fight, int self) override;
};
```

Can be unit-tested in `tests/` by letting two CPUs fight. The fight GameMode gives each side one
`InputSource`: a pad (`FSDPadInput`), the CPU (`CpuController`), the training dummy (`FSDDummyInput`)
or a script (`FSDScriptInput`).

## Placeholders

- `SDHUD.cpp` still draws the developer's lines with `DrawText` (what the controls read, the controls band), only when the game is started with `-sddevhud`.
- Sound: `USDAnnouncer` plays a voice clip for each word if one exists in `Content/SD/Sounds/Announcer/`
  (`Round1`, `Round2`, `Round3`, `Fight`, `Execution`, `Time`, `Wins`); there are no clips yet.

## Fonts

All text in the game is English, so no font with Chinese glyphs is needed. `USDScreenWidget` gives
every screen the same fonts:

- `MenuFont`: Bahnschrift (SemiLight / SemiBold Condensed), loaded from the Windows fonts folder.
- `BodyFont`: the engine's default font.
- Icons: Segoe Fluent Icons, also from the Windows fonts folder.
The fight HUD (names, numbers, clock, combo, the plate with the winner's name) uses `MenuFont` too. The big words are
not a font at all: see the next section.

No font files are kept in the repository.

## The announcer's letters

The fighters' names, ROUND, FIGHT and EXECUTION are in our own letters, not a font: `tools/make_lettering.py` draws
them into `data/ui/lettering/` (run it again after changing a letter) and `FSDLettering` puts words together from
them. Only capitals and 0-3 are there; a word with anything else in it is drawn with the font, as before.
`M_WordBoard` (`Tools/make_word_material.py`) shows the names equally bright on every stage.

## The boost's light and the blows

`USDBoostAura` draws the light round a boosted fighter: four copies of its body, each a little further out, of which
`M_BoostAura` shows only the rim. The body marks its own pixels in the custom depth's stencil (10 left, 11 right), and
nothing is drawn over them, so it keeps its colours. The colour is `"glow"` in `data/showcase.json`.
A blow has no flash, only small, strong ripples of bent air (`ASDShockwave`, `M_Shockwave`). The fight's
blood is our own (see Blood). An execution bleeds the pack's liquid blood as well:
`ASDBloodBurst`, simulated, from the BloodFX_Alembic pack; how much is in its table `Of`, and its dark wet colour is
`M_ExecutionBlood` (`Tools/make_blood_material.py`). Neither pack is in git; without
them plain drops stand in. An execution's last
blow (`FightEvent::last`) also flashes the whole picture black and white (`USDFightFx::FlashFrames`, the Vefects pack's
impact frames, not in git either).

## Controllers

`FSDControls` asks `FSDPadDevices` for every pad and never knows what kind it is (`FSDPadDevice`): Xbox pads come through XInput, all
others on a cable or paired in Windows through DirectInput, and the wireless Switch 2 controllers (Joy-Con 2, Pro Controller 2) through
`FSDSwitch2Pads` (a pair of Joy-Con 2 is one pad, once both halves are there). Windows cannot pair those, so the game speaks to them itself over Bluetooth Low Energy: `SDBlueRadio` is plain C++
and WinRT, has a thread of its own and never makes the game wait. The Controllers page (`USDPadsPage`, on the main menu) switches the
search on and off. `-sdswitch2test` checks the bytes without a controller. How they speak was found out by TheFrano (joycon2cpp) and
Misaka10571 (joycon2-connector), MIT licence, Copyright (c) 2025 Frano; ours is written anew after theirs.

## The ends of a stage

`FSDPlace::HalfWidth` ends the fight's stage earlier where the map has less room (DOJO: 640 cm, before its pillars;
BONE CRYPT: 400 cm, before its walls).

The BONE CRYPT, the DROWNED GATE and the BLOOD MOON GARDEN (`dungeon`, `canal`, `lotus` in `SDPlaceStage.cpp`) are seen through cameras set by hand in
their maps (each named `SD_Center` there). `FSDPlace::FrontFill` is a soft light before the fighters that goes with them.
`FSDPlace::StageLamps` are our own lamps over the stage, from where the place's light comes: they throw the fighters' shadows on
its ground, without which the two look pasted over the picture. The fighters' feet are always at height 0, so the ground there must
be level: `Pressed` flattens a dipping floor (the BONE CRYPT's), `Ground` lays a level piece in the place's own material over an uneven
one (the BLOOD MOON GARDEN's). `FSDPlaceTuning::SkyColor`, `SunColor` and `bNoClouds` make that one's red sky, `FSDPlace::Moon` hangs
the moon in it (`M_BloodMoon`; `Tools/draw_blood_moon.py` and `draw_blood_clouds.py` draw it and its clouds, `Tools/make_blood_moon.py` brings them in), and `FSDPlace::Mist` lays the DROWNED GATE's mist.

`FSDClearView` hides, for as long as a shot of an execution lasts, what of the place stands before its camera.

Everybody who blinks behind the other (`behindAt`, `vanish`) sets off in the same stance (`reach`: SHURA's), so the blur they
leave (`ASDAfterimage`) looks the same. A throw whose attacker blinks behind the victim needs room there: in a corner the fight core moves both of them out
first (`Fight::takeHold`).

## Nothing is read while the fight runs

`FSDPreload` is given the path of everything a map will need (each fighter's clips from `CharacterData::clips()`, the
effects, the sounds; on the select screen all six fighters), reads it, waits for the textures, and has the effects play
once behind the loading screen, so their shaders are built too. `SDLoadingScreen` stays up until it is done. A new effect
must be added to `USDFightFx::WantAll`, or its first use stutters; the log says `[SD] clip ... read as it is played` for a
clip that was missed. Do not switch a sky light off and on, or change a light's reach, while the fight runs: both stop the
game for a moment (`USDFateStage` dims the sky light instead).

## Stage speed

`-sdprofile=N` writes what the graphics card spent fight frame N on to the log; the log also has the frame rate
every second (`[SD] fps`). In the DOJO two thirds of a frame went into lamp shadows, drawn again every frame.
`FSDPlaceTuning::bVirtualShadows` gives a place virtual shadow maps instead, which redraw only what moves:
25 -> 52 frames a second at 1080p on an RTX 3060 Laptop, and the picture looks the same. A place with few
lamps is faster without (an unfinished building we tried: 110 against 90). The setting goes back when the map is left.

## Pictures of the characters and the stage

`ASDPhotoGameMode` takes still pictures: open `/Game/SD/Maps/Select?game=/Script/Shadowbound.SDPhotoGameMode` with
`-sdphoto=oni:<clip>,...` for characters from every side, or `-sdphotoplace=dojo` for the stage all round.

## Executions filmed shot by shot

`data/films.json` gives an execution its own film, by the killer's clip: a list of shots, each from one moment of the
clip (`from`, in seconds) to the next, with what it looks at (`who`, `bone`, `up`), from where (`yaw`, `pitch`, `far`),
the lens (`fov`, `blur`, `focus`, `light`) and the speed (slow motion). A pair of numbers goes from the first to the
second over the shot. A first shot with `hold` stays that many
seconds on the killer's face before the clip starts: no blow lands meanwhile. The file is read each time, so a film can be changed while the game runs. `FSDKillFilm` plays it
for `USDFightCamera`; an execution with no film has the plain three cuts.
A film has three to five shots, nearly all of both fighters (`who`: `both`): a cut only where the action turns, and
between two cuts the camera travels round them (`keep`: the next shot goes on from this one). `bust` looks at the two
from the hips up; the camera backs away by itself before a head would leave the picture. `head_cut`, `head_falls` and
`head_flies` (cm/s: on past the victim, away from the camera, up) take a head off.
`lit_from: -1` puts the key light on the other side, for a blade or a shield that would throw it straight into the lens.
`FSDClearView` takes out what stands before the camera, and the lamps that hang right over the two with their light.

## Weapons and coats

The weapons' materials (the katana's temper line and cord grip, the twin blades' folded steel, the knife's pattern, the
Knight's gold knots) are made by `Tools/make_weapon_materials.py` and named by `"material"` in a prop in
`data/kombat.json`. Coats and capes only sway: `ASDFighterActor::LetClothSwing` holds the cloth near the body
(`kClothReach`, `kClothShare`), so that a throw can't turn a coat over its wearer's head.

A sword held in both hands hangs from the right one. The clips were recorded on a body with other arms, so the left hand
would close beside the grip: `FSDHandGrip` reaches it the rest of the way, in the animation's last step, whenever the clip
has the hand near the grip. The grip's two ends are `"pommel"` and `"guard"` of the prop in `data/kombat.json`.

## Blood

`ASDBlood` is the fight's blood: threads thrown out by a blow, strings that run off a wound (`Feed`: one thread fed at its end,
thinner the faster it falls, torn where it is thin), and specks where a fine drop lands. All that lands goes into
`USDBloodFloor`: how thick the blood stands in every 1.25 cm square of the stage. Where it is thicker than the floor holds, it
runs on, so pools grow while they are fed and two that touch become one. It is drawn by one sheet, `M_BloodFloor`
(`Tools/make_blood_floor_material.py`).

## Powers and the gauntlet

A `Fighter` holds a list of `Power`s. When its blow lands, `Fighter::strengthen` lets each of them change the `Strike` (more
damage, health won back, a longer stun), and what they did goes out with the blow's own `FightEvent` (`powers`), so the picture
(`USDPowerFx`) and the sound need not know the rules. A new power is one class and one line in `Power::make`.

`GauntletRun` has the rules of a run: who comes next, with what, what there is to take. `USDGauntlet` keeps it between the
fights. To try things: `-sdgauntlet=oni -sdseed=3 -sdgauntletat=4` (as if four were beaten), `-sdpowers=thunder:1,blink:3|leech:2`
in any fight, `-sdresultpress` (a run that plays on by itself).

## Settings and names

`FSDSettings` keeps the settings and the player's name (`USDNamePage`, from the Profile page; `sd::net::tidyName` says what a name
may be). `USDSettingsPage` is also opened over a fight, by the pause menu (`ASDFightMenu::OpenSettings`,
`USDFightSettings`). `-sdpausepress=down,ok` tries the pause menu by itself.

## The player and their guest

A computer has one player: their name, their picture and their record (`sd::story::PlayerRecord`, kept by `USDProfile`). Whoever
plays against them on the same computer is a guest, of whom nothing is kept. `FSDControls::HomeSide` says on which side the
player sits: with the first pad, wherever that goes on the Choose Sides page. `FSDSettings::Called(side)` is the name a side goes by.

`USDProfileSheet` paints the Profile page in one piece (its tall pictures come from `tools/make_profile_pictures.py`).
`USDPicturePage` changes the picture: a fighter's face, or a photo from the computer. `FSDPhoto` asks Windows for the file,
reads it the way up the camera held it and cuts the square out; it is kept as `Saved/Photo.png`. Tests: `-sdpage=profile`,
`-sdpage=picture`, `-sdphoto=file` (instead of the window), `-sdname=Lee`, `-sdstorysave=name` (another record and photo).

## Lessons

`MoveGuide` makes a lesson for each thing a character can do, the easiest first: getting about (jumps, crouch, dashes),
defence (the guard standing and crouching, the perfect block, out of a throw, up from the floor with a blow), attacks, throws,
jump and dash attacks, strings (the short ones first), specials, the boost, the executions. Each lesson holds a `LessonGoal` that says
when it has been done; a new kind of lesson is a new goal. `LessonDrill` keeps the fight ready for it: a full meter, a dazed
opponent, or a `LessonPartner` that walks up and does what is to be defended against. A defence that has its moment
(`MoveLesson::Needs::when`) is shown on the pad when that comes (`LessonDrill::isNow`).

## Packing the game

`Config/DefaultGame.ini` says how the game is packed (Shipping, six maps, one compressed container). Most assets are
loaded by name, which the packager can't see, so `FSDCookList` tells it: the characters that can be chosen with all their
clips, and every `"/Game/..."` in the module's source. An asset named in any other place must be added there. `data/` goes
along as plain files (`Shadowbound.Build.cs`); `FSDFiles` finds it in the editor and in the packed game alike.

The packed game goes on the GitHub release page, in parts under 2 GB with `install.bat`, never in git.

## The dark stage

When the announcer says WINS, TIME or EXECUTION, `USDFateStage` hides every actor that is not a fighter
(or held by one), a plain `AActor` effects holder, or tagged `SDKeep`, and lights the fighters with its own
spot lights. ROUND is said on a black picture (`ISDFightHost::HoldBlack`, drawn on the screen over it); the
stage is drawn behind the black meanwhile, so it finishes loading out of sight, and the fight's view only
comes up once `FSDStageWarmup` says it is ready (textures and meshes streamed in, shaders built, its light
settled for a second; at most 8 s). Then the camera goes from the left fighter's face to the right one's and out to the fight's view
(`ISDFightHost::PlayIntroShot`), and FIGHT is said on the lit stage. Neither side can move until the word has gone and the bars are there
(`ISDFightHost::HoldInputs`). The stage also comes back while a
fatality plays. Every word fades in and fades out. All the calls but ROUND and FIGHT stand in the world on a board behind the fighters (`USDWordBoard`), so the fighters are
always in front of the words. Anything spawned that must stay visible then (a stage's own effects) should
carry the `SDKeep` tag.

## Working on the repository

- Commits are made on this computer under each author's own name:
  ```
  git -c user.name="<name>" -c user.email="<GitHub email>" commit -m "..."
  ```
  The email must be a verified email of the author's GitHub account (or its noreply address).
- Before committing: `build_tests.bat` passes, and the Unreal project compiles.
- Unreal classes go in `unreal/Shadowbound/Source/Shadowbound/`. Core C++ goes in `src/fight/`
  and its `.cpp` files are added to `CMakeLists.txt` and `build_tests.bat`.
- Maps (`.umap`) cannot be merged; only the owner saves a map.
- Animation packs, `*.fbx` and downloaded archives are git-ignored and stay out of the repository.
- Code, comments and all in-game text are in English. There is no Chinese in the game.
