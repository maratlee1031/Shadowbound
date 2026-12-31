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
#include "SDBlade.h"
#include "SDCutBody.h"
#include "SDCutHead.h"
#include "SDFateStage.h"
#include "SDFighterActor.h"
#include "SDGoreBits.h"
#include "SDFiles.h"
#include "SDPairFit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	constexpr double kLitForward = 1.7;   // times how far they stand back (their back is straighter too)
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
	constexpr double kFastest = 3.0;     // times its own speed: how fast a blow goes down at most
	// the flash of the last blow: gone this fast (1/s), so many times as bright, and so much white over all of it
	constexpr float kFlashFade = 15.f;
	constexpr float kFlashGain = 7.f;
	constexpr float kFlashWhite = 1.1f;
	constexpr double kDark = 0.07;       // seconds it opens black: the bodies take up their ready poses
	constexpr float kSmear = 0.3f;       // the shutter's blur: short, or every shake smears the whole picture
	// the last picture creeps in by this share, most of it in this many seconds
	constexpr double kCreep = 0.14;
	constexpr double kCreepFor = 5.0;
	// a number between -1 and 1 that wanders with T, another one for each Row
	float Wander(double T, int32 Row) { return 2.f * FMath::PerlinNoise1D(float(T) + 37.7f * Row); }
	constexpr double kPull = 7.0;        // how quickly the focus travels from one of the two to the other
	constexpr double kFrame = 1.0 / 60.0;
	const TCHAR* const kLastBlow = TEXT("last_blow");   // (among a film's sounds: USDFightSounds::LastBlow)
	const FLinearColor kLampColor(0.75f, 0.86f, 1.f);
}

