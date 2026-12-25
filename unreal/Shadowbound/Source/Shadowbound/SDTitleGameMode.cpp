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
#include "SDControls.h"
#include "SDCutscene.h"
#include "SDGameInstance.h"
#include "SDPlaceStage.h"
#include "SDShowcaseFighter.h"
#include "SDSounds.h"
#include "SDTitleWidget.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	// the menu's shot in the DOJO (the stage with the great golden statue, as a fight has it; a stand-in stage when
	// its pack is not there: the drift of ASDTitleGameMode::DriftOrbit and on): the camera swings
	// slowly to and fro round a point in front of the statue, always looking at it. Distances in cm, from the
	// middle of the stage (-Y is towards the statue), angles in degrees
	constexpr double kOrbitPivotBack = 520.0;   // the point it looks at: this far towards the statue ...
	constexpr double kOrbitPivotUp = 230.0;     // ... and this high
	constexpr double kOrbitRadius = 980.0;      // its distance from that point
	constexpr double kOrbitHeight = 150.0;      // its height
	constexpr float kOrbitSwing = 34.f;         // how far it swings to either side of straight on
	constexpr float kOrbitRate = 0.085f;        // radians a second of the swing (a round trip in about 74 s)
	constexpr float kOrbitFov = 52.f;

	// the blur: depth of field, a fast lens on a full-frame sensor; on the Controls page (no one to look at)
	// it focuses just in front of the camera, so the whole stage is soft
	constexpr float kBlurFstop = 1.0f;
	constexpr float kSensorWidth = 36.f;        // mm: full frame (ASDMenuGameMode::Lens)
	constexpr double kNearFocus = 100.0;        // cm

	// the press screen: Oni (the host) alone in the dark in the middle of the stage, his back to the camera,
	// his head turned enough to show the side of his face. The stage's lights do not reach him; only two lights in
	// front of him (behind him, to the camera) draw his edges: red on one side, cold on the other
	const FLinearColor kHostTint(0.22f, 0.21f, 0.22f);
	const TCHAR* kHostId = TEXT("oni");
	constexpr float kHostTurn = -146.f;         // SetFacing's turn (mirrored): his back nearly square to the camera
	                                            // (-120 turns him to the right, -180 side-on to the left)
	constexpr float kHeadTurn = 72.f;           // his head turned over his shoulder (a yaw), to the side of the sword
	constexpr double kPressDistance = 520.0;
	constexpr double kPressCreep = 40.0;        // how much closer the camera has come after kPressCreepTime
	constexpr float kPressCreepTime = 40.f;
	constexpr double kPressHeight = 120.0;
	constexpr double kPressLook = 125.0;
	constexpr float kPressFov = 40.f;
	constexpr float kHostRim = 337.5f;          // cd: the red edge light
	constexpr float kHostCold = 135.f;          // cd: the cold one
	constexpr float kMenuDim = 0.55f;            // the DOJO behind the menus: darker (times its colour)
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

}

USDScreenWidget* ASDTitleGameMode::CreateScreen()
{
	TitleScreen = CreateWidget<USDTitleWidget>(GetWorld(), USDTitleWidget::StaticClass());
	return TitleScreen;
}

void ASDTitleGameMode::BeginPlay()
{
	FSDControls::Get().SetTwoPlayers(false);   // (whoever presses here moves the one cursor)
	BuildScene();
	Super::BeginPlay();   // (creates the screen)
	if (!TitleScreen)
	{
		return;
	}
	// who may stand on the press screen
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		for (const FSDCharacterInfo& C : GI->GetRoster())
		{
			if (C.IsPlayable())
			{
				Playable.Add(C);
			}
		}
	}
	// -sdpage=controls / -sdpage=controlskeys (testing): opens the Controls page
	FString Page;
	bool bPage = FParse::Value(FCommandLine::Get(), TEXT("sdpage="), Page);
	// (back from a story fight: the Story page)
	if (USDGameInstance* Back = USDGameInstance::Get(this); Back && !Back->TitlePage.IsEmpty())
	{
		Page = Back->TitlePage;
		Back->TitlePage.Empty();
		bPage = true;
	}
	if (bPage)
	{
		TitleScreen->OpenPageForTest(Page);
	}
	// -sdfilm=opening (testing): that film at once (-sdfilmonly: then the game closes)
	if (FString Test; FParse::Value(FCommandLine::Get(), TEXT("sdfilm="), Test))
	{
		PlayFilm(Test);
	}
	// PRESS ANY BUTTON first, the first time only (not on coming back from a fight; -sdnopress for testing)
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (GI && !GI->bPastPressScreen && !bPage && !FParse::Param(FCommandLine::Get(), TEXT("sdnopress")))
	{
		TitleScreen->ShowPressScreen();
		FSDControls::Get().PreferPads();
		bOnPress = true;
		BuildHost();
		FParse::Value(FCommandLine::Get(), TEXT("sdleaveat="), LeaveAt);
		UpdateCamera(0.f);
	}
}

