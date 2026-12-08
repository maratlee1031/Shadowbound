#include "SDFightGameMode.h"

#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/StrongObjectPtr.h"
#include "SDArenaStage.h"
#include "SDFightCamera.h"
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
	EffectEvents.Owner = this;
	FightCamera = CreateDefaultSubobject<USDFightCamera>(TEXT("FightCamera"));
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
	FSDArenaStage::Build(GetWorld(), Fight ? Fight->stageHalfWidth() : 750.0);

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
		for (const CharacterData::Prop& P : Ch.props)
		{
			A->AddProp(UTF8_TO_TCHAR(P.mesh.c_str()), FName(UTF8_TO_TCHAR(P.socket.c_str())),
				FVector(P.loc[0], P.loc[1], P.loc[2]), FRotator(P.rot[0], P.rot[1], P.rot[2]), P.scale);
		}
		Fighters.Add(A);
	}

	// the parts that show the fight
	FightCamera->Begin(GetWorld(), Fighters, IntroShot, VictoryShot);
	// blood: one instanced mesh of small spheres, dark red
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		AActor* Holder = GetWorld()->SpawnActor<AActor>();
		Blood = NewObject<UInstancedStaticMeshComponent>(Holder);
		Blood->SetStaticMesh(Sphere);
		Blood->SetMobility(EComponentMobility::Movable);
		Blood->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Blood->SetCastShadow(false);
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Holder);
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.22f, 0.0f, 0.005f));
			Blood->SetMaterial(0, D);
		}
		Holder->SetRootComponent(Blood);
		Blood->RegisterComponent();
		AActor* SmokeHolder = GetWorld()->SpawnActor<AActor>();
		Smoke = NewObject<UInstancedStaticMeshComponent>(SmokeHolder);
		Smoke->SetStaticMesh(Sphere);
		Smoke->SetMobility(EComponentMobility::Movable);
		Smoke->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Smoke->SetCastShadow(false);
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, SmokeHolder);
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.3f, 0.3f, 0.32f));
			Smoke->SetMaterial(0, D);
		}
		SmokeHolder->SetRootComponent(Smoke);
		Smoke->RegisterComponent();
	}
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
	Fight->addListener(&EffectEvents);
	FightCamera->Watch(*Fight);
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
	if (VictoryShot->IsOn())
	{
		PlayVictoryShot(-1);
	}
	Drops.Reset();
	Puffs.Reset();
	bShownHidden[0] = bShownHidden[1] = false;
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
	// the meter carries over from round to round
	const int32 Meter[2] = {Fight ? Fight->fighter(0).meter() : 0, Fight ? Fight->fighter(1).meter() : 0};
	StartFight();
	for (int32 i = 0; i < 2; ++i)
	{
		Fight->fighter(i).addMeter(Meter[i]);
	}
}

void ASDFightGameMode::SetExecutable(int32 Fighter, bool bExecutable)
{
	if (Fight && (Fighter == 0 || Fighter == 1))
	{
		Fight->fighter(Fighter).setExecutable(bExecutable);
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
	TickBlood(DeltaSeconds * (FightCamera->IsSlowZoom() ? 0.5f : 1.f));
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
		if (F.hidden() != bShownHidden[i])   // vanished, or back
		{
			bShownHidden[i] = F.hidden();
			SpawnPuff(FVector(F.x(), 0.0, F.bodyHeight() + 10.0));
			FightCamera->AddShake(3.f);
		}
		Fighters[i]->ShowFrame(F);
	}
}

void ASDFightGameMode::OnFightEvent(const FightEvent& E)
{
	// tell the observers (HUD, rounds, announcer); the camera hears of it from the fight itself, after
	// them, and the blow's effects come last (OnFightEffects)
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
	Out.Location = FVector(E.x, 0.0, E.z);
	const FSDFightStatus Status = GetFightStatus();
	for (ISDFightObserver* O : TArray<ISDFightObserver*>(Observers))
	{
		O->OnFightEvent(Out, Status);
	}
}

// ---- the blow's effects (the hit spark, the blood, the smoke)

