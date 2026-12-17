#include "SDFightGameMode.h"

#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFightCamera.h"
#include "SDFightFx.h"
#include "SDFightStage.h"
#include "SDFighterActor.h"
#include "SDGameInstance.h"
#include "SDHitSpark.h"
#include "SDHUD.h"
#include "SDInputSources.h"
#include "SDIntroShot.h"
#include "SDPauseMenu.h"
#include "SDVictoryShot.h"

using namespace sd::fight;

ASDFightGameMode::ASDFightGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = ASDHUD::StaticClass();
	Events.Owner = this;
	FightCamera = CreateDefaultSubobject<USDFightCamera>(TEXT("FightCamera"));
	Effects = CreateDefaultSubobject<USDFightFx>(TEXT("Effects"));
	IntroShot = CreateDefaultSubobject<USDIntroShot>(TEXT("IntroShot"));
	VictoryShot = CreateDefaultSubobject<USDVictoryShot>(TEXT("VictoryShot"));
}

void ASDFightGameMode::BeginPlay()
{
	Super::BeginPlay();
	try
	{
		const std::string Data = std::string(SD_REPO_DIR) + "/data/";
		Library = MakeUnique<KombatLibrary>(KombatLibrary::fromFiles(Data + "kombat.json", Data + "kombat_clips.json"));
	}
	catch (const std::exception& Ex)
	{
		UE_LOG(LogTemp, Error, TEXT("[SD] cannot load the fight data: %s"), UTF8_TO_TCHAR(Ex.what()));
		return;
	}
	for (const std::string& Problem : Library->validate())
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] data: %s"), UTF8_TO_TCHAR(Problem.c_str()));
	}

	// the two characters: from the select screen when the game came through it (the command line still wins)
	TUniquePtr<InputSource> Cpu;   // the computer, when it plays the right side
	if (const USDGameInstance* GI = USDGameInstance::Get(this); GI && GI->HasMatchSetup())
	{
		for (int32 i = 0; i < 2; ++i)
		{
			const std::string Id = TCHAR_TO_UTF8(*GI->GetMatchSetup().Characters[i]);
			if (Library->characters().count(Id) > 0)
			{
				CharacterIds[i] = Id;
				Skins[i] = GI->GetMatchSetup().Skins[i];
			}
		}
		// 1P vs 2P: the second pad plays the right side
		bSecondPlayer = !GI->GetMatchSetup().bVersusCpu;
		if (bSecondPlayer && !UGameplayStatics::GetPlayerController(this, 1))
		{
			UGameplayStatics::CreatePlayer(this, 1, true);
		}
		// 1P vs CPU (practice keeps the dummy)
		if (GI->GetMatchSetup().bVersusCpu && !GI->GetMatchSetup().bPractice)
		{
			Cpu = MakeUnique<CpuController>(CpuProfile::forLevel(GI->GetMatchSetup().CpuLevel), static_cast<uint32>(FMath::Rand()));
		}
	}
	// -sdcpu=0..2: the computer on the right at that level (easy, normal, hard), from the editor too
	int32 CpuLevel = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdcpu="), CpuLevel) && CpuLevel >= 0)
	{
		Cpu = MakeUnique<CpuController>(CpuProfile::forLevel(CpuLevel), static_cast<uint32>(FMath::Rand()));
		bSecondPlayer = false;
	}
	FString Chars;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdchars="), Chars, false))
	{
		FString L, R;
		if (Chars.Split(TEXT(","), &L, &R)) { CharacterIds[0] = TCHAR_TO_UTF8(*L); CharacterIds[1] = TCHAR_TO_UTF8(*R); Skins[0] = Skins[1] = 0; }
	}
	// the place: picked on the select screen (-sdstage=temple|forest|arena from the command line wins)
	FString StageId = TEXT("arena");
	if (const USDGameInstance* GI = USDGameInstance::Get(this); GI && GI->HasMatchSetup())
	{
		StageId = GI->GetMatchSetup().Stage;
	}
	FParse::Value(FCommandLine::Get(), TEXT("sdstage="), StageId);
	Stage = FSDFightStage::Make(GetWorld(), StageId, Fight ? Fight->stageHalfWidth() : 750.0);

	// the two bodies
	for (int32 i = 0; i < 2; ++i)
	{
		ASDFighterActor* A = GetWorld()->SpawnActor<ASDFighterActor>();
		const CharacterData& Ch = Library->character(CharacterIds[i]);
		// the look picked on the select screen: another model, with more of its parts left out
		const CharacterData::Skin* Look = Skins[i] >= 1 && Skins[i] <= int32(Ch.skins.size()) ? &Ch.skins[Skins[i] - 1] : nullptr;
		A->Setup(UTF8_TO_TCHAR(Ch.animFolder.c_str()), UTF8_TO_TCHAR((Look ? Look->mesh : Ch.mesh).c_str()),
			i == 0 ? FLinearColor(0.8f, 0.75f, 0.7f) : FLinearColor(0.15f, 0.15f, 0.18f), Ch.meshScale);
		TArray<FString> Hidden;
		for (const std::string& Word : Ch.hideMaterials)
		{
			Hidden.Add(UTF8_TO_TCHAR(Word.c_str()));
		}
		for (const std::string& Word : Look ? Look->hideMaterials : std::vector<std::string>())
		{
			Hidden.Add(UTF8_TO_TCHAR(Word.c_str()));
		}
		A->HideMaterials(Hidden);
		for (const FSDPropInfo& P : FSDPropInfo::Of(Ch, Skins[i]))
		{
			A->AddProp(P, Hidden);
		}
		Fighters.Add(A);
	}
	// one thrown or executed plays the attacker's clip for it
	for (int32 i = 0; i < 2; ++i)
	{
		Fighters[i]->FindClipsIn(UTF8_TO_TCHAR(Library->character(CharacterIds[1 - i]).animFolder.c_str()));
	}

	// the parts that show the fight
	FightCamera->Begin(GetWorld(), Fighters, IntroShot, VictoryShot);
	// a stage with a view of its own is filmed from there (-sdcloseview: the close side view on it, for testing)
	FSDStageShot Shot;
	if (Stage && Stage->GetShot(Shot) && !FParse::Param(FCommandLine::Get(), TEXT("sdcloseview")))
	{
		FightCamera->FilmFrom(Shot);
	}
	Effects->Begin(GetWorld(), Fighters, FightCamera);
	IntroShot->Begin(Fighters);
	VictoryShot->Begin(Fighters);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(FightCamera->GetCameraActor());
		// the mouse stays free (the game is played with keys, a pad or a phone): visible, not
		// locked to the window, so other windows can be used while it runs
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}

	FString Script;
	bScripted = FParse::Value(FCommandLine::Get(), TEXT("sdscript="), Script, false);
	Run.Read(FCommandLine::Get());
	FParse::Value(FCommandLine::Get(), TEXT("sddummy="), DummyMode);
	// training: chosen on the title screen (PRACTICE), or -sdtraining
	const USDGameInstance* SetupGI = USDGameInstance::Get(this);
	bTraining = FParse::Param(FCommandLine::Get(), TEXT("sdtraining"))
		|| (SetupGI && SetupGI->HasMatchSetup() && SetupGI->GetMatchSetup().bPractice);

	// each side's controls: the left is the player (or the script), the right the second player, the
	// computer or the training dummy
	if (bScripted)
	{
		TUniquePtr<FSDScriptInput> S = MakeUnique<FSDScriptInput>(Script);
		ScriptPlayer = S.Get();
		Inputs[0] = MoveTemp(S);
	}
	else
	{
		TUniquePtr<FSDPadInput> P = MakeUnique<FSDPadInput>(this, 0);
		Pads[0] = P.Get();
		Inputs[0] = MoveTemp(P);
	}
	if (bSecondPlayer)
	{
		TUniquePtr<FSDPadInput> P = MakeUnique<FSDPadInput>(this, 1);
		Pads[1] = P.Get();
		Inputs[1] = MoveTemp(P);
	}
	else if (Cpu && !bScripted)
	{
		Inputs[1] = MoveTemp(Cpu);
	}
	else
	{
		TUniquePtr<FSDDummyInput> D = MakeUnique<FSDDummyInput>(DummyMode);
		Dummy = D.Get();
		Inputs[1] = MoveTemp(D);
	}

	StartFight();
	if (Run.IsPreview())
	{
		Fighters[1]->SetActorHiddenInGame(true);
		// -sdweapon=/Game/.../Whip.Whip,Frank_Whip_,Frank_Whip_WPN_ : an animated weapon moving with the clips
		FString Weapon;
		TArray<FString> W;
		if (FParse::Value(FCommandLine::Get(), TEXT("sdweapon="), Weapon, false) && Weapon.ParseIntoArray(W, TEXT(",")) == 3)
		{
			Fighters[0]->AddAnimatedWeapon(W[0], W[1], W[2]);
		}
	}
	// Start / Esc: the pause menu (not in the scripted or preview runs, which play themselves)
	if (!bScripted && !Run.IsPreview())
	{
		GetWorld()->SpawnActor<ASDPauseMenu>();
	}
}

