#include "SDFilmFx.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GeometryCache.h"
#include "GeometryCacheComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "SDBlood.h"
#include "SDFateStage.h"
#include "SDFighterActor.h"
#include "SDFiles.h"
#include "SDPreload.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	// (a geometry cache's own look is a bright red: Tools/make_blood_material.py)
	const TCHAR* const kLiquid = TEXT("/Game/SD/Materials/M_ExecutionBlood.M_ExecutionBlood");

	// A liquid is drawn from the film's first picture on, or its first picture is white: its shaders are only asked for when it
	// is really drawn. So it waits before the camera, far smaller than a pixel.
	constexpr double kWaits = 200.0;   // cm before the camera
	constexpr double kSpeck = 0.0002;

	FTransform Waiting(const UWorld& World)
	{
		const APlayerController* Sees = World.GetFirstPlayerController();
		const APlayerCameraManager* Eye = Sees ? Sees->PlayerCameraManager.Get() : nullptr;
		const FVector At = Eye ? Eye->GetCameraLocation() + Eye->GetCameraRotation().Vector() * kWaits : FVector::ZeroVector;
		return FTransform(FQuat::Identity, At, FVector(kSpeck));
	}

	FString ObjectPath(const FString& Play)
	{
		return Play.Contains(TEXT(".")) ? Play : Play + TEXT(".") + FPaths::GetBaseFilename(Play);
	}
	void Three(const FJsonObject& O, const TCHAR* Name, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* V = nullptr;
		if (O.TryGetArrayField(Name, V) && V->Num() == 3)
		{
			Out = FVector((*V)[0]->AsNumber(), (*V)[1]->AsNumber(), (*V)[2]->AsNumber());
		}
	}
}

void FSDFilmFx::Read(const FJsonObject& Film)
{
	Stop();
	bHole = Film.HasField(TEXT("hole"));
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (!Film.TryGetArrayField(TEXT("fx"), List))
	{
		return;
	}
	for (const TSharedPtr<FJsonValue>& Value : *List)
	{
		const FJsonObject& O = *Value->AsObject();
		FOne& One = All.AddDefaulted_GetRef();
		FString Who, Bone(TEXT("spine_03")), To;
		O.TryGetNumberField(TEXT("at"), One.At);
		O.TryGetNumberField(TEXT("for"), One.For);
		O.TryGetStringField(TEXT("play"), One.Play);
		O.TryGetStringField(TEXT("who"), Who);
		O.TryGetStringField(TEXT("bone"), Bone);
		O.TryGetStringField(TEXT("to"), To);
		O.TryGetNumberField(TEXT("part"), One.Part);
		O.TryGetNumberField(TEXT("size"), One.Size);
		O.TryGetNumberField(TEXT("rate"), One.Rate);
		O.TryGetNumberField(TEXT("from"), One.From);
		O.TryGetBoolField(TEXT("stays"), One.bStays);
		O.TryGetBoolField(TEXT("up"), One.bUp);
		Three(O, TEXT("off"), One.Off);
		Three(O, TEXT("way"), One.Way);
		One.bKiller = Who == TEXT("killer");
		One.Bone = FName(*Bone);
		One.To = To.IsEmpty() ? NAME_None : FName(*To);
		bHere |= FPackageName::DoesPackageExist(One.Play);
	}
}

void FSDFilmFx::Stop()
{
	All.Reset();
	bHere = bHole = false;
	if (Holder.IsValid())
	{
		Holder->Destroy();
	}
	Holder.Reset();
}

AActor& FSDFilmFx::Held(UWorld& World)
{
	if (!Holder.IsValid())
	{
		AActor* New = World.SpawnActor<AActor>();
		USceneComponent* Root = NewObject<USceneComponent>(New);
		New->SetRootComponent(Root);
		Root->RegisterComponent();
		New->Tags.AddUnique(USDFateStage::KeepTag);
		Holder = New;
	}
	return *Holder;
}

