#pragma once

#include "CoreMinimal.h"
#include "SDFightStage.h"
#include "UObject/ObjectPtr.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class ASDFighterActor;
class ULevelStreamingDynamic;
class ULightComponent;
class UWorld;

// One more of something the map already has, where the map stops short of the stage: a copy of its actors whose
// pivots are within Reach of From (a wall, or a lamp with its tubes and its light), put round To as they are
// round From; or (one actor) mirrored, its own Y the other way round. All in the map's own coordinates
struct FSDPartCopy
{
	FVector From;
	FVector To;
	bool bMirrored = false;
	double Reach = 0.5;
};

// A place to fight in, in a pack's map (the ASIAN_Cave pack's, or another's: Map), and the camera the fight is
// filmed through there: one of the cine cameras SD_Stage_N set in the editor, read once into the table in
// SDCaveStage.cpp (all in the map's own coordinates). The fighters stand on the floor along the foot of that
// camera's picture (Spot: the middle of the stage), and the camera films them from where it was set, with its
// own lens.
struct FSDCavePlace
{
	const TCHAR* Id;     // FSDMatchSetup::Stage, -sdstage=
	const TCHAR* Name;   // what the select screen shows
	FVector Spot;
	double Facing;       // the camera's yaw
	FVector Camera;      // where it stands
	double Pitch;        // its pitch
	float Fov;           // its lens: horizontal degrees (on a 16:9 picture)
	const TCHAR* Map = nullptr;   // its map (none: the cave, with its night lights)
	float Aperture = 2.8f;        // its camera's f-number (a cine camera's own, unless set otherwise)
	float CeilingLights = 0.f;    // its rect lights off but those shining down from the ceiling, they on and this many
	                              // times as bright (0: all of them as they are)
	bool bNoMist = false;         // its mist taken away (its height fog, its smoke, its fog sheets)
	const TCHAR* Hidden = nullptr;   // actors not wanted: those of classes with this in their names hidden
	bool bNoNanite = false;          // its meshes drawn the ordinary way, and Nanite off while it is up: a lamp's shadows
	                                 // of them are kept from frame to frame (Nanite's are drawn anew, six ways, for
	                                 // each lamp every frame)
	TArray<FSDPartCopy> Copies;      // parts added, copied from its own
};

// How the cave looks on screen behind the menus: its brightness, its colours, its tone curve, its mist, and
// how strong its fighters' own lights are. Menu(): grim, soft and misty, round one still figure. (The fights
// are in their places' own look: FSDCaveFightStage.)
// The test switches -sdexposure=, -sdgrade=Saturation,Shadows,Greens, -sdfilm=Slope,Toe, -sdfog=Scale,
// -sdlamps=Strength,Haze and -sdkey=Scale change it on the way in (FSDCaveStage::Load, SpawnFighterLights).
struct FSDCaveLook
{
	// the exposure, fixed (stops; its cine cameras' own +7.3 included): darker than the pack, a night cave
	float Exposure = -1.6f;
	// on top of the cave's own colours: the colour mostly drained (the leaves' green most of all), the dark
	// parts darker (Shadows: their gain) and blue-grey; the colour left is in the fighters' lights
	float Saturation = 0.6f;
	float Shadows = 0.6f;
	float Greens = 0.6f;
	// the tone curve (the engine's slope 0.88, toe 0.55): a steeper slope, harder; a bigger toe, darker darks.
	// (The hard light and dark come from here, NOT from the grade's contrast: that raises colours to a power,
	// and the few slightly negative pixels of a lit fighter's shiny leather turn into white / black blotches)
	float FilmSlope = 0.95f;
	float FilmToe = 0.58f;
	float Vignette = 0.9f;
	float Fog = 1.f;         // the cave's mist (its height fog), times this
	float Lamps = 1.f;       // the fighters' lights, times this
	float Key = 1.f;         // the front one (the strongest on the fighters) times this as well
	bool bTopLight = true;   // the shaft from high above (none: in the fight's places a roof or the trees shade it)
	float LampHaze = 1.f;    // their glow in the mist, times this

	static FSDCaveLook Menu() { return FSDCaveLook(); }
	// the test switches, over this
	FSDCaveLook WithTestSwitches() const;
};

