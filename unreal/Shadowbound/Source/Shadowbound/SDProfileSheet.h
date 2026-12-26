#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "SDGameInstance.h"
#include "SDHudPart.h"
#include "Styling/SlateBrush.h"
#include "SDProfileSheet.generated.h"

class UTexture2D;

// What the Profile page shows, painted in one piece over the whole screen: the fighter the player likes best, in the light they
// win in (data/ui/heroes, tools/make_heroes.py), the player's name over them, and in the dark beside them what the player has
// done. No boxes: only numbers, thin lines and faces. It counts up as the page opens. The page's buttons lie at its foot.
UCLASS()
class USDProfileSheet : public USDHudPart
{
	GENERATED_BODY()

public:
	// the roster, once
	void Init(const TArray<FSDCharacterInfo>& InFighters);
	void Show(const sd::story::PlayerRecord& InRecord, const FString& InName, UTexture2D* InFace);
	// from the start again: the page opens
	void Begin() { Time = 0.f; }
	virtual void Advance(float DeltaSeconds) override { Time += DeltaSeconds; }

	static constexpr double kWidth = 1920.0, kHeight = 1080.0;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	void DrawPlayer(const FSDHudCanvas& Canvas) const;
	void DrawNumbers(const FSDHudCanvas& Canvas) const;
	void DrawLines(const FSDHudCanvas& Canvas) const;
	void DrawFighters(const FSDHudCanvas& Canvas) const;
	void DrawLast(const FSDHudCanvas& Canvas) const;
	int32 IndexOf(const std::string& Id) const;
	// 0 .. 1: how far something that starts `After` seconds in has grown
	float Grown(float After = 0.f) const;

	sd::story::PlayerRecord Record;
	FString Name;
	TArray<FSDCharacterInfo> Fighters;
	TArray<FSlateBrush> Faces;
	FSlateBrush Face;
	FSlateBrush Hero;
	FString HeroOf;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Kept;   // (the brushes' pictures)
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> KeptFace;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> KeptHero;
	float Time = 10.f;
};
