#include "SDSelectGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDShowcaseFighter.h"
#include "SDSelectWidget.h"

namespace
{
	// each side's character stands on a stage of its own, far from the other, and has its own camera: its
	// picture fills its half of the screen, so the two never overlap (the column of tiles hides the seam)
	const FVector kStage[2] = {FVector(-400.0, 0.0, 0.0), FVector(400.0, 0.0, 0.0)};
	constexpr int32 kHalfWidth = 960;       // each half's picture, in pixels
	constexpr int32 kHalfHeight = 1080;
	// muted, not black: faces and clothes still show
	const FLinearColor kTint[2] = {FLinearColor(0.22f, 0.21f, 0.22f), FLinearColor(0.22f, 0.21f, 0.22f)};
	const FLinearColor kSideLight[2] = {FLinearColor(1.f, 0.12f, 0.08f), FLinearColor(0.25f, 0.45f, 1.f)};
	// a side still choosing: its face straight to the camera, close (head and shoulders). Once it has
	// chosen: turned towards the other side (the two face off), further back, from the waist up, so its
	// taunt has room. Framed by the height of the model's head.
	constexpr float kFrontTurn = 42.f;
	constexpr double kNearDistance = 120.0;
	constexpr double kNearBelowHead = 6.0;    // the middle of the picture, below the head bone
	constexpr float kNearFov = 30.f;
	constexpr float kFaceOffTurn = -25.f;
	constexpr double kFarDistance = 150.0;
	constexpr double kFarBelowHead = 30.0;
	constexpr float kFarFov = 40.f;
	constexpr double kOutwards = 6.0;       // each character sits a little towards the outer edge of its half
	constexpr float kMinTaunt = 1.4f;       // "VS" waits at least this long after a side chooses
	constexpr float kVersusTime = 2.2f;
}

USDScreenWidget* ASDSelectGameMode::CreateScreen()
{
	SelectScreen = CreateWidget<USDSelectWidget>(GetWorld(), USDSelectWidget::StaticClass());
	SelectScreen->Init(Roster, bVersusCpu);
	return SelectScreen;
}

void ASDSelectGameMode::BeginPlay()
{
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		// the playable characters first, the ones still to come after them
		for (const FSDCharacterInfo& C : GI->GetRoster()) if (C.IsPlayable()) Roster.Add(C);
		for (const FSDCharacterInfo& C : GI->GetRoster()) if (!C.IsPlayable()) Roster.Add(C);
		bVersusCpu = !GI->HasMatchSetup() || GI->GetMatchSetup().bVersusCpu;
	}
	if (!bVersusCpu)
	{
		EnsureSecondPlayer();
	}
	// start on the first playable character, the right side one further if there is one
	for (int32 i = 0; i < Roster.Num(); ++i)
	{
		if (Roster[i].IsPlayable())
		{
			Cursor[0] = Cursor[1] = i;
			break;
		}
	}
	FParse::Value(FCommandLine::Get(), TEXT("sdlock="), AutoLock);
	BuildScene();
	Super::BeginPlay();   // (creates the screen)
	BuildPortraits();
	SelectScreen->SetHalves(Views[0]->GetCaptureComponent2D()->TextureTarget, Views[1]->GetCaptureComponent2D()->TextureTarget);
	SelectScreen->ShowCursor(0, Cursor[0]);
	SelectScreen->ShowCursor(1, Cursor[1]);
}

