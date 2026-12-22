#include "SDPlaceStage.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SpotLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Components/StaticMeshComponent.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "SDFighterActor.h"

const TCHAR* const FSDPlace::Main = TEXT("dojo");

namespace
{
	const FSDPlace kPlaces[] = {
		// the Mishima_DOJO pack's great golden statue. (The user's own camera, SD_FightCamera; the floor is the round
		// stone floor's, its meshes have no collision. Its room is 14 m wide between pillars that would hide a fighter
		// standing beside them: the stage ends before them)
		{TEXT("dojo"), TEXT("DOJO"), TEXT("/Game/Mishima_DOJO/Levels/Showcase"), FVector(159.0, -10.0, 0.6), 0.0, FVector(-1050.0, -10.0, 170.0), 0.0, 32.32f, 2.8f,
			{-1.1f, 1.12f, 1.05f, 6900.f, 0.45f, 900.0, 7, true}, 640.0, nullptr, false, nullptr, true},
		// the ASIAN_Cave pack's temple at night (SD_Stage_1, a 35 mm lens 7.2 m up, looking at the temple's whole front):
		// the fighters on the stone terrace 29 m off, flat to a few cm, their feet 7% up the
		// picture. (Further than 5.6 m from the middle is deep in the bushes.) Without the cave's mist, and without a bush that stood in front of the left end
		{TEXT("temple"), TEXT("TEMPLE"), TEXT("/Game/ASIAN_Cave/MAPS/Asian_Cave"), FVector(6807.0, -1622.0, 242.0), 0.0, FVector(3897.7, -1621.7, 720.1), 0.0, 37.5f, 2.8f,
			{}, 560.0, TEXT("/Game/ASIAN_Cave/MAPS/LIGHTING_NIGHT"), true, TEXT("SM_Common_Hazel6_3"), false, 130.f},
	};

	// a map shrunk round its camera (FSDPlace::FightScale) lit and misted as it was before: its lamps
	// (as much nearer to everything as it is smaller) dimmer by the square of it and reaching as far across
	// it, its mist as thick across it
	void FitToScale(ULevel* Level, double S)
	{
		if (!Level)
		{
			return;
		}
		for (AActor* A : Level->Actors)
		{
			if (!A)
			{
				continue;
			}
			TInlineComponentArray<ULocalLightComponent*> Lights(A);
			for (ULocalLightComponent* L : Lights)
			{
				L->SetAttenuationRadius(L->AttenuationRadius * S);
				bool bFalloff = true;
				if (UPointLightComponent* P = Cast<UPointLightComponent>(L))
				{
					P->SetSourceRadius(P->SourceRadius * S);
					P->SetSoftSourceRadius(P->SoftSourceRadius * S);
					P->SetSourceLength(P->SourceLength * S);
					bFalloff = P->bUseInverseSquaredFalloff;
				}
				else if (URectLightComponent* R = Cast<URectLightComponent>(L))
				{
					R->SetSourceWidth(R->SourceWidth * S);
					R->SetSourceHeight(R->SourceHeight * S);
				}
				if (bFalloff)
				{
					// (a light set in EV, a power of two: its square taken off as two times its log)
					L->SetIntensity(L->IntensityUnits == ELightUnits::EV ? L->Intensity + 2.f * FMath::Log2(float(S)) : L->Intensity * S * S);
				}
			}
			TInlineComponentArray<UExponentialHeightFogComponent*> Fogs(A);
			for (UExponentialHeightFogComponent* F : Fogs)
			{
				F->SetFogDensity(F->FogDensity / S);
				F->SetFogHeightFalloff(F->FogHeightFalloff / S);
				FExponentialHeightFogData Second = F->SecondFogData;
				Second.FogDensity /= S;
				Second.FogHeightFalloff /= S;
				Second.FogHeightOffset *= S;
				F->SetSecondFogData(Second);
				F->SetStartDistance(F->StartDistance * S);
				F->SetFogCutoffDistance(F->FogCutoffDistance * S);
				F->SetDirectionalInscatteringStartDistance(F->DirectionalInscatteringStartDistance * S);
				F->SetVolumetricFogStartDistance(F->VolumetricFogStartDistance * S);
				F->SetVolumetricFogDistance(F->VolumetricFogDistance * S);
			}
		}
	}

