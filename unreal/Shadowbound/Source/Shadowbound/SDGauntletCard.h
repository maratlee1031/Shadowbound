#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDGauntletCard.generated.h"

class ISDFightHost;
class UBorder;
class UTextBlock;

// Before a duel: the rival alone in the picture, its power coming up on its body, and beside it what that does, what beats it
// (with the player's own button) and what changes below half its health. It stays till Confirm: it is there to be read.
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
	static constexpr float kEach = 0.45f;    // ... and between two lines
	static constexpr float kAfter = 2.3f;    // the last one stays
	static constexpr float kIn = 0.35f;      // words coming in

	ISDFightHost* Host = nullptr;
	float Time = 0.f;
	bool bPictured = false;   // (testing: a picture of it for -sdshotdir)
	float For = 1.0e6f;
	int32 Lit = 0;   // powers that have come up

	int32 CapOf = -1;   // the line with a button
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Caps;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Bodies;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Head;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Texts;
};
