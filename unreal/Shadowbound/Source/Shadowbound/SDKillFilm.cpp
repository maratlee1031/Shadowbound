#include "SDKillFilm.h"

#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/PointLight.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "SDBlood.h"
#include "SDCutHead.h"
#include "SDFateStage.h"
#include "SDFighterActor.h"
#include "SDFiles.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	constexpr float kWide = 2.39f;       // a cinema picture: black above and below
	constexpr float kScreen = 16.f / 9.f;   // the fight's own picture
	constexpr float kSensor = 60.f;      // mm: the sensor's width at a blur of 1 (a bigger one blurs more and lets in no more light)
	constexpr double kRoomAcross = 45.0; // cm of picture beyond the hips and heads of the two, across ...
	constexpr double kRoomUp = 26.0;     // ... and above and below
	constexpr double kCrown = 9.0;       // cm from the head's bone to the head's middle ...
	constexpr double kHeadRoom = 24.0;   // ... and from there to the picture's edge at least
	constexpr double kBackMost = 950.0;
	constexpr double kFollow = 18.0;     // how quickly the picture goes after what it looks at ...
	constexpr double kFollowFace = 45.0; // ... and after a face: it stays sharp in the middle, whatever the body does
	constexpr double kSwing = 5.0;       // how softly a camera that goes on without a cut takes up another way round
	// the hand that holds it: degrees it sways by, how often a second; and on the hardest blow, the shake that
	// dies down this fast (1/s), the share the lens jumps in by
	constexpr float kSway = 0.45f;
	constexpr float kSwayPace = 0.9f;
	constexpr float kShake = 2.8f;
	constexpr float kShakePace = 17.f;
	constexpr float kCalm = 6.5f;
	constexpr float kJump = 0.18f;
	constexpr double kDark = 0.07;       // seconds it opens black: the bodies take up their ready poses
	constexpr float kSmear = 0.3f;       // the shutter's blur: short, or every shake smears the whole picture
	// the last picture creeps in by this share, most of it in this many seconds
	constexpr double kCreep = 0.14;
	constexpr double kCreepFor = 5.0;
	// a number between -1 and 1 that wanders with T, another one for each Row
	float Wander(double T, int32 Row) { return 2.f * FMath::PerlinNoise1D(float(T) + 37.7f * Row); }
	constexpr double kPull = 7.0;        // how quickly the focus travels from one of the two to the other
	constexpr double kFrame = 1.0 / 60.0;
	const FLinearColor kLampColor(0.75f, 0.86f, 1.f);
}

void FSDKillFilm::Stop()
{
	Shots.Reset();
	Clear.End();
	bCleared = false;
	if (Lamp.IsValid())
	{
		Lamp->Destroy();
	}
	if (Head.IsValid())
	{
		Head->PutBack();
	}
	Head.Reset();
	for (TWeakObjectPtr<AActor>& One : Reached)
	{
		if (One.IsValid())
		{
			FSDFaceLight::Reach(*One, 0);
		}
		One.Reset();
	}
	if (Lamps.IsValid())
	{
		Lamps->Destroy();
	}
}

