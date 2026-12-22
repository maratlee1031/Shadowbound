#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "SDClosedFist.h"
#include "SDRetargetLook.generated.h"

class UIKRetargeter;
class USkeletalMeshComponent;

// A character model made on other bones (the UE5 mannequin's) shown in place of the body that plays the fight's
// clips (on the UE4 mannequin's bones). That body goes on as before, every system reading its bones, only unseen;
// the model rides on it and takes its pose through an IK retargeter every frame, after the body has been posed.
UCLASS(Transient)
class USDRetargetAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UPROPERTY(Transient)
	TObjectPtr<UIKRetargeter> Retargeter;

	// the hands that hold something: their fingers close round it
	void CloseFist(const FString& Side) { Fists.Emplace(Side); }
	const TArray<FSDClosedFist>& ClosedFists() const { return Fists; }

	// Shows the model at `ModelPath` in place of `Body`, posed through the retargeter at `RetargeterPath`: a
	// component of its own on `Body`, which is no longer drawn. Returns it (nullptr: no model, `Body` shows itself).
	static USkeletalMeshComponent* Dress(USkeletalMeshComponent* Body, const FString& ModelPath, const FString& RetargeterPath);
	// Takes the model off again: `Body` is drawn itself
	static void Undress(USkeletalMeshComponent* Body, TObjectPtr<USkeletalMeshComponent>& Look);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;

private:
	TArray<FSDClosedFist> Fists;
};
