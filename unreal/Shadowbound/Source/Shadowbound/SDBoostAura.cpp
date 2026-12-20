#include "SDBoostAura.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// each copy: how far out of the body it stands (cm), and how bright it is
	struct FShell { float Push; float Light; };
	const FShell kShells[] = {{0.3f, 1.f}, {1.7f, 0.6f}, {3.5f, 0.35f}, {5.5f, 0.18f}};
}

void USDBoostAura::Begin(USkeletalMeshComponent* Body, const FLinearColor& Colour, int32 Stencil)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SD/Materials/M_BoostAura.M_BoostAura"));
	USkeletalMesh* Asset = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (!Base || !Asset)
	{
		return;
	}
	// every character's light looks as bright as another's: the eye sees a blue or a red darker than a green
	const float Even = FMath::Clamp(0.45f / FMath::Max(Colour.GetLuminance(), 0.01f), 0.7f, 2.2f);
	Wearer = Body;
	Body->SetCustomDepthStencilValue(Stencil);
	for (const FShell& S : kShells)
	{
		UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Base, this);
		Look->SetVectorParameterValue(TEXT("Color"), Colour * Even);
		Look->SetScalarParameterValue(TEXT("Push"), S.Push);
		Look->SetScalarParameterValue(TEXT("Stencil"), Stencil);
		USkeletalMeshComponent* Shell = NewObject<USkeletalMeshComponent>(GetOwner());
		Shell->SetupAttachment(Body);
		Shell->SetSkeletalMeshAsset(Asset);
		Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shell->SetCastShadow(false);
		Shell->SetReceivesDecals(false);
		for (int32 m = 0; m < Asset->GetNumMaterials(); ++m)
		{
			Shell->SetMaterial(m, Look);
			// what the body doesn't show (a gun its model carries) has no light either
			for (int32 Lod = 0; Lod < Asset->GetLODNum(); ++Lod)
			{
				if (!Body->IsMaterialSectionShown(m, Lod))
				{
					Shell->ShowMaterialSection(m, INDEX_NONE, false, Lod);
				}
			}
		}
		Shell->RegisterComponent();
		Shell->SetLeaderPoseComponent(Body);
		Shell->BindClothToLeaderPoseComponent();
		Shell->SetVisibility(false);
		Shells.Add(Shell);
		Looks.Add(Look);
	}
}

void USDBoostAura::SetStrength(float Strength)
{
	if (Wearer.IsValid())
	{
		Wearer->SetRenderCustomDepth(Strength > 0.f);
	}
	for (int32 i = 0; i < Shells.Num(); ++i)
	{
		Looks[i]->SetScalarParameterValue(TEXT("Strength"), Strength * kShells[i].Light);
		Shells[i]->SetVisibility(Strength > 0.f);
	}
}
