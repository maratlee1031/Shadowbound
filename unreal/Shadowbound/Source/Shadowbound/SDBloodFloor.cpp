#include "SDBloodFloor.h"

#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/Float16.h"
#include "SDPreload.h"
#include "TextureResource.h"

namespace
{
	const TCHAR* const kLook = TEXT("/Game/SD/Materials/M_BloodFloor.M_BloodFloor");
	const TCHAR* const kPlane = TEXT("/Engine/BasicShapes/Plane.Plane");   // 1 m x 1 m
	constexpr float kShows = 0.017f;      // cm: thick enough to be seen (as in M_BloodFloor)
	constexpr float kHolds = 0.034f;      // cm, about: what a dry floor holds before it runs on
	constexpr float kRuns = 9000.f;       // how easily it runs: cm2/s for each cm2 of its thickness squared
	constexpr float kMostAStep = 0.11f;   // of the difference between two squares, in one step (or it would swing)
	constexpr float kSkin = 0.13f;        // how much its skin counts ...
	constexpr float kStraight = 8.5f;     // ... against a straight edge, where this many of the twenty squares round one are wet
	constexpr float kLeastHeld = 0.35f, kMostHeld = 2.2f;
	constexpr int32 kReaches = 3;         // squares: this near to another pool it runs over to it ...
	constexpr float kDrawn = 0.35f;       // ... as soon as it is this much of what the floor holds
	constexpr float kStill = 1e-5f;       // cm: less than this moving is none
	constexpr float kThickest = 0.9f;     // cm
}

USDBloodFloor::USDBloodFloor()
{
	SetMobility(EComponentMobility::Movable);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	SetAffectDistanceFieldLighting(false);
	SetLightingChannels(true, true, true);
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetStaticMesh(LoadObject<UStaticMesh>(nullptr, kPlane));
	SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, kLook));
	SetRelativeLocation(FVector(0.0, 0.0, kHeight));
	SetRelativeScale3D(FVector(kWide * kCell / 100.0, kDeep * kCell / 100.0, 1.0));
	SetVisibility(false);
}

void USDBloodFloor::WantAll(FSDPreload& Preload) { Preload.Want(kLook); }

void USDBloodFloor::MakeSheet()
{
	if (Sheet)
	{
		return;
	}
	Thick.Init(0.f, kWide * kDeep);
	Next = Thick;
	Live.Init(false, (kWide / kTile) * (kDeep / kTile));
	Changed = Live;
	Holds.SetNumUninitialized(kWide * kDeep);
	for (int32 y = 0; y < kDeep; ++y)
	{
		for (int32 x = 0; x < kWide; ++x)
		{
			// (wide bays and small ones in its edge)
			const float Wide = FMath::PerlinNoise2D(FVector2D(x, y) * 0.055), Small = FMath::PerlinNoise2D(FVector2D(x + 311, y + 97) * 0.19);
			Holds[y * kWide + x] = kHolds * FMath::Clamp(1.f + 0.75f * Wide + 0.4f * Small, 0.45f, 1.9f);
		}
	}
	Sheet = UTexture2D::CreateTransient(kWide, kDeep, PF_R16F, TEXT("BloodOnTheFloor"));
	Sheet->SRGB = false;
	Sheet->Filter = TF_Bilinear;
	Sheet->AddressX = Sheet->AddressY = TA_Clamp;
	Sheet->NeverStream = true;
	FTexture2DMipMap& Mip = Sheet->GetPlatformData()->Mips[0];
	FMemory::Memzero(Mip.BulkData.Lock(LOCK_READ_WRITE), kWide * kDeep * sizeof(FFloat16));
	Mip.BulkData.Unlock();
	Sheet->UpdateResource();
	if (UMaterialInstanceDynamic* Own = CreateDynamicMaterialInstance(0))
	{
		Own->SetTextureParameterValue(TEXT("Thick"), Sheet);
	}
}