void ASDFightGameMode::StartFight()
{
	// the settings: a demo reel's segment, or else the command line
	const TCHAR* Src = Segment.IsEmpty() ? FCommandLine::Get() : *Segment;
	double Distance = 200.0;   // apart at the start (MK1: about the fighters' height)
	FParse::Value(Src, TEXT("sddistance="), Distance);
	Fight = MakeUnique<sd::fight::Fight>(*Library, CharacterIds[0], CharacterIds[1], Distance);
	ASDHitSpark::Preload();   // the first blow has its spark too
	// who hears of the fight's events, in this order: the observers (HUD, rounds, announcer), then the
	// camera, then the effects
	Fight->addListener(&Events);
	Fight->addListener(FightCamera.Get());
	Fight->addListener(Effects.Get());
	FightCamera->Watch(*Fight);
	Effects->Watch(*Fight);
	IntroShot->Watch(*Fight);
	VictoryShot->Watch(*Fight);
	for (TUniquePtr<InputSource>& In : Inputs)
	{
		if (In)
		{
			In->reset();   // a new round: the computer forgets what it planned
		}
	}
	if (!Segment.IsEmpty())
	{
		DummyMode = TEXT("stand");
	}
	FParse::Value(Src, TEXT("sddummy="), DummyMode);
	int32 Meter = 0;
	if (FParse::Value(Src, TEXT("sdmeter="), Meter) && Meter > 0)
	{
		Fight->fighter(0).addMeter(Fighter::kMeterMax);
	}
	if (Dummy)
	{
		Dummy->LoadPresses(Src);
	}
	int32 Hp = 0;
	if (FParse::Value(Src, TEXT("sdhp="), Hp) && Hp > 0)
	{
		Fight->fighter(0).takeDamage(Fight->fighter(0).health() - Hp);
	}
	double Shift = 0.0;   // both fighters moved along the stage (to try the corner)
	if (FParse::Value(Src, TEXT("sdshift="), Shift))
	{
		for (int32 i = 0; i < 2; ++i)
		{
			Fight->fighter(i).setX(Fight->fighter(i).x() + Shift);
		}
	}
	if (FParse::Value(Src, TEXT("sdhp2="), Hp) && Hp > 0)   // the other fighter's health (to try the finish)
	{
		Fight->fighter(1).takeDamage(Fight->fighter(1).health() - Hp);
	}
	int32 Execution = 0;   // which of the first fighter's executions comes (0: the first)
	if (FParse::Value(Src, TEXT("sdexecution="), Execution))
	{
		Fight->fighter(0).setExecutionsDone(Execution);
	}
	if (VictoryShot->IsOn())
	{
		PlayVictoryShot(-1);
	}
	EndFrames = 0;
	RoundFrame = 0;
	ShowFight();
	const FSDFightStatus Status = GetFightStatus();
	for (ISDFightObserver* O : TArray<ISDFightObserver*>(Observers))   // (a copy: an observer may sign off meanwhile)
	{
		O->OnRoundStarted(Status);
	}
}

