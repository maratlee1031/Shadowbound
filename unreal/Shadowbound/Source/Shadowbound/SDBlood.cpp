#include "SDBlood.h"

#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFateStage.h"
#include "SDPreload.h"

namespace
{
	const TCHAR* const kLook = TEXT("/Game/SD/Materials/M_Blood.M_Blood");
	const TCHAR* const kWound = TEXT("/Game/SD/Materials/M_Wound.M_Wound");
	const TCHAR* const kDrop = TEXT("/Engine/BasicShapes/Sphere.Sphere");   // 1 m across
	constexpr double kFall = 980.0;         // cm/s2
	constexpr double kAir = 2.1e-4;         // the air's hold on a drop of 1 cm radius, 1/cm (3/8 x air's density over blood's x 0.5)
	constexpr double kStep = 1.0 / 120.0;   // seconds
	constexpr double kFloor = 0.3;
	constexpr double kTears = 11.0;         // cm between two beads: the thread between them is torn
	constexpr double kPull = 26.0;          // 1/s2: what holds a thread together before that
	// drawn thicker than it flies the farther it is seen from, or none of it would show in a fight: at kNear cm as it is
	constexpr double kNear = 165.0;
	constexpr float kMostThick = 2.8f;
	constexpr float kShutter = 0.009f;      // seconds of its way a drop is drawn long
	constexpr float kLongest = 9.f;         // cm
	constexpr float kSpotStays = 100.f;     // seconds: as long as a round
	constexpr float kSpotDries = 2.f;       // ... the last of which it shrinks away in
	constexpr int32 kMostThreads = 420;
	constexpr int32 kMostSpots = 800;
	// what drips onto a spot that lies there makes it wider: a small pool under one who bleeds and stands still
	constexpr float kSoaked = 0.4f;         // how bright it is once it lies there (1: as it flies)
	constexpr double kSameSpot = 6.0;       // cm
	constexpr double kWidestSpot = 11.0;    // cm, half of it
	constexpr int32 kMostSources = 12;
	// a wound: its decal's half sizes (into the body, across, down: M_Wound's 20 x 60 cm), the opening 12 cm from its top
	const FVector kWoundSize(13.0, 10.0, 30.0);
	constexpr double kWoundDown = 18.0;
	constexpr double kWoundOut = 9.0;       // its middle, this far out from the bone
	constexpr double kSameWound = 9.0;      // cm: a blow nearer than this opens the old one again
	constexpr int32 kMostWounds = 7;        // on a body
	// drops a second from it: at once, how soon that is over (s), and from then on
	constexpr float kDripsFirst = 17.f, kDripsFor = 1.6f, kDripsOn = 3.2f;
}

ASDBlood::ASDBlood()
{
	PrimaryActorTick.bCanEverTick = false;
	Tags.Add(USDFateStage::KeepTag);   // (seen on the execution's black stage too)
	Liquid = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Liquid"));
	Lying = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Lying"));
	RootComponent = Liquid;
	Lying->SetupAttachment(Liquid);
	for (UInstancedStaticMeshComponent* Drawn : {Liquid.Get(), Lying.Get()})
	{
		Drawn->SetMobility(EComponentMobility::Movable);
		Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Drawn->SetCanEverAffectNavigation(false);
		Drawn->SetCastShadow(false);
		Drawn->SetAffectDistanceFieldLighting(false);
		Drawn->SetLightingChannels(true, true, true);   // (whatever lights the fighters lights it too)
		Drawn->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, kDrop));
		Drawn->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, kLook));
	}
}

void ASDBlood::WantAll(FSDPreload& Preload)
{
	Preload.Want(kLook);
	Preload.Want(kWound);
}

ASDBlood* ASDBlood::In(const UWorld* World)
{
	TActorIterator<ASDBlood> It(World);
	return It ? *It : nullptr;
}

void ASDBlood::Clear()
{
	Threads.Reset();
	Spots.Reset();
	Sources.Reset();
	for (const FWound& W : Wounds)
	{
		if (W.Mark.IsValid())
		{
			W.Mark->DestroyComponent();
		}
	}
	Wounds.Reset();
	bSpotsMove = true;
	Show();
}

