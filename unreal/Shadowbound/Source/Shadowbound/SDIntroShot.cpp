#include "SDIntroShot.h"
#include "SDSounds.h"

#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFighterActor.h"
#include "SDHeroShot.h"
#include "SDShockwave.h"
#include "SDSparks.h"
#include "SDShowcaseFighter.h"

using namespace sd::fight;

namespace
{
	constexpr int32 kSparks = 90;
	constexpr float kSparkSpeed = 1500.f;
	constexpr float kSparkPace = 0.45f;   // while the picture all but stands still
	constexpr double kMeetUp = 128.0;    // how high the blows meet
}

void USDIntroShot::Begin(const TArray<TObjectPtr<ASDFighterActor>>& InFighters)
{
	USDFightPart::Begin(InFighters);
}

float USDIntroShot::Slowed(float T)
{
	return T < kMeet ? T : T < kMeet + kStill ? kMeet + (T - kMeet) * kStillPace : T - kStill * (1.f - kStillPace);
}

void USDIntroShot::Play(bool bPlay, ACameraActor* Camera, const FString& LeftId, const FString& RightId, float InLamps)
{
	Lamps = InLamps;
	PutBack();   // (a shot cut short)
	bIntro = bPlay && Fight && Fighters.Num() == 2 && Camera;
#if !UE_BUILD_SHIPPING
	bIntro &= !FParse::Param(FCommandLine::Get(), TEXT("sdnointro"));   // (straight to the round)
#endif
	IntroTime = 0.f;
	Aimed = -1;
	if (!bIntro)
	{
		return;
	}
	bShort = bShown;
	bShown = true;
	if (bShort)
	{
		return;
	}
	Ids[0] = LeftId;
	Ids[1] = RightId;
	bMet = false;
	for (int32 i = 0; i < 2; ++i)
	{
		Taunt[i] = ASDShowcaseFighter::TextOf(Ids[i], TEXT("taunt"));
		Blow[i] = ASDShowcaseFighter::TextOf(Ids[i], TEXT("clash"));
		BlowAt[i] = float(ASDShowcaseFighter::NumberOf(Ids[i], TEXT("clashAt")));
		Mark[i] = Fighters[i]->GetActorLocation();
		// lit by the shot's own hard lights too (each its own), which leave the stage alone
		FSDFaceLight::Reach(*Fighters[i], i + 1);
		if (!bLights)
		{
			Lights[i].Make(Camera, i + 1);
		}
		Lights[i].SetFighter(Ids[i]);
	}
	bLights = true;
	bPosed = true;
}

void USDIntroShot::PutBack()
{
	if (!bPosed)
	{
		return;
	}
	bPosed = false;
	for (int32 i = 0; i < Fighters.Num(); ++i)
	{
		Fighters[i]->SetActorHiddenInGame(false);
		Fighters[i]->SetActorLocation(Mark[i]);
		FSDFaceLight::Reach(*Fighters[i], 0);
		Lights[i].SetStrength(0.f, 0.f);
		if (Fight)
		{
			Fighters[i]->BackToFight(Fight->fighter(i));
		}
	}
}

float USDIntroShot::Dark() const
{
	if (bHoldBlack)
	{
		return 1.f;
	}
	return bIntro ? 1.f - FMath::SmoothStep(0.f, bShort ? kOutOfBlack : kFromBlack, IntroTime) : 0.f;
}

int32 USDIntroShot::GetFace(float& SecondsLeft) const
{
	const int32 Now = Who();
	SecondsLeft = Now < 0 ? 0.f : (Now + 1) * kEach - IntroTime;
	return Now;
}

