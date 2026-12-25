#include "SDPlaceStage.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/SkyLight.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SpotLight.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureCube.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "SDFighterActor.h"
#include "TimerManager.h"

const TCHAR* const FSDPlace::Main = TEXT("dojo");

namespace
{
	const TCHAR* const kEvenSky = TEXT("/Engine/EngineResources/GrayLightTextureCube.GrayLightTextureCube");

	const FSDPlace kPlaces[] = {
		// the Mishima_DOJO pack's great golden statue. (The user's own camera, SD_FightCamera; the floor is the round
		// stone floor's, its meshes have no collision. Its room is 14 m wide between pillars that would hide a fighter
		// standing beside them: the stage ends before them)
		{TEXT("dojo"), TEXT("DOJO"), TEXT("/Game/Mishima_DOJO/Levels/Showcase"), FVector(159.0, -10.0, 0.6), 0.0, FVector(-1050.0, -10.0, 170.0), 0.0, 32.32f, 2.8f,
			{-1.1f, 1.12f, 1.05f, 6900.f, 0.45f, 900.0, 7, true}, 640.0, nullptr, false, nullptr, true},
		// the user's own cameras (each named SD_Center in its map), the fighters where the floor meets the foot of the picture; the
		// maps, their light and exposure are the story's own places' below.
		// The dungeon: between its cells, looking along the hall from just before them (a 13 mm lens). With Nanite its
		// lamps' shadows are slow: 18 frames a second at 1080p, and over 40 without, the picture the same
		{TEXT("dungeon"), TEXT("BONE CRYPT"), TEXT("/Game/Dungeon/Levels/Dungeon_Demo_00"), FVector(-1460.9, -8.0, 0.2), 91.0, FVector(-1456.3, -271.8, 100.0), -1.6, 83.70f, 2.8f,
			{0.f, 1.f, 1.f, 0.f, 1.f, 0.0, 7, false, 13.7f}, 400.0, nullptr, false, TEXT("SM_Torture_Devices_Cage_Open2"), false, 0.f, 0.66f, false, 2.f,
			TEXT("r.Nanite 0"), 1.2, TEXT("SM_Torture_Devices_Cage_Open4"), TEXT("/Game/Dungeon/Meshes/Props/SM_Torture_Devices_Cage.SM_Torture_Devices_Cage"), FVector(0.0, 28.0, 0.0),
			TEXT("SM_Ground4,SM_Ground128,"), {}, FVector4f(0.f, 0.f, 0.f, 0.f), {},
			{{FVector(0.0, -300.0, 330.0), FLinearColor(1.f, 0.72f, 0.42f), 17.f, 50.f}, {FVector(-300.0, 230.0, 330.0), FLinearColor(1.f, 0.75f, 0.5f), 9.f, 40.f}}, true, 1.4f},
		// the canal at night: the paved way before the stairs (a 21 mm lens)
		{TEXT("canal"), TEXT("DROWNED GATE"), TEXT("/Game/Singapore_Canal/Map/Singapore_Canal"), FVector(-308.4, 1862.2, 708.6), 90.0, FVector(-308.4, 1330.2, 848.6), 0.0, 58.16f, 2.8f,
			{-0.5f, 1.08f, 0.85f, 0.f, 1.f, 0.0, 0, false, 9.3f, FRotator::ZeroRotator, 0.5f}, 500.0, TEXT("/Game/Singapore_Canal/Map/Night01"), false, nullptr, false, 0.f, 14.f, false, 0.f, nullptr, 0.0, nullptr, nullptr, FVector::ZeroVector, nullptr, {}, FVector4f(0.f, 0.f, 0.f, 0.f), {40.0, 2.5f, 8.f, FLinearColor(0.02f, 0.035f, 0.035f)},
			{{FVector(-330.0, 70.0, 420.0), FLinearColor(0.72f, 0.85f, 1.f), 45.f, 30.f}, {FVector(60.0, -330.0, 360.0), FLinearColor(1.f, 0.75f, 0.45f), 10.f, 48.f}}, false, 1.4f},
		// the garden: on the bank of the lotus pond (a 12 mm lens), its sun low and warm, from the left before the pavilion.
		// No motion blur: its water, which lies under the ground the fighters stand on, moves in the blur's eyes, and streaks of it
		// came through the ground and their feet. (And so no need to work out how each leaf moves.) Its leaves
		// and their shadows a little simpler: 34 -> 45 frames a second at 1080p
		{TEXT("lotus"), TEXT("BLOOD MOON GARDEN"), TEXT("/Game/YunseondoGarden/Map/Demo_Seyeonjeong"), FVector(-92.2, 1339.4, 1385.5), -94.6, FVector(-66.8, 1655.4, 1507.1), 3.0, 88.06f, 2.8f,
			{0.5f, 1.2f, 0.95f, 6500.f, 0.5f, 0.0, 0, false, -3.4f, FRotator(-7.5, -60.0, 0.0), 0.f,
				FLinearColor(1.f, 0.12f, 0.06f), FLinearColor(1.f, 0.35f, 0.13f), true}, 500.0, nullptr, false, nullptr, false, 0.f, 92000.f, false, 0.55f,
			TEXT("r.MotionBlurQuality 0,r.Velocity.EnableVertexDeformation 0,"
				"r.Shadow.RadiusThreshold 0.12,r.Shadow.CSM.MaxCascades 1,foliage.LODDistanceScale 0.5"), 0.0, nullptr, nullptr, FVector::ZeroVector, nullptr,
			{TEXT("/Game/YunseondoGarden/Material/MI_Ground02A.MI_Ground02A"), 52.0, 260.0, FVector(0.111609, -1.05860e-4, 5.76297e-5), FVector(1.025796, -5.82234e-5, -1.05559e-4), FVector(70.0, 50.0, 205.0),
				FColor(70, 120, 120), FColor(0, 15, 15)},
			FVector4f(0.21f, 0.23f, 0.24f, 0.062f), {},
			{{FVector(-800.0, 340.0, 340.0), FLinearColor(1.f, 0.47f, 0.27f), 70.f, 34.f}}, false, 2.8f},
		// the ASIAN_Cave pack's temple at night (SD_Stage_1, a 35 mm lens 7.2 m up, looking at the temple's whole front):
		// the fighters on the stone terrace 29 m off, flat to a few cm, their feet 7% up the
		// picture. (Further than 5.6 m from the middle is deep in the bushes.) Without the cave's mist, and without a bush that stood in front of the left end
		{TEXT("temple"), TEXT("TEMPLE"), TEXT("/Game/ASIAN_Cave/MAPS/Asian_Cave"), FVector(6807.0, -1622.0, 242.0), 0.0, FVector(3897.7, -1621.7, 720.1), 0.0, 37.5f, 2.8f,
			{}, 560.0, TEXT("/Game/ASIAN_Cave/MAPS/LIGHTING_NIGHT"), true, TEXT("SM_Common_Hazel6_3"), false, 130.f, 12.f, true},
		// the story's own. Each has its exposure set by hand (FSDPlaceTuning::Fixed), and Lamps so that our own lights look as
		// bright as in the dojo: two to the power of (13.1 - Fixed).
		// The dungeon under the King's hall (PackDev's Dungeon): its middle, with cells on both sides, half as big again
		{TEXT("cell"), TEXT("CELL"), TEXT("/Game/Dungeon/Levels/Dungeon_Demo_00"), FVector(-1500.0, 0.0, -7.0), 180.0, FVector(-1030.0, 0.0, 86.0), 0.0, 40.f, 2.8f,
			{0.f, 1.f, 1.f, 0.f, 1.f, 0.0, 0, false, 12.5f}, 370.0, nullptr, false, TEXT("SM_Torture_Devices_Cage_Open4"), false, 0.f, 1.5f, true},
		// the King's gate and the road from it, at night (Leartes' Asian Canal): the paved place by the water
		{TEXT("gate"), TEXT("GATE"), TEXT("/Game/Singapore_Canal/Map/Singapore_Canal"), FVector(230.0, -700.0, 630.0), 0.0, FVector(-431.0, -700.0, 760.0), 0.0, 40.f, 2.8f,
			{0.f, 1.f, 1.f, 0.f, 1.f, 0.0, 0, false, 10.3f, FRotator::ZeroRotator, 0.5f}, 500.0, TEXT("/Game/Singapore_Canal/Map/Night01"), false, nullptr, false, 0.f, 7.f, true},
		// where Shura lives in the end: the terrace before the pavilion in the lotus pond (KCISA's Seyeonjeong)
		{TEXT("garden"), TEXT("GARDEN"), TEXT("/Game/YunseondoGarden/Map/Demo_Seyeonjeong"), FVector(-640.0, 0.0, 1350.0), 0.0, FVector(-1301.0, 0.0, 1480.0), 0.0, 40.f, 2.8f,
			{0.f, 1.f, 1.f, 0.f, 1.f, 0.0, 0, false, -2.5f, FRotator(-9.0, 205.0, 0.0)}, 500.0, nullptr, false, nullptr, false, 0.f, 49000.f, true},
		// a clearing in the woods on a grey morning, put together by Tools/make_forest.py out of Epic's spruces and Megascans' ground
		{TEXT("forest"), TEXT("FOREST"), TEXT("/Game/ForestSet/Forest"), FVector(0.0, 0.0, 0.0), -90.0, FVector(0.0, 661.0, 130.0), 0.0, 40.f, 2.8f,
			{0.f, 1.f, 1.f, 0.f, 1.f, 0.0, 0, false, 8.1f}, 500.0, nullptr, false, nullptr, false, 0.f, 32.f, true},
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
	// - Fixed: its exposure by hand instead of its own (FSDPlaceTuning; -sdfixed= for testing)
	void InOwnLook(FPostProcessSettings& Over, float Fstop, float Fixed)
	{
		FParse::Value(FCommandLine::Get(), TEXT("sdfixed="), Fixed);
		if (Fixed != 0.f)
		{
			Over.bOverride_AutoExposureMethod = Over.bOverride_AutoExposureApplyPhysicalCameraExposure = Over.bOverride_AutoExposureBias = true;
			Over.AutoExposureMethod = AEM_Manual;
			Over.AutoExposureApplyPhysicalCameraExposure = true;
			Over.AutoExposureBias = Fixed;
			Over.bOverride_CameraISO = Over.bOverride_CameraShutterSpeed = true;
			Over.CameraISO = 100.f;
			Over.CameraShutterSpeed = 60.f;
			// (and no dirt on the lens: light on somebody made spots before the face)
			Over.bOverride_BloomDirtMaskIntensity = Over.bOverride_LensFlareIntensity = true;
			Over.BloomDirtMaskIntensity = Over.LensFlareIntensity = 0.f;
		}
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

	ASpotLight* SpawnStageLamp(UWorld* World, const FSDStageLamp& Lamp, float Strength)
	{
		const FVector Middle(0.0, 0.0, 70.0);
		ASpotLight* L = World->SpawnActor<ASpotLight>();
		L->SetMobility(EComponentMobility::Movable);
		L->SetActorLocationAndRotation(Lamp.From, (Middle - Lamp.From).Rotation());   // (spawned turned, it adds its own quarter turn)
		USpotLightComponent* C = L->SpotLightComponent;
		C->SetIntensityUnits(ELightUnits::Candelas);
		C->SetIntensity(Lamp.Candelas * Strength);
		C->SetLightColor(Lamp.Color);
		C->SetOuterConeAngle(Lamp.Cone);
		C->SetInnerConeAngle(Lamp.Cone * 0.55f);
		C->SetAttenuationRadius(float((Middle - Lamp.From).Size()) + 1000.f);
		C->SetSourceRadius(20.f);
		C->SetSpecularScale(0.7f);
		C->SetVolumetricScatteringIntensity(0.f);   // (the light in the mist is the place's own)
		C->SetCastShadows(true);
		C->SetShadowBias(0.25f);
		C->ContactShadowLength = 0.03f;             // (the soles' own shadow, finer than the map's)
		C->MarkRenderStateDirty();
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
			// (testing: -sdplaceat=X,Y,Z,Yaw: another spot of the same map, the camera so far before it that the place keeps its size)
			FString Text;
			TArray<FString> At;
			if (P.bStory && FParse::Value(FCommandLine::Get(), TEXT("sdplaceat="), Text, false) && Text.ParseIntoArray(At, TEXT(",")) == 4)
			{
				static FSDPlace Other = P;
				Other = P;
				Other.Spot = FVector(FCString::Atod(*At[0]), FCString::Atod(*At[1]), FCString::Atod(*At[2]));
				Other.Facing = FCString::Atod(*At[3]);
				Other.Camera = Other.Spot + FVector(0.0, 0.0, 130.0) - FRotator(0.0, Other.Facing, 0.0).Vector() * 661.0;
				return &Other;
			}
			// (testing: -sdplacespot=X,Y,Z[,Half]: the fighters stand there instead, seen by the place's own camera)
			if (FParse::Value(FCommandLine::Get(), TEXT("sdplacespot="), Text, false) && Text.ParseIntoArray(At, TEXT(",")) >= 3)
			{
				static FSDPlace Moved = P;
				Moved = P;
				Moved.Spot = FVector(FCString::Atod(*At[0]), FCString::Atod(*At[1]), FCString::Atod(*At[2]));
				Moved.HalfWidth = At.Num() > 3 ? FCString::Atod(*At[3]) : P.HalfWidth;
				return &Moved;
			}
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
		if (!P.bStory && P.IsThere())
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
	double Scale = Size > 0.0 ? Size : Along > 1.0 ? Want / Along : 1.0;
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
	// (its lights first, and all there before the map comes: loaded together, whichever was ready first decided whether the map
	// found its baked light, so the gate was dark in one run and bright in the next)
	for (const TCHAR* Each : {Place.Lights, Place.Map})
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
		World->FlushLevelStreaming(EFlushLevelStreamingType::Full);
		Parts.Add(Part);
	}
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
	InOwnLook(Still->Settings, Place.Aperture, Place.Tuning.Fixed);
	TArray<FString> Settings;
	FString(Place.Settings).ParseIntoArray(Settings, TEXT(","));
	for (const FString& Each : Settings)
	{
		FString Name, Value;
		if (Each.Split(TEXT(" "), &Name, &Value))
		{
			HoldSetting(World, *Name, *Value);
		}
	}
	Trim(Place);
	ClearFront(Place);
	LayGround(World, Place);
	HangMoon(World, Place);
	LayMist(World, Place);
	FRotator Sun = Place.Tuning.Sun;
	if (FString Text; FParse::Value(FCommandLine::Get(), TEXT("sdsun="), Text, false))   // (testing: -sdsun=Pitch,Yaw)
	{
		FString Pitch, Yaw;
		Text.Split(TEXT(","), &Pitch, &Yaw);
		Sun = FRotator(FCString::Atof(*Pitch), FCString::Atof(*Yaw), 0.0);
	}
	for (AActor* A : Sun.IsZero() ? TArray<AActor*>() : Actors())
	{
		if (UDirectionalLightComponent* Light = A->FindComponentByClass<UDirectionalLightComponent>())
		{
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetWorldRotation(Where.TransformRotation(Sun.Quaternion()));
		}
		if (USkyLightComponent* Sky = A->FindComponentByClass<USkyLightComponent>())   // (the sky's own light goes with it)
		{
			Sky->SetMobility(EComponentMobility::Movable);
			Sky->SetRealTimeCapture(true);
		}
	}
	ColorSky(Place.Tuning);
	float Even = Place.Tuning.Sky;
	FParse::Value(FCommandLine::Get(), TEXT("sdsky="), Even);   // (testing)
	if (UTextureCube* Grey = Even > 0.f ? LoadObject<UTextureCube>(nullptr, kEvenSky) : nullptr)
	{
		for (AActor* A : Actors())
		{
			TInlineComponentArray<USkyLightComponent*> Skies(A);
			for (USkyLightComponent* Sky : Skies)
			{
				Sky->SetVisibility(false);
			}
		}
		// (one of our own in place of the map's, which may have begun to take its picture of the sky)
		FActorSpawnParameters How;
		How.OverrideLevel = Parts.Num() && Parts.Last().IsValid() ? Parts.Last()->GetLoadedLevel() : nullptr;
		How.bDeferConstruction = true;
		if (ASkyLight* Own = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform::Identity, How))
		{
			USkyLightComponent* Sky = Own->GetLightComponent();
			Sky->SetMobility(EComponentMobility::Movable);
			Sky->SourceType = SLS_SpecifiedCubemap;
			Sky->Cubemap = Grey;
			Sky->Intensity = Even;
			Sky->LightColor = FLinearColor(0.7f, 0.86f, 1.f).ToFColor(true);
			Own->FinishSpawning(FTransform::Identity);
		}
	}
	Tune(World, Place.Tuning);
	if (Place.Tuning.bVirtualShadows)
	{
		HoldSetting(World, TEXT("r.Shadow.Virtual.Enable"), TEXT("1"));
	}
	FTimerHandle Later;
	World->GetTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(World, [World] { TakeSky(World); }), 1.5f, false);
	return true;
}