	// a fight's place in its map's own look (FSDPlaceMap::Load): its own light, colours and exposure,
	// as the editor shows them through its camera. Over is our own volume over all of it (unbound, on top of
	// its own volumes, whenever they come in): only what a fight needs, or the map's project had otherwise
	// - Its camera's lens (Fstop): where its exposure is set by hand, it follows the lens as through its camera
	// - Its light as it sets it (Lumen in its volume, or none); -sdlumen=0 / 1 (testing) turns Lumen off / on.
	//   MegaLights needs hardware ray tracing (off in ours): never
	void InOwnLook(FPostProcessSettings& Over, float Fstop)
	{
		if (Fstop > 0.f)
		{
			Over.bOverride_DepthOfFieldFstop = true;
			Over.DepthOfFieldFstop = Fstop;
		}
		int32 Lumen = -1;
		FParse::Value(FCommandLine::Get(), TEXT("sdlumen="), Lumen);
		if (Lumen >= 0)
		{
			Over.bOverride_DynamicGlobalIlluminationMethod = true;
			Over.DynamicGlobalIlluminationMethod = Lumen ? EDynamicGlobalIlluminationMethod::Lumen : EDynamicGlobalIlluminationMethod::None;
			Over.bOverride_ReflectionMethod = true;
			Over.ReflectionMethod = Lumen ? EReflectionMethod::Lumen : EReflectionMethod::ScreenSpace;
		}
		Over.bOverride_bMegaLights = true;
		Over.bMegaLights = false;
	}

	APointLight* SpawnPointLight(UWorld* World, const FVector& At, float Candelas, const FLinearColor& Color, float Radius)
	{
		APointLight* L = World->SpawnActor<APointLight>(At, FRotator::ZeroRotator);
		L->SetMobility(EComponentMobility::Movable);
		UPointLightComponent* C = L->PointLightComponent;
		C->SetIntensityUnits(ELightUnits::Candelas);
		C->SetIntensity(Candelas);
		C->SetLightColor(Color);
		C->SetAttenuationRadius(Radius);
		C->SetCastShadows(false);
		return L;
	}

	// a render setting changed for as long as World lasts, then put back as it was
	void HoldSetting(UWorld* World, const TCHAR* Name, const TCHAR* Value)
	{
		IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		if (!World || !Var)
		{
			return;
		}
		const FString Before = Var->GetString();
		Var->Set(Value, ECVF_SetByCode);
		UE_LOG(LogTemp, Log, TEXT("[SD] %s %s -> %s"), Name, *Before, *Var->GetString());
		const TSharedRef<FDelegateHandle> Handle = MakeShared<FDelegateHandle>();
		*Handle = FWorldDelegates::OnWorldCleanup.AddLambda([Handle, Var, Before, World](UWorld* Gone, bool, bool)
		{
			if (Gone == World)
			{
				const TSharedRef<FDelegateHandle> Mine = Handle;   // (removing the delegate takes its captures with it)
				Var->Set(*Before, ECVF_SetByCode);
				FWorldDelegates::OnWorldCleanup.Remove(*Mine);
			}
		});
	}
}

const FSDPlace* FSDPlace::Find(const FString& Id)
{
	for (const FSDPlace& P : kPlaces)
	{
		if (Id.Equals(P.Id, ESearchCase::IgnoreCase))
		{
			return &P;
		}
	}
	return nullptr;
}

bool FSDPlace::IsThere() const
{
	return FPackageName::DoesPackageExist(Map) && !FParse::Param(FCommandLine::Get(), TEXT("sdnoplace"));
}

