#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "SDGameInstance.h"
#include "SDHudPart.h"
#include "SDTitlePage.h"
#include "SDFriendsPage.generated.h"

class UTexture2D;

// The player's own friend code and their friends, painted in one piece
UCLASS()
class USDFriendsSheet : public USDHudPart
{
	GENERATED_BODY()

public:
	void Init(const TArray<FSDCharacterInfo>& InFighters);
	// Row 0: the player's own; the others: the friends. Button: which of the row's
	void Show(const std::vector<sd::story::Friend>& InFriends, int32 InRow, int32 InButton, const TArray<FString>& InButtons);
	void Say(const FString& Words) { Said = Words; SaidFor = 2.2f; }
	virtual void Advance(float DeltaSeconds) override { Time += DeltaSeconds; SaidFor -= DeltaSeconds; }

	static constexpr double kWidth = 1630.0, kHeight = 790.0;
	static constexpr int32 kRows = 8;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	void DrawButtons(const FSDHudCanvas& Canvas, double Mid) const;
	void DrawFriend(const FSDHudCanvas& Canvas, const sd::story::Friend& One, double Y, bool bChosen) const;

	std::vector<sd::story::Friend> Friends;
	TMap<FString, FSlateBrush> Faces;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Kept;
	TArray<FString> Buttons;   // of the row chosen
	int32 Row = 0;
	int32 Button = 0;
	int32 Top = 0;
	float Time = 0.f;
	FString Said;
	float SaidFor = 0.f;
};

// The title screen's Friends page (from the player's Profile): one's own code to tell, friends added by theirs, those who ask
// answered, and a friend's online room joined
UCLASS()
class USDFriendsPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Friends"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 From, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	enum class EDo : uint8 { Add, Copy, Accept, Join, Remove };
	TArray<EDo> Choices() const;
	const sd::story::Friend* Chosen() const;
	void Do(EDo What);
	void Refresh();

	std::vector<sd::story::Friend> Friends;
	int32 Row = 0;
	int32 Button = 0;
	bool bSure = false;   // Remove has been pressed once
	bool bWatching = false;
	UPROPERTY(Transient)
	TObjectPtr<USDFriendsSheet> Sheet;
};
