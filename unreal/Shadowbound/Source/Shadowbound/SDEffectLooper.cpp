#include "SDEffectLooper.h"

#include "GeometryCache.h"
#include "GeometryCacheComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"
#include "Components/TextRenderComponent.h"

ASDEffectLooper::ASDEffectLooper()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mover = CreateDefaultSubobject<USceneComponent>(TEXT("Mover"));
	Mover->SetupAttachment(RootComponent);
	Fx = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Fx"));
	Fx->SetupAttachment(Mover);
	Fx->SetAutoActivate(false);
	Geo = CreateDefaultSubobject<UGeometryCacheComponent>(TEXT("Geo"));
	Geo->SetupAttachment(Mover);
	Geo->SetLooping(false);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocationAndRotation(FVector(0.0, -160.0, 2.0), FRotator(90.0, -90.0, 0.0));   // flat on the floor, read from -Y
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(40.f);
	Label->SetText(FText::GetEmpty());
}

void ASDEffectLooper::Restart()
{
	Time = 0.f;
	if (Playlist.Num() > 0)
	{
		Next %= Playlist.Num();
		System = Playlist[Next];
		Label->SetText(FText::FromString(FString::Printf(TEXT("%d/%d  %s"), Next + 1, Playlist.Num(), System ? *System->GetName() : TEXT("-"))));
		UE_LOG(LogTemp, Log, TEXT("[SD] fx playlist %d: %s"), Next + 1, System ? *System->GetName() : TEXT("-"));
		++Next;
	}
	if (System)
	{
		if (Fx->GetAsset() != System)
		{
			Fx->SetAsset(System);
		}
		Fx->SetPaused(false);
		Fx->ResetSystem();
		Fx->Activate(true);
	}
	if (Cache)
	{
		if (Geo->GeometryCache != Cache)
		{
			Geo->SetGeometryCache(Cache);
		}
		Geo->PlayFromStart();
	}
}

bool ASDEffectLooper::IsViewNear() const
{
	if (ActiveRadius <= 0.f)
	{
		return true;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	// where the views were drawn from last frame: the editor's viewports and the player's camera alike
	for (const FVector& View : World->ViewLocationsRenderedLastFrame)
	{
		if (FVector::DistSquared2D(View, GetActorLocation()) < FMath::Square(ActiveRadius))
		{
			return true;
		}
	}
	return false;
}

void ASDEffectLooper::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsViewNear())
	{
		if (Fx->IsActive())
		{
			Fx->DeactivateImmediate();
		}
		Time = Interval;   // starts the moment the view comes near
		return;
	}
	// (the assets are set after the actor is made, so the first start waits for the first tick)
	Time += DeltaSeconds;
	if (Time >= Interval || (System && Fx->GetAsset() != System) || (Cache && Geo->GeometryCache != Cache))
	{
		Restart();
	}
	if (FreezeAfter > 0.f && Time >= FreezeAfter && !Fx->IsPaused())
	{
		Fx->SetPaused(true);
	}
	if (OrbitRadius > 0.f)
	{
		Angle += DeltaSeconds * 3.f;   // radians a second
		Mover->SetRelativeLocation(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * OrbitRadius);
	}
}
