#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDNamePage.generated.h"

class UBorder;
class UTextBlock;

// Where the player's name is written, on the keyboard or letter by letter with a pad; the Profile page opens it and gets
// the screen back. The name is kept in the settings; it shows by the health bars, in the menus, and to the other player online.
// A friend's code is typed here too, for the Friends page.
UCLASS()
class USDNamePage : public USDTitlePage
{
	GENERATED_BODY()

public:
	enum class EFor : uint8 { Name, Friend };
	void Ask(EFor InFor) { For = InFor; }
	virtual FString Heading() const override { return For == EFor::Friend ? TEXT("Add a friend") : TEXT("Name"); }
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
	int32 Longest() const;
	const FString& Allowed() const;   // the letters it may have
	// what lies on the clipboard, if it is a friend's code (Ctrl + V)
	void Paste();

	EFor For = EFor::Name;
	FString Refused;        // why what was typed was not taken

	bool bFresh = false;    // (the key that opened the page is not its first letter)
	FString Typed;
	int32 Box = 0;          // the letter the cursor is on (Typed.Len(): after the last)
	float Time = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Asked;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Why;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Letters;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Under;
};