void FSDPlaceMap::TakeSky(UWorld* World)
{
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetLevel() == World->PersistentLevel)   // (the menus' own place is there from the start)
		{
			continue;
		}
		TInlineComponentArray<USkyLightComponent*> Skies(*It);
		for (USkyLightComponent* Sky : Skies)
		{
			UE_LOG(LogTemp, Log, TEXT("[SD] sky %s: strength %.2f, mobility %d, source %d, of itself %d"), *It->GetName(), Sky->Intensity,
				int32(Sky->Mobility), int32(Sky->SourceType.GetValue()), Sky->IsRealTimeCaptureEnabled());
			if (Sky->IsVisible() && !Sky->IsRealTimeCaptureEnabled())
			{
				Sky->RecaptureSky();
			}
		}
	}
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
		if (Place.Pressed && FString(Place.Pressed).Contains(A->GetName() + TEXT(",")))
		{
			A->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			A->SetActorScale3D(A->GetActorScale3D() * FVector(1.0, 1.0, 0.002));
		}
		if (AStaticMeshActor* Thing = Place.Swapped && A->GetName() == Place.Swapped ? Cast<AStaticMeshActor>(A) : nullptr)
		{
			Thing->SetMobility(EComponentMobility::Movable);
			Thing->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Place.SwappedFor));
			Thing->AddActorWorldOffset(Placed.TransformVector(Place.SwappedBy));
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

