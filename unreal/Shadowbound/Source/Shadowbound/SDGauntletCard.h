#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDGauntletCard.generated.h"

class ISDFightHost;
class UTextBlock;

// The few seconds before a fight of the gauntlet: the rival alone in the picture, its powers coming up on its body one
// after another, and beside it its name, each power's and what it does. Confirm goes on at once.
UCLASS()
class USDGauntletCard : public USDScreenWidget
{
	GENERATED_BODY()

public:
	static USDGauntletCard* Show(APlayerController* Owner, ISDFightHost* Host);
	bool IsDone() const { return Time >= For; }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	static constexpr float kFirst = 0.9f;    // seconds before the first power comes up ...
	static constexpr float kEach = 1.1f;     // ... and between two
	static constexpr float kAfter = 2.3f;    // the last one stays
	static constexpr float kIn = 0.35f;      // words coming in

	ISDFightHost* Host = nullptr;
	float Time = 0.f;
	float For = kFirst + kAfter;
	int32 Lit = 0;   // powers that have come up

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Head;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Texts;
};
