#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDFightSettings.generated.h"

class USDSettingsPage;

// The Settings page over a fight: the title screen's own page (USDSettingsPage) on a dark veil, opened from the pause menu
UCLASS()
class USDFightSettings : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// before it is shown: what to do when it is left
	void Init(TFunction<void()> InLeave) { Leave = MoveTemp(InLeave); }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	TFunction<void()> Leave;
	UPROPERTY(Transient)
	TObjectPtr<USDSettingsPage> Page;
};