TArray<const FSDPlace*> FSDPlace::All()
{
	TArray<const FSDPlace*> Out;
	for (const FSDPlace& P : kPlaces)
	{
		if (P.IsThere())
		{
			Out.Add(&P);
		}
	}
	return Out;
}

double FSDPlace::FightScale() const
{
	// how far along its view the camera must be from a fighter for it to stand kFighterShare of the picture's
	// height, against how far it is
	const double TanHigh = FMath::Tan(FMath::DegreesToRadians(Fov * 0.5)) * 9.0 / 16.0;
	const double Want = kFighterHeight / (kFighterShare * 2.0 * TanHigh);
	const double Along = (Spot - Camera) | FRotator(Pitch, Facing, 0.0).Vector();
	double Scale = Along > 1.0 ? Want / Along : 1.0;
	FParse::Value(FCommandLine::Get(), TEXT("sdplacescale="), Scale);
	return FMath::Clamp(Scale, 0.05, 2.0);
}

bool FSDPlaceMap::Load(UWorld* World, const FSDPlace& Place, FVector& Centre)
{
	if (!World || !Place.IsThere())
	{
		return false;
	}
	// turned so the map's Facing becomes our -Y, moved so the spot comes to the middle, and shrunk round it
	const double Scale = Place.FightScale();
	const FRotator Turn(0.0, -90.0 - Place.Facing, 0.0);
	const FTransform Where(Turn, -Scale * Turn.RotateVector(Place.Spot), FVector(Scale));
	Parts.Reset();
	for (const TCHAR* Each : {Place.Map, Place.Lights})
	{
		if (!Each)
		{
			continue;
		}
		bool bOk = false;
		ULevelStreamingDynamic* Part = ULevelStreamingDynamic::LoadLevelInstance(ULevelStreamingDynamic::FLoadLevelInstanceParams(World, Each, Where), bOk);
		if (!bOk || !Part)
		{
			return false;
		}
		Parts.Add(Part);
	}
	World->FlushLevelStreaming(EFlushLevelStreamingType::Full);
	Placed = Where;
	bLoaded = true;
	if (!FMath::IsNearlyEqual(Scale, 1.0))
	{
		for (const TWeakObjectPtr<ULevelStreamingDynamic>& Part : Parts)
		{
			FitToScale(Part.IsValid() ? Part->GetLoadedLevel() : nullptr, Scale);
		}
	}
	// its baked lighting was built where it stood; turned, the engine asks (in development builds only) for
	// a rebuild on screen: not wanted over the game
	if (GEngine)
	{
		GEngine->bSuppressMapWarnings = true;
	}
	// the stage stands on the map's floor just here: the first solid surface down from a little above
	// where the spot should be (not the roof; not a see-through fog sheets)
	Centre = FVector::ZeroVector;
	TArray<FHitResult> Hits;
	World->LineTraceMultiByChannel(Hits, FVector(0.0, 0.0, 400.0 * Scale), FVector(0.0, 0.0, -2000.0 * Scale), ECC_Visibility);
	for (const FHitResult& Hit : Hits)
	{
		const UPrimitiveComponent* Hull = Hit.GetComponent();
		const UMaterialInterface* Look = Hull ? Hull->GetMaterial(0) : nullptr;
		if (Look && Look->GetBlendMode() != BLEND_Opaque && Look->GetBlendMode() != BLEND_Masked)
		{
			continue;
		}
		Centre.Z = Hit.ImpactPoint.Z;
		break;
	}
	UE_LOG(LogTemp, Log, TEXT("[SD] place floor at z %.0f (%d hits)"), Centre.Z, Hits.Num());

	// its own look, untouched but for what a fight needs
	APostProcessVolume* Still = World->SpawnActor<APostProcessVolume>();
	Still->bUnbound = true;
	Still->Priority = 10.f;
	Still->Settings.bOverride_MotionBlurAmount = true;
	Still->Settings.MotionBlurAmount = 0.f;
	InOwnLook(Still->Settings, Place.Aperture);
	Trim(Place);
	Tune(World, Place.Tuning);
	if (Place.Tuning.bVirtualShadows)
	{
		HoldSetting(World, TEXT("r.Shadow.Virtual.Enable"), TEXT("1"));
	}
	return true;
}

