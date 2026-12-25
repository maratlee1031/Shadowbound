#include "SDFaceLight.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Scene.h"
#include "GameFramework/Actor.h"
#include "SDShowcaseFighter.h"

namespace
{
	const FLinearColor kKeyColour(1.f, 0.88f, 0.78f);
	constexpr double kKeyRound = 86.0;    // degrees from where the face looks: the nose parts light from dark
	constexpr double kKeyUp = 34.0;
	constexpr double kEdgeRound = 140.0;  // the other way, behind the dark half
	constexpr double kEdgeUp = 45.0;
	constexpr float kEdgePale = 0.55f;    // its own colour, this far towards grey
}

void FSDFaceLight::Make(AActor* Owner, int32 Channel)
{
	const auto New = [Owner, Channel](float Radius, bool bShadows)
	{
		USpotLightComponent* L = NewObject<USpotLightComponent>(Owner);
		L->SetupAttachment(Owner->GetRootComponent());
		L->SetUsingAbsoluteLocation(true);
		L->SetUsingAbsoluteRotation(true);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetSourceRadius(Radius);
		L->SetInnerConeAngle(18.f);
		L->SetOuterConeAngle(40.f);
		L->SetAttenuationRadius(500.f);
		L->SetCastShadows(bShadows);
		L->SetVolumetricScatteringIntensity(0.f);
		L->SetLightingChannels(false, Channel == 1, Channel == 2);
		L->RegisterComponent();
		Owner->AddInstanceComponent(L);
		return L;
	};
	Key = New(2.f, true);   // (small: its shadows are sharp)
	Key->SetLightColor(kKeyColour);
	Edge = New(12.f, false);
}

void FSDFaceLight::Aim(const FVector& Head, double FaceYaw, double Side)
{
	const auto Put = [&Head](USpotLightComponent* L, double Yaw, double Up)
	{
		const FVector At = Head + FRotator(0.0, Yaw, 0.0).Vector() * kAway + FVector(0.0, 0.0, Up);
		L->SetWorldLocationAndRotation(At, (Head - At).Rotation());
	};
	if (Key.IsValid() && Edge.IsValid())
	{
		Put(Key.Get(), FaceYaw + Side * kKeyRound, KeyUp);
		Put(Edge.Get(), FaceYaw - Side * kEdgeRound, kEdgeUp);
	}
}

void FSDFaceLight::SetFighter(const FString& CharacterId)
{
	KeyUp = ASDShowcaseFighter::NumberOf(CharacterId, TEXT("faceLight"), kKeyUp);
	const FString Own = ASDShowcaseFighter::TextOf(CharacterId, TEXT("glow"));
	if (Edge.IsValid())
	{
		Edge->SetLightColor(Own.IsEmpty() ? FLinearColor::White : FMath::Lerp(FLinearColor(FColor::FromHex(Own)), FLinearColor(0.5f, 0.52f, 0.56f), kEdgePale));
	}
}

void FSDFaceLight::SetStrength(float KeyCandelas, float EdgeCandelas)
{
	if (Key.IsValid() && Edge.IsValid())
	{
		Key->SetIntensity(KeyCandelas);
		Edge->SetIntensity(EdgeCandelas);
	}
}

void FSDFaceLight::Reach(AActor& Lit, int32 Channel, bool bAlone)
{
	TInlineComponentArray<UPrimitiveComponent*> Parts(&Lit);
	for (UPrimitiveComponent* Part : Parts)
	{
		Part->SetLightingChannels(!bAlone, Channel == 1, Channel == 2);
	}
}
