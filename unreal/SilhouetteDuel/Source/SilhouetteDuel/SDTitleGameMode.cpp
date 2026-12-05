#include "SDTitleGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Engine.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.h"
#include "SDTitleWidget.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	// the camera drifts round the middle of the stage (ASDTitleGameMode::Centre), never stopping

	// the page's fighters stand in the middle of the stage (hidden while the menu shows); the camera frames
	// them in the left half of the screen from the front (+Y), the stage behind them out of focus
	const FLinearColor kStoryTint(0.22f, 0.21f, 0.22f);
	constexpr double kStoryDistance = 340.0;   // the camera, for one fighter: the whole body, room for kicks
	constexpr float kStoryFov = 62.f;
	constexpr double kPairDistance = 600.0;    // the camera, when two fighters show a rule (a throw spreads them out)
	constexpr float kPairFov = 70.f;
	constexpr float kStoryPause = 0.9f;        // the stance between two moves
	constexpr float kDemoTurn = -25.f;         // as the select screen's stand-off: side on, facing each other (their stance faces the camera)
	constexpr float kSlowMotion = 0.6f;        // the pages' fighters move at this speed (they are not the point)
	// the blur: depth of field, a wide-open lens on a big sensor; on the Controls page (no one to look at)
	// it focuses just in front of the camera, so the whole stage is soft
	constexpr float kBlurFstop = 0.8f;
	constexpr float kSensorWidth = 150.f;       // mm
	constexpr double kNearFocus = 100.0;        // cm

	// the backdrop: the ASIAN_Cave pack (Fab; not in git), its cave and its night lights. It is loaded turned and
	// moved so that kCaveSpot (a point on its floor, in the pack's own coordinates) is the middle of our stage and
	// kCaveFacing (the direction, in the pack, the camera looks in) is the way our camera looks (-Y). Without it:
	// a stand-in floor in haze.
	const TCHAR* kCaveMaps[] = {TEXT("/Game/ASIAN_Cave/MAPS/Asian_Cave"), TEXT("/Game/ASIAN_Cave/MAPS/LIGHTING_NIGHT")};
	const FVector kCaveSpot(-7270.0, 940.0, 20.0);   // in front of the pack's own cine camera
	constexpr double kCaveFacing = -11.0;
	// its pictures were taken with its cine cameras (f/2.8, its manual exposure +7.3 on top): the same light,
	// fixed, whatever our lens does for its blur
	constexpr float kCaveExposure = -1.58f;

	// data/kombat.json, characters.<id> (read once)
	TSharedPtr<FJsonObject> KombatOf(const FString& Id)
	{
		static TSharedPtr<FJsonObject> Root;
		if (!Root)
		{
			FString Text;
			const FString Path = FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("data/kombat.json");
			if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
			{
				Root = MakeShared<FJsonObject>();
			}
		}
		const TSharedPtr<FJsonObject>* Chars = nullptr;
		const TSharedPtr<FJsonObject>* Char = nullptr;
		return Root->TryGetObjectField(TEXT("characters"), Chars) && (*Chars)->TryGetObjectField(Id, Char) ? *Char : nullptr;
	}

	// a two-fighter move (a throw, the fatal blow, the fatality): both clips start at `From`, `Distance` apart
	struct FPaired
	{
		FString Attacker, Victim;
		float From = 0.f;
		double Distance = 130.0;
	};
	bool PairedOf(const FString& Id, const FString& Key, FPaired& Out)
	{
		const TSharedPtr<FJsonObject> C = KombatOf(Id);
		const TSharedPtr<FJsonObject>* P = nullptr;
		const TSharedPtr<FJsonObject>* A = nullptr;
		const TSharedPtr<FJsonObject>* V = nullptr;
		if (!C || !C->TryGetObjectField(Key, P) || !(*P)->TryGetObjectField(TEXT("attacker"), A) || !(*P)->TryGetObjectField(TEXT("victim"), V)
			|| !(*A)->TryGetStringField(TEXT("clip"), Out.Attacker) || !(*V)->TryGetStringField(TEXT("clip"), Out.Victim))
		{
			return false;
		}
		double Start = 0.0;
		(*P)->TryGetNumberField(TEXT("start"), Start);
		(*P)->TryGetNumberField(TEXT("distance"), Out.Distance);
		Out.From = float(Start);
		return true;
	}

	// the clips of its special moves (specials[].attack -> attacks.<attack>.clip)
	TArray<FString> SpecialClipsOf(const FString& Id)
	{
		TArray<FString> Out;
		const TSharedPtr<FJsonObject> C = KombatOf(Id);
		const TArray<TSharedPtr<FJsonValue>>* Specials = nullptr;
		const TSharedPtr<FJsonObject>* Attacks = nullptr;
		if (C && C->TryGetArrayField(TEXT("specials"), Specials) && C->TryGetObjectField(TEXT("attacks"), Attacks))
		{
			for (const TSharedPtr<FJsonValue>& V : *Specials)
			{
				const TSharedPtr<FJsonObject>* Special = nullptr;
				const TSharedPtr<FJsonObject>* Attack = nullptr;
				FString Name, Clip;
				if (V->TryGetObject(Special) && (*Special)->TryGetStringField(TEXT("attack"), Name)
					&& (*Attacks)->TryGetObjectField(Name, Attack) && (*Attack)->TryGetStringField(TEXT("clip"), Clip))
				{
					Out.AddUnique(Clip);
				}
			}
		}
		return Out;
	}

	// its raised guard: anims.block's clip and the time the guard is up
	bool BlockPoseOf(const FString& Id, FString& Clip, float& At)
	{
		const TSharedPtr<FJsonObject> C = KombatOf(Id);
		const TSharedPtr<FJsonObject>* Anims = nullptr;
		const TSharedPtr<FJsonObject>* Block = nullptr;
		double To = 0.25;
		if (!C || !C->TryGetObjectField(TEXT("anims"), Anims) || !(*Anims)->TryGetObjectField(TEXT("block"), Block)
			|| !(*Block)->TryGetStringField(TEXT("clip"), Clip))
		{
			return false;
		}
		(*Block)->TryGetNumberField(TEXT("to"), To);
		At = float(To);
		return true;
	}
}