TArray<AActor*> FSDPlaceMap::Actors() const
{
	TArray<AActor*> Out;
	for (const TWeakObjectPtr<ULevelStreamingDynamic>& Part : Parts)
	{
		const ULevel* Level = Part.IsValid() ? Part->GetLoadedLevel() : nullptr;
		for (AActor* A : Level ? Level->Actors : TArray<TObjectPtr<AActor>>())
		{
			if (A)
			{
				Out.Add(A);
			}
		}
	}
	return Out;
}

void FSDPlaceMap::Trim(const FSDPlace& Place)
{
	for (AActor* A : Actors())
	{
		if (Place.Hidden && A->GetName() == Place.Hidden)
		{
			A->SetActorHiddenInGame(true);
		}
		if (!Place.bNoMist && !Place.bNoFlames)
		{
			continue;
		}
		TInlineComponentArray<USceneComponent*> Pieces(A);
		for (USceneComponent* Piece : Pieces)
		{
			const UStaticMeshComponent* Sheet = Cast<UStaticMeshComponent>(Piece);
			const UMaterialInterface* Look = Sheet ? Sheet->GetMaterial(0) : nullptr;
			UFXSystemComponent* Effect = Cast<UFXSystemComponent>(Piece);
			const UFXSystemAsset* What = Effect ? Effect->GetFXSystemAsset() : nullptr;
			const FString Name = What ? What->GetName() : FString();
			const bool bUnwanted = (Place.bNoMist && Name.Contains(TEXT("Smoke")))
				|| (Place.bNoFlames && (Name.Contains(TEXT("Fire")) || Name.Contains(TEXT("Candle"))));
			if (bUnwanted)
			{
				Effect->Deactivate();
			}
			const bool bMist = Piece->IsA<UExponentialHeightFogComponent>() || (Look && Look->GetName().Contains(TEXT("Fog")));
			if (bUnwanted || (Place.bNoMist && bMist))
			{
				Piece->SetVisibility(false);
			}
		}
	}
}

