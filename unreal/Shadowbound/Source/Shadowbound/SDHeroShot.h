#pragma once

#include "CoreMinimal.h"
#include "SDFaceLight.h"

class ASDFighterActor;

// The shot of one fighter alone: from low before it, looking up, hips to head in the picture, its face lit hard from the
// far side and its edge in its own colour, the stage dark behind. The match's opening (USDIntroShot) shows both so, and
// the winner is shown so (USDWinShot).
struct FSDHeroShot
{
	// what the camera looks at on this body
	static FVector AimOf(const ASDFighterActor& Body);
	// In: 0 as the shot begins, 1 when it has come close. Facing: the fighter's (+1: right)
	static void Frame(const FVector& Aim, double Facing, double In, FVector& Loc, FRotator& Rot, float& Fov);
	static void Lit(FSDFaceLight& Light, const ASDFighterActor& Body, double Facing, double In, float Strength, float Key = 1.f, float Rim = 1.f);

	static constexpr float kDim = 0.2f;          // the stage behind, darker (times its colour)
	static constexpr float kKey = 11.f, kRim = 9.f;   // cd

private:
	// from the fighter to the camera, level
	static FVector Out(double Facing, double In);
};
