#pragma once

#include "CoreMinimal.h"
#include "SDPadDevices.h"
#include "SDTitlePage.h"
#include "SDPadsPage.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;

// Controllers: on the left every controller that is connected, of whatever kind (one on a cable is simply there; press a
// button on it and it lights up), on the right Bluetooth. While the page is open the game looks for controllers: a
// Joy-Con 2 or Pro Controller 2 whose SYNC is held connects by itself, any other one waiting to be paired is offered as an entry
UCLASS()
class USDPadsPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Controllers"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeDestruct() override;   // (the title screen is left: no more searching)

private:
	static constexpr int32 kPads = 6;       // the most shown
	static constexpr int32 kEntries = 5;
	enum class EDo : uint8 { Pair, Release };
	struct FEntry
	{
		EDo Do;
		FString Text;
		FString Value;
		FString Id;      // (whom to pair)
	};
	TArray<FEntry> Entries() const;
	void Run(const FEntry& Entry);
	void Refresh();

	int32 Chosen = 0;
	bool bWasOpen = false;
	float Lit[kPads] = {};         // a button of it was pressed: 1 .. 0
	float Turning = 0.f;           // the dots after "Searching"

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> PadPictures;   // one for each ESDPadKind
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Backs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Pictures;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Ways;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> None;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Status;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Bars;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Lines;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Values;
};
