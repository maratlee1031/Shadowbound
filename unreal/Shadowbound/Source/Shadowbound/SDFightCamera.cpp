#include "SDFightCamera.h"
#include "SDHeroShot.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFighterActor.h"
#include "SDIntroShot.h"
#include "SDStoryMode.h"
#include "SDWinShot.h"

using namespace sd::fight;

void USDFightCamera::Begin(UWorld* World, const TArray<TObjectPtr<ASDFighterActor>>& InFighters, USDIntroShot* InIntro, USDWinShot* InWin)
{
	USDFightPart::Begin(InFighters);
	bStageShot = false;
	Intro = InIntro;
	Win = InWin;
	Camera = World->SpawnActor<ACameraActor>();
	Camera->GetCameraComponent()->SetFieldOfView(kBaseFov);
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	// the fight is filmed with motion blur (the menus are not): a fist or a body thrown back crosses the
	// picture in two or three frames, and the blur is what joins them (MK's own hits show a smear for the
	// one frame between two poses)
	FPostProcessSettings& Lens = Camera->GetCameraComponent()->PostProcessSettings;
	Lens.bOverride_MotionBlurAmount = true;
	BlurBase = FParse::Param(FCommandLine::Get(), TEXT("sdnoblur")) ? 0.f : kBlur;   // (to compare without)
	Lens.MotionBlurAmount = BlurBase;
	bHasLast = false;
	Lens.bOverride_MotionBlurMax = true;
	Lens.MotionBlurMax = kBlurMax;
	Lens.bOverride_MotionBlurTargetFPS = true;
	Lens.MotionBlurTargetFPS = 30;
}

void USDFightCamera::MoveTo(const FVector& Loc, const FRotator& Rot)
{
	const FVector From = Camera->GetActorLocation();
	const double Turned = Camera->GetActorQuat().AngularDistance(Rot.Quaternion());
	Camera->SetActorLocationAndRotation(Loc, Rot);
	APlayerCameraManager* Manager = UGameplayStatics::GetPlayerCameraManager(Camera, 0);
	if (Manager && (FVector::Dist(From, Loc) > 200.0 || Turned > FMath::DegreesToRadians(20.0)))
	{
		Manager->SetGameCameraCutThisFrame();   // a cut, not a move: nothing is smeared across it
	}
}

void USDFightCamera::Watch(const sd::fight::Fight& InFight)
{
	Super::Watch(InFight);
	StopFilm();
	Shake = 0.f;
	ZoomFrames = 0;
	Focus = FVector(0.0, 0.0, 100.0);
}

void USDFightCamera::FilmFrom(const FSDStageShot& Shot)
{
	StageShot = Shot;
	bStageShot = true;
	// how far along its aim the middle of the stage is
	ShotAlong = FMath::Max(1.0, (FVector(0.0, 0.0, 100.0) - Shot.At) | Shot.Look.Vector());
	// (a shake moves the camera: the further off it is, the more it has to move to show the same)
	ShotShake = FMath::Max(1.0, ShotAlong / kNearest);
}

void USDFightCamera::CountFrame()
{
	if (ZoomFrames > 0)
	{
		--ZoomFrames;
	}
}

void USDFightCamera::StopFilm()
{
	for (ASDFighterActor* A : Fighters)
	{
		if (A)
		{
			A->SetPosed(false);
		}
	}
	Film.Stop();
	bLeaving = false;
	Focused(0.f, 0.f);
	FSDKillFilm::Undress(*Camera->GetCameraComponent());
}

