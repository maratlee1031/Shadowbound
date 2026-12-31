#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "GameFramework/Actor.h"
#include "SDHandGrip.h"
#include "SDWeaponPlay.h"
#include "SDFighterActor.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UAnimSequence;
class USDWeaponGlow;
namespace sd::fight { class Fighter; }

// Shows one fighter of the fight core: puts the mesh where the core says the fighter stands, turns
// it the way it faces, and poses it with the core's clip and clip time.
UCLASS()
class ASDFighterActor : public AActor
{
	GENERATED_BODY()

public:
	ASDFighterActor();

	// `AnimFolder` is where the fighter's clips live (e.g. /Game/Unleashed_Boxer/Animation/)
	// `InBodyScale`: the model drawn this much bigger or smaller (the fight itself ignores it)
	void Setup(const FString& InAnimFolder, const FString& MeshPath, const FLinearColor& Tint, double InBodyScale = 1.0);
	// the model's loose cloth (a coat) swings by itself, or keeps to the body's bones (as it does from the start)
	void SwingCloth(bool bSwing);
	// the same for any character's mesh (the menus' showcase too). It only sways: a coat is held near where the bones
	// have it, however the body is thrown about, so it can never fly up over the head
	static void LetClothSwing(USkeletalMeshComponent& Body, bool bSwing);
	// after Setup: shows the model at `ModelPath` (on other bones) in place of the mesh, which plays on unseen, posed
	// from it through the IK retargeter at `RetargeterPath` (data/kombat.json "model"). Empty: the mesh shows itself
	void ShowModel(const FString& ModelPath, const FString& RetargeterPath);
	// one more folder to find clips in by name, sub-folders too (a pack keeps them in Punches/, Damages/, ...);
	// a name found before stays with its first clip. After Setup, for clips of another fighter's
	void FindClipsIn(const FString& Folder);
	// shows `Clip` at `Time` directly (the clip preview mode), blending when `Serial` changes
	void ShowClip(const FString& ClipName, float Time, uint32 Serial);
	float ClipLength(const FString& ClipName);
	// an animated weapon (a whip with bones of its own), moving with the body: whenever the body shows a
	// clip, the weapon shows the clip named with `ClipFrom` turned into `ClipTo` (Frank_Whip_Attack01 ->
	// Frank_Whip_WPN_Attack01), from the folder of `MeshPath`'s pack
	void AddAnimatedWeapon(const FString& MeshPath, const FString& InClipFrom, const FString& InClipTo);
	// called after every fight frame
	void ShowFrame(const sd::fight::Fighter& Fighter);
	// outside the fight (the faces before a round): `ClipName` held still at `Time`, blended in over Blend
	// rendered frames (call every frame while it holds). A new Part (one clip after another, 0, 1, ...) blends
	// from the one before over Blend frames
	void HoldExtra(const FString& ClipName, float Time, int32 Blend, int32 Part = 0);
	// back to the fight's own pose, blended: called every rendered frame until the fight goes on
	void BackToFight(const sd::fight::Fighter& Fighter);
	// its next fight pose is there at once, no blend to it and no light drawn on the way (the picture cuts as well)
	void CutToFight() { Cut = kCutFrames; }
	// turned this far round on the spot (degrees), until set back to 0: the opening shot's back to the camera
	// posed by a staged film: its weapon leaves no trail
	void SetPosed(bool bOn) { bPosed = bOn; }
	void SetTurn(double Yaw);
	// called every rendered frame: draws the fighter part way (A, 0..1) from the fight frame before
	// to the last one
	void Present(float A);
	// its blades go through the other where the move stabs it (FSDStab); after both were presented
	void StabInto(const ASDFighterActor& Other);

