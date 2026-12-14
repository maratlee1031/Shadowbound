#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDEffectLooper.generated.h"

class UGeometryCache;
class UGeometryCacheComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UTextRenderComponent;

// One effect played over and over, for browsing the effect packs (the FxGallery map, built by
// Tools/build_fx_gallery.py): a Niagara system or a geometry cache (the Alembic blood) restarted every
// Interval seconds. It plays in the editor's viewport too, without pressing Play. A trail needs to move
// to be seen: OrbitRadius > 0 carries the effect round a circle.
UCLASS()
class ASDEffectLooper : public AActor
{
	GENERATED_BODY()

public:
	ASDEffectLooper();
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UNiagaraSystem> System;

	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UGeometryCache> Cache;

	// seconds from one start to the next
	UPROPERTY(EditAnywhere, Category = "Effect")
	float Interval = 2.5f;

	// cm; 0: stands still
	UPROPERTY(EditAnywhere, Category = "Effect")
	float OrbitRadius = 0.f;

	// cm; > 0: plays only while the view (the editor's or the player's camera) is this near, across the floor.
	// For effects that fill the whole screen (impact frames): only the one in front of you plays
	UPROPERTY(EditAnywhere, Category = "Effect")
	float ActiveRadius = 0.f;

	// instead of one System: these one after another, each started once, its name on the floor in front
	UPROPERTY(EditAnywhere, Category = "Effect")
	TArray<TObjectPtr<UNiagaraSystem>> Playlist;

	// seconds; > 0: the effect stops still this long after each start (a held frame of a flash that lasts a blink)
	UPROPERTY(EditAnywhere, Category = "Effect")
	float FreezeAfter = 0.f;

private:
	void Restart();
	// the view is near enough (always, without ActiveRadius)
	bool IsViewNear() const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Mover;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UNiagaraComponent> Fx;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UGeometryCacheComponent> Geo;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> Label;   // the playlist's current name

	int32 Next = 0;   // the playlist's next entry

	float Time = 0.f;
	float Angle = 0.f;
};