USDScreenWidget* ASDTitleGameMode::CreateScreen()
{
	TitleScreen = CreateWidget<USDTitleWidget>(GetWorld(), USDTitleWidget::StaticClass());
	return TitleScreen;
}

void ASDTitleGameMode::BeginPlay()
{
	BuildScene();
	BuildStoryStage();
	Super::BeginPlay();   // (creates the screen)
	if (!TitleScreen)
	{
		return;
	}
	// the character cards: a live portrait, a sentence and a story about each playable character
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		for (const FSDCharacterInfo& C : GI->GetRoster())
		{
			if (C.IsPlayable())
			{
				Playable.Add(C);
				TitleScreen->AddCharacterCard(C.DisplayName(), ASDShowcaseFighter::TextOf(C.Id, TEXT("intro")),
					ASDShowcaseFighter::TextOf(C.Id, TEXT("style")), ASDShowcaseFighter::TextOf(C.Id, TEXT("story")),
					AddPortrait(C, USDTitleWidget::CardPictureWidth, USDTitleWidget::CardPictureHeight, 40.f, 230.0));
			}
		}
	}
	// How to Play's demonstrations: the first character that has every paired move (else the first)
	for (const FSDCharacterInfo& C : Playable)
	{
		FPaired P;
		if (PairedOf(C.Id, TEXT("throw_forward"), P) && PairedOf(C.Id, TEXT("fatal_blow"), P) && PairedOf(C.Id, TEXT("fatality"), P))
		{
			DemoCharacter = C;
			break;
		}
	}
	if (DemoCharacter.Id.IsEmpty() && Playable.Num() > 0)
	{
		DemoCharacter = Playable[0];
	}
	// -sdstory=N (testing): opens the character page of card N
	int32 Story = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdstory="), Story))
	{
		TitleScreen->ShowStory(Story);
	}
	// -sdpage=controls / -sdpage=rulesN (testing): opens the Controls page or How to Play's page N
	FString Page;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdpage="), Page))
	{
		TitleScreen->OpenPageForTest(Page);
	}
}

void ASDTitleGameMode::BuildStoryStage()
{
	// the page's fighters, hidden until a page shows them; slow, since the page's words are the point
	StoryFighter = GetWorld()->SpawnActor<ASDShowcaseFighter>(Centre, FRotator::ZeroRotator);
	DemoPartner = GetWorld()->SpawnActor<ASDShowcaseFighter>(Centre, FRotator::ZeroRotator);
	for (ASDShowcaseFighter* F : {StoryFighter.Get(), DemoPartner.Get()})
	{
		F->SetSpeed(kSlowMotion);
		F->SetActorHiddenInGame(true);
	}
}

