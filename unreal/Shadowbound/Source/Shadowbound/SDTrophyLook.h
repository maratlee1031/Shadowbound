#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "SDHudPart.h"

// How a trophy is drawn wherever one is: a cup in the metal of its rank, in a ring that fills as it is come nearer to
namespace SDTrophyLook
{
	FLinearColor Metal(sd::story::TrophyRank Rank);
	const TCHAR* RankName(sd::story::TrophyRank Rank);
	// Size: the ring's width; Done: 0 .. 1
	void Cup(const FSDHudCanvas& C, const FVector2D& Centre, double Size, sd::story::TrophyRank Rank, float Done);
	// the one not won yet that is nearest (nullptr: all are won)
	const sd::story::Trophy* Next(const sd::story::PlayerRecord& Record);
}