void USDIntroShot::Advance(float DeltaSeconds)
{
	if (bShown && Fight && (bHoldBlack || (bIntro && bShort)))
	{
		// (the fight has them back on their marks, but it stands still: whoever lay there gets up behind the black)
		for (int32 i = 0; i < Fighters.Num(); ++i)
		{
			Fighters[i]->BackToFight(Fight->fighter(i));
		}
	}
	if (!bIntro)
	{
		return;
	}
	IntroTime += DeltaSeconds;
	if (IntroTime >= Length())
	{
		bIntro = false;
		PutBack();
		return;
	}
	if (bShort)
	{
		return;
	}
	if (ClashTime() >= 0.f)
	{
		PoseClash(ClashTime());
		return;
	}
	const int32 Now = Who();
	for (int32 i = 0; Now >= 0 && i < 2; ++i)
	{
		// (the other one stands between it and the camera)
		Fighters[i]->SetActorHiddenInGame(i != Now);
		const float Long = Fighters[i]->ClipLength(Taunt[i]);
		if (i == Now && Long > 0.f)
		{
			Fighters[i]->HoldExtra(Taunt[i], FMath::Min(IntroTime - Now * kEach, Long), 0, i);
		}
	}
}

void USDIntroShot::PoseClash(float T)
{
	const float Run = Slowed(T);
	const FVector Middle = (Mark[0] + Mark[1]) / 2.0;
	for (int32 i = 0; i < 2; ++i)
	{
		ASDFighterActor& F = *Fighters[i];
		F.SetActorHiddenInGame(false);
		const double Out = i == 0 ? -1.0 : 1.0;
		const sd::fight::CharacterData& Own = Fight->fighter(i).data();
		double X;
		if (Run < kMeet + kStill * kStillPace)
		{
			// at each other, faster and faster; the blow is timed to land as they meet
			X = Middle.X + Out * FMath::Lerp(kRunFrom, kReach, FMath::Pow(FMath::Clamp(double(Run) / kMeet, 0.0, 1.0), 1.4));
			const float Into = BlowAt[i] + Run - kMeet;
			if (Into >= 0.f)
			{
				F.HoldExtra(Blow[i], Into, 3, 10 + i);
			}
			else
			{
				F.HoldExtra(UTF8_TO_TCHAR(Own.move.dash.clip.c_str()), Run, 0, 12 + i);
			}
		}
		else
		{
			// thrown back to its mark, sliding to a stop
			const float Since = Run - kMeet - kStill * kStillPace;
			const double U = FMath::Clamp(double(Since) / kThrown, 0.0, 1.0);
			X = FMath::Lerp(Middle.X + Out * kReach, Mark[i].X, 1.0 - FMath::Pow(1.0 - U, 3.0));
			const FString Back = UTF8_TO_TCHAR(Own.move.backdash.clip.c_str());
			F.HoldExtra(Back, FMath::Min(Since, F.ClipLength(Back)), 4, 14 + i);
		}
		F.SetActorLocation(FVector(X, Mark[i].Y, Mark[i].Z));
	}
	if (Sparks.IsValid())
	{
		Sparks->Pace = T < kMeet + kStill ? kSparkPace : 1.f;
	}
	if (!bMet && T >= kMeet)
	{
		bMet = true;
		// between the two hands that strike
		FVector At = (Fighters[0]->Mesh->GetBoneLocation(TEXT("hand_r")) + Fighters[1]->Mesh->GetBoneLocation(TEXT("hand_r"))) / 2.0;
		At.X = FMath::Lerp(At.X, Middle.X, 0.5);
		ASDShockwave::Spawn(GetWorld(), At, 420.f, 0.09f, 0.6f);
		USDSounds::Play(this, TEXT("clash"));
		Sparks = ASDSparks::Spawn(GetWorld(), At, kSparks, kSparkSpeed);
	}
}

