#pragma once

#include "CoreMinimal.h"
#include "SDFightMenu.h"
#include "SDGameInstance.h"
#include "SDResultMenu.generated.h"

// The match's result, over the fight's own last picture (the end of the execution, or the last moment when the time
// ran out): who won, how, the match in numbers, and what next. The fight GameMode spawns it when a match is over
// (ISDFightHost::EndMatch) and leaves the fight standing still behind it.
UCLASS()
class ASDResultMenu : public ASDFightMenu
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;

	// shows the result; the two names are the left fighter's and the right one's
	void Show(const FSDMatchResult& Result, const FString& LeftName, const FString& RightName, bool bVersusCpu, const FString& WinnerCalled);
};