void USDBloodFloor::Pour(const FVector& At, double Volume, double Long, double Wide, double Yaw)
{
	MakeSheet();
	Long = FMath::Max(Long, kCell);
	Wide = FMath::Max(Wide, kCell);
	// thickest in its middle, nothing at its rim
	const double Peak = Volume * 2.0 / (UE_DOUBLE_PI * Long * Wide);
	const double C = FMath::Cos(FMath::DegreesToRadians(Yaw)), S = FMath::Sin(FMath::DegreesToRadians(Yaw));
	const double Reach = FMath::Max(Long, Wide);
	const int32 X0 = FMath::Max(1, CellX(At.X - Reach)), X1 = FMath::Min(kWide - 2, CellX(At.X + Reach));
	const int32 Y0 = FMath::Max(1, CellY(At.Y - Reach)), Y1 = FMath::Min(kDeep - 2, CellY(At.Y + Reach));
	for (int32 y = Y0; y <= Y1; ++y)
	{
		for (int32 x = X0; x <= X1; ++x)
		{
			const double Dx = (x - kWide / 2 + 0.5) * kCell - At.X, Dy = (y - kDeep / 2 + 0.5) * kCell - At.Y;
			const double U = (Dx * C + Dy * S) / Long, V = (Dy * C - Dx * S) / Wide;
			const double In = 1.0 - U * U - V * V;
			if (In > 0.0)
			{
				float& T = Thick[y * kWide + x];
				T = FMath::Min(kThickest, T + float(Peak * In));
				Touch(x, y);
				bMoving = bAny = true;
			}
		}
	}
}

void USDBloodFloor::Seep(const FVector& At, double Radius, double Seconds)
{
	Seeps.Add({At, Radius, Seconds, Seconds});
	bMoving = true;
}

bool USDBloodFloor::IsWet(const FVector& At) const
{
	const int32 X = CellX(At.X), Y = CellY(At.Y);
	return Thick.Num() && X >= 0 && Y >= 0 && X < kWide && Y < kDeep && Thick[Y * kWide + X] > kShows * 1.3f;
}

void USDBloodFloor::Flow(float Seconds)
{
	// each square with the four it touches and the four over its corners (or a pool would grow into a diamond)
	static const int32 Ways[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}};
	static const float Shares[4] = {1.f, 1.f, 0.5f, 0.5f};
	const int32 Across = kWide / kTile, Down = kDeep / kTile;
	const float Eases = kRuns * Seconds / float(kCell * kCell);
	const TArray<bool> Now = Live;
	for (int32 t = 0; t < Now.Num(); ++t)
	{
		if (!Now[t])
		{
			continue;
		}
		Changed[t] = true;
		Live[t] = false;
	}
	Next = Thick;
	const auto Give = [this](int32 A, int32 B, float Ha, float Hb, float High, float Low, float Fast, float Share)
	{
		const float Q = FMath::Min(kMostAStep, Fast * High * High) * Share * (High - Low);
		Next[A] += Ha > Hb ? -Q : Q;
		Next[B] += Ha > Hb ? Q : -Q;
		return Q;
	};
	// how many of the twenty squares nearest to one are wet
	const auto WetRound = [this](int32 At)
	{
		int32 Wet = 0;
		for (int32 y = -2; y <= 2; ++y)
		{
			const int32 Far = FMath::Abs(y) == 2 ? 1 : 2;
			for (int32 x = -Far; x <= Far; ++x)
			{
				const int32 N = At + y * kWide + x;
				Wet += (x || y) && Thick.IsValidIndex(N) && Thick[N] > kShows ? 1 : 0;
			}
		}
		return float(Wet);
	};
	const auto Run = [this, Eases, &Give, &WetRound](int32 A, int32 B, float Share)
	{
		const float Ha = Thick[A], Hb = Thick[B];
		const float High = FMath::Max(Ha, Hb), Low = FMath::Min(Ha, Hb);
		if (High <= Low)
		{
			return 0.f;
		}
		// over a dry floor only once it stands thicker than that holds
		const int32 Dry = Ha > Hb ? B : A, Way = Ha > Hb ? B - A : A - B;
		if (Low < kShows && High < Holds[Dry] * kMostHeld)
		{
			// its skin pulls it round: into a bay sooner than out of a point
			const float Hold = Holds[Dry] * FMath::Clamp(1.f + kSkin * (kStraight - WetRound(Dry)), kLeastHeld, kMostHeld);
			if (High >= Hold)
			{
				return Give(A, B, Ha, Hb, High, Low, Eases, Share);
			}
			bool bDrawn = false;
			for (int32 n = 1, At = Dry + Way; n <= kReaches && !bDrawn && High > Holds[Dry] * kDrawn && Thick.IsValidIndex(At); ++n, At += Way)
			{
				bDrawn = Thick[At] > kShows;
			}
			if (!bDrawn)
			{
				return 0.f;
			}
		}
		return Give(A, B, Ha, Hb, High, Low, Eases, Share);
	};
	for (int32 t = 0; t < Now.Num(); ++t)
	{
		if (!Now[t])
		{
			continue;
		}
		const int32 Tx = t % Across, Ty = t / Across;
		float Most = 0.f;
		// (the tile and one square round it, so that it gets out: a pair belongs to its first square)
		for (int32 y = FMath::Max(1, Ty * kTile); y < FMath::Min(kDeep - 1, (Ty + 1) * kTile); ++y)
		{
			for (int32 x = FMath::Max(1, Tx * kTile); x < FMath::Min(kWide - 1, (Tx + 1) * kTile); ++x)
			{
				const int32 A = y * kWide + x;
				for (int32 w = 0; w < 4; ++w)
				{
					const int32 Bx = x + Ways[w][0], By = y + Ways[w][1];
					const float Q = Run(A, By * kWide + Bx, Shares[w]);
					if (Q > kStill)
					{
						Most = FMath::Max(Most, Q);
						Touch(Bx, By);
					}
				}
			}
		}
		if (Most > kStill)
		{
			Live[t] = true;
			// what comes in from the tiles before it (whose pairs lead here) needs them awake
			for (const int32 n : {Tx > 0 ? t - 1 : -1, Ty > 0 ? t - Across : -1, Ty > 0 && Tx > 0 ? t - Across - 1 : -1, Ty > 0 && Tx + 1 < Across ? t - Across + 1 : -1})
			{
				if (n >= 0)
				{
					Live[n] = true;
				}
			}
		}
	}
	Swap(Thick, Next);
	bMoving = Live.Contains(true);
	(void)Down;
}

