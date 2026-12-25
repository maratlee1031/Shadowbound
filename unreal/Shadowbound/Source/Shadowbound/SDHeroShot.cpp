#include "SDHeroShot.h"

#include "Components/SkeletalMeshComponent.h"
#include "SDFighterActor.h"

namespace
{
	constexpr float kLens = 34.f;
	// the camera, from .. to: cm away, degrees round to our side of straight in front, cm up
	constexpr double kAwayFrom = 330.0, kAwayTo = 215.0;
	constexpr double kRoundFrom = 56.0, kRoundTo = 30.0;
	constexpr double kLow = 70.0;
	constexpr double kAimUp = 42.0;      // it looks this far over the hips
	constexpr double kTowardsUs = 30.0;  // degrees its hard light comes round to our side: more of the face shows
	constexpr double kRoll = 4.0;
}

FVector FSDHeroShot::AimOf(const ASDFighterActor& Body)
{
	const bool bHips = Body.Mesh->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE;
	return (bHips ? Body.Mesh->GetBoneLocation(TEXT("pelvis")) : Body.GetActorLocation() + FVector(0.0, 0.0, 100.0)) + FVector(0.0, 0.0, kAimUp);
}

FVector FSDHeroShot::Out(double Facing, double In)
{
	const double Round = FMath::DegreesToRadians(FMath::Lerp(kRoundFrom, kRoundTo, In));
	return FVector(Facing * FMath::Cos(Round), FMath::Sin(Round), 0.0);
}

void FSDHeroShot::Frame(const FVector& Aim, double Facing, double In, FVector& Loc, FRotator& Rot, float& Fov)
{
	Loc = Aim + Out(Facing, In) * FMath::Lerp(kAwayFrom, kAwayTo, In);
	Loc.Z = kLow;   // low, looking up at it
	Rot = (Aim - Loc).Rotation();
	Rot.Roll = Facing * -kRoll;
	Fov = kLens;
}

void FSDHeroShot::Lit(FSDFaceLight& Light, const ASDFighterActor& Body, double Facing, double In, float Strength, float Key, float Rim)
{
	// half of it lit, from the far side: the half to the camera in the dark, edged in its own colour
	Light.Aim(Body.Mesh->GetBoneLocation(TEXT("head")), Out(Facing, In).Rotation().Yaw + Facing * kTowardsUs, -Facing);
	Light.SetStrength(Strength * Key * kKey, Strength * Rim * kRim);
}
