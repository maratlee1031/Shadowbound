#include "SDShadowBreath.h"

#include "AnimationRuntime.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr double kBall = 100.0;   // cm: the engine's sphere
	constexpr int32 kPuffs = 90;
	constexpr float kEvery = 40.f, kThick = 0.75f;   // the smoke: so many a second, so thick (more of it looks odd: the user)
	constexpr float kSmokeLit = 0.006f, kAshLit = 0.06f;
	constexpr float kAsh = 0.4f;      // this share of them are specks of ash
	constexpr double kRise = 50.0;    // cm/s
	constexpr double kAround = 10.0;  // cm from the middle of a limb
	// the light of an eye: a small hot middle, and the red round it (cm across, how bright)
	// (nothing rises or trails from it: close by that is a clown's paint, the user says)
	constexpr int32 kSteady = 4;      // (these two of each eye)
	constexpr double kCore = 2.4;
	constexpr float kCoreLight = 3.4f;
	// (the red round it: close by hardly any, the user says; from where a fight is seen a little more, or the eyes are lost)
	constexpr double kHaloNear = 4.2, kHaloFar = 6.5;
	constexpr float kHaloLightNear = 0.1f, kHaloLightFar = 0.3f;
	constexpr double kNear = 250.0, kFar = 600.0;   // cm from the camera
	constexpr float kGoesOut = 0.7f;  // seconds
}

USDShadowBreath::USDShadowBreath()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;   // (the body has its pose)
}

void USDShadowBreath::Begin(USkeletalMeshComponent* InBody)
{
	Body = InBody;
	if (!InBody || Dark)
	{
		return;
	}
	AddTickPrerequisiteComponent(InBody);
	const TPair<const TCHAR*, const TCHAR*> Parts[] = {{TEXT("spine_01"), TEXT("neck_01")}, {TEXT("spine_02"), TEXT("neck_01")},
		{TEXT("upperarm_l"), TEXT("lowerarm_l")}, {TEXT("upperarm_r"), TEXT("lowerarm_r")}, {TEXT("lowerarm_l"), TEXT("hand_l")},
		{TEXT("lowerarm_r"), TEXT("hand_r")}, {TEXT("thigh_l"), TEXT("calf_l")}, {TEXT("thigh_r"), TEXT("calf_r")},
		{TEXT("calf_l"), TEXT("foot_l")}, {TEXT("calf_r"), TEXT("foot_r")}};
	for (const auto& [From, To] : Parts)
	{
		if (InBody->GetBoneIndex(From) != INDEX_NONE && InBody->GetBoneIndex(To) != INDEX_NONE)
		{
			Limbs.Emplace(From, To);
		}
	}
	FindEyes();
	DarkCloud.Puffs.SetNum(kPuffs);
	Dark = MakeCloud(TEXT("/Game/SD/Materials/M_ShadowPuff.M_ShadowPuff"), kPuffs, 1, DarkLook);
	Red = MakeCloud(TEXT("/Game/SD/Materials/M_EyeLight.M_EyeLight"), kSteady, 2, RedLook);
}

UInstancedStaticMeshComponent* USDShadowBreath::MakeCloud(const TCHAR* Material, int32 Count, int32 Order, TObjectPtr<UMaterialInstanceDynamic>& Look)
{
	UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Material);
	if (!Ball || !Base)
	{
		return nullptr;
	}
	Look = UMaterialInstanceDynamic::Create(Base, this);
	UInstancedStaticMeshComponent* Balls = NewObject<UInstancedStaticMeshComponent>(GetOwner());
	Balls->SetupAttachment(GetOwner()->GetRootComponent());
	Balls->SetUsingAbsoluteLocation(true);   // (the smoke stays where it is as the body moves on, or turns round)
	Balls->SetUsingAbsoluteRotation(true);
	Balls->SetUsingAbsoluteScale(true);
	Balls->SetStaticMesh(Ball);
	Balls->SetMaterial(0, Look);
	Balls->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Balls->SetCastShadow(false);
	Balls->SetReceivesDecals(false);
	Balls->SetTranslucentSortPriority(Order);
	Balls->SetNumCustomDataFloats(2);   // (how thick, or how bright; how light its black is)
	Balls->RegisterComponent();
	Balls->SetWorldTransform(FTransform::Identity);
	TArray<FTransform> None;
	None.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Count);
	Balls->AddInstances(None, false, true);
	return Balls;
}

