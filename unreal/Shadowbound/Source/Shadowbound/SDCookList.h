#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
// What a packaged game must bring along. Most of it is loaded by name (the moves' clips and the characters are written
// in data/kombat.json), so the packager, which follows the references between assets, would leave it out; and packing
// the whole of Content would take every pack in it. This works out just what the game asks for: the characters that
// can be chosen with every clip they use, and each "/Game/..." written in the module's own source.
class FSDCookList
{
public:
	// asks to be called when a package is made
	static void Register();

	FSDCookList();
	const TSet<FName>& Packages() const { return Wanted; }

private:
	void AddCharacters();
	void AddFromSource();
	// the clips anywhere under a folder: name, package
	static TMap<FString, FString> ClipsIn(FString Folder);
	// "/Game/Pack/Thing" or "/Game/Pack/Thing.Thing", if it is there
	void Add(const FString& Path);

	TSet<FName> Wanted;
};
#endif