	// the body that plays the clips (every system reads its bones) ...
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Mesh;
	// ... and the model shown for it, when that is another (ShowModel): props and parts left out go on this one
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Look;
	USkeletalMeshComponent* Shown() const { return Look ? Look.Get() : Mesh.Get(); }
	// attaches a prop (a sword) at a socket of the mesh, without its parts whose material name contains any of `HideWords`
	// the clip whose fingers hold the weapons (before AddProp)
	void HoldAs(const FString& Clip) { HoldClip = Clip; }
	void AddProp(const struct FSDPropInfo& Prop, const TArray<FString>& HideWords);
	// after its props: a light of this colour on its weapons or fists (USDWeaponGlow)
	void AddGlow(const FLinearColor& Colour);
	void LightWeapons(bool bOn);   // (USDWeaponGlow::SetLit)
	// somebody's shadow, in the story mode (USDDarkSelf); after its props
	void TurnIntoShadow();
	// (what is drawn as a shadow in the custom depth: M_DarkSelf looks for it)
	static constexpr int32 kShadowMark = 99;
	// what its face does (FSDFace)
	void SetFace(const sd::story::Speech::Face& Now);
	// a body and all it wears in one black material (none: M_Shadow)
	static void PaintShadow(USkeletalMeshComponent& Body, class UMaterialInterface* Black = nullptr);
	// called when it turns round (its mirroring changes in one picture)
	FSimpleMulticastDelegate OnTurned;
	// how much of the stage's light the camera leaves in the picture (1: all): a shadow is to be seen as well in a dark close-up
	void ShowInLight(float Left);
	// the boost's light round the body's outline, in the glow's colour (a shadow's: black): on while the fighter is boosted
	void ShowBoost(const sd::fight::Fighter& F);
	// that light made ahead of the first boost (Side: 0 left, 1 right); off until then
	void MakeAura(int32 Side);
	UPROPERTY(Transient)
	TObjectPtr<class USDDarkSelf> DarkSelf;   // (it is a shadow)
	// where a clip by that name is (FindClipsIn), as an object path
	FString PathOf(const FString& Name) const;
	// where its blade (a long prop held in a hand: a sword, a spear) crosses the upright line at `AtX` on the
	// fight's plane, as it is drawn now: how high (cm, `OutZ`); of two blades, the one nearer `NearZ`. A blade
	// that stops short of the line by no more than `Short` cm counts at its tip. False when none gets there
	bool BladeCrossing(double AtX, double NearZ, double Short, double& OutZ) const;
	// what it strikes with, as it is drawn now: its fists, its feet, and of each blade in its hands a point near the end
	void StrikingPoints(TArray<FVector>& Out) const;
	// its long props that are seen now (a sword, two blades)
	TArray<const class UMeshComponent*> LongProps() const;
	// its bones as they are at this moment of the fight, not as they were in the last picture
	void PoseNow();
	// an arm (its upper part, its forearm, its hand) is held here in the world, the rest of the body as its clip has it
	// (FSDArmDrawn), its back so many degrees straighter; LetArm: no more
	void DrawArm(TCHAR Side, const FTransform (&Arm)[3], double Lean = 0.0);
	// ... or its body stands so many cm back from it, and it does what the clip has it do where it would be without that
	void StandBack(TCHAR Side, const FVector& By, double Lean);
	void LetArm();
	// drawn so far (0..1) between the last two poses it was given
	void ShowBetween(float Share);
	// the blade whose near-end point is nearest `To`, and that point in the blade's own space (nullptr: none in its hands)
	class UMeshComponent* NearestBlade(const FVector& To, FVector& OutTip) const;
	// the same on any character's mesh; the prop may be a static or a skeletal mesh (nullptr: no such asset)
	static class UMeshComponent* AttachProp(USkeletalMeshComponent* To, const FSDPropInfo& Prop, const TArray<FString>& HideWords);
	// where on bone `Bone` of `Model` a thing is held (CharacterData::Prop::hold), from the model's own hand in its
	// reference pose: "fist" (`Bone` a hand) or "forearm" (`Bone` a forearm). False when it hasn't the bones
	static bool HoldFrame(const USkeletalMeshComponent* Model, FName Bone, const FString& Hold, FTransform& Out);
	// leaves out the parts of the model whose material name contains any of `Words` (its own weapon)
	void HideMaterials(const TArray<FString>& Words) { HideMaterialsOf(Shown(), Words); }
	// the same for any character model (the menus' showcase too); with no words it shows every part
	static void HideMaterialsOf(USkeletalMeshComponent* Body, const TArray<FString>& Words);

