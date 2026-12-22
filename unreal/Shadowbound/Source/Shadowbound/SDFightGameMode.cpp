#include "SDFightGameMode.h"

#include "SDControls.h"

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
#include "SDFiles.h"
#include "SDPlaceStage.h"
#include "SDFighterActor.h"
#include "SDGameInstance.h"
#include "SDAnnouncer.h"
#include "SDHUD.h"
#include "SDInputSources.h"
#include "SDIntroShot.h"
#include "SDPauseMenu.h"
#include "SDResultMenu.h"
#include "SDShowcaseFighter.h"

#include <set>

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
}

void ASDFightGameMode::BeginPlay()
{
	Super::BeginPlay();
	try
	{
		Library = MakeUnique<KombatLibrary>(FSDFiles::Library());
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
			}
		}
		// 1P vs 2P: the second pad plays the right side
		bSecondPlayer = !GI->GetMatchSetup().bVersusCpu;
		// 1P vs CPU (practice keeps the dummy)
		if (GI->GetMatchSetup().bVersusCpu && !GI->GetMatchSetup().bPractice)
		{
			UE_LOG(LogTemp, Log, TEXT("[SD] the computer plays: %s"), UTF8_TO_TCHAR(CpuProfile::forLevel(GI->GetMatchSetup().CpuLevel).name.c_str()));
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
		if (Chars.Split(TEXT(","), &L, &R)) { CharacterIds[0] = TCHAR_TO_UTF8(*L); CharacterIds[1] = TCHAR_TO_UTF8(*R); }
	}
	// the place (-sdstage=dojo|arena from the command line wins)
	FString StageId = FSDPlace::Main;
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
		A->Setup(UTF8_TO_TCHAR(Ch.animFolder.c_str()), UTF8_TO_TCHAR(Ch.mesh.c_str()),
			i == 0 ? FLinearColor(0.8f, 0.75f, 0.7f) : FLinearColor(0.15f, 0.15f, 0.18f), Ch.meshScale);
		A->SwingCloth(Ch.cloth);
		A->ShowModel(UTF8_TO_TCHAR(Ch.model.c_str()), UTF8_TO_TCHAR(Ch.retargeter.c_str()));
		TArray<FString> Hidden;
		for (const std::string& Word : Ch.hideMaterials)
		{
			Hidden.Add(UTF8_TO_TCHAR(Word.c_str()));
		}
		A->HideMaterials(Hidden);
		A->HoldAs(UTF8_TO_TCHAR(Ch.idle.clip.c_str()));
		for (const FSDPropInfo& P : FSDPropInfo::Of(Ch))
		{
			A->AddProp(P, Hidden);
		}
		const FString Light = ASDShowcaseFighter::TextOf(CharacterId(i), TEXT("glow"));
		if (!Light.IsEmpty())
		{
			A->AddGlow(FLinearColor(FColor::FromHex(Light)));
		}
		Fighters.Add(A);
	}
	// one thrown or executed plays the attacker's clip for it; and a few clips are shared, in another one's folder
	for (int32 i = 0; i < 2; ++i)
	{
		const std::string& Others = Library->character(CharacterIds[1 - i]).animFolder;
		Fighters[i]->FindClipsIn(UTF8_TO_TCHAR(Others.c_str()));
		std::set<std::string> Rest;
		for (const auto& [Id, Character] : Library->characters())
		{
			Rest.insert(Character.animFolder);
		}
		Rest.erase(Others);
		for (const std::string& Folder : Rest)
		{
			Fighters[i]->FindClipsIn(UTF8_TO_TCHAR(Folder.c_str()));
		}
	}

	// the parts that show the fight
	FightCamera->Begin(GetWorld(), Fighters, IntroShot);
	// a stage with a view of its own is filmed from there (-sdcloseview: the close side view on it, for testing)
	FSDStageShot Shot;
	if (Stage && Stage->GetShot(Shot) && !FParse::Param(FCommandLine::Get(), TEXT("sdcloseview")))
	{
		FightCamera->FilmFrom(Shot);
	}
	for (ASDFighterActor* A : Fighters)
	{
		A->OnTurned.AddUObject(FightCamera, &USDFightCamera::NoBlur);
	}
	Effects->Begin(GetWorld(), Fighters, FightCamera);
	IntroShot->Begin(Fighters);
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
	// training: the lessons chosen on the title screen, or -sdtraining
	const USDGameInstance* SetupGI = USDGameInstance::Get(this);
	bTraining = FParse::Param(FCommandLine::Get(), TEXT("sdtraining"))
		|| (SetupGI && SetupGI->HasMatchSetup() && SetupGI->GetMatchSetup().bPractice);
	FSDControls::Get().SetTwoPlayers(bSecondPlayer);
	FSDControls::Get().TakeLost();   // (whatever happened in the menus does not stop this fight)
	bLessons = FParse::Param(FCommandLine::Get(), TEXT("sdlessons"))
		|| (SetupGI && SetupGI->HasMatchSetup() && SetupGI->GetMatchSetup().bPractice);
	bTutorial = FParse::Param(FCommandLine::Get(), TEXT("sdtutorial"))
		|| (SetupGI && SetupGI->HasMatchSetup() && SetupGI->GetMatchSetup().bPractice && SetupGI->GetMatchSetup().bTutorial);
	bLessons |= bTutorial;
	bTraining |= bLessons;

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
		TUniquePtr<FSDPadInput> P = MakeUnique<FSDPadInput>(0);
		Pads[0] = P.Get();
		Inputs[0] = MoveTemp(P);
	}
	FString Script2;   // -sdscript2= (testing): the right side plays a script of its own
	if (bScripted && FParse::Value(FCommandLine::Get(), TEXT("sdscript2="), Script2, false))
	{
		Inputs[1] = MakeUnique<FSDScriptInput>(Script2);
	}
	else if (bSecondPlayer)
	{
		TUniquePtr<FSDPadInput> P = MakeUnique<FSDPadInput>(1);
		Pads[1] = P.Get();
		Inputs[1] = MoveTemp(P);
	}
	else if (Cpu)
	{
		Inputs[1] = MoveTemp(Cpu);
	}
	else
	{
		TUniquePtr<FSDDummyInput> D = MakeUnique<FSDDummyInput>(DummyMode);
		Dummy = D.Get();
		Inputs[1] = MoveTemp(D);
	}

	WantAll();
	StartFight();
	// -sdempty: the stage alone, nobody on it (how the select screen's pictures of the places are filmed)
	if (FParse::Param(FCommandLine::Get(), TEXT("sdempty")))
	{
		for (ASDFighterActor* F : Fighters)
		{
			F->SetActorHiddenInGame(true);
		}
	}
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
		PauseMenu = GetWorld()->SpawnActor<ASDPauseMenu>();
	}
}

