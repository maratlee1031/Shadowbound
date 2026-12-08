#include "SDFightGameMode.h"

#include "Materials/MaterialInstanceDynamic.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "SDFighterActor.h"
#include "SDGameInstance.h"
#include "SDHUD.h"
#include "SDPauseMenu.h"
#include "SDHitSpark.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/StrongObjectPtr.h"
#include "SDShowcaseFighter.h"
#include "UnrealClient.h"

using namespace sd::fight;

ASDFightGameMode::ASDFightGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = ASDHUD::StaticClass();
	Events.Owner = this;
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
			Cpu = MakeUnique<sd::fight::CpuController>(sd::fight::CpuProfile::forLevel(GI->GetMatchSetup().CpuLevel), static_cast<uint32>(FMath::Rand()));
		}
	}
	// -sdcpu=0..2: the computer on the right at that level (easy, normal, hard), from the editor too
	int32 CpuLevel = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdcpu="), CpuLevel) && CpuLevel >= 0)
	{
		Cpu = MakeUnique<sd::fight::CpuController>(sd::fight::CpuProfile::forLevel(CpuLevel), static_cast<uint32>(FMath::Rand()));
		bSecondPlayer = false;
	}
	FString Chars;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdchars="), Chars, false))
	{
		FString L, R;
		if (Chars.Split(TEXT(","), &L, &R)) { CharacterIds[0] = TCHAR_TO_UTF8(*L); CharacterIds[1] = TCHAR_TO_UTF8(*R); Skins[0] = Skins[1] = 0; }
	}
	BuildStage();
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
	Camera = GetWorld()->SpawnActor<ACameraActor>();
	Camera->GetCameraComponent()->SetFieldOfView(kBaseFov);
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(Camera);
		// the mouse stays free (the game is played with keys, a pad or a phone): visible, not
		// locked to the window, so other windows can be used while it runs
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}

	FString Text;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdscript="), Text, false))
	{
		bScripted = true;
		Text.ParseIntoArray(Script, TEXT(","));
	}
	FParse::Value(FCommandLine::Get(), TEXT("sdshots="), ShotEvery);
	FParse::Value(FCommandLine::Get(), TEXT("sdshotsfrom="), ShotFrom);
	FParse::Value(FCommandLine::Get(), TEXT("sdframes="), MaxFrames);
	FParse::Value(FCommandLine::Get(), TEXT("sddummy="), DummyMode);
	// the round's opening shot: -sdintro=silhouette (each fighter, black, turning round to us; the default), faces (each face), versus (the two together)
	FString Intro;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdintro="), Intro))
	{
		IntroStyle = Intro == TEXT("faces") ? EIntroStyle::Faces : Intro == TEXT("versus") ? EIntroStyle::Versus : EIntroStyle::Silhouette;
	}
	// training: chosen on the title screen (PRACTICE), or -sdtraining
	const USDGameInstance* SetupGI = USDGameInstance::Get(this);
	bTraining = FParse::Param(FCommandLine::Get(), TEXT("sdtraining"))
		|| (SetupGI && SetupGI->HasMatchSetup() && SetupGI->GetMatchSetup().bPractice);
	ShotDir = FPaths::ProjectSavedDir() / TEXT("Shots");
	StartFight();
	if (FParse::Value(FCommandLine::Get(), TEXT("sdpreview="), Text, false))
	{
		Text.ParseIntoArray(Preview, TEXT(","));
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
	if (!bScripted && Preview.Num() == 0)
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
	Fight->addListener(&Events);
	if (Cpu)
	{
		Cpu->reset();   // a new round: it forgets what it planned
	}
	ShownCombo[0] = ShownCombo[1] = 0;
	ComboTime[0] = ComboTime[1] = 0.f;
	CallTime[0] = CallTime[1] = 0.f;
	Shake = 0.f;
	if (!Segment.IsEmpty())
	{
		DummyMode = TEXT("stand");
	}
	FParse::Value(Src, TEXT("sddummy="), DummyMode);
	int32 Meter = 0;
	if (FParse::Value(Src, TEXT("sdmeter="), Meter) && Meter > 0)
	{
		Fight->fighter(0).addMeter(sd::fight::Fighter::kMeterMax);
	}
	DummyPresses.Reset();
	FString Presses;
	if (FParse::Value(Src, TEXT("sddh="), Presses))
	{
		TArray<FString> Items;
		Presses.ParseIntoArray(Items, TEXT("/"));
		for (const FString& Item : Items)
		{
			FString At, What, Hold;
			if (!Item.Split(TEXT(":"), &At, &What) || What.IsEmpty()) continue;
			FDummyPress DP;
			DP.At = FCString::Atoi(*At);
			if (What.Split(TEXT("~"), &What, &Hold))   // a direction held a while (a walk)
			{
				DP.Hold = FCString::Atoi(*Hold);
				What += TEXT("0");
			}
			FrameInput P;   // the dummy faces left: its forward is to the left
			const TCHAR D = What.Len() > 1 ? What[0] : TEXT(' ');
			P.x = D == TEXT('F') ? -1 : D == TEXT('B') ? 1 : 0;
			P.y = D == TEXT('D') ? -1 : D == TEXT('U') ? 1 : 0;
			const TCHAR B = What[What.Len() - 1];
			P.held = B == TEXT('1') ? kButton1 : B == TEXT('2') ? kButton2 : B == TEXT('3') ? kButton3 : B == TEXT('4') ? kButton4 : 0;
			DP.In = P;
			DummyPresses.Add(DP);
		}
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
	CinematicFrames = 0;
	ZoomFrames = 0;
	if (bVictory)
	{
		PlayVictoryShot(-1);
	}
	Drops.Reset();
	Puffs.Reset();
	bShownHidden[0] = bShownHidden[1] = false;
	EndFrames = 0;
	bFatalityShown = false;
	Banner.Empty();
	BannerTime = 0.f;
	RoundFrame = 0;
	ShowFight();
	CameraFocus = FVector(0.0, 0.0, 100.0);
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
		Out.Id = UTF8_TO_TCHAR(CharacterIds[i].c_str());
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

void ASDFightGameMode::BuildStage()
{
	UWorld* W = GetWorld();
	if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
	{
		// from under the camera to the back wall, dark stone (MK1: the floor is a strip at the bottom)
		AStaticMeshActor* Floor = W->SpawnActor<AStaticMeshActor>(FVector(0.0, 400.0, 0.0), FRotator::ZeroRotator);
		Floor->SetMobility(EComponentMobility::Movable);
		Floor->GetStaticMeshComponent()->SetStaticMesh(Plane);
		Floor->SetActorScale3D(FVector(60.0, 22.0, 1.0));
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Floor);
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.045f, 0.04f, 0.038f));
			Floor->GetStaticMeshComponent()->SetMaterial(0, D);
		}
	}
	// behind the fight: a back wall with pillars, so the picture is not mostly floor and black
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		auto Block = [&](const FVector& At, const FVector& Scale, const FLinearColor& Color)
		{
			AStaticMeshActor* B = W->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
			B->SetMobility(EComponentMobility::Movable);
			B->GetStaticMeshComponent()->SetStaticMesh(Cube);
			B->SetActorScale3D(Scale);
			if (M)
			{
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, B);
				D->SetVectorParameterValue(TEXT("Color"), Color);
				B->GetStaticMeshComponent()->SetMaterial(0, D);
			}
		};
		Block(FVector(0.0, -560.0, 900.0), FVector(60.0, 0.4, 18.0), FLinearColor(0.05f, 0.055f, 0.07f));
		for (int32 k = -6; k <= 6; ++k)
		{
			Block(FVector(k * 420.0, -480.0, 450.0), FVector(0.9, 0.9, 9.0), FLinearColor(0.13f, 0.12f, 0.11f));
		}
		Block(FVector(0.0, -520.0, 30.0), FVector(60.0, 1.2, 0.6), FLinearColor(0.16f, 0.15f, 0.14f));   // a step along the wall's foot
	}
	// the walls at the stage's edges (the fight core stops the fighters there: corner pressure)
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		const double Half = Fight ? Fight->stageHalfWidth() : 750.0;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			AStaticMeshActor* Wall = W->SpawnActor<AStaticMeshActor>(FVector(Side * (Half + 20.0), 0.0, 250.0), FRotator::ZeroRotator);
			Wall->SetMobility(EComponentMobility::Movable);
			Wall->GetStaticMeshComponent()->SetStaticMesh(Cube);
			Wall->SetActorScale3D(FVector(0.4, 13.0, 5.0));   // 40 cm thick, 13 m deep (to the back wall), 5 m tall
			Wall->SetActorHiddenInGame(true);   // MK1: the stage's edge is an invisible boundary
			if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
			{
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Wall);
				D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.33f, 0.3f));
				Wall->GetStaticMeshComponent()->SetMaterial(0, D);
			}
		}
	}
	ADirectionalLight* Key = W->SpawnActor<ADirectionalLight>(FVector(0.0, 0.0, 500.0), FRotator(-35.0, -60.0, 0.0));
	Key->SetMobility(EComponentMobility::Movable);
	Key->GetComponent()->SetIntensity(6.f);
	Cast<UDirectionalLightComponent>(Key->GetComponent())->SetForwardShadingPriority(2);   // the one light used for forward shading
	ADirectionalLight* Rim = W->SpawnActor<ADirectionalLight>(FVector(0.0, 0.0, 500.0), FRotator(-20.0, 100.0, 0.0));
	Rim->SetMobility(EComponentMobility::Movable);
	Rim->GetComponent()->SetIntensity(3.f);
	Rim->GetComponent()->SetLightColor(FLinearColor(0.6f, 0.7f, 1.0f));
	Rim->GetComponent()->SetCastShadows(false);
	Cast<UDirectionalLightComponent>(Rim->GetComponent())->SetForwardShadingPriority(1);
	ADirectionalLight* Fill = W->SpawnActor<ADirectionalLight>(FVector(0.0, 0.0, 500.0), FRotator(-10.0, -90.0, 0.0));
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->GetComponent()->SetIntensity(1.2f);
	Fill->GetComponent()->SetCastShadows(false);

	APostProcessVolume* PP = W->SpawnActor<APostProcessVolume>();
	PP->bUnbound = true;
	PP->Settings.bOverride_AutoExposureMethod = true;
	PP->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	PP->Settings.bOverride_AutoExposureBias = true;
	PP->Settings.AutoExposureBias = 0.f;
	// plain exposure (not a physical camera's): a light of a few lux shows as it should
	PP->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	PP->Settings.AutoExposureApplyPhysicalCameraExposure = 0;
	// blood: one instanced mesh of small spheres, dark red
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		AActor* Holder = W->SpawnActor<AActor>();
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
		AActor* SmokeHolder = W->SpawnActor<AActor>();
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
	PP->Settings.bOverride_MotionBlurAmount = true;
	PP->Settings.MotionBlurAmount = 0.f;
}

void ASDFightGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Fight)
	{
		return;
	}
	BannerTime = FMath::Max(0.f, BannerTime - DeltaSeconds);
	for (int32 i = 0; i < 2; ++i)
	{
		CallTime[i] = FMath::Max(0.f, CallTime[i] - DeltaSeconds);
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
			Fight->fighter(0).addMeter(sd::fight::Fighter::kMeterMax);
		}
	}
	if (Preview.Num() > 0)
	{
		StepPreview();
		if (ShotEvery > 0 && FramesRun % ShotEvery == 0)
		{
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s/p%02d_%03d.png"), *ShotDir, PreviewIndex, PreviewFrame), false, false);
		}
		++FramesRun;
	}
	else if (bScripted || ShotEvery > 0)
	{
		// a minimized window has a tiny back buffer and a screenshot of it fails: wait till it is back
		if (ShotEvery > 0)
		{
			const UGameViewportClient* VC = GetWorld()->GetGameViewport();
			if (!VC || !VC->Viewport || VC->Viewport->GetSizeXY().X < 64)
			{
				return;
			}
		}
		// one fight frame per rendered frame, so every frame can be captured (none while a round manager
		// holds the fight: -sdrounds)
		if (!bPaused)
		{
			StepFight();
		}
		if (ShotEvery > 0 && FramesRun >= ShotFrom && FramesRun % ShotEvery == 0)
		{
			// (-sdshotsui: with the HUD on them)
			static const bool bWithUi = FParse::Param(FCommandLine::Get(), TEXT("sdshotsui"));
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s/f%04d.png"), *ShotDir, FramesRun), bWithUi, false);
		}
		if (++FramesRun >= MaxFrames)
		{
			FPlatformMisc::RequestExit(false, TEXT("SD script done"));
		}
	}
	else
	{
		// the fatality plays in slow motion, a close-up at half speed
		// (paused: no fight frames at all, the pose stays put)
		const double Speed = bPaused ? 0.0 : (CinematicFrames > 0 && bCinematicFatality) ? 0.55 : (ZoomFrames > 0 && bZoomSlow) ? 0.5 : 1.0;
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
	for (int32 i = 0; i < 2; ++i)
	{
		ComboTime[i] = FMath::Max(0.f, ComboTime[i] - DeltaSeconds);
	}
	TickBlood(DeltaSeconds * ((ZoomFrames > 0 && bZoomSlow) ? 0.5f : 1.f));
	TickIntro(DeltaSeconds);
	TickVictory(DeltaSeconds);
	UpdateCamera(DeltaSeconds);
}

void ASDFightGameMode::PlayIntroShot(bool bPlay)
{
	bIntro = bPlay && Fight && Fighters.Num() == 2 && Camera;
	IntroTime = 0.f;
	// the whole shot in the match's first round only; later rounds only come up out of black
	bIntroShort = bIntro && IntroShots > 0;
	IntroShots += bIntro ? 1 : 0;
	if (!bIntro && IntroStyle == EIntroStyle::Silhouette)
	{
		for (ASDFighterActor* F : Fighters)
		{
			F->SetActorHiddenInGame(false);   // a shot cut short: both back
		}
	}
	while (bIntro && FaceLights.Num() < 2)
	{
		// a warm white, soft at its edge; placed in the world each frame (UpdateCamera)
		USpotLightComponent* L = NewObject<USpotLightComponent>(Camera);
		L->SetupAttachment(Camera->GetRootComponent());
		L->SetUsingAbsoluteLocation(true);
		L->SetUsingAbsoluteRotation(true);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(10.f);
		L->SetSourceRadius(25.f);   // a broad soft source: no hard glints on the skin
		L->SetLightColor(FLinearColor(1.f, 0.93f, 0.85f));
		L->SetInnerConeAngle(12.f);
		L->SetOuterConeAngle(28.f);
		L->SetAttenuationRadius(400.f);
		L->SetCastShadows(true);
		L->RegisterComponent();
		FaceLights.Add(L);
	}
	while (bIntro && IntroStyle != EIntroStyle::Faces && RimLights.Num() < 2)
	{
		// a cold hard edge from behind and above: the outline of the black figure against its red name
		USpotLightComponent* L = NewObject<USpotLightComponent>(Camera);
		L->SetupAttachment(Camera->GetRootComponent());
		L->SetUsingAbsoluteLocation(true);
		L->SetUsingAbsoluteRotation(true);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetSourceRadius(4.f);
		L->SetLightColor(FLinearColor(0.72f, 0.82f, 1.f));
		L->SetInnerConeAngle(14.f);
		L->SetOuterConeAngle(30.f);
		L->SetAttenuationRadius(700.f);
		L->SetCastShadows(false);
		L->RegisterComponent();
		RimLights.Add(L);
	}
	// the front light: a face's (narrow and close), or a whole body's (wider, from further off)
	for (USpotLightComponent* L : FaceLights)
	{
		const bool bBody = IntroStyle != EIntroStyle::Faces;
		// (Silhouette: no front light at all; it is the red edge light behind the figure)
		L->SetLightColor(IntroStyle == EIntroStyle::Silhouette ? FLinearColor(1.f, 0.14f, 0.07f) : FLinearColor(1.f, 0.93f, 0.85f));
		L->SetCastShadows(IntroStyle != EIntroStyle::Silhouette);
		L->SetInnerConeAngle(bBody ? 22.f : 12.f);
		L->SetOuterConeAngle(bBody ? 40.f : 28.f);
		L->SetAttenuationRadius(bBody ? 900.f : 400.f);
	}
	for (int32 i = 0; i < 2 && bIntro; ++i)
	{
		IntroPose[i] = ASDShowcaseFighter::TextOf(UTF8_TO_TCHAR(CharacterIds[i].c_str()), TEXT("taunt"));
		if (Fighters[i]->ClipLength(IntroPose[i]) <= 0.f)
		{
			IntroPose[i].Empty();   // none: it keeps its stance
		}
		// (Silhouette: standing at ease, its hands down: its calm idle from data/showcase.json)
		IntroIdle[i] = ASDShowcaseFighter::TextOf(UTF8_TO_TCHAR(CharacterIds[i].c_str()), TEXT("idle"));
		if (Fighters[i]->ClipLength(IntroIdle[i]) <= 0.f)
		{
			IntroIdle[i].Empty();   // none: its stance
		}
	}
	for (USpotLightComponent* L : FaceLights)
	{
		L->SetVisibility(IsIntroOnFaces());
	}
	for (USpotLightComponent* L : RimLights)
	{
		L->SetVisibility(IsIntroOnFaces() && IntroStyle != EIntroStyle::Faces);
	}
	if (bIntro)
	{
		TickIntro(0.f);      // the poses this very frame
		UpdateCamera(0.f);   // and the camera on the first face
	}
}