bool FSDKillFilm::Start(const FString& Clip, bool bKeepHead)
{
	Stop();
	// (read anew each time: a film can be changed while the game runs)
	FString Text;
	TSharedPtr<FJsonObject> Films;
	const TSharedPtr<FJsonObject>* Film = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	FString Name = Clip;
#if !UE_BUILD_SHIPPING
	FString Other;   // (another film of the same execution, to look at)
	if (FParse::Value(FCommandLine::Get(), TEXT("sdfilm="), Other))
	{
		Name += TEXT("@") + Other;
	}
#endif
	if (!FFileHelper::LoadFileToString(Text, *FSDFiles::At(TEXT("films.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Films) || !Films.IsValid()
		|| (!Films->TryGetObjectField(Name, Film) && !Films->TryGetObjectField(Clip, Film) && !Films->TryGetObjectField(TEXT("default"), Film)) || !(*Film)->TryGetArrayField(TEXT("shots"), List))
	{
		return false;
	}
	(*Film)->TryGetNumberField(TEXT("ends"), Ends);
	Sounds.Reset();
	const TArray<TSharedPtr<FJsonValue>>* Heard = nullptr;
	if ((*Film)->TryGetArrayField(TEXT("sounds"), Heard))
	{
		for (const TSharedPtr<FJsonValue>& One : *Heard)
		{
			Sounds.Add({One->AsObject()->GetNumberField(TEXT("at")), One->AsObject()->GetStringField(TEXT("play"))});
		}
	}
	HeadCut = HeadFalls = LiftTo = -1.0;
	LiftFrom = LiftBy = HeadClock = 0.0;
	Colour = 1.0;
	(*Film)->TryGetNumberField(TEXT("colour"), Colour);
	(*Film)->TryGetNumberField(TEXT("head_cut"), HeadCut);
	(*Film)->TryGetNumberField(TEXT("head_falls"), HeadFalls);
	FallsAt = HeadFalls;
	HeadFlies = FVector::ZeroVector;
	const TArray<TSharedPtr<FJsonValue>>* Flies = nullptr;
	if ((*Film)->TryGetArrayField(TEXT("head_flies"), Flies) && Flies->Num() == 3)   // cm/s: [on past the victim, away from the camera, up]
	{
		HeadFlies = FVector((*Flies)[0]->AsNumber(), (*Flies)[1]->AsNumber(), (*Flies)[2]->AsNumber());
	}
	if (bKeepHead)
	{
		HeadCut = HeadFalls = -1.0;
	}
	const TArray<TSharedPtr<FJsonValue>>* Lift = nullptr;
	if ((*Film)->TryGetArrayField(TEXT("lift"), Lift) && Lift->Num() == 3)   // [from, to, cm]
	{
		LiftFrom = (*Lift)[0]->AsNumber();
		LiftTo = (*Lift)[1]->AsNumber();
		LiftBy = (*Lift)[2]->AsNumber();
	}
	for (const TSharedPtr<FJsonValue>& Value : *List)
	{
		const TSharedPtr<FJsonObject> O = Value->AsObject();
		FShot& S = Shots.AddDefaulted_GetRef();
		const auto Read = [&O](const TCHAR* Name, FRange& Out)
		{
			const TArray<TSharedPtr<FJsonValue>>* Two = nullptr;
			if (O->TryGetArrayField(Name, Two) && Two->Num() == 2)
			{
				Out = {(*Two)[0]->AsNumber(), (*Two)[1]->AsNumber()};
			}
			else if (O->TryGetNumberField(Name, Out.From))
			{
				Out.To = Out.From;
			}
		};
		O->TryGetNumberField(TEXT("from"), S.Starts);
		O->TryGetNumberField(TEXT("hold"), S.Hold);
		O->TryGetStringField(TEXT("pose"), S.Pose);
		O->TryGetNumberField(TEXT("pose_from"), S.PoseFrom);
		O->TryGetStringField(TEXT("who"), S.Who);
		O->TryGetStringField(TEXT("bone"), S.Bone);
		O->TryGetStringField(TEXT("focus"), S.Focus);
		O->TryGetBoolField(TEXT("snap"), S.bSnap);
		O->TryGetNumberField(TEXT("roll"), S.Roll);
		O->TryGetNumberField(TEXT("blur"), S.Blur);
		O->TryGetNumberField(TEXT("light"), S.Light);
		O->TryGetNumberField(TEXT("key"), S.Key);
		O->TryGetNumberField(TEXT("rim"), S.Rim);
		O->TryGetNumberField(TEXT("lit_from"), S.LitFrom);
		O->TryGetNumberField(TEXT("low"), S.Low);
		Read(TEXT("stage"), S.Stage);
		Read(TEXT("speed"), S.Speed);
		Read(TEXT("pose_rate"), S.PoseRate);
		Read(TEXT("up"), S.Up);
		Read(TEXT("yaw"), S.Yaw);
		Read(TEXT("pitch"), S.Pitch);
		Read(TEXT("far"), S.Far);
		Read(TEXT("along"), S.Along);
		Read(TEXT("aside"), S.Aside);
		Read(TEXT("fov"), S.Fov);
		O->TryGetStringField(TEXT("vpose"), S.VictimPose);
		O->TryGetNumberField(TEXT("vpose_from"), S.VictimFrom);
		Read(TEXT("vpose_rate"), S.VictimRate);
		Read(TEXT("at"), S.KillerAt);
		Read(TEXT("vat"), S.VictimAt);
		O->TryGetBoolField(TEXT("staged"), S.bStaged);
		O->TryGetBoolField(TEXT("keep"), S.bKeep);
		O->TryGetBoolField(TEXT("bust"), S.bBust);
	}
	Whole = 0.0;
	StagedAt = StagedFor = 0.0;
	for (const FShot& S : Shots)
	{
		if (S.bStaged)
		{
			StagedAt = Whole > 0.0 ? StagedAt : S.Starts;
			Whole += S.Hold;
		}
	}
	Current = 0;
	Seen = -1;
	Shake = 0.f;
	Time = Over = Waited = 0.0;
	Clock = Shots.Num() > 0 ? Shots[0].Starts : 0.0;
	return IsOn();
}

TArray<FString> FSDKillFilm::TakeSounds()
{
	TArray<FString> Due;
	for (int32 i = Sounds.Num() - 1; i >= 0 && IsOn(); --i)
	{
		if (Sounds[i].Key <= Time)
		{
			Due.Add(Sounds[i].Value);
			Sounds.RemoveAt(i);
		}
	}
	return Due;
}

void FSDKillFilm::Knock(float Strength)
{
	Shake = FMath::Max(Shake, Strength);
}

double FSDKillFilm::Progress() const
{
	if (Now().Hold > 0.0)   // (a shot that stands still is over with it, but for what is left up to the next one)
	{
		return FMath::Clamp(Waited / Now().Hold, 0.0, 1.0);
	}
	const double End = Shots.IsValidIndex(Current + 1) ? Shots[Current + 1].Starts : FMath::Max(Ends, Now().Starts + kFrame);
	return FMath::Clamp((Clock - Now().Starts) / FMath::Max(1e-3, End - Now().Starts), 0.0, 1.0);
}

double FSDKillFilm::Moved() const
{
	const double U = Progress();
	return Now().bSnap ? 1.0 - FMath::Pow(1.0 - U, 4.0) : U;
}

double FSDKillFilm::PoseTime() const
{
	const double U = Progress();
	return Now().PoseFrom + Now().Hold * (Now().PoseRate.From * U + 0.5 * (Now().PoseRate.To - Now().PoseRate.From) * U * U);
}

double FSDKillFilm::PoseTimeOf(bool bKiller) const
{
	if (bKiller)
	{
		return PoseTime();
	}
	const double U = Progress();
	return Now().VictimFrom + Now().Hold * (Now().VictimRate.From * U + 0.5 * (Now().VictimRate.To - Now().VictimRate.From) * U * U);
}

double FSDKillFilm::Speed() const
{
	if (IsStaged())   // (the execution underneath is over when the film is: what is left of it goes by quickly)
	{
		if (!Shots.IsValidIndex(Current + 1) && Waited >= Now().Hold)
		{
			return 3.0;
		}
		return FMath::Clamp((Ends - StagedAt) / FMath::Max(Whole, 0.1), 0.02, 1.0);
	}
	return IsWaiting() ? 0.0 : IsOn() ? FMath::Clamp(Now().Speed.At(Progress()), 0.02, 1.0) : 1.0;
}

void FSDKillFilm::Advance(float DeltaSeconds, double ClipTime)
{
	if (!IsOn())
	{
		return;
	}
	if (IsStaged())
	{
		Time += DeltaSeconds;
		StagedFor += DeltaSeconds;
		Waited += DeltaSeconds;
		while (Shots.IsValidIndex(Current + 1) && Waited >= Now().Hold)
		{
			Waited -= Now().Hold;
			++Current;
		}
		Clock = ClipTime;
		Over += Shots.IsValidIndex(Current + 1) || Waited < Now().Hold ? 0.0 : DeltaSeconds;
		Shake *= FMath::Exp(-DeltaSeconds * kCalm);
		return;
	}
	if (IsWaiting())
	{
		Waited += DeltaSeconds;
		Time += DeltaSeconds;
		if (IsWaiting())
		{
			return;
		}
	}
	// with the fight's clip, never more than a fight frame from it (it stands still on a blow)
	Clock = FMath::Clamp(Clock + DeltaSeconds * Speed(), FMath::Max(Clock, ClipTime - kFrame), FMath::Max(Clock, ClipTime + kFrame));
	while (Shots.IsValidIndex(Current + 1) && Clock >= Shots[Current + 1].Starts)
	{
		++Current;
		Waited = 0.0;
		if (Now().Hold > 0.0)
		{
			break;
		}
	}
	Time += DeltaSeconds;
	Over += Clock >= Ends ? DeltaSeconds : 0.0;
	Shake *= FMath::Exp(-DeltaSeconds * kCalm);
}

void FSDKillFilm::View(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side, float DeltaSeconds, FVector& Loc, FRotator& Rot)
{
	if (IsStaged())
	{
		StageBodies(Killer, Victim, Side);
	}
	else if (Clock > LiftFrom && Clock < LiftTo)   // up and down again, softly
	{
		Killer.AddActorWorldOffset(FVector(0.0, 0.0, LiftBy * FMath::Sin(UE_DOUBLE_PI * (Clock - LiftFrom) / (LiftTo - LiftFrom))));
	}
	CutHead(Victim, Side, FMath::Max(0.0, Beat() - HeadClock));
	HeadClock = Beat();
	Light(Killer, Victim);
	const FShot& S = Now();
	const double U = Moved();
	const FName Bone = S.Bone.IsEmpty() ? FName(TEXT("pelvis")) : FName(*S.Bone);
	const FVector K = Killer.Mesh->GetBoneLocation(Bone);
	const FVector V = Victim.Mesh->GetBoneLocation(Bone);
	FBox Two(ForceInit);
	for (const ASDFighterActor* Body : {&Killer, &Victim})
	{
		Two += Body->Mesh->GetBoneLocation(TEXT("head"));
		Two += Body->Mesh->GetBoneLocation(S.bBust ? TEXT("spine_02") : TEXT("pelvis"));
	}
	const bool bTwo = S.Who == TEXT("both");
	const FVector At = S.Who == TEXT("killer") ? K : S.Who == TEXT("victim") ? V : Two.GetCenter();
	Aim = Seen != Current && !(S.bKeep && Seen >= 0) ? At : FMath::VInterpTo(Aim, At, DeltaSeconds, S.Bone == TEXT("head") ? kFollowFace : kFollow);   // (a cut is there at once)
	const bool bCut = Seen != Current && !(S.bKeep && Seen >= 0);
	Seen = Current;
	const FVector Look = Aim + FVector(Side * S.Along.At(U), 0.0, S.Up.At(U));
	const FRotator Way(S.Pitch.At(U), -90.0 + Side * S.Yaw.At(U), S.Roll);
	Turned = bCut || S.bSnap ? Way : FMath::RInterpTo(Turned, Way, DeltaSeconds, kSwing);
	Rot = Turned;
	double Far = S.Far.At(U);
	if (bTwo)
	{
		const double Wide = FMath::Tan(FMath::DegreesToRadians(S.Fov.At(U) * 0.5));
		const FVector Half = Two.GetExtent();
		const double Across = Half.X * FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Rot.Yaw))) + Half.Y * FMath::Abs(FMath::Cos(FMath::DegreesToRadians(Rot.Yaw)));
		Far = FMath::Max3(Far, (Across + kRoomAcross) / Wide, (Half.Z + kRoomUp) * kWide / Wide);
		// (the nearer of the two is the bigger: no head is cut off by the picture's edge, however near it stands)
		const FRotationMatrix Eye(FRotator(Rot.Pitch, Rot.Yaw, 0.0));
		for (const ASDFighterActor* Body : {&Killer, &Victim})
		{
			const FVector To = Body->Mesh->GetBoneLocation(TEXT("head")) + FVector(0.0, 0.0, kCrown) - Look;
			const double Nearer = To | Eye.GetUnitAxis(EAxis::X);
			Far = FMath::Max3(Far, (FMath::Abs(To | Eye.GetUnitAxis(EAxis::Y)) + kHeadRoom) / Wide - Nearer,
				(FMath::Abs(To | Eye.GetUnitAxis(EAxis::Z)) + kHeadRoom) * kWide / Wide - Nearer);
		}
		Far = FMath::Min(Far, kBackMost);
	}
	Back = bCut ? Far : FMath::FInterpTo(Back, Far, DeltaSeconds, kFollow);
	Loc = Look + FRotationMatrix(Rot).GetUnitAxis(EAxis::Y) * S.Aside.At(U) - Rot.Vector() * Back * (1.0 - kCreep * (1.0 - FMath::Exp(-Over * 3.0 / kCreepFor)));
	if (Loc.Z < S.Low)   // not under the floor; from there it still looks at what it looked at
	{
		Loc.Z = S.Low;
		Rot.Pitch = FMath::RadiansToDegrees(FMath::Atan2(Look.Z - Loc.Z, FVector::Dist2D(Look, Loc)));
	}
	if (!bCleared)
	{
		Clear.Begin(Killer.GetWorld(), (Killer.GetActorLocation() + Victim.GetActorLocation()) * 0.5);
		bCleared = true;
	}
	else if (bCut)
	{
		Clear.Cut();
	}
	Clear.Look(Loc, Rot, Look, FMath::Tan(FMath::DegreesToRadians(S.Fov.At(U) * 0.5)));
	Rot.Pitch += kSway * Wander(Time * kSwayPace, 0) + kShake * Shake * Wander(Time * kShakePace, 1);
	Rot.Yaw += kSway * Wander(Time * kSwayPace, 2) + kShake * Shake * Wander(Time * kShakePace, 3);
	Rot.Roll += 0.6f * kShake * Shake * Wander(Time * kShakePace, 4);
	const FVector Sharp = S.Focus == TEXT("killer") ? Killer.Mesh->GetBoneLocation(TEXT("head")) : S.Focus == TEXT("victim") ? Victim.Mesh->GetBoneLocation(TEXT("head")) : Aim;
	if (!Lamp.IsValid())
	{
		Lamp = Killer.GetWorld()->SpawnActor<APointLight>();
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->Tags.AddUnique(USDFateStage::KeepTag);
		Lamp->PointLightComponent->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->PointLightComponent->SetLightColor(kLampColor);
		Lamp->PointLightComponent->SetSourceRadius(25.f);
		Lamp->PointLightComponent->SetCastShadows(false);
	}
	// beside the camera and above it, on the side away from the statue's warm light
	Lamp->SetActorLocation(FMath::Lerp(Look, Loc, 0.7) + FVector(0.0, 70.0, 60.0));
	// (as far as the shot needs, once a shot: the engine keeps a light's old reach in its scene when that is changed as
	// it runs, and a development build then stops for most of a second to report it; made anew it is right)
	if (bCut)
	{
		Lamp->PointLightComponent->AttenuationRadius = float(Back) * 1.6f;
		Lamp->PointLightComponent->MarkRenderStateDirty();
	}
	Lamp->PointLightComponent->SetIntensity(float(S.Light) * LampStrength);
	const double Away = FMath::Max(20.0, (Sharp - Loc) | Rot.Vector());
	FocusAway = S.bKeep ? FMath::FInterpTo(FocusAway, Away, DeltaSeconds, kPull) : Away;
}

