#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "SDGameInstance.h"
#include "SDHudPart.h"
#include "Styling/SlateBrush.h"
#include "SDProfileSheet.generated.h"

class UTexture2D;

// What the Profile page shows, painted in one piece: on the left the fighter the player likes best, with the player's own
// picture and name over its foot; on the right what they have done (four big numbers, how they do in each mode, their skills, each
// fighter, the last matches). It counts up as the page opens. The page's two buttons lie over it (USDProfilePage).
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

	static constexpr double kWidth = 1630.0, kHeight = 790.0;
	static constexpr double kLeftWidth = 560.0;
	static constexpr double kButtonsTop = 662.0;   // the page's own, on the left

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	void DrawPlayer(const FSDHudCanvas& Canvas) const;
	void DrawNumbers(const FSDHudCanvas& Canvas) const;
	void DrawModes(const FSDHudCanvas& Canvas) const;
	void DrawSkills(const FSDHudCanvas& Canvas) const;
	void DrawFighters(const FSDHudCanvas& Canvas) const;
	void DrawLast(const FSDHudCanvas& Canvas) const;
	int32 IndexOf(const std::string& Id) const;
	// 0 .. 1: how far something that starts `After` seconds in has grown
	float Grown(float After = 0.f) const;

	sd::story::PlayerRecord Record;
	FString Name;
	TArray<FSDCharacterInfo> Fighters;
	TArray<FSlateBrush> Faces;
	TArray<FSlateBrush> Portraits;   // the tall ones (tools/make_profile_pictures.py)
	FSlateBrush Face;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Kept;   // (the brushes' pictures)
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> KeptFace;
	float Time = 10.f;
};
