# Team and Work Split

## Game flow

```
Title -> Select -> Arena (one or more rounds) -> Result
           ^                                       |
           +---------- rematch / back to select ---+
```

Each screen is a map under `/Game/SD/Maps/` with its own GameMode. Screens are changed with
`USDGameInstance::OpenScreen(...)`.

## Areas

| Area | Owner | Scope | Files and maps | Design |
|---|---|---|---|---|
| Fight core | 李允翔 | moves, hit detection, supers, finisher, cinematic camera, effects | `src/fight/*`, `data/kombat*.json`, `SDFightGameMode.*` (puts the parts together), `SDFightPart.*`, `SDFightCamera.*`, `SDFightFx.*`, `SDIntroShot.*`, `SDVictoryShot.*`, `SDInputSources.*`, `SDArenaStage.*`, `SDScriptedRun.*`, `SDFighterActor.*`, `SDAnimInstance.*`, map `Arena` | State pattern for fighter states; data-driven moves; each side's controls are an `InputSource` (Strategy); the camera and the effects listen to the fight (Observer); each part of the picture is a `USDFightPart` component |
| Screens | 鄭宇辰 | title, character select, result, pause menu | `SDTitleGameMode.*`, `SDSelectGameMode.*`, `SDResultGameMode.*`, `SDScreenWidget.*` and the screen widgets; maps `Title`, `Select`, `Result` | Screen widgets derive from `USDScreenWidget`, which handles move / confirm / back |
| Fight HUD | 黃雋諺 | health and meter bars, combo counter, rounds and timer, round announcements, sound | `SDHUD.*`, `SDFightHUDWidget.*`, `SDHudPart.*`, `SDHealthBar.*`, `SDMeterBar.*`, `SDComboCounter.*`, `SDRoundClock.*`, `SDPortrait.*`, `SDPortraitStudio.*`, `SDRoundManager.*`, `SDAnnouncer.*`, `SDWordBoard.*`, `SDFateStage.*` | Observer pattern via `ISDFightObserver`; every HUD piece derives from `USDHudPart` |
| CPU opponent | 鄭宇辰 | easy / normal / hard AI | `src/fight/CpuController.*`, `tests/test_cpu.cpp` | Strategy pattern via `InputSource` |

Every file and map has one owner. The shared interfaces below are changed only when all three agree.

## Shared interfaces

### USDGameInstance (`Source/Shadowbound/SDGameInstance.h`)

Survives map changes and carries data between screens: the match setup from Select to Arena, and the
match result from Arena to Result.

```cpp
USDGameInstance* GI = USDGameInstance::Get(this);

// Select
for (const FSDCharacterInfo& C : GI->GetRoster()) { /* C.Id, C.Name */ }
FSDMatchSetup Setup;
Setup.Characters[0] = TEXT("murdock");
Setup.Characters[1] = TEXT("murdock");
GI->SetMatchSetup(Setup);
GI->OpenScreen(ESDScreen::Fight);

// Result
const FSDMatchResult& R = GI->GetMatchResult();   // Winner, RoundsWon[2], Finish, MaxCombo[2]
```

The fight reads the setup when it starts. Opened directly from the editor, Arena uses Murdock vs Murdock.
The characters are the ones in `data/kombat.json` (`murdock`, `monk`, `oni`, `knight`, `twinblast`, `aurora`, `countess`, and the hidden ones with a `"base"`).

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
		// E.Type: Hit, Block, Launch, Knockdown, Throw, FatalBlow, Armor, FinishHim, Fatality, KO
	}
};
```

Round flow (`USDRoundManager`):

1. On start, call `Host->SetAutoRestart(false)`. Without a round manager the host restarts the fight 7 s after a KO.
2. Round intro: `SetFightPaused(true)`, show ROUND n / FIGHT, then `SetFightPaused(false)`.
3. `FinishHim` calls the EXECUTION, in every round. A `Fatality` event (the execution, `Frames` long) or a `KO`
   gives the round to the attacker.
4. If nobody has `RoundsToWin` yet, call `Host->StartRound()` after a short delay (meter carries over).
5. Otherwise fill an `FSDMatchResult` and call `Host->EndMatch(Result)`; this opens the Result screen.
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
- The game starts in Arena; `GameDefaultMap` in `Config/DefaultEngine.ini` moves to Title once it exists.

## Fonts

All text in the game is English, so no font with Chinese glyphs is needed. `USDScreenWidget` gives
every screen the same fonts:

- `MenuFont`: Bahnschrift (SemiLight / SemiBold Condensed), loaded from the Windows fonts folder.
- `BodyFont`: the engine's default font.
- Icons: Segoe Fluent Icons, also from the Windows fonts folder.
- `TitleFont`: Road Rage, read from `raw_assets/font/Road_Rage/`. It is licensed for personal use
  only, so it stays out of the repository; without it the title falls back to `BodyFont`.

The fight HUD uses Trajan Pro (regular and bold), read from `raw_assets/font/trajan/` and drawn squeezed
to 72% of its width so it stands tall and narrow. It is not in the repository either; without it the HUD
uses Bahnschrift Condensed.

The announcer's big words (ROUND, FIGHT, EXECUTION, WINS) use Windows' Playbill (`PLAYBILL.TTF`), a tall
narrow slab face, drawn with an MK-style fire fill; without it they use the HUD font.
Slate ignores `LetterSpacing` for this face, so `FSDHudCanvas` spaces its letters by hand: `Measure` adds the
spacing and `DrawLine` draws one letter at a time. Big words get 90 by default.

No font files are kept in the repository.

## The dark stage

When the announcer says WINS, TIME or EXECUTION, `USDFateStage` hides every actor that is not a fighter
(or held by one), a plain `AActor` effects holder, or tagged `SDKeep`, and lights the fighters with its own
spot lights. ROUND is said on black alone (the fighters hidden too). Then the stage and the fighters come
back, the camera goes from the left fighter's face to the right one's and out to the fight's view
(`ISDFightHost::PlayIntroShot`), and FIGHT is said on the lit stage. The stage also comes back while a
fatality plays. Every word fades in and fades out. All the calls stand in the world on a board behind the fighters (`USDWordBoard`), so the fighters are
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
