#include "SDCaveStage.h"

#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SpotLight.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "SDFighterActor.h"

namespace
{
	// the pack's maps: its cave, and its night lights on top
	const TCHAR* kCaveMaps[] = {TEXT("/Game/ASIAN_Cave/MAPS/Asian_Cave"), TEXT("/Game/ASIAN_Cave/MAPS/LIGHTING_NIGHT")};

	// the fight's places, each filmed through its camera as it was set in the editor (35 mm lens, level).
	// TEMPLE (SD_Stage_1, 7.2 m up, looking east at the temple's whole front): the fighters on the stone terrace
	// 29 m off, their feet 7% up the picture. FOREST (SD_Stage_2, looking north into the trees): on the grass
	// 16 m off, their feet 4% up. Each line is flat to a few cm over the whole 15 m stage, nothing stands in it,
	// and the camera sees all of it
	// Fab packs' maps. They have no collision: their floors were found from their meshes' bounds. HOSPITAL
	// (DemoMap, SD_Stage_1, 21 mm, looking south down the ward): the fighters 3.8 m off. SUBWAY (Metro,
	// SD_Stage_1, 16 mm, looking west along the tunnel floor): 2.4 m off; SUBWAY 2 (SD_Stage_2, 9.6 mm, looking
	// east): 3.6 m off. BUILDING (Industrial_UnfinishedBuilding, SD_Stage_1, 17.6 mm, looking east across the
	// bare concrete floor): 4.0 m off, lit by its ceiling's lamps only, four times as bright as they are set (its
	// windows' lamps, all casting shadows, made it half as fast). Its floor stopped 1.3 m short of the stage's right
	// end, with no wall there: closed as at its left end (Copies: the floor mirrored on past its edge, the left
	// end's wall and corner pillar mirrored to as far right of the middle as they are left of it, and one more
	// ceiling lamp, the others being too far to light it), the black frame its pack shows the room in taken off
	// the floor there (Hidden). All with their feet 7% up the picture, on floor flat to a few cm over
	// the whole 15 m stage. TEMPLE and FOREST without the cave's mist
	const TCHAR* kHospitalMap = TEXT("/Game/Horror_Hospital/Maps/DemoMap");
	const TCHAR* kSubwayMap = TEXT("/Game/ModularSubwayTunnels/Scenes/Metro");
	const TCHAR* kBuildingMap = TEXT("/Game/Scene_UnfinishedBuilding/Maps/Industrial_UnfinishedBuilding");
	const TArray<FSDCavePlace> kPlaces = {
		{TEXT("hospital"), TEXT("HOSPITAL"), FVector(920.0, 7844.0, 18.0), -90.0, FVector(920.0, 8220.0, 120.0), 0.0, 58.97f, kHospitalMap},
		{TEXT("subway"), TEXT("SUBWAY"), FVector(4952.0, -16716.0, -183.0), 176.8, FVector(5193.0, -16729.0, -54.0), 0.0, 96.73f, kSubwayMap, 8.f},
		{TEXT("subway2"), TEXT("SUBWAY 2"), FVector(-20.0, -460.0, -183.0), 0.0, FVector(-380.0, -460.0, 30.0), 0.0, 102.04f, kSubwayMap},
		{TEXT("building"), TEXT("BUILDING"), FVector(5754.0, -1370.0, 29.0), 0.0, FVector(5350.0, -1370.0, 160.0), 0.0, 68.14f, kBuildingMap, 2.8f, 4.f, false, TEXT("FrameDisplay"), true,
			{{FVector(5279.4, -2263.5, 10.0), FVector(5279.4, 903.5, 10.0), true},
				{FVector(5640.4, -2246.5, 230.0), FVector(5640.4, -493.5, 230.0), true},
				{FVector(5986.4, -2256.5, 10.0), FVector(5986.4, -483.5, 10.0), true},
				{FVector(5802.5, -1136.7, 308.0), FVector(5640.0, -584.0, 308.0), false, 20.0}}},
		{TEXT("temple"), TEXT("TEMPLE"), FVector(6807.0, -1622.0, 242.0), 0.0, FVector(3897.7, -1621.7, 720.1), 0.0, 37.5f, nullptr, 2.8f, 0.f, true},
		{TEXT("forest"), TEXT("FOREST"), FVector(3100.0, 113.0, 25.0), 90.0, FVector(3100.0, -1510.0, 310.0), 0.0, 37.5f, nullptr, 2.8f, 0.f, true},
	};