void FSDPlaceMap::ClearFront(const FSDPlace& Place) const
{
	if (!Place.bClearFront)
	{
		return;
	}
	constexpr double kBefore = 45.0;                 // cm before the fighters it begins; what comes from further back is the room itself ...
	constexpr double kLeg = 250.0;                   // ... but an arch that comes down beside the camera: its leg stood in the picture
	constexpr double kFloor = 25.0, kTop = 235.0;    // under it is ground, over it nothing is in the way
	const double Half = (Place.HalfWidth > 0.0 ? Place.HalfWidth : 500.0) + 60.0;
	const FBox Room(FVector(-Half, kBefore, kFloor), FVector(Half, Placed.TransformPosition(Place.Camera).Y, kTop));
	TArray<FBox> Gone;
	for (AActor* A : Actors())
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(A);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			const FBox Box = Mesh->Bounds.GetBox();
			const bool bLeg = Box.Max.Y > kLeg && Box.Min.Z < kFloor && Box.GetSize().X < 150.0;   // (not the ground, nor the roof)
			if (Mesh->IsVisible() && !A->IsHidden() && Box.Intersect(Room) && (Box.Min.Y >= kBefore || bLeg))
			{
				UE_LOG(LogTemp, Log, TEXT("[SD] before the camera: %s, taken away"), *A->GetName());
				Mesh->SetVisibility(false);
				Gone.Add(Box.ExpandBy(30.0));
			}
		}
	}
	for (AActor* A : Actors())   // (and a torch's flame with the torch)
	{
		TInlineComponentArray<UFXSystemComponent*> Effects(A);
		for (UFXSystemComponent* Effect : Effects)
		{
			if (Gone.ContainsByPredicate([&](const FBox& Box) { return Box.IsInside(Effect->GetComponentLocation()); }))
			{
				Effect->Deactivate();
				Effect->SetVisibility(false);
			}
		}
	}
}