	// a small see-through round guard that flashes where a blow was blocked (high, mid or low),
	// just to show the block
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Shield;
	// a duel's shield: a wide guard before the whole body that stays; struck, it lights up; broken, it bursts outwards.
	// (its own part: the small one flashes on every block, also while this one is up)
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Ward;
	void KeepWard(bool bUp, bool bBroken) { if (bWard && !bUp && bBroken) WardBurst = 1.f; bWard = bUp; }
	void StrikeWard() { WardStruck = 1.f; }
	void FlashShield(bool bPerfect = false) { ShieldFlash = 1.f; bPerfectShield = bPerfect; }

private:
	double Turn = 0.0;   // (SetTurn)
	int32 Cut = 0;       // fight frames left of a cut (CutToFight)
	static constexpr int32 kCutFrames = 3;
	// a move for two as it was recorded: the clip's own way across the stage, which the fight knows nothing of (cm
	// towards the camera), gone again once the move is over; an execution's victim turned to its killer instead of
	// mirrored; a shield put away for a two-handed blow
	void SetPair(const sd::fight::Fighter& F);   // (its part in a two-person move, for the pose)
	void ShowPaired(const sd::fight::Fighter& F);
	double Aside = 0.0;
	bool bTurnedVictim = false;
	static constexpr double kAsideBack = 0.86;   // the share of it left a frame later
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMeshComponent>> OnForearm;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ShieldMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WardMaterial;
	bool bWard = false;
	float WardIn = 0.f, WardStruck = 0.f, WardBurst = 0.f;
	float ShieldFlash = 0.f;
	static constexpr float kClothReach = 0.2f;      // the share of the way the model lets its cloth go from the bones ...
	static constexpr float kClothShare = 0.5f;      // ... and the share of what it does there that is shown
	static constexpr float kClothInertia = 0.2f;   // how much of the body's motion the coat is left behind by (the engine's: 0.75)
	bool bPerfectShield = false;   // golden and bigger: blocked at the last moment
	bool bWasHidden = false;
	int32 Facing = 1;
	bool bOnFeet = false;
	bool bChoreo = false;
	bool bReeling = false;
	float Thrown = 0.f;                    // reeling, it is still to go this far (Fighter::travelAhead)
	bool bAtEase = false;
	bool bGuarding = false;
	float Aim = 0.f;                       // degrees the upper body is turned up (AttackData::aimAt) ...
	static constexpr float kAimPace = 2.f; // ... changing at most this much a fight frame
	float Knock = 0.f;                     // degrees a blocked blow knocks the guard's upper body back (Fighter::guardKnock) ...
	static constexpr float kKnockLean = 11.f;   // ... for a usual one
	// the guard's flash: a round shield held out at the blow, seen from the side as an upright ellipse,
	// turned this far towards the camera so its face still shows
	static constexpr float kFlashTurn = 28.f;
	void Place(const FVector& Loc);
	FVector PrevLoc = FVector::ZeroVector;
	FVector CurLoc = FVector::ZeroVector;
	bool bHasLoc = false;
	static constexpr double kLowestShield = 85.0;   // cm off the floor
	UAnimSequence* Clip(const FString& Name);
	FString HoldClip;

	FString AnimFolder;
	double BodyScale = 1.0;
	TMap<FString, FString> ClipPaths;   // clip name -> object path, from every folder looked in (FindClipsIn)
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UAnimSequence>> Clips;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMeshComponent>> Blades;   // its long props (AddProp, FSDBlade)
	UPROPERTY(Transient)
	TObjectPtr<USDWeaponGlow> Glow;
	FLinearColor GlowColour = FLinearColor(0.4f, 0.8f, 1.f);
	UPROPERTY(Transient)
	TObjectPtr<class USDBoostAura> Aura;   // the boost's glow round the body
	static constexpr double kStrikesAt = 0.85;   // the point of a blade that cuts, of the way from its hilt to its tip
	static constexpr double kSwingLead = 0.14;   // seconds of the clip before a blow its swing draws light from
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Weapon;
	FString WeaponClipFrom, WeaponClipTo;
	TMap<FString, FString> WeaponClipPaths;
	void ShowWeapon(const FString& BodyClip, float Time);
	// a blade in a hand: how it hangs there, and the middle of that fist
	struct FHeld
	{
		TWeakObjectPtr<UMeshComponent> Blade;
		FName Hand;
		FTransform Held, Fist;
		double Down = 0.0;    // moved so far down through the fist while both hands hold it
		bool bSheathed = false;
		FTransform Entered;   // ... on the scabbard's bone as it went in
	};
	TArray<FHeld> InHands;
	// every blade as the clip has it at the moment drawn: turned over in the hand, or in its scabbard (FSDWeaponPlay)
	void HandleBlades();
	FSDHandGrip BothHands;   // the grip of a sword for one hand, for the clips that hold it in both (its prop's "below")
	bool bHasBoth = false, bInBoth = false;
	bool bSwordAway = false;
	bool bPosed = false;
	FSDSaya Saya;   // (its prop's hold: "scabbard")
	void ShowAfterFight(USkeletalMeshComponent* Body);   // its pose is worked out once the GameMode has ticked
	void TintModel(USkeletalMeshComponent* Body) const;   // its colour (the mannequin's materials take one)
	FLinearColor BodyTint = FLinearColor::White;
};
