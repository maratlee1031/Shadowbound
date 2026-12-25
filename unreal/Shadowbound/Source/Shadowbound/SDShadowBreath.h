#pragma once

#include "Components/ActorComponent.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "SDShadowBreath.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;

// What a shadow gives off (ASDFighterActor::TurnIntoShadow): a little black smoke and a few specks of ash that rise from
// its arms, its back and its legs, and the red light in its eyes.
UCLASS()
class USDShadowBreath : public UActorComponent
{
	GENERATED_BODY()

public:
	USDShadowBreath();

	void Begin(USkeletalMeshComponent* InBody);
	// the look of its outline (M_ShadowSoft), told where in the world the body is
	void Outline(UMaterialInstanceDynamic* Look) { OutlineLook = Look; }
	// bAlive: the light of its eyes goes out with it
	void Show(bool bInAlive, bool bInHidden);
	// how much of the stage's light the camera leaves in the picture (ASDFighterActor::ShowInLight)
	void ShowInLight(float Left);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FPuff
	{
		FVector At = FVector::ZeroVector, Speed = FVector::ZeroVector;
		float Age = 1.f, Life = 0.f;   // (Age past Life: free)
		float Size = 0.f, Grown = 0.f, Thick = 0.f, Lit = 0.f;
	};
	// soft balls drawn at once
	struct FCloud
	{
		TArray<FPuff> Puffs;
		float Due = 0.f;    // how many are still to come out
		int32 Next = 0;
	};
	UInstancedStaticMeshComponent* MakeCloud(const TCHAR* Material, int32 Count, int32 Order, TObjectPtr<UMaterialInstanceDynamic>& Look);
	void Draw(UInstancedStaticMeshComponent& Balls, const FCloud& Cloud) const;
	static void Move(FCloud& Cloud, float Seconds);
	static FPuff& NextOf(FCloud& Cloud);
	void Smoke(float Seconds);
	// where its eyes are, on its head (a model without eyelids to go by, a helmet: where they would be)
	void FindEyes();

	TWeakObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Dark;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Red;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DarkLook;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RedLook;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OutlineLook;
	FCloud DarkCloud;
	TArray<TPair<FName, FName>> Limbs;   // the smoke comes from between these bones
	FName Head;
	FVector Eyes[2] = {FVector::ZeroVector, FVector::ZeroVector};   // in the head's space
	float Alive = 1.f;
	bool bAlive = true, bHidden = false;
};
