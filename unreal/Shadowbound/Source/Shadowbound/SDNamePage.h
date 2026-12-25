#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDNamePage.generated.h"

class UBorder;
class UTextBlock;

// Where the player's name is written, on the keyboard or letter by letter with a pad; the Profile page opens it and gets
// the screen back. The name is kept in the settings; it shows by the health bars, in the menus, and to the other player online.
UCLASS()
class USDNamePage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Name"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 From, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void Refresh();
	void Finish(bool bKeep);
	// what the key pressed just now writes (0: nothing)
	static TCHAR KeyWrites();

	bool bFresh = false;    // (the key that opened the page is not its first letter)
	FString Typed;
	int32 Box = 0;          // the letter the cursor is on (Typed.Len(): after the last)
	float Time = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Letters;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Under;
};