bool USDFightCamera::HandOver()
{
	if (!Camera || bLeaving || !Film.IsOn() || Film.IsWaiting())
	{
		return false;
	}
	bLeaving = true;
	Left = 0.f;
	ZoomFrames = 0;
	Shake = Kick = 0.f;
	for (ASDFighterActor* A : Fighters)
	{
		A->SetPosed(true);   // (they stay where the film has them)
	}
	UCameraComponent& Eye = *Camera->GetCameraComponent();
	FPostProcessSettings& Lens = Eye.PostProcessSettings;
	Last.Loc = Camera->GetActorLocation();
	Last.Rot = Camera->GetActorRotation();
	Last.Head = Fighters[FilmKiller]->Mesh->GetBoneLocation(TEXT("head"));
	Last.Risen = FVector::ZeroVector;
	Last.Fov = Eye.FieldOfView;
	Last.Wide = Eye.AspectRatio;
	Last.Sharp = Lens.DepthOfFieldFocalDistance;
	Last.Sensor = Lens.DepthOfFieldSensorWidth;
	Last.Edges = Lens.bOverride_VignetteIntensity ? Lens.VignetteIntensity : kEdges;
	Last.Grain = Lens.bOverride_FilmGrainIntensity ? Lens.FilmGrainIntensity : 0.f;
	Last.Lit = Lens.SceneColorTint.R;
	Last.Colours = float(Lens.ColorSaturation.W);
	Lens.bOverride_ColorGain = Lens.bOverride_ColorOffset = false;   // (the last blow's flash: long gone)
	return true;
}

void USDFightCamera::GoOn(float DeltaSeconds, FVector& Loc, FRotator& Rot, float& Fov)
{
	Left += DeltaSeconds;
	const double U = Win->Come();
	UCameraComponent& Eye = *Camera->GetCameraComponent();
	FPostProcessSettings& Lens = Eye.PostProcessSettings;
	if (U < 1.0)
	{
		// (the film's camera was still going: it does not stop dead)
		const double On = kRest * (1.0 - FMath::Exp(-Left / kRest));
		// round the winner, not straight across
		Last.Risen = FMath::VInterpTo(Last.Risen, Fighters[FilmKiller]->Mesh->GetBoneLocation(TEXT("head")) - Last.Head, DeltaSeconds, kWithHead);
		const FVector Mid = Win->Middle(), From = Last.Loc + Last.Risen + Last.Drift * On - Mid, To = Loc - Mid;
		const double Yaw = From.Rotation().Yaw + FMath::FindDeltaAngleDegrees(From.Rotation().Yaw, To.Rotation().Yaw) * U;
		Loc = Mid + FRotator(0.0, Yaw, 0.0).Vector() * FMath::Lerp(From.Size2D(), To.Size2D(), U) + FVector(0.0, 0.0, FMath::Lerp(From.Z, To.Z, U));
		Rot = FQuat::Slerp((Last.Rot + Last.Turning * On).Quaternion(), Rot.Quaternion(), U).Rotator();
		Fov = FMath::Lerp(Last.Fov, Fov, float(U));
	}
	const float Share = float(U);
	Lens.DepthOfFieldFocalDistance = FMath::Lerp(Last.Sharp, Lens.DepthOfFieldFocalDistance, Share);
	Lens.DepthOfFieldSensorWidth = FMath::Lerp(Last.Sensor, Lens.DepthOfFieldSensorWidth, Share);
	Lens.VignetteIntensity = FMath::Lerp(Last.Edges, Lens.VignetteIntensity, Share);
	Lens.ColorSaturation.W = FMath::Lerp(double(Last.Colours), Lens.ColorSaturation.W, U);
	Lens.bOverride_FilmGrainIntensity = Last.Grain > 0.f && U < 1.0;
	Lens.FilmGrainIntensity = Last.Grain * (1.f - Share);
	// the black above and below opens, sooner than the picture is there: whoever straightens up needs the room
	const float Open = FMath::SmoothStep(0.f, kOpens, Left);
	Eye.bConstrainAspectRatio = Open < 1.f;
	Eye.AspectRatio = FMath::Lerp(Last.Wide, 16.f / 9.f, Open);
	const int32 Winner = FilmKiller;
	Film.Leave(*Fighters[Winner], *Fighters[1 - Winner], Fight->fighter(Winner).facing(), DeltaSeconds, 1.0 - U, Loc, Rot, Win->Middle(), Fov);
}

void USDFightCamera::Calm()
{
	StopFilm();
	ZoomFrames = 0;
	Shake = 0.f;
	Kick = 0.f;
}