void USDShadowBreath::FindEyes()
{
	const USkeletalMesh* Model = Body->GetSkeletalMeshAsset();
	Head = TEXT("head");
	const int32 HeadBone = Model ? Model->GetRefSkeleton().FindBoneIndex(Head) : INDEX_NONE;
	if (HeadBone == INDEX_NONE)
	{
		Head = NAME_None;
		return;
	}
	// (as it stands at rest: X to its left, Y ahead, Z up)
	const FReferenceSkeleton& Bones = Model->GetRefSkeleton();
	const auto Rest = [&Bones](int32 Bone) { return FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Bone); };
	const FTransform AtHead = Rest(HeadBone);
	const TCHAR* const Sides[] = {TEXT("L_"), TEXT("R_")};
	for (int32 i = 0; i < 2; ++i)
	{
		const int32 Upper = Bones.FindBoneIndex(*(FString(Sides[i]) + TEXT("eye_lid_upper_mid")));
		const int32 Lower = Bones.FindBoneIndex(*(FString(Sides[i]) + TEXT("eye_lid_lower_mid")));
		const FVector At = Upper != INDEX_NONE && Lower != INDEX_NONE
			? 0.5 * (Rest(Upper).GetLocation() + Rest(Lower).GetLocation()) + FVector(0.0, 0.6, 0.0)
			: AtHead.GetLocation() + FVector(i == 0 ? 4.2 : -4.2, 11.0, 8.5);
		Eyes[i] = AtHead.InverseTransformPosition(At);
	}
}

void USDShadowBreath::Show(bool bInAlive, bool bInHidden)
{
	bAlive = bInAlive;
	bHidden = bInHidden;
}

void USDShadowBreath::ShowInLight(float Left)
{
	for (UMaterialInstanceDynamic* Look : {DarkLook.Get(), RedLook.Get(), OutlineLook.Get()})
	{
		if (Look)
		{
			Look->SetScalarParameterValue(TEXT("Left"), Left);
		}
	}
}

USDShadowBreath::FPuff& USDShadowBreath::NextOf(FCloud& Cloud)
{
	Cloud.Next = (Cloud.Next + 1) % Cloud.Puffs.Num();
	return Cloud.Puffs[Cloud.Next];
}

void USDShadowBreath::Move(FCloud& Cloud, float Seconds)
{
	for (FPuff& P : Cloud.Puffs)
	{
		P.Age += Seconds;
		P.At += P.Speed * Seconds;
		P.Speed.X *= FMath::Exp(-1.5 * Seconds);
	}
}

