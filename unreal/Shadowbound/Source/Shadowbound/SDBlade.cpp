#include "SDBlade.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"

FBox FSDBlade::Box(const UMeshComponent* Prop)
{
	if (const UStaticMeshComponent* Still = Cast<UStaticMeshComponent>(Prop))
	{
		return Still->GetStaticMesh() ? Still->GetStaticMesh()->GetBoundingBox() : FBox(ForceInit);
	}
	const USkeletalMeshComponent* Skinned = Cast<USkeletalMeshComponent>(Prop);
	return Skinned && Skinned->GetSkeletalMeshAsset() ? Skinned->GetSkeletalMeshAsset()->GetImportedBounds().GetBox() : FBox(ForceInit);
}

bool FSDBlade::Is(const UMeshComponent* Prop)
{
	const FBox Around = Box(Prop);
	if (!Around.IsValid)
	{
		return false;
	}
	const FVector Size = Around.GetSize();
	const double Middle = Size.X + Size.Y + Size.Z - Size.GetMax() - Size.GetMin();
	return Middle < 0.4 * Size.GetMax();
}

void FSDBlade::Ends(const UMeshComponent* Blade, FVector& Hilt, FVector& Tip)
{
	const FBox Around = Box(Blade);
	const FVector Size = Around.GetSize();
	const int32 Axis = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : (Size.Y >= Size.Z ? 1 : 2);
	Hilt = Tip = Around.GetCenter();
	Hilt[Axis] = Around.Min[Axis];
	Tip[Axis] = Around.Max[Axis];
	const FVector Held = Hand(Blade);
	if (FVector::DistSquared(Held, Hilt) > FVector::DistSquared(Held, Tip))
	{
		Swap(Hilt, Tip);
	}
}

FVector FSDBlade::Hand(const UMeshComponent* Blade)
{
	return Blade->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector);
}