	// the dark parts' colour (times FSDCaveLook::Shadows), and all of it a little cold
	const FLinearColor kCaveShadowTint(0.88f, 0.96f, 1.18f);
	const FLinearColor kCaveTint(0.9f, 0.97f, 1.06f);

	// a cave shrunk round its camera (FSDCaveStage::Load, Scale) lit and misted as it was before: its lamps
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

	// a fight's place in its map's own look (FSDCaveStage::Load, bOwnLook): its own light, colours and exposure,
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

	// how far (cm) from the fighters' line towards the camera a ceiling's lamp may hang and still cast shadows. Each
	// lamp's shadows cost a good part of a frame: those over the fighters are enough to put shadows at their feet
	constexpr double kShadowsWithin = 200.0;

	// a lamp hanging over the fighters' line goes back from it, light, tubes and housing: a body knocked high flew
	// right through it (BUILDING's hang at 240 cm), and its shadow then swept over the whole wall for a few frames
	void ClearTheLine(ULevel* Level, const URectLightComponent* Lamp)
	{
		constexpr double kBack = -100.0;       // cm, away from the camera
		constexpr double kHousing = 80.0;      // cm: what is no bigger than this and this near is part of the lamp
		const FVector At = Lamp->GetComponentLocation();
		if (FMath::Abs(At.Y) > FMath::Abs(kBack))
		{
			return;
		}
		for (AActor* A : Level->Actors)
		{
			FVector Mid, Half;
			if (!A || !A->GetRootComponent()) continue;
			A->GetActorBounds(false, Mid, Half);
			if (A == Lamp->GetOwner() || (Half.GetMax() > 0.5 && Half.GetMax() < kHousing && FVector::Dist(Mid, At) < kHousing))
			{
				A->GetRootComponent()->SetMobility(EComponentMobility::Movable);
				A->AddActorWorldOffset(FVector(0.0, kBack, 0.0));
			}
		}
	}

	// a level's rect lights off but those shining (nearly) straight down: a ceiling's lamps, switched on (BUILDING's
	// are off in its map, only their tubes glow: bAffectsWorld) and Times as bright, the row near the camera (the
	// fighters' line is the world's y 0, the camera at +Y of it) without shadows
	int32 CeilingLightsOnly(ULevel* Level, float Times)
	{
		int32 Off = 0;
		for (AActor* A : Level ? Level->Actors : TArray<TObjectPtr<AActor>>())
		{
			TInlineComponentArray<URectLightComponent*> Rects(A);
			for (URectLightComponent* R : Rects)
			{
				if (R->GetForwardVector().Z > -0.9)
				{
					R->SetVisibility(false);
					++Off;
				}
				else
				{
					ClearTheLine(Level, R);
					R->bAffectsWorld = true;
					R->SetCastShadows(R->CastShadows && R->GetComponentLocation().Y < kShadowsWithin);
					R->MarkRenderStateDirty();
					// (a light set in EV, a power of two: that many times as bright is its log added)
					R->SetIntensity(R->IntensityUnits == ELightUnits::EV ? R->Intensity + FMath::Log2(Times) : R->Intensity * Times);
				}
			}
		}
		return Off;
	}