double USDFightCamera::TimeScale() const
{
	if (Film.IsOn())
	{
		return Fight && Fight->hitstop() > 0 ? 1.0 : Film.Speed();   // (the freeze on a blow plays at the fight's own speed)
	}
	if (ZoomFrames <= 0 || !bZoomSlow || (Fight && Fight->hitstop() > 0))
	{
		return 1.0;   // (the freeze on the blow plays at the fight's own speed)
	}
	const float T = 1.f - ZoomFrames / float(FMath::Max(1, ZoomTotal));
	return FMath::Lerp(kSlowest, 1.0, double(FMath::SmoothStep(0.f, kSlowUntil, T)));
}

void USDFightCamera::onFightEvent(const FightEvent& E)
{
	if (E.type == FightEvent::Type::FinishHim || E.type == FightEvent::Type::KO)
	{
		return;   // (the HUD's words)
	}
	if (E.type == FightEvent::Type::Fatality)
	{
		FilmKiller = E.attacker;
		Focused(0.f, 0.f);
		const USDStoryMode* Solo = USDStoryMode::Get(this);
		Film.SetFighters(UTF8_TO_TCHAR(Fight->fighter(E.attacker).data().id.c_str()), UTF8_TO_TCHAR(Fight->fighter(1 - E.attacker).data().id.c_str()));
		Film.Start(UTF8_TO_TCHAR(Fight->fighter(E.attacker).anim().clip.c_str()), Solo && Solo->IsOn() && E.attacker == 1);
		ZoomFrames = 0;
		return;
	}
	if (Film.IsOn())   // a blow of the execution: the film is knocked, hardest by the last
	{
		if (!E.last || !Film.HasOwnBlow())
		{
			Film.Knock(E.last ? 1.35f : E.hitstop > 2 ? 0.6f : 0.3f);
		}
		return;
	}
	if (E.type == FightEvent::Type::Throw)
	{
		// MK1: every throw is a little cinematic, filmed close the whole way
		const Fighter& A = Fight->fighter(E.attacker);
		const double Left = Fighters[E.attacker]->ClipLength(UTF8_TO_TCHAR(A.anim().clip.c_str())) - A.anim().time;
		ZoomAttacker = E.attacker;
		StartZoom(FVector(E.x, 0.0, 115.0), FMath::Max(40, int32(Left * 60.0)), false, -7.f * float(A.facing()), 0.22f, 0.f, 0.94f, true);
		ZoomIn = FMath::Min(kZoomIn, kThrowIn / ZoomTotal);
		Shake = FMath::Max(Shake, 2.f);
		return;
	}
	if (E.type == FightEvent::Type::ThrowEscape)
	{
		if (ZoomFrames > 0)   // the throw's close shot is over: back out from as far in as it got
		{
			const float In = FMath::Min(1.f, (1.f - ZoomFrames / float(ZoomTotal)) / kZoomIn);
			constexpr int32 kOutFrames = 14;
			ZoomTotal = FMath::RoundToInt(kOutFrames / kZoomOut);
			ZoomFrames = FMath::RoundToInt(In * kOutFrames);
		}
		Shake = FMath::Max(Shake, 4.f);
		return;
	}
	if (E.type == FightEvent::Type::Block)
	{
		Shake = FMath::Max(Shake, E.perfect ? 3.f : 1.5f);
		return;
	}
	const Fighter& A = Fight->fighter(E.attacker);
	const FVector At(E.x, 0.0, E.z);
	if (E.closeup)
	{
		// a combo that worked, or a flashy blow: from where it is the camera pushes in on the two of them, and goes on
		// pushing slowly while they are held in slow motion. The camera itself goes in, the lens hardly narrows: what is
		// behind them slides by. (And the view hardly turns: turned, it looked like another camera)
		ZoomAttacker = E.attacker;
		StartZoom(At, 54, true, -6.f * float(A.facing()), 0.36f, 0.f, 0.88f, true);
		ZoomIn = kBlowZoomIn;
		Shake = FMath::Max(Shake, kBlowShake * 6.f);
	}
	if (E.heavy || E.closeup)
	{
		Kick = 1.f;
		KickSide = float(A.facing());
	}
	// a small shake on a light blow, more on a heavy one
	Shake = FMath::Max(Shake, kBlowShake * ((E.heavy ? 2.5f : 1.25f) + E.damage / 20.f));
}