void ASDBlood::Throw(const FVector& At, const FVector& V, double Wide, float Size)
{
	if (Threads.Num() >= kMostThreads)
	{
		Threads.RemoveAt(0);
	}
	// most of them near the way, a few far off it
	const double Off = FMath::Min(1.0, FMath::Abs(FMath::FRandRange(-1.0, 1.0) * FMath::FRandRange(0.2, 1.0)) * 1.4) * Wide;
	const FVector Way = FMath::Lerp(V.GetSafeNormal(1e-4, FVector::UpVector), FMath::VRand(), Off).GetSafeNormal(1e-4, FVector::UpVector);
	// those that go astray are the slow ones
	const double Fast = V.Size() * (1.0 - 0.45 * Off) * FMath::FRandRange(0.16, 1.0);   // (a stream from the wound on, not a cloud of its own)
	const int32 Count = FMath::RandRange(1, FMath::Clamp(FMath::RoundToInt32(Fast / 55.0), 1, 7));   // (slow, it would only be a lump)
	const FVector Sway = FMath::VRand() * Fast * 0.035;
	FThread& T = Threads.AddDefaulted_GetRef();
	for (int32 i = 0; i < Count; ++i)
	{
		FBead& B = T.Beads.AddDefaulted_GetRef();
		const double Back = double(i) / 7.0;
		B.P = At - Way * i * 0.7 + FMath::VRand() * 0.4;
		B.V = Way * Fast * (1.0 - 0.42 * Back) + Sway * FMath::Sin(i * 1.3) + FMath::VRand() * Fast * 0.02;
		// a heavy front, thin behind it
		B.R = Size * (i == 0 ? 1.f : FMath::FRandRange(0.38f, 0.55f)) * (Count == 1 ? FMath::FRandRange(0.4f, 0.9f) : 1.f);
	}
}

void ASDBlood::Splash(const FVector& At, const FVector& Way, double Speed, double Wide, int32 Count, const FVector& Along)
{
	const FVector To = Way.GetSafeNormal(1e-4, FVector::UpVector);
	for (int32 i = 0; i < Count; ++i)
	{
		Throw(At + Along * FMath::FRandRange(-1.0, 1.0), To * Speed, Wide, FMath::Lerp(0.3f, 0.95f, FMath::Square(FMath::FRand())));   // (most of them fine)
	}
	// and a fine spray, soon stopped by the air
	for (int32 i = 0; i < Count * 3; ++i)
	{
		Throw(At + Along * FMath::FRandRange(-1.0, 1.0), To * Speed * 1.3, FMath::Min(1.0, Wide * 1.3), FMath::FRandRange(0.13f, 0.28f));
	}
}

void ASDBlood::Pour(USceneComponent* From, FName Bone, const FVector& Offset, const FVector& Way, double Speed, double Wide, double Seconds, double PerSecond, double Beats)
{
	if (!From)
	{
		return;
	}
	if (Sources.Num() >= kMostSources)
	{
		Sources.RemoveAt(0);
	}
	FSource& S = Sources.AddDefaulted_GetRef();
	S.From = From;
	S.Bone = Bone;
	S.Offset = Offset;
	S.Way = Way.GetSafeNormal();
	S.Speed = Speed;
	S.Wide = Wide;
	S.Left = S.All = Seconds;
	S.PerSecond = PerSecond;
	S.Beats = Beats;
}