// ---- ISDFightHost ----

ISDFightHost* ISDFightHost::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetAuthGameMode<ASDFightGameMode>() : nullptr;
}

FSDFightStatus ASDFightGameMode::GetFightStatus() const
{
	FSDFightStatus S;
	S.bPaused = bPaused;
	S.Frame = RoundFrame;
	if (!Fight)
	{
		return S;
	}
	S.Winner = Fight->winner();
	for (int32 i = 0; i < 2; ++i)
	{
		const Fighter& F = Fight->fighter(i);
		FSDFighterStatus& Out = S.Fighters[i];
		Out.Id = CharacterId(i);
		Out.Skin = Skins[i];
		Out.Name = UTF8_TO_TCHAR(F.data().name.c_str());
		Out.Health = F.health();
		Out.MaxHealth = F.data().health;
		Out.Meter = F.meter();
		Out.MeterPerBar = Fighter::kBar;
		Out.MeterBars = Fighter::kMeterMax / Fighter::kBar;
		Out.bFatalBlowReady = F.fatalBlowReady();
		Out.bDazed = F.dazed();
		Out.Combo = Fight->combo(i);
		Out.ComboDamage = Fight->comboDamage(i);
	}
	return S;
}

void ASDFightGameMode::AddFightObserver(ISDFightObserver* Observer)
{
	if (Observer)
	{
		Observers.AddUnique(Observer);
	}
}

