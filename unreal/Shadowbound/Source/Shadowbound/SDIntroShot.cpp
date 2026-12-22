#include "SDIntroShot.h"

#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFightCamera.h"
#include "SDFighterActor.h"
#include "SDShowcaseFighter.h"

using namespace sd::fight;

void USDIntroShot::Begin(const TArray<TObjectPtr<ASDFighterActor>>& InFighters)
{
	USDFightPart::Begin(InFighters);
	// -sdintro=silhouette (each fighter, black, its back to us; the default), faces (each face), versus (the two together)
	FString Style;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdintro="), Style))
	{
		IntroStyle = Style == TEXT("faces") ? EStyle::Faces : Style == TEXT("versus") ? EStyle::Versus : EStyle::Silhouette;
	}
}

void USDIntroShot::Play(bool bPlay, ACameraActor* Camera, const FString& LeftId, const FString& RightId)
{
	bIntro = bPlay && Fight && Fighters.Num() == 2 && Camera;
#if !UE_BUILD_SHIPPING
	bIntro &= !FParse::Param(FCommandLine::Get(), TEXT("sdnointro"));   // (straight to the round)
#endif
	IntroTime = 0.f;
	// the whole shot in the match's first round only; later rounds only come up out of black
	bIntroShort = bIntro && IntroShots > 0;
	IntroShots += bIntro ? 1 : 0;
	if (!bIntro && IntroStyle == EStyle::Silhouette)
	{
		for (ASDFighterActor* F : Fighters)
		{
			F->SetActorHiddenInGame(false);   // a shot cut short: both back
			F->SetTurn(0.0);
		}
	}
	while (bIntro && FaceLights.Num() < 2)
	{
		// a warm white, soft at its edge; placed in the world each frame (Frame)
		USpotLightComponent* L = NewObject<USpotLightComponent>(Camera);
		L->SetupAttachment(Camera->GetRootComponent());
		L->SetUsingAbsoluteLocation(true);
		L->SetUsingAbsoluteRotation(true);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(10.f);
		L->SetSourceRadius(25.f);   // a broad soft source: no hard glints on the skin
		L->SetLightColor(FLinearColor(1.f, 0.93f, 0.85f));
		L->SetInnerConeAngle(12.f);
		L->SetOuterConeAngle(28.f);
		L->SetAttenuationRadius(400.f);
		L->SetCastShadows(true);
		L->RegisterComponent();
		FaceLights.Add(L);
	}
	while (bIntro && IntroStyle != EStyle::Faces && RimLights.Num() < 2)
	{
		// a cold hard edge from behind and above: the outline of the black figure against its red name
		USpotLightComponent* L = NewObject<USpotLightComponent>(Camera);
		L->SetupAttachment(Camera->GetRootComponent());
		L->SetUsingAbsoluteLocation(true);
		L->SetUsingAbsoluteRotation(true);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetSourceRadius(4.f);
		L->SetLightColor(FLinearColor(0.72f, 0.82f, 1.f));
		L->SetInnerConeAngle(14.f);
		L->SetOuterConeAngle(30.f);
		L->SetAttenuationRadius(700.f);
		L->SetCastShadows(false);
		L->RegisterComponent();
		RimLights.Add(L);
	}
	// the front light: a face's (narrow and close), or a whole body's (wider, from further off)
	for (USpotLightComponent* L : FaceLights)
	{
		const bool bBody = IntroStyle != EStyle::Faces;
		// (Silhouette: no front light at all; it is the red edge light behind the figure)
		L->SetLightColor(IntroStyle == EStyle::Silhouette ? FLinearColor(1.f, 0.14f, 0.07f) : FLinearColor(1.f, 0.93f, 0.85f));
		L->SetCastShadows(IntroStyle != EStyle::Silhouette);
		L->SetInnerConeAngle(bBody ? 22.f : 12.f);
		L->SetOuterConeAngle(bBody ? 40.f : 28.f);
		L->SetAttenuationRadius(bBody ? 900.f : 400.f);
	}
	const FString Ids[2] = {LeftId, RightId};
	for (int32 i = 0; i < 2 && bIntro; ++i)
	{
		IntroPose[i] = ASDShowcaseFighter::TextOf(Ids[i], TEXT("taunt"));
		if (Fighters[i]->ClipLength(IntroPose[i]) <= 0.f)
		{
			IntroPose[i].Empty();   // none: it keeps its stance
		}
		// (Silhouette: standing at ease, its hands down: its calm idle from data/showcase.json)
		IntroIdle[i] = ASDShowcaseFighter::TextOf(Ids[i], TEXT("idle"));
		if (Fighters[i]->ClipLength(IntroIdle[i]) <= 0.f)
		{
			IntroIdle[i].Empty();   // none: its stance
		}
	}
	for (USpotLightComponent* L : FaceLights)
	{
		L->SetVisibility(IsOnFaces());
	}
	for (USpotLightComponent* L : RimLights)
	{
		L->SetVisibility(IsOnFaces() && IntroStyle != EStyle::Faces);
	}
}

