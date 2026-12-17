#include "SDTitleGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Engine.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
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
	// the menu's shot in the cave: the camera flies straight up the valley towards the temple in kFlyTime and
	// stops there, from SD_Title_Start to SD_Title_Start2 (cine cameras placed in the editor; the pack's own
	// coordinates), looking a little up, with their lens (16.8 mm: 70 degrees across)
	const FVector kFlyFrom(-2451.0, 1057.0, 425.0);
	const FVector kFlyTo(138.0, 127.0, 502.0);
	const FRotator kFlyLook(10.81, -20.79, 0.0);
	constexpr float kFlyFov = 70.4f;
	constexpr float kFlyTime = 8.f;
	// (no cave: the camera drifts round the middle of the stand-in stage, ASDTitleGameMode::Centre, never stopping)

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
	// the blur: depth of field, a fast lens on a full-frame sensor; on the Controls page (no one to look at)
	// it focuses just in front of the camera, so the whole stage is soft
	constexpr float kBlurFstop = 1.0f;
	constexpr float kSensorWidth = 36.f;        // mm: full frame (ASDMenuGameMode::Lens)
	constexpr double kNearFocus = 100.0;        // cm

	// the press screen: Gideon (the host) alone in the dark in the middle of the stage, his back to the camera,
	// his head turned enough to show the side of his face. The cave's lights do not reach him; only two lights in
	// front of him (behind him, to the camera) draw his edges: red on one side, cold on the other
	const TCHAR* kHostId = TEXT("gideon");
	constexpr float kHostTurn = -125.f;         // SetFacing's turn to the camera: negative, away from it (-80: his face
	                                            // in profile, to the left; -170: straight away)
	constexpr float kHeadTurn = -40.f;          // his head turned back over his shoulder (a yaw), the side of his face
	                                            // to the camera
	constexpr double kPressDistance = 520.0;
	constexpr double kPressCreep = 40.0;        // how much closer the camera has come after kPressCreepTime
	constexpr float kPressCreepTime = 40.f;
	constexpr double kPressHeight = 120.0;
	constexpr double kPressLook = 125.0;
	constexpr float kPressFov = 40.f;
	constexpr float kHostRim = 750.f;           // cd: the red edge light
	constexpr float kHostCold = 300.f;          // cd: the cold one
	constexpr float kPressDim = 0.38f;           // the whole picture darker while he stands there (times its colour)
	// leaving it: the camera rushes straight in at him, faster and faster, as the screen goes black; then the cut
	// to the menu's own shot, and the black clears
	constexpr float kRush = 0.75f;
	constexpr double kRushTo = 110.0;           // cm from his head where the rush ends (his shoulders filling the picture)
	constexpr float kRushFov = 30.f;
	constexpr float kDarkFrom = 0.3f;           // the screen going black, from .. to (seconds after the press)
	constexpr float kDarkTo = 0.75f;
	constexpr float kCut = 0.9f;
	constexpr float kClear = 0.6f;              // seconds after the cut for the black to clear
	constexpr float kMenuDelay = 1.1f;          // the menu comes in after the cut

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

	// a two-fighter move (a throw, the fatal blow, the first execution): both clips start at `From`, `Distance` apart
	struct FPaired
	{
		FString Attacker, Victim;
		float From = 0.f;
		double Distance = 130.0;
	};
	bool PairedOf(const FString& Id, const FString& Key, FPaired& Out)
	{
		const TSharedPtr<FJsonObject> C = KombatOf(Id);
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		const TSharedPtr<FJsonObject>* P = nullptr;
		const TSharedPtr<FJsonObject>* A = nullptr;
		const TSharedPtr<FJsonObject>* V = nullptr;
		const bool bFound = C && (C->TryGetArrayField(Key, List) ? List->Num() > 0 && (*List)[0]->TryGetObject(P) : C->TryGetObjectField(Key, P));
		if (!bFound || !(*P)->TryGetObjectField(TEXT("attacker"), A) || !(*P)->TryGetObjectField(TEXT("victim"), V)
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
		if (PairedOf(C.Id, TEXT("throw_forward"), P) && PairedOf(C.Id, TEXT("fatal_blow"), P) && PairedOf(C.Id, TEXT("executions"), P))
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
	const bool bStory = FParse::Value(FCommandLine::Get(), TEXT("sdstory="), Story);
	if (bStory)
	{
		TitleScreen->ShowStory(Story);
	}
	// -sdpage=controls / -sdpage=rulesN (testing): opens the Controls page or How to Play's page N
	FString Page;
	const bool bPage = FParse::Value(FCommandLine::Get(), TEXT("sdpage="), Page);
	if (bPage)
	{
		TitleScreen->OpenPageForTest(Page);
	}
	PageCut.Reset(StoryShown >= 0 || !Demo.IsEmpty());
	// PRESS ANY BUTTON first, the first time only (not on coming back from a fight; -sdnopress for testing)
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (GI && !GI->bPastPressScreen && !bStory && !bPage && !FParse::Param(FCommandLine::Get(), TEXT("sdnopress")))
	{
		TitleScreen->ShowPressScreen();
		bOnPress = true;
		BuildHost();
		FParse::Value(FCommandLine::Get(), TEXT("sdleaveat="), LeaveAt);
		UpdateCamera(0.f);
	}
}

void ASDTitleGameMode::BuildHost()
{
	// -sdhost=N (testing): card N's character instead
	int32 Pick = Playable.IndexOfByPredicate([](const FSDCharacterInfo& C) { return C.Id == kHostId; });
	FParse::Value(FCommandLine::Get(), TEXT("sdhost="), Pick);
	if (!Playable.IsValidIndex(Pick))
	{
		return;
	}
	Host = GetWorld()->SpawnActor<ASDShowcaseFighter>(Centre, FRotator::ZeroRotator);
	if (!Host)
	{
		return;
	}
	// -sdhostturn=Degrees, -sdheadturn=Degrees (testing): other turns
	float Turn = kHostTurn;
	float HeadTurn = kHeadTurn;
	FParse::Value(FCommandLine::Get(), TEXT("sdhostturn="), Turn);
	FParse::Value(FCommandLine::Get(), TEXT("sdheadturn="), HeadTurn);
	Host->SetCharacter(Playable[Pick], kStoryTint, true, Turn);
	Host->StandLookingAside(HeadTurn);
	// lit only by his own lights (lighting channel 1), not by the cave's: his back, to the camera, stays dark
	TArray<UPrimitiveComponent*> Parts;
	Host->GetComponents(Parts);
	for (UPrimitiveComponent* P : Parts)
	{
		P->SetLightingChannels(false, true, false);
	}
	// his edge lights, in front of him: red on the right, cold on the left (they light the mist and the ground
	// too: a glow beyond him)
	struct FEdge
	{
		FVector At;
		float Candelas;
		FLinearColor Color;
	};
	const FEdge Edges[] = {{FVector(70.0, -120.0, 200.0), kHostRim, FLinearColor(1.f, 0.14f, 0.07f)},
		{FVector(-80.0, -130.0, 190.0), kHostCold, FLinearColor(0.6f, 0.72f, 1.f)}};
	for (const FEdge& E : Edges)
	{
		if (APointLight* L = SpawnPointLight(Centre + E.At, E.Candelas, E.Color, 420.f))
		{
			UPointLightComponent* C = L->PointLightComponent;
			C->SetSourceRadius(25.f);
			C->SetSoftSourceRadius(25.f);
			C->SetSpecularScale(0.6f);
			C->SetVolumetricScatteringIntensity(0.1f);   // a faint glow in the mist, not a pink haze
			C->SetLightingChannels(true, true, false);
			HostLights.Add(L);
		}
	}
}

void ASDTitleGameMode::LeavePress()
{
	bOnPress = false;
	PushTime = 0.f;
	if (TitleScreen)
	{
		TitleScreen->LeavePressScreen(kMenuDelay);
	}
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		GI->bPastPressScreen = true;
	}
}