void USDBloodFloor::Advance(double Seconds)
{
	if (!bMoving && Seeps.IsEmpty())
	{
		return;
	}
	for (int32 i = Seeps.Num() - 1; i >= 0; --i)
	{
		FSeep& S = Seeps[i];
		// most of it at first; here and there from under the body
		const double Before = S.Left / S.All, Dt = FMath::Min(Seconds, S.Left);
		S.Left -= Dt;
		const double Share = Before * Before - FMath::Square(S.Left / S.All);
		const double All = UE_DOUBLE_PI * S.Radius * S.Radius * kHolds * 1.15;
		for (int32 n = 0; n < 3; ++n)
		{
			const double Turn = n * 2.1 + S.All * 7.0 + S.At.X;
			const FVector Off(FMath::Cos(Turn) * S.Radius * 0.45, FMath::Sin(Turn) * S.Radius * 0.28, 0.0);
			Pour(S.At + Off, All * Share / 3.0, 5.0, 4.0, 0.0);
		}
		if (S.Left <= 0.0)
		{
			Seeps.RemoveAt(i);
		}
	}
	const double Began = FPlatformTime::Seconds();
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Seconds * 60.0), 1, 3);
	for (int32 n = 0; n < Steps; ++n)
	{
		Flow(float(Seconds / Steps));
	}
	Upload();
	const double Took = (FPlatformTime::Seconds() - Began) * 1000.0;
	if (Took > Slowest + 0.5)
	{
		Slowest = Took;
		UE_LOG(LogTemp, Log, TEXT("[SD] the blood on the floor took %.1f ms"), Took);
	}
}

void USDBloodFloor::Upload()
{
	if (!Sheet || !Sheet->GetResource())
	{
		return;
	}
	// one patch round all that changed
	const int32 Across = kWide / kTile;
	FIntRect Box(kWide, kDeep, 0, 0);
	for (int32 t = 0; t < Changed.Num(); ++t)
	{
		if (Changed[t] || Live[t])
		{
			const FIntPoint At((t % Across) * kTile, (t / Across) * kTile);
			Box.Min = Box.Min.ComponentMin(At);
			Box.Max = Box.Max.ComponentMax(At + FIntPoint(kTile, kTile));
			Changed[t] = false;
		}
	}
	if (Box.Max.X <= Box.Min.X)
	{
		return;
	}
	const int32 W = Box.Width(), H = Box.Height();
	FFloat16* Data = static_cast<FFloat16*>(FMemory::Malloc(W * H * sizeof(FFloat16)));
	for (int32 y = 0; y < H; ++y)
	{
		for (int32 x = 0; x < W; ++x)
		{
			Data[y * W + x] = Thick[(Box.Min.Y + y) * kWide + Box.Min.X + x];
		}
	}
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(Box.Min.X, Box.Min.Y, 0, 0, W, H);
	Sheet->UpdateTextureRegions(0, 1, Region, W * sizeof(FFloat16), sizeof(FFloat16), reinterpret_cast<uint8*>(Data),
		[](uint8* Bytes, const FUpdateTextureRegion2D* Regions) { FMemory::Free(Bytes); delete Regions; });
	SetVisibility(true);
}

void USDBloodFloor::Clear()
{
	Seeps.Reset();
	bMoving = false;
	if (bAny)
	{
		for (int32 i = 0; i < Thick.Num(); ++i)
		{
			Thick[i] = 0.f;
		}
		Changed.Init(true, Changed.Num());
		Live.Init(false, Live.Num());
		Upload();
		bAny = false;
		SetVisibility(false);
	}
}