void FSDPlaceMap::ColorSky(const FSDPlaceTuning& Tuning) const
{
	FLinearColor Sky = Tuning.SkyColor, Sun = Tuning.SunColor;
	float Cover = Tuning.Clouds, Thick = Tuning.CloudsThick;
	if (FString Text; FParse::Value(FCommandLine::Get(), TEXT("sdskycolor="), Text, false))   // (testing: sky r,g,b, sun r,g,b, clouds, thickness)
	{
		TArray<FString> V;
		Text.ParseIntoArray(V, TEXT(","));
		float* Fields[] = {&Sky.R, &Sky.G, &Sky.B, &Sun.R, &Sun.G, &Sun.B, &Cover, &Thick};
		for (int32 i = 0; i < V.Num() && i < UE_ARRAY_COUNT(Fields); ++i)
		{
			*Fields[i] = FCString::Atof(*V[i]);
		}
	}
	if (Sky == FLinearColor::White && Sun == FLinearColor::White && Cover == 0.f && !Tuning.bNoClouds)
	{
		return;
	}
	for (AActor* A : Actors())
	{
		if (USkyAtmosphereComponent* Air = A->FindComponentByClass<USkyAtmosphereComponent>())
		{
			Air->SetSkyLuminanceFactor(Sky);
		}
		if (UDirectionalLightComponent* Light = A->FindComponentByClass<UDirectionalLightComponent>())
		{
			Light->SetLightColor(Sun, true);
		}
		UVolumetricCloudComponent* Cloud = A->FindComponentByClass<UVolumetricCloudComponent>();
		if (Cloud && Tuning.bNoClouds)
		{
			Cloud->SetVisibility(false);
		}
		else if (Cloud && Cloud->GetMaterial() && Cover != 0.f)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Cloud->GetMaterial(), Cloud);
			M->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), Cover);
			if (Thick > 0.f)
			{
				M->SetScalarParameterValue(TEXT("Cloud_GlobalDensity"), Thick);
			}
			Cloud->SetMaterial(M);
		}
	}
}

