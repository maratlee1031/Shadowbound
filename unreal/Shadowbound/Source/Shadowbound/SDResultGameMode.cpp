#include "SDResultGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDResultWidget.h"
#include "SDShowcaseFighter.h"

namespace
{
	const FLinearColor kTint(0.22f, 0.21f, 0.22f);
	constexpr float kTurn = 30.f;            // the winner faces right (the words), turned this much to the camera
	// the camera: from the front (+Y), the winner a quarter of the way across the picture, closing in slowly
	constexpr double kFarDistance = 390.0;
	constexpr double kNearDistance = 300.0;
	constexpr float kCloseIn = 9.f;          // seconds to come from far to near (easing out)
	constexpr float kFov = 55.f;
	constexpr double kCameraHeight = 140.0;
	constexpr double kLookHeight = 112.0;
	// the stage behind the winner, out of focus
	constexpr float kFstop = 1.0f;
	constexpr float kSensorWidth = 36.f;     // mm: full frame (ASDMenuGameMode::Lens)
	constexpr float kFirstTaunt = 0.5f;
	constexpr float kTauntEvery = 9.f;
}

USDScreenWidget* ASDResultGameMode::CreateScreen()
{
	ResultScreen = CreateWidget<USDResultWidget>(GetWorld(), USDResultWidget::StaticClass());
	if (ResultScreen)
	{
		ResultScreen->Init(Result, Result.Winner == 1 ? Loser.DisplayName() : Winner.DisplayName(),
			Result.Winner == 1 ? Winner.DisplayName() : Loser.DisplayName(), Setup.bVersusCpu);
	}
	return ResultScreen;
}

void ASDResultGameMode::BeginPlay()
{
	ReadMatch();
	BuildScene();
	Super::BeginPlay();   // (creates the screen)
	EnsureSecondPlayer();   // either player chooses what next
}

void ASDResultGameMode::ReadMatch()
{
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (GI && GI->HasMatchSetup())
	{
		Setup = GI->GetMatchSetup();
		Result = GI->GetMatchResult();
	}
	else
	{
		// opened by itself (testing): a made-up match; -sdchars=a,b and -sdwinner=0|1 choose it
		Result.Winner = 0;
		Result.Finish = ESDFinishKind::Fatality;
		Result.MaxCombo[0] = 6;
		Result.MaxCombo[1] = 4;
		Result.Seconds = 134.f;
		FParse::Value(FCommandLine::Get(), TEXT("sdwinner="), Result.Winner);
		Result.Winner = FMath::Clamp(Result.Winner, 0, 1);
		Result.RoundsWon[Result.Winner] = 2;
		Result.RoundsWon[1 - Result.Winner] = 1;
	}
	FString Chars;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdchars="), Chars, false))
	{
		Chars.Split(TEXT(","), &Setup.Characters[0], &Setup.Characters[1]);
	}
	const int32 W = Result.Winner == 1 ? 1 : 0;
	if (GI)
	{
		for (const FSDCharacterInfo& C : GI->GetRoster())
		{
			if (C.Id == Setup.Characters[W])
			{
				Winner = C.WithSkin(Setup.Skins[W]);
			}
			if (C.Id == Setup.Characters[1 - W])
			{
				Loser = C;
			}
		}
	}
	if (Winner.Id.IsEmpty())
	{
		Winner.Id = Setup.Characters[W];
	}
	if (Loser.Id.IsEmpty())
	{
		Loser.Id = Setup.Characters[1 - W];
	}
}

