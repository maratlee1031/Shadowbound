#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "UObject/WeakObjectPtr.h"

class UGameInstance;
class UWorld;
class SWidget;

// The black "LOADING" screen with a turning ring, low in the picture, that covers every change of map (title, select,
// fight): while the map is read (shown by the engine's movie player, the game itself stands still then), and after
// until what the new map shows, now and later (FSDPreload: every clip, effect and sound of a fight), has really been
// loaded: read, its textures streamed in, its shaders and assets compiled.
// Without it the first frames of a map stutter and the models stand half see-through (their textures not in yet).
// While it is up the new world runs at a crawl (its time dilation at the least the engine allows), so the round's
// intro doesn't play behind it; the time goes back to 1 as the screen fades away. Owned by the game instance.
// -sdnoloading: no screen (the film and picture scripts).
class FSDLoadingScreen
{
public:
	void Start(UGameInstance* InOwner);
	void Stop();

private:
	static constexpr int32 kBeginFrames = 4;      // frames of the new world before everything it made is asked for
	static constexpr int32 kAskEvery = 6;         // frames between two times it is asked for ...
	static constexpr float kAskFor = 0.004f;      // ... for at most this many seconds
	static constexpr int32 kStillFrames = 20;     // frames in a row nothing is left to load, before the screen goes
	static constexpr double kLongest = 25.0;      // seconds at most once everything wanted is in (FSDPreload) ...
	static constexpr double kLongestRead = 90.0;  // ... and that gets so many: it never holds the game for ever
	static constexpr float kFade = 0.3f;          // seconds the screen takes to fade away
	static constexpr float kTimeCrawl = 0.0001f;  // the new world's time dilation meanwhile

	void OnLeaving(const FString& Map);
	void OnLoaded(UWorld* World);
	// the screen itself
	static TSharedRef<SWidget> Make();
	bool Tick(float DeltaTime);
	bool IsLoading() const;
	void Show(UWorld* World);
	void Hide();
	void SetWorldTime(float Dilation);
	// more of each frame goes to reading from the disk
	void HurryReading(bool bOn);

	TWeakObjectPtr<UGameInstance> Owner;
	TWeakObjectPtr<UWorld> Waiting;
	TSharedPtr<SWidget> Overlay;
	FDelegateHandle LeavingHandle;
	FDelegateHandle LoadedHandle;
	FTSTicker::FDelegateHandle TickHandle;
	int32 Frames = 0;
	int32 Still = 0;
	double Since = 0.0;
	double ReadBy = 0.0;       // when all that was wanted was in
	float FadeLeft = -1.f;     // >= 0: fading away
	bool bAsked = false;
};