float USDIntroShot::FeatureEnd() const
{
	if (bIntroShort)
	{
		return 0.f;
	}
	switch (IntroStyle)
	{
	case EStyle::Silhouette: return 2.f * kSilOne;
	case EStyle::Versus: return kVsHold;
	default: return kIntroFaceOut;
	}
}

float USDIntroShot::Length() const
{
	if (bIntroShort)
	{
		return kSilOut;
	}
	switch (IntroStyle)
	{
	case EStyle::Silhouette: return 2.f * kSilOne + kSilBlack;
	case EStyle::Versus: return kVsHold + kVsOut;
	default: return kIntroEnd;
	}
}

float USDIntroShot::Dark() const
{
	if (bHoldBlack)
	{
		return 1.f;
	}
	if (!bIntro || (IntroStyle != EStyle::Silhouette && !bIntroShort))
	{
		return 0.f;
	}
	auto Ease = [](float T) { return FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(T, 0.f, 1.f), 2.f); };
	const float T = IntroTime;
	const float Feature = FeatureEnd();
	if (bIntroShort)
	{
		// the fight's view, up out of black
		return 1.f - Ease(T / kSilOut);
	}
	if (T >= Feature)
	{
		return 1.f;   // still black as the ROUND's dark comes on
	}
	// each fighter's shot: up out of black, then down to black
	const float Local = FMath::Fmod(T, kSilOne);
	return FMath::Max(1.f - Ease(Local / kSilFadeIn), Ease((Local - (kSilOne - kSilFadeOut)) / kSilFadeOut));
}

int32 USDIntroShot::GetFace(float& SecondsLeft) const
{
	SecondsLeft = 0.f;
	if (bIntroShort)
	{
		return -1;
	}
	if (bIntro && IntroStyle == EStyle::Versus)
	{
		SecondsLeft = FMath::Max(0.f, kVsHold - IntroTime);
		return IntroTime < kVsHold ? 2 : -1;   // both at once
	}
	if (bIntro && IntroStyle == EStyle::Silhouette)
	{
		const int32 Who = IntroTime < kSilOne ? 0 : IntroTime < 2.f * kSilOne ? 1 : -1;
		SecondsLeft = Who < 0 ? 0.f : (Who + 1) * kSilOne - IntroTime;
		return Who;
	}
	if (bIntro && IntroTime < kIntroFaceA)
	{
		SecondsLeft = kIntroFaceA - IntroTime;
		return 0;
	}
	if (bIntro && IntroTime >= kIntroMoveEnd && IntroTime < kIntroFaceOut)
	{
		SecondsLeft = kIntroFaceOut - IntroTime;
		return 1;
	}
	return -1;
}