void FSDFilmFx::Make(FOne& One, const ASDFighterActor& Of)
{
	One.bMade = true;
	UObject* What = LoadObject<UObject>(nullptr, *ObjectPath(One.Play), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!What)
	{
		return;   // (the pack isn't here)
	}
	AActor* const On = &Held(*Of.GetWorld());
	UPrimitiveComponent* Made = nullptr;
	if (UNiagaraSystem* System = Cast<UNiagaraSystem>(What))
	{
		UNiagaraComponent* Spray = NewObject<UNiagaraComponent>(On);
		Spray->SetAsset(System);
		Spray->SetAutoActivate(false);
		One.Spray = Spray;
		Made = Spray;
	}
	else if (UGeometryCache* Clip = Cast<UGeometryCache>(What))
	{
		UGeometryCacheComponent* Liquid = NewObject<UGeometryCacheComponent>(On);
		Liquid->SetGeometryCache(Clip);
		Liquid->SetLooping(false);
		Liquid->SetStartTimeOffset(float(One.From));
		if (UMaterialInterface* Dark = LoadObject<UMaterialInterface>(nullptr, kLiquid))
		{
			Liquid->SetMaterial(0, Dark);
		}
		Liquid->SetRelativeTransform(Waiting(*Of.GetWorld()));
		One.Liquid = Liquid;
		Made = Liquid;
	}
	if (Made)
	{
		Made->SetupAttachment(On->GetRootComponent());
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCastShadow(false);
		Made->LightingChannels.bChannel0 = Made->LightingChannels.bChannel1 = Made->LightingChannels.bChannel2 = true;   // (whatever lights the fighters lights it too)
		Made->RegisterComponent();
	}
}

void FSDFilmFx::Advance(double Now, double Seconds, float DeltaSeconds, const ASDFighterActor& Killer, const ASDFighterActor& Victim, double Side, double Here)
{
	UWorld& World = *Victim.GetWorld();
	if (ASDBlood* Blood = bHole ? ASDBlood::In(&World) : nullptr)   // (the same for what a hole is painted on)
	{
		Blood->Ready(*Victim.Shown());
	}
	const float Speed = DeltaSeconds > 0.f ? float(FMath::Clamp(Seconds / DeltaSeconds, 0.0, 4.0)) : 0.f;
	for (FOne& One : All)
	{
		const ASDFighterActor& Of = One.bKiller ? Killer : Victim;
		if (!One.bMade)
		{
			Make(One, Of);
		}
		if (Now < One.At && !One.bPlayed)
		{
			if (UGeometryCacheComponent* Liquid = One.Liquid.Get())
			{
				Liquid->SetWorldTransform(Waiting(World));
			}
		}
		if (Now < One.At || One.bOver)
		{
			continue;
		}
		const bool bNew = !One.bPlayed;
		One.bPlayed = true;
		const auto Turned = [&](const FVector& V) { return FVector(Side * V.X, Here * V.Y, V.Z); };
		if (bNew || !One.bStays)
		{
			One.Where = Of.Mesh->GetBoneLocation(One.Bone);
			if (!One.To.IsNone())
			{
				One.Where = FMath::Lerp(One.Where, Of.Mesh->GetBoneLocation(One.To), One.Part);
			}
			One.Where += Turned(One.Off);
		}
		const FVector Way = Turned(One.Way).GetSafeNormal(1e-4, FVector::UpVector);
		const FTransform Placed(One.bUp ? FRotationMatrix::MakeFromZ(Way).ToQuat() : FRotationMatrix::MakeFromX(Way).ToQuat(), One.Where, FVector(One.Size));
		const bool bEnds = One.For > 0.0 && Now > One.At + One.For;
		if (UNiagaraComponent* Spray = One.Spray.Get())
		{
			Spray->SetWorldTransform(Placed);
			Spray->SetCustomTimeDilation(Speed * float(One.Rate));
			if (bNew)
			{
				Spray->Activate(true);
			}
			if (bEnds)
			{
				Spray->Deactivate();   // (what has left goes on falling)
				One.bOver = true;
				Spray->SetCustomTimeDilation(float(One.Rate));
			}
		}
		if (UGeometryCacheComponent* Liquid = One.Liquid.Get())
		{
			Liquid->SetWorldTransform(Placed);
			Liquid->SetPlaybackSpeed(FMath::Max(0.001f, Speed * float(One.Rate)));
			if (bNew)
			{
				Liquid->PlayFromStart();
			}
			if (bEnds)
			{
				Liquid->DestroyComponent();
				One.bOver = true;
			}
		}
	}
}

void FSDFilmFx::WantAll(FSDPreload& Preload)
{
	TSharedPtr<FJsonObject> Films;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(UTF8_TO_TCHAR(FSDFiles::Text(TEXT("films.json")).c_str()))), Films) || !Films.IsValid())
	{
		return;
	}
	for (const auto& Film : Films->Values)
	{
		const TSharedPtr<FJsonObject>* One = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Film.Value->TryGetObject(One) && (*One)->TryGetArrayField(TEXT("fx"), List))
		{
			Preload.Want(kLiquid);
			for (const TSharedPtr<FJsonValue>& Fx : *List)
			{
				Preload.Want(ObjectPath(Fx->AsObject()->GetStringField(TEXT("play"))));
			}
		}
	}
}