void ASDFightGameMode::SetExecutable(int32 Fighter, bool bExecutable)
{
	if (Fight && (Fighter == 0 || Fighter == 1))
	{
		Fight->fighter(Fighter).setExecutable(bExecutable);
	}
}

float ASDFightGameMode::IntroFeatureEnd() const
{
	if (bIntroShort)
	{
		return 0.f;
	}
	switch (IntroStyle)
	{
	case EIntroStyle::Silhouette: return 2.f * kSilOne;
	case EIntroStyle::Versus: return kVsHold;
	default: return kIntroFaceOut;
	}
}

float ASDFightGameMode::IntroLength() const
{
	if (bIntroShort)
	{
		return kSilOut;
	}
	switch (IntroStyle)
	{
	case EIntroStyle::Silhouette: return 2.f * kSilOne + kSilBlack;
	case EIntroStyle::Versus: return kVsHold + kVsOut;
	default: return kIntroEnd;
	}
}

float ASDFightGameMode::IntroDark() const
{
	if (!bIntro || (IntroStyle != EIntroStyle::Silhouette && !bIntroShort))
	{
		return 0.f;
	}
	auto Ease = [](float T) { return FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(T, 0.f, 1.f), 2.f); };
	const float T = IntroTime;
	const float Feature = IntroFeatureEnd();
	if (bIntroShort)
	{
		// the fight's view, up out of black
		return 1.f - Ease(T / kSilOut);
	}
	if (T >= Feature)
	{
		return 1.f;   // still black as the ROUND's dark comes on
	}
	// each fighter's shot: up out of black, then down to black
	const float Local = FMath::Fmod(T, kSilOne);
	return FMath::Max(1.f - Ease(Local / kSilFadeIn), Ease((Local - (kSilOne - kSilFadeOut)) / kSilFadeOut));
}

int32 ASDFightGameMode::GetIntroFace(float& SecondsLeft) const
{
	SecondsLeft = 0.f;
	if (bIntroShort)
	{
		return -1;
	}
	if (bIntro && IntroStyle == EIntroStyle::Versus)
	{
		SecondsLeft = FMath::Max(0.f, kVsHold - IntroTime);
		return IntroTime < kVsHold ? 2 : -1;   // both at once
	}
	if (bIntro && IntroStyle == EIntroStyle::Silhouette)
	{
		const int32 Who = IntroTime < kSilOne ? 0 : IntroTime < 2.f * kSilOne ? 1 : -1;
		SecondsLeft = Who < 0 ? 0.f : (Who + 1) * kSilOne - IntroTime;
		return Who;
	}
	if (bIntro && IntroTime < kIntroFaceA)
	{
		SecondsLeft = kIntroFaceA - IntroTime;
		return 0;
	}
	if (bIntro && IntroTime >= kIntroMoveEnd && IntroTime < kIntroFaceOut)
	{
		SecondsLeft = kIntroFaceOut - IntroTime;
		return 1;
	}
	return -1;
}

void ASDFightGameMode::TickIntro(float DeltaSeconds)
{
	if (!bIntro)
	{
		return;
	}
	IntroTime += DeltaSeconds;
	if (IntroTime >= IntroLength())
	{
		bIntro = false;
	}
	// the pose for the faces (straight in, they have only just come out of the dark), then back to the
	// stance as the camera pulls out
	for (int32 i = 0; i < Fighters.Num() && i < 2; ++i)
	{
		// Silhouette: standing at ease, its back to us all through
		const bool bSilhouette = IntroStyle == EIntroStyle::Silhouette && IsIntroOnFaces();
		if (bSilhouette && !IntroIdle[i].IsEmpty())
		{
			Fighters[i]->HoldExtra(IntroIdle[i], FMath::Fmod(IntroTime + 0.8f * i, Fighters[i]->ClipLength(IntroIdle[i])), 0);
		}
		else if (IsIntroOnFaces() && !IntroPose[i].IsEmpty() && !bSilhouette)
		{
			Fighters[i]->HoldExtra(IntroPose[i], kIntroPoseAt, bSilhouette ? 12 : 0);
		}
		else
		{
			Fighters[i]->BackToFight(Fight->fighter(i));
		}
		if (bSilhouette)
		{
			// turned on the spot about its feet (Present sets the actor's turn afresh every frame), away from the camera
			const double Facing = Fight->fighter(i).facing();
			const double Yaw = Facing * kSilBackYaw;
			Fighters[i]->SetActorRotation(FQuat(FRotator(0.0, Yaw, 0.0)) * Fighters[i]->GetActorQuat());
		}
		// breathing: a slow, slight rise and fall (each at its own time), easing in and out with the faces
		const float On = IsIntroOnFaces() ? FMath::Min(1.f, IntroTime / 0.5f) * FMath::Min(1.f, (IntroFeatureEnd() - IntroTime) / 0.3f) : 0.f;
		IntroBreath[i] = 0.8f * On * FMath::Sin(2.f * PI * (IntroTime / 3.4f + 0.37f * i));
		Fighters[i]->AddActorWorldOffset(FVector(0.0, 0.0, IntroBreath[i]));   // (Present places it afresh every frame)
	}
	for (USpotLightComponent* L : FaceLights)
	{
		L->SetVisibility(IsIntroOnFaces());
	}
	for (USpotLightComponent* L : RimLights)
	{
		L->SetVisibility(IsIntroOnFaces() && IntroStyle != EIntroStyle::Faces);
	}
	// Silhouette: only the one on screen (the other stands off to the camera's side and would cut into the picture)
	// (both shown again once, as the shot leaves them: the black stage may hide them itself after that)
	if (IntroStyle == EIntroStyle::Silhouette && (IsIntroOnFaces() || bIntroHid))
	{
		float Left = 0.f;
		const int32 Shown = GetIntroFace(Left);
		for (int32 i = 0; i < Fighters.Num() && i < 2; ++i)
		{
			Fighters[i]->SetActorHiddenInGame(IsIntroOnFaces() && Shown != i);
		}
		bIntroHid = IsIntroOnFaces();
	}
}