void USDIntroShot::Advance(float DeltaSeconds)
{
	if (!bIntro)
	{
		return;
	}
	IntroTime += DeltaSeconds;
	if (IntroTime >= Length())
	{
		bIntro = false;
	}
	// the pose for the faces (straight in, they have only just come out of the dark), then back to the
	// stance as the camera pulls out
	for (int32 i = 0; i < Fighters.Num() && i < 2; ++i)
	{
		// Silhouette: standing at ease, its back to us all through
		const bool bSilhouette = IntroStyle == EStyle::Silhouette && IsOnFaces();
		if (bSilhouette && !IntroIdle[i].IsEmpty())
		{
			Fighters[i]->HoldExtra(IntroIdle[i], 0.f, 0);   // (dead still: one moment of it)
		}
		else if (IsOnFaces() && !IntroPose[i].IsEmpty() && !bSilhouette)
		{
			Fighters[i]->HoldExtra(IntroPose[i], kIntroPoseAt, bSilhouette ? 12 : 0);
		}
		else
		{
			Fighters[i]->BackToFight(Fight->fighter(i));
		}
		// turned on the spot about its feet, away from the camera; back as the shot ends
		Fighters[i]->SetTurn(bSilhouette ? Fight->fighter(i).facing() * kSilBackYaw : 0.0);
		// breathing: a slow, slight rise and fall (each at its own time), easing in and out with the faces; a
		// silhouette doesn't
		const float On = IsOnFaces() && !bSilhouette ? FMath::Min(1.f, IntroTime / 0.5f) * FMath::Min(1.f, (FeatureEnd() - IntroTime) / 0.3f) : 0.f;
		IntroBreath[i] = 0.8f * On * FMath::Sin(2.f * PI * (IntroTime / 3.4f + 0.37f * i));
		Fighters[i]->AddActorWorldOffset(FVector(0.0, 0.0, IntroBreath[i]));   // (Present places it afresh every frame)
	}
	for (USpotLightComponent* L : FaceLights)
	{
		L->SetVisibility(IsOnFaces());
	}
	for (USpotLightComponent* L : RimLights)
	{
		L->SetVisibility(IsOnFaces() && IntroStyle != EStyle::Faces);
	}
	// Silhouette: only the one on screen (the other stands off to the camera's side and would cut into the picture)
	// (both shown again once, as the shot leaves them: the black stage may hide them itself after that)
	if (IntroStyle == EStyle::Silhouette && (IsOnFaces() || bIntroHid))
	{
		float Left = 0.f;
		const int32 Shown = GetFace(Left);
		for (int32 i = 0; i < Fighters.Num() && i < 2; ++i)
		{
			Fighters[i]->SetActorHiddenInGame(IsOnFaces() && Shown != i);
		}
		bIntroHid = IsOnFaces();
	}
}

void USDIntroShot::FaceView(int32 Index, FVector& Loc, FVector& Look) const
{
	const ASDFighterActor* F = Fighters.IsValidIndex(Index) ? Fighters[Index].Get() : nullptr;
	const double X = Fight->fighter(Index).x();
	const double Facing = Fight->fighter(Index).facing();
	FVector Head(X, 0.0, 165.0);
	if (F && F->Mesh && F->Mesh->GetBoneIndex(TEXT("head")) != INDEX_NONE)
	{
		Head = F->Mesh->GetBoneLocation(TEXT("head"));
	}
	Head.Z -= IntroBreath[Index];   // the shot holds still while the body breathes
	// the face: a little in front of and above the head bone
	Look = Head + FVector(Facing * 7.0, 0.0, 3.0);
	// nearly straight in front of it, a little round to our side and a little below, looking up into it
	const double R = FMath::DegreesToRadians(12.0);
	Loc = Look + FVector(Facing * FMath::Cos(R), FMath::Sin(R), 0.0) * kFaceDistance + FVector(0.0, 0.0, -22.0);
}

void USDIntroShot::BodyView(int32 Index, float Lens, FVector& Loc, FVector& Look) const
{
	const double X = Fight->fighter(Index).x();
	const double Facing = Fight->fighter(Index).facing();
	// from its knees to a little over its head, however tall it is
	double Knee = 48.0, Top = 205.0;
	const USkeletalMeshComponent* Body = Fighters.IsValidIndex(Index) && Fighters[Index] ? Fighters[Index]->Mesh : nullptr;
	if (Body && Body->GetBoneIndex(TEXT("head")) != INDEX_NONE && Body->GetBoneIndex(TEXT("calf_l")) != INDEX_NONE)
	{
		Knee = FMath::Min(Body->GetBoneLocation(TEXT("calf_l")).Z, Body->GetBoneLocation(TEXT("calf_r")).Z);
		Top = Body->GetBoneLocation(TEXT("head")).Z + 38.0;
	}
	Look = FVector(X + Facing * 10.0, 0.0, 0.5 * (Knee + Top));
	// in front of it and well round to our side (three quarters on), low, looking a little up at it
	const double R = FMath::DegreesToRadians(35.0);
	const double D = 0.5 * (Top - Knee) / (FMath::Tan(FMath::DegreesToRadians(0.5 * Lens)) * 9.0 / 16.0);
	Loc = Look + FVector(Facing * FMath::Cos(R), FMath::Sin(R), 0.0) * D + FVector(0.0, 0.0, -30.0);
}

