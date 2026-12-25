#include "SDDarkSelf.h"

#include "AnimationRuntime.h"
#include "Components/MeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFighterActor.h"

namespace
{
	constexpr float kHeadUp = 7.f;        // the middle of the head over its bone (cm, for a body of the usual size) ...
	constexpr float kHeadBefore = 3.f;    // ... and before it
	constexpr float kHeadReach = 15.f;    // as far as this from there all is black
	// (in a dark place .. in a bright one)
	const FVector2D kLight(0.16, 0.42);   // how much of its light is left
	const FVector2D kMost(0.03, 0.10);    // the most any part of it is on the screen
	const FVector2D kRelief(0.22, 0.32);
	constexpr float kVeil = 0.012f;       // the air before it, in the bright place
}

USDDarkSelf::USDDarkSelf()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;   // (the head is where it will be drawn)
}

void USDDarkSelf::Begin(USkeletalMeshComponent* InBody, const UMeshComponent* Keep)
{
	Body = InBody;
	Kept = Keep;
	Mark();
	const USkeletalMesh* Asset = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	for (int32 i = 0; Asset && Head.IsNone() && i < Body->GetNumBones(); ++i)
	{
		if (Body->GetBoneName(i).ToString().Contains(TEXT("head")))
		{
			Head = Body->GetBoneName(i);
			// (a model stands upright and looks along its own +Y in its reference pose)
			const FTransform Ref = FAnimationRuntime::GetComponentSpaceTransformRefPose(Asset->GetRefSkeleton(), i);
			FromBone = Ref.GetRotation().UnrotateVector(FVector(0.0, kHeadBefore, kHeadUp));
		}
	}
	UMaterialInterface* Made = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SD/Materials/M_DarkSelf.M_DarkSelf"));
	if (!Made || !GetOwner())
	{
		return;
	}
	Look = UMaterialInstanceDynamic::Create(Made, this);
	// (testing: -sddark=Light,Most,Relief,Soft,Drawn,Line,Hue,Veil,Wrap)
	if (FString Text; FParse::Value(FCommandLine::Get(), TEXT("sddark="), Text, false))
	{
		static const TCHAR* const Names[] = {TEXT("Light"), TEXT("Most"), TEXT("Relief"), TEXT("Soft"), TEXT("Drawn"), TEXT("Line"), TEXT("Hue"), TEXT("Veil"), TEXT("Wrap")};
		TArray<FString> Numbers;
		Text.ParseIntoArray(Numbers, TEXT(","));
		for (int32 i = 0; i < FMath::Min(Numbers.Num(), int32(UE_ARRAY_COUNT(Names))); ++i)
		{
			Look->SetScalarParameterValue(Names[i], FCString::Atof(*Numbers[i]));
		}
	}
	Over = NewObject<UPostProcessComponent>(GetOwner());
	Over->bUnbound = true;
	Over->Settings.AddBlendable(Look, 1.f);
	Over->SetupAttachment(GetOwner()->GetRootComponent());
	Over->RegisterComponent();
	GetOwner()->AddInstanceComponent(Over);
}

void USDDarkSelf::Mark()
{
	TInlineComponentArray<UMeshComponent*> Parts(GetOwner());
	for (UMeshComponent* Part : Parts)
	{
		if (Part != Kept.Get())
		{
			Part->SetRenderCustomDepth(true);
			Part->SetCustomDepthStencilValue(ASDFighterActor::kShadowMark);
		}
	}
}

void USDDarkSelf::InLight(float Share)
{
	FString Tried;
	if (Look && !FParse::Value(FCommandLine::Get(), TEXT("sddark="), Tried, false))
	{
		Look->SetScalarParameterValue(TEXT("Light"), FMath::Lerp(kLight.X, kLight.Y, double(Share)));
		Look->SetScalarParameterValue(TEXT("Most"), FMath::Lerp(kMost.X, kMost.Y, double(Share)));
		Look->SetScalarParameterValue(TEXT("Relief"), FMath::Lerp(kRelief.X, kRelief.Y, double(Share)));
		Look->SetScalarParameterValue(TEXT("Veil"), kVeil * Share);
	}
}

void USDDarkSelf::UnderTint(float Tint)
{
	if (Look)
	{
		Look->SetScalarParameterValue(TEXT("Tint"), FMath::Max(Tint, 0.001f));
	}
}

FVector USDDarkSelf::HeadMiddle() const
{
	const FTransform Bone = Body->GetBoneTransform(Head);   // (its size and its mirroring with it)
	return Bone.TransformPosition(FromBone);
}

void USDDarkSelf::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Look || !Over)
	{
		return;
	}
	Over->bEnabled = !GetOwner()->IsHidden();
	if (Body && !Head.IsNone())
	{
		const float Size = float(Body->GetComponentScale().GetAbsMax());
		const FVector At = HeadMiddle();
		Look->SetVectorParameterValue(TEXT("Head"), FLinearColor(float(At.X), float(At.Y), float(At.Z), kHeadReach * Size));
	}
}