void FSDKillFilm::StageBodies(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side)
{
	const FShot& S = Now();
	Killer.SetActorLocation(FVector(Side * S.KillerAt.At(Moved()), 0.0, 0.0));
	Victim.SetActorLocation(FVector(Side * S.VictimAt.At(Moved()), 0.0, 0.0));
	if (Seen != Current)   // (a cut: the camera looks for their bones where they are now, not where they were a frame ago)
	{
		for (ASDFighterActor* Body : {&Killer, &Victim})
		{
			Body->Mesh->TickAnimation(0.f, false);
			Body->Mesh->RefreshBoneTransforms();
		}
	}
}

void FSDKillFilm::CutHead(ASDFighterActor& Victim, double Side, double Seconds)
{
	if (HeadCut < 0.0 || Beat() < HeadCut)
	{
		return;
	}
	if (!Head.IsValid())
	{
		if (HeadClock >= HeadCut)   // (this body has no head of its own to cut)
		{
			return;
		}
		// (it looks at the one who did it, who has gone through to its other side)
		Head = ASDCutHead::Cut(*Victim.Shown(), -Side);
		if (ASDBlood* Blood = ASDBlood::In(Victim.GetWorld()))
		{
			// a flat sheet along the blade's way, then only a little running from the cut: the head is still on
			const FVector Neck = Victim.Mesh->GetBoneLocation(TEXT("head"));
			Blood->Splash(Neck, FVector(Side, 0.25, 0.12), 520.0, 0.16, 26, FVector(0.0, 5.0, 0.0));
			Blood->Pour(Victim.Mesh, TEXT("neck_01"), Victim.Mesh->GetSocketTransform(TEXT("neck_01")).InverseTransformPosition(Neck), FVector(-Side * 0.5, 0.6, 0.0), 35.0, 0.6, FMath::Min(HeadFalls - HeadCut, 1.0), 26.0);
		}
		return;
	}
	if (Beat() >= HeadFalls && !Head->IsFalling())
	{
		const APlayerCameraManager* Eye = UGameplayStatics::GetPlayerCameraManager(&Victim, 0);
		const double Here = Eye && Eye->GetCameraLocation().Y < Victim.GetActorLocation().Y ? -1.0 : 1.0;   // the camera's side
		if (!HeadFlies.IsNearlyZero())
		{
			Head->Fly(FVector(Side * HeadFlies.X, -Here * HeadFlies.Y, HeadFlies.Z));
		}
		Head->Fall(Here);   // (one that flies is falling already)
		if (ASDBlood* Blood = ASDBlood::In(Victim.GetWorld()))   // the heart goes on for a few beats
		{
			// (staged: the body kneels with its head hung forward, so out of the neck itself and more upright, and over before the body falls)
			const FVector Neck = FMath::Lerp(Victim.Mesh->GetBoneLocation(TEXT("neck_01")), Victim.Mesh->GetBoneLocation(TEXT("head")), IsStaged() ? 0.4 : 1.0);
			Blood->Pour(Victim.Mesh, TEXT("neck_01"), Victim.Mesh->GetSocketTransform(TEXT("neck_01")).InverseTransformPosition(Neck), FVector(-Side * (IsStaged() ? 0.08 : 0.25), 0.12, 1.0), IsStaged() ? 400.0 : 230.0, 0.13, IsStaged() ? 0.9 : 1.5, IsStaged() ? 260.0 : 95.0, 2.6);
		}
	}
	Head->Advance(Seconds);
}