	// a level's mist taken away: its height fog, its smoke (effects with "Smoke" in their names), its fog sheets
	// (meshes with "Fog" in their material's name)
	int32 TakeAwayMist(ULevel* Level)
	{
		int32 Off = 0;
		for (AActor* A : Level ? Level->Actors : TArray<TObjectPtr<AActor>>())
		{
			TInlineComponentArray<UExponentialHeightFogComponent*> Fogs(A);
			for (UExponentialHeightFogComponent* F : Fogs)
			{
				F->SetVisibility(false);
				++Off;
			}
			TInlineComponentArray<UFXSystemComponent*> Effects(A);
			for (UFXSystemComponent* E : Effects)
			{
				const UFXSystemAsset* What = E->GetFXSystemAsset();
				if (What && What->GetName().Contains(TEXT("Smoke")))
				{
					E->Deactivate();
					E->SetVisibility(false);
					++Off;
				}
			}
			TInlineComponentArray<UStaticMeshComponent*> Meshes(A);
			for (UStaticMeshComponent* M : Meshes)
			{
				const UMaterialInterface* Look = M->GetMaterial(0);
				if (Look && Look->GetName().Contains(TEXT("Fog")))
				{
					M->SetVisibility(false);
					++Off;
				}
			}
		}
		return Off;
	}

