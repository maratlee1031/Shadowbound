#pragma once

#include "CoreMinimal.h"
#include "SDStoryPage.h"
#include "SDTitlePage.h"
#include "SDOnlinePage.generated.h"

class UBorder;
class UTextBlock;

// The title screen's Online page: make a room or join one by its code (typed on the keyboard, or picked letter by letter
// with a pad), then the room: both players' fighters, and for the host the stage and the rounds. When both are ready the
// fight starts by itself. The room is USDOnline's; this only shows it and asks.
UCLASS()
class USDOnlinePage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Online"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	enum class EPart : uint8 { Choose, Typing, Looking, Room };

	void Go(EPart InPart);
	void Refresh();
	void StepRow(int32 By);
	// the letter or digit pressed on the keyboard just now ("": none)
	static FString KeyLetter();
	void Type(const FString& Letter);

	EPart Part = EPart::Choose;
	int32 Row = 0;
	FString Typed;                  // the letters so far, one for each box
	int32 Box = 0;
	bool bFresh = false;            // (the key that opened the boxes is not the first letter)
	FString Refused;
	float RefusedFor = 0.f;
	bool bCopied = false;
	TArray<FString> StageIds;
	TArray<FString> StageNames;
	int32 StageAt = 0;

	static constexpr int32 kRows = 4;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Lines;     // the choices: name ...
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Values;    // ... and value
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Bars;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Letters;   // the code
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Under;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Above;             // over the code
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Words;             // under it: what goes on
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Sides;     // the two in the room: who, the fighter, ready
	FSDHeroRow Heroes;
};