void ASDTitleGameMode::ShowStory(int32 Index)
{
	if (!StoryFighter || !DemoPartner)
	{
		return;
	}
	StoryShown = Playable.IsValidIndex(Index) ? Index : -1;
	Demo.Empty();
	bPair = false;
	DemoPartner->SetActorHiddenInGame(true);
	StoryFighter->SetActorHiddenInGame(StoryShown < 0);
	if (StoryShown < 0)
	{
		return;
	}
	StoryFighter->SetActorLocation(Centre);
	// facing right, towards the story, turned a little to the camera; a moment in its stance first
	StoryFighter->SetCharacter(Playable[StoryShown], kStoryTint, true, 30.f);
	StoryFighter->PlayIdle();
	StoryMoveLeft = 0.8f;
	PageAim = HeadOf(StoryFighter);
}

void ASDTitleGameMode::ShowDemo(const FString& InDemo)
{
	if (!StoryFighter || !DemoPartner || InDemo.IsEmpty() || DemoCharacter.Id.IsEmpty())
	{
		ShowStory(-1);
		return;
	}
	StoryShown = -1;
	Demo = InDemo;
	DemoCount = 0;
	DemoLeft = 0.6f;
	// one fighter for moves of its own; two (facing each other) to block, throw and finish
	bPair = Demo != TEXT("attacks") && Demo != TEXT("specials");
	StoryFighter->SetCharacter(DemoCharacter, kStoryTint, true, kDemoTurn);
	StoryFighter->SetActorHiddenInGame(false);
	StoryFighter->PlayIdle();
	DemoPartner->SetCharacter(DemoCharacter, kStoryTint, false, kDemoTurn);
	DemoPartner->SetActorHiddenInGame(!bPair);
	DemoPartner->PlayIdle();
	StoryFighter->SetActorLocation(Centre - FVector(bPair ? 75.0 : 0.0, 0.0, 0.0));
	DemoPartner->SetActorLocation(Centre + FVector(75.0, 0.0, 0.0));
	PageAim = bPair ? (HeadOf(StoryFighter) + HeadOf(DemoPartner)) / 2 : HeadOf(StoryFighter);
}

void ASDTitleGameMode::RunDemoStep()
{
	ASDShowcaseFighter* A = StoryFighter;   // on the left, facing right: the one the rule is about
	ASDShowcaseFighter* B = DemoPartner;
	const FString& Id = DemoCharacter.Id;
	float Length = 0.f;
	if (Demo == TEXT("attacks"))
	{
		Length = A->PlayRandomMove();
	}
	else if (Demo == TEXT("specials"))
	{
		const TArray<FString> Clips = SpecialClipsOf(Id);
		Length = Clips.Num() > 0 ? A->PlayClip(Clips[DemoCount % Clips.Num()]) : A->PlayRandomMove();
	}
	else if (Demo == TEXT("block"))
	{
		// the right one attacks, the left one keeps its guard up
		A->SetActorLocation(Centre - FVector(75.0, 0.0, 0.0));
		B->SetActorLocation(Centre + FVector(75.0, 0.0, 0.0));
		FString Guard;
		float At = 0.25f;
		if (BlockPoseOf(Id, Guard, At))
		{
			A->HoldPose(Guard, At);
		}
		Length = B->PlayRandomMove();
	}
	else
	{
		// a paired move: a throw (forward, then back), the fatal blow, the fatality
		const FString Key = Demo == TEXT("throw") ? (DemoCount % 2 == 0 ? TEXT("throw_forward") : TEXT("throw_back")) : Demo;
		FPaired P;
		if (PairedOf(Id, Key, P))
		{
			A->SetActorLocation(Centre - FVector(0.5 * P.Distance, 0.0, 0.0));
			B->SetActorLocation(Centre + FVector(0.5 * P.Distance, 0.0, 0.0));
			// both clips together, from the same moment (in the fighters' slow motion)
			Length = FMath::Max(A->PlayClip(P.Attacker, P.From), B->PlayClip(P.Victim, P.From));
		}
	}
	++DemoCount;
	DemoLeft = FMath::Max(Length, 0.5f) + 1.f;
}