void USDIntroShot::FrameClash(float T, FVector& Loc, FRotator& Rot, float& Fov)
{
	const FVector Middle = (Mark[0] + Mark[1]) / 2.0;
	// low and close on the middle, coming closer; the blow shakes it, and it creeps in while all stands still
	const double In = FMath::Clamp(double(T) / kMeet, 0.0, 1.0);
	const double Still = FMath::Clamp(double(T - kMeet) / kStill, 0.0, 1.0);
	const double Round = FMath::DegreesToRadians(FMath::Lerp(74.0, 82.0, In) + 10.0 * Still);
	const FVector Look = Middle + FVector(0.0, 0.0, kMeetUp - 28.0);
	FVector At = Look + FVector(FMath::Cos(Round), FMath::Sin(Round), 0.0) * (FMath::Lerp(500.0, 380.0, In) - 40.0 * Still);
	At.Z = Middle.Z + 62.0;
	FRotator Turn = (Look - At).Rotation();
	Turn.Roll = -5.0;
	if (T >= kMeet)
	{
		const float Shake = 2.6f * FMath::Exp(-(T - kMeet) * 6.f);
		Turn.Pitch += Shake * FMath::Sin(T * 91.f);
		Turn.Yaw += Shake * FMath::Sin(T * 73.f);
	}
	// then back out to the fight's view
	const double Back = FMath::Clamp(double(T - kMeet - kStill) / (kClash - kMeet - kStill), 0.0, 1.0);
	const double U = 1.0 - FMath::Pow(1.0 - Back, 3.0);
	Loc = FMath::Lerp(At, Loc, U);
	Rot = FQuat::Slerp(Turn.Quaternion(), Rot.Quaternion(), U).Rotator();
	Fov = FMath::Lerp(46.f, Fov, float(U));
	// dark but for the two, the light coming back as they part; a warm glow on them from between the blades as they meet
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector Head = Fighters[i]->Mesh->GetBoneLocation(TEXT("head"));
		Lights[i].Aim(Head, i == 0 ? 20.0 : 160.0, i == 0 ? 1.0 : -1.0);
		const float On = 1.f - float(U);
		Lights[i].SetStrength(On * Lamps * FSDHeroShot::kKey * (T >= kMeet ? 1.f + 0.8f * FMath::Exp(-(T - kMeet) * 9.f) : 1.f), On * Lamps * FSDHeroShot::kRim);
	}
}

void USDIntroShot::Frame(FVector& Loc, FRotator& Rot, float& Fov)
{
	if (!Fight)
	{
		return;
	}
	if (ClashTime() >= 0.f)
	{
		FrameClash(ClashTime(), Loc, Rot, Fov);
		return;
	}
	const int32 Now = Who();
	if (Now < 0)
	{
		return;
	}
	const double Facing = Fight->fighter(Now).facing();
	const FVector Want = FSDHeroShot::AimOf(*Fighters[Now]);
	Aim = Aimed == Now ? FMath::Lerp(Aim, Want, 0.12) : Want;
	Aimed = Now;
	// quickly at first, then hardly any more: it settles on the fighter
	const double U = 1.0 - FMath::Pow(1.0 - FMath::Clamp((IntroTime - Now * kEach) / kEach, 0.f, 1.f), 2.2);
	FSDHeroShot::Frame(Aim, Facing, U, Loc, Rot, Fov);
	FSDHeroShot::Lit(Lights[Now], *Fighters[Now], Facing, U, Lamps);
	Lights[1 - Now].SetStrength(0.f, 0.f);
}

float USDIntroShot::StageLight() const
{
	const float T = ClashTime();
	if (Who() >= 0)
	{
		return FSDHeroShot::kDim;
	}
	return T < 0.f ? 1.f : FMath::Lerp(FSDHeroShot::kDim, 1.f, FMath::SmoothStep(kMeet + kStill, kClash - 0.15f, T));
}

void USDIntroShot::UpdateFade(APlayerCameraManager* View)
{
	if (!View)
	{
		return;
	}
	const float D = Dark();
	if (D > 0.f)
	{
		View->SetManualCameraFade(D, FLinearColor::Black, false);
		bFaded = true;
	}
	else if (bFaded)
	{
		View->StopCameraFade();
		bFaded = false;
	}
}