void ASDFightGameMode::PlayVictoryShot(int32 Winner)
{
	if (!(Winner == 0 || Winner == 1) || !Fight || Fighters.Num() != 2 || !Camera)
	{
		// stopped: both back, its lights off
		if (bVictory)
		{
			for (ASDFighterActor* F : Fighters)
			{
				F->SetActorHiddenInGame(false);
			}
			for (USpotLightComponent* L : VictoryLights)
			{
				L->SetVisibility(false);
			}
		}
		bVictory = false;
		return;
	}
	bVictory = true;
	VictoryWho = Winner;
	VictoryTime = 0.f;
	// the fight stands still: the winner's clip is played here, outside it
	bPaused = true;
	bIntro = false;
	CinematicFrames = 0;
	ZoomFrames = 0;
	Shake = 0.f;
	ASDFighterActor* Body = Fighters[Winner];
	// its clip: its own (data/kombat.json "victory"), else its taunt (data/showcase.json), held a little past
	// its middle
	const AnimRef& V = Fight->fighter(Winner).data().victory;
	VictoryClip = UTF8_TO_TCHAR(V.clip.c_str());
	double From = V.from;
	VictoryHold = V.to;
	if (Body->ClipLength(VictoryClip) <= 0.f)
	{
		VictoryClip = ASDShowcaseFighter::TextOf(UTF8_TO_TCHAR(CharacterIds[Winner].c_str()), TEXT("taunt"));
		From = 0.0;
		VictoryHold = 0.6 * Body->ClipLength(VictoryClip);
	}
	const double Length = Body->ClipLength(VictoryClip);
	if (Length <= 0.0)
	{
		VictoryClip.Empty();   // none at all: it stays as the fight left it
	}
	VictoryHold = FMath::Clamp(VictoryHold, From, Length);
	VictoryClipTime = From;
	// first a moment in its stance, as the fight left it
	VictoryStance = UTF8_TO_TCHAR(Fight->fighter(Winner).data().idle.clip.c_str());
	if (VictoryClip.IsEmpty() || Body->ClipLength(VictoryStance) <= 0.f)
	{
		VictoryStance.Empty();
	}
	// the loser gone
	Fighters[1 - Winner]->SetActorHiddenInGame(true);
	// its lights: 0 the key, warm and soft, from our side and above; 1 and 2 its edges, from behind it on
	// either side, one red (MK1's fire), one cold
	while (VictoryLights.Num() < 3)
	{
		USpotLightComponent* L = NewObject<USpotLightComponent>(Camera);
		L->SetupAttachment(Camera->GetRootComponent());
		L->SetUsingAbsoluteLocation(true);
		L->SetUsingAbsoluteRotation(true);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetAttenuationRadius(1200.f);
		L->RegisterComponent();
		VictoryLights.Add(L);
	}
	const FLinearColor Colors[3] = {FLinearColor(1.f, 0.88f, 0.75f), FLinearColor(1.f, 0.16f, 0.05f), FLinearColor(0.7f, 0.8f, 1.f)};
	for (int32 i = 0; i < 3; ++i)
	{
		USpotLightComponent* L = VictoryLights[i];
		L->SetLightColor(Colors[i]);
		L->SetSourceRadius(i == 0 ? 30.f : 6.f);
		L->SetInnerConeAngle(i == 0 ? 20.f : 14.f);
		L->SetOuterConeAngle(i == 0 ? 38.f : 30.f);
		L->SetCastShadows(i == 0);
		L->SetVisibility(true);
	}
	TickVictory(0.f);     // the pose this very frame
	UpdateCamera(0.f);    // and the camera on it
}

bool ASDFightGameMode::IsVictoryPosed() const
{
	return bVictory && (VictoryClip.IsEmpty() || (!IsVictoryLeadIn() && VictoryClipTime >= VictoryHold - kVictoryPlateBefore));
}

void ASDFightGameMode::TickVictory(float DeltaSeconds)
{
	if (!bVictory)
	{
		return;
	}
	VictoryTime += DeltaSeconds;
	ASDFighterActor* Body = Fighters[VictoryWho];
	if (IsVictoryLeadIn())
	{
		Body->HoldExtra(VictoryStance, FMath::Fmod(VictoryTime, Body->ClipLength(VictoryStance)), 0, 0);
	}
	else if (!VictoryClip.IsEmpty())
	{
		// at its own speed, then slowing almost to a stop as it comes to the last pose
		const double Slow = FMath::SmoothStep(VictoryHold - kVictorySlowFrom, VictoryHold + 0.05, VictoryClipTime);
		const double Rate = FMath::Lerp(1.0, kVictoryCrawl, Slow);
		VictoryClipTime = FMath::Min(VictoryClipTime + DeltaSeconds * Rate, double(Body->ClipLength(VictoryClip)));
		Body->HoldExtra(VictoryClip, float(VictoryClipTime), VictoryStance.IsEmpty() ? 0 : kVictoryBlend, 1);
	}
	Fighters[1 - VictoryWho]->SetActorHiddenInGame(true);
}

void ASDFightGameMode::UpdateVictoryCamera(float DeltaSeconds)
{
	const ASDFighterActor* Body = Fighters[VictoryWho];
	const double Facing = Fight->fighter(VictoryWho).facing();
	// the body's middle, where its clip has taken it (a step, a jump), followed smoothly
	FVector Hips(Fight->fighter(VictoryWho).x(), 0.0, 100.0);
	if (Body->Mesh && Body->Mesh->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE)
	{
		Hips = Body->Mesh->GetBoneLocation(TEXT("pelvis"));
	}
	VictoryLook = VictoryTime <= 0.f ? Hips : FMath::VInterpTo(VictoryLook, Hips, DeltaSeconds, 2.5f);
	const double Out = 1.0 - FMath::Pow(1.0 - FMath::Clamp(double(VictoryTime / kVictoryPullOut), 0.0, 1.0), 3.0);
	// out from the waist to the whole body, then slowly in again a little
	const double Dist = FMath::Lerp(kVictoryNear, kVictoryFar, Out) - 60.0 * FMath::Clamp((VictoryTime - kVictoryPullOut) / 4.0, 0.0, 1.0);
	// from well round its side to nearly in front of it, all through
	const double Round = FMath::DegreesToRadians(FMath::Lerp(60.0, 25.0, FMath::Clamp(VictoryTime / 6.0, 0.0, 1.0)));
	// on the waist close in, the chest once out; from low, looking a little up
	const FVector Look = VictoryLook + FVector(0.0, 0.0, FMath::Lerp(0.0, 12.0, Out));
	const FVector Dir(Facing * FMath::Cos(Round), FMath::Sin(Round), 0.0);
	const FVector Loc = Look + Dir * Dist + FVector(0.0, 0.0, FMath::Lerp(-15.0, -50.0, Out));
	Camera->GetCameraComponent()->SetFieldOfView(kVictoryFov);
	Camera->SetActorLocationAndRotation(Loc, (Look - Loc).Rotation());
	// the lights, round the body as the camera sees it
	const FVector ToCam = (Loc - Look).GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, ToCam);
	const FVector Chest = VictoryLook + FVector(0.0, 0.0, 30.0);
	const FVector At[3] = {
		Chest + ToCam * 220.0 + Side * 150.0 + FVector(0.0, 0.0, 110.0),
		Chest - ToCam * 240.0 + Side * 120.0 + FVector(0.0, 0.0, 60.0),
		Chest - ToCam * 240.0 - Side * 110.0 + FVector(0.0, 0.0, 140.0)};
	const float Power[3] = {kVictoryKey, kVictoryRed, kVictoryCold};
	for (int32 i = 0; i < VictoryLights.Num() && i < 3; ++i)
	{
		VictoryLights[i]->SetWorldLocationAndRotation(At[i], (Chest - At[i]).Rotation());
		VictoryLights[i]->SetIntensity(Power[i]);
	}
}

void ASDFightGameMode::StepFight()
{
	if (CinematicFrames > 0)
	{
		--CinematicFrames;
	}
	if (ZoomFrames > 0)
	{
		--ZoomFrames;
	}
	// training: the dummy never runs out of health
	if (bTraining && Fight->fighter(1).health() <= 0 && Fight->fighter(1).canAct())
	{
		Fight->fighter(1).takeDamage(-Fight->fighter(1).data().health);
	}
	// the fatality's word once the kill has played; a new fight a while after the end
	if (CinematicFrames == 0 && bFatalityShown)
	{
		bFatalityShown = false;
		Banner = TEXT("FATALITY");
		BannerColor = FLinearColor(0.9f, 0.05f, 0.02f);
		BannerTime = 3.5f;
	}
	// a new fight a while after the end, unless a round manager runs the match (SetAutoRestart(false))
	if (Fight->winner() >= 0 && !bScripted && bAutoRestart && ++EndFrames > 60 * 7)
	{
		StartFight();
		return;
	}
	++RoundFrame;
	const FrameInput Left = bScripted ? ScriptInput() : ReadPlayer();
	LastInput = Left;
	const FrameInput Right = bSecondPlayer ? ReadPlayer(1) : (Cpu && !bScripted) ? Cpu->nextInput(*Fight, 1) : DummyInput();
	Fight->step(Left, Right);
	ShowFight();
}

