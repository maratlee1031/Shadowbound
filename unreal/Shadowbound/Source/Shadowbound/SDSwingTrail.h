#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SDSwingTrail.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;

// The band of light a weapon (or a fist) leaves behind it as it swings: drawn between where its two ends were over
// the last moments, so it bends the way the swing went. It shows by itself only while the thing it follows is fast
// and its fighter is attacking (SetSwinging), and works out its shape after the body's pose is done, so it
// never lags behind the blade. A fist or a foot has no length to draw a band with: its band is a ribbon of a given
// width that faces the camera (FaceCamera).
UCLASS()
class USDSwingTrail : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	USDSwingTrail(const FObjectInitializer& Init);

	// follows `Held` (at `Bone` of it, when it has bones): the band reaches from Inner to Outer, both in its space
	void Follow(USceneComponent* Held, FName Bone, const FVector& Inner, const FVector& Outer, UMaterialInterface* Band, const FLinearColor& Colour);
	// a ribbon `Width` cm wide behind Outer instead, always turned to the camera
	void FaceCamera(float Width) { Ribbon = Width; }
	// whether a swing now draws light; the light already drawn fades by itself
	void SetSwinging(bool bNow) { bSwinging = bNow; }
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	static constexpr float kLife = 0.16f;       // seconds a piece of light stays
	static constexpr float kStrength = 1.5f;    // how bright it is
	static constexpr float kFloor = 0.45f;      // the light a swinging blade draws at least, slow as it is ...
	static constexpr float kStill = 25.f;       // cm/s ... but none when it hangs still: its band would fold into a fan
	static constexpr float kSlow = 200.f;       // cm/s its outer end starts to draw at ...
	static constexpr float kFast = 1300.f;      // ... and draws its full light from
	static constexpr float kJump = 160.f;       // cm in one picture: it was put there (a throw, a teleport), it didn't swing
	static constexpr int32 kSmooth = 4;         // pieces drawn between two pictures' places (a round band, not a bent one)

	struct FPlace
	{
		FVector Inner, Outer;
		float Age = 0.f;
		float Light = 0.f;
	};
	void Draw();
	// which side of the way a ribbon goes its bright edge is on: away from the body
	double RibbonSide(const FVector& Eye) const;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Source;
	FName SourceBone;
	FVector InnerAt = FVector::ZeroVector;
	FVector OuterAt = FVector::ZeroVector;
	TArray<FPlace> Places;   // the newest first
	float Ribbon = 0.f;      // cm wide, 0: a band between the two ends
	bool bSwinging = false;
	bool bDrawn = false;
};