void FSDPlaceMap::LayMist(UWorld* World, const FSDPlace& Place) const
{
	FSDMist M = Place.Mist;
	if (FString Text; FParse::Value(FCommandLine::Get(), TEXT("sdmist="), Text, false))   // (testing: back,thick,falls,r,g,b)
	{
		TArray<FString> V;
		Text.ParseIntoArray(V, TEXT(","));
		if (V.Num() == 6)
		{
			M = {FCString::Atod(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2]),
				FLinearColor(FCString::Atof(*V[3]), FCString::Atof(*V[4]), FCString::Atof(*V[5]))};
		}
	}
	if (M.Thick <= 0.f)
	{
		return;
	}
	AExponentialHeightFog* Holder = World->SpawnActor<AExponentialHeightFog>();
	Holder->Tags.Add(TEXT("SDPlace"));
	Holder->SetActorLocation(FVector::ZeroVector);
	UExponentialHeightFogComponent* Fog = Holder->GetComponent();
	Fog->SetVolumetricFog(false);
	Fog->SetFogDensity(M.Thick);
	Fog->SetFogHeightFalloff(M.Falls);
	Fog->SetFogInscatteringColor(M.Glow);
	Fog->SetStartDistance(float((Placed.TransformPosition(Place.Camera)).Y + M.Back));   // (from the camera: it begins behind the fighters)
	Fog->SetFogMaxOpacity(0.85f);
}