void ASDFightGameMode::OnFightEffects(const FightEvent& E)
{
	if (E.type == FightEvent::Type::FinishHim || E.type == FightEvent::Type::KO || E.type == FightEvent::Type::Fatality
		|| E.type == FightEvent::Type::FatalBlow || E.type == FightEvent::Type::Throw)
	{
		return;   // (words and camera work: the HUD's and USDFightCamera's)
	}
	if (E.type == FightEvent::Type::Block)
	{
		if (Fighters.IsValidIndex(1 - E.attacker))
		{
			Fighters[1 - E.attacker]->FlashShield(E.z);
		}
		return;
	}
	const Fighter& A = Fight->fighter(E.attacker);
	const FVector At(E.x, 0.0, E.z);
	// a body knocked into or about the air swings and flails (a big blow flips it right over)
	const Fighter& V = Fight->fighter(1 - E.attacker);
	if (Fighters.IsValidIndex(1 - E.attacker) && !E.paired && (V.airborne() || E.type == FightEvent::Type::Launch))
	{
		const bool bBig = E.type == FightEvent::Type::Knockdown;   // a blow that ends it: right over backwards
		Fighters[1 - E.attacker]->Knocked(E.type == FightEvent::Type::Launch ? 110.f : 70.f, bBig ? 9.f : 6.f, bBig);
	}
	// MK1's hit spark: a see-through pale flash where the blow lands, bigger for a heavy one or a close-up, red-tinged
	// on a Kounter
	const FLinearColor SparkTint = E.counter ? FLinearColor(1.f, 0.5f, 0.45f) : FLinearColor(0.8f, 0.9f, 1.f);
	ASDHitSpark::Spawn(GetWorld(), At, E.closeup ? 120.f : FMath::Min(65.f + 0.4f * E.damage, 95.f), SparkTint, E.closeup ? 0.28f : 0.22f);
	// blood, the way MK has it: a little on every blow, a burst on a close-up, a lot in a fatality. It comes
	// out of the body that was hit, just behind where the blow landed (not out of the attacker's fist, not
	// out of the victim's back), and flies on the way the blow went
	const FVector Wound(V.x() - A.facing() * V.data().width * 0.4, 0.0, E.z);
	const double Out = A.facing();
	const bool Fatal = E.paired && FightCamera->IsFatalityPlaying();
	if (Fatal)
	{
		if (!SpawnPackBlood(Wound + FVector(0.0, 0.0, 20.0), Out, 3, 1 - E.attacker)) SpawnBlood(Wound + FVector(0.0, 0.0, 20.0), Out, 90, 1.8f);
	}
	else if (E.closeup)
	{
		if (!SpawnPackBlood(Wound, Out, 2, 1 - E.attacker)) SpawnBlood(Wound, Out, 60, 1.5f);
	}
	else if (E.paired || E.type == FightEvent::Type::Launch || E.type == FightEvent::Type::Knockdown)
	{
		if (!SpawnPackBlood(Wound, Out, 1, 1 - E.attacker)) SpawnBlood(Wound, Out, 30, 1.3f);
	}
	else
	{
		if (!SpawnPackBlood(Wound, Out, 0, 1 - E.attacker)) SpawnBlood(Wound, Out, 6 + E.damage / 6, 1.f);
	}
}

void ASDFightGameMode::SpawnPuff(const FVector& At)
{
	for (int32 i = 0; i < 26; ++i)
	{
		FDrop D;
		D.P = At + FVector(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-15.f, 15.f), FMath::FRandRange(-60.f, 60.f));
		D.V = FVector(FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-40.f, 160.f));
		D.Size = FMath::FRandRange(14.f, 26.f);
		D.Life = FMath::FRandRange(0.35f, 0.6f);
		Puffs.Add(D);
	}
}

bool ASDFightGameMode::SpawnPackBlood(const FVector& At, double Facing, int32 Level, int32 Victim)
{
	constexpr double kBloodRise = 25.0;   // degrees up
	constexpr double kBloodLean = 60.0;   // degrees towards the camera
	// a splash on a blow, bursts growing with the blow (the user's effect pack, Content/RealisticBlood)
	static const TCHAR* const kSystems[4] = {
		TEXT("/Game/RealisticBlood/Splash/Niagara/NS_BloodSplash_Low.NS_BloodSplash_Low"),
		TEXT("/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_Low.NS_BloodBurst_Low"),
		TEXT("/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_Med.NS_BloodBurst_Med"),
		TEXT("/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_High.NS_BloodBurst_High"),
	};
	static TStrongObjectPtr<UNiagaraSystem> Loaded[4];
	static bool bTried[4] = {false, false, false, false};
	const int32 L = FMath::Clamp(Level, 0, 3);
	if (!bTried[L])
	{
		bTried[L] = true;
		Loaded[L].Reset(LoadObject<UNiagaraSystem>(nullptr, kSystems[L]));
	}
	if (!Loaded[L])
	{
		return false;
	}
	// the systems spray along their +X: here Facing's way along the floor, up a little and turned well
	// towards the camera, started on the body's near side (the one the camera sees), so it bursts out of
	// the body that was hit and the body doesn't hide it
	double Yaw = Facing > 0.0 ? 0.0 : 180.0;
	FVector From = At;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const double Side = FMath::Sign(Cam->GetCameraLocation().Y - At.Y);
		Yaw += kBloodLean * Side * (Facing > 0.0 ? 1.0 : -1.0);
		From.Y += Side * 20.0;
	}
	UNiagaraComponent* Fx = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Loaded[L].Get(), From, FRotator(kBloodRise, Yaw, 0.0));
	// less blood than the pack's own: its main burst and the spots left out, the smaller second burst kept (a fatality keeps them all)
	if (Fx && L < 3)
	{
		Fx->SetEmitterEnable(TEXT("DirectionalBurst"), false);
		Fx->SetEmitterEnable(TEXT("Spots"), false);
	}
	if (Fx && Fighters.IsValidIndex(Victim) && Fighters[Victim] && Fighters[Victim]->Mesh)
	{
		// the main bones only (an IK, cloth or prop bone can be anywhere): the nearest of the body's own
		const USkeletalMeshComponent* Body = Fighters[Victim]->Mesh;
		static const FName kBodyBones[] = {TEXT("head"), TEXT("neck_01"), TEXT("spine_03"), TEXT("spine_02"), TEXT("spine_01"),
			TEXT("pelvis"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r")};
		FName Bone;
		double Best = TNumericLimits<double>::Max();
		for (const FName& Name : kBodyBones)
		{
			if (Body->GetBoneIndex(Name) != INDEX_NONE)
			{
				const double D = FVector::DistSquared(Body->GetBoneLocation(Name), From);
				if (D < Best)
				{
					Best = D;
					Bone = Name;
				}
			}
		}
		if (Bone.IsNone())
		{
			Bone = Body->FindClosestBone(From, nullptr, 0.f, true);
		}
		if (!Bone.IsNone())
		{
			Following.Add({Fx, Victim, Bone, From - Body->GetBoneLocation(Bone)});
			UE_LOG(LogTemp, Verbose, TEXT("[SD] blood L%d on %s at %s"), L, *Bone.ToString(), *From.ToString());
		}
	}
	return true;
}

void ASDFightGameMode::SpawnBlood(const FVector& At, double Facing, int32 Count, float Power)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FDrop D;
		D.P = At + FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f));
		// mostly away from the blow and up, spread out
		D.V = FVector(Facing * FMath::FRandRange(60.f, 420.f), FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-40.f, 380.f)) * Power;
		D.Size = FMath::FRandRange(2.f, 5.f) * (Power > 1.4f ? 1.2f : 1.f);
		D.Life = FMath::FRandRange(3.f, 6.f);
		Drops.Add(D);
	}
	if (Drops.Num() > 900)
	{
		Drops.RemoveAt(0, Drops.Num() - 900);
	}
}

