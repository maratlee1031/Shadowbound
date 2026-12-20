#pragma once

#include "Components/ActorComponent.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "SDBoostAura.generated.h"

class UMaterialInstanceDynamic;
class USkeletalMeshComponent;

// The boost's light: bright lines along a body's outline that drift off it and waver, the body itself left in its own
// colours. Made of a few copies of the body, each a little further out, of which only the rim is drawn (M_BoostAura,
// Tools/make_aura_material.py). The copies follow the body's pose, its cloth as well.
UCLASS()
class USDBoostAura : public UActorComponent
{
	GENERATED_BODY()

public:
	// Stencil: this body's own mark (one for each fighter): the light is drawn everywhere but over it
	void Begin(USkeletalMeshComponent* Body, const FLinearColor& Colour, int32 Stencil);
	// how strong it is now (0: gone)
	void SetStrength(float Strength);

private:
	TWeakObjectPtr<USkeletalMeshComponent> Wearer;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Shells;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;
};