void FSDPlaceMap::HangMoon(UWorld* World, const FSDPlace& Place) const
{
	FVector4f E = Place.Moon;
	if (FString Text; FParse::Value(FCommandLine::Get(), TEXT("sdmoon="), Text, false))   // (testing: x,y,size,bright)
	{
		TArray<FString> V;
		Text.ParseIntoArray(V, TEXT(","));
		for (int32 i = 0; i < V.Num() && i < 4; ++i)
		{
			E[i] = FCString::Atof(*V[i]);
		}
	}
	UMaterialInterface* Look = E.Z > 0.f ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SD/Materials/M_BloodMoon.M_BloodMoon")) : nullptr;
	UStaticMesh* Sheet = Look ? LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")) : nullptr;
	if (!Sheet)
	{
		return;
	}
	constexpr double kAway = 90000.0;   // cm: behind everything of the place
	constexpr double kDisc = 0.36;      // the disc's share of the sheet (the material's R)
	const double Half = kAway * FMath::Tan(FMath::DegreesToRadians(0.5 * Place.Fov));   // half the picture's width out there
	const FRotator Look0(Place.Pitch, -90.0, 0.0);
	const FRotationMatrix Axes(Look0);
	const FVector At = Placed.TransformPosition(Place.Camera) + Axes.GetUnitAxis(EAxis::X) * kAway
		+ Axes.GetUnitAxis(EAxis::Y) * (2.0 * E.X - 1.0) * Half - Axes.GetUnitAxis(EAxis::Z) * (2.0 * E.Y - 1.0) * Half * 9.0 / 16.0;
	AActor* Holder = World->SpawnActor<AActor>();
	Holder->Tags.Add(TEXT("SDPlace"));
	UStaticMeshComponent* Orb = NewObject<UStaticMeshComponent>(Holder);
	Orb->SetStaticMesh(Sheet);
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Orb->SetCastShadow(false);
	Orb->bAffectDynamicIndirectLighting = false;
	Orb->SetTranslucentSortPriority(-1000);   // (behind every mist and leaf of the place)
	Holder->SetRootComponent(Orb);
	Orb->RegisterComponent();
	// (the engine's plane is 100 cm wide and looks up)
	Orb->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZX(-Axes.GetUnitAxis(EAxis::X), Axes.GetUnitAxis(EAxis::Y)).ToQuat(), At,
		FVector(2.0 * E.Z * Half / kDisc / 100.0)));
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Look, Orb);
	M->SetScalarParameterValue(TEXT("Bright"), E.W * Place.Lamps);
	Orb->SetMaterial(0, M);
}