void USDFightCamera::StartZoom(const FVector& At, int32 Frames, bool bSlow, float Yaw, float Dolly, float Roll, float FovScale, bool bTrack)
{
	ZoomFocus = At;
	ZoomFov = FovScale;
	ZoomHalf = 0.f;
	bZoomTrack = bTrack;
	ZoomFrames = ZoomTotal = FMath::Max(1, Frames);
	ZoomIn = kZoomIn;
	bZoomSlow = bSlow;
	// near the stage's end it swings round the other way, towards the middle: past the end stand the pillars
	// and the lamps, and they would be in front of the picture
	const bool bOutwards = At.X * Yaw < 0.0;
	ZoomYaw = bOutwards && FMath::Abs(At.X) > kNearEnd ? -Yaw : Yaw;
	ZoomDolly = Dolly;
	ZoomRoll = Roll * (FMath::RandBool() ? 1.f : -1.f);
}

double USDFightCamera::HipsHeight(int32 i) const
{
	const Fighter& F = Fight->fighter(i);
	if (F.airborne())
	{
		return F.bodyHeight() + 10.0;
	}
	// a throw that carries both up into the air: only its clips know how high
	return Fighters.IsValidIndex(i) ? FMath::Max(kStandingHips, Fighters[i]->Mesh->GetBoneLocation(TEXT("pelvis")).Z + 20.0) : kStandingHips;
}

double USDFightCamera::UpWith(int32 i) const
{
	const Fighter& F = Fight->fighter(i);
	if (F.juggled())
	{
		return kUpWithThrown * FMath::Max(0.0, F.bodyHeight() - kThrownFrom);
	}
	return (F.airborne() ? kUpWithJump : kUpWithHeld) * (HipsHeight(i) - kStandingHips);
}

double USDFightCamera::PictureTop(double CameraZ, double Away, double PitchDegrees, double TanHalf)
{
	return CameraZ + FMath::Abs(Away) * FMath::Tan(FMath::DegreesToRadians(PitchDegrees) + FMath::Atan(TanHalf * 9.0 / 16.0));
}

void USDFightCamera::Focused(float In, float Away)
{
	FPostProcessSettings& Lens = Camera->GetCameraComponent()->PostProcessSettings;
	const bool bOn = In > 0.01f;
	if (!bOn && !bFocused)
	{
		return;   // (the opening's and the film's lens is their own)
	}
	bFocused = bOn;
	Lens.bOverride_DepthOfFieldFocalDistance = Lens.bOverride_DepthOfFieldSensorWidth = Lens.bOverride_VignetteIntensity = bOn;
	Lens.DepthOfFieldFocalDistance = Away;
	// (the lens stays as open as the place has it: the picture's brightness goes with it. A wider film blurs as well)
	Lens.DepthOfFieldSensorWidth = FMath::Max(1.f, kSensor * In);
	Lens.VignetteIntensity = FMath::Lerp(kEdges, kEdgesClose, In);
}

void USDFightCamera::HoldBodies()
{
	if (Film.IsOn() && !bLeaving && Fight && Fighters.IsValidIndex(1))
	{
		const sd::fight::Fighter& Killer = Fight->fighter(FilmKiller);
		Film.Hold(*Fighters[FilmKiller], *Fighters[1 - FilmKiller], Killer.facing(), Killer.anim().time);
	}
}

