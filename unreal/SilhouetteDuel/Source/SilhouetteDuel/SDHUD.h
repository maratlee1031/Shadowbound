#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SDHUD.generated.h"

// Health bars, the combo counter and the controls, drawn over the fight
UCLASS()
class ASDHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