// The ASIAN_Cave pack (Fab; not in git) as a backdrop: its cave and its night lights, loaded turned and moved
// so a spot on its floor is the world's origin and a direction in it is the way our cameras look (-Y). Behind
// the menus it keeps its own colours and bloom; only the exposure is fixed, with a grim, cold grade on top
// (FSDCaveLook). The fights' places (in it, or in other packs' maps) are in their own look, untouched.
// The menus stand on one spot of it (ASDMenuGameMode), the fights on the places below (ASDFightGameMode).
class FSDCaveStage
{
public:
	// the fight's places whose maps are in the project, in the order the select screen offers them
	static const TArray<FSDCavePlace>& FightPlaces();
	static const FSDCavePlace* FindPlace(const FString& Id);
	// the pack is in the project (and not turned off with -sdnocave)
	static bool IsThere();

	// loads it (or Map, another pack's map), Spot at the origin and Facing looking -Y, Scale of its own size
	// (shrunk or grown round the origin: its lamps and its mist made to look as they did); Centre: the floor
	// there. In Look, or (bOwnLook) in its own look as the editor shows it through a camera of that f-number
	// (Fstop; 0: the engine's). False if it is not there
	bool Load(UWorld* World, const FVector& Spot, double Facing, FVector& Centre, const FSDCaveLook& Look = FSDCaveLook::Menu(),
		double Scale = 1.0, const TCHAR* Map = nullptr, bool bOwnLook = false, float Fstop = 0.f);
	bool IsLoaded() const { return bLoaded; }
	// (a fight's place, once loaded) what it is to have otherwise than its map has it: FSDCavePlace::CeilingLights
	// (-sdceiling= for testing), bNoMist, Hidden, bNoNanite
	void Trim(UWorld* World, const FSDCavePlace& Place);
	// (once loaded) parts of it copied to where it has none: FSDCavePlace::Copies
	void CopyParts(UWorld* World, const TArray<FSDPartCopy>& Copies);
	// a point / a rotation in the pack's own coordinates, where it is now
	FVector ToWorld(const FVector& PackPoint) const;
	FRotator ToWorld(const FRotator& PackRotation) const;

	// a fighter's own lights in the dark cave: a cold key from the front, a red rim from behind, a cold shaft
	// from high above (a pale pool on the ground, its shadow at its feet; FSDCaveLook::bTopLight). Feet: where it stands.
	// -sdlights=Key,Rim,Top (testing): other strengths, in candelas
	static TArray<ULightComponent*> SpawnFighterLights(UWorld* World, const FVector& Feet, const FSDCaveLook& Look = FSDCaveLook::Menu());

private:
	FTransform Placed;   // the pack -> the world
	bool bLoaded = false;
	TArray<TWeakObjectPtr<ULevelStreamingDynamic>> Parts;   // its maps, loaded
};

// A fight on one of the places (FSDCaveStage::FightPlaces): its map round the stage, in its own look (its own
// light, colours and exposure, as the editor shows it): nothing of ours on it
class FSDCaveFightStage : public FSDFightStage
{
public:
	explicit FSDCaveFightStage(const FSDCavePlace& InPlace) : Place(InPlace) {}
	virtual FString Describe() const override { return FString::Printf(TEXT("cave: %s"), Place.Id); }
	// filmed through the place's own camera (FSDCavePlace)
	virtual bool GetShot(FSDStageShot& Out) const override;

protected:
	virtual bool Build(UWorld* World, double HalfWidth) override;

private:
	// how much smaller (or bigger, up to twice) the place is made (-sdcavescale= for testing; 1: as it is, the
	// fighters as big as they would stand that far from the camera): enough that through the place's camera,
	// which sees the place just as it was set, a fighter on the stage stands kFighterShare of the picture's
	// height (MK1's 55-60%)
	static double ScaleFor(const FSDCavePlace& P);
	static constexpr double kFighterHeight = 157.0;   // Murdock, standing in his guard (cm)
	static constexpr double kFighterShare = 0.57;


	FSDCavePlace Place;
	FSDCaveStage Cave;
};