	// Nanite drawn or not, in the game's whole picture (which outlives the level: every place sets it as it comes in)
	void DrawNanite(UWorld* World, bool bDraw)
	{
		if (UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr)
		{
			Viewport->EngineShowFlags.SetNaniteMeshes(bDraw);
		}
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
}

FSDCaveLook FSDCaveLook::WithTestSwitches() const
{
	FSDCaveLook L = *this;
	const TCHAR* Line = FCommandLine::Get();
	FParse::Value(Line, TEXT("sdexposure="), L.Exposure);
	FParse::Value(Line, TEXT("sdfog="), L.Fog);
	TArray<FString> Parts;
	FString Test;
	if (FParse::Value(Line, TEXT("sdgrade="), Test, false) && Test.ParseIntoArray(Parts, TEXT(",")) == 3)
	{
		L.Saturation = FCString::Atof(*Parts[0]);
		L.Shadows = FCString::Atof(*Parts[1]);
		L.Greens = FCString::Atof(*Parts[2]);
	}
	if (FParse::Value(Line, TEXT("sdfilm="), Test, false) && Test.ParseIntoArray(Parts, TEXT(",")) == 2)
	{
		L.FilmSlope = FCString::Atof(*Parts[0]);
		L.FilmToe = FCString::Atof(*Parts[1]);
	}
	if (FParse::Value(Line, TEXT("sdlamps="), Test, false) && Test.ParseIntoArray(Parts, TEXT(",")) == 2)
	{
		L.Lamps = FCString::Atof(*Parts[0]);
		L.LampHaze = FCString::Atof(*Parts[1]);
	}
	FParse::Value(Line, TEXT("sdkey="), L.Key);
	return L;
}

const TArray<FSDCavePlace>& FSDCaveStage::FightPlaces()
{
	// (the packs are not in git: each of us has the places whose maps they have)
	static const TArray<FSDCavePlace> There = []()
	{
		TArray<FSDCavePlace> Out;
		for (const FSDCavePlace& P : kPlaces)
		{
			if (FPackageName::DoesPackageExist(P.Map ? P.Map : kCaveMaps[0]))
			{
				Out.Add(P);
			}
		}
		return Out;
	}();
	return There;
}

const FSDCavePlace* FSDCaveStage::FindPlace(const FString& Id)
{
	return kPlaces.FindByPredicate([&Id](const FSDCavePlace& P) { return Id.Equals(P.Id, ESearchCase::IgnoreCase); });
}

bool FSDCaveStage::IsThere()
{
	return FPackageName::DoesPackageExist(kCaveMaps[0]) && !FParse::Param(FCommandLine::Get(), TEXT("sdnocave"));
}

bool FSDCaveStage::Load(UWorld* World, const FVector& Spot, double Facing, FVector& Centre, const FSDCaveLook& InLook, double Scale,
	const TCHAR* Map, bool bOwnLook, float Fstop)
{
	const FSDCaveLook Look = InLook.WithTestSwitches();
	if (!World || (Map ? !FPackageName::DoesPackageExist(Map) : !IsThere()))
	{
		return false;
	}
	TArray<const TCHAR*> Maps;
	if (Map)
	{
		Maps.Add(Map);
	}
	else
	{
		Maps.Append(kCaveMaps, UE_ARRAY_COUNT(kCaveMaps));
	}
	// turned so the pack's Facing becomes our -Y, moved so the spot comes to the middle, and shrunk round it
	const FRotator Turn(0.0, -90.0 - Facing, 0.0);
	const FVector Shift = -Scale * Turn.RotateVector(Spot);
	const FTransform Where(Turn, Shift, FVector(Scale));
	Parts.Reset();
	for (const TCHAR* Each : Maps)
	{
		bool bOk = false;
		ULevelStreamingDynamic* Part = ULevelStreamingDynamic::LoadLevelInstance(ULevelStreamingDynamic::FLoadLevelInstanceParams(World, Each, Where), bOk);
		if (!bOk || !Part)
		{
			return false;
		}
		Parts.Add(Part);
	}
	World->FlushLevelStreaming(EFlushLevelStreamingType::Full);
	DrawNanite(World, true);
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
	// the stage stands on the cave's floor just here: the first solid surface down from a little above
	// where the spot should be (not the roof; not the pack's see-through fog sheets)
	Centre = FVector::ZeroVector;
	TArray<FHitResult> Hits;
	World->LineTraceMultiByChannel(Hits, FVector(0.0, 0.0, 400.0 * Scale), FVector(0.0, 0.0, -2000.0 * Scale), ECC_Visibility);
	for (const FHitResult& Hit : Hits)
	{
		const UPrimitiveComponent* Part = Hit.GetComponent();
		const UMaterialInterface* Look = Part ? Part->GetMaterial(0) : nullptr;
		if (Look && Look->GetBlendMode() != BLEND_Opaque && Look->GetBlendMode() != BLEND_Masked)
		{
			continue;
		}
		Centre.Z = Hit.ImpactPoint.Z;
		break;
	}
	UE_LOG(LogTemp, Log, TEXT("[SD] cave stage floor at z %.0f (%d hits)"), Centre.Z, Hits.Num());

	// the cave's own look (its post-process volume: colours, bloom), untouched: only the exposure fixed, the
	// grim grade on top, and no motion blur
	APostProcessVolume* Still = World->SpawnActor<APostProcessVolume>();
	Still->bUnbound = true;
	Still->Priority = 10.f;
	FPostProcessSettings& S = Still->Settings;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.f;
	if (bOwnLook)
	{
		InOwnLook(S, Fstop);
		return true;
	}
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = 0;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = Look.Exposure;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(Look.Saturation, Look.Saturation * Look.Greens, Look.Saturation, 1.f);
	S.bOverride_ColorGainShadows = true;
	S.ColorGainShadows = FVector4(Look.Shadows * kCaveShadowTint.R, Look.Shadows * kCaveShadowTint.G, Look.Shadows * kCaveShadowTint.B, 1.f);
	S.bOverride_ColorGain = true;
	S.ColorGain = FVector4(kCaveTint.R, kCaveTint.G, kCaveTint.B, 1.f);
	// (the grade's contrast held at 1, the cave's own included: see FSDCaveLook::FilmSlope)
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.f);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = Look.Vignette;
	S.bOverride_FilmSlope = true;
	S.FilmSlope = Look.FilmSlope;
	S.bOverride_FilmToe = true;
	S.FilmToe = Look.FilmToe;
	// its mist: thinner (or thicker)
	if (!FMath::IsNearlyEqual(Look.Fog, 1.f))
	{
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
		{
			if (UExponentialHeightFogComponent* Fog = It->GetComponent())
			{
				Fog->SetFogDensity(Fog->FogDensity * Look.Fog);
				Fog->SetVolumetricFogExtinctionScale(Fog->VolumetricFogExtinctionScale * Look.Fog);
			}
		}
	}
	return true;
}