void ASDSelectGameMode::BuildScene()
{
	// a stand-in stage until the real backdrop: a dark floor fading into haze
	SpawnShape(TEXT("Plane"), FVector(0.0, 0.0, 0.0), FVector(80.0, 80.0, 1.0), FLinearColor(0.02f, 0.02f, 0.022f));
	SpawnFog(FLinearColor(0.04f, 0.03f, 0.035f), 0.01f);

	// a faint cold fill from the front; each side lit from behind in its own colour
	SpawnLight(FRotator(-12.0, -95.0, 0.0), 1.5f, FLinearColor(0.75f, 0.8f, 0.95f), false, 2);
	for (int32 s = 0; s < 2; ++s)
	{
		const double X = s == 0 ? -1.0 : 1.0;
		SpawnPointLight(kStage[s] + FVector(X * 150.0, -100.0, 230.0), 500.f, kSideLight[s], 380.f);
		SpawnPointLight(kStage[s] + FVector(X * 40.0, 210.0, 230.0), 25.f, FLinearColor(0.9f, 0.9f, 1.f), 300.f);
	}
	SpawnLook(0.f, 0.55f);
	// (the screen is covered by the two halves; this camera only has to exist)
	Camera = SpawnCamera(FVector(0.0, 300.0, 150.0), FRotator(0.0, -90.0, 0.0), 50.f);
	for (int32 s = 0; s < 2; ++s)
	{
		Showcase[s] = GetWorld()->SpawnActor<ASDShowcaseFighter>(kStage[s], FRotator::ZeroRotator);
		Turn[s] = kFrontTurn;
		ShowHovered(s);
		// the side's camera, drawing into its half of the screen
		Views[s] = GetWorld()->SpawnActor<ASceneCapture2D>(kStage[s] + FVector(0.0, kNearDistance, 150.0), FRotator(0.0, -90.0, 0.0));
		USceneCaptureComponent2D* C = Views[s]->GetCaptureComponent2D();
		C->TextureTarget = UKismetRenderingLibrary::CreateRenderTarget2D(this, kHalfWidth, kHalfHeight, RTF_RGBA8);
		C->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		C->FOVAngle = kNearFov;
		C->bCaptureEveryFrame = true;
	}
	// (the stages are far apart, but in case a long taunt wanders: neither camera shows the other side)
	for (int32 s = 0; s < 2; ++s)
	{
		Views[s]->GetCaptureComponent2D()->HiddenActors.Add(Showcase[1 - s]);
	}
}

void ASDSelectGameMode::BuildPortraits()
{
	for (int32 i = 0; i < Roster.Num(); ++i)
	{
		if (Roster[i].IsPlayable())
		{
			SelectScreen->SetPortrait(i, AddPortrait(Roster[i], 256, 256, 30.f));
		}
	}
}

int32 ASDSelectGameMode::SideOf(int32 Player) const
{
	if (bVersusCpu)
	{
		// player 1 chooses their own fighter, then the computer's
		return Player == 0 ? (bLocked[0] ? 1 : 0) : -1;
	}
	return Player;
}

void ASDSelectGameMode::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (bVersus)
	{
		return;
	}
	const int32 Side = SideOf(Player);
	if (Side < 0)
	{
		return;
	}
	switch (Input)
	{
	// the tiles are one column: up / down move along it (left / right too)
	case ESDMenuInput::Up:
	case ESDMenuInput::Left: if (!bLocked[Side]) MoveCursor(Side, -1); break;
	case ESDMenuInput::Down:
	case ESDMenuInput::Right: if (!bLocked[Side]) MoveCursor(Side, +1); break;
	case ESDMenuInput::Confirm: if (!bLocked[Side]) Lock(Side); break;
	case ESDMenuInput::Back:
		if (bVersusCpu)
		{
			// back undoes the last choice; with none made it goes back to the title
			if (bLocked[1]) Unlock(1);
			else if (bLocked[0]) Unlock(0);
			else if (USDGameInstance* GI = USDGameInstance::Get(this)) GI->OpenScreen(ESDScreen::Title);
		}
		else if (bLocked[Side])
		{
			Unlock(Side);
		}
		else if (!bLocked[0] && !bLocked[1])
		{
			if (USDGameInstance* GI = USDGameInstance::Get(this)) GI->OpenScreen(ESDScreen::Title);
		}
		break;
	default: break;
	}
}

void ASDSelectGameMode::MoveCursor(int32 Side, int32 Step)
{
	if (Roster.Num() == 0)
	{
		return;
	}
	Cursor[Side] = (Cursor[Side] + Step + Roster.Num()) % Roster.Num();
	SelectScreen->ShowCursor(Side, Cursor[Side]);
	ShowHovered(Side);
}

void ASDSelectGameMode::ShowHovered(int32 Side)
{
	if (!Roster.IsValidIndex(Cursor[Side]) || !Showcase[Side])
	{
		return;
	}
	// against the computer its side stays empty until the player has chosen
	const bool bHidden = bVersusCpu && Side == 1 && !bLocked[0];
	FSDCharacterInfo Info = Roster[Cursor[Side]];
	if (bHidden)
	{
		Info.MeshPath.Empty();
	}
	if (Info.Id != Showcase[Side]->GetCharacterId() || bHidden || !Showcase[Side]->Mesh->IsVisible())
	{
		// the left one faces right, the right one left (its mirror image), turned towards the camera
		Showcase[Side]->SetCharacter(Info, kTint[Side], Side == 0, Turn[Side]);
	}
}