void USDIntroShot::Frame(double A, double B, FVector& Loc, FRotator& Rot, float& Fov)
{
	if (bIntro && Fight && IntroStyle == EStyle::Faces)
	{
		// the round's opening: each face filling the picture, held still; between them the camera swings
		// out towards us (looking across at the two, not at the wall behind them); from the second face
		// it pulls back out to the fight's view
		constexpr float kFaceFov = 28.f;
		auto Ease = [](float T) { return FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(T, 0.f, 1.f), 2.f); };
		auto Part = [](float T, float From, float To) { return FMath::Clamp((T - From) / FMath::Max(0.05f, To - From), 0.f, 1.f); };
		const float T = IntroTime;
		const FVector FightLook = Loc + Rot.Vector() * 1000.0;
		FVector LocA, LookA, LocB, LookB, ShotLoc, ShotLook;
		FaceView(0, LocA, LookA);
		FaceView(1, LocB, LookB);
		// each face's light, in its own shot's frame: slowly round the face from the right of the picture,
		// across the front, to the left, through that face's time on screen (the lit side going with it)
		const FVector Shots[2][2] = {{LocA, LookA}, {LocB, LookB}};
		const float Sweeps[2] = {Part(T, 0.f, kIntroFaceA), Part(T, kIntroMoveEnd, kIntroFaceOut)};
		for (int32 i = 0; i < FaceLights.Num() && i < 2; ++i)
		{
			const FRotationMatrix Axes((Shots[i][1] - Shots[i][0]).Rotation());
			const double Phi = FMath::DegreesToRadians(FMath::Lerp(60.0, -60.0, double(FMath::SmoothStep(0.f, 1.f, Sweeps[i]))));
			const FVector At = Shots[i][1] - Axes.GetUnitAxis(EAxis::X) * (20.0 + 100.0 * FMath::Cos(Phi))
				+ Axes.GetUnitAxis(EAxis::Y) * (120.0 * FMath::Sin(Phi)) + Axes.GetUnitAxis(EAxis::Z) * 20.0;
			FaceLights[i]->SetWorldLocationAndRotation(At, (Shots[i][1] - At).Rotation());
			// dimmer as it crosses the front (lit straight on, the face would go flat and too bright)
			FaceLights[i]->SetIntensity(10.f * float(0.5 + 0.5 * FMath::Abs(FMath::Sin(Phi))));
		}
		float ShotFov = kFaceFov;
		if (T < kIntroMoveEnd)
		{
			// slow off the first face, very fast through the middle, slow again onto the second
			const float M = FMath::InterpEaseInOut(0.f, 1.f, Part(T, kIntroFaceA, kIntroMoveEnd), 4.5f);
			// (wider as it swings out, so both lit heads stay in the picture)
			const float Swing = FMath::Sin(PI * M);
			ShotLoc = FMath::Lerp(LocA, LocB, M) + FVector(0.0, 220.0 * Swing, 0.0);
			ShotLook = FMath::Lerp(LookA, LookB, M);
			ShotFov = kFaceFov + 34.f * Swing;
		}
		else if (T < kIntroFaceOut)
		{
			ShotLoc = LocB;
			ShotLook = LookB;
		}
		else
		{
			const float Out = Ease(Part(T, kIntroFaceOut, kIntroEnd));
			ShotLoc = FMath::Lerp(LocB, Loc, Out);
			ShotLook = FMath::Lerp(LookB, FightLook, Out);
			ShotFov = FMath::Lerp(kFaceFov, Fov, Out);
		}
		Loc = ShotLoc;
		Rot = (ShotLook - ShotLoc).Rotation();
		Fov = ShotFov;
	}
	else if (bIntro && Fight && !bIntroShort && !(IntroStyle == EStyle::Silhouette && IntroTime >= FeatureEnd()))
	{
		// Silhouette and Versus: black figures against their names, edge lights behind them (Versus: until
		// a light comes round from the side onto their fronts); the camera eases in, then pulls back out
		// to the fight's view
		auto Ease = [](float T) { return FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(T, 0.f, 1.f), 2.f); };
		auto Part = [](float T, float From, float To) { return FMath::Clamp((T - From) / FMath::Max(0.05f, To - From), 0.f, 1.f); };
		const float T = IntroTime;
		const FVector FightLook = Loc + Rot.Vector() * 1000.0;
		FVector ShotLoc, ShotLook;
		float ShotFov = 44.f;
		float Lit[2] = {0.f, 0.f};      // each one's front light, 0 (a black figure) .. 1
		bool bRim[2] = {false, false};  // each one's edge light
		if (IntroStyle == EStyle::Silhouette)
		{
			// one, then a cut to the other
			const int32 Who = T < kSilOne ? 0 : 1;
			BodyView(Who, ShotFov, ShotLoc, ShotLook);
			bRim[Who] = true;   // (black all through: only its edges are lit)
		}
		else
		{
			// the two together, straight on, a little low
			ShotLook = FVector((A + B) / 2.0, 0.0, 120.0);
			const float Push = Ease(FMath::Min(T, kVsHold) / kVsHold);
			ShotLoc = ShotLook + FVector(0.0, FMath::Lerp(650.0, 570.0, double(Push)), -25.0);
			ShotFov = USDFightCamera::kBaseFov;
			Lit[0] = Lit[1] = Ease(Part(T, kVsLit, kVsLitBy));
			bRim[0] = bRim[1] = true;
		}
		for (int32 i = 0; i < 2 && i < FaceLights.Num(); ++i)
		{
			const FVector Body(Fight->fighter(i).x(), 0.0, 120.0);
			FVector ToCam = ShotLoc - Body;
			ToCam.Z = 0.0;
			ToCam = ToCam.GetSafeNormal();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, ToCam);
			if (IntroStyle == EStyle::Silhouette)
			{
				// two edge lights behind the figure and above it, red on one side, cold on the other
				const FVector RedAt = Body - ToCam * 260.0 + Side * 60.0 + FVector(0.0, 0.0, 140.0);
				FaceLights[i]->SetWorldLocationAndRotation(RedAt, (Body + FVector(0.0, 0.0, 30.0) - RedAt).Rotation());
				FaceLights[i]->SetIntensity(bRim[i] ? kSilRed : 0.f);
				if (RimLights.IsValidIndex(i))
				{
					const FVector ColdAt = Body - ToCam * 260.0 - Side * 60.0 + FVector(0.0, 0.0, 130.0);
					RimLights[i]->SetWorldLocationAndRotation(ColdAt, (Body + FVector(0.0, 0.0, 30.0) - ColdAt).Rotation());
					RimLights[i]->SetIntensity(bRim[i] ? kSilCold : 0.f);
				}
				continue;
			}
			// the front light: from well round the side (only an edge of the body) onto the front as it comes up
			const double Phi = FMath::DegreesToRadians(FMath::Lerp(75.0, 30.0, double(Lit[i])));
			const FVector At = Body + (ToCam * FMath::Cos(Phi) + Side * FMath::Sin(Phi)) * 220.0 + FVector(0.0, 0.0, 60.0);
			FaceLights[i]->SetWorldLocationAndRotation(At, (Body + FVector(0.0, 0.0, 15.0) - At).Rotation());
			FaceLights[i]->SetIntensity(32.f * Lit[i]);
			// the edge: from behind, above and off to the other side
			if (RimLights.IsValidIndex(i))
			{
				const FVector RimAt = Body - ToCam * 200.0 - Side * 70.0 + FVector(0.0, 0.0, 150.0);
				RimLights[i]->SetWorldLocationAndRotation(RimAt, (Body + FVector(0.0, 0.0, 30.0) - RimAt).Rotation());
				RimLights[i]->SetIntensity(bRim[i] ? 90.f : 0.f);
			}
		}
		// off the fighters: back out to the fight's view
		if (T > FeatureEnd())
		{
			const float Out = Ease(Part(T, FeatureEnd(), Length()));
			ShotLoc = FMath::Lerp(ShotLoc, Loc, double(Out));
			ShotLook = FMath::Lerp(ShotLook, FightLook, double(Out));
			ShotFov = FMath::Lerp(ShotFov, Fov, Out);
		}
		Loc = ShotLoc;
		Rot = (ShotLook - ShotLoc).Rotation();
		Fov = ShotFov;
	}
}

void USDIntroShot::UpdateFade(APlayerCameraManager* View)
{
	if (!View)
	{
		return;
	}
	const float D = Dark();
	if (D > 0.f)
	{
		View->SetManualCameraFade(D, FLinearColor::Black, false);
		bIntroFaded = true;
	}
	else if (bIntroFaded)
	{
		View->StopCameraFade();
		bIntroFaded = false;
	}
}