void ASDBlood::Wound(USceneComponent* Body, FName Bone, const FVector& At, const FVector& Out, float Hard, bool bCut, float Slope)
{
	if (!Body)
	{
		return;
	}
	const FTransform Of = Body->GetSocketTransform(Bone);
	int32 Here = 0, Oldest = INDEX_NONE;
	for (int32 i = 0; i < Wounds.Num(); ++i)
	{
		FWound& W = Wounds[i];
		if (W.Body != Body)
		{
			continue;
		}
		if (W.Bone == Bone && FVector::Dist(Of.TransformPosition(W.Offset), At) < kSameWound)
		{
			W.Fresh = 0.f;
			W.Hard = FMath::Max(W.Hard, Hard);
			return;
		}
		++Here;
		Oldest = Oldest == INDEX_NONE ? i : Oldest;
	}
	if (Here >= kMostWounds)
	{
		if (Wounds[Oldest].Mark.IsValid())
		{
			Wounds[Oldest].Mark->DestroyComponent();
		}
		Wounds.RemoveAt(Oldest);
	}
	UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, kWound);
	if (!Look)
	{
		return;
	}
	// it looks into the body from where it is seen, its top up
	const FVector In = -Out.GetSafeNormal2D(1e-4, FVector::RightVector);
	const FVector Bones = Of.GetLocation();
	const FVector Middle(FMath::Lerp(Bones.X, At.X, 0.3) - In.X * kWoundOut, FMath::Lerp(Bones.Y, At.Y, 0.3) - In.Y * kWoundOut, At.Z - kWoundDown);
	UDecalComponent* Mark = NewObject<UDecalComponent>(this);
	Mark->SetupAttachment(Body, Bone);
	Mark->DecalSize = kWoundSize;
	Mark->SetFadeScreenSize(0.f);
	Mark->RegisterComponent();
	Mark->SetWorldLocationAndRotation(Middle, FRotationMatrix::MakeFromXZ(In, FVector::UpVector).ToQuat());
	Mark->SetDecalMaterial(Look);
	UMaterialInstanceDynamic* Own = Mark->CreateDynamicMaterialInstance();
	Own->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 20.f));
	Own->SetScalarParameterValue(TEXT("Cut"), bCut ? FMath::Min(7.f, 4.5f + 1.2f * Hard) : 1.3f);
	Own->SetScalarParameterValue(TEXT("Tilt"), bCut ? Slope : 0.2f);
	Own->SetScalarParameterValue(TEXT("Runs"), FMath::Min(44.f, (bCut ? 26.f : 15.f) * (0.6f + 0.4f * Hard)));
	Own->SetScalarParameterValue(TEXT("Age"), 0.f);
	FWound& W = Wounds.AddDefaulted_GetRef();
	W.Body = Body;
	W.Mark = Mark;
	W.Look = Own;
	W.Bone = Bone;
	W.Offset = Of.InverseTransformPosition(At);
	W.Hard = Hard * (bCut ? 1.f : 0.5f);
}

void ASDBlood::Run(FWound& W, float Seconds)
{
	W.Age += Seconds;
	W.Fresh += Seconds;
	if (!W.Body.IsValid())
	{
		return;
	}
	if (W.Look.IsValid())
	{
		W.Look->SetScalarParameterValue(TEXT("Age"), W.Age);
	}
	W.Owed += Seconds * W.Hard * (kDripsOn + kDripsFirst * FMath::Exp(-W.Fresh / kDripsFor));
	const FVector At = W.Body->GetSocketTransform(W.Bone).TransformPosition(W.Offset);
	for (; W.Owed >= 1.f; W.Owed -= 1.f)
	{
		// (from the opening, or from where what ran down has got to)
		const double Down = FMath::FRand() * FMath::Min(24.0, W.Age * 9.0);
		Throw(FVector(At.X + FMath::FRandRange(-2.5, 2.5), At.Y, FMath::Max(2.0, At.Z - Down)), FVector(0.0, 0.0, -12.0), 0.3, FMath::FRandRange(0.5f, 1.f));
	}
}

void ASDBlood::Pool(const FVector& At, float Radius)
{
	// a few flat ones that run into each other, no two alike, each in its own time
	for (int32 i = 0; i < 9; ++i)
	{
		const double Turn = UE_DOUBLE_TWO_PI * (i + FMath::FRand()) / 9.0;
		const double Off = i == 0 ? 0.0 : Radius * FMath::FRandRange(0.3, 0.75);
		const double Wide = Radius * (i == 0 ? 0.75 : FMath::FRandRange(0.3, 0.55));
		FSpot& S = Spots.AddDefaulted_GetRef();
		S.Lies = FTransform(FRotator(0.0, FMath::FRandRange(0.0, 180.0), 0.0), FVector(At.X + FMath::Cos(Turn) * Off, At.Y + FMath::Sin(Turn) * Off * 0.6, kFloor),
			FVector(Wide * FMath::FRandRange(1.0, 1.5), Wide, 0.3) * 2.0 / 100.0);
		S.Opens = FMath::FRandRange(2.5f, 5.f);
	}
}

