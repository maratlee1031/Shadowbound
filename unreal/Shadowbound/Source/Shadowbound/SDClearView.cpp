#include "SDClearView.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	constexpr double kWithin = 1500.0;   // cm from the middle of the stage: no film's camera goes as far
	constexpr double kFloor = 30.0;      // what is no higher than this is ground
	constexpr double kShare = 0.72;      // of the way from the camera to what it looks at: nearer to the two it is their place, not in the way
	constexpr int32 kBlocked = 4;        // of nine looks, so many stopped by it: it is in the way
	constexpr double kRoom = 12.0;       // cm round a piece
	constexpr double kHangs = 80.0, kLampWide = 350.0;   // cm: so high over the ground, and no wider, it is a lamp that hangs there
	constexpr double kOverThem = 420.0, kLampHigh = 800.0, kLampRoom = 40.0;   // cm: a lamp so near over the two is where one may be thrown up to
	constexpr double kStandWide = 600.0, kStandDeep = 200.0, kStandHigh = 260.0;   // cm: no more, it is a stand, a rack or a table, not a wall or a floor
}

void FSDClearView::Begin(UWorld* World, const FVector& Middle)
{
	End();
	TArray<ULocalLightComponent*> Lights;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetLevel() == World->PersistentLevel)   // (ours: the fighters, the lamps, the dojo's own things)
		{
			continue;
		}
		TInlineComponentArray<ULocalLightComponent*> Own(*It);
		Lights.Append(Own);
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			const FBox Box = Mesh->Bounds.GetBox();
			// (leaves and grass by the thousand in one piece are not one thing in the way)
			const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Mesh);
			if (Mesh->IsVisible() && !It->IsHidden() && Box.Max.Z > kFloor && !(Many && Many->GetInstanceCount() > 1)
				&& Box.ComputeSquaredDistanceToPoint(FVector::ZeroVector) < FMath::Square(kWithin))
			{
				Pieces.Add({Mesh, Box.ExpandBy(kRoom)});
			}
		}
	}
	// the lamps that hang right over them are out for the whole film, with their light: thrown up, one went through them, and
	// taken out on the way their bare light turned the two to gold
	for (const FPiece& Piece : Pieces)
	{
		if (!Piece.HangsAsLamp() || Piece.Box.Min.Z > kLampHigh || FVector::Dist2D(Piece.Box.GetCenter(), Middle) > kOverThem)
		{
			continue;
		}
		Piece.Mesh->SetVisibility(false);
		Dark.Add(Piece.Mesh.Get());
		for (ULocalLightComponent* Light : Lights)
		{
			if (Light->IsVisible() && Piece.Box.ExpandBy(kLampRoom).IsInside(Light->GetComponentLocation()))
			{
				Light->SetVisibility(false);
				Dark.Add(Light);
			}
		}
	}
}

bool FSDClearView::FPiece::HangsAsLamp() const
{
	const FVector Size = Box.GetSize();
	return Box.Min.Z > kHangs && FMath::Max(Size.X, Size.Y) < kLampWide;
}

void FSDClearView::Cut()
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& Mesh : Out)
	{
		if (Mesh.IsValid())
		{
			Mesh->SetVisibility(true);
		}
	}
	Out.Reset();
}

void FSDClearView::Take(const FPiece& Piece)
{
	Piece.Mesh->SetVisibility(false);
	Out.Add(Piece.Mesh);
	const FVector Size = Piece.Box.GetSize();
	UE_LOG(LogTemp, Log, TEXT("[SD] before the film's camera: %s, taken out, %s from %.0f up"), *Piece.Mesh->GetOwner()->GetName(), *Size.ToCompactString(), Piece.Box.Min.Z);
	if (FMath::Max(Size.X, Size.Y) > kStandWide || FMath::Min(Size.X, Size.Y) > kStandDeep || Size.Z > kStandHigh)
	{
		return;
	}
	// what stands on it goes with it: a candle was left in the air without its stand
	for (const FPiece& Other : Pieces)
	{
		const FVector At = Other.Box.GetCenter();
		const FVector Own = Other.Box.GetSize();
		if (Other.Mesh.IsValid() && Other.Mesh->IsVisible() && Piece.Box.IsInsideXY(At) && Own.X <= Size.X && Own.Y <= Size.Y
			&& Other.Box.Min.Z >= Piece.Box.Min.Z && Other.Box.Min.Z <= Piece.Box.Max.Z)
		{
			Other.Mesh->SetVisibility(false);
			Out.Add(Other.Mesh);
		}
	}
}

void FSDClearView::Look(const FVector& Eye, const FRotator& Way, const FVector& Aim, double Tan)
{
	const FRotationMatrix Axes(Way);
	const double Wide = FVector::Dist(Eye, Aim) * Tan;
	TArray<FVector, TInlineAllocator<9>> Ends;
	for (const double Across : {-0.9, 0.0, 0.9})
	{
		for (const double Up : {-0.35, 0.0, 0.35})
		{
			Ends.Add(FMath::Lerp(Eye, Aim + Axes.GetUnitAxis(EAxis::Y) * Wide * Across + Axes.GetUnitAxis(EAxis::Z) * Wide * Up, kShare));
		}
	}
	for (const FPiece& Piece : Pieces)
	{
		UStaticMeshComponent* Mesh = Piece.Mesh.Get();
		if (!Mesh || !Mesh->IsVisible())
		{
			continue;
		}
		if (Piece.Box.IsInsideOrOn(Aim))
		{
			// (a lamp that hangs in the air, and the one thrown up is in the middle of it)
			if (Piece.HangsAsLamp())
			{
				Take(Piece);
				continue;
			}
			// what is all round the two is the room they are in, an arch over them say: it goes only when the camera is behind or
			// inside its stone itself (both ways: a stone seen from within has no face on this side)
			int32 Blocked = 0;
			for (const FVector& End : Ends)
			{
				FHitResult Hit;
				const FCollisionQueryParams How(SCENE_QUERY_STAT(SDClearView), true);
				Blocked += Mesh->LineTraceComponent(Hit, Eye, End, How) || Mesh->LineTraceComponent(Hit, End, Eye, How);
			}
			if (Blocked >= kBlocked)
			{
				Take(Piece);
			}
			continue;
		}
		for (const FVector& End : Ends)
		{
			if (FMath::LineBoxIntersection(Piece.Box, Eye, End, End - Eye))
			{
				Take(Piece);
				break;
			}
		}
	}
}

void FSDClearView::End()
{
	Cut();
	for (const TWeakObjectPtr<USceneComponent>& Lamp : Dark)
	{
		if (Lamp.IsValid())
		{
			Lamp->SetVisibility(true);
		}
	}
	Dark.Reset();
	Pieces.Reset();
}
