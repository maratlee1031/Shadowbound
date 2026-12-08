#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDPortrait.generated.h"

class UTexture;

// A fighter's face in a round frame beside its name (the picture comes from USDPortraitStudio). While
// the fighter is dazed the face turns dark red.
UCLASS()
class USDPortrait : public USDHudPart
{
	GENERATED_BODY()

public:
	void SetPicture(UTexture* Picture);
	void SetDazed(bool bInDazed) { bDazed = bInDazed; }
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTexture> Texture;
	FSlateBrush Brush;
	bool bDazed = false;
	float Daze = 0.f;   // 0..1, eased towards bDazed
};