void FSDKillFilm::Light(ASDFighterActor& Killer, ASDFighterActor& Victim)
{
	const FShot& S = Now();
	if (!Lamps.IsValid())
	{
		if (S.Key <= 0.0)
		{
			return;
		}
		AActor* Holder = Killer.GetWorld()->SpawnActor<AActor>();
		USceneComponent* Root = NewObject<USceneComponent>(Holder);
		Holder->SetRootComponent(Root);
		Root->RegisterComponent();
		Holder->Tags.AddUnique(USDFateStage::KeepTag);
		Lamps = Holder;
		Reached[0] = &Killer;
		Reached[1] = &Victim;
		for (int32 i = 0; i < 2; ++i)
		{
			Lights[i].Make(Holder, i + 1);
			FSDFaceLight::Reach(*Reached[i], i + 1);
		}
	}
	const double ToUs = 90.0;   // the camera's side of the stage
	const float Lit = FMath::Max(1.f, LampStrength) / FMath::Sqrt(Lift);   // (what lifts the shadows must not burn out what is lit)
	// (in the garden, its own light 90000 times ours, they were not seen at all)
	const ASDFighterActor* Bodies[] = {&Killer, &Victim};
	for (int32 i = 0; i < 2; ++i)
	{
		Lights[i].Aim(Bodies[i]->Mesh->GetBoneLocation(TEXT("head")), ToUs, S.LitFrom);
		Lights[i].SetStrength(Lit * float(S.Key), Lit * float(S.Rim));
	}
}