void ASDTitleGameMode::PressView(FVector& Pos, FRotator& Rot, float& Fov) const
{
	const double Creep = FMath::Clamp(PressClock / kPressCreepTime, 0.f, 1.f);
	const double Distance = kPressDistance - kPressCreep * (1.0 - FMath::Square(1.0 - Creep));
	Pos = Centre + FVector(0.0, Distance, kPressHeight);
	Rot = (Centre + FVector(0.0, 0.0, kPressLook) - Pos).Rotation();
	Fov = kPressFov;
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
	// their own lights in the dark cave, coming up as the camera goes to them (UpdateCamera)
	for (ULightComponent* L : SpawnFighterLights(Centre))
	{
		PageLights.Add(L);
		PageLightStrength.Add(L->Intensity);
		L->SetIntensity(0.f);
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
		// a paired move: a throw (forward, then back), the fatal blow, the first execution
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
	if (!LoadCave())
	{
		// a stand-in stage: a dark floor fading into haze
		SpawnShape(TEXT("Plane"), Centre, FVector(80.0, 80.0, 1.0), FLinearColor(0.02f, 0.02f, 0.022f));
		SpawnFog(FLinearColor(0.05f, 0.03f, 0.03f), 0.01f);
		SpawnLight(FRotator(-30.0, -60.0, 0.0), 2.f, FLinearColor(0.75f, 0.8f, 0.95f), true, 2);
		SpawnLight(FRotator(-20.0, 90.0, 0.0), 4.f, FLinearColor(1.f, 0.2f, 0.12f), false, 1);
		SpawnLook(0.f, 0.55f);
	}
	else
	{
		MenuFlight = FSDCameraFlight(Cave.ToWorld(kFlyFrom), Cave.ToWorld(kFlyLook), Cave.ToWorld(kFlyTo), Cave.ToWorld(kFlyLook), kFlyTime, kFlyFov);
		bFlight = true;
	}
	Camera = SpawnCamera(Centre + FVector(0.0, DriftOrbit, DriftHeight), FRotator(0.0, -90.0, 0.0), DriftFov);
	UpdateCamera(0.f);
}

bool ASDTitleGameMode::LoadCave()
{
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
	return Super::LoadCave(Centre);
}

void ASDTitleGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	// the press screen: any key or button at all goes on to the menu
	if (bOnPress && IsWarmedUp())
	{
		PressClock += DeltaSeconds;
		if (TitleScreen && TitleScreen->IsPressReady() && (AnyKeyJustPressed() || (LeaveAt >= 0.f && PressClock >= LeaveAt)))
		{
			UE_LOG(LogTemp, Log, TEXT("[SD] press screen left after %.1f s"), PressClock);
			LeavePress();
		}
	}
	else if (PushTime >= 0.f)
	{
		// left: the rush in and the black, then the cut (Gideon and his lights go: the menu is another shot)
		PushTime += DeltaSeconds;
		if (PushTime >= kCut && Host)
		{
			Host->Destroy();
			Host = nullptr;
			for (AActor* L : HostLights)
			{
				if (L)
				{
					L->Destroy();
				}
			}
			HostLights.Reset();
		}
		if (TitleScreen && PushTime < kCut + kClear + 0.5f)
		{
			TitleScreen->SetBlackout(PushTime < kCut ? FMath::SmoothStep(kDarkFrom, kDarkTo, PushTime)
				: 1.f - FMath::SmoothStep(kCut, kCut + kClear, PushTime));
		}
	}
	// the character page: one move after another, a breath in the stance between them
	if (StoryShown >= 0 && StoryFighter)
	{
		StoryMoveLeft -= DeltaSeconds;
		if (StoryMoveLeft <= 0.f)
		{
			StoryMoveLeft = FMath::Max(StoryFighter->PlayRandomMove(), 0.5f) + kStoryPause;
		}
	}
	// the menu's flight goes once its shot is up (after the press screen's cut; not while the screen is still black)
	if (bFlight && IsWarmedUp() && !bOnPress && (PushTime < 0.f || PushTime >= kCut))
	{
		MenuFlight.Advance(DeltaSeconds);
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

void ASDTitleGameMode::MenuView(FVector& Pos, FRotator& Rot, float& Fov) const
{
	if (bFlight)
	{
		MenuFlight.View(Pos, Rot, Fov);
		return;
	}
	// the stand-in stage: a slow swing round the middle, moving in and out a little, never stopping
	const double Angle = FMath::DegreesToRadians(25.0 * FMath::Sin(Time * 0.11) - 8.0);
	const double Range = DriftOrbit + 45.0 * FMath::Sin(Time * 0.23);
	Pos = Centre + FVector(FMath::Sin(Angle) * Range, FMath::Cos(Angle) * Range, DriftHeight + 12.0 * FMath::Sin(Time * 0.17));
	Rot = (Centre + FVector(0.0, 0.0, DriftLook) - Pos).Rotation();
	Fov = DriftFov;
}

void ASDTitleGameMode::UpdateCamera(float DeltaSeconds)
{
	if (!Camera)
	{
		return;
	}
	FVector Pos;
	FRotator Rot;
	float Fov;
	MenuView(Pos, Rot, Fov);
	double Focus = kNearFocus;

	// the press screen; once it is left, the rush in at the host until the cut to the shot above
	if (bOnPress || (PushTime >= 0.f && PushTime < kCut))
	{
		FVector PressPos;
		FRotator PressRot;
		float PressFov;
		PressView(PressPos, PressRot, PressFov);
		Pos = PressPos;
		Rot = PressRot;
		Fov = PressFov;
		if (!bOnPress && Host)
		{
			const float U = FMath::Pow(FMath::Clamp(PushTime / kRush, 0.f, 1.f), 3.f);   // faster and faster
			const FVector Head = HeadOf(Host);
			const FVector End = Head + (PressPos - Head).GetSafeNormal() * kRushTo;
			Pos = FMath::Lerp(PressPos, End, double(U));
			Rot = FQuat::Slerp(PressRot.Quaternion(), (Head - End).Rotation().Quaternion(), U).Rotator();
			Fov = FMath::Lerp(PressFov, kRushFov, U);
		}
	}

	// a page with fighters on it: the camera goes to them (and follows the moves that carry them about);
	// any page: the stage blurs
	const bool bFighters = StoryShown >= 0 || !Demo.IsEmpty();
	Blur = FMath::FInterpTo(Blur, bPageOpen ? 1.f : 0.f, DeltaSeconds, 5.f);
	if (bFlight)
	{
		// the fighters stand far from the flight's end: a cut through black to them, and back
		PageCut.Want(bFighters);
		PageCut.Advance(DeltaSeconds);
		Framed = PageCut.Shown() ? 1.f : 0.f;
		if (TitleScreen && (PageCut.IsCutting() || bCutDark))
		{
			TitleScreen->SetBlackout(PageCut.Black());
		}
		bCutDark = PageCut.IsCutting();
	}
	else
	{
		Framed = FMath::FInterpTo(Framed, bFighters ? 1.f : 0.f, DeltaSeconds, 4.f);
	}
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
	for (int32 i = 0; i < PageLights.Num(); ++i)
	{
		if (PageLights[i])
		{
			PageLights[i]->SetIntensity(PageLightStrength[i] * Framed);
		}
	}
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
	float Sensor = kSensorWidth;
	float Open = kBlurFstop;
	ASDMenuGameMode::Lens(Sensor, Open);
	S.DepthOfFieldFstop = 1.f / FMath::Lerp(1.f / 64.f, 1.f / Open, Blur);
	S.DepthOfFieldMinFstop = Open;
	S.DepthOfFieldSensorWidth = Sensor;
	// the press screen (until the cut) darker all over; -sdpressdim=X (testing): another darkness
	static float Dim = [] { float D = kPressDim; FParse::Value(FCommandLine::Get(), TEXT("sdpressdim="), D); return D; }();
	S.bOverride_SceneColorTint = bOnPress || (PushTime >= 0.f && PushTime < kCut);
	S.SceneColorTint = FLinearColor(Dim, Dim, Dim);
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
