#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "SDGameInstance.h"
#include "SDHudPart.h"
#include "SDTitlePage.h"
#include "SDTrophyPage.generated.h"

class UTexture2D;

// All the trophies in a table, painted in one piece: a cup each, its name, how it is won and how far the player has come
UCLASS()
class USDTrophySheet : public USDHudPart
{
	GENERATED_BODY()

public:
	void Show(const sd::story::PlayerRecord& InRecord) { Record = InRecord; Time = 0.f; }
	void Choose(int32 Index);
	virtual void Advance(float DeltaSeconds) override;

	static constexpr double kWidth = 1630.0, kHeight = 790.0;
	static constexpr int32 kAcross = 3, kDown = 6;   // seen at once

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	sd::story::PlayerRecord Record;
	int32 Chosen = 0;
	int32 Top = 0;           // the first row seen
	float Slid = 0.f;        // ... on the way there
	float Time = 0.f;
};

// The title screen's Trophies page (from the player's Profile)
UCLASS()
class USDTrophyPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Trophies"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 From, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	int32 Chosen = 0;
	UPROPERTY(Transient)
	TObjectPtr<USDTrophySheet> Sheet;
};

// The leaderboard's lines, painted in one piece
UCLASS()
class USDBoardSheet : public USDHudPart
{
	GENERATED_BODY()

public:
	void Init(const TArray<FSDCharacterInfo>& InFighters);
	void Scroll(int32 By);
	void Begin();
	virtual void Advance(float DeltaSeconds) override { Time += DeltaSeconds; }

	static constexpr double kWidth = 1630.0, kHeight = 790.0;
	static constexpr int32 kRows = 10;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	TMap<FString, FSlateBrush> Faces;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Kept;
	int32 Top = 0;
	float Time = 0.f;
};

// The title screen's Leaderboard page
UCLASS()
class USDBoardPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Leaderboard"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 From, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USDBoardSheet> Sheet;
};

// The main menu's bottom right corner: the trophy that is nearest, and the player's place on the leaderboard
UCLASS()
class USDNextTrophyCard : public USDHudPart
{
	GENERATED_BODY()

public:
	static constexpr double kWidth = 470.0, kHeight = 176.0;
	virtual void Advance(float DeltaSeconds) override { Time += DeltaSeconds; }

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	float Time = 0.f;
};

// A trophy just won: a bar that slides in at the top right, stays a moment and goes (one after another). It is put on the
// screen by Tell and takes itself off
UCLASS()
class USDTrophyNote : public USDHudPart
{
	GENERATED_BODY()

public:
	static void Tell(UObject* WorldContext, const std::vector<const sd::story::Trophy*>& Won);

protected:
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	TArray<const sd::story::Trophy*> Waiting;
	float Time = 0.f;
	static constexpr float kIn = 0.35f, kStay = 3.4f, kOut = 0.35f;
	static constexpr double kWide = 520.0, kHigh = 108.0;
};