void ASDTitleGameMode::BuildHost()
{
	// -sdhost=N (testing): the playable character N instead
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
	// (mirrored: the sword in his left hand, body and face turned to that side)
	Host->SetCharacter(Playable[Pick], kHostTint, false, Turn);
	Host->StandLookingAside(HeadTurn);
	// lit only by his own lights (lighting channel 1), not by the stage's: his back, to the camera, stays dark
	Host->SetLitBy(false, true);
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
			C->SetLightingChannels(false, true, false);   // (the DOJO's polished floor would glare)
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

void ASDTitleGameMode::BuildScene()
{
	if (!LoadBackdrop(Centre))
	{
		// a stand-in stage: a dark floor fading into haze
		SpawnShape(TEXT("Plane"), Centre, FVector(80.0, 80.0, 1.0), FLinearColor(0.02f, 0.02f, 0.022f));
		SpawnFog(FLinearColor(0.05f, 0.03f, 0.03f), 0.01f);
		SpawnLight(FRotator(-30.0, -60.0, 0.0), 2.f, FLinearColor(0.75f, 0.8f, 0.95f), true, 2);
		SpawnLight(FRotator(-20.0, 90.0, 0.0), 4.f, FLinearColor(1.f, 0.2f, 0.12f), false, 1);
		SpawnLook(0.f, 0.55f);
	}
	ReadDrift();
	Camera = SpawnCamera(Centre + FVector(0.0, DriftOrbit, DriftHeight), FRotator(0.0, -90.0, 0.0), DriftFov);
	UpdateCamera(0.f);
}

void ASDTitleGameMode::ReadDrift()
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
		// left: the rush in and the black, then the cut (he and his lights go: the menu is another shot)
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
	if (Film && Film->IsDone())
	{
		Film->Close();
		Camera->GetCameraComponent()->PostProcessSettings = FPostProcessSettings();   // (the film's look goes with it)
		Film = nullptr;
		TitleScreen->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (USDSounds* Sounds = USDSounds::Get(this))
		{
			Sounds->Music(TEXT("menu"));
		}
#if !UE_BUILD_SHIPPING
		if (FParse::Param(FCommandLine::Get(), TEXT("sdfilmonly")))
		{
			FPlatformMisc::RequestExit(false, TEXT("SD film done"));
		}
#endif
	}
	if (!Film)
	{
		UpdateCamera(DeltaSeconds);
	}
}

void ASDTitleGameMode::PlayFilm(const FString& Name)
{
	const FSDPlace* Place = Backdrop.IsLoaded() ? FSDPlace::Find(FSDPlace::Main) : nullptr;
	Film = Film || !TitleScreen ? Film.Get() : ASDCutscene::Play(GetWorld(), Name, Centre, Camera, Place ? Place->Aperture : 2.8f, Place ? Place->Lamps : 1.f);
	if (Film)
	{
		TitleScreen->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void ASDTitleGameMode::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (Film)
	{
		Film->OnMenuInput(Input);
		return;
	}
	Super::OnMenuInput(Player, Input);
}

void ASDTitleGameMode::MenuView(FVector& Pos, FRotator& Rot, float& Fov) const
{
	if (Backdrop.IsLoaded())
	{
		const double Swing = FMath::DegreesToRadians(double(kOrbitSwing) * FMath::Sin(double(Time) * kOrbitRate));
		const FVector Pivot = Centre + FVector(0.0, -kOrbitPivotBack, kOrbitPivotUp);
		Pos = FVector(Pivot.X + FMath::Sin(Swing) * kOrbitRadius, Pivot.Y + FMath::Cos(Swing) * kOrbitRadius,
			Centre.Z + kOrbitHeight + 14.0 * FMath::Sin(double(Time) * 0.21));
		Rot = (Pivot - Pos).Rotation();
		Fov = kOrbitFov;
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
			const FVector Head = Host->HeadLocation();
			const FVector End = Head + (PressPos - Head).GetSafeNormal() * kRushTo;
			Pos = FMath::Lerp(PressPos, End, double(U));
			Rot = FQuat::Slerp(PressRot.Quaternion(), (Head - End).Rotation().Quaternion(), U).Rotator();
			Fov = FMath::Lerp(PressFov, kRushFov, U);
		}
	}

	// a page over the menu: the stage blurs
	Blur = FMath::FInterpTo(Blur, bPageOpen ? 1.f : 0.f, DeltaSeconds, 5.f);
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
	S.DepthOfFieldFocalDistance = float(kNearFocus);
	float Sensor = kSensorWidth;
	float Open = kBlurFstop;
	ASDMenuGameMode::Lens(Sensor, Open);
	S.DepthOfFieldFstop = 1.f / FMath::Lerp(1.f / 64.f, 1.f / Open, Blur);
	S.DepthOfFieldMinFstop = Open;
	S.DepthOfFieldSensorWidth = Sensor;
	// the press screen (until the cut) darker all over; -sdpressdim=X (testing): another darkness
	static float Dim = [] { float D = kPressDim; FParse::Value(FCommandLine::Get(), TEXT("sdpressdim="), D); return D; }();
	const bool bPressing = bOnPress || (PushTime >= 0.f && PushTime < kCut);
	S.bOverride_SceneColorTint = bPressing || Backdrop.IsLoaded();
	const float Shade = (bPressing ? Dim : kMenuDim) * (bBlur ? LensShade(S.DepthOfFieldFstop) : 1.f);
	S.SceneColorTint = FLinearColor(Shade, Shade, Shade);
	Lens->PostProcessBlendWeight = 1.f;
}

void ASDTitleGameMode::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
}

void ASDTitleGameMode::StartSelect(bool bVersusCpu, bool bLessons)
{
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (!GI)
	{
		return;
	}
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.bVersusCpu = bVersusCpu;
	Setup.bPractice = bLessons;
	Setup.bTutorial = false;
	GI->SetMatchSetup(Setup);
	GI->OpenScreen(ESDScreen::Select);
}

void ASDTitleGameMode::StartTutorial()
{
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		FSDMatchSetup Setup = GI->GetMatchSetup();
		Setup.Characters[0] = TEXT("oni");
		Setup.Characters[1] = TEXT("murdock");
		Setup.bVersusCpu = Setup.bPractice = Setup.bTutorial = true;
		Setup.bSolo = Setup.bGauntlet = Setup.bOnline = false;
		GI->SetMatchSetup(Setup);
		GI->OpenScreen(ESDScreen::Fight);
	}
}
