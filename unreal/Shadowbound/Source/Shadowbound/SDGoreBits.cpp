#include "SDGoreBits.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SDBlood.h"
#include "SDFateStage.h"
#include "SDPreload.h"

namespace
{
	const TCHAR* const kFlesh = TEXT("/Game/SD/Materials/M_Flesh.M_Flesh");
	const TCHAR* const kRound = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	constexpr double kFall = 980.0;       // cm/s2
	constexpr double kBounce = 0.18;
	constexpr double kRub = 0.45;         // of its way along the floor, left after it touches it
	constexpr double kStill = 25.0;       // cm/s: slower than this it stays where it is
	constexpr double kBoneShare = 0.3;
	constexpr float kLumps = 0.62f;
}

ASDGoreBits::ASDGoreBits()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Tags.AddUnique(USDFateStage::KeepTag);
}

void ASDGoreBits::WantAll(FSDPreload& Preload)
{
	Preload.Want(kFlesh);
}

UStaticMeshComponent* ASDGoreBits::Face(AActor& Of, ELook Look, float Lumps)
{
	UStaticMesh* Round = LoadObject<UStaticMesh>(nullptr, kRound);
	UMaterialInterface* Flesh = LoadObject<UMaterialInterface>(nullptr, kFlesh);
	if (!Round || !Flesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Out = NewObject<UStaticMeshComponent>(&Of);
	Out->SetupAttachment(Of.GetRootComponent());
	Out->SetMobility(EComponentMobility::Movable);
	Out->SetStaticMesh(Round);
	UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Flesh, &Of);
	Own->SetScalarParameterValue(TEXT("Kind"), float(Look));
	Own->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 20.f));
	Own->SetScalarParameterValue(TEXT("Lumps"), Lumps);
	Out->SetMaterial(0, Own);
	Out->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Out->SetLightingChannels(true, true, true);   // (whatever lights the fighters lights it too)
	Out->RegisterComponent();
	return Out;
}

void ASDGoreBits::Burst(const FVector& At, const FVector& Way, double Wide, int32 Count, double Biggest)
{
	const double Fast = Way.Size();
	for (int32 i = 0; i < Count; ++i)
	{
		const bool bBone = FMath::FRand() < kBoneShare;
		FPiece& One = Pieces.AddDefaulted_GetRef();
		// (few big ones, many small)
		const double Big = Biggest * FMath::Lerp(0.25, 1.0, FMath::Square(FMath::FRand()));
		One.Size = bBone ? FVector(Big * 0.9, Big * 0.6, Big * 0.16) : FVector(Big, Big * FMath::FRandRange(0.35, 0.65), Big * FMath::FRandRange(0.18, 0.42));
		One.Mesh = Face(*this, bBone ? ELook::Bone : ELook::Piece, float(One.Size.GetMin()) * kLumps);
		One.P = At + FMath::VRand() * 5.0;
		One.V = (Way.GetSafeNormal(1e-4, FVector::UpVector) + FMath::VRand() * Wide).GetSafeNormal() * Fast * FMath::FRandRange(0.35, 1.0);
		One.Spin = FMath::VRand() * FMath::FRandRange(4.0, 16.0);
		One.Turned = FQuat(FMath::VRand(), FMath::FRandRange(0.0, 6.0));
	}
	Advance(0.0);
}

void ASDGoreBits::Advance(double Seconds)
{
	ASDBlood* Blood = ASDBlood::In(GetWorld());
	for (FPiece& One : Pieces)
	{
		if (One.bLies || !One.Mesh.IsValid())
		{
			continue;
		}
		One.V.Z -= kFall * Seconds;
		One.P += One.V * Seconds;
		const double Low = One.Size.GetMin();
		if (One.P.Z < Low)
		{
			One.P.Z = Low;
			if (One.V.Z < -90.0 && Blood)
			{
				Blood->Splash(FVector(One.P.X, One.P.Y, 1.0), FVector(One.V.X, One.V.Y, 160.0), 90.0, 0.8, 3);
			}
			One.V = FVector(One.V.X * kRub, One.V.Y * kRub, FMath::Abs(One.V.Z) * kBounce);
			One.Spin *= 0.4;
			if (One.V.Size() < kStill)
			{
				// it comes to lie on its flat side
				One.bLies = true;
				One.Turned = FQuat(FVector::UpVector, One.Turned.Rotator().Yaw);
			}
		}
		const double Turns = One.Spin.Size() * Seconds;
		if (!One.bLies && Turns > 1e-6)
		{
			One.Turned = FQuat(One.Spin.GetSafeNormal(), Turns) * One.Turned;
			One.Turned.Normalize();
		}
		One.Mesh->SetWorldTransform(FTransform(One.Turned, One.P, One.Size * 2.0 / 100.0));
	}
}