void FSDPlaceMap::Tune(UWorld* World, const FSDPlaceTuning& InTuning)
{
	// -sdtune=Exposure,Contrast,Saturation,WhiteTemp,Fog (testing) in place of the place's own
	FSDPlaceTuning T = InTuning;
	FString Test;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdtune="), Test))
	{
		TArray<FString> V;
		Test.ParseIntoArray(V, TEXT(","));
		float* Fields[] = {&T.Exposure, &T.Contrast, &T.Saturation, &T.WhiteTemp, &T.Fog};
		for (int32 i = 0; i < V.Num() && i < UE_ARRAY_COUNT(Fields); ++i)
		{
			*Fields[i] = FCString::Atof(*V[i]);
		}
	}
	if (!World || T.IsUntouched())
	{
		return;
	}
	// the map's own exposure and white balance (its strongest volume over all of it, ours not counted)
	float MapBias = 0.f;
	float Strongest = -FLT_MAX;
	for (TActorIterator<APostProcessVolume> It(World); It; ++It)
	{
		if (It->bUnbound && It->Priority < 10.f && It->Priority > Strongest)
		{
			Strongest = It->Priority;
			MapBias = It->Settings.bOverride_AutoExposureBias ? It->Settings.AutoExposureBias : 0.f;
		}
	}
	APostProcessVolume* Over = World->SpawnActor<APostProcessVolume>();
	Over->bUnbound = true;
	Over->Priority = 11.f;
	FPostProcessSettings& S = Over->Settings;
	if (T.Exposure != 0.f)
	{
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = MapBias + T.Exposure;
	}
	if (T.Contrast != 1.f)
	{
		S.bOverride_ColorContrast = true;
		S.ColorContrast = FVector4(T.Contrast, T.Contrast, T.Contrast, 1.f);
	}
	if (T.Saturation != 1.f)
	{
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(T.Saturation, T.Saturation, T.Saturation, 1.f);
	}
	if (T.WhiteTemp > 0.f)
	{
		S.bOverride_WhiteTemp = true;
		S.WhiteTemp = T.WhiteTemp;
	}
	int32 FogsChanged = 0;
	int32 ShadowsOff = 0;
	TArray<ULocalLightComponent*> Casting;
	for (AActor* A : Actors())
	{
		if (T.Fog != 1.f)
		{
			TInlineComponentArray<UExponentialHeightFogComponent*> Fogs(A);
			for (UExponentialHeightFogComponent* F : Fogs)
			{
				F->SetFogDensity(F->FogDensity * T.Fog);
				FExponentialHeightFogData Second = F->SecondFogData;
				Second.FogDensity *= T.Fog;
				F->SetSecondFogData(Second);
				++FogsChanged;
			}
		}
		if (T.ShadowLamps > 0)
		{
			TInlineComponentArray<ULocalLightComponent*> Lamps(A);
			for (ULocalLightComponent* L : Lamps)
			{
				if (L->CastShadows)
				{
					Casting.Add(L);
				}
			}
		}
		if (T.LampShadowsWithin > 0.0)
		{
			TInlineComponentArray<UPointLightComponent*> Lamps(A);
			for (UPointLightComponent* L : Lamps)
			{
				if (L->CastShadows && FVector2D(L->GetComponentLocation()).Size() > T.LampShadowsWithin)
				{
					L->SetCastShadows(false);
					++ShadowsOff;
				}
			}
		}
	}
	constexpr float kLittle = 400.f;   // (cm it reaches)
	Casting.RemoveAll([](const ULocalLightComponent* L) { return !L->CastShadows; });
	Casting.Sort([](const ULocalLightComponent& X, const ULocalLightComponent& Y)
	{
		const bool bX = X.AttenuationRadius < kLittle, bY = Y.AttenuationRadius < kLittle;
		return bX != bY ? bY : FVector2D(X.GetComponentLocation()).Size() < FVector2D(Y.GetComponentLocation()).Size();
	});
	int32 Lamps = T.ShadowLamps;
	FParse::Value(FCommandLine::Get(), TEXT("sdshadowlamps="), Lamps);
	for (int32 i = Lamps; i < Casting.Num(); ++i)
	{
		Casting[i]->SetCastShadows(false);
		++ShadowsOff;
	}
	UE_LOG(LogTemp, Log, TEXT("[SD] place tuned: exposure %+.2f (the map's %.2f), contrast %.2f, saturation %.2f, white %.0f, fog x%.2f (%d), %d lamps without shadows"),
		T.Exposure, MapBias, T.Contrast, T.Saturation, T.WhiteTemp, T.Fog, FogsChanged, ShadowsOff);
}

FVector FSDPlaceMap::ToWorld(const FVector& MapPoint) const
{
	return Placed.TransformPosition(MapPoint);
}

FRotator FSDPlaceMap::ToWorld(const FRotator& MapRotation) const
{
	return (Placed.GetRotation() * MapRotation.Quaternion()).Rotator();
}

