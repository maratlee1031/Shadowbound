#include "SDSelectGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "SDShowcaseFighter.h"
#include "SDSelectWidget.h"

namespace
{
	// where each side's character stands: at the back while choosing, in front once chosen
	const FVector kBack[2] = {FVector(-270.0, -260.0, 0.0), FVector(270.0, -260.0, 0.0)};
	const FVector kFront[2] = {FVector(-150.0, 0.0, 0.0), FVector(150.0, 0.0, 0.0)};
	const FLinearColor kTint[2] = {FLinearColor(0.8f, 0.75f, 0.7f), FLinearColor(0.15f, 0.15f, 0.18f)};
	// the wide view of the whole stage
	const FVector kWideAt(0.0, 660.0, 175.0);
	const FVector kWideLook(0.0, -150.0, 120.0);
	constexpr float kStep = 0.45f;          // seconds to walk forward or back
	constexpr float kMinFocus = 1.4f;       // the close-up lasts at least this long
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
	BuildScene();
	Super::BeginPlay();
	SelectScreen->ShowCursor(0, Cursor[0]);
	SelectScreen->ShowCursor(1, Cursor[1]);
}

void ASDSelectGameMode::BuildScene()
{
	SpawnShape(TEXT("Plane"), FVector(0.0, -200.0, 0.0), FVector(40.0, 20.0, 1.0), FLinearColor(0.f, 0.f, 0.f));
	SpawnShape(TEXT("Cube"), FVector(0.0, -700.0, 500.0), FVector(60.0, 0.5, 10.0), FLinearColor(0.05f, 0.055f, 0.075f));
	// a strip of light along the back wall's foot
	SpawnShape(TEXT("Cube"), FVector(0.0, -670.0, 20.0), FVector(60.0, 0.2, 0.15), FLinearColor(0.9f, 0.5f, 0.2f));
	SpawnLight(FRotator(-35.0, -70.0, 0.0), 6.f, FLinearColor::White, true, 2);
	SpawnLight(FRotator(-20.0, 100.0, 0.0), 3.f, FLinearColor(0.6f, 0.7f, 1.f), false, 1);
	SpawnLight(FRotator(-10.0, -90.0, 0.0), 1.2f, FLinearColor::White, false, 0);
	SpawnExposure(0.f);
	Camera = SpawnCamera(kWideAt, (kWideLook - kWideAt).Rotation(), 50.f);
	for (int32 s = 0; s < 2; ++s)
	{
		Showcase[s] = GetWorld()->SpawnActor<ASDShowcaseFighter>(kBack[s], FRotator::ZeroRotator);
		ShowHovered(s);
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
	case ESDMenuInput::Left: if (!bLocked[Side]) MoveCursor(Side, -1); break;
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
		Showcase[Side]->SetCharacter(Info, kTint[Side], Side == 0, 20.f);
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
	Showcase[Side]->MoveTo(kFront[Side], kStep);
	const float Taunt = Showcase[Side]->PlayTaunt();
	FocusSide = Side;
	FocusLeft = FMath::Max(kMinFocus, Taunt + 0.2f);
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
	Showcase[Side]->MoveTo(kBack[Side], kStep);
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
	if (FocusLeft > 0.f)
	{
		FocusLeft -= DeltaSeconds;
		if (FocusLeft <= 0.f)
		{
			FocusSide = -1;
		}
	}
	// both chosen and the last close-up over: "VS", then the fight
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
	UpdateCamera(DeltaSeconds);
}

void ASDSelectGameMode::UpdateCamera(float DeltaSeconds)
{
	if (!Camera)
	{
		return;
	}
	FVector At = kWideAt, Look = kWideLook;
	if (FocusSide >= 0)
	{
		// close in on the chosen fighter, from a little to the side, at chest height
		const FVector F = kFront[FocusSide];
		At = FVector(F.X * 0.45, 300.0, 135.0);
		Look = FVector(F.X, F.Y, 115.0);
	}
	const FVector Pos = FMath::VInterpTo(Camera->GetActorLocation(), At, DeltaSeconds, 4.f);
	const FRotator Rot = FMath::RInterpTo(Camera->GetActorRotation(), (Look - Pos).Rotation(), DeltaSeconds, 6.f);
	Camera->SetActorLocationAndRotation(Pos, Rot);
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
