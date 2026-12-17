#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDFighterActor.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UAnimSequence;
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
	// called every rendered frame: draws the fighter part way (A, 0..1) from the fight frame before
	// to the last one
	void Present(float A);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Mesh;
	// attaches a prop (a sword) at a socket of the mesh, without its parts whose material name contains any of `HideWords`
	void AddProp(const struct FSDPropInfo& Prop, const TArray<FString>& HideWords);
	// the same on any character's mesh; the prop may be a static or a skeletal mesh (nullptr: no such asset)
	static class UMeshComponent* AttachProp(USkeletalMeshComponent* To, const FSDPropInfo& Prop, const TArray<FString>& HideWords);
	// leaves out the parts of the model whose material name contains any of `Words` (its own weapon)
	void HideMaterials(const TArray<FString>& Words) { HideMaterialsOf(Mesh, Words); }
	// the same for any character model (the menus' showcase too); with no words it shows every part
	static void HideMaterialsOf(USkeletalMeshComponent* Body, const TArray<FString>& Words);

	// a small see-through round guard that flashes where a blow was blocked (high, mid or low),
	// just to show the block
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Shield;
	void FlashShield(double Height, bool bPerfect = false) { ShieldFlash = 1.f; ShieldHeight = Height; bPerfectShield = bPerfect; }

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ShieldMaterial;
	float ShieldFlash = 0.f;
	bool bPerfectShield = false;   // golden and bigger: blocked at the last moment
	bool bWasHidden = false;
	int32 Facing = 1;
	bool bOnFeet = false;
	bool bReeling = false;
	bool bAtEase = false;
	bool bGuarding = false;
	void Place(const FVector& Loc);
	FVector PrevLoc = FVector::ZeroVector;
	FVector CurLoc = FVector::ZeroVector;
	bool bHasLoc = false;
	double ShieldHeight = 110.0;
	UAnimSequence* Clip(const FString& Name);

	FString AnimFolder;
	double BodyScale = 1.0;
	TMap<FString, FString> ClipPaths;   // clip name -> object path, from every folder looked in (FindClipsIn)
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UAnimSequence>> Clips;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Weapon;
	FString WeaponClipFrom, WeaponClipTo;
	TMap<FString, FString> WeaponClipPaths;
	void ShowWeapon(const FString& BodyClip, float Time);
	void ShowAfterFight(USkeletalMeshComponent* Body);   // its pose is worked out once the GameMode has ticked
};
