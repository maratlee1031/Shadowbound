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
	float Fixed = 0.f;                // its exposure set by hand, this many stops over what our lens lets in (0: as the
									  // map has it): the films count on one that does not change by itself
	FRotator Sun = FRotator::ZeroRotator;   // which way its sun shines, in the map (zero: as it has it)
	float Sky = 0.f;               // an even, cool light from its sky, this strong (0: the map's own, which is caught anew
								   // each time and is not always as bright)

	// a sky of another colour (white: as it is): the sky itself and the mist it lights, the sun and the clouds it falls on,
	// and how much of it the clouds cover (the cloud material's own number, -1 to 1; 0: as it is)
	FLinearColor SkyColor = FLinearColor::White;
	FLinearColor SunColor = FLinearColor::White;
	bool bNoClouds = false;        // (none at all)
	float Clouds = 0.f;
	float CloudsThick = 0.f;       // (its density)

	bool IsUntouched() const
	{
		return Exposure == 0.f && Contrast == 1.f && Saturation == 1.f && WhiteTemp <= 0.f && Fog == 1.f && LampShadowsWithin <= 0.0 && ShadowLamps <= 0;
	}
};

// A lamp of ours over a place's stage, from where the place's own light comes: it falls on the fighters and on the
// ground alike, and their shadows with it. (The places' own light is mostly baked, or stops short of the stage: it lit
// the fighters evenly from everywhere and they threw no shadow, as if pasted over the picture.)
struct FSDStageLamp
{
	FVector From = FVector::ZeroVector;    // from the middle of the stage (cm; +Y: towards the camera); it shines on the middle, and goes along with the fight
	FLinearColor Color = FLinearColor::White;
	float Candelas = 0.f;                  // times Lamps
	float Cone = 40.f;                     // half its width (degrees)
};

// Mist lying on the ground of a place that has none, from a little behind the fighters on
struct FSDMist
{
	double Back = 0.0;                     // cm it begins behind them
	float Thick = 0.f;                     // (0: none)
	float Falls = 0.f;                     // how fast it thins out upwards
	FLinearColor Glow = FLinearColor::Black;   // its own light
};

// Level ground laid where the fighters stand, for a place whose own is uneven: their feet are always at one height, and
// hung in the air or sank in. It falls away into the place's ground all round, in the same material.
struct FSDLevelGround
{
	const TCHAR* Material = nullptr;       // (none: the place's own ground is level)
	double Back = 0.0, Front = 0.0;        // it is level so far (cm) behind the fighters, and before them
	FVector U = FVector::ZeroVector;       // where on the material a point of the map is: X + Y * its x + Z * its y
	FVector V = FVector::ZeroVector;
	FVector Mound = FVector::ZeroVector;   // the place's own ground swells up towards the camera there, and this with it: along the stage, how high, how wide (cm)
	FColor Left = FColor::White;           // what the material mixes there (its vertex colours), at the left end and at the right
	FColor Right = FColor::White;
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

	float Lamps = 1.f;               // how much stronger our own lamps must be here to look as bright (its exposure)
	bool bStory = false;             // not among the places to choose from: the story's only, or put away (the temple)
	float FrontFill = 0.f;           // a soft light on the fighters from before them wherever they go, so that they stand out in
									 // a dark place or against the sky (cd, times Lamps; 0: none; -sdfill= for testing)
	const TCHAR* Settings = nullptr;   // the engine's drawing settings for as long as the place is there: "name value,name value"

	double Size = 0.0;               // how much bigger the place is made (0: as FightScale works it out). Seen through its
									 // camera it looks the same whatever its size, but the bigger, the further what is behind the fighters stands off them
	// one thing of its made another and moved (in the map's own cm)
	const TCHAR* Swapped = nullptr;  // (the actor)
	const TCHAR* SwappedFor = nullptr;   // (the mesh it gets)
	FVector SwappedBy = FVector::ZeroVector;

	const TCHAR* Pressed = nullptr;  // floors of its pressed level (actors, "one,another"): they dip under the fighters
	FSDLevelGround Ground;

	// a blood moon in its sky: where in its camera's picture (shares of its width and height, from
	// the top left), how big (its disc, share of the width; 0: none), how bright (times Lamps). -sdmoon= for testing
	FVector4f Moon = FVector4f(0.f, 0.f, 0.f, 0.f);

	FSDMist Mist;

	static constexpr int32 kStageLamps = 3;
	FSDStageLamp StageLamps[kStageLamps];   // -sdlamps="x,y,z,r,g,b,candelas,cone;..." for testing

	bool bClearFront = false;        // what stands between its camera and the fighters is taken away, all along the stage: the
									 // camera goes in on a throw, and was in a cage or behind a pillar there
	float FilmLift = 1.f;            // how much brighter the whole picture is made while an execution runs (-sdlift= for testing)

	// the place behind the menus, and the first one to choose from
	static const TCHAR* const Main;
	// the place of this id (nullptr: there is none)
	static const FSDPlace* Find(const FString& Id);
	// its pack is in the project (they are not in git: not everyone has them), and -sdnoplace is not given
	bool IsThere() const;
	// the places there are to choose from, in order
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
	// the light of the places' skies, taken again: taken while a map is still coming in, it is black one time and right another
	static void TakeSky(UWorld* World);
	static TArray<ULightComponent*> SpawnFighterLights(UWorld* World, const FVector& Feet);

private:
	// its look made right for a fight (a volume of our own over the map's; its mist and lamps changed in place)
	void Tune(UWorld* World, const FSDPlaceTuning& Tuning);
	// its mist (Place.bNoMist), its flames (Place.bNoFlames) and what stands in the way (Place.Hidden) taken out
	void Trim(const FSDPlace& Place);
	void ClearFront(const FSDPlace& Place) const;
	void ColorSky(const FSDPlaceTuning& Tuning) const;
	void HangMoon(UWorld* World, const FSDPlace& Place) const;
	void LayMist(UWorld* World, const FSDPlace& Place) const;
	void LayGround(UWorld* World, const FSDPlace& Place) const;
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
	virtual float Lamps() const override { return Place.Lamps; }
	virtual float FilmLift() const override { return Place.FilmLift; }
	virtual double HalfWidth(double Usual) const override { return Place.HalfWidth > 0.0 ? Place.HalfWidth : Usual; }

protected:
	virtual bool Build(UWorld* World, double HalfWidth) override;

private:
	FSDPlace Place;
	FSDPlaceMap Map;
	TWeakObjectPtr<ULightComponent> Fill;   // (Place.LeftFill)
	TWeakObjectPtr<ULightComponent> Front;  // (Place.FrontFill)
	TArray<TPair<TWeakObjectPtr<AActor>, FVector>> Over;   // (Place.StageLamps, and where each belongs)
	double LampsAt = 0.0;                   // where along the stage they are now: they go with the fight
};