void ASDBlood::Land(FBead& B)
{
	B.bGone = true;
	B.P.Z = kFloor;
	// as wide as the drop spreads, as long as it came in flat: the sine of its angle to the floor is width over length
	const double Speed = FMath::Max(1.0, B.V.Size());
	const double Steep = FMath::Clamp(FMath::Abs(B.V.Z) / Speed, 0.22, 1.0);
	const double Wide = B.R * 1.9 * FMath::Clamp(1.4 + Speed / 420.0, 1.5, 3.2);
	if (Steep > 0.85)
	{
		for (FSpot& There : Spots)
		{
			const FVector Size = There.Lies.GetScale3D() * 50.0;   // (half its length, width and height, cm)
			if (Size.Y < kWidestSpot && FVector::DistSquared2D(There.Lies.GetLocation(), B.P) < FMath::Square(kSameSpot))
			{
				const double By = FMath::Sqrt(1.0 + 0.6 * Wide * Wide / (Size.X * Size.Y));   // (nearly all of the drop's own area more)
				There.Lies.SetScale3D(There.Lies.GetScale3D() * FVector(By, By, 1.0));
				bSpotsMove = true;
				return;
			}
		}
	}
	if (Spots.Num() >= kMostSpots)
	{
		Spots.RemoveAt(0, 20);
	}
	FSpot& S = Spots.AddDefaulted_GetRef();
	S.Lies = FTransform(FRotator(0.0, B.V.Rotation().Yaw, 0.0), FVector(B.P.X, B.P.Y, kFloor), FVector(Wide / Steep, Wide, 0.12) * 2.0 / 100.0);
	// a hard one throws up a few of its own
	if (Speed > 380.0 && B.R > 0.6f && FMath::FRand() < 0.35f)
	{
		Throw(B.P + FVector(0.0, 0.0, 0.5), FVector(B.V.X * 0.25, B.V.Y * 0.25, 110.0), 0.6, 0.22f);
	}
}

void ASDBlood::Advance(double Seconds)
{
	static const bool bNone = FParse::Param(FCommandLine::Get(), TEXT("sdnoblood"));   // (test switch: a fight without it, to compare)
	if (Seconds <= 0.0 || bNone)
	{
		return;
	}
	for (int32 i = Sources.Num() - 1; i >= 0; --i)
	{
		FSource& S = Sources[i];
		if (!S.From.IsValid() || S.Left <= 0.0)
		{
			Sources.RemoveAt(i);
			continue;
		}
		const FVector Now = (S.Bone.IsNone() ? S.From->GetComponentTransform() : S.From->GetSocketTransform(S.Bone)).TransformPosition(S.Offset);
		const FVector Moves = S.bWas ? ((Now - S.Was) / Seconds).GetClampedToMaxSize(1100.0) : FVector::ZeroVector;
		const FVector Before = S.bWas ? S.Was : Now;
		S.Was = Now;
		S.bWas = true;
		S.Left -= Seconds;
		// less and less of it; a pump's strokes
		const double Still = FMath::Max(0.0, S.Left / S.All);
		const double Beat = S.Beats > 0.0 ? FMath::Pow(0.5 + 0.5 * FMath::Cos((S.All - S.Left) * S.Beats * UE_DOUBLE_TWO_PI), 2.0) : 1.0;
		S.Owed += S.PerSecond * Seconds * (0.25 + 0.75 * Still) * (S.Beats > 0.0 ? 0.15 + 1.7 * Beat : 1.0);
		for (; S.Owed >= 1.0; S.Owed -= 1.0)
		{
			const FVector V = S.Way * S.Speed * (0.35 + 0.65 * Still) * (S.Beats > 0.0 ? 0.35 + 0.65 * Beat : 1.0) + Moves * 0.8;
			Throw(FMath::Lerp(Before, Now, FMath::FRand()), V, S.Wide, FMath::FRandRange(0.3f, 0.8f));
		}
	}
	for (FWound& W : Wounds)
	{
		Run(W, float(Seconds));
	}
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Seconds / kStep), 1, 8);
	const double Dt = Seconds / Steps;
	for (int32 n = 0; n < Steps; ++n)
	{
		for (int32 t = Threads.Num() - 1; t >= 0; --t)
		{
			FThread& T = Threads[t];
			TArray<FBead, TInlineAllocator<4>> Down;
			for (int32 i = 0; i < T.Beads.Num(); ++i)
			{
				FBead& B = T.Beads[i];
				if (B.bGone)
				{
					continue;
				}
				FVector A(0.0, 0.0, -kFall);
				A -= B.V * B.V.Size() * kAir / FMath::Max(0.1f, B.R * 0.5f);
				for (const int32 j : {i - 1, i + 1})
				{
					if (T.Beads.IsValidIndex(j) && !T.Beads[j].bGone)
					{
						const FVector D = T.Beads[j].P - B.P;
						A += D.SizeSquared() < FMath::Square(kTears) ? D * kPull : FVector::ZeroVector;
					}
				}
				B.V += A * Dt;
				B.P += B.V * Dt;
				if (B.P.Z <= kFloor && B.V.Z < 0.0)
				{
					Down.Add(B);
					B.bGone = true;
				}
			}
			T.Age += float(Dt);
			const bool bOver = !T.Beads.ContainsByPredicate([](const FBead& B) { return !B.bGone; });
			if (bOver)
			{
				Threads.RemoveAt(t);
			}
			for (FBead& B : Down)   // (may add threads: T is no longer looked at)
			{
				Land(B);
			}
		}
	}
	for (int32 i = Spots.Num() - 1; i >= 0; --i)
	{
		float& Age = Spots[i].Age;
		bSpotsMove |= Age < Spots[i].Opens || Age > kSpotStays - kSpotDries;
		Age += float(Seconds);
		if (Age > kSpotStays)
		{
			Spots.RemoveAt(i);
		}
	}
	Show();
}