void ASDFightGameMode::WantAll()
{
	for (int32 i = 0; i < 2; ++i)
	{
		// a fighter's own clips, and the ones the other one's throws and executions put it through
		std::set<std::string> Clips = Library->character(CharacterIds[i]).clips();
		Clips.merge(Library->character(CharacterIds[1 - i]).clips());
		for (const std::string& Clip : Clips)
		{
			Preload.Want(Fighters[i]->PathOf(UTF8_TO_TCHAR(Clip.c_str())));
		}
	}
	USDFightFx::WantAll(Preload);
	USDAnnouncer::WantAll(Preload);
	const FVector Seen(0.0, 0.0, 120.0);   // (the middle of the stage, before the fight's camera)
	Preload.Start([this, Seen] { Effects->Rehearse(Seen); }, [this] { Effects->EndRehearsal(); });
}

void ASDFightGameMode::StartFight()
{
	// the settings: a demo reel's segment, or else the command line
	const TCHAR* Src = Segment.IsEmpty() ? FCommandLine::Get() : *Segment;
	double Distance = 200.0;   // apart at the start (MK1: about the fighters' height)
	FParse::Value(Src, TEXT("sddistance="), Distance);
	Fight = MakeUnique<sd::fight::Fight>(*Library, CharacterIds[0], CharacterIds[1], Distance);
	if (Stage)
	{
		Fight->setStageHalfWidth(Stage->HalfWidth(Fight->stageHalfWidth()));
	}
	// who hears of the fight's events, in this order: the observers (HUD, rounds, announcer), then the
	// camera, then the effects
	Fight->addListener(&Events);
	Fight->addListener(FightCamera.Get());
	Fight->addListener(Effects.Get());
	FightCamera->Watch(*Fight);
	Effects->Watch(*Fight);
	IntroShot->Watch(*Fight);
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
	if (FParse::Value(Src, TEXT("sdmeter2="), Meter) && Meter > 0)
	{
		Fight->fighter(1).addMeter(Fighter::kMeterMax);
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
		Out.Name = UTF8_TO_TCHAR(F.data().name.c_str());
		Out.Health = F.health();
		Out.MaxHealth = F.data().health;
		Out.Meter = F.meter();
		Out.MeterPerBar = Fighter::kBar;
		Out.MeterBars = Fighter::kMeterMax / Fighter::kBar;
		Out.bDazed = F.dazed();
		Out.Combo = Fight->combo(i);
		Out.ComboDamage = Fight->comboDamage(i);
		// (over two frames before its clips are: the next thing either of them does is not in the last picture)
		const sd::fight::Paired* Move = F.paired();
		if (Move && F.opponent() && (F.finished() || F.opponent()->finished()))
		{
			S.bExecuting |= F.anim().time < (F.pairedVictim() ? Move->victim.to : Move->attacker.to) - 2.0 / 60.0;
		}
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

void ASDFightGameMode::HoldBlack(bool bHold)
{
	IntroShot->HoldBlack(bHold);
	if (bHold)
	{
		Warmup.Start();
	}
}

bool ASDFightGameMode::IsStageReady() const
{
	return Warmup.IsReady();
}

bool ASDFightGameMode::IsIntroOnFaces() const
{
	return IntroShot->IsOnFaces();
}

int32 ASDFightGameMode::GetIntroFace(float& SecondsLeft) const
{
	return IntroShot->GetFace(SecondsLeft);
}

void ASDFightGameMode::EndMatch(const FSDMatchResult& Result)
{
	// a scripted run with rounds (-sdrounds) ends here: it was there to see the match's end (-sdresult: the result too)
	if (bScripted && !FParse::Param(FCommandLine::Get(), TEXT("sdresult")))
	{
		FPlatformMisc::RequestExit(false, TEXT("SD script done"));
		return;
	}
	bPaused = true;
	if (PauseMenu)
	{
		PauseMenu->Destroy();
		PauseMenu = nullptr;
	}
	const USDGameInstance* GI = USDGameInstance::Get(this);
	const FSDFightStatus Status = GetFightStatus();
	ResultMenu = GetWorld()->SpawnActor<ASDResultMenu>();
	ResultMenu->Show(Result, Status.Fighters[0].Name, Status.Fighters[1].Name, GI && GI->GetMatchSetup().bVersusCpu);
}

// ---- each frame ----

void ASDFightGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FSDControls::Get().Update(this, false);   // (first of all: the fight and the result menu read what it found)
	if (!Fight)
	{
		return;
	}
#if !UE_BUILD_SHIPPING
	// the developers' keys: never in the game people play
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && !bScripted)
	{
		if (PC->WasInputKeyJustPressed(EKeys::Seven)) DummyMode = TEXT("stand");
		if (PC->WasInputKeyJustPressed(EKeys::Eight)) DummyMode = TEXT("block");
		if (PC->WasInputKeyJustPressed(EKeys::Nine)) DummyMode = TEXT("crouch");
		if (PC->WasInputKeyJustPressed(EKeys::R) && !ResultMenu) StartFight();
		if (PC->WasInputKeyJustPressed(EKeys::T)) bTraining = !bTraining;
		// training: own health down to a quarter, meter full
		if (PC->WasInputKeyJustPressed(EKeys::H))
		{
			Fight->fighter(0).takeDamage(Fight->fighter(0).health() - Fight->fighter(0).data().health / 4);
		}
		// (Start / Esc open the pause menu: ASDPauseMenu)
		if (PC->WasInputKeyJustPressed(EKeys::M))
		{
			Fight->fighter(0).addMeter(Fighter::kMeterMax);
		}
	}
#endif
	if (Run.IsPreview())
	{
		FVector Focus;
		FRotator Look;
		if (Run.IsGrip())
		{
			if (Run.StepGrip(Fighters[0], Focus, Look)) FightCamera->StandAt(Focus, Look, 32.f);
		}
		else if (Run.StepPreview(Fighters[0], Focus, PreviewLabel))
		{
			FightCamera->SetFocus(Focus);
		}
		if (!Run.IsGrip()) Run.AfterPreviewFrame();
	}
	else if (bScripted || Run.TakesShots())
	{
		if (Run.TakesShots() && !Run.WindowReady(GetWorld()))
		{
			return;
		}
		Run.LogBones(Fighters, *Fight);
		// one fight frame per rendered frame, so every frame can be captured (none while a round manager
		// holds the fight: -sdrounds); in slow motion fewer, the pictures between drawn in between
		if (!bPaused)
		{
			const double Scale = FightCamera->TimeScale();
			// (back at full speed: on the fight's own frames again, none drawn between two)
			FilmTime = Scale >= 1.0 ? double(FilmSteps + 1) : FilmTime + Scale;
			if (FilmTime > double(FilmSteps) + 1e-6)
			{
				StepFight();
				++FilmSteps;
			}
			const float Alpha = FMath::Clamp(float(1.0 - (double(FilmSteps) - FilmTime)), 0.f, 1.f);
			for (ASDFighterActor* A : Fighters)
			{
				A->Present(Alpha);
			}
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
	Effects->Advance(DeltaSeconds * (FightCamera->IsSlowZoom() ? float(FightCamera->TimeScale()) : 1.f));
	IntroShot->Advance(DeltaSeconds);
	Warmup.Advance(DeltaSeconds);
	Preload.Advance();
	FightCamera->Update(DeltaSeconds, !Run.IsPreview());
}

void ASDFightGameMode::StepFight()
{
	FightCamera->CountFrame();
	if (bLessons && Drill.keepReady(*Fight))
	{
		StartFight();
		return;
	}
	// training: the dummy never runs out of health
	if (bTraining && !Drill.finishing() && Fight->fighter(1).health() <= 0 && Fight->fighter(1).canAct())
	{
		Fight->fighter(1).takeDamage(-Fight->fighter(1).data().health);
	}
	// a new fight a while after the end, unless a round manager runs the match (SetAutoRestart(false))
	if (Fight->winner() >= 0 && !bScripted && bAutoRestart && ++EndFrames > 60 * 7)
	{
		StartFight();
		return;
	}
	if (bInputsHeld)
	{
		Fight->step(FrameInput(), FrameInput());
		ShowFight();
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
	// (a lesson on the guard has the dummy attack)
	InputSource* Partner = bLessons ? Drill.partner() : nullptr;
	const FrameInput Right = (Partner ? Partner : Inputs[1].Get())->nextInput(*Fight, 1);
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
		if (Effects->NoteHidden(F, i))
		{
			FightCamera->AddShake(3.f);
		}
		Fighters[i]->ShowFrame(F);
	}
}

void ASDFightGameMode::ShakePads(const FightEvent& E)
{
	const int32 Giver = E.attacker, Taker = 1 - E.attacker;
	FSDControls& Pads = FSDControls::Get();
	switch (E.type)
	{
	case FightEvent::Type::Hit:
	case FightEvent::Type::Launch:
	case FightEvent::Type::Knockdown:
	{
		// the one hit feels it most, and more of a heavy blow
		const float Blow = E.last && E.paired ? 1.f : E.heavy || E.closeup || E.type != FightEvent::Type::Hit ? 0.8f : 0.45f;
		Pads.Rumble(Taker, Blow, 0.1f + 0.2f * Blow);
		Pads.Rumble(Giver, 0.4f * Blow, 0.05f + 0.1f * Blow);
		break;
	}
	case FightEvent::Type::Block:
		Pads.Rumble(Taker, E.perfect ? 0.6f : 0.25f, 0.1f);
		break;
	case FightEvent::Type::KO:
		Pads.Rumble(Taker, 1.f, 0.6f);
		Pads.Rumble(Giver, 0.6f, 0.4f);
		break;
	default:
		break;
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
	ShakePads(E);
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
