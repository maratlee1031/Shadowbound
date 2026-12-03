#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;

// A character shown in a menu (title, select, result): stands in its fighting stance, plays its taunt
// on cue and can walk to a new spot. Unlike the fight's fighter it is not driven by the fight core;
// it just plays clips. The taunt of each character is in data/showcase.json.
UCLASS()
class ASDShowcaseFighter : public AActor
{
	GENERATED_BODY()

public:
	ASDShowcaseFighter();
	virtual void Tick(float DeltaSeconds) override;

	// shows `Info`'s model in `Tint`, facing right (or left), turned `TurnToCamera` degrees towards the camera
	void SetCharacter(const FSDCharacterInfo& Info, const FLinearColor& Tint, bool bFaceRight, float TurnToCamera = 0.f);
	const FString& GetCharacterId() const { return CharacterId; }
	// paints the model and its props flat black: a silhouette against a bright backdrop
	void MakeSilhouette();
	// a flat colour material that works on characters as well as on blocks (the floor under a silhouette)
	static UMaterialInstanceDynamic* MakeFlatMaterial(UObject* Outer, const FLinearColor& Color);

	void PlayIdle();
	// plays the taunt once, then the stance again; returns how long the taunt takes (0 if it has none)
	float PlayTaunt();
	bool IsTaunting() const { return TauntLeft > 0.f; }

	// walks (glides) to `Target` over `Seconds`
	void MoveTo(const FVector& Target, float Seconds);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Mesh;

private:
	UAnimSequence* FindClip(const FString& Name) const;
	static FString TauntOf(const FString& CharacterId);

	FString CharacterId;
	FString IdleClip;
	TMap<FString, FString> ClipPaths;   // clip name -> object path, anywhere under the character's anim folder
	float TauntLeft = 0.f;

	FVector MoveFrom = FVector::ZeroVector;
	FVector MoveTarget = FVector::ZeroVector;
	float MoveTime = 0.f;
	float MoveTotal = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Props;
};