void ASDResultGameMode::BuildScene()
{
	if (!LoadCave(Centre))
	{
		// a stand-in stage: a dark floor fading into haze, the winner lit from the front and from behind in red
		SpawnShape(TEXT("Plane"), Centre, FVector(80.0, 80.0, 1.0), FLinearColor(0.02f, 0.02f, 0.022f));
		SpawnFog(FLinearColor(0.05f, 0.03f, 0.03f), 0.01f);
		SpawnLight(FRotator(-30.0, -60.0, 0.0), 2.f, FLinearColor(0.75f, 0.8f, 0.95f), true, 2);
		SpawnLight(FRotator(-20.0, 90.0, 0.0), 4.f, FLinearColor(1.f, 0.2f, 0.12f), false, 1);
		SpawnLook(0.f, 0.55f);
	}
	SpawnFighterLights(Centre);
	WinnerFighter = GetWorld()->SpawnActor<ASDShowcaseFighter>(Centre, FRotator::ZeroRotator);
	if (WinnerFighter && Winner.IsPlayable())
	{
		WinnerFighter->SetCharacter(Winner, kTint, true, kTurn);
		WinnerFighter->PlayIdle();
	}
	TauntLeft = kFirstTaunt;
	Camera = SpawnCamera(Centre + FVector(0.0, kFarDistance, kCameraHeight), FRotator(0.0, -90.0, 0.0), kFov);
	UpdateCamera(0.f);
}

void ASDResultGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	// the winner taunts, then stands in its stance a while, then taunts again
	TauntLeft -= DeltaSeconds;
	if (TauntLeft <= 0.f && WinnerFighter)
	{
		TauntLeft = FMath::Max(WinnerFighter->PlayTaunt(), 1.f) + kTauntEvery;
	}
	UpdateCamera(DeltaSeconds);
}

void ASDResultGameMode::UpdateCamera(float DeltaSeconds)
{
	if (!Camera)
	{
		return;
	}
	// from the front, closing in (quickly at first, then hardly moving); the winner a quarter of the way across:
	// the camera stands to its right by half the picture's half-width at that distance
	const float In = 1.f - FMath::Pow(1.f - FMath::Clamp(Time / kCloseIn, 0.f, 1.f), 3.f);
	const double Distance = FMath::Lerp(kFarDistance, kNearDistance, double(In));
	const double Aside = 0.5 * FMath::Tan(FMath::DegreesToRadians(kFov / 2)) * Distance;
	const FVector Pos(Centre.X + Aside, Centre.Y + Distance, Centre.Z + kCameraHeight);
	const FRotator Rot = (FVector(Pos.X, Centre.Y, Centre.Z + kLookHeight) - Pos).Rotation();
	Camera->SetActorLocationAndRotation(Pos, Rot);
	UCameraComponent* Lens = Camera->GetCameraComponent();
	Lens->SetFieldOfView(kFov);
	FPostProcessSettings& S = Lens->PostProcessSettings;
	S.bOverride_DepthOfFieldFocalDistance = true;
	S.bOverride_DepthOfFieldFstop = true;
	S.bOverride_DepthOfFieldMinFstop = true;
	S.bOverride_DepthOfFieldSensorWidth = true;
	S.DepthOfFieldFocalDistance = float(FVector::Dist(Pos, Centre + FVector(0.0, 0.0, kLookHeight)));
	float Sensor = kSensorWidth;
	float Fstop = kFstop;
	ASDMenuGameMode::Lens(Sensor, Fstop);
	S.DepthOfFieldFstop = Fstop;
	S.DepthOfFieldMinFstop = Fstop;
	S.DepthOfFieldSensorWidth = Sensor;
	Lens->PostProcessBlendWeight = 1.f;
}

void ASDResultGameMode::Go(ESDScreen Screen)
{
	if (bLeaving)
	{
		return;
	}
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		bLeaving = true;
		GI->OpenScreen(Screen);
	}
}

void ASDResultGameMode::Rematch()
{
	// the same two, the same looks (the select screen's setup is still in the game instance)
	Go(ESDScreen::Fight);
}

void ASDResultGameMode::CharacterSelect()
{
	Go(ESDScreen::Select);
}

void ASDResultGameMode::MainMenu()
{
	Go(ESDScreen::Title);
}