// one frame of the clip preview: the clip plays at its own speed, then the next one starts
void ASDFightGameMode::StepPreview()
{
	if (PreviewIndex >= Preview.Num())
	{
		FPlatformMisc::RequestExit(false, TEXT("SD preview done"));
		return;
	}
	const FString Name = Preview[PreviewIndex];
	const double Len = Fighters[0]->ClipLength(Name);
	PreviewLabel = FString::Printf(TEXT("%s  %.2f s"), *Name, PreviewFrame / 60.0);
	Fighters[0]->SetActorLocation(FVector(0.0, 0.0, 0.0));
	Fighters[0]->ShowClip(Name, float(PreviewFrame / 60.0), uint32(PreviewIndex));
	if (++PreviewFrame > int32(Len * 60.0))
	{
		PreviewFrame = 0;
		++PreviewIndex;
	}
	// the camera follows the hips, so poses high in the air stay in the picture
	const double Hips = Fighters[0]->Mesh->GetBoneLocation(TEXT("pelvis")).Z;
	CameraFocus = FVector(30.0, 0.0, FMath::Max(100.0, Hips + 10.0));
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
			Shake = FMath::Max(Shake, 3.f);
		}
		Fighters[i]->ShowFrame(F);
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

void ASDFightGameMode::OnFightEvent(const FightEvent& E)
{
	// tell the observers (HUD, rounds, announcer) first
	static_assert(int32(ESDFightEventType::KO) == int32(FightEvent::Type::KO), "ESDFightEventType must follow FightEvent::Type");
	if (Observers.Num() > 0)
	{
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

	if (E.type == FightEvent::Type::FinishHim)
	{
		Banner = TEXT("FINISH HIM");
		BannerColor = FLinearColor(0.95f, 0.1f, 0.05f);
		BannerTime = 3.f;
		return;
	}
	if (E.type == FightEvent::Type::KO)
	{
		Banner = TEXT("K.O.");
		BannerColor = FLinearColor::White;
		BannerTime = 3.f;
		return;
	}
	if (E.type == FightEvent::Type::Fatality)
	{
		CinematicFrames = CinematicTotal = 150;
		CinematicAttacker = E.attacker;
		bCinematicFatality = true;
		ZoomFrames = 0;
		bFatalityShown = true;
		BannerTime = 0.f;
		return;
	}
	if (E.type == FightEvent::Type::FatalBlow)
	{
		CinematicFrames = CinematicTotal = 120;
		CinematicAttacker = E.attacker;
		bCinematicFatality = false;
		ZoomFrames = 0;
		return;
	}
	if (E.type == FightEvent::Type::Throw)
	{
		// MK1: every throw is a little cinematic, filmed close the whole way
		const Fighter& A = Fight->fighter(E.attacker);
		const double Left = Fighters[E.attacker]->ClipLength(UTF8_TO_TCHAR(A.anim().clip.c_str())) - A.anim().time;
		ZoomAttacker = E.attacker;
		StartZoom(FVector(E.x, 0.0, 115.0), FMath::Max(40, int32(Left * 60.0)), false, -10.f * float(A.facing()), 0.08f, 3.f, 0.78f, true);
		Shake = FMath::Max(Shake, 2.f);
		return;
	}
	if (E.type == FightEvent::Type::Block)
	{
		Shake = FMath::Max(Shake, 1.5f);
		if (Fighters.IsValidIndex(1 - E.attacker))
		{
			Fighters[1 - E.attacker]->FlashShield(E.z);
		}
		return;
	}
	if (E.counter || E.punish)
	{
		Call[E.attacker] = E.counter ? TEXT("KOUNTER") : TEXT("PUNISH");
		CallTime[E.attacker] = 1.f;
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
	if (E.closeup)
	{
		// a flashy blow with its condition met: a quick close-up at half speed; the air slam's is
		// short and shakes the ground
		const bool Slam = A.airborne();
		ZoomAttacker = E.attacker;
		StartZoom(At, Slam ? 30 : 48, true, Slam ? 0.f : -9.f * float(A.facing()), 0.1f, Slam ? 2.f : 3.f, 0.72f, true);
		Shake = FMath::Max(Shake, Slam ? 9.f : 5.f);
	}
	ShownCombo[E.attacker] = E.combo;
	ShownDamage[E.attacker] = Fight->comboDamage(E.attacker);
	ComboTime[E.attacker] = 1.5f;
	Shake = FMath::Max(Shake, 2.f + E.damage / 12.f);
	// MK1's hit spark: a see-through pale flash where the blow lands, bigger for a heavy one or a close-up, red-tinged
	// on a Kounter
	const FLinearColor SparkTint = E.counter ? FLinearColor(1.f, 0.5f, 0.45f) : FLinearColor(0.8f, 0.9f, 1.f);
	ASDHitSpark::Spawn(GetWorld(), At, E.closeup ? 120.f : FMath::Min(65.f + 0.4f * E.damage, 95.f), SparkTint, E.closeup ? 0.28f : 0.22f);
	// blood, the way MK has it: a little on every blow, a burst on a close-up, a lot in a fatality. It comes
	// out of the body that was hit, just behind where the blow landed (not out of the attacker's fist, not
	// out of the victim's back), and flies on the way the blow went
	const FVector Wound(V.x() - A.facing() * V.data().width * 0.4, 0.0, E.z);
	const double Out = A.facing();
	const bool Fatal = E.paired && CinematicFrames > 0 && bCinematicFatality;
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

void ASDFightGameMode::StartZoom(const FVector& Focus, int32 Frames, bool bSlow, float Yaw, float Dolly, float Roll, float FovScale, bool bTrack)
{
	ZoomFocus = Focus;
	ZoomFov = FovScale;
	bZoomTrack = bTrack;
	ZoomFrames = ZoomTotal = FMath::Max(1, Frames);
	bZoomSlow = bSlow;
	ZoomYaw = Yaw;
	ZoomDolly = Dolly;
	ZoomRoll = Roll * (FMath::RandBool() ? 1.f : -1.f);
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

FrameInput ASDFightGameMode::ReadPlayer(int32 Index)
{
	FrameInput In;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, Index);
	if (!PC)
	{
		return In;
	}
	auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
	const float StickX = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const float StickY = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	const bool Right = Down(EKeys::D) || Down(EKeys::Right) || Down(EKeys::Gamepad_DPad_Right) || StickX > 0.5f;
	const bool Left = Down(EKeys::A) || Down(EKeys::Left) || Down(EKeys::Gamepad_DPad_Left) || StickX < -0.5f;
	const bool Up = Down(EKeys::W) || Down(EKeys::Up) || Down(EKeys::Gamepad_DPad_Up) || StickY > 0.5f;
	const bool Dn = Down(EKeys::S) || Down(EKeys::Down) || Down(EKeys::Gamepad_DPad_Down) || StickY < -0.5f;
	In.x = (Right ? 1 : 0) - (Left ? 1 : 0);
	In.y = (Up ? 1 : 0) - (Dn ? 1 : 0);
	uint8 Held = 0;
	if (Down(EKeys::U) || Down(EKeys::Gamepad_FaceButton_Left)) Held |= kButton1;     // □
	if (Down(EKeys::I) || Down(EKeys::Gamepad_FaceButton_Top)) Held |= kButton2;      // △
	if (Down(EKeys::J) || Down(EKeys::Gamepad_FaceButton_Bottom)) Held |= kButton3;   // ✕
	if (Down(EKeys::K) || Down(EKeys::Gamepad_FaceButton_Right)) Held |= kButton4;    // ○
	if (Down(EKeys::L) || Down(EKeys::Gamepad_RightTrigger) || Down(EKeys::Gamepad_RightShoulder)) Held |= kBlock;   // RT 擋
	if (Down(EKeys::O) || Down(EKeys::Gamepad_LeftShoulder)) Held |= kThrow;                                           // LB 摔
	if (Down(EKeys::Gamepad_LeftTrigger)) Held |= kStance;                                                               // LT (+RT: fatal blow)
	if (Down(EKeys::P)) Held |= kStance | kBlock;                                                                        // keyboard fatal blow
	In.held = Held;
	for (const FKey& K : {EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_FaceButton_Bottom,
						  EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right})
	{
		bPadSeen |= Down(K);
	}
	bPadSeen |= FMath::Abs(StickX) > 0.5f || FMath::Abs(StickY) > 0.5f;
	return In;
}

FrameInput ASDFightGameMode::DummyInput() const
{
	FrameInput In;
	const int32 Now = Fight->frame();
	for (const FDummyPress& P : DummyPresses)
	{
		if (P.Hold > 0 ? (Now >= P.At && Now < P.At + P.Hold) : (Now == P.At || Now == P.At - 1))   // the direction a frame early, then the button
		{
			In = P.In;
			if (Now == P.At - 1) In.held = 0;
			return In;
		}
	}
	if (DummyMode == TEXT("block"))
	{
		In.held = kBlock;
	}
	else if (DummyMode == TEXT("crouch"))
	{
		In.y = -1;
		In.held = kBlock;
	}
	return In;
}

// Plays the script like a player: each input a few frames after the attack before it came out;
// "air" waits for the other fighter to be launched, "wN" waits N frames.
FrameInput ASDFightGameMode::ScriptInput()
{
	FrameInput In;
	const Fighter& Me = Fight->fighter(0);
	if (Pending.Num() > 0)
	{
		In = Pending[0];
		Pending.RemoveAt(0);
		if (Pending.Num() == 0 && bPendingPress)
		{
			bPendingPress = false;
			ScriptSerial = Me.anim().serial;
			bScriptWaitSerial = true;
			ScriptWait = 0;
		}
		return In;
	}
	if (bScriptWaitAir)
	{
		if (!Fight->fighter(1).airborne()) return In;
		bScriptWaitAir = false;
		ScriptWait = 6;
	}
	if (bScriptWaitSerial)
	{
		if (Me.anim().serial == ScriptSerial && ScriptWait-- > -60) return In;
		bScriptWaitSerial = false;
		ScriptWait = 6;
	}
	if (ScriptWait > 0)
	{
		--ScriptWait;
		return In;
	}
	if (ScriptPos >= Script.Num()) return In;
	FString Tok = Script[ScriptPos++].TrimStartAndEnd();
	if (Tok == TEXT("R") || Tok.StartsWith(TEXT("R:")))   // the next segment of a demo reel: a new fight
	{
		Segment = Tok.Len() > 2 ? Tok.Mid(2).Replace(TEXT(";"), TEXT(" ")) : FString(TEXT(" "));
		SegmentStarts.Add(FramesRun);
		FString Lines;
		for (int32 i = 0; i < SegmentStarts.Num(); ++i)
		{
			Lines += FString::Printf(TEXT("%d %d\n"), i, SegmentStarts[i]);
		}
		FFileHelper::SaveStringToFile(Lines, *(ShotDir / TEXT("segments.txt")));
		Pending.Reset();
		bPendingPress = bScriptWaitSerial = bScriptWaitAir = false;
		ScriptWait = 0;
		StartFight();
		return FrameInput();
	}
	// "BF2!": a special enhanced (擋 pressed right after the button)
	const bool bEnhance = Tok.EndsWith(TEXT("!"));
	if (bEnhance)
	{
		Tok.LeftChopInline(1);
	}
	if (Tok == TEXT("air"))
	{
		bScriptWaitAir = true;
		return In;
	}
	if (Tok.StartsWith(TEXT("w")))
	{
		ScriptWait = FCString::Atoi(*Tok.Mid(1));
		return In;
	}
	auto Stick = [](TCHAR D)
	{
		FrameInput S;
		S.x = D == TEXT('F') ? 1 : D == TEXT('B') ? -1 : 0;
		S.y = D == TEXT('D') ? -1 : D == TEXT('U') ? 1 : 0;
		return S;
	};
	auto Queue = [&](const FrameInput& F) { Pending.Add(F); };
	if (Tok == TEXT("HF") || Tok == TEXT("HB"))   // walk forward / back for half a second
	{
		FrameInput S;
		S.x = Tok == TEXT("HF") ? 1 : -1;
		for (int32 k = 0; k < 30; ++k)
		{
			Queue(S);
		}
		return ScriptInput();
	}
	if (Tok == TEXT("JH"))   // up-forward held a moment: a jump out of a launcher that landed
	{
		FrameInput S;
		S.y = 1;
		S.x = 1;
		for (int32 k = 0; k < 8; ++k)
		{
			Queue(S);
		}
		return ScriptInput();
	}
	if (Tok == TEXT("J") || Tok == TEXT("JU") || Tok == TEXT("JB"))
	{
		FrameInput S;
		S.y = 1;
		S.x = Tok == TEXT("J") ? 1 : Tok == TEXT("JB") ? -1 : 0;
		Queue(S);
		return ScriptInput();
	}
	if (Tok == TEXT("FF") || Tok == TEXT("BB"))
	{
		Queue(Stick(Tok[0]));
		Queue(FrameInput());
		Queue(Stick(Tok[0]));
		ScriptWait = 6;
		return ScriptInput();
	}
	if (Tok == TEXT("T") || Tok == TEXT("BT") || Tok == TEXT("FB"))
	{
		FrameInput S = Tok == TEXT("BT") ? Stick(TEXT('B')) : FrameInput();
		S.held = Tok == TEXT("FB") ? uint8(kBlock | kStance) : uint8(kThrow);
		Queue(S);
		Queue(FrameInput());
		ScriptWait = 10;
		return ScriptInput();
	}
	if (Tok.Len() >= 3 && FChar::IsDigit(Tok[Tok.Len() - 1]))   // a special: a motion, then the button
	{
		for (int32 k = 0; k < Tok.Len() - 2; ++k)
		{
			Queue(Stick(Tok[k]));
		}
		FrameInput Last = Stick(Tok[Tok.Len() - 2]);
		const TCHAR B = Tok[Tok.Len() - 1];
		Last.held = B == TEXT('1') ? kButton1 : B == TEXT('2') ? kButton2 : B == TEXT('3') ? kButton3 : kButton4;
		Queue(Last);
		Queue(FrameInput());
		if (bEnhance)
		{
			FrameInput Bl;
			Bl.held = kBlock;
			Queue(FrameInput());
			Queue(Bl);
			Queue(FrameInput());
		}
		bPendingPress = true;
		return ScriptInput();
	}
	const TCHAR Dir = Tok.Len() > 1 ? Tok[0] : TEXT(' ');
	const TCHAR Btn = Tok[Tok.Len() - 1];
	In.x = Dir == TEXT('F') ? 1 : Dir == TEXT('B') ? -1 : 0;
	In.y = Dir == TEXT('D') ? -1 : Dir == TEXT('U') ? 1 : 0;
	In.held = Btn == TEXT('1') ? kButton1 : Btn == TEXT('2') ? kButton2 : Btn == TEXT('3') ? kButton3 : kButton4;
	ScriptSerial = Me.anim().serial;
	bScriptWaitSerial = true;
	ScriptWait = 0;
	return In;
}

void ASDFightGameMode::FaceView(int32 Index, FVector& Loc, FVector& Look) const
{
	const ASDFighterActor* F = Fighters.IsValidIndex(Index) ? Fighters[Index].Get() : nullptr;
	const double X = Fight->fighter(Index).x();
	const double Facing = Fight->fighter(Index).facing();
	FVector Head(X, 0.0, 165.0);
	if (F && F->Mesh && F->Mesh->GetBoneIndex(TEXT("head")) != INDEX_NONE)
	{
		Head = F->Mesh->GetBoneLocation(TEXT("head"));
	}
	Head.Z -= IntroBreath[Index];   // the shot holds still while the body breathes
	// the face: a little in front of and above the head bone
	Look = Head + FVector(Facing * 7.0, 0.0, 3.0);
	// nearly straight in front of it, a little round to our side and a little below, looking up into it
	const double R = FMath::DegreesToRadians(12.0);
	Loc = Look + FVector(Facing * FMath::Cos(R), FMath::Sin(R), 0.0) * kFaceDistance + FVector(0.0, 0.0, -22.0);
}

void ASDFightGameMode::BodyView(int32 Index, float Push, FVector& Loc, FVector& Look) const
{
	const double X = Fight->fighter(Index).x();
	const double Facing = Fight->fighter(Index).facing();
	// the middle of the body, a little towards the way it faces
	Look = FVector(X + Facing * 10.0, 0.0, 118.0 - IntroBreath[Index]);
	// in front of it and well round to our side (three quarters on), low, looking a little up at it;
	// from head to shins, coming in to head to thighs
	const double R = FMath::DegreesToRadians(35.0);
	const double D = FMath::Lerp(440.0, 350.0, double(Push));
	Loc = Look + FVector(Facing * FMath::Cos(R), FMath::Sin(R), 0.0) * D + FVector(0.0, 0.0, -38.0);
}

void ASDFightGameMode::UpdateCamera(float DeltaSeconds)
{
	if (!Camera) return;
	if (bVictory && Fight)
	{
		UpdateVictoryCamera(DeltaSeconds);
		return;
	}
	const double A = Fight->fighter(0).x(), B = Fight->fighter(1).x();
	const double Spread = FMath::Abs(A - B);
	// near enough that the fighters stand about seven tenths of the picture's height, their feet near its
	// foot (MK1); further back as they part, so both stay in the picture
	const double TanHalf = FMath::Tan(FMath::DegreesToRadians(kBaseFov * 0.5));
	const double Dist = FMath::Clamp((Spread / 2.0 + 110.0) / TanHalf, 610.0, 1400.0);
	// the camera never looks past a wall: in the corner the wall stands at the picture's edge
	const double HalfView = Dist * TanHalf;
	const double EdgeRoom = FMath::Max(0.0, Fight->stageHalfWidth() + 40.0 - HalfView);
	const double Mid = FMath::Clamp((A + B) / 2, -EdgeRoom, EdgeRoom);
	// rise with a fighter juggled in the air, so the juggle stays in the picture
	// a juggled body takes the camera up with it; a jump only a little (the one on the floor stays in the picture)
	auto Up = [](const Fighter& F)
	{
		if (!F.airborne()) return 0.0;
		const double K = FCString::Strcmp(UTF8_TO_TCHAR(F.stateName()), TEXT("juggle")) == 0 ? 0.8 : 0.3;
		return FMath::Max(0.0, F.bodyHeight() - 90.0) * K / 0.8;
	};
	const double Air = FMath::Max(Up(Fight->fighter(0)), Up(Fight->fighter(1)));
	const FVector Want(Mid, 0.0, kLookZ + 0.8 * Air);
	if (Preview.Num() == 0)
	{
		CameraFocus = FMath::VInterpTo(CameraFocus, Want, DeltaSeconds, 9.f);
	}
	FVector Jitter = FVector::ZeroVector;
	if (Shake > 0.05f)
	{
		Jitter = FVector(FMath::FRandRange(-Shake, Shake), 0.0, FMath::FRandRange(-Shake, Shake));
		Shake *= FMath::Exp(-DeltaSeconds * 18.f);
	}
	if (CinematicFrames > 0)
	{
		// low and close, swinging round from behind the attacker's shoulder
		const float U = 1.f - CinematicFrames / float(FMath::Max(1, CinematicTotal));
		const double Side = Fight->fighter(CinematicAttacker).facing();
		double Yaw = -90.0 + Side * (55.0 - 70.0 * U);
		double Pitch = -4.0;
		if (bCinematicFatality)   // three cuts: low behind the killer, high over them, wide in front
		{
			Yaw = U < 0.35f ? -90.0 + Side * 60.0 : U < 0.7f ? -90.0 - Side * 35.0 : -90.0 + Side * (10.0 - 30.0 * U);
			Pitch = U < 0.35f ? 2.0 : U < 0.7f ? -28.0 : -8.0;
		}
		const FRotator R(Pitch, Yaw, 0.0);
		Camera->GetCameraComponent()->SetFieldOfView(32.f);   // the cinematics' framing was set with this lens
		// a fatality throws the other body far: watch the killer, from further off
		const double LookX = bCinematicFatality ? Fight->fighter(CinematicAttacker).x() : Mid;
		double LookZ = 115.0 + 0.4 * Air;
		if (bCinematicFatality && Fighters.IsValidIndex(CinematicAttacker))   // a kill from the sky: look up at it
		{
			LookZ = FMath::Max(LookZ, 0.75 * Fighters[CinematicAttacker]->Mesh->GetBoneLocation(TEXT("pelvis")).Z);
		}
		FVector Look = FVector(LookX, 0.0, LookZ);
		double Far = bCinematicFatality ? (U < 0.35f ? 380.0 : U < 0.7f ? 520.0 : 640.0) : 430.0;
		FRotator View = R;
		if (bCinematicFatality && Fighters.IsValidIndex(CinematicAttacker))
		{
			// the killer still up in the sky: wide, from the victim's side, looking up at both
			const double KillerZ = Fighters[CinematicAttacker]->Mesh->GetBoneLocation(TEXT("pelvis")).Z;
			const bool bVisible = Fighters[CinematicAttacker]->Mesh->IsVisible();
			if (KillerZ > 230.0 || !bVisible)
			{
				const double VictimX = Fight->fighter(1 - CinematicAttacker).x();
				Look = FVector(0.5 * (VictimX + LookX), 0.0, bVisible ? 0.5 * (KillerZ + 90.0) : 220.0);
				View = FRotator(6.0, -90.0 + Side * 8.0, 0.0);
				Far = 1600.0;   // (with the cinematics' narrow lens: the sky and the floor both in it)
			}
		}
		Camera->SetActorLocationAndRotation(Look - View.Vector() * Far + Jitter, View);
		return;
	}
	// a little above the fighters' waists, looking a touch down at them: little floor, as in MK1
	FVector Loc = CameraFocus + FVector(0.0, Dist, kRise);
	FRotator Rot(-FMath::RadiansToDegrees(FMath::Atan2(kRise, Dist)), -90.0, 0.0);
	float Fov = kBaseFov;
	if (ZoomFrames > 0)
	{
		if (bZoomTrack)   // between the two, wherever the blow or the throw takes them
		{
			auto Hips = [](const Fighter& F) { return F.airborne() ? F.bodyHeight() + 10.0 : 115.0; };
			// mostly on the one taking the blow (slammed down, thrown away)
			const double Z = 0.35 * Hips(Fight->fighter(ZoomAttacker)) + 0.65 * Hips(Fight->fighter(1 - ZoomAttacker));
			ZoomFocus = FMath::VInterpTo(ZoomFocus, FVector(0.5 * (A + B), 0.0, Z), DeltaSeconds, 12.f);
		}
		// in quickly, held, out a little slower
		const float T = 1.f - ZoomFrames / float(ZoomTotal);
		const float K = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(FMath::Min(T / 0.15f, (1.f - T) / 0.25f), 0.f, 1.f), 2.f);
		const FVector Off = (Loc - ZoomFocus).RotateAngleAxis(ZoomYaw * K, FVector::UpVector) * (1.0 - ZoomDolly * K);
		Loc = ZoomFocus + Off;
		FRotator Aim = (ZoomFocus - Loc).Rotation();
		Aim.Roll = ZoomRoll;
		Rot = FQuat::Slerp(Rot.Quaternion(), Aim.Quaternion(), K).Rotator();
		Fov = FMath::Lerp(kBaseFov, kBaseFov * ZoomFov, K);
	}
	if (bIntro && Fight && IntroStyle == EIntroStyle::Faces)
	{
		// the round's opening: each face filling the picture, held still; between them the camera swings
		// out towards us (looking across at the two, not at the wall behind them); from the second face
		// it pulls back out to the fight's view
		constexpr float kFaceFov = 28.f;
		auto Ease = [](float T) { return FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(T, 0.f, 1.f), 2.f); };
		auto Part = [](float T, float From, float To) { return FMath::Clamp((T - From) / FMath::Max(0.05f, To - From), 0.f, 1.f); };
		const float T = IntroTime;
		const FVector FightLook = Loc + Rot.Vector() * 1000.0;
		FVector LocA, LookA, LocB, LookB, ShotLoc, ShotLook;
		FaceView(0, LocA, LookA);
		FaceView(1, LocB, LookB);
		// each face's light, in its own shot's frame: slowly round the face from the right of the picture,
		// across the front, to the left, through that face's time on screen (the lit side going with it)
		const FVector Shots[2][2] = {{LocA, LookA}, {LocB, LookB}};
		const float Sweeps[2] = {Part(T, 0.f, kIntroFaceA), Part(T, kIntroMoveEnd, kIntroFaceOut)};
		for (int32 i = 0; i < FaceLights.Num() && i < 2; ++i)
		{
			const FRotationMatrix Frame((Shots[i][1] - Shots[i][0]).Rotation());
			const double Phi = FMath::DegreesToRadians(FMath::Lerp(60.0, -60.0, double(FMath::SmoothStep(0.f, 1.f, Sweeps[i]))));
			const FVector At = Shots[i][1] - Frame.GetUnitAxis(EAxis::X) * (20.0 + 100.0 * FMath::Cos(Phi))
				+ Frame.GetUnitAxis(EAxis::Y) * (120.0 * FMath::Sin(Phi)) + Frame.GetUnitAxis(EAxis::Z) * 20.0;
			FaceLights[i]->SetWorldLocationAndRotation(At, (Shots[i][1] - At).Rotation());
			// dimmer as it crosses the front (lit straight on, the face would go flat and too bright)
			FaceLights[i]->SetIntensity(10.f * float(0.5 + 0.5 * FMath::Abs(FMath::Sin(Phi))));
		}
		float ShotFov = kFaceFov;
		if (T < kIntroMoveEnd)
		{
			// slow off the first face, very fast through the middle, slow again onto the second
			const float M = FMath::InterpEaseInOut(0.f, 1.f, Part(T, kIntroFaceA, kIntroMoveEnd), 4.5f);
			// (wider as it swings out, so both lit heads stay in the picture)
			const float Swing = FMath::Sin(PI * M);
			ShotLoc = FMath::Lerp(LocA, LocB, M) + FVector(0.0, 220.0 * Swing, 0.0);
			ShotLook = FMath::Lerp(LookA, LookB, M);
			ShotFov = kFaceFov + 34.f * Swing;
		}
		else if (T < kIntroFaceOut)
		{
			ShotLoc = LocB;
			ShotLook = LookB;
		}
		else
		{
			const float Out = Ease(Part(T, kIntroFaceOut, kIntroEnd));
			ShotLoc = FMath::Lerp(LocB, Loc, Out);
			ShotLook = FMath::Lerp(LookB, FightLook, Out);
			ShotFov = FMath::Lerp(kFaceFov, Fov, Out);
		}
		Loc = ShotLoc;
		Rot = (ShotLook - ShotLoc).Rotation();
		Fov = ShotFov;
	}
	else if (bIntro && Fight && !bIntroShort && !(IntroStyle == EIntroStyle::Silhouette && IntroTime >= IntroFeatureEnd()))
	{
		// Silhouette and Versus: black figures against their names, edge lights behind them (Versus: until
		// a light comes round from the side onto their fronts); the camera eases in, then pulls back out
		// to the fight's view
		auto Ease = [](float T) { return FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(T, 0.f, 1.f), 2.f); };
		auto Part = [](float T, float From, float To) { return FMath::Clamp((T - From) / FMath::Max(0.05f, To - From), 0.f, 1.f); };
		const float T = IntroTime;
		const FVector FightLook = Loc + Rot.Vector() * 1000.0;
		FVector ShotLoc, ShotLook;
		float ShotFov = 44.f;
		float Lit[2] = {0.f, 0.f};      // each one's front light, 0 (a black figure) .. 1
		bool bRim[2] = {false, false};  // each one's edge light
		if (IntroStyle == EIntroStyle::Silhouette)
		{
			// one, then a cut to the other
			const int32 Who = T < kSilOne ? 0 : 1;
			const float Local = FMath::Min(T - Who * kSilOne, kSilOne);
			BodyView(Who, Ease(Local / kSilOne), ShotLoc, ShotLook);
			bRim[Who] = true;   // (black all through: only its edges are lit)
		}
		else
		{
			// the two together, straight on, a little low
			ShotLook = FVector((A + B) / 2.0, 0.0, 120.0);
			const float Push = Ease(FMath::Min(T, kVsHold) / kVsHold);
			ShotLoc = ShotLook + FVector(0.0, FMath::Lerp(650.0, 570.0, double(Push)), -25.0);
			ShotFov = kBaseFov;
			Lit[0] = Lit[1] = Ease(Part(T, kVsLit, kVsLitBy));
			bRim[0] = bRim[1] = true;
		}
		for (int32 i = 0; i < 2 && i < FaceLights.Num(); ++i)
		{
			const FVector Body(Fight->fighter(i).x(), 0.0, 120.0);
			FVector ToCam = ShotLoc - Body;
			ToCam.Z = 0.0;
			ToCam = ToCam.GetSafeNormal();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, ToCam);
			if (IntroStyle == EIntroStyle::Silhouette)
			{
				// two edge lights behind the figure and above it, red on one side, cold on the other
				const FVector RedAt = Body - ToCam * 260.0 + Side * 60.0 + FVector(0.0, 0.0, 140.0);
				FaceLights[i]->SetWorldLocationAndRotation(RedAt, (Body + FVector(0.0, 0.0, 30.0) - RedAt).Rotation());
				FaceLights[i]->SetIntensity(bRim[i] ? kSilRed : 0.f);
				if (RimLights.IsValidIndex(i))
				{
					const FVector ColdAt = Body - ToCam * 260.0 - Side * 60.0 + FVector(0.0, 0.0, 130.0);
					RimLights[i]->SetWorldLocationAndRotation(ColdAt, (Body + FVector(0.0, 0.0, 30.0) - ColdAt).Rotation());
					RimLights[i]->SetIntensity(bRim[i] ? kSilCold : 0.f);
				}
				continue;
			}
			// the front light: from well round the side (only an edge of the body) onto the front as it comes up
			const double Phi = FMath::DegreesToRadians(FMath::Lerp(75.0, 30.0, double(Lit[i])));
			const FVector At = Body + (ToCam * FMath::Cos(Phi) + Side * FMath::Sin(Phi)) * 220.0 + FVector(0.0, 0.0, 60.0);
			FaceLights[i]->SetWorldLocationAndRotation(At, (Body + FVector(0.0, 0.0, 15.0) - At).Rotation());
			FaceLights[i]->SetIntensity(32.f * Lit[i]);
			// the edge: from behind, above and off to the other side
			if (RimLights.IsValidIndex(i))
			{
				const FVector RimAt = Body - ToCam * 200.0 - Side * 70.0 + FVector(0.0, 0.0, 150.0);
				RimLights[i]->SetWorldLocationAndRotation(RimAt, (Body + FVector(0.0, 0.0, 30.0) - RimAt).Rotation());
				RimLights[i]->SetIntensity(bRim[i] ? 90.f : 0.f);
			}
		}
		// off the fighters: back out to the fight's view
		if (T > IntroFeatureEnd())
		{
			const float Out = Ease(Part(T, IntroFeatureEnd(), IntroLength()));
			ShotLoc = FMath::Lerp(ShotLoc, Loc, double(Out));
			ShotLook = FMath::Lerp(ShotLook, FightLook, double(Out));
			ShotFov = FMath::Lerp(ShotFov, Fov, Out);
		}
		Loc = ShotLoc;
		Rot = (ShotLook - ShotLoc).Rotation();
		Fov = ShotFov;
	}
	Camera->GetCameraComponent()->SetFieldOfView(Fov);
	Camera->SetActorLocationAndRotation(Loc + Jitter, Rot);
	// the opening's fades to and from black
	if (APlayerCameraManager* View = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const float Dark = IntroDark();
		if (Dark > 0.f)
		{
			View->SetManualCameraFade(Dark, FLinearColor::Black, false);
			bIntroFaded = true;
		}
		else if (bIntroFaded)
		{
			View->StopCameraFade();
			bIntroFaded = false;
		}
	}
}