void USDShadowBreath::Smoke(float Seconds)
{
	Move(DarkCloud, Seconds);
	DarkCloud.Due += bHidden || Limbs.IsEmpty() ? 0.f : Seconds * kEvery;
	for (; DarkCloud.Due >= 1.f; DarkCloud.Due -= 1.f)
	{
		const TPair<FName, FName>& Limb = Limbs[FMath::RandHelper(Limbs.Num())];
		const double Round = FMath::FRandRange(0.0, 2.0 * PI);   // (as one sees it: off the edge of the body, and behind it)
		FPuff& P = NextOf(DarkCloud);
		P.At = FMath::Lerp(Body->GetBoneLocation(Limb.Key), Body->GetBoneLocation(Limb.Value), FMath::FRand()) + kAround * FMath::FRandRange(0.6, 1.2) * FVector(FMath::Cos(Round), -0.8, FMath::Sin(Round));
		P.Speed = FVector(FMath::FRandRange(-10.f, 10.f), FMath::FRandRange(-6.f, 6.f), kRise * FMath::FRandRange(0.6f, 1.4f));
		P.Age = 0.f;
		P.Life = FMath::FRandRange(1.f, 1.7f);
		P.Size = FMath::FRandRange(10.f, 16.f);
		P.Grown = P.Size + FMath::FRandRange(14.f, 26.f);
		P.Thick = kThick;
		P.Lit = kSmokeLit;
		if (FMath::FRand() < kAsh)
		{
			P.Speed = FVector(FMath::FRandRange(-26.f, 26.f), 0.0, P.Speed.Z * 0.9);
			P.Size = P.Grown = FMath::FRandRange(0.7f, 1.6f);
			P.Thick = 1.6f;
			P.Lit = kAshLit;
		}
	}
}

void USDShadowBreath::Draw(UInstancedStaticMeshComponent& Balls, const FCloud& Cloud) const
{
	for (int32 i = 0; i < Cloud.Puffs.Num(); ++i)
	{
		const FPuff& P = Cloud.Puffs[i];
		const float U = P.Age < P.Life ? P.Age / P.Life : 1.f;
		const double Size = U < 1.f ? FMath::Lerp(P.Size, P.Grown, U) / kBall : 0.0;
		Balls.UpdateInstanceTransform(i, FTransform(FQuat::Identity, P.At, FVector(Size, Size, Size * 1.4)), true, false, true);
		// (it comes quickly and goes slowly)
		Balls.SetCustomDataValue(i, 0, P.Thick * FMath::Min(1.f, U * 6.f) * (1.f - U * U), false);
		Balls.SetCustomDataValue(i, 1, P.Lit, false);
	}
	Balls.MarkRenderStateDirty();
}

void USDShadowBreath::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Body.IsValid() && OutlineLook)
	{
		OutlineLook->SetVectorParameterValue(TEXT("Body"), FLinearColor(Body->Bounds.Origin));
	}
	if (!Body.IsValid() || !Dark || !Red)
	{
		return;
	}
	Smoke(DeltaTime);
	Draw(*Dark, DarkCloud);
	if (Head.IsNone())
	{
		return;
	}
	Alive = FMath::Clamp(Alive + (bAlive ? DeltaTime : -DeltaTime) / kGoesOut, 0.f, 1.f);
	const FTransform At = Body->GetSocketTransform(Head);
	const float Beat = 0.92f + 0.08f * FMath::Sin(float(GetWorld()->GetTimeSeconds()) * 7.f);
	const APlayerController* Eye = GetWorld()->GetFirstPlayerController();
	const double Off = Eye && Eye->PlayerCameraManager ? FVector::Dist(Eye->PlayerCameraManager->GetCameraLocation(), At.GetLocation()) : kFar;
	const double Far = FMath::Clamp((Off - kNear) / (kFar - kNear), 0.0, 1.0);
	const double Halo = FMath::Lerp(kHaloNear, kHaloFar, Far);
	const float HaloLight = FMath::Lerp(kHaloLightNear, kHaloLightFar, float(Far));
	for (int32 i = 0; i < kSteady; ++i)
	{
		const bool bCore = i < 2;
		// (nothing left of the head: it was cut off, and its bone is drawn as small as a point)
		const double Size = bHidden || At.GetScale3D().GetAbsMax() < 0.1 ? 0.0 : (bCore ? kCore : Halo) / kBall;
		Red->UpdateInstanceTransform(i, FTransform(FQuat::Identity, At.TransformPosition(Eyes[i % 2]), FVector(Size, Size, Size * (bCore ? 0.42 : 0.7))), true, false, true);
		Red->SetCustomDataValue(i, 0, (bCore ? kCoreLight : HaloLight) * Alive * Beat, false);
	}
	Red->MarkRenderStateDirty();
}
