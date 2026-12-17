#pragma once

#include "CoreMinimal.h"

// A camera's flight from one view to another along a straight line: off slowly, fastest half way, slowing to a
// stop at the end, and staying there. The title's menu flies up the valley towards the temple with one.
class FSDCameraFlight
{
public:
	FSDCameraFlight() = default;
	FSDCameraFlight(const FVector& InFrom, const FRotator& InFromLook, const FVector& InTo, const FRotator& InToLook, float InSeconds, float InFov);

	void Restart() { Time = 0.f; }
	void Advance(float DeltaSeconds) { Time += DeltaSeconds; }
	bool IsOver() const { return Time >= Seconds; }
	// where the camera is now, where it looks, its field of view (degrees across)
	void View(FVector& Pos, FRotator& Rot, float& OutFov) const;

private:
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	FRotator FromLook = FRotator::ZeroRotator;
	FRotator ToLook = FRotator::ZeroRotator;
	float Seconds = 1.f;
	float Fov = 60.f;
	float Time = 0.f;
};

// A cut from one shot to another through black: the picture goes black, the shot changes, the black clears.
// The shot wanted can be asked for at any time; it changes only while the picture is black. The two shots are
// "off" and "on" (the title: the menu's flight, or a page's fighters).
class FSDBlackCut
{
public:
	// starts on this shot, at once (no black)
	void Reset(bool bShot);
	// the shot wanted from now on: a cut starts if it is not the one shown
	void Want(bool bShot);
	void Advance(float DeltaSeconds);
	// the shot to show now
	bool Shown() const { return bShown; }
	// 0..1: how black the picture is now
	float Black() const;
	bool IsCutting() const { return Time >= 0.f; }

private:
	static constexpr float kDown = 0.25f;   // seconds to black
	static constexpr float kUp = 0.35f;     // seconds for the black to clear
	bool bWanted = false;
	bool bShown = false;
	float Time = -1.f;   // seconds into the cut (-1: none)
};
