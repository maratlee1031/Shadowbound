#include "SDWeaponGlow.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SDBlade.h"
#include "SDSwingTrail.h"

namespace
{
	const TCHAR* const kGlowMaterial = TEXT("/Game/SD/Materials/M_WeaponGlow.M_WeaponGlow");
	const TCHAR* const kTrailMaterial = TEXT("/Game/SD/Materials/M_SwingTrail.M_SwingTrail");
}

void USDWeaponGlow::Light(USkeletalMeshComponent* Body, const TArray<TObjectPtr<UMeshComponent>>& Blades, const FLinearColor& Colour)
{
	for (UMeshComponent* Blade : Blades)
	{
		LightBlade(Blade, Colour);
	}
	if (Blades.IsEmpty() && Body)
	{
		for (const TCHAR* Side : {TEXT("_l"), TEXT("_r")})
		{
			BandFist(Body, Side, Colour);
			BandFoot(Body, Side, Colour);
		}
	}
}

void USDWeaponGlow::SetSwinging(bool bNow)
{
	for (USDSwingTrail* Trail : Trails)
	{
		Trail->SetSwinging(bNow);
	}
}

void USDWeaponGlow::SetLit(bool bOn)
{
	for (int32 i = 0; i < Glowing.Num(); ++i)
	{
		Glowing[i]->SetOverlayMaterial(bOn ? Glows[i].Get() : nullptr);
	}
}

UMaterialInstanceDynamic* USDWeaponGlow::Glow(const FLinearColor& Colour)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, kGlowMaterial);
	UMaterialInstanceDynamic* M = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
	if (M)
	{
		M->SetVectorParameterValue(TEXT("Color"), Colour);
		M->SetScalarParameterValue(TEXT("Strength"), kFaint);
	}
	return M;
}

void USDWeaponGlow::LightBlade(UMeshComponent* Blade, const FLinearColor& Colour)
{
	Glowing.Add(Blade);
	Glows.Add(Glow(Colour));
	Blade->SetOverlayMaterial(Glows.Last());
	FVector Hilt, Tip;
	FSDBlade::Ends(Blade, Hilt, Tip);
	const FVector Grip = FMath::ClosestPointOnSegment(FSDBlade::Hand(Blade), Hilt, Tip);
	AddTrail(Blade, NAME_None, FMath::Lerp(Grip, Tip, double(kBandFrom)), Tip, Colour);
}

void USDWeaponGlow::BandFist(USkeletalMeshComponent* Body, const TCHAR* Side, const FLinearColor& Colour)
{
	const FName Hand(*(FString(TEXT("hand")) + Side));
	if (!Body->DoesSocketExist(Hand))
	{
		return;
	}
	// its knuckles, in the hand's own space (the hand itself on a body without fingers)
	const auto Knuckle = [&](const TCHAR* Finger)
	{
		const FName Bone(*(FString(Finger) + TEXT("_01") + Side));
		return Body->DoesSocketExist(Bone) ? Body->GetSocketTransform(Hand).InverseTransformPosition(Body->GetSocketLocation(Bone)) : FVector::ZeroVector;
	};
	const FVector Index = Knuckle(TEXT("index")), Pinky = Knuckle(TEXT("pinky"));
	const FVector Middle = 0.5 * (Index + Pinky);
	AddTrail(Body, Hand, Middle, Middle, Colour)->FaceCamera(kFistBand);
}

void USDWeaponGlow::BandFoot(USkeletalMeshComponent* Body, const TCHAR* Side, const FLinearColor& Colour)
{
	const FName Foot(*(FString(TEXT("foot")) + Side)), Ball(*(FString(TEXT("ball")) + Side));
	if (Body->DoesSocketExist(Foot) && Body->DoesSocketExist(Ball))
	{
		const FVector Toes = Body->GetSocketTransform(Foot).InverseTransformPosition(Body->GetSocketLocation(Ball));
		AddTrail(Body, Foot, Toes, Toes, Colour)->FaceCamera(kFootBand);
	}
}

USDSwingTrail* USDWeaponGlow::AddTrail(USceneComponent* Held, FName Bone, const FVector& Inner, const FVector& Outer, const FLinearColor& Colour)
{
	USDSwingTrail* Trail = NewObject<USDSwingTrail>(GetOwner());
	Trail->SetupAttachment(GetOwner()->GetRootComponent());
	Trail->RegisterComponent();
	Trail->Follow(Held, Bone, Inner, Outer, LoadObject<UMaterialInterface>(nullptr, kTrailMaterial), Colour);
	Trails.Add(Trail);
	return Trail;
}
