#include "SDFightCamera.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "SDFighterActor.h"
#include "SDIntroShot.h"
#include "SDVictoryShot.h"

using namespace sd::fight;

void USDFightCamera::Begin(UWorld* World, const TArray<TObjectPtr<ASDFighterActor>>& InFighters, USDIntroShot* InIntro, USDVictoryShot* InVictory)
{
	USDFightPart::Begin(InFighters);
	Intro = InIntro;
	Victory = InVictory;
	Camera = World->SpawnActor<ACameraActor>();
	Camera->GetCameraComponent()->SetFieldOfView(kBaseFov);
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
}

void USDFightCamera::Watch(const sd::fight::Fight& InFight)
{
	Super::Watch(InFight);
	Shake = 0.f;
	CinematicFrames = 0;
	ZoomFrames = 0;
	Focus = FVector(0.0, 0.0, 100.0);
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
	return (CinematicFrames > 0 && bCinematicFatality) ? 0.55 : (ZoomFrames > 0 && bZoomSlow) ? 0.5 : 1.0;
}

void USDFightCamera::onFightEvent(const FightEvent& E)
{
	if (E.type == FightEvent::Type::FinishHim || E.type == FightEvent::Type::KO)
	{
		return;   // (the HUD's words)
	}
	if (E.type == FightEvent::Type::Fatality)
	{
		CinematicFrames = CinematicTotal = 150;
		CinematicAttacker = E.attacker;
		bCinematicFatality = true;
		ZoomFrames = 0;
		return;
	}
	if (E.type == FightEvent::Type::FatalBlow)
	{
		CinematicFrames = CinematicTotal = 120;
		CinematicAttacker = E.attacker;
		bCinematicFatality = false;
		ZoomFrames = 0;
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
	if (E.type == FightEvent::Type::Block)
	{
		Shake = FMath::Max(Shake, 1.5f);
		return;
	}
	const Fighter& A = Fight->fighter(E.attacker);
	const FVector At(E.x, 0.0, E.z);
	if (E.closeup)
	{
		// a flashy blow with its condition met: a quick close-up at half speed; the air slam's is
		// short and shakes the ground
		const bool Slam = A.airborne();
		ZoomAttacker = E.attacker;
		StartZoom(At, Slam ? 30 : 48, true, Slam ? 0.f : -9.f * float(A.facing()), 0.1f, Slam ? 2.f : 3.f, 0.72f, true);
		Shake = FMath::Max(Shake, Slam ? 9.f : 5.f);
	}
	Shake = FMath::Max(Shake, 2.f + E.damage / 12.f);
}

void USDFightCamera::StartZoom(const FVector& At, int32 Frames, bool bSlow, float Yaw, float Dolly, float Roll, float FovScale, bool bTrack)
{
	ZoomFocus = At;
	ZoomFov = FovScale;
	bZoomTrack = bTrack;
	ZoomFrames = ZoomTotal = FMath::Max(1, Frames);
	bZoomSlow = bSlow;
	ZoomYaw = Yaw;
	ZoomDolly = Dolly;
	ZoomRoll = Roll * (FMath::RandBool() ? 1.f : -1.f);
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
	// near enough that the fighters stand about seven tenths of the picture's height, their feet near its
	// foot (MK1); further back as they part, so both stay in the picture
	const double TanHalf = FMath::Tan(FMath::DegreesToRadians(kBaseFov * 0.5));
	const double Dist = FMath::Clamp((Spread / 2.0 + 110.0) / TanHalf, 610.0, 1400.0);
	// the camera never looks past a wall: in the corner the wall stands at the picture's edge
	const double HalfView = Dist * TanHalf;
	const double EdgeRoom = FMath::Max(0.0, Fight->stageHalfWidth() + 40.0 - HalfView);
	const double Mid = FMath::Clamp((A + B) / 2, -EdgeRoom, EdgeRoom);
	// a juggled body takes the camera up with it; a jump only a little (the one on the floor stays in the picture)
	auto Up = [](const Fighter& F)
	{
		if (!F.airborne()) return 0.0;
		const double K = F.juggled() ? 0.8 : 0.3;
		return FMath::Max(0.0, F.bodyHeight() - 90.0) * K / 0.8;
	};
	const double Air = FMath::Max(Up(Fight->fighter(0)), Up(Fight->fighter(1)));
	const FVector Want(Mid, 0.0, kLookZ + 0.8 * Air);
	if (bFollow)
	{
		Focus = FMath::VInterpTo(Focus, Want, DeltaSeconds, 9.f);
	}
	FVector Jitter = FVector::ZeroVector;
	if (Shake > 0.05f)
	{
		Jitter = FVector(FMath::FRandRange(-Shake, Shake), 0.0, FMath::FRandRange(-Shake, Shake));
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
		// a fatality throws the other body far: watch the killer, from further off
		const double LookX = bCinematicFatality ? Fight->fighter(CinematicAttacker).x() : Mid;
		double LookZ = 115.0 + 0.4 * Air;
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
			if (KillerZ > 230.0 || !bVisible)
			{
				const double VictimX = Fight->fighter(1 - CinematicAttacker).x();
				Look = FVector(0.5 * (VictimX + LookX), 0.0, bVisible ? 0.5 * (KillerZ + 90.0) : 220.0);
				View = FRotator(6.0, -90.0 + Side * 8.0, 0.0);
				Far = 1600.0;   // (with the cinematics' narrow lens: the sky and the floor both in it)
			}
		}
		Camera->SetActorLocationAndRotation(Look - View.Vector() * Far + Jitter, View);
		return;
	}
	// a little above the fighters' waists, looking a touch down at them: little floor, as in MK1
	FVector Loc = Focus + FVector(0.0, Dist, kRise);
	FRotator Rot(-FMath::RadiansToDegrees(FMath::Atan2(kRise, Dist)), -90.0, 0.0);
	float Fov = kBaseFov;
	if (ZoomFrames > 0)
	{
		if (bZoomTrack)   // between the two, wherever the blow or the throw takes them
		{
			auto Hips = [](const Fighter& F) { return F.airborne() ? F.bodyHeight() + 10.0 : 115.0; };
			// mostly on the one taking the blow (slammed down, thrown away)
			const double Z = 0.35 * Hips(Fight->fighter(ZoomAttacker)) + 0.65 * Hips(Fight->fighter(1 - ZoomAttacker));
			ZoomFocus = FMath::VInterpTo(ZoomFocus, FVector(0.5 * (A + B), 0.0, Z), DeltaSeconds, 12.f);
		}
		// in quickly, held, out a little slower
		const float T = 1.f - ZoomFrames / float(ZoomTotal);
		const float K = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(FMath::Min(T / 0.15f, (1.f - T) / 0.25f), 0.f, 1.f), 2.f);
		const FVector Off = (Loc - ZoomFocus).RotateAngleAxis(ZoomYaw * K, FVector::UpVector) * (1.0 - ZoomDolly * K);
		Loc = ZoomFocus + Off;
		FRotator Aim = (ZoomFocus - Loc).Rotation();
		Aim.Roll = ZoomRoll;
		Rot = FQuat::Slerp(Rot.Quaternion(), Aim.Quaternion(), K).Rotator();
		Fov = FMath::Lerp(kBaseFov, kBaseFov * ZoomFov, K);
	}
	// the round's opening shot frames the picture while it plays
	if (Intro)
	{
		Intro->Frame(A, B, Loc, Rot, Fov);
	}
	Camera->GetCameraComponent()->SetFieldOfView(Fov);
	Camera->SetActorLocationAndRotation(Loc + Jitter, Rot);
	if (Intro)
	{
		Intro->UpdateFade(UGameplayStatics::GetPlayerCameraManager(this, 0));
	}
}
