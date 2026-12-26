#include "SDSwingTrail.h"

#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

USDSwingTrail::USDSwingTrail(const FObjectInitializer& Init)
	: Super(Init)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;   // the bodies' poses are done by then
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	bUseAsyncCooking = true;
}

void USDSwingTrail::Follow(USceneComponent* Held, FName Bone, const FVector& Inner, const FVector& Outer, UMaterialInterface* Band, const FLinearColor& Colour)
{
	Source = Held;
	SourceBone = Bone;
	InnerAt = Inner;
	OuterAt = Outer;
	if (UMaterialInstanceDynamic* Light = Band ? UMaterialInstanceDynamic::Create(Band, this) : nullptr)
	{
		Light->SetVectorParameterValue(TEXT("Color"), Colour);
		Light->SetScalarParameterValue(TEXT("Strength"), kStrength);
		SetMaterial(0, Light);
	}
	if (Held)
	{
		AddTickPrerequisiteComponent(Held);
	}
}

void USDSwingTrail::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Source || DeltaTime <= 0.f)
	{
		return;
	}
	for (FPlace& P : Places)
	{
		P.Age += DeltaTime;
	}
	const FTransform At = Source->GetSocketTransform(SourceBone);
	FPlace Now;
	Now.Inner = At.TransformPosition(InnerAt);
	Now.Outer = At.TransformPosition(OuterAt);
	if (!Places.IsEmpty())
	{
		const float Moved = float(FVector::Dist(Now.Outer, Places[0].Outer));
		if (Moved > kJump && !bSwinging)
		{
			Places.Reset();
		}
		else if (bSwinging && Source->IsVisible())
		{
			const float Speed = Moved / DeltaTime;
			Now.Light = FMath::Max(kFloor * FMath::SmoothStep(kStill, 4.f * kStill, Speed), FMath::SmoothStep(kSlow, kFast, Speed));   // (a long move's slow end keeps its light)
		}
	}
	Places.Insert(Now, 0);
	// (one older than its life is kept: the band's end slides towards it)
	while (Places.Num() > 2 && Places[Places.Num() - 2].Age > kLife)
	{
		Places.Pop(EAllowShrinking::No);
	}
	Draw();
}

double USDSwingTrail::RibbonSide(const FVector& Eye) const
{
	const FVector Across = FVector::CrossProduct(Places[1].Outer - Places[0].Outer, Places[0].Outer - Eye);
	return FVector::DotProduct(Across, Places[0].Outer - GetOwner()->GetActorLocation()) < 0.0 ? -1.0 : 1.0;
}

void USDSwingTrail::Draw()
{
	const bool bAny = Places.ContainsByPredicate([](const FPlace& P) { return P.Light > 0.01f && P.Age < kLife; });
	if (!bAny || Places.Num() < 2)
	{
		if (bDrawn)
		{
			ClearMeshSection(0);
			bDrawn = false;
		}
		return;
	}
	TArray<FVector> Points;
	TArray<int32> Triangles;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colours;
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Eye = Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
	const double Side = Ribbon > 0.f ? RibbonSide(Eye) : 1.0;
	const auto Place = [this](int32 i) -> const FPlace& { return Places[FMath::Clamp(i, 0, Places.Num() - 1)]; };
	for (int32 i = 0; i + 1 < Places.Num(); ++i)
	{
		for (int32 k = 0; k < kSmooth + (i + 2 == Places.Num() ? 1 : 0); ++k)
		{
			// on a smooth curve through the places (Catmull-Rom)
			const double T = double(k) / kSmooth;
			const FPlace &A = Place(i - 1), &B = Place(i), &C = Place(i + 1), &D = Place(i + 2);
			const auto Curve = [T](const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3)
			{
				return 0.5 * (2.0 * P1 + (P2 - P0) * T + (2.0 * P0 - 5.0 * P1 + 4.0 * P2 - P3) * T * T + (3.0 * P1 - P0 - 3.0 * P2 + P3) * T * T * T);
			};
			const float Age = FMath::Lerp(B.Age, C.Age, float(T)) / kLife;
			const float Light = FMath::Lerp(B.Light, C.Light, float(T));
			const FVector Outer = Curve(A.Outer, B.Outer, C.Outer, D.Outer);
			if (Ribbon > 0.f)
			{
				// (the way it goes here: from one place towards the one after the next, so the ribbon turns smoothly)
				const FVector Way = FMath::Lerp(C.Outer - A.Outer, D.Outer - B.Outer, T);
				const FVector Half = FVector::CrossProduct(Way, Outer - Eye).GetSafeNormal() * Side * 0.5 * Ribbon * (1.0 - 0.6 * FMath::Min(Age, 1.f));
				Points.Add(Outer - Half);
				Points.Add(Outer + Half);
			}
			else
			{
				Points.Add(Curve(A.Inner, B.Inner, C.Inner, D.Inner));
				Points.Add(Outer);
			}
			UVs.Add(FVector2D(FMath::Min(Age, 1.f), 0.0));
			UVs.Add(FVector2D(FMath::Min(Age, 1.f), 1.0));
			Colours.Add(FLinearColor(Light, Light, Light, Light));
			Colours.Add(FLinearColor(Light, Light, Light, Light));
			if (Points.Num() >= 4)
			{
				const int32 N = Points.Num() - 4;
				Triangles.Append({N, N + 1, N + 2, N + 2, N + 1, N + 3});
			}
		}
	}
	CreateMeshSection_LinearColor(0, Points, Triangles, TArray<FVector>(), UVs, Colours, TArray<FProcMeshTangent>(), false);
	bDrawn = true;
}
