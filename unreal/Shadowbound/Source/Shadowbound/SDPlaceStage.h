#pragma once

#include "CoreMinimal.h"
#include "SDFightStage.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

class ULevel;
class ULevelStreamingDynamic;
class ULightComponent;
class AActor;
class UWorld;

// A place's look made right for a fight, on top of its map's own (FSDPlaceMap::Tune): its exposure as a step from
// the map's, its contrast, colour and white balance, its mist, and how many of its lamps cast shadows. All as the
// map has them by default
struct FSDPlaceTuning
{
	float Exposure = 0.f;          // stops brighter (or darker) than the map's own exposure
	float Contrast = 1.f;
	float Saturation = 1.f;
	float WhiteTemp = 0.f;         // its white balance (K; 0: the map's)
	float Fog = 1.f;               // its height fog this many times as thick
	double LampShadowsWithin = 0.0;   // cm from the middle of the stage: point lights further away cast no shadows
									  // (0: all of them as they are)
	int32 ShadowLamps = 0;            // no more of its lamps than this cast shadows: the ones nearest the middle of the
									  // stage, the little ones inside a lantern left out (0: any number)
	bool bVirtualShadows = false;     // its shadows as virtual shadow maps: only what moves is drawn again each frame.
									  // For a place of many lamps (DOJO: 25 -> 51 frames a second on the RTX 3060);
									  // one with few is faster without

	bool IsUntouched() const
	{
		return Exposure == 0.f && Contrast == 1.f && Saturation == 1.f && WhiteTemp <= 0.f && Fog == 1.f && LampShadowsWithin <= 0.0 && ShadowLamps <= 0;
	}
};

// A place to fight in, in a Fab pack's map, and the camera the fight is filmed through there: a cine camera set in
// the editor, read once into the table in SDPlaceStage.cpp (all in the map's own coordinates). The fighters stand on
// the floor along the foot of that camera's picture (Spot: the middle of the stage), and the camera films them from
// where it was set, with its own lens.
struct FSDPlace
{
	const TCHAR* Id;     // FSDMatchSetup::Stage, -sdstage=
	const TCHAR* Name;   // what the select screen shows
	const TCHAR* Map;
	FVector Spot;
	double Facing;       // the camera's yaw
	FVector Camera;      // where it stands
	double Pitch;        // its pitch
	float Fov;           // its lens: horizontal degrees (on a 16:9 picture)
	float Aperture = 2.8f;        // its camera's f-number (a cine camera's own, unless set otherwise)
	FSDPlaceTuning Tuning;           // its look made right for a fight
	double HalfWidth = 0.0;          // the stage ends this far from its middle (cm; 0: as far as the fight core's)
	const TCHAR* Lights = nullptr;   // its lights, when they are in a map of their own on top of it
	bool bNoMist = false;            // its mist taken away: its height fog, its smoke, its fog sheets
	const TCHAR* Hidden = nullptr;   // an actor of its that stands in the way
	bool bNoFlames = false;          // its candles' and braziers' flames left out: they do not shrink with the place (FightScale),
									 // and one before the camera hides the fight
	float LeftFill = 0.f;            // its left end lies in the dark: a soft light comes up over the fighters as they go
									 // there, this bright (cd; 0: none)

	// the place behind the menus, and the first one to choose from
	static const TCHAR* const Main;
	// the place of this id (nullptr: there is none)
	static const FSDPlace* Find(const FString& Id);
	// its pack is in the project (they are not in git: not everyone has them), and -sdnoplace is not given
	bool IsThere() const;
	// the places there are to fight in, in order
	static TArray<const FSDPlace*> All();
	// how much smaller (or bigger, up to twice) the place is made (-sdplacescale= for testing; 1: as it is, the
	// fighters as big as they would stand that far from the camera): enough that through the place's camera,
	// which sees the place just as it was set, a fighter on the stage stands kFighterShare of the picture's
	// height (MK1's 55-60%)
	double FightScale() const;

private:
	static constexpr double kFighterHeight = 157.0;   // Gauntlet, standing in his guard (cm)
	static constexpr double kFighterShare = 0.57;
};

// A place's map, loaded round our stage: turned and moved so its Spot is the world's origin and the way its camera
// looks is the way ours look (-Y), shrunk round that camera (FSDPlace::FightScale), in its own light and colours with
// its tuning on top. The fights stand in it (FSDPlaceFightStage) and so do the title and the result screen.
class FSDPlaceMap
{
public:
	// Centre: the middle of the stage, on its floor. False when the pack is not in the project (or -sdnoplace)
	bool Load(UWorld* World, const FSDPlace& Place, FVector& Centre);
	bool IsLoaded() const { return bLoaded; }
	// a point / a rotation in the map's own coordinates, where it is now
	FVector ToWorld(const FVector& MapPoint) const;
	FRotator ToWorld(const FRotator& MapRotation) const;

	// a menu fighter's own lights: a cold key from the front, a red rim from behind, a cold shaft from high above
	// (its shadow at its feet). Feet: where it stands. -sdlights=Key,Rim,Top (testing): other strengths, in candelas
	static TArray<ULightComponent*> SpawnFighterLights(UWorld* World, const FVector& Feet);

private:
	// its look made right for a fight (a volume of our own over the map's; its mist and lamps changed in place)
	void Tune(UWorld* World, const FSDPlaceTuning& Tuning);
	// its mist (Place.bNoMist), its flames (Place.bNoFlames) and what stands in the way (Place.Hidden) taken out
	void Trim(const FSDPlace& Place);
	// everything in its maps
	TArray<AActor*> Actors() const;

	FTransform Placed;   // the map -> the world
	bool bLoaded = false;
	TArray<TWeakObjectPtr<ULevelStreamingDynamic>> Parts;   // its maps, loaded (its own, its lights')
};

// A fight in a place, filmed through the place's own camera
class FSDPlaceFightStage : public FSDFightStage
{
public:
	explicit FSDPlaceFightStage(const FSDPlace& InPlace) : Place(InPlace) {}
	virtual FString Describe() const override { return Place.Id; }
	virtual bool GetShot(FSDStageShot& Out) const override;
	virtual void Follow(const TArray<TObjectPtr<ASDFighterActor>>& Fighters) override;
	virtual double HalfWidth(double Usual) const override { return Place.HalfWidth > 0.0 ? Place.HalfWidth : Usual; }

protected:
	virtual bool Build(UWorld* World, double HalfWidth) override;

private:
	FSDPlace Place;
	FSDPlaceMap Map;
	TWeakObjectPtr<ULightComponent> Fill;   // (Place.LeftFill)
};