void FSDCaveStage::Trim(UWorld* World, const FSDCavePlace& Place)
{
	float CeilingLights = Place.CeilingLights;
	if (CeilingLights > 0.f)
	{
		FParse::Value(FCommandLine::Get(), TEXT("sdceiling="), CeilingLights);
	}
	const bool bCeilingOnly = CeilingLights > 0.f;
	int32 LightsOff = 0;
	int32 MistOff = 0;
	int32 ActorsOff = 0;
	int32 NanitesOff = 0;
	for (const TWeakObjectPtr<ULevelStreamingDynamic>& Part : Parts)
	{
		ULevel* Level = Part.IsValid() ? Part->GetLoadedLevel() : nullptr;
		LightsOff += bCeilingOnly ? CeilingLightsOnly(Level, CeilingLights) : 0;
		MistOff += Place.bNoMist ? TakeAwayMist(Level) : 0;
		for (AActor* A : Level ? Level->Actors : TArray<TObjectPtr<AActor>>())
		{
			if (A && Place.Hidden && A->GetClass()->GetName().Contains(Place.Hidden))
			{
				A->SetActorHiddenInGame(true);
				++ActorsOff;
			}
			TInlineComponentArray<UStaticMeshComponent*> Meshes(A);
			for (UStaticMeshComponent* M : Meshes)
			{
				if (Place.bNoNanite)
				{
					M->SetForceDisableNanite(true);
					++NanitesOff;
				}
			}
		}
	}
	if (Place.bNoNanite)
	{
		DrawNanite(World, false);
	}
	if (bCeilingOnly || Place.bNoMist || Place.Hidden || Place.bNoNanite)
	{
		UE_LOG(LogTemp, Log, TEXT("[SD] trimmed: %d rect lights off (the ceiling's x%.1f), %d mist parts off, %d actors hidden, %d meshes without Nanite"), LightsOff, CeilingLights, MistOff, ActorsOff, NanitesOff);
	}
}