void ASDTitleGameMode::BuildScene()
{
	if (LoadCave())
	{
		// the cave's own look (its post-process volume: colours, bloom), untouched: only the exposure fixed, and
		// no motion blur
		APostProcessVolume* Still = GetWorld()->SpawnActor<APostProcessVolume>();
		Still->bUnbound = true;
		Still->Priority = 10.f;
		FPostProcessSettings& S = Still->Settings;
		S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		S.AutoExposureApplyPhysicalCameraExposure = 0;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = kCaveExposure;
		FParse::Value(FCommandLine::Get(), TEXT("sdexposure="), S.AutoExposureBias);   // testing
		S.bOverride_MotionBlurAmount = true;
		S.MotionBlurAmount = 0.f;
	}
	else
	{
		// a stand-in stage: a dark floor fading into haze
		SpawnShape(TEXT("Plane"), Centre, FVector(80.0, 80.0, 1.0), FLinearColor(0.02f, 0.02f, 0.022f));
		SpawnFog(FLinearColor(0.05f, 0.03f, 0.03f), 0.01f);
		SpawnLight(FRotator(-30.0, -60.0, 0.0), 2.f, FLinearColor(0.75f, 0.8f, 0.95f), true, 2);
		SpawnLight(FRotator(-20.0, 90.0, 0.0), 4.f, FLinearColor(1.f, 0.2f, 0.12f), false, 1);
		SpawnLook(0.f, 0.55f);
	}
	Camera = SpawnCamera(Centre + FVector(0.0, DriftOrbit, DriftHeight), FRotator(0.0, -90.0, 0.0), DriftFov);
	UpdateCamera(0.f);
}

bool ASDTitleGameMode::LoadCave()
{
	if (!FPackageName::DoesPackageExist(kCaveMaps[0]) || FParse::Param(FCommandLine::Get(), TEXT("sdnocave")))
	{
		return false;
	}
	// -sdcave=X,Y,Facing[,Z] (testing): another spot of the cave
	FVector Spot = kCaveSpot;
	double Facing = kCaveFacing;
	FString Test;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdcave="), Test, false))
	{
		TArray<FString> Parts;
		Test.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() >= 3)
		{
			Spot = FVector(FCString::Atod(*Parts[0]), FCString::Atod(*Parts[1]), Parts.Num() > 3 ? FCString::Atod(*Parts[3]) : Spot.Z);
			Facing = FCString::Atod(*Parts[2]);
		}
	}
	// -sdview=Orbit,Height,Look,Fov (testing): another drifting camera
	FString View;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdview="), View, false))
	{
		TArray<FString> Parts;
		View.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() >= 4)
		{
			DriftOrbit = FCString::Atod(*Parts[0]);
			DriftHeight = FCString::Atod(*Parts[1]);
			DriftLook = FCString::Atod(*Parts[2]);
			DriftFov = FCString::Atof(*Parts[3]);
		}
	}
	// turned so the pack's Facing becomes our -Y, moved so the spot comes to the middle
	const FRotator Turn(0.0, -90.0 - Facing, 0.0);
	const FVector Shift = -Turn.RotateVector(Spot);
	for (const TCHAR* Map : kCaveMaps)
	{
		bool bOk = false;
		ULevelStreamingDynamic::LoadLevelInstance(GetWorld(), Map, Shift, Turn, bOk);
		if (!bOk)
		{
			return false;
		}
	}
	GetWorld()->FlushLevelStreaming(EFlushLevelStreamingType::Full);
	// its baked lighting was built where it stood; turned, the engine asks (in development builds only) for
	// a rebuild on screen: not wanted over the menu
	if (GEngine)
	{
		GEngine->bSuppressMapWarnings = true;
	}
	// the stage stands on the cave's floor just here: the first solid surface down from a little above
	// where the spot should be (not the roof; not the pack's see-through fog sheets)
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByChannel(Hits, FVector(0.0, 0.0, 400.0), FVector(0.0, 0.0, -2000.0), ECC_Visibility);
	for (const FHitResult& Hit : Hits)
	{
		const UPrimitiveComponent* Part = Hit.GetComponent();
		const UMaterialInterface* Look = Part ? Part->GetMaterial(0) : nullptr;
		if (Look && Look->GetBlendMode() != BLEND_Opaque && Look->GetBlendMode() != BLEND_Masked)
		{
			continue;
		}
		Centre.Z = Hit.ImpactPoint.Z;
		break;
	}
	UE_LOG(LogTemp, Log, TEXT("[SD] cave stage floor at z %.0f (%d hits)"), Centre.Z, Hits.Num());
	return true;
}

void ASDTitleGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	// the character page: one move after another, a breath in the stance between them
	if (StoryShown >= 0 && StoryFighter)
	{
		StoryMoveLeft -= DeltaSeconds;
		if (StoryMoveLeft <= 0.f)
		{
			StoryMoveLeft = FMath::Max(StoryFighter->PlayRandomMove(), 0.5f) + kStoryPause;
		}
	}
	// How to Play: the demonstration again and again
	if (!Demo.IsEmpty() && StoryFighter && DemoPartner)
	{
		DemoLeft -= DeltaSeconds;
		if (DemoLeft <= 0.f)
		{
			RunDemoStep();
		}
	}
	UpdateCamera(DeltaSeconds);
}