TArray<ULightComponent*> FSDPlaceMap::SpawnFighterLights(UWorld* World, const FVector& Feet)
{
	TArray<ULightComponent*> Out;
	if (!World)
	{
		return Out;
	}
	float Strength[3] = {50.f, 250.f, 3300.f};
	FString Test;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdlights="), Test, false))
	{
		TArray<FString> Parts;
		Test.ParseIntoArray(Parts, TEXT(","));
		for (int32 i = 0; i < Parts.Num() && i < 3; ++i)
		{
			Strength[i] = FCString::Atof(*Parts[i]);
		}
	}
	// the camera is on +Y: the key from the front, a little left and above; the rim from behind, on the right
	TArray<APointLight*> Lights = {SpawnPointLight(World, Feet + FVector(-110.0, 170.0, 190.0), Strength[0], FLinearColor(0.78f, 0.85f, 1.f), 520.f),
		SpawnPointLight(World, Feet + FVector(70.0, -120.0, 210.0), Strength[1], FLinearColor(1.f, 0.14f, 0.07f), 420.f)};
	// (the rim lights the mist behind the fighter less: a faint glow, not a fire)
	Lights[1]->PointLightComponent->SetVolumetricScatteringIntensity(0.3f);
	// lamps of a real size, with a softer shine on the shiny leather
	for (APointLight* L : Lights)
	{
		L->PointLightComponent->SetSourceRadius(25.f);
		L->PointLightComponent->SetSoftSourceRadius(25.f);
		L->PointLightComponent->SetSpecularScale(0.6f);
		Out.Add(L->PointLightComponent);
	}
	if (Strength[2] <= 0.f)
	{
		return Out;
	}
	// and a cold, narrow light straight down from high above, as through a gap in the roof: the head and
	// shoulders lit from above, a pale pool on the ground, the fighter's shadow at its feet
	ASpotLight* Top = World->SpawnActor<ASpotLight>(Feet + FVector(0.0, 20.0, 650.0), FRotator(-90.0, 0.0, 0.0));
	Top->SetMobility(EComponentMobility::Movable);
	USpotLightComponent* C = Top->SpotLightComponent;
	C->SetIntensityUnits(ELightUnits::Candelas);
	C->SetIntensity(Strength[2]);
	C->SetLightColor(FLinearColor(0.72f, 0.82f, 1.f));
	C->SetInnerConeAngle(7.f);
	C->SetOuterConeAngle(16.f);
	C->SetAttenuationRadius(1000.f);
	C->SetSourceRadius(20.f);
	C->SetSpecularScale(0.6f);
	C->SetCastShadows(true);
	C->SetVolumetricScatteringIntensity(1.5f);
	Out.Add(C);
	return Out;
}

bool FSDPlaceFightStage::Build(UWorld* World, double HalfWidth)
{
	// the place shrunk round its camera: through it, the place looks just as it was set, while the fighters (their
	// own size) stand as near to it as MK1 has them. In its own light, the fighters as well
	FVector Centre;
	if (!Map.Load(World, Place, Centre))
	{
		return false;
	}
	if (Place.LeftFill > 0.f)
	{
		UPointLightComponent* C = SpawnPointLight(World, FVector(0.0, 330.0, 300.0), 0.f, FLinearColor(0.8f, 0.9f, 1.f), 900.f)->PointLightComponent;
		C->SetSourceRadius(60.f);   // soft: no hard glints
		Fill = C;
	}
	UE_LOG(LogTemp, Log, TEXT("[SD] %s: the place at %.3f of its size"), *Describe(), Place.FightScale());
	// the fighters stand at z 0 (and the place has no walls of its own at the stage's edges: the fight core
	// stops the fighters there, HalfWidth from the middle)
	if (FMath::Abs(Centre.Z) > 15.0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] %s: the floor is %.0f cm from the fighters' feet"), *Describe(), Centre.Z);
	}
	return true;
}

void FSDPlaceFightStage::Follow(const TArray<TObjectPtr<ASDFighterActor>>& Fighters)
{
	if (!Fill.IsValid() || Fighters.Num() < 2 || !Fighters[0] || !Fighters[1])
	{
		return;
	}
	const double X = (Fighters[0]->GetActorLocation().X + Fighters[1]->GetActorLocation().X) / 2.0;
	Fill->SetWorldLocation(FVector(X + 60.0, 330.0, 300.0));
	Fill->SetIntensity(Place.LeftFill * FMath::SmoothStep(100.f, 450.f, float(-X)));
}

bool FSDPlaceFightStage::GetShot(FSDStageShot& Out) const
{
	Out.At = Map.ToWorld(Place.Camera);
	Out.Look = Map.ToWorld(FRotator(Place.Pitch, Place.Facing, 0.0));
	Out.Fov = Place.Fov;
	return Map.IsLoaded();
}
