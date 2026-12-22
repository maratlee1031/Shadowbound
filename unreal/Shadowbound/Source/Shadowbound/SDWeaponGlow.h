#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SDWeaponGlow.generated.h"

class UMaterialInterface;
class USDSwingTrail;
class USkeletalMeshComponent;
class UMeshComponent;

// A fighter's light, in its own colour (data/showcase.json "glow"): a faint one its weapons always have, and the
// band a swing leaves behind (USDSwingTrail). Bare-handed fighters have no light of their own, only the band
// behind a punch or a kick. Only for show: it changes nothing in the fight.
UCLASS()
class USDWeaponGlow : public UActorComponent
{
	GENERATED_BODY()

public:
	// lights `Blades`, or gives the fists and feet of `Body` their bands when there are none
	void Light(USkeletalMeshComponent* Body, const TArray<TObjectPtr<UMeshComponent>>& Blades, const FLinearColor& Colour);
	// whether the fighter is swinging (its attack winds up or strikes)
	void SetSwinging(bool bNow);
	// on the black stage a weapon has no light of its own: there it would hide the metal and its shading
	void SetLit(bool bOn);

private:
	static constexpr float kFaint = 0.22f;        // the light a weapon always has
	static constexpr float kFistBand = 32.f;      // cm across the band behind a fist ...
	static constexpr float kFootBand = 38.f;      // ... and behind a foot
	static constexpr float kBandFrom = 0.35f;     // a weapon's band starts this far from the hand to the tip

	void LightBlade(UMeshComponent* Blade, const FLinearColor& Colour);
	void BandFist(USkeletalMeshComponent* Body, const TCHAR* Side, const FLinearColor& Colour);
	void BandFoot(USkeletalMeshComponent* Body, const TCHAR* Side, const FLinearColor& Colour);
	USDSwingTrail* AddTrail(USceneComponent* Held, FName Bone, const FVector& Inner, const FVector& Outer, const FLinearColor& Colour);
	class UMaterialInstanceDynamic* Glow(const FLinearColor& Colour);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USDSwingTrail>> Trails;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMeshComponent>> Glowing;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> Glows;
};
