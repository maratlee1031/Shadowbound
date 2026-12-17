#include "SDFightCamera.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFighterActor.h"
#include "SDIntroShot.h"
#include "SDVictoryShot.h"

using namespace sd::fight;

void USDFightCamera::Begin(UWorld* World, const TArray<TObjectPtr<ASDFighterActor>>& InFighters, USDIntroShot* InIntro, USDVictoryShot* InVictory)
{
	USDFightPart::Begin(InFighters);
	bStageShot = false;
	Intro = InIntro;
	Victory = InVictory;
	Camera = World->SpawnActor<ACameraActor>();
	Camera->GetCameraComponent()->SetFieldOfView(kBaseFov);
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	// the fight is filmed with motion blur (the menus are not): a fist or a body thrown back crosses the
	// picture in two or three frames, and the blur is what joins them (MK's own hits show a smear for the
	// one frame between two poses)
	FPostProcessSettings& Lens = Camera->GetCameraComponent()->PostProcessSettings;
	Lens.bOverride_MotionBlurAmount = true;
	Lens.MotionBlurAmount = FParse::Param(FCommandLine::Get(), TEXT("sdnoblur")) ? 0.f : kBlur;   // (to compare without)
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
	Shake = 0.f;
	CinematicFrames = 0;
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
	if (CinematicFrames > 0)
	{
		--CinematicFrames;
	}
	if (ZoomFrames > 0)
	{
		--ZoomFrames;
	}
}

void USDFightCamera::Calm()
{
	CinematicFrames = 0;
	ZoomFrames = 0;
	Shake = 0.f;
}

double USDFightCamera::TimeScale() const
{
	return (CinematicFrames > 0 && bCinematicFatality) ? KillSpeed : (ZoomFrames > 0 && bZoomSlow) ? 0.5 : 1.0;
}

void USDFightCamera::onFightEvent(const FightEvent& E)
{
	if (E.type == FightEvent::Type::FinishHim || E.type == FightEvent::Type::KO)
	{
		return;   // (the HUD's words)
	}
	if (E.type == FightEvent::Type::Fatality)
	{
		CinematicFrames = CinematicTotal = E.frames + kKillLook;
		KillSpeed = FMath::Clamp(E.frames / double(kKillFrames), 0.55, 0.9);
		KillFar = 0.0;
		CinematicAttacker = E.attacker;
		bCinematicFatality = true;
		ZoomFrames = 0;
		return;
	}
	if (E.type == FightEvent::Type::FatalBlow)
	{
		CinematicFrames = CinematicTotal = E.frames;
		CinematicAttacker = E.attacker;
		bCinematicFatality = false;
		ZoomFrames = 0;
		return;
	}
	if (E.type == FightEvent::Type::Throw && !E.attack.empty())
	{
		Shake = FMath::Max(Shake, 3.f);   // a string's ender: filmed from the fight's own view, as in MK
		return;
	}
	if (E.type == FightEvent::Type::Throw)
	{
		// MK1: every throw is a little cinematic, filmed close the whole way
		const Fighter& A = Fight->fighter(E.attacker);
		const double Left = Fighters[E.attacker]->ClipLength(UTF8_TO_TCHAR(A.anim().clip.c_str())) - A.anim().time;
		ZoomAttacker = E.attacker;
		StartZoom(FVector(E.x, 0.0, 115.0), FMath::Max(40, int32(Left * 60.0)), false, -10.f * float(A.facing()), 0.08f, 3.f, 0.78f, true);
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
		// a flashy blow with its condition met: a quick close-up at half speed
		ZoomAttacker = E.attacker;
		StartZoom(At, 48, true, -9.f * float(A.facing()), 0.1f, 3.f, 0.72f, true);
		Shake = FMath::Max(Shake, 5.f);
	}
	Shake = FMath::Max(Shake, 2.f + E.damage / 12.f);
}

void USDFightCamera::StartZoom(const FVector& At, int32 Frames, bool bSlow, float Yaw, float Dolly, float Roll, float FovScale, bool bTrack)
{
	ZoomFocus = At;
	ZoomFov = FovScale;
	ZoomHalf = 0.f;
	bZoomTrack = bTrack;
	ZoomFrames = ZoomTotal = FMath::Max(1, Frames);
	bZoomSlow = bSlow;
	ZoomYaw = Yaw;
	ZoomDolly = Dolly;
	ZoomRoll = Roll * (FMath::RandBool() ? 1.f : -1.f);
}