void FSDKillFilm::Stop()
{
	Shots.Reset();
	if (Draws.IsValid())
	{
		Draws->LetArm();
	}
	Draws.Reset();
	Fx.Stop();
	Clear.End();
	Through.End();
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
	if (Halves.IsValid())
	{
		Halves->PutBack();
	}
	Halves.Reset();
	if (Torn.IsValid())
	{
		Torn->Destroy();
	}
	Torn.Reset();
	Pins.Reset();
	FSDPairFit::Reach(FString(), {});
	Shifted = ShiftedTo = FVector::ZeroVector;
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
	bOwnBlow = false;
	const TArray<TSharedPtr<FJsonValue>>* Heard = nullptr;
	if ((*Film)->TryGetArrayField(TEXT("sounds"), Heard))
	{
		for (const TSharedPtr<FJsonValue>& One : *Heard)
		{
			FHeard& Sound = Sounds.AddDefaulted_GetRef();
			Sound.bBeat = One->AsObject()->TryGetNumberField(TEXT("beat"), Sound.At);
			if (!Sound.bBeat) Sound.At = One->AsObject()->GetNumberField(TEXT("at"));
			Sound.Play = One->AsObject()->GetStringField(TEXT("play"));
			bOwnBlow |= Sound.Play == kLastBlow;
		}
	}
	Fx.Read(**Film);
	HeadCut = HeadFalls = LiftTo = -1.0;
	Raised = 0.0;
	Fist = NAME_None;
	LiftFrom = LiftBy = HeadClock = 0.0;
	Colour = 1.0;
	(*Film)->TryGetNumberField(TEXT("colour"), Colour);
	FlashAt = -1.0;
	Flash = 0.f;
	(*Film)->TryGetNumberField(TEXT("flash"), FlashAt);
	(*Film)->TryGetNumberField(TEXT("head_cut"), HeadCut);
	(*Film)->TryGetNumberField(TEXT("head_falls"), HeadFalls);
	FallsAt = HeadFalls;
	HeadFlies = FVector::ZeroVector;
	const TArray<TSharedPtr<FJsonValue>>* Flies = nullptr;
	if ((*Film)->TryGetArrayField(TEXT("head_flies"), Flies) && Flies->Num() == 3)   // cm/s: [on past the victim, away from the camera, up]
	{
		HeadFlies = FVector((*Flies)[0]->AsNumber(), (*Flies)[1]->AsNumber(), (*Flies)[2]->AsNumber());
	}
	const auto Three = [&Film](const TCHAR* Name, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* All = nullptr;
		if ((*Film)->TryGetArrayField(Name, All) && All->Num() == 3)
		{
			Out = FVector((*All)[0]->AsNumber(), (*All)[1]->AsNumber(), (*All)[2]->AsNumber());
		}
	};
	HoleAt = -1.0;
	HoleBone = NAME_None;
	const TArray<TSharedPtr<FJsonValue>>* Hole = nullptr;
	if ((*Film)->TryGetArrayField(TEXT("hole"), Hole) && Hole->Num() == 3)
	{
		HoleAt = (*Hole)[0]->AsNumber();
		HoleSize = (*Hole)[1]->AsNumber();
		HoleBone = FName(*(*Hole)[2]->AsString());
	}
	StainAt = -1.0;
	const TArray<TSharedPtr<FJsonValue>>* Stain = nullptr;
	if ((*Film)->TryGetArrayField(TEXT("stain"), Stain) && Stain->Num() == 7)
	{
		StainAt = (*Stain)[0]->AsNumber();
		StainBone = FName(*(*Stain)[1]->AsString());
		StainOff = FVector2D((*Stain)[2]->AsNumber(), (*Stain)[3]->AsNumber());
		StainSize = FVector((*Stain)[4]->AsNumber(), (*Stain)[5]->AsNumber(), (*Stain)[6]->AsNumber());
	}
	BodyCut = HeadBursts = -1.0;
	BodyParts = FVector(-60.0, 14.0, 24.0);
	BurstWay = FVector(260.0, 60.0, 320.0);
	(*Film)->TryGetNumberField(TEXT("body_cut"), BodyCut);
	(*Film)->TryGetNumberField(TEXT("head_bursts"), HeadBursts);
	Three(TEXT("body_parts"), BodyParts);
	Three(TEXT("burst"), BurstWay);
	if (HeadBursts >= 0.0)
	{
		HeadCut = HeadFalls = FallsAt = HeadBursts;
	}
	if (bKeepHead)
	{
		HeadCut = HeadFalls = BodyCut = HeadBursts = HoleAt = -1.0;
		HoleBone = NAME_None;
		Fx.Stop();
	}
	ReadHolds(**Film, Clip);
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
		S.bThrough = O->HasField(TEXT("through"));
		Read(TEXT("through"), S.Through);
		S.ThroughBone = TEXT("spine_02");
		O->TryGetStringField(TEXT("through_bone"), S.ThroughBone);
		O->TryGetBoolField(TEXT("stays"), S.bStays);
		S.bDraws = O->HasField(TEXT("draw"));
		Read(TEXT("draw"), S.Draw);
		O->TryGetNumberField(TEXT("back"), S.Back);
		O->TryGetNumberField(TEXT("lean"), S.Lean);
		O->TryGetBoolField(TEXT("keep"), S.bKeep);
		O->TryGetBoolField(TEXT("bust"), S.bBust);
		O->TryGetBoolField(TEXT("hero"), S.bHero);
		O->TryGetNumberField(TEXT("glide"), S.Glide);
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

void FSDKillFilm::ReadHolds(const FJsonObject& Film, const FString& Clip)
{
	const TArray<TSharedPtr<FJsonValue>>* All = nullptr;
	const auto Vector = [](const FJsonObject& O, const TCHAR* Name)
	{
		const TArray<TSharedPtr<FJsonValue>>* V = nullptr;
		return O.TryGetArrayField(Name, V) && V->Num() == 3 ? FVector((*V)[0]->AsNumber(), (*V)[1]->AsNumber(), (*V)[2]->AsNumber()) : FVector::ZeroVector;
	};
	if (Film.TryGetArrayField(TEXT("pins"), All))
	{
		for (const TSharedPtr<FJsonValue>& Value : *All)
		{
			const FJsonObject& O = *Value->AsObject();
			FPin& P = Pins.AddDefaulted_GetRef();
			FString Bone(TEXT("spine_03"));
			O.TryGetNumberField(TEXT("from"), P.From);
			O.TryGetNumberField(TEXT("to"), P.To);
			O.TryGetNumberField(TEXT("in"), P.In);
			O.TryGetNumberField(TEXT("out"), P.Out);
			O.TryGetStringField(TEXT("bone"), Bone);
			O.TryGetStringField(TEXT("blade"), P.Blade);
			O.TryGetBoolField(TEXT("flat"), P.bFlat);
			P.Bone = FName(*Bone);
			P.By = Vector(O, TEXT("by"));
			const TArray<TSharedPtr<FJsonValue>>* Along = nullptr;
			if (O.TryGetArrayField(TEXT("at"), Along))
			{
				for (const TSharedPtr<FJsonValue>& Key : *Along)
				{
					P.At.Add(FVector2D(Key->AsArray()[0]->AsNumber(), Key->AsArray()[1]->AsNumber()));
				}
			}
		}
	}
	TArray<FSDPairFit::FReach> Reaches;
	if (Film.TryGetArrayField(TEXT("reach"), All))
	{
		for (const TSharedPtr<FJsonValue>& Value : *All)
		{
			const FJsonObject& O = *Value->AsObject();
			FSDPairFit::FReach& R = Reaches.AddDefaulted_GetRef();
			O.TryGetNumberField(TEXT("from"), R.From);
			O.TryGetNumberField(TEXT("to"), R.To);
			O.TryGetNumberField(TEXT("ease"), R.Ease);
			O.TryGetNumberField(TEXT("tips"), R.Tips);
			O.TryGetNumberField(TEXT("in"), R.In);
			R.Hands = Vector(O, TEXT("hands"));
		}
	}
	FSDPairFit::Reach(Clip, Reaches);
}

void FSDKillFilm::Pin(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side)
{
	if (Pins.IsEmpty() || IsStaged())
	{
		return;
	}
	// (the fight puts it on its own place again each time it goes on: not in every picture)
	const FVector Own = Victim.GetActorLocation().Equals(ShiftedTo, 0.01) ? ShiftedTo - Shifted : Victim.GetActorLocation();
	FVector Off = FVector::ZeroVector;
	double All = 0.0;
	bool bPosed = false;
	for (const FPin& P : Pins)
	{
		const double Share = FMath::SmoothStep(P.From - P.In, P.From, Clock) * (1.0 - FMath::SmoothStep(P.To, P.To + P.Out, Clock));
		if (Share <= 0.0)
		{
			continue;
		}
		FVector Way(Side * P.By.X, Side * P.By.Y, P.By.Z);
		if (P.At.Num() > 0)
		{
			if (!bPosed)
			{
				bPosed = true;
				Victim.SetActorLocation(Own);
				Killer.PoseNow();
				Victim.PoseNow();
			}
			double Along = P.At[0].Y;
			for (int32 i = 1; i < P.At.Num(); ++i)
			{
				Along = Clock >= P.At[i - 1].X ? FMath::Lerp(P.At[i - 1].Y, P.At[i].Y, FMath::Clamp((Clock - P.At[i - 1].X) / FMath::Max(1e-3, P.At[i].X - P.At[i - 1].X), 0.0, 1.0)) : Along;
			}
			FVector On = FVector::ZeroVector;
			int32 Count = 0;
			for (const UMeshComponent* Blade : Killer.LongProps())
			{
				if (P.Blade.IsEmpty() || Blade->GetAttachSocketName().ToString().EndsWith(TEXT("_") + P.Blade))
				{
					FVector Hilt, Tip;
					FSDBlade::Ends(Blade, Hilt, Tip);
					On += Blade->GetComponentTransform().TransformPosition(FMath::Lerp(Hilt, Tip, Along));
					++Count;
				}
			}
			Way += Count > 0 ? On / Count - Victim.Mesh->GetBoneLocation(P.Bone) : FVector::ZeroVector;
		}
		Off += FVector(Way.X, Way.Y, P.bFlat ? 0.0 : Way.Z) * Share;
		All += Share;
	}
	Shifted = All > 1.0 ? Off / All : Off;
	ShiftedTo = Own + Shifted;
	Victim.SetActorLocation(ShiftedTo);
}

void FSDKillFilm::Hold(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side, double ClipTime)
{
	if (IsOn() && !IsWaiting())
	{
		Clock = ClipTime;
		Pin(Killer, Victim, Side);
	}
}

TArray<FString> FSDKillFilm::TakeSounds()
{
	TArray<FString> Due;
	for (int32 i = Sounds.Num() - 1; i >= 0 && IsOn(); --i)
	{
		if (Sounds[i].At <= (Sounds[i].bBeat ? Beat() : Time))
		{
			Due.Add(Sounds[i].Play);
			if (Sounds[i].Play == kLastBlow)
			{
				Knock(1.35f);
			}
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
	return IsWaiting() ? 0.0 : IsOn() ? FMath::Clamp(Now().Speed.At(Progress()), 0.02, kFastest) : 1.0;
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
	Pin(Killer, Victim, Side);
	MakeHole(Killer, Victim, Side);
	Stain(Killer);
	CutBody(Victim, Side, FMath::Max(0.0, Beat() - HeadClock));
	CutHead(Victim, Side, FMath::Max(0.0, Beat() - HeadClock));
	{
		const APlayerCameraManager* Eye = UGameplayStatics::GetPlayerCameraManager(&Victim, 0);
		if (Torn.IsValid())
		{
			Torn->Advance(FMath::Max(0.0, Beat() - HeadClock));
		}
		Fx.Advance(IsWaiting() ? -1.0 : Beat(), FMath::Max(0.0, Beat() - HeadClock), DeltaSeconds, Killer, Victim, Side, Eye && Eye->GetCameraLocation().Y < Victim.GetActorLocation().Y ? -1.0 : 1.0);
	}
	HeadClock = Beat();
	Flash *= FMath::Exp(-DeltaSeconds * kFlashFade);
	if (FlashAt >= 0.0 && Beat() >= FlashAt)
	{
		FlashAt = -1.0;
		Flash = 1.f;
	}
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
	const FVector At = S.Bone == TEXT("hole") ? Victim.Mesh->GetSocketTransform(HoleBone).TransformPosition(Mouth) : S.Who == TEXT("killer") ? K : S.Who == TEXT("victim") ? V : Two.GetCenter();
	Aim = Seen != Current && !(S.bKeep && Seen >= 0) ? At : FMath::VInterpTo(Aim, At, DeltaSeconds, S.Glide > 0.0 ? S.Glide : S.Bone == TEXT("head") ? kFollowFace : kFollow);   // (a cut is there at once)
	const bool bCut = Seen != Current && !(S.bKeep && Seen >= 0);
	Seen = Current;
	const FVector Look = Aim + FVector(Side * S.Along.At(U), 0.0, S.Up.At(U));
	const FRotator Way(S.Pitch.At(U), -90.0 + Side * S.Yaw.At(U), S.Roll);
	Turned = bCut || S.bSnap ? Way : FMath::RInterpTo(Turned, Way, DeltaSeconds, S.Glide > 0.0 ? S.Glide : kSwing);
	Rot = Turned;
	Light(Killer, Victim, Side);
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
	Back = bCut ? Far : FMath::FInterpTo(Back, Far, DeltaSeconds, S.Glide > 0.0 ? S.Glide : kFollow);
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
	// (a hole in the one before the camera: from the first shot it could be in, so that there is a picture when it is made)
	if (S.bStaged && !HoleBone.IsNone() && S.Who != TEXT("killer"))
	{
		Through.Look(Victim, Loc, Rot, float(S.Fov.At(U)) * (1.f - kJump * Shake));
	}
	else
	{
		Through.End();
	}
}

void FSDKillFilm::Leave(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side, float DeltaSeconds, double Left, const FVector& Loc, const FRotator& Rot, const FVector& Look, float Fov)
{
	if (!IsOn())
	{
		return;
	}
	Time += DeltaSeconds;
	HeadClock += DeltaSeconds;
	if (Torn.IsValid())
	{
		Torn->Advance(DeltaSeconds);
	}
	if (Halves.IsValid())
	{
		Halves->Advance(DeltaSeconds);
	}
	if (Head.IsValid())
	{
		Head->Advance(DeltaSeconds);
	}
	Fx.Advance(HeadClock, DeltaSeconds, DeltaSeconds, Killer, Victim, Side, Loc.Y < Victim.GetActorLocation().Y ? -1.0 : 1.0);
	Clear.Look(Loc, Rot, Look, FMath::Tan(FMath::DegreesToRadians(Fov * 0.5)));
	Through.End();
	Light(Killer, Victim, Side, Left);
	if (Lamp.IsValid())
	{
		Lamp->PointLightComponent->SetIntensity(float(Now().Light * Left) * LampStrength);
	}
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
	if (S.bThrough)
	{
		Victim.PoseNow();
		if (!Draws.IsValid())
		{
			Draws = &Killer;
			Killer.PoseNow();
			Fist = Side * Killer.Mesh->GetBoneLocation(TEXT("hand_r")).X > Side * Killer.Mesh->GetBoneLocation(TEXT("hand_l")).X ? TEXT("hand_r") : TEXT("hand_l");   // (whichever goes through them)
		}
		Killer.StandBack(Fist == TEXT("hand_r") ? TEXT('r') : TEXT('l'), FVector(-Side * S.Back, 0.0, 0.0), S.Lean);
		Killer.PoseNow();
		const bool bRight = Fist == TEXT("hand_r");
		const FVector Hand = Killer.Mesh->GetBoneLocation(Fist), Sleeve = Hand - Killer.Mesh->GetBoneLocation(bRight ? TEXT("lowerarm_r") : TEXT("lowerarm_l"));
		// (the arm slopes: what slides farther onto it goes along it, or it would leave the hole)
		const double Slid = (S.Through.At(Moved()) - S.Through.At(0.0)) / FMath::Max(5.0, Sleeve.X * Side);
		const FVector On = Hand - FVector(Side * S.Through.At(Moved()), Sleeve.Y * Slid, Sleeve.Z * Slid) - Victim.Mesh->GetBoneLocation(FName(*S.ThroughBone));
		Victim.AddActorWorldOffset(FVector(On.X, On.Y, FMath::Clamp(On.Z, 0.0, 30.0)));   // (up off its feet, never into the floor)
		Stood = Victim.GetActorLocation();
		// (an arm that is too low for them: whoever it belongs to stands higher. No feet are in these pictures)
		Raised = FMath::Clamp(-On.Z, 0.0, 60.0);
		Killer.AddActorWorldOffset(FVector(0.0, 0.0, Raised));
		ArmWas[0] = Killer.Mesh->GetSocketTransform(bRight ? TEXT("upperarm_r") : TEXT("upperarm_l"));
		ArmWas[1] = Killer.Mesh->GetSocketTransform(bRight ? TEXT("lowerarm_r") : TEXT("lowerarm_l"));
		ArmWas[2] = Killer.Mesh->GetSocketTransform(Fist);
		FistWas = (ArmWas[2].GetLocation() + Killer.Mesh->GetBoneLocation(bRight ? TEXT("middle_02_r") : TEXT("middle_02_l"))) * 0.5;
		HoleWas = Victim.Mesh->GetBoneLocation(FName(*S.ThroughBone));
	}
	else if (S.bStays)
	{
		Victim.SetActorLocation(FVector(Stood.X, Stood.Y, Stood.Z * (1.0 - FMath::SmoothStep(0.0, 0.35, Waited))));
		Stood.Z = Waited >= S.Hold ? 0.0 : Stood.Z;
		Killer.AddActorWorldOffset(FVector(0.0, 0.0, Raised));
	}
	if (S.bDraws && Draws.IsValid())
	{
		const FVector Hole = Victim.Mesh->GetBoneLocation(FName(*S.ThroughBone));
		const double U = Progress();   // (it sticks a little, then gives)
		FVector By = FVector(0.0, Hole.Y - HoleWas.Y, Hole.Z - HoleWas.Z)   // (whoever it is in sinks: it goes with the hole)
			+ (ArmWas[1].GetLocation() - ArmWas[2].GetLocation()).GetSafeNormal() * S.Draw.At(U * U * (3.0 - 2.0 * U));
		// whatever part of it is in the hole is in its middle: they sink and turn round it
		if (Fist != NAME_None && !HoleBone.IsNone())
		{
			const FVector Middle = Victim.Mesh->GetSocketTransform(HoleBone).TransformPosition(Mouth);
			const FVector Line[3] = {ArmWas[1].GetLocation() + By, ArmWas[2].GetLocation() + By, FistWas + By};
			const int32 i = (Middle.X - Line[1].X) * Side > 0.0 ? 1 : 0;
			const double Along = (Line[i + 1].X - Line[i].X) * Side;
			const FVector In = Along > 1.0 ? FMath::Lerp(Line[i], Line[i + 1], FMath::Clamp((Middle.X - Line[i].X) * Side / Along, 0.0, 1.0)) : Line[i + 1];
			By += FVector(0.0, Middle.Y - In.Y, Middle.Z - In.Z) * FMath::SmoothStep(0.0, 0.3, U);
		}
		FTransform Out[3] = {ArmWas[0], ArmWas[1], ArmWas[2]};
		for (FTransform& Bone : Out)
		{
			Bone.AddToTranslation(By);
		}
		Killer.AddActorWorldOffset(FVector(-Side * S.Back, 0.0, 0.0));
		Killer.DrawArm(Fist == TEXT("hand_r") ? TEXT('r') : TEXT('l'), Out, S.Lean);
		Killer.PoseNow();
	}
	else if (Draws.IsValid() && !S.bThrough)
	{
		Draws->LetArm();
		Draws.Reset();
		Killer.PoseNow();
	}
}

void FSDKillFilm::Stain(ASDFighterActor& Killer)
{
	ASDBlood* Blood = StainAt >= 0.0 && Beat() >= StainAt ? ASDBlood::In(Killer.GetWorld()) : nullptr;
	if (Blood)
	{
		StainAt = -1.0;
		Blood->Stain(*Killer.Shown(), StainBone, StainOff.X, StainOff.Y, float(StainSize.X), float(StainSize.Y), float(StainSize.Z));
	}
}

void FSDKillFilm::MakeHole(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side)
{
	if (HoleAt < 0.0 || Beat() < HoleAt)
	{
		return;
	}
	HoleAt = -1.0;
	ASDBlood* Blood = ASDBlood::In(Victim.GetWorld());
	if (!Blood)
	{
		return;
	}
	// torn open on both sides: in at the front, out at the back, where most of it goes
	constexpr double kThick = 13.0;
	const FVector Middle = Victim.Mesh->GetBoneLocation(HoleBone);
	const FVector On(Side, 0.0, 0.0);
	FVector Front = Middle - On * kThick, Back = Middle + On * kThick;
	if (!Fist.IsNone())   // (right where the arm goes in and comes out: it slopes)
	{
		const bool bRight = Fist == TEXT("hand_r");
		const FVector Elbow = Killer.Mesh->GetBoneLocation(bRight ? TEXT("lowerarm_r") : TEXT("lowerarm_l")), Hand = Killer.Mesh->GetBoneLocation(Fist);
		const auto Crosses = [&](const FVector& Skin)
		{
			const double Along = (Hand.X - Elbow.X) * Side;
			return Along > 5.0 ? FMath::Lerp(Elbow, Hand, FMath::Clamp((Skin.X - Elbow.X) * Side / Along, -1.0, 1.0)) : Skin;
		};
		Front = Crosses(Front);
		Back = Crosses(Back);
	}
	Mouth = Victim.Mesh->GetSocketTransform(HoleBone).InverseTransformPosition(Back);
	ASDBlood::FGash Shape;
	Shape.Kind = Fist.IsNone() ? ASDBlood::FGash::Burst : ASDBlood::FGash::Through;   // (the clothes round it, soaked, and what runs down)
	Shape.Long = Shape.Wide = float(HoleSize);
	Shape.Deep = float(HoleSize) * (Fist.IsNone() ? 1.6f : 0.9f);
	Shape.Runs = 55.f;
	Shape.Into = 8.f;
	if (Fist.IsNone())
	{
		Blood->Gash(Victim.Mesh, HoleBone, Back, On, Shape, 1.0);
		Shape.Long = Shape.Wide = float(HoleSize) * 0.85f;
		Blood->Gash(Victim.Mesh, HoleBone, Front, -On, Shape, 1.0);
	}
	else   // (right through whatever they wear, and it is looked at)
	{
		Shape.bWorn = true;
		Blood->Gash(Victim.Shown(), HoleBone, Back, On, Shape, 1.0);
	}
	Blood->Splash(Back, On + FVector(0.0, 0.0, 0.25), 620.0, 0.45, 90, FVector::ZeroVector, 0.7f);
	Blood->Pool(FVector(Middle.X + Side * 60.0, Middle.Y, 0.0), 30.f);
	// ... and all over the arm
	if (!Fist.IsNone())
	{
		const FName Elbow = Fist == TEXT("hand_r") ? TEXT("lowerarm_r") : TEXT("lowerarm_l");
		const FVector Hand = Killer.Mesh->GetBoneLocation(Fist), Arm = Hand - Killer.Mesh->GetBoneLocation(Elbow);
		Blood->Wound(Killer.Mesh, Fist, Hand + Arm * 0.3, On, 1.6f, false, 0.f);
		Blood->Wound(Killer.Mesh, Elbow, Hand - Arm * 0.3, On, 1.6f, false, 0.f);
		Blood->Pour(Killer.Mesh, Fist, FVector::ZeroVector, FVector(0.0, 0.0, -1.0), 30.0, 0.4, 2.2, 26.0);
	}
	if (ASDGoreBits* Bits = Victim.GetWorld()->SpawnActor<ASDGoreBits>())
	{
		Bits->Burst(Back + On * 6.0, FVector(Side * 420.0, 0.0, 170.0), 0.55, 22, 2.6);
		Torn = Bits;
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
			Blood->Splash(Neck, FVector(Side, 0.25, 0.12), 520.0, 0.16, Fx.HasBlood() ? 12 : 26, FVector(0.0, 5.0, 0.0), Fx.HasBlood() ? 0.5f : 1.f);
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
		if (HeadBursts >= 0.0)
		{
			Head->Burst(FVector(Side * BurstWay.X, Here * BurstWay.Y, BurstWay.Z));
		}
		Head->Fall(Here);   // (one that flies is falling already)
		if (ASDBlood* Blood = ASDBlood::In(Victim.GetWorld()))   // the heart goes on for a few beats
		{
			// (staged: the body kneels with its head hung forward, so out of the neck itself and more upright, and over before the body falls)
			const FVector Neck = FMath::Lerp(Victim.Mesh->GetBoneLocation(TEXT("neck_01")), Victim.Mesh->GetBoneLocation(TEXT("head")), IsStaged() ? 0.4 : 1.0);
			Blood->Pour(Victim.Mesh, TEXT("neck_01"), Victim.Mesh->GetSocketTransform(TEXT("neck_01")).InverseTransformPosition(Neck), FVector(-Side * (IsStaged() ? 0.08 : 0.25), 0.12, 1.0), IsStaged() ? 400.0 : 230.0, 0.13, IsStaged() ? 0.9 : 1.5, IsStaged() ? 260.0 : 95.0, 2.6);
			if (!IsStaged())
			{
				// and out of the neck in streams, up and over, in time with the heart
				const FVector In = Victim.Mesh->GetSocketTransform(TEXT("neck_01")).InverseTransformPosition(Neck);
				const int32 kStreams = Fx.HasBlood() ? 3 : 14;   // (thin ones, in a fan: the lower, the slower)
				for (int32 i = 0; i < kStreams; ++i)
				{
					const double Round = i * 2.4, Out = 0.12 + 0.5 * FMath::Sqrt(double(i) / kStreams);
					Blood->Jet(Victim.Mesh, TEXT("neck_01"), In + FVector(FMath::FRandRange(-1.5, 1.5)), FVector(Out * FMath::Cos(Round), Out * FMath::Sin(Round), 1.0), 400.0 - 20.0 * i + FMath::FRandRange(-20.0, 20.0),
						2.6 - 0.08 * i, 2.1, 0.26f + 0.26f * FMath::FRand());
				}
				Blood->Splash(Neck, FVector(Side * 0.3, Here * 0.35, 1.0), 430.0, 0.35, Fx.HasBlood() ? 40 : 120, FVector::ZeroVector, Fx.HasBlood() ? 0.4f : 0.8f);
				if (HeadBursts >= 0.0 && !Fx.HasBlood())
				{
					Blood->Splash(Neck + FVector(0.0, 0.0, 10.0), FVector(Side * BurstWay.X, Here * BurstWay.Y, BurstWay.Z), 620.0, 0.75, 130, FVector::ZeroVector, 0.9f);
					Blood->Splash(Neck + FVector(0.0, 0.0, 10.0), FVector(0.0, 0.0, 1.0), 380.0, 1.0, 80, FVector::ZeroVector, 0.7f);
				}
			}
		}
	}
	Head->Advance(Seconds);
}

void FSDKillFilm::CutBody(ASDFighterActor& Victim, double Side, double Seconds)
{
	if (BodyCut < 0.0 || Beat() < BodyCut)
	{
		return;
	}
	if (!Halves.IsValid())
	{
		if (HeadClock >= BodyCut)   // (this body has no waist to cut)
		{
			return;
		}
		Halves = ASDCutBody::Cut(*Victim.Shown());
		if (!Halves.IsValid())
		{
			return;
		}
		const APlayerCameraManager* Eye = UGameplayStatics::GetPlayerCameraManager(&Victim, 0);
		const double Here = Eye && Eye->GetCameraLocation().Y < Victim.GetActorLocation().Y ? -1.0 : 1.0;
		Halves->Part(FVector(Side * BodyParts.X, Here * BodyParts.Y, 0.0), BodyParts.Z, 0.35);
		if (ASDBlood* Blood = ASDBlood::In(Victim.GetWorld()))
		{
			// a sheet along the cut, then streams out of both halves
			const FVector At = Halves->Upper();
			Blood->Splash(At, FVector(Side, 0.3 * Here, 0.1), 560.0, 0.3, 90, FVector(0.0, 14.0, 0.0), 0.7f);
			const FName Bone(TEXT("spine_02"));
			const FVector In = Victim.Mesh->GetSocketTransform(Bone).InverseTransformPosition(At);
			for (int32 i = 0; i < 7; ++i)
			{
				const FVector Off(FMath::FRandRange(-9.0, 9.0), FMath::FRandRange(-9.0, 9.0), 0.0);
				Blood->Jet(Victim.Mesh, Bone, In + Off, FVector(-Side * 0.6, FMath::FRandRange(-0.5, 0.5), 0.1), 70.0 + 40.0 * i, 2.4, i % 2 ? 2.2 : 0.0, 0.2f + 0.03f * i);
				if (USceneComponent* Legs = Halves->LegsCut())
				{
					Blood->Jet(Legs, NAME_None, Off * 0.02, FVector(FMath::FRandRange(-0.4, 0.4), FMath::FRandRange(-0.4, 0.4), 1.0), 90.0 + 35.0 * i, 2.4, 2.0, 0.2f + 0.03f * i);
				}
			}
			Blood->Pool(FVector(At.X, At.Y, 0.0), 40.f);
		}
	}
	Halves->Advance(Seconds);
}

void FSDKillFilm::Light(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side, double Left)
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
			if (!Ids[i].IsEmpty())
			{
				Lights[i].SetFighter(Ids[i]);
			}
			FSDFaceLight::Reach(*Reached[i], i + 1);
		}
	}
	const double ToUs = 90.0;   // the camera's side of the stage
	const float Lit = FMath::Max(1.f, LampStrength) / FMath::Sqrt(Lift);   // (what lifts the shadows must not burn out what is lit)
	// (in the garden, its own light 90000 times ours, they were not seen at all)
	const ASDFighterActor* Bodies[] = {&Killer, &Victim};
	for (int32 i = 0; i < 2; ++i)
	{
		// (whoever stands back from their own arm is lit where they would be without that: the fist was out of the light)
		const FVector Head = Bodies[i]->Mesh->GetBoneLocation(TEXT("head")) + FVector(i == 0 ? Side * S.Back * kLitForward : 0.0, 0.0, 0.0);
		if (S.bHero)
		{
			// (the way FSDHeroShot::Lit has it, for wherever the camera stands)
			constexpr double kTowardsUs = 30.0;
			const double From = Side * S.LitFrom;
			Lights[i].Aim(Head, Turned.Yaw + 180.0 + From * kTowardsUs, -From);
			Lights[i].SetStrength(FMath::Max(1.f, LampStrength) * float(S.Key * Left), FMath::Max(1.f, LampStrength) * float(S.Rim * Left));
			continue;
		}
		Lights[i].Aim(Head, ToUs, S.LitFrom);
		Lights[i].SetStrength(Lit * float(S.Key * Left), Lit * float(S.Rim * Left));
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
	Lens.MotionBlurAmount = FMath::Min(Lens.MotionBlurAmount, kSmear) * (1.f - FMath::Min(1.f, Shake));   // (none in the jolt of a blow: that is the picture to be seen; the fight's camera sets its own again)
	Lens.bOverride_SceneColorTint = true;
	const bool bHero = Now().bHero;
	const float Lit = float(Now().Stage.At(Progress())) * (bHero ? 1.f : Lift);
	Lens.SceneColorTint = Time < kDark ? FLinearColor::Black : FLinearColor(Lit, Lit, Lit);
	Lens.bOverride_ColorSaturation = true;
	Lens.ColorSaturation = FVector4(1.f, 1.f, 1.f, float(Colour) * (bHero ? FMath::Lerp(0.6f, 1.05f, Lit) : 1.f));
	const float White = Flash > 0.01f ? Flash : 0.f;
	Lens.bOverride_ColorGain = Lens.bOverride_ColorOffset = White > 0.f;
	Lens.ColorGain = FVector4(1.f, 1.f, 1.f, 1.f + kFlashGain * White);
	Lens.ColorOffset = FVector4(0.f, 0.f, 0.f, kFlashWhite * White * White);   // (the haze goes first, what is lit stays burnt out a little longer)
	Lens.bOverride_VignetteIntensity = !bHero;   // (the winner's picture is clean: no grain, no dark corners)
	Lens.VignetteIntensity = 0.7f;
	Lens.bOverride_FilmGrainIntensity = !bHero;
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
	Lens.bOverride_ColorGain = Lens.bOverride_ColorOffset = false;
	Lens.bOverride_FilmGrainIntensity = false;
}
