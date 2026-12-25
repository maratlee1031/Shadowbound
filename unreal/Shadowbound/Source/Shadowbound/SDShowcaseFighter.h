#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDCoreIncludes.h"
#include "SDGameInstance.h"
#include "SDHandGrip.h"
#include "SDWeaponPlay.h"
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
	// (More: another one of its folder, by name)
	static TArray<FString> ClipsOf(const FSDCharacterInfo& Info, const FString& More = FString());
	// lit by the stage's lights (lighting channel 0), by its own (channel 1), or both; after SetCharacter
	void SetLitBy(bool bStage, bool bOwn, bool bSecond = false);
	// paints the model and its props flat black: a silhouette against a bright backdrop
	void MakeSilhouette();
	// all of it black with a cold edge, as a shadow is in the fight (ASDFighterActor::TurnIntoShadow); after SetLitBy
	void TurnIntoShadow();
	// somebody's shadow as the story has it: itself, with all its lines, nearly black and without a face (USDDarkSelf)
	void BecomeDarkSelf();
	// a shadow with next to no light on its edge: a black shape, for a film
	void DimShadow();
	// a shadow as a lamp throws it: flat on the floor from its Feet on, Away from the lamp, `Length` times as long as the
	// body is high; Rise: 0 all of it on the floor, then it comes up, its head first, 1 upright. Black, without a line in it
	void LieAsShadow(const FVector& Feet, const FVector2D& Away, float Length, float Rise);
	// a shadow with red light in its eyes and a little smoke about it, as in the fight; Left: how much of the stage's light
	// the camera leaves in the picture
	void Breathe(float Left);
	// from now on its face can speak (SetFace): called after SetCharacter, before any clip
	void LetSpeak();
	// its sword stays in the scabbard on its hip (if it has one), its hands are free: before LetSpeak
	void PutAway();
	void SetFace(const sd::story::Speech::Face& Now);
	// how far a borrowed body bends its joints as the clip does (USDRetargetAnimInstance::ByAngles)
	void PoseByAngles(float Share);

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
	// plays a clip once from `From` seconds in, then the stance again; returns how long it plays (0 if it has none).
	// bLoop: over and over instead
	float PlayClip(const FString& Name, float From = 0.f, bool bLoop = false);
	// how fast a walk goes: cm a second its root travels (0: it walks on the spot)
	double ClipPace(const FString& Name) const;
	// how many seconds it lasts
	double ClipLength(const FString& Name) const;
	// its bones as its clip has them now, not only at the next picture
	void PoseNow();
	// its textures at their sharpest for so long, seen or not: a cut to its face shows no blurred first picture
	void WantSharp(float Seconds);
	// stops in a clip's pose `At` seconds in (a raised guard) until the next clip
	void HoldPose(const FString& Name, float At);
	void SettleCloth();   // put somewhere else at once: its loose clothes go with it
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
	// on the body, from its beginning, as fast as made
	void Run(UAnimSequence* Clip, bool bLoop);

	FString CharacterId;
	FString IdleClip;
	FString HeldIn;          // the hands that hold something ("r", "lr") ...
	FSDHandGrip Grip;        // ... and the grip, when it is held in both
	// a sword that has a scabbard of its own: drawn, held or put away as the clip has it (FSDWeaponPlay)
	FSDSaya Saya;
	TWeakObjectPtr<class UMeshComponent> Sword;
	FName SwordHand;
	FTransform SwordHeld, SwordFist;
	bool bSheathed = false, bPutAway = false;
	void HandleSword();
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
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Lying;
	UPROPERTY(Transient)
	TObjectPtr<class USDShadowBreath> Breath;
};
