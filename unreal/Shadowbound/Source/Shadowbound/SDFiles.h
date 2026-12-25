#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"

// Where the game's own files are (the repository's data/: the moves, the films, the pictures of the menus). In the
// editor they are read from the repository, so a move can be changed without building anything; a packaged game has
// its own copy beside its program (Shadowbound.Build.cs stages it). Nothing else in the module knows the difference.
class FSDFiles
{
public:
	// a file or a folder of data/: At("ui/pad.png")
	static FString At(const FString& Name);
	// the characters and their moves (kombat.json, kombat_clips.json); throws when they can't be read, as the core does
	static sd::fight::KombatLibrary Library();
	// a file's text, read through Unreal, which finds it whatever letters its folder is written in (throws, too)
	static std::string Text(const FString& Name);

	// ---- what the player has done, in files of the game's own Saved folder ("Story", "Profile")
	// hands Read the text of one, if there is any; one that can't be read (Read throws) is kept beside the new one.
	// Testing: -sdstorysave=name, and these are name_Story.json ...; a filmed run without it saves
	// nothing. The player's own are left alone
	static void Load(const TCHAR* Name, TFunctionRef<void(const std::string&)> Read);
	static void Keep(const TCHAR* Name, const std::string& Text);
	static bool MayKeep();
	// where one is: "Profile" (.json when nothing else is said), "Photo.png"
	static FString Saved(const TCHAR* Name);

private:
	static const FString& Root();
};