void USDFightCamera::Dim(float Lit)
{
	FPostProcessSettings& Look = Camera->GetCameraComponent()->PostProcessSettings;
	if (Lit < 1.f || bDimmed)
	{
		bDimmed = Lit < 1.f;
		Look.bOverride_SceneColorTint = bDimmed;
		Look.SceneColorTint = FLinearColor(Lit, Lit, Lit);
		Look.bOverride_ColorSaturation = bDimmed;
		Look.ColorSaturation = FVector4(1.f, 1.f, 1.f, FMath::Lerp(0.6f, 1.05f, Lit));
		for (ASDFighterActor* A : Fighters)
		{
			if (A)
			{
				A->ShowInLight(Lit);
			}
		}
	}
}

#if !UE_BUILD_SHIPPING
// -sdthrowcam=Yaw,Pitch,Far,Fov (testing): a move for two from close by, wherever that is (yaw 0: from the side, as the
// fight; 90: from behind the one who does it). A fifth number: all the time, looking at that height (0: the floor)
void USDFightCamera::TestThrowView(FVector& Loc, FRotator& Rot, float& Fov) const
{
	static TArray<FString> V;
	FString Text;
	if (V.IsEmpty() && FParse::Value(FCommandLine::Get(), TEXT("sdthrowcam="), Text, false)) Text.ParseIntoArray(V, TEXT(","));
	if (V.Num() < 4 || Fighters.Num() < 2) return;
	for (int32 i = 0; i < 2; ++i)
	{
		if (!Fight->fighter(i).pairedVictim() && V.Num() < 5) continue;
		FVector Mid = 0.5 * (Fighters[i]->Mesh->GetBoneLocation(TEXT("spine_03")) + Fighters[1 - i]->Mesh->GetBoneLocation(TEXT("spine_03")));
		if (V.Num() > 4) Mid.Z = FCString::Atof(*V[4]);
		Rot = FRotator(FCString::Atof(*V[1]), -90.0 + Fight->fighter(1 - i).facing() * FCString::Atof(*V[0]), 0.0);
		Loc = Mid - Rot.Vector() * FCString::Atof(*V[2]);
		Fov = FCString::Atof(*V[3]);
		FPostProcessSettings& Lens = Camera->GetCameraComponent()->PostProcessSettings;   // (all of it sharp, and as bright as it is)
		Lens.bOverride_DepthOfFieldFocalDistance = true;
		Lens.DepthOfFieldFocalDistance = 0.f;
		Lens.SceneColorTint = FLinearColor::White;
	}
}
#endif

