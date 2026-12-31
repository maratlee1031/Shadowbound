#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

struct FStreamableHandle;
class UTexture;

// What a fight or a screen is going to show, got ready before it is seen: a clip, an effect or a sound read from the
// disk as it is first shown holds the picture up, and a model shown before its textures are in stands half see-through.
// Wanted by path (Want), then read in the background (Start) while the loading screen is up (FSDLoadingScreen waits for
// every one of these); the models' textures come in at their full size. Then what is only drawn later is drawn once,
// behind the black, so its shaders are ready as well (Show / PutAway). It all stays in memory as long as this lives.
class FSDPreload
{
public:
	FSDPreload() = default;
	~FSDPreload();
	UE_NONCOPYABLE(FSDPreload);

	// "/Game/Pack/Thing" or "/Game/Pack/Thing.Thing"; one whose pack is not in the project is left out
	void Want(const FString& Path);
	const TSet<FSoftObjectPath>& AllWanted() const { return Paths; }
	// Show: draws what comes later, once, when all is in; PutAway: takes it off again a few frames after
	void Start(TFunction<void()> Show = nullptr, TFunction<void()> PutAway = nullptr);
	// once a frame, till it is ready
	void Advance();
	bool IsReady() const { return Step == EStep::Ready; }

	// one of them is still on its way, anywhere
	static bool IsAnyLoading() { return Loading > 0; }

private:
	enum class EStep : uint8 { Collecting, Reading, Sharpening, Showing, Ready };
	static constexpr int32 kShownFrames = 12;        // frames what comes later is drawn for
	static constexpr double kShadersFor = 10.0;      // seconds their shaders get at most
	static constexpr double kSharpenFor = 15.0;      // seconds the textures get at most (a small graphics memory never holds all)
	static constexpr float kKeepSharp = 1.0e6f;      // seconds they stay in at full size

	void Go(EStep Next);
	// the models' textures, asked for at full size
	void Sharpen();
	bool IsSharp() const;

	TSet<FSoftObjectPath> Paths;
	TSharedPtr<FStreamableHandle> Handle;
	TArray<TWeakObjectPtr<UTexture>> Textures;
	TFunction<void()> Show, PutAway;
	EStep Step = EStep::Collecting;
	double Since = 0.0;      // when this step began
	double Began = 0.0;
	int32 Frames = 0;
	static int32 Loading;    // how many are between Start and Ready
};
