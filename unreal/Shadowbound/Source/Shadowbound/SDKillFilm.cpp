#include "SDKillFilm.h"

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/PointLight.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "SDFateStage.h"
#include "SDFighterActor.h"
#include "SDFiles.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	constexpr float kWide = 2.39f;       // a cinema picture: black above and below
	constexpr float kSensor = 60.f;      // mm: the sensor's width at a blur of 1 (a bigger one blurs more and lets in no more light)
	constexpr double kRoomAcross = 45.0; // cm of picture beyond the hips and heads of the two, across ...
	constexpr double kRoomUp = 26.0;     // ... and above and below
	constexpr double kBackMost = 950.0;
	constexpr double kLowest = 90.0;     // the camera stays this far up: over the temple garden's stone border
	constexpr double kFollow = 18.0;     // how quickly the picture goes after what it looks at ...
	constexpr double kFollowFace = 45.0; // ... and after a face: it stays sharp in the middle, whatever the body does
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
	constexpr double kFrame = 1.0 / 60.0;
	const FLinearColor kLampColor(0.75f, 0.86f, 1.f);
}

void FSDKillFilm::Stop()
{
	Shots.Reset();
	if (Lamp.IsValid())
	{
		Lamp->Destroy();
	}
}

bool FSDKillFilm::Start(const FString& Clip)
{
	Stop();
	// (read anew each time: a film can be changed while the game runs)
	FString Text;
	TSharedPtr<FJsonObject> Films;
	const TSharedPtr<FJsonObject>* Film = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (!FFileHelper::LoadFileToString(Text, *FSDFiles::At(TEXT("films.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Films) || !Films.IsValid()
		|| (!Films->TryGetObjectField(Clip, Film) && !Films->TryGetObjectField(TEXT("default"), Film)) || !(*Film)->TryGetArrayField(TEXT("shots"), List))
	{
		return false;
	}
	(*Film)->TryGetNumberField(TEXT("ends"), Ends);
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
		Read(TEXT("speed"), S.Speed);
		Read(TEXT("pose_rate"), S.PoseRate);
		Read(TEXT("up"), S.Up);
		Read(TEXT("yaw"), S.Yaw);
		Read(TEXT("pitch"), S.Pitch);
		Read(TEXT("far"), S.Far);
		Read(TEXT("along"), S.Along);
		Read(TEXT("aside"), S.Aside);
		Read(TEXT("fov"), S.Fov);
	}
	Current = 0;
	Seen = -1;
	Shake = 0.f;
	Time = Over = Waited = 0.0;
	Clock = Shots.Num() > 0 ? Shots[0].Starts : 0.0;
	return IsOn();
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

double FSDKillFilm::Speed() const
{
	return IsWaiting() ? 0.0 : IsOn() ? FMath::Clamp(Now().Speed.At(Progress()), 0.02, 1.0) : 1.0;
}

void FSDKillFilm::Advance(float DeltaSeconds, double ClipTime)
{
	if (!IsOn())
	{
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

void FSDKillFilm::View(const ASDFighterActor& Killer, const ASDFighterActor& Victim, double Side, float DeltaSeconds, FVector& Loc, FRotator& Rot)
{
	const FShot& S = Now();
	const double U = Moved();
	const FName Bone = S.Bone.IsEmpty() ? FName(TEXT("pelvis")) : FName(*S.Bone);
	const FVector K = Killer.Mesh->GetBoneLocation(Bone);
	const FVector V = Victim.Mesh->GetBoneLocation(Bone);
	FBox Two(ForceInit);
	for (const ASDFighterActor* Body : {&Killer, &Victim})
	{
		Two += Body->Mesh->GetBoneLocation(TEXT("head"));
		Two += Body->Mesh->GetBoneLocation(TEXT("pelvis"));
	}
	const bool bTwo = S.Who == TEXT("both");
	const FVector At = S.Who == TEXT("killer") ? K : S.Who == TEXT("victim") ? V : Two.GetCenter();
	Aim = Seen != Current ? At : FMath::VInterpTo(Aim, At, DeltaSeconds, S.Bone == TEXT("head") ? kFollowFace : kFollow);   // (a cut is there at once)
	const bool bCut = Seen != Current;
	Seen = Current;
	const FVector Look = Aim + FVector(Side * S.Along.At(U), 0.0, S.Up.At(U));
	Rot = FRotator(S.Pitch.At(U), -90.0 + Side * S.Yaw.At(U), S.Roll);
	double Far = S.Far.At(U);
	if (bTwo)
	{
		const double Wide = FMath::Tan(FMath::DegreesToRadians(S.Fov.At(U) * 0.5));
		const FVector Half = Two.GetExtent();
		const double Across = Half.X * FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Rot.Yaw))) + Half.Y * FMath::Abs(FMath::Cos(FMath::DegreesToRadians(Rot.Yaw)));
		Far = FMath::Clamp(FMath::Max((Across + kRoomAcross) / Wide, (Half.Z + kRoomUp) * kWide / Wide), Far, kBackMost);
	}
	Back = bCut ? Far : FMath::FInterpTo(Back, Far, DeltaSeconds, kFollow);
	Loc = Look + FRotationMatrix(Rot).GetUnitAxis(EAxis::Y) * S.Aside.At(U) - Rot.Vector() * Back * (1.0 - kCreep * (1.0 - FMath::Exp(-Over * 3.0 / kCreepFor)));
	if (Loc.Z < kLowest)   // not under the floor; from there it still looks at what it looked at
	{
		Loc.Z = kLowest;
		Rot.Pitch = FMath::RadiansToDegrees(FMath::Atan2(Look.Z - Loc.Z, FVector::Dist2D(Look, Loc)));
	}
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
	Lamp->PointLightComponent->SetIntensity(float(S.Light));
	FocusAway = FMath::Max(20.0, (Sharp - Loc) | Rot.Vector());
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
	Lens.SceneColorTint = Time < kDark ? FLinearColor::Black : FLinearColor::White;
	Lens.bOverride_VignetteIntensity = true;
	Lens.VignetteIntensity = 0.7f;
	Lens.bOverride_FilmGrainIntensity = true;
	Lens.FilmGrainIntensity = 0.25f;
}

void FSDKillFilm::Undress(UCameraComponent& Camera)
{
	Camera.bConstrainAspectRatio = false;
	FPostProcessSettings& Lens = Camera.PostProcessSettings;
	Lens.bOverride_DepthOfFieldFocalDistance = false;
	Lens.bOverride_DepthOfFieldSensorWidth = false;
	Lens.bOverride_SceneColorTint = false;
	Lens.bOverride_VignetteIntensity = false;
	Lens.bOverride_FilmGrainIntensity = false;
}