void USDFightCamera::Update(float DeltaSeconds, bool bFollow)
{
	if (!Camera || !Fight)
	{
		return;
	}
	if (StandFov > 0.f)
	{
		Camera->GetCameraComponent()->SetFieldOfView(StandFov);
		MoveTo(StandLoc, StandRot);
		return;
	}
	if (Win && Win->IsOn())
	{
		if (Film.IsOn() && !bLeaving)
		{
			Calm();
		}
		FVector Loc;
		FRotator Rot;
		float Lens = kBaseFov, Sharp = 300.f;
		Win->Frame(Loc, Rot, Lens, Sharp);
		if (Intro)   // (a story fight's talk comes straight out of the black)
		{
			Intro->UpdateFade(UGameplayStatics::GetPlayerCameraManager(this, 0));
		}
		Focused(1.f, Sharp);
		Camera->GetCameraComponent()->PostProcessSettings.DepthOfFieldSensorWidth = USDWinShot::kSensor;
		Dim(bLeaving ? FMath::Lerp(FMath::Min(Last.Lit, 0.99f), FSDHeroShot::kDim, float(Win->Come())) : FSDHeroShot::kDim);
		if (bLeaving)
		{
			GoOn(DeltaSeconds, Loc, Rot, Lens);
		}
		Camera->GetCameraComponent()->SetFieldOfView(Lens);
		MoveTo(Loc, Rot);
		return;
	}
	if (bLeaving)   // (the winner has been seen)
	{
		Calm();
	}
	const double A = Fight->fighter(0).x(), B = Fight->fighter(1).x();
	const double Spread = FMath::Abs(A - B);
	// near enough that the fighters stand a little over half the picture's height, their feet near its foot (MK1);
	// further back as they part, so both stay in the picture
	const double TanHalf = FMath::Tan(FMath::DegreesToRadians(kBaseFov * 0.5));
	const double Dist = FMath::Clamp((Spread / 2.0 + kRoom) / TanHalf, kNearest, kFarthest);
	// (half the picture's height there, on a 16:9 screen)
	const double HalfHigh = Dist * TanHalf * 9.0 / 16.0;
	const double LookZ = FMath::Clamp(HalfHigh * (1.0 - 2.0 * kFeetAt), kLookZ, kLookZMax);
	// the camera never looks past a wall: in the corner the wall stands at the picture's edge
	const double HalfView = Dist * TanHalf;
	const double EdgeRoom = FMath::Max(0.0, Fight->stageHalfWidth() + 40.0 - HalfView);
	const double Mid = FMath::Clamp((A + B) / 2, -EdgeRoom, EdgeRoom);
	// from a stage's own view: its lens widens as they part (both in the picture, kRoom beyond each; the camera never
	// backs off, for there is mostly a wall close behind it), along the stage after them (no further than its edge
	// standing at the picture's)
	const double ShotTan = FMath::Max(FMath::Tan(FMath::DegreesToRadians(StageShot.Fov * 0.5)), (Spread / 2.0 + kRoom) / ShotAlong);
	const double ShotEdge = FMath::Max(0.0, Fight->stageHalfWidth() + 40.0 - ShotAlong * ShotTan);
	// MK11's camera goes up with whoever leaves the floor, in a jump, knocked into the air or carried up by a throw,
	// and comes down with them: only part of the way, so the body is still seen flying. And far enough to keep one in
	// the picture who would leave it at the top, except in a plain jump (MK11 lets the head go)
	const double Top = bStageShot ? PictureTop(StageShot.At.Z, StageShot.At.Y, StageShot.Look.Pitch, ShotTan)
		: PictureTop(LookZ + kRise, Dist, -FMath::RadiansToDegrees(FMath::Atan2(kRise, Dist)), TanHalf);
	auto Over = [this, Top](int32 i)
	{
		const Fighter& F = Fight->fighter(i);
		const double Highest = F.juggled() ? F.bodyHeight() + kFlatAbove : F.airborne() ? 0.0
			: Fighters.IsValidIndex(i) ? Fighters[i]->Mesh->GetBoneLocation(TEXT("head")).Z + kAboveHead : 0.0;
		return FMath::Max(0.0, Highest - Top);
	};
	const bool bThrown = Fight->fighter(0).juggled() || Fight->fighter(1).juggled();
	const double Rise = FMath::Min(bThrown ? kHighestThrown : kHighest, FMath::Max(FMath::Max(Over(0), Over(1)), FMath::Max(UpWith(0), UpWith(1))));
	const FVector Want = bStageShot ? FVector(FMath::Clamp((A + B) / 2.0, -ShotEdge, ShotEdge), 0.0, 100.0 + Rise)
		: FVector(Mid, 0.0, LookZ + Rise);
	if (bFollow)
	{
		const double Height = FMath::FInterpTo(Focus.Z, Want.Z, DeltaSeconds, kUpPace);
		Focus = FMath::VInterpTo(Focus, Want, DeltaSeconds, 9.f);
		Focus.Z = Height;
	}
	FVector Jitter = FVector::ZeroVector;
	if (Shake > 0.05f)
	{
		Jitter = FVector(FMath::FRandRange(-Shake, Shake), 0.0, FMath::FRandRange(-Shake, Shake)) * (bStageShot ? ShotShake : 1.0);
		Shake *= FMath::Exp(-DeltaSeconds * 18.f);
	}
	if (Film.IsOn() && Fighters.IsValidIndex(1))
	{
		const Fighter& Killer = Fight->fighter(FilmKiller);
		FVector Loc;
		FRotator Rot;
		if (Film.IsWaiting())   // the move has not begun: the killer's opening, the victim dazed
		{
			for (int32 i = 0; i < 2; ++i)
			{
				const CharacterData& Who = Fight->fighter(i).data();
				if (i == FilmKiller && !Film.Pose().IsEmpty())   // (its opening: a sword drawn, a bow)
				{
					Fighters[i]->HoldExtra(Film.Pose(), float(FMath::Min(Film.PoseTime(), double(Fighters[i]->ClipLength(Film.Pose())))), 0, kReadyPart);
					Fighters[i]->CutToFight();
					continue;
				}
				const FString Ready = UTF8_TO_TCHAR((i == FilmKiller ? Who.idle : Who.dazeLoop).clip.c_str());
				Fighters[i]->HoldExtra(Ready, float(FMath::Fmod(Film.Elapsed(), double(FMath::Max(0.1f, Fighters[i]->ClipLength(Ready))))), 0, kReadyPart);
				Fighters[i]->CutToFight();
			}
		}
		Film.Advance(DeltaSeconds, Killer.anim().time);
		for (int32 i = 0; i < 2 && Film.IsStaged(); ++i)   // (the shot it is in now: no picture has the last one's pose)
		{
			const FString& Does = Film.PoseOf(i == FilmKiller);
			Fighters[i]->SetPosed(true);
			Fighters[i]->HoldExtra(Does, float(FMath::Min(Film.PoseTimeOf(i == FilmKiller), double(Fighters[i]->ClipLength(Does)))), 0, kReadyPart);
		}
		Film.View(*Fighters[FilmKiller], *Fighters[1 - FilmKiller], Killer.facing(), DeltaSeconds, Loc, Rot);
		Film.Dress(*Camera->GetCameraComponent());
		if (DeltaSeconds > 0.f && FVector::Dist(Loc, Last.Loc) < 1200.0 * DeltaSeconds)   // (how fast it goes, but not across a cut)
		{
			Last.Drift = (Loc - Last.Loc) / DeltaSeconds;
			Last.Turning = (Rot - Last.Rot).GetNormalized() * (1.f / DeltaSeconds);
		}
		Last.Loc = Loc;
		Last.Rot = Rot;
#if !UE_BUILD_SHIPPING
		float Lens = Camera->GetCameraComponent()->FieldOfView;
		TestThrowView(Loc, Rot, Lens);
		Camera->GetCameraComponent()->SetFieldOfView(Lens);
#endif
		MoveTo(Loc, Rot);
		return;
	}
	// a little above the fighters' waists, looking a touch down at them: little floor, as in MK1
	FVector Loc = Focus + FVector(0.0, Dist, kRise);
	FRotator Rot(-FMath::RadiansToDegrees(FMath::Atan2(kRise, Dist)), -90.0, 0.0);
	float BaseFov = kBaseFov;
	if (bStageShot)
	{
		// the stage's own view, moved after the fighters
		Loc = StageShot.At + FVector(Focus.X, 0.0, Focus.Z - 100.0);
		Rot = StageShot.Look;
		BaseFov = FMath::Min(kWidest, FMath::RadiansToDegrees(2.f * FMath::Atan(float(ShotTan))));
	}
	float Fov = BaseFov;
	float Closing = 0.f;   // how far in the close-up is
	if (ZoomFrames > 0)
	{
		if (bZoomTrack)   // between the two, wherever the blow or the throw takes them
		{
			// (a move for two goes down to the floor too, and the picture with it)
			const bool bPaired = Fight->fighter(1 - ZoomAttacker).pairedVictim();
			const auto Hips = [this, bPaired](int32 i)
			{
				return bPaired && Fighters.IsValidIndex(i) ? FMath::Max(kLowestHips, Fighters[i]->Mesh->GetBoneLocation(TEXT("pelvis")).Z + 20.0) : HipsHeight(i);
			};
			const double Giver = Hips(ZoomAttacker), Taker = Hips(1 - ZoomAttacker);
			double Left = A, Right = B, Share = 0.65;   // mostly on the one taking the blow (slammed down, thrown away)
			float Half = 0.f;
			if (Fighters.Num() > 1)
			{
				// a throw's clips take the bodies where they like (a run-up, a leap, one held up over the other's head),
				// and a blow throws one of them away: the lens widens as far as it must to keep both in the picture
				const double Room = bPaired ? kThrowRoom : kCloseRoom;
				Left = Fighters[0]->Mesh->GetBoneLocation(TEXT("pelvis")).X;
				Right = Fighters[1]->Mesh->GetBoneLocation(TEXT("pelvis")).X;
				const double Apart = FMath::Abs(Giver - Taker);
				Half = 0.5 * FMath::Abs(Left - Right) + Room;
				if (Apart > kLiftFrom)
				{
					Half = FMath::Max(Half, float((0.5 * Apart + kLiftRoom + Room - kThrowRoom) * 16.0 / 9.0));
					Share = 0.5;
				}
			}
			ZoomHalf = FMath::FInterpTo(ZoomHalf, Half, DeltaSeconds, 10.f);
			ZoomFocus = FMath::VInterpTo(ZoomFocus, FVector(0.5 * (Left + Right), 0.0, FMath::Lerp(Giver, Taker, Share)), DeltaSeconds, 12.f);
		}
		// in quickly, held, out a little slower
		const float T = 1.f - ZoomFrames / float(ZoomTotal);
		const float K = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(FMath::Min(T / ZoomIn, (1.f - T) / kZoomOut), 0.f, 1.f), 2.f);
		Closing = K;
		const FVector Off = (Loc - ZoomFocus).RotateAngleAxis(ZoomYaw * K, FVector::UpVector) * (1.0 - (ZoomDolly + kCreep * T) * K);
		Loc = ZoomFocus + Off;
		if (bZoomSlow)
		{
			Loc.Z += kCloseHigh * K;   // a combo's close-up looks a little down at both
		}
		FRotator Aim = (ZoomFocus - Loc).Rotation();
		Aim.Roll = ZoomRoll;
		Rot = FQuat::Slerp(Rot.Quaternion(), Aim.Quaternion(), K).Rotator();
		const float Needed = FMath::RadiansToDegrees(2.f * FMath::Atan(ZoomHalf / FMath::Max(1.f, float(Off.Size()))));
		Fov = FMath::Lerp(BaseFov, FMath::Clamp(Needed, BaseFov * ZoomFov, kWidest), K);
	}
	Focused(Closing, float(FVector::Dist(Loc, ZoomFocus)));
	// the round's opening shot frames the picture while it plays
	if (Intro)
	{
		Intro->Frame(Loc, Rot, Fov);
		Dim(Intro->StageLight());
	}
	if (Kick > 0.01f)
	{
		Fov *= 1.f - kKickFov * Kick;
		Jitter.X += KickSide * kKickPush * Kick;
		Kick *= FMath::Exp(-DeltaSeconds * kKickFade);
	}
	if (bHasLast && DeltaSeconds > 0.f && Fov > 0.f && LastFov > 0.f)
	{
		const float Turned = (float(FVector::Dist(Loc, LastLoc)) / kSwingAway + float(Rot.Quaternion().AngularDistance(LastRot))
			+ FMath::Abs(FMath::Loge(Fov / LastFov))) / (60.f * DeltaSeconds);
		const float Swing = FMath::Clamp((Turned - kSwingFrom) / (kSwingTo - kSwingFrom), 0.f, 1.f);
		Camera->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = NoBlurFrames > 0 ? 0.f : BlurBase * FMath::Lerp(1.f, kSwingBlur, Swing);
	}
	NoBlurFrames = FMath::Max(0, NoBlurFrames - 1);
#if !UE_BUILD_SHIPPING
	TestThrowView(Loc, Rot, Fov);
#endif
	LastLoc = Loc;
	LastRot = Rot.Quaternion();
	LastFov = Fov;
	bHasLast = true;
	Camera->GetCameraComponent()->SetFieldOfView(Fov);
	MoveTo(Loc + Jitter, Rot);
	if (Intro)
	{
		Intro->UpdateFade(UGameplayStatics::GetPlayerCameraManager(this, 0));
	}
}
