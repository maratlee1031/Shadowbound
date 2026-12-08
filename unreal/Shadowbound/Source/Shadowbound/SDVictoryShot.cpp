#include "SDVictoryShot.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "SDFighterActor.h"
#include "SDShowcaseFighter.h"

using namespace sd::fight;

bool USDVictoryShot::Play(int32 Winner, ACameraActor* Camera, const FString& LeftId, const FString& RightId)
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
		return false;
	}
	bVictory = true;
	VictoryWho = Winner;
	VictoryTime = 0.f;
	ASDFighterActor* Body = Fighters[Winner];
	// its clip: its own (data/kombat.json "victory"), else its taunt (data/showcase.json), held a little past
	// its middle
	const AnimRef& V = Fight->fighter(Winner).data().victory;
	VictoryClip = UTF8_TO_TCHAR(V.clip.c_str());
	double From = V.from;
	VictoryHold = V.to;
	if (Body->ClipLength(VictoryClip) <= 0.f)
	{
		VictoryClip = ASDShowcaseFighter::TextOf(Winner == 0 ? LeftId : RightId, TEXT("taunt"));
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
	return true;
}

bool USDVictoryShot::IsPosed() const
{
	return bVictory && (VictoryClip.IsEmpty() || (!IsLeadIn() && VictoryClipTime >= VictoryHold - kVictoryPlateBefore));
}

void USDVictoryShot::Advance(float DeltaSeconds)
{
	if (!bVictory)
	{
		return;
	}
	VictoryTime += DeltaSeconds;
	ASDFighterActor* Body = Fighters[VictoryWho];
	if (IsLeadIn())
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

void USDVictoryShot::UpdateCamera(float DeltaSeconds, ACameraActor* Camera)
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