void ASDFightGameMode::TickBlood(float DeltaSeconds)
{
	// the pack's blood rides along with the bone it came out of (moved, not turned: it doesn't spin when
	// the body flips over); gone once the effect is done
	for (int32 i = Following.Num() - 1; i >= 0; --i)
	{
		const FFollow& F = Following[i];
		if (!F.Fx.IsValid() || F.Fx->IsBeingDestroyed() || !Fighters.IsValidIndex(F.Who) || !Fighters[F.Who] || !Fighters[F.Who]->Mesh)
		{
			Following.RemoveAtSwap(i);
			continue;
		}
		F.Fx->SetWorldLocation(Fighters[F.Who]->Mesh->GetBoneLocation(F.Bone) + F.Offset);
	}
	if (!Blood)
	{
		return;
	}
	TArray<FTransform> Shown;
	Shown.Reserve(Drops.Num());
	for (int32 i = Drops.Num() - 1; i >= 0; --i)
	{
		FDrop& D = Drops[i];
		D.Life -= DeltaSeconds;
		if (D.Life <= 0.f)
		{
			Drops.RemoveAtSwap(i);
			continue;
		}
		if (!D.bLanded)
		{
			D.V.Z -= 980.f * DeltaSeconds;
			D.P += D.V * DeltaSeconds;
			if (D.P.Z <= 0.4f)   // on the floor: a flat spot
			{
				D.P.Z = 0.4f;
				D.bLanded = true;
			}
		}
		const float S = D.Size / 100.f * FMath::Min(1.f, D.Life);   // the sphere is 1 m across
		if (D.bLanded)
		{
			Shown.Add(FTransform(FRotator::ZeroRotator, D.P, FVector(S * 2.2f, S * 2.2f, S * 0.08f)));
		}
		else   // a drop in the air is drawn stretched along its way
		{
			const float Stretch = 1.f + FMath::Min(2.f, float(D.V.Size()) / 250.f);
			Shown.Add(FTransform(D.V.Rotation(), D.P, FVector(S * Stretch, S, S)));
		}
	}
	Blood->ClearInstances();
	Blood->AddInstances(Shown, false);
	if (Smoke)
	{
		TArray<FTransform> Clouds;
		for (int32 i = Puffs.Num() - 1; i >= 0; --i)
		{
			FDrop& D = Puffs[i];
			D.Life -= DeltaSeconds;
			if (D.Life <= 0.f)
			{
				Puffs.RemoveAtSwap(i);
				continue;
			}
			D.V *= FMath::Exp(-4.f * DeltaSeconds);
			D.P += D.V * DeltaSeconds;
			const float S = D.Size / 100.f * FMath::Min(1.f, D.Life / 0.25f);
			Clouds.Add(FTransform(FRotator::ZeroRotator, D.P, FVector(S)));
		}
		Smoke->ClearInstances();
		Smoke->AddInstances(Clouds, false);
	}
}
