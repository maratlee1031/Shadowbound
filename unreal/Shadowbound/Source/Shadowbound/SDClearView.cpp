#include "SDClearView.h"
#include "Components/InstancedStaticMeshComponent.h"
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
}

void FSDClearView::Begin(UWorld* World)
{
	End();
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetLevel() == World->PersistentLevel)   // (ours: the fighters, the lamps, the dojo's own things)
		{
			continue;
		}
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
			const FVector Size = Piece.Box.GetSize();
			if (Piece.Box.Min.Z > kHangs && FMath::Max(Size.X, Size.Y) < kLampWide)
			{
				Mesh->SetVisibility(false);
				Out.Add(Mesh);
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
				Mesh->SetVisibility(false);
				Out.Add(Mesh);
			}
			continue;
		}
		for (const FVector& End : Ends)
		{
			if (FMath::LineBoxIntersection(Piece.Box, Eye, End, End - Eye))
			{
				Mesh->SetVisibility(false);
				Out.Add(Mesh);
				break;
			}
		}
	}
}

void FSDClearView::End()
{
	Cut();
	Pieces.Reset();
}