void FSDPlaceMap::LayGround(UWorld* World, const FSDPlace& Place) const
{
	const FSDLevelGround& G = Place.Ground;
	if (!G.Material)
	{
		return;
	}
	constexpr double kStep = 20.0, kSlope = 150.0, kFall = 45.0;   // cm: between two points, how wide its edge is, how far that goes down
	const double Half = (Place.HalfWidth > 0.0 ? Place.HalfWidth : 500.0) + 130.0;
	const auto High = [&](double X, double Y)
	{
		const double Bend = 10.0 * FMath::Sin(X * 0.021) + 6.0 * FMath::Sin(X * 0.053 + 1.0);   // (its edge is no straight line)
		const double Out = FVector2D(FMath::Max(0.0, FMath::Abs(X) - Half), FMath::Max3(0.0, -G.Back + Bend - Y, Y - G.Front)).Size() / kSlope;
		const double Swell = G.Mound.Z > 0.0 ? G.Mound.Y * FMath::Exp(-FMath::Square((X - G.Mound.X) / G.Mound.Z)) * FMath::SmoothStep(35.0, 230.0, Y) : 0.0;
		return Swell - kFall * FMath::SmoothStep(0.0, 1.0, Out) + 2.5 * FMath::Min(1.0, 5.0 * Out) * FMath::Sin(X * 0.09) * FMath::Sin(Y * 0.07 + 0.5);
	};
	const int32 Across = FMath::CeilToInt32(2.0 * (Half + kSlope) / kStep), Deep = FMath::CeilToInt32((G.Back + G.Front + 2.0 * kSlope) / kStep);
	TArray<FVector> Points, Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
	TArray<FProcMeshTangent> Tangents;
	TArray<FColor> Mixes;
	for (int32 j = 0; j <= Deep; ++j)
	{
		for (int32 i = 0; i <= Across; ++i)
		{
			const double X = -Half - kSlope + i * kStep, Y = -G.Back - kSlope + j * kStep;
			Points.Add(FVector(X, Y, High(X, Y)));
			Normals.Add(FVector(High(X - 5.0, Y) - High(X + 5.0, Y), High(X, Y - 5.0) - High(X, Y + 5.0), 10.0).GetSafeNormal());
			const FVector On = Placed.InverseTransformPosition(FVector(X, Y, 0.0));
			UVs.Add(FVector2D(G.U.X + G.U.Y * On.X + G.U.Z * On.Y, G.V.X + G.V.Y * On.X + G.V.Z * On.Y));
			Tangents.Add(FProcMeshTangent(1.f, 0.f, 0.f));
			const double Rightward = FMath::SmoothStep(-240.0, 20.0, X + 45.0 * FMath::Sin(Y * 0.045) + 25.0 * FMath::Sin(X * 0.071 + Y * 0.02));
			Mixes.Add(FMath::Lerp(G.Left.ReinterpretAsLinear(), G.Right.ReinterpretAsLinear(), float(Rightward)).QuantizeRound());
			if (i < Across && j < Deep)
			{
				const int32 At = j * (Across + 1) + i, Next = At + Across + 1;
				Triangles.Append({At, Next, At + 1, At + 1, Next, Next + 1});
			}
		}
	}
	AActor* Holder = World->SpawnActor<AActor>();
	Holder->Tags.Add(TEXT("SDPlace"));   // (goes dark with the place behind the word EXECUTION: USDFateStage)
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Holder);
	Holder->SetRootComponent(Mesh);
	Mesh->RegisterComponent();
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->CreateMeshSection(0, Points, Triangles, Normals, UVs, Mixes, Tangents, false);
	Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, G.Material));
	Mesh->SetCastShadow(false);
}

