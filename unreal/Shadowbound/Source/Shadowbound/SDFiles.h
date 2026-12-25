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

private:
	static const FString& Root();
};