void ASDFightGameMode::RemoveFightObserver(ISDFightObserver* Observer)
{
	Observers.Remove(Observer);
}

void ASDFightGameMode::StartRound()
{
	if (!Library)
	{
		return;
	}
	const TUniquePtr<sd::fight::Fight> LastRound = MoveTemp(Fight);
	StartFight();
	if (LastRound)
	{
		Fight->continueFrom(*LastRound);
	}
}

void ASDFightGameMode::PlayIntroShot(bool bPlay)
{
	IntroShot->Play(bPlay, FightCamera->GetCameraActor(), CharacterId(0), CharacterId(1));
	if (IntroShot->IsOn())
	{
		IntroShot->Advance(0.f);                    // the poses this very frame
		FightCamera->Update(0.f, !Run.IsPreview());   // and the camera on the first face
	}
}

bool ASDFightGameMode::IsIntroShotOn() const
{
	return IntroShot->IsOn();
}

bool ASDFightGameMode::IsIntroOnFaces() const
{
	return IntroShot->IsOnFaces();
}

int32 ASDFightGameMode::GetIntroFace(float& SecondsLeft) const
{
	return IntroShot->GetFace(SecondsLeft);
}

void ASDFightGameMode::PlayVictoryShot(int32 Winner)
{
	if (!VictoryShot->Play(Winner, FightCamera->GetCameraActor(), CharacterId(0), CharacterId(1)))
	{
		return;
	}
	// the fight stands still: the winner's clip is played outside it
	bPaused = true;
	IntroShot->Cut();
	FightCamera->Calm();
	VictoryShot->Advance(0.f);                  // the pose this very frame
	FightCamera->Update(0.f, !Run.IsPreview());   // and the camera on it
}

bool ASDFightGameMode::IsVictoryShotOn() const
{
	return VictoryShot->IsOn();
}

bool ASDFightGameMode::IsVictoryPosed() const
{
	return VictoryShot->IsPosed();
}

void ASDFightGameMode::EndMatch(const FSDMatchResult& Result)
{
	// a scripted run with rounds (-sdrounds) ends here: it was there to see the match's end
	if (bScripted)
	{
		FPlatformMisc::RequestExit(false, TEXT("SD script done"));
		return;
	}
	// black from here: a hard cut to the result screen (MK1), the stage coming back meanwhile unseen
	if (APlayerCameraManager* View = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		View->SetManualCameraFade(1.f, FLinearColor::Black, false);
	}
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (!GI)
	{
		UE_LOG(LogTemp, Error, TEXT("[SD] EndMatch: the project's game instance is not USDGameInstance (Config/DefaultEngine.ini)"));
		return;
	}
	GI->SetMatchResult(Result);
	GI->OpenScreen(ESDScreen::Result);
}

// ---- each frame ----

void ASDFightGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Fight)
	{
		return;
	}
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && !bScripted)
	{
		if (PC->WasInputKeyJustPressed(EKeys::Seven)) DummyMode = TEXT("stand");
		if (PC->WasInputKeyJustPressed(EKeys::Eight)) DummyMode = TEXT("block");
		if (PC->WasInputKeyJustPressed(EKeys::Nine)) DummyMode = TEXT("crouch");
		if (PC->WasInputKeyJustPressed(EKeys::R)) StartFight();
		if (PC->WasInputKeyJustPressed(EKeys::T)) bTraining = !bTraining;
		// training: own health down to a quarter (to try the fatal blow), meter full
		if (PC->WasInputKeyJustPressed(EKeys::H) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left))
		{
			Fight->fighter(0).takeDamage(Fight->fighter(0).health() - Fight->fighter(0).data().health / 4);
		}
		// (Start / Esc open the pause menu: ASDPauseMenu)
		if (PC->WasInputKeyJustPressed(EKeys::M))
		{
			Fight->fighter(0).addMeter(Fighter::kMeterMax);
		}
	}
	if (Run.IsPreview())
	{
		FVector Focus;
		if (Run.StepPreview(Fighters[0], Focus, PreviewLabel))
		{
			FightCamera->SetFocus(Focus);
		}
		Run.AfterPreviewFrame();
	}
	else if (bScripted || Run.TakesShots())
	{
		if (Run.TakesShots() && !Run.WindowReady(GetWorld()))
		{
			return;
		}
		Run.LogBones(Fighters, *Fight);
		// one fight frame per rendered frame, so every frame can be captured (none while a round manager
		// holds the fight: -sdrounds)
		if (!bPaused)
		{
			StepFight();
		}
		Run.AfterFightFrame();
	}
	else
	{
		// the fatality plays in slow motion, a close-up at half speed
		// (paused: no fight frames at all, the pose stays put)
		const double Speed = bPaused ? 0.0 : FightCamera->TimeScale();
		Accumulator = FMath::Min(Accumulator + DeltaSeconds * Speed, 0.1);
		while (Accumulator >= kFrameTime)
		{
			StepFight();
			Accumulator -= kFrameTime;
		}
		// draw between the last two fight frames: smooth at any screen rate
		for (ASDFighterActor* A : Fighters)
		{
			A->Present(float(Accumulator / kFrameTime));
		}
	}
	if (Stage)
	{
		Stage->Follow(Fighters);
	}
	Effects->Advance(DeltaSeconds * (FightCamera->IsSlowZoom() ? 0.5f : 1.f));
	IntroShot->Advance(DeltaSeconds);
	VictoryShot->Advance(DeltaSeconds);
	FightCamera->Update(DeltaSeconds, !Run.IsPreview());
}

void ASDFightGameMode::StepFight()
{
	FightCamera->CountFrame();
	// training: the dummy never runs out of health
	if (bTraining && Fight->fighter(1).health() <= 0 && Fight->fighter(1).canAct())
	{
		Fight->fighter(1).takeDamage(-Fight->fighter(1).data().health);
	}
	// a new fight a while after the end, unless a round manager runs the match (SetAutoRestart(false))
	if (Fight->winner() >= 0 && !bScripted && bAutoRestart && ++EndFrames > 60 * 7)
	{
		StartFight();
		return;
	}
	++RoundFrame;
	const FrameInput Left = Inputs[0]->nextInput(*Fight, 0);
	if (ScriptPlayer && ScriptPlayer->TakeSegment(Segment))
	{
		// the script's next segment of a demo reel: a new fight with its settings
		Run.MarkSegment();
		StartFight();
	}
	LastInput = Left;
	const FrameInput Right = Inputs[1]->nextInput(*Fight, 1);
	bPadSeen = (Pads[0] && Pads[0]->HasSeenPad()) || (Pads[1] && Pads[1]->HasSeenPad());
	Fight->step(Left, Right);
	ShowFight();
}

void ASDFightGameMode::ShowFight()
{
	for (int32 i = 0; i < Fighters.Num(); ++i)
	{
		const Fighter& F = Fight->fighter(i);
		// vanished, or back: a puff of smoke and a jolt
		if (Effects->NoteHidden(i, F.hidden(), FVector(F.x(), 0.0, F.bodyHeight() + 10.0)))
		{
			FightCamera->AddShake(3.f);
		}
		Fighters[i]->ShowFrame(F);
	}
}

void ASDFightGameMode::OnFightEvent(const FightEvent& E)
{
	// tell the observers (HUD, rounds, announcer); the camera and the effects hear of it from the fight
	// themselves, after them
	static_assert(int32(ESDFightEventType::KO) == int32(FightEvent::Type::KO), "ESDFightEventType must follow FightEvent::Type");
	if (Observers.Num() == 0)
	{
		return;
	}
	FSDFightEvent Out;
	Out.Type = static_cast<ESDFightEventType>(E.type);
	Out.Attacker = E.attacker;
	Out.Attack = UTF8_TO_TCHAR(E.attack.c_str());
	Out.Damage = E.damage;
	Out.Combo = E.combo;
	Out.bCounter = E.counter;
	Out.bPunish = E.punish;
	Out.bCloseUp = E.closeup;
	Out.bPerfect = E.perfect;
	Out.Frames = E.frames;
	Out.Location = FVector(E.x, 0.0, E.z);
	const FSDFightStatus Status = GetFightStatus();
	for (ISDFightObserver* O : TArray<ISDFightObserver*>(Observers))
	{
		O->OnFightEvent(Out, Status);
	}
}