void ASDSelectGameMode::Lock(int32 Side)
{
	if (!Roster[Cursor[Side]].IsPlayable())
	{
		return;
	}
	bLocked[Side] = true;
	SelectScreen->ShowLocked(Side, true);
	const float Taunt = Showcase[Side]->PlayTaunt();
	FocusSide = Side;
	FocusLeft = FMath::Max(kMinTaunt, Taunt + 0.2f);
	if (bVersusCpu && Side == 0)
	{
		ShowHovered(1);   // the computer's side appears
		SelectScreen->ShowCursor(1, Cursor[1]);
	}
}

void ASDSelectGameMode::Unlock(int32 Side)
{
	bLocked[Side] = false;
	SelectScreen->ShowLocked(Side, false);
	Showcase[Side]->PlayIdle();
	if (FocusSide == Side)
	{
		FocusLeft = 0.f;
	}
	if (bVersusCpu && Side == 0)
	{
		ShowHovered(1);   // the computer's side goes again
	}
}

void ASDSelectGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (AutoLock > 0 && Time > 1.5f && !bLocked[0])
	{
		Lock(0);
	}
	if (AutoLock > 1 && Time > 4.f && bLocked[0] && !bLocked[1])
	{
		Lock(1);
	}
	if (FocusLeft > 0.f)
	{
		FocusLeft -= DeltaSeconds;
		if (FocusLeft <= 0.f)
		{
			FocusSide = -1;
		}
	}
	// both chosen and the last taunt over: "VS", then the fight
	if (!bVersus && bLocked[0] && bLocked[1] && FocusSide < 0)
	{
		bVersus = true;
		VersusLeft = kVersusTime;
		SelectScreen->ShowVersus();
	}
	if (bVersus)
	{
		VersusLeft -= DeltaSeconds;
		if (VersusLeft <= 0.f)
		{
			bVersus = false;   // (once)
			bLocked[0] = bLocked[1] = false;
			StartFight();
		}
	}
	UpdateViews(DeltaSeconds);
}

void ASDSelectGameMode::UpdateViews(float DeltaSeconds)
{
	for (int32 s = 0; s < 2; ++s)
	{
		ASDShowcaseFighter* F = Showcase[s];
		if (!F || !Views[s])
		{
			continue;
		}
		// chosen: turned to face the other side, from the waist up; still choosing: the face, close
		const bool bChosen = bLocked[s] || bVersus;
		Turn[s] = FMath::FInterpTo(Turn[s], bChosen ? kFaceOffTurn : kFrontTurn, DeltaSeconds, 4.f);
		F->SetFacing(s == 0, Turn[s]);

		// the head (followed slowly, so a taunt does not shake the picture)
		if (F->Mesh->IsVisible() && F->Mesh->GetSkeletalMeshAsset())
		{
			const FVector Now = HeadOf(F);
			Head[s] = Head[s].Z < 0.0 ? Now : FMath::VInterpTo(Head[s], Now, DeltaSeconds, 1.5f);
		}
		const FVector H = Head[s].Z < 0.0 ? kStage[s] + FVector(0.0, 0.0, 160.0) : Head[s];
		const double Middle = H.Z - (bChosen ? kFarBelowHead : kNearBelowHead);
		const double X = H.X + (s == 0 ? kOutwards : -kOutwards);
		const FVector At(X, kStage[s].Y + (bChosen ? kFarDistance : kNearDistance), Middle + 6.0);
		const FVector Look(X, kStage[s].Y, Middle);

		USceneCaptureComponent2D* C = Views[s]->GetCaptureComponent2D();
		const FVector Pos = FMath::VInterpTo(Views[s]->GetActorLocation(), At, DeltaSeconds, 4.f);
		const FRotator Rot = FMath::RInterpTo(Views[s]->GetActorRotation(), (Look - Pos).Rotation(), DeltaSeconds, 6.f);
		Views[s]->SetActorLocationAndRotation(Pos, Rot);
		C->FOVAngle = FMath::FInterpTo(C->FOVAngle, bChosen ? kFarFov : kNearFov, DeltaSeconds, 4.f);
	}
}

void ASDSelectGameMode::StartFight()
{
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (!GI)
	{
		return;
	}
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.bVersusCpu = bVersusCpu;
	Setup.Characters[0] = Roster[Cursor[0]].Id;
	Setup.Characters[1] = Roster[Cursor[1]].Id;
	GI->SetMatchSetup(Setup);
	GI->OpenScreen(ESDScreen::Fight);
}
