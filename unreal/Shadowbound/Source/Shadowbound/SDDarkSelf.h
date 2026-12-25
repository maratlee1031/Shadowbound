#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SDDarkSelf.generated.h"

class UMaterialInstanceDynamic;
class UMeshComponent;
class UPostProcessComponent;
class USkeletalMeshComponent;

// Makes its owner somebody's shadow, in the films and in the fights: the same figure with every line of what it wears, its
// colour gone and nearly all its light, and a face that is black and nothing else. The figure keeps its own materials: it
// is marked in the custom stencil, and M_DarkSelf (Tools/make_dark_self.py) darkens over the picture what is marked.
UCLASS()
class USDDarkSelf : public UActorComponent
{
	GENERATED_BODY()

public:
	USDDarkSelf();
	// Body: whose head it is; Keep: a part that stays as it is (the guard's shield of light)
	void Begin(USkeletalMeshComponent* InBody, const UMeshComponent* Keep = nullptr);
	// marks what the owner wears by now (again after a part has been added)
	void Mark();
	// how much the whole picture is darkened after this (a film's lens and its stage): it is as black under any of them
	void UnderTint(float Tint);
	// how bright the place is, 0 to 1: the lighter it is all round, the more of it is seen, or it is a hole in the picture
	void InLight(float Share);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	FVector HeadMiddle() const;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> Over;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Look;
	TWeakObjectPtr<const UMeshComponent> Kept;
	FName Head;
	FVector FromBone = FVector::ZeroVector;   // the head's middle, as the head's bone sees it
};