void FSDPlaceMap::Tune(UWorld* World, const FSDPlaceTuning& InTuning)
{
	// -sdtune=Exposure,Contrast,Saturation,WhiteTemp,Fog (testing) in place of the place's own
	FSDPlaceTuning T = InTuning;
	FString Test;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdtune="), Test, false))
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
	float FrontFill = Place.FrontFill;
	FParse::Value(FCommandLine::Get(), TEXT("sdfill="), FrontFill);
	if (FrontFill > 0.f)
	{
		UPointLightComponent* C = SpawnPointLight(World, FVector(0.0, 380.0, 230.0), FrontFill * Place.Lamps, FLinearColor(0.88f, 0.94f, 1.f), 1100.f)->PointLightComponent;
		C->SetSourceRadius(80.f);
		C->SetSpecularScale(0.4f);
		Front = C;
	}
	TArray<FSDStageLamp> Ours(Place.StageLamps, FSDPlace::kStageLamps);
	if (FString Test; FParse::Value(FCommandLine::Get(), TEXT("sdlamps="), Test, false))
	{
		Ours.Reset();
		TArray<FString> Each, V;
		Test.ParseIntoArray(Each, TEXT(";"));
		for (const FString& One : Each)
		{
			if (One.ParseIntoArray(V, TEXT(",")) == 8)
			{
				const auto N = [&V](int32 i) { return FCString::Atof(*V[i]); };
				Ours.Add({FVector(N(0), N(1), N(2)), FLinearColor(N(3), N(4), N(5)), N(6), N(7)});
			}
		}
	}
	for (const FSDStageLamp& One : Ours)
	{
		if (One.Candelas > 0.f)
		{
			Over.Add({SpawnStageLamp(World, One, Place.Lamps), One.From});
		}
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
	if (Fighters.Num() < 2 || !Fighters[0] || !Fighters[1])
	{
		return;
	}
	const double X = (Fighters[0]->GetActorLocation().X + Fighters[1]->GetActorLocation().X) / 2.0;
	// (gently: when one of them is suddenly on the other side, the shadows do not jump)
	LampsAt = FMath::FInterpTo(LampsAt, X, Fighters[0]->GetWorld()->GetDeltaSeconds(), 3.0);
	for (const TPair<TWeakObjectPtr<AActor>, FVector>& One : Over)
	{
		if (One.Key.IsValid())
		{
			One.Key->SetActorLocation(One.Value + FVector(LampsAt, 0.0, 0.0));
		}
	}
	if (Front.IsValid())
	{
		Front->SetWorldLocation(FVector(X, 380.0, 230.0));
	}
	if (Fill.IsValid())
	{
		Fill->SetWorldLocation(FVector(X + 60.0, 330.0, 300.0));
		Fill->SetIntensity(Place.LeftFill * FMath::SmoothStep(100.f, 450.f, float(-X)));
	}
}

bool FSDPlaceFightStage::GetShot(FSDStageShot& Out) const
{
	Out.At = Map.ToWorld(Place.Camera);
	Out.Look = Map.ToWorld(FRotator(Place.Pitch, Place.Facing, 0.0));
	Out.Fov = Place.Fov;
	return Map.IsLoaded();
}
