#include "SDCameraFlight.h"

FSDCameraFlight::FSDCameraFlight(const FVector& InFrom, const FRotator& InFromLook, const FVector& InTo, const FRotator& InToLook, float InSeconds, float InFov)
	: From(InFrom), To(InTo), FromLook(InFromLook), ToLook(InToLook), Seconds(FMath::Max(InSeconds, 0.01f)), Fov(InFov)
{
}

void FSDCameraFlight::View(FVector& Pos, FRotator& Rot, float& OutFov) const
{
	const float U = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Time / Seconds, 0.f, 1.f));
	Pos = FMath::Lerp(From, To, double(U));
	Rot = FQuat::Slerp(FromLook.Quaternion(), ToLook.Quaternion(), U).Rotator();
	OutFov = Fov;
}

void FSDBlackCut::Reset(bool bShot)
{
	bWanted = bShown = bShot;
	Time = -1.f;
}

void FSDBlackCut::Want(bool bShot)
{
	bWanted = bShot;
	if (Time < 0.f && bWanted != bShown)
	{
		Time = 0.f;
	}
}

void FSDBlackCut::Advance(float DeltaSeconds)
{
	if (Time < 0.f)
	{
		return;
	}
	const float Before = Time;
	Time += DeltaSeconds;
	// black: the shot changes (once, to the one wanted then)
	if (Before < kDown && Time >= kDown)
	{
		bShown = bWanted;
	}
	if (Time >= kDown + kUp)
	{
		// cleared; another cut at once if the wish changed again meanwhile
		Time = bWanted != bShown ? 0.f : -1.f;
	}
}

float FSDBlackCut::Black() const
{
	if (Time < 0.f)
	{
		return 0.f;
	}
	return Time < kDown ? FMath::SmoothStep(0.f, kDown, Time) : 1.f - FMath::SmoothStep(kDown, kDown + kUp, Time);
}