void FSDCaveStage::CopyParts(UWorld* World, const TArray<FSDPartCopy>& Copies)
{
	for (const FSDPartCopy& Copy : Copies)
	{
		TArray<AActor*> Of;
		for (const TWeakObjectPtr<ULevelStreamingDynamic>& Part : Parts)
		{
			const ULevel* Level = Part.IsValid() ? Part->GetLoadedLevel() : nullptr;
			for (AActor* A : Level ? Level->Actors : TArray<TObjectPtr<AActor>>())
			{
				if (A && A->GetRootComponent() && Placed.InverseTransformPosition(A->GetActorLocation()).Equals(Copy.From, Copy.Reach))
				{
					Of.Add(A);
				}
			}
		}
		for (AActor* A : Of)
		{
			FTransform Where = A->GetActorTransform().GetRelativeTransform(Placed);
			Where.SetLocation(Copy.To + Where.GetLocation() - Copy.From);
			if (Copy.bMirrored)
			{
				Where.SetScale3D(Where.GetScale3D() * FVector(1.0, -1.0, 1.0));
			}
			// (spawned as it is, everything set on it with it; then made movable, to be put in its place)
			FActorSpawnParameters As;
			As.Template = A;
			As.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AActor* New = World->SpawnActor(A->GetClass(), nullptr, As))
			{
				New->GetRootComponent()->SetMobility(EComponentMobility::Movable);
				New->SetActorTransform(Where * Placed);
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[SD] %d of the map's actors at %s copied to %s"), Of.Num(), *Copy.From.ToCompactString(), *Copy.To.ToCompactString());
	}
}

FVector FSDCaveStage::ToWorld(const FVector& PackPoint) const
{
	return Placed.TransformPosition(PackPoint);
}

FRotator FSDCaveStage::ToWorld(const FRotator& PackRotation) const
{
	return (Placed.GetRotation() * PackRotation.Quaternion()).Rotator();
}

TArray<ULightComponent*> FSDCaveStage::SpawnFighterLights(UWorld* World, const FVector& Feet, const FSDCaveLook& InLook)
{
	const FSDCaveLook Look = InLook.WithTestSwitches();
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
	const float Key = Strength[0] * Look.Lamps * Look.Key;
	const float Rim = Strength[1] * Look.Lamps;
	// the camera is on +Y: the key from the front, a little left and above; the rim from behind, on the right
	TArray<APointLight*> Lights = {SpawnPointLight(World, Feet + FVector(-110.0, 170.0, 190.0), Key, FLinearColor(0.78f, 0.85f, 1.f), 520.f),
		SpawnPointLight(World, Feet + FVector(70.0, -120.0, 210.0), Rim, FLinearColor(1.f, 0.14f, 0.07f), 420.f)};
	// (the rim lights the cave's mist behind the fighter less: a faint glow, not a fire)
	Lights[1]->PointLightComponent->SetVolumetricScatteringIntensity(0.3f * Look.LampHaze);
	// lamps of a real size, with a softer shine on the shiny leather
	for (APointLight* L : Lights)
	{
		L->PointLightComponent->SetSourceRadius(25.f);
		L->PointLightComponent->SetSoftSourceRadius(25.f);
		L->PointLightComponent->SetSpecularScale(0.6f);
		Out.Add(L->PointLightComponent);
	}
	if (!Look.bTopLight || Strength[2] <= 0.f)
	{
		return Out;
	}
	// and a cold, narrow light straight down from high above, as through a gap in the cave's roof: the head and
	// shoulders lit from above, a pale pool on the ground, the fighter's shadow at its feet
	ASpotLight* Top = World->SpawnActor<ASpotLight>(Feet + FVector(0.0, 20.0, 650.0), FRotator(-90.0, 0.0, 0.0));
	Top->SetMobility(EComponentMobility::Movable);
	USpotLightComponent* C = Top->SpotLightComponent;
	C->SetIntensityUnits(ELightUnits::Candelas);
	C->SetIntensity(Strength[2] * Look.Lamps);
	C->SetLightColor(FLinearColor(0.72f, 0.82f, 1.f));
	C->SetInnerConeAngle(7.f);
	C->SetOuterConeAngle(16.f);
	C->SetAttenuationRadius(1000.f);
	C->SetSourceRadius(20.f);
	C->SetSpecularScale(0.6f);
	C->SetCastShadows(true);
	C->SetVolumetricScatteringIntensity(1.5f * Look.LampHaze);
	Out.Add(C);
	return Out;
}

double FSDCaveFightStage::ScaleFor(const FSDCavePlace& P)
{
	// how far along its view the camera must be from a fighter for it to stand kFighterShare of the picture's
	// height, against how far it is
	const double TanHigh = FMath::Tan(FMath::DegreesToRadians(P.Fov * 0.5)) * 9.0 / 16.0;
	const double Want = kFighterHeight / (kFighterShare * 2.0 * TanHigh);
	const double Along = (P.Spot - P.Camera) | FRotator(P.Pitch, P.Facing, 0.0).Vector();
	double Scale = Along > 1.0 ? Want / Along : 1.0;
	FParse::Value(FCommandLine::Get(), TEXT("sdcavescale="), Scale);
	return FMath::Clamp(Scale, 0.05, 2.0);
}

bool FSDCaveFightStage::Build(UWorld* World, double HalfWidth)
{
	// the place shrunk (or grown) round its camera: through it, the place looks just as it was set, while the
	// fighters (their own size) stand as near to it as MK1 has them. In its own look: lit by its own lights,
	// the fighters as well
	const double Scale = ScaleFor(Place);
	FVector Centre;
	if (!Cave.Load(World, Place.Spot, Place.Facing, Centre, FSDCaveLook::Menu(), Scale, Place.Map, true, Place.Aperture))
	{
		return false;
	}
	Cave.Trim(World, Place);
	Cave.CopyParts(World, Place.Copies);
	UE_LOG(LogTemp, Log, TEXT("[SD] %s: the place at %.3f of its size"), *Describe(), Scale);
	// the fighters stand at z 0 (and the place has no walls of its own at the stage's edges: the fight core
	// stops the fighters there, HalfWidth from the middle)
	if (FMath::Abs(Centre.Z) > 15.0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] %s: the floor is %.0f cm from the fighters' feet"), *Describe(), Centre.Z);
	}
	return true;
}

bool FSDCaveFightStage::GetShot(FSDStageShot& Out) const
{
	Out.At = Cave.ToWorld(Place.Camera);
	Out.Look = Cave.ToWorld(FRotator(Place.Pitch, Place.Facing, 0.0));
	Out.Fov = Place.Fov;
	return Cave.IsLoaded();
}
