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

private:
	static const FString& Root();
	// read through Unreal, which finds a file whatever letters its folder is written in
	static std::string Text(const FString& Name);
};
