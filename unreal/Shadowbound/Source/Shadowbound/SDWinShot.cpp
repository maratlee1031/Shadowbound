#include "SDWinShot.h"

#include "Camera/CameraActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "SDFighterActor.h"
#include "SDHeroShot.h"
#include "SDShowcaseFighter.h"

void USDWinShot::Watch(const sd::fight::Fight& InFight)
{
	Stop();
	Super::Watch(InFight);
}

void USDWinShot::Play(int32 InWinner, const FString& CharacterId, ACameraActor* Camera, float InLamps)
{
	const float Dark = Sunk;
	Sunk = 0.f;   // (the dark stays up: it comes out of it)
	Stop();
	if (!Fight || !Camera || !Fighters.IsValidIndex(InWinner) || Fighters.Num() < 2)
	{
		return;
	}
	Winner = InWinner;
	Time = 0.f;
	Sunk = Dark;
	bOutOfDark = Sunk > 0.f;
	Lamps = InLamps;
	Pose = ASDShowcaseFighter::TextOf(CharacterId, TEXT("win"));
	if (Pose.IsEmpty())
	{
		Pose = ASDShowcaseFighter::TextOf(CharacterId, TEXT("taunt"));
	}
	PoseFrom = float(ASDShowcaseFighter::NumberOf(CharacterId, TEXT("winFrom"), kPoseFrom));
	PoseTo = float(ASDShowcaseFighter::NumberOf(CharacterId, TEXT("winTo"), kPoseTo));
	if (!bLight)
	{
		Light.Make(Camera, 1);
		bLight = true;
	}
	Light.SetFighter(CharacterId);
	FSDFaceLight::Reach(*Fighters[Winner], 1);
	Fighters[1 - Winner]->SetActorHiddenInGame(true);
	Advance(0.f);
	Aim = FSDHeroShot::AimOf(*Fighters[Winner]) + FVector(0.0, 0.0, kAbove);
}

void USDWinShot::Sink(float Share)
{
	if (Share <= 0.f)
	{
		return;
	}
	Sunk = FMath::Min(Share, 1.f);
	Fade(FMath::SmoothStep(0.f, 1.f, Sunk));
}

void USDWinShot::Fade(float Dark) const
{
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (APlayerCameraManager* View = Player ? Player->PlayerCameraManager : nullptr)
	{
		if (Dark > 0.f)
		{
			View->SetManualCameraFade(Dark, FLinearColor::Black, false);
		}
		else
		{
			View->StopCameraFade();
		}
	}
}

void USDWinShot::Stop()
{
	if (Sunk > 0.f)
	{
		Sunk = 0.f;
		bOutOfDark = false;
		Fade(0.f);
	}
	if (Winner < 0)
	{
		return;
	}
	Light.SetStrength(0.f, 0.f);
	FSDFaceLight::Reach(*Fighters[Winner], 0);
	Fighters[1 - Winner]->SetActorHiddenInGame(false);
	Winner = -1;
}

void USDWinShot::Advance(float DeltaSeconds)
{
	if (Winner < 0)
	{
		return;
	}
	Time += DeltaSeconds;
	ASDFighterActor& Body = *Fighters[Winner];
	if (const float Long = Body.ClipLength(Pose); Long > 0.f)
	{
		const float Breath = 0.5f - 0.5f * FMath::Cos(2.f * PI * Time / kBreath);
		Body.HoldExtra(Pose, FMath::Min(FMath::Lerp(PoseFrom, PoseTo, Breath), Long), 0, 20);
	}
	const float Rim = bOutOfDark ? FMath::SmoothStep(0.f, kRimBy, Time) : 1.f;
	const float Key = bOutOfDark ? FMath::SmoothStep(kKeyFrom, kKeyBy, Time) : 1.f;
	FSDHeroShot::Lit(Light, Body, Fight->fighter(Winner).facing(), In(), Lamps, Key, Rim);
	if (Sunk > 0.f)
	{
		Sunk = 1.f - FMath::Clamp(Time / kFadeIn, 0.f, 1.f);
		Fade(FMath::SmoothStep(0.f, 1.f, Sunk));
	}
	const FVector Want = FSDHeroShot::AimOf(Body) + FVector(0.0, 0.0, kAbove);
	// (the pose's first picture is only in the bones a frame later)
	Aim = Time < 0.1f ? Want : FMath::VInterpTo(Aim, Want, DeltaSeconds, 3.f);
}

void USDWinShot::Frame(FVector& Loc, FRotator& Rot, float& Fov, float& Sharp) const
{
	if (Winner < 0)
	{
		return;
	}
	FSDHeroShot::Frame(Aim, Fight->fighter(Winner).facing(), In(), Loc, Rot, Fov);
	Sharp = float(FVector::Dist(Loc, Fighters[Winner]->Mesh->GetBoneLocation(TEXT("head")))) - 9.f;   // (the face, a little before the head's bone)
	// the left one on the left, the right one on the right, whichever way it faces
	Rot.Yaw += Winner == 0 ? kAside : -kAside;
}
