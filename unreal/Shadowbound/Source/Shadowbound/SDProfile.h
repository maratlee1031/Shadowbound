#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SDProfile.generated.h"

class UTexture2D;

// The one player this computer has: what they have done in the game, counted match by match, and the picture they go by; saved
// in the game's own Saved folder (Profile.json, Photo.png). (The name is a setting: FSDSettings.) Whoever plays against them on the
// same computer is a guest, of whom nothing is kept.
UCLASS()
class USDProfile : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static USDProfile* Get(const UObject* WorldContext);

	const sd::story::PlayerRecord& Record() const { return Mine; }
	// the fighter whose face stands for the player: the one chosen, else the one played most; or sd::story::PlayerRecord::kPhoto
	FString Picture() const;
	void SetPicture(const FString& Fighter);
	// ... and as it is shown
	UTexture2D* Face();
	// a photo of their own (FSDPhoto::kSquare pixels each way), kept and shown from now on
	void SetPhoto(const TArray<FColor>& Pixels);
	UTexture2D* Photo() const { return OwnPhoto; }   // (nullptr: there is none)

	// ---- a match: its start, each of its rounds, its end
	void BeginMatch() { Deeds.beginMatch(); }
	void BeginRound(sd::fight::Fight& Fight) { Deeds.beginRound(Fight); }
	// the player had this side of it, with that fighter against that one (Run: how many rivals of the gauntlet are beaten by now)
	void EndMatch(int32 Side, const FString& Fighter, const FString& Foe, const TCHAR* Against, bool bWon, int32 Run = 0);
	// the trophies the last match won
	const std::vector<const sd::story::Trophy*>& Fresh() const { return New; }

private:
	void Save() const;
	bool HasPhoto() const { return Mine.picture == sd::story::PlayerRecord::kPhoto && OwnPhoto; }

	sd::story::PlayerRecord Mine;
	sd::story::DeedCounter Deeds;
	std::vector<const sd::story::Trophy*> New;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> OwnPhoto;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FighterFace;
	FString FaceOf;   // whose that is
};
