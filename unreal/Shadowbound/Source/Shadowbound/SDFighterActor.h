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
	// attaches a prop (a sword) at a socket of the mesh
	void AddProp(const FString& MeshPath, const FName& Socket, const FVector& Loc, const FRotator& Rot, double Scale);
	// leaves out the parts of the model whose material name contains any of `Words` (its own weapon)
	void HideMaterials(const TArray<FString>& Words) { HideMaterialsOf(Mesh, Words); }
	// the same for any character model (the menus' showcase too); with no words it shows every part
	static void HideMaterialsOf(USkeletalMeshComponent* Body, const TArray<FString>& Words);

	// a small see-through round guard that flashes where a blow was blocked (high, mid or low),
	// just to show the block
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Shield;
	void FlashShield(double Height) { ShieldFlash = 1.f; ShieldHeight = Height; }
	// a blow on this body in the air: it swings back (`Spin` degrees a second more), its limbs fly
	// out (`Kick`), or it flips right over backwards
	void Knocked(float Spin, float Kick, bool bFlip);

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ShieldMaterial;
	float ShieldFlash = 0.f;
	bool bWasHidden = false;
	// the juggled body turning about its hips: a swing that springs back, and whole flips
	float Swing = 0.f, SwingSpeed = 0.f;
	float Flip = 0.f;
	int32 FlipLeft = 0;
	float FlailNow = 0.f, FlailSpeed = 0.f;
	float PrevTurn = 0.f, CurTurn = 0.f;   // degrees back, this fight frame and the one before
	FVector PrevPivot = FVector::ZeroVector, CurPivot = FVector::ZeroVector;
	int32 Facing = 1;
	void PlaceTurned(const FVector& Loc, const FVector& Pivot, float Turn);
	static constexpr int32 kFlipFrames = 30;
	FVector PrevLoc = FVector::ZeroVector;
	FVector CurLoc = FVector::ZeroVector;
	bool bHasLoc = false;
	double ShieldHeight = 110.0;
	UAnimSequence* Clip(const FString& Name);

	FString AnimFolder;
	double BodyScale = 1.0;
	TMap<FString, FString> ClipPaths;   // clip name -> object path, anywhere under AnimFolder
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UAnimSequence>> Clips;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Weapon;
	FString WeaponClipFrom, WeaponClipTo;
	TMap<FString, FString> WeaponClipPaths;
	void ShowWeapon(const FString& BodyClip, float Time);
};