void ASDBlood::Show()
{
	if (bSpotsMove)
	{
		bSpotsMove = false;
		ShowSpots();
	}
	if (Threads.IsEmpty())
	{
		if (Liquid->GetInstanceCount() > 0)
		{
			Liquid->ClearInstances();
		}
		return;
	}
	FVector Eye = FVector::ZeroVector;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->PlayerCameraManager)
	{
		Eye = Player->PlayerCameraManager->GetCameraLocation();
	}
	TArray<FTransform> All;
	All.Reserve(Threads.Num() * 8);
	const auto Between = [&All](const FVector& A, const FVector& B, float Thick)
	{
		const FVector D = B - A;
		All.Add(FTransform(D.Rotation(), (A + B) / 2.0, FVector(D.Size() * 1.25 + Thick, Thick * 2.0, Thick * 2.0) / 100.0));
	};
	for (const FThread& T : Threads)
	{
		for (int32 i = 0; i < T.Beads.Num(); ++i)
		{
			const FBead& B = T.Beads[i];
			if (B.bGone)
			{
				continue;
			}
			// the drop, a little longer than wide on its way (its volume stays)
			const float Thick = FMath::Clamp(float(FVector::Dist(Eye, B.P) / kNear), 1.f, kMostThick);
			const float Round = B.R * 2.f * Thick;
			const float Long = FMath::Min(kLongest, Round + float(B.V.Size()) * kShutter);
			const float Thin = Round * FMath::Clamp(FMath::Sqrt(Round / Long), 0.38f, 1.f);
			All.Add(FTransform(B.V.Rotation(), B.P, FVector(Long, Thin, Thin) / 100.0));
			// and what still hangs between it and the next
			if (T.Beads.IsValidIndex(i + 1) && !T.Beads[i + 1].bGone)
			{
				const FBead& Next = T.Beads[i + 1];
				const double Gap = FVector::Dist(B.P, Next.P);
				if (Gap < kTears)
				{
					Between(B.P, Next.P, FMath::Min(B.R, Next.R) * Thick * float(1.0 - 0.6 * Gap / kTears));
				}
			}
		}
	}
	Liquid->ClearInstances();
	Liquid->AddInstances(All, false, true);
}

void ASDBlood::ShowSpots()
{
	if (!Cast<UMaterialInstanceDynamic>(Lying->GetMaterial(0)))
	{
		if (UMaterialInstanceDynamic* Soaked = Lying->CreateDynamicMaterialInstance(0))
		{
			Soaked->SetScalarParameterValue(TEXT("Dark"), kSoaked);
		}
	}
	TArray<FTransform> All;
	All.Reserve(Spots.Num());
	for (const FSpot& S : Spots)
	{
		FTransform Lies = S.Lies;
		Lies.MultiplyScale3D(FVector(FMath::Min(1.f, S.Opens > 1.f ? FMath::Sqrt(S.Age / S.Opens) : 0.35f + 0.65f * S.Age / S.Opens) * FMath::Clamp((kSpotStays - S.Age) / kSpotDries, 0.01f, 1.f)));
		All.Add(Lies);
	}
	Lying->ClearInstances();
	Lying->AddInstances(All, false, true);
}
