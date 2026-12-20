#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.generated.h"

class UAnimSequence;

class UMaterialInstanceDynamic;
class USkeletalMeshComponent;

// A character shown in a menu (title, select, result): stands in its fighting stance, plays its taunt
// or any other clip on cue and can walk to a new spot. Unlike the fight's fighter it is not driven by the fight core;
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
	// where the clips a screen may show `Info` in are (its stance, its taunt, its idles), to be had ready (FSDPreload)
	static TArray<FString> ClipsOf(const FSDCharacterInfo& Info);
	// lit by the stage's lights (lighting channel 0), by its own (channel 1), or both; after SetCharacter
	void SetLitBy(bool bStage, bool bOwn);
	// paints the model and its props flat black: a silhouette against a bright backdrop
	void MakeSilhouette();

	// a flat colour material that works on characters as well as on blocks (the floor under a silhouette)
	static UMaterialInstanceDynamic* MakeFlatMaterial(UObject* Outer, const FLinearColor& Color);

	// a line of text about a character from data/showcase.json ("taunt": its clip when chosen, "intro": a
	// sentence about it for the menus); empty when there is none
	static FString TextOf(const FString& CharacterId, const FString& Field);
	// ... a number ("closeUpLift": cm the select screen's close-up sits higher on this one, for a hat or a bowed head)
	static double NumberOf(const FString& CharacterId, const FString& Field, double Default = 0.0);

	// faces right (or left: the mirror image), turned `TurnToCamera` degrees towards the camera
	void SetFacing(bool bFaceRight, float TurnToCamera = 0.f);

	// how fast its clips play (1: as made; less: slow motion); clip lengths returned below are in real seconds
	void SetSpeed(float InSpeed) { Speed = FMath::Max(InSpeed, 0.05f); }

	void PlayIdle();
	// drawn at its best, as the menus film it up close: its finest LOD always (its textures' sizes are the
	// camera's to ask for: ASDSelectGameMode tells the texture streamer where its close-up cameras are)
	void ShowAtBest();
	// which way its face looks, flat on the floor, as seen (a mirror image looks the mirrored way); zero for
	// a body without a head bone. A fighting stance stands side-on and turns its head, each its own way
	FVector FaceFacing() const;
	// where its head is as shown (the first bone with "head" in its name, on the model drawn: a model posed from a
	// hidden body is bigger or smaller than that body), or a guess at it
	FVector HeadLocation() const;
	// stands in its idle (as PlayIdle) with its head turned `Degrees` aside (a yaw: positive clockwise from above), for a still
	// shot; any clip played afterwards ends it
	void StandLookingAside(float Degrees);
	// plays the taunt once, then the stance again; returns how long the taunt takes (0 if it has none)
	float PlayTaunt();
	// plays a clip once from `From` seconds in, then the stance again; returns how long it plays (0 if it has none)
	float PlayClip(const FString& Name, float From = 0.f);
	// stops in a clip's pose `At` seconds in (a raised guard) until the next clip
	void HoldPose(const FString& Name, float At);
	bool IsTaunting() const { return TauntLeft > 0.f; }

	// walks (glides) to `Target` over `Seconds`
	void MoveTo(const FVector& Target, float Seconds);

	// the body that plays the clips ...
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Mesh;
	// ... and the model shown for it, when that is another (FSDCharacterInfo::ModelPath)
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Look;
	USkeletalMeshComponent* Shown() const { return Look ? Look.Get() : Mesh.Get(); }

private:
	UAnimSequence* FindClip(const FString& Name) const;

	FString CharacterId;
	FString IdleClip;
	float BodyScale = 1.f;   // the character's model size (FSDCharacterInfo::Scale)
	TMap<FString, FString> ClipPaths;   // clip name -> object path, anywhere under the character's anim folder
	float TauntLeft = 0.f;
	float Speed = 1.f;
	float CalmLength = 0.f;   // the calm idle's length while it breathes (0: not breathing)
	float CalmTime = 0.f;

	FVector MoveFrom = FVector::ZeroVector;
	FVector MoveTarget = FVector::ZeroVector;
	float MoveTime = 0.f;
	float MoveTotal = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMeshComponent>> Props;
};