double USDFightCamera::HipsHeight(int32 i) const
{
	constexpr double Standing = 115.0;   // (where the camera aims at one on the ground, standing or lying)
	const Fighter& F = Fight->fighter(i);
	if (F.airborne())
	{
		return F.bodyHeight() + 10.0;
	}
	// a throw that carries both up into the air: only its clips know how high
	return Fighters.IsValidIndex(i) ? FMath::Max(Standing, Fighters[i]->Mesh->GetBoneLocation(TEXT("pelvis")).Z + 20.0) : Standing;
}

double USDFightCamera::PictureTop(double CameraZ, double Away, double PitchDegrees, double TanHalf)
{
	return CameraZ + FMath::Abs(Away) * FMath::Tan(FMath::DegreesToRadians(PitchDegrees) + FMath::Atan(TanHalf * 9.0 / 16.0));
}

void USDFightCamera::Update(float DeltaSeconds, bool bFollow)
{
	if (!Camera || !Fight)
	{
		return;
	}
	if (Victory && Victory->IsOn())
	{
		Victory->UpdateCamera(DeltaSeconds, Camera);
		return;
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
	// MK's camera keeps its height while a body is knocked into the air, so it is seen flying (a camera going up with
	// it makes it hang there while the whole picture moves and blurs). It only goes up for one who would leave the
	// picture at the top: high up in a jump, knocked out of one, or in a move that leaps by itself
	const double Top = bStageShot ? PictureTop(StageShot.At.Z, StageShot.At.Y, StageShot.Look.Pitch, ShotTan)
		: PictureTop(LookZ + kRise, Dist, -FMath::RadiansToDegrees(FMath::Atan2(kRise, Dist)), TanHalf);
	auto Over = [this, Top](int32 i)
	{
		const Fighter& F = Fight->fighter(i);
		const double Highest = F.airborne() ? F.bodyHeight() + (F.juggled() ? kFlatAbove : kUprightAbove)
			: Fighters.IsValidIndex(i) ? Fighters[i]->Mesh->GetBoneLocation(TEXT("head")).Z + kAboveHead : 0.0;
		return FMath::Max(0.0, Highest - Top);
	};
	const double Rise = FMath::Min(kHighest, FMath::Max(Over(0), Over(1)));
	const FVector Want = bStageShot ? FVector(FMath::Clamp((A + B) / 2.0, -ShotEdge, ShotEdge), 0.0, 100.0 + Rise)
		: FVector(Mid, 0.0, LookZ + Rise);
	if (bFollow)
	{
		Focus = FMath::VInterpTo(Focus, Want, DeltaSeconds, 9.f);
	}
	FVector Jitter = FVector::ZeroVector;
	if (Shake > 0.05f)
	{
		Jitter = FVector(FMath::FRandRange(-Shake, Shake), 0.0, FMath::FRandRange(-Shake, Shake)) * (bStageShot ? ShotShake : 1.0);
		Shake *= FMath::Exp(-DeltaSeconds * 18.f);
	}
	if (CinematicFrames > 0)
	{
		// low and close, swinging round from behind the attacker's shoulder
		const float U = 1.f - CinematicFrames / float(FMath::Max(1, CinematicTotal));
		const double Side = Fight->fighter(CinematicAttacker).facing();
		double Yaw = -90.0 + Side * (55.0 - 70.0 * U);
		double Pitch = -4.0;
		if (bCinematicFatality)   // three cuts: low behind the killer, high over them, wide in front
		{
			Yaw = U < 0.35f ? -90.0 + Side * 60.0 : U < 0.7f ? -90.0 - Side * 35.0 : -90.0 + Side * (10.0 - 30.0 * U);
			Pitch = U < 0.35f ? 2.0 : U < 0.7f ? -28.0 : -8.0;
		}
		const FRotator R(Pitch, Yaw, 0.0);
		Camera->GetCameraComponent()->SetFieldOfView(32.f);   // the cinematics' framing was set with this lens
		const double LookX = bCinematicFatality ? Fight->fighter(CinematicAttacker).x() : Mid;
		double LookZ = FMath::Lerp(115.0, FMath::Max(HipsHeight(0), HipsHeight(1)), 0.4);
		if (bCinematicFatality && Fighters.IsValidIndex(CinematicAttacker))   // a kill from the sky: look up at it
		{
			LookZ = FMath::Max(LookZ, 0.75 * Fighters[CinematicAttacker]->Mesh->GetBoneLocation(TEXT("pelvis")).Z);
		}
		FVector Look = FVector(LookX, 0.0, LookZ);
		double Far = bCinematicFatality ? (U < 0.35f ? 380.0 : U < 0.7f ? 520.0 : 640.0) : 430.0;
		FRotator View = R;
		if (bCinematicFatality && Fighters.IsValidIndex(CinematicAttacker))
		{
			// the killer still up in the sky: wide, from the victim's side, looking up at both
			const double KillerZ = Fighters[CinematicAttacker]->Mesh->GetBoneLocation(TEXT("pelvis")).Z;
			const bool bVisible = Fighters[CinematicAttacker]->Mesh->IsVisible();
			if (KillerZ > 420.0 || !bVisible)
			{
				const double VictimX = Fight->fighter(1 - CinematicAttacker).x();
				Look = FVector(0.5 * (VictimX + LookX), 0.0, bVisible ? 0.5 * (KillerZ + 90.0) : 220.0);
				View = FRotator(6.0, -90.0 + Side * 8.0, 0.0);
				Far = 1600.0;   // (with the cinematics' narrow lens: the sky and the floor both in it)
				KillFar = 0.0;
			}
			else
			{
				// both bodies in the picture: looking between their hips, from as far off as that takes. One
				// thrown far away is let go
				const FVector Killer = Fighters[CinematicAttacker]->Mesh->GetBoneLocation(TEXT("pelvis"));
				const FVector Victim = Fighters[1 - CinematicAttacker]->Mesh->GetBoneLocation(TEXT("pelvis"));
				const double Away = FMath::Clamp(Victim.X - Killer.X, -kKillRoom, kKillRoom);
				Look = FVector(Killer.X + 0.5 * Away, 0.0, 0.5 * (Killer.Z + Victim.Z) + 15.0);
				const double HalfWide = 0.5 * FMath::Abs(Away * FMath::Sin(FMath::DegreesToRadians(Yaw))) + 70.0;
				const double HalfHigh = 0.5 * FMath::Abs(Killer.Z - Victim.Z) + 62.0;
				const double Wide = FMath::Tan(FMath::DegreesToRadians(16.0));   // half the lens
				const double Need = FMath::Max(Far, FMath::Max(HalfWide, HalfHigh * 16.0 / 9.0) / Wide);
				const int32 Shot = U < 0.35f ? 0 : U < 0.7f ? 1 : 2;
				KillFar = KillFar <= 0.0 || Shot != KillShot ? Need : FMath::FInterpTo(KillFar, Need, DeltaSeconds, 6.0);
				KillShot = Shot;
				Far = KillFar;
			}
		}
		if (Far > kKillFarthest)   // further off stands the stage's scenery: a wider lens shows as much from here
		{
			const double Wide = FMath::Tan(FMath::DegreesToRadians(16.0)) * Far / kKillFarthest;
			Camera->GetCameraComponent()->SetFieldOfView(FMath::RadiansToDegrees(2.0 * FMath::Atan(Wide)));
			Far = kKillFarthest;
		}
		MoveTo(Look - View.Vector() * Far + Jitter, View);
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
	if (ZoomFrames > 0)
	{
		if (bZoomTrack)   // between the two, wherever the blow or the throw takes them
		{
			const double Giver = HipsHeight(ZoomAttacker), Taker = HipsHeight(1 - ZoomAttacker);
			double Left = A, Right = B, Share = 0.65;   // mostly on the one taking the blow (slammed down, thrown away)
			float Half = 0.f;
			if (Fighters.Num() > 1)
			{
				// a throw's clips take the bodies where they like (a run-up, a leap, one held up over the other's head),
				// and a blow throws one of them away: the lens widens as far as it must to keep both in the picture
				const double Room = Fight->fighter(1 - ZoomAttacker).pairedVictim() ? kThrowRoom : kCloseRoom;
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
		const float K = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(FMath::Min(T / kZoomIn, (1.f - T) / kZoomOut), 0.f, 1.f), 2.f);
		const FVector Off = (Loc - ZoomFocus).RotateAngleAxis(ZoomYaw * K, FVector::UpVector) * (1.0 - ZoomDolly * K);
		Loc = ZoomFocus + Off;
		FRotator Aim = (ZoomFocus - Loc).Rotation();
		Aim.Roll = ZoomRoll;
		Rot = FQuat::Slerp(Rot.Quaternion(), Aim.Quaternion(), K).Rotator();
		const float Needed = FMath::RadiansToDegrees(2.f * FMath::Atan(ZoomHalf / FMath::Max(1.f, float(Off.Size()))));
		Fov = FMath::Lerp(BaseFov, FMath::Clamp(Needed, BaseFov * ZoomFov, kWidest), K);
	}
	// the round's opening shot frames the picture while it plays
	if (Intro)
	{
		Intro->Frame(A, B, Loc, Rot, Fov);
	}
	Camera->GetCameraComponent()->SetFieldOfView(Fov);
	MoveTo(Loc + Jitter, Rot);
	if (Intro)
	{
		Intro->UpdateFade(UGameplayStatics::GetPlayerCameraManager(this, 0));
	}
}