void ASDTitleGameMode::PageView(FVector& Pos, FRotator& Rot, float& Fov, double& Focus) const
{
	// from the front, the fighter(s) a quarter of the way across the screen: the camera stands right of them
	const double Distance = bPair ? kPairDistance : kStoryDistance;
	Fov = bPair ? kPairFov : kStoryFov;
	const double Aside = 0.5 * FMath::Tan(FMath::DegreesToRadians(Fov / 2)) * Distance;
	Pos = FVector(PageAim.X + Aside, Centre.Y + Distance, Centre.Z + 150.0);   // a little high: over the grass
	Rot = (FVector(Pos.X, Centre.Y, Centre.Z + 100.0) - Pos).Rotation();
	Focus = Distance;
}

void ASDTitleGameMode::UpdateCamera(float DeltaSeconds)
{
	if (!Camera)
	{
		return;
	}
	// it never stops: a slow swing round the middle, moving in and out a little
	const double Angle = FMath::DegreesToRadians(25.0 * FMath::Sin(Time * 0.11) - 8.0);
	const double Range = DriftOrbit + 45.0 * FMath::Sin(Time * 0.23);
	FVector Pos = Centre + FVector(FMath::Sin(Angle) * Range, FMath::Cos(Angle) * Range, DriftHeight + 12.0 * FMath::Sin(Time * 0.17));
	const FVector Look = Centre + FVector(0.0, 0.0, DriftLook);
	FRotator Rot = (Look - Pos).Rotation();
	float Fov = DriftFov;
	double Focus = kNearFocus;

	// a page with fighters on it: the camera goes to them (and follows the moves that carry them about);
	// any page: the stage blurs
	const bool bFighters = StoryShown >= 0 || !Demo.IsEmpty();
	Blur = FMath::FInterpTo(Blur, bPageOpen ? 1.f : 0.f, DeltaSeconds, 5.f);
	Framed = FMath::FInterpTo(Framed, bFighters ? 1.f : 0.f, DeltaSeconds, 4.f);
	if (bFighters && StoryFighter && DemoPartner)
	{
		const FVector Aim = bPair ? (HeadOf(StoryFighter) + HeadOf(DemoPartner)) / 2 : HeadOf(StoryFighter);
		PageAim = FMath::VInterpTo(PageAim, Aim, DeltaSeconds, 2.f);
	}
	if (Framed > 0.001f)
	{
		FVector PagePos;
		FRotator PageRot;
		float PageFov;
		double PageFocus;
		PageView(PagePos, PageRot, PageFov, PageFocus);
		const float U = FMath::SmoothStep(0.f, 1.f, Framed);
		Pos = FMath::Lerp(Pos, PagePos, U);
		Rot = FQuat::Slerp(Rot.Quaternion(), PageRot.Quaternion(), U).Rotator();
		Fov = FMath::Lerp(Fov, PageFov, U);
		Focus = FMath::Lerp(kNearFocus, PageFocus, U);
	}
	Camera->SetActorLocationAndRotation(Pos, Rot);
	UCameraComponent* Lens = Camera->GetCameraComponent();
	Lens->SetFieldOfView(Fov);

	// the blur: the lens opens as the page comes in (in steps of 1/f-number, so it grows evenly)
	FPostProcessSettings& S = Lens->PostProcessSettings;
	const bool bBlur = Blur > 0.005f;
	S.bOverride_DepthOfFieldFocalDistance = bBlur;
	S.bOverride_DepthOfFieldFstop = bBlur;
	S.bOverride_DepthOfFieldMinFstop = bBlur;
	S.bOverride_DepthOfFieldSensorWidth = bBlur;
	S.DepthOfFieldFocalDistance = float(Focus);
	S.DepthOfFieldFstop = 1.f / FMath::Lerp(1.f / 64.f, 1.f / kBlurFstop, Blur);
	S.DepthOfFieldMinFstop = kBlurFstop;
	S.DepthOfFieldSensorWidth = kSensorWidth;
	Lens->PostProcessBlendWeight = 1.f;
}

void ASDTitleGameMode::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
}

void ASDTitleGameMode::StartSelect(bool bVersusCpu, bool bPractice)
{
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (!GI)
	{
		return;
	}
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.bVersusCpu = bVersusCpu;
	Setup.bPractice = bPractice;
	GI->SetMatchSetup(Setup);
	GI->OpenScreen(ESDScreen::Select);
}