void FSDKillFilm::Dress(UCameraComponent& Camera) const
{
	Camera.SetFieldOfView(float(Now().Fov.At(Moved())) * (1.f - kJump * Shake));
	Camera.bConstrainAspectRatio = true;
	Camera.AspectRatio = kWide;
	FPostProcessSettings& Lens = Camera.PostProcessSettings;
	Lens.bOverride_DepthOfFieldFocalDistance = true;
	Lens.DepthOfFieldFocalDistance = float(FocusAway);
	Lens.bOverride_DepthOfFieldSensorWidth = true;
	Lens.DepthOfFieldSensorWidth = FMath::Max(1.f, kSensor * float(Now().Blur));
	Lens.MotionBlurAmount = FMath::Min(Lens.MotionBlurAmount, kSmear);   // (the fight's camera sets its own again)
	Lens.bOverride_SceneColorTint = true;
	Lens.SceneColorTint = Time < kDark ? FLinearColor::Black : FLinearColor::White * (float(Now().Stage.At(Progress())) * Lift);
	Lens.bOverride_ColorSaturation = true;
	Lens.ColorSaturation = FVector4(1.f, 1.f, 1.f, float(Colour));
	Lens.bOverride_VignetteIntensity = true;
	Lens.VignetteIntensity = 0.7f;
	Lens.bOverride_FilmGrainIntensity = true;
	Lens.FilmGrainIntensity = 0.25f;
}

void FSDKillFilm::Undress(UCameraComponent& Camera)
{
	Camera.bConstrainAspectRatio = false;
	// (the engine works the picture's height out from this even when it is not held to it: left at the film's, every round
	// after the first execution was seen a third too close)
	Camera.AspectRatio = kScreen;
	FPostProcessSettings& Lens = Camera.PostProcessSettings;
	Lens.bOverride_DepthOfFieldFocalDistance = false;
	Lens.bOverride_DepthOfFieldSensorWidth = false;
	Lens.bOverride_SceneColorTint = false;
	Lens.bOverride_VignetteIntensity = false;
	Lens.bOverride_ColorSaturation = false;
	Lens.bOverride_FilmGrainIntensity = false;
}
