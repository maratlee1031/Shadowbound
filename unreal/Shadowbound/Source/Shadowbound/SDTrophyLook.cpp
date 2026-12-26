#include "SDTrophyLook.h"

using sd::story::TrophyRank;

FLinearColor SDTrophyLook::Metal(TrophyRank Rank)
{
	switch (Rank)
	{
	case TrophyRank::Bronze: return FLinearColor(0.36f, 0.15f, 0.07f);
	case TrophyRank::Silver: return FLinearColor(0.5f, 0.52f, 0.56f);
	case TrophyRank::Gold: return FLinearColor(0.6f, 0.4f, 0.12f);
	default: return FLinearColor(0.9f, 0.1f, 0.08f);
	}
}

const TCHAR* SDTrophyLook::RankName(TrophyRank Rank)
{
	return Rank == TrophyRank::Bronze ? TEXT("BRONZE") : Rank == TrophyRank::Silver ? TEXT("SILVER") : Rank == TrophyRank::Gold ? TEXT("GOLD") : TEXT("THE LAST ONE");
}

void SDTrophyLook::Cup(const FSDHudCanvas& C, const FVector2D& Centre, double Size, TrophyRank Rank, float Done)
{
	const bool bWon = Done >= 1.f;
	const FLinearColor Of = Metal(Rank), Ink = bWon ? Of : FLinearColor(0.16f, 0.16f, 0.17f);
	const float Thick = float(Size * 0.055);
	C.Circle(Centre, float(Size), FLinearColor(0.f, 0.f, 0.f, 0.55f), 1);
	C.Ring(Centre, float(Size * 0.5), 0.f, 1.f, Thick, FLinearColor(1.f, 1.f, 1.f, 0.1f), 2);
	if (Done > 0.f) C.Ring(Centre, float(Size * 0.5), 0.f, Done, Thick, Of, 3);
	// the cup: its handles behind, a bowl round at the bottom, the stem and the foot
	const double U = Size / 100.0;
	const auto Block = [&](double X, double Y, double W, double H) { C.Box(Centre + FVector2D(X - W / 2, Y) * U, FVector2D(W, H) * U, Ink, 4); };
	for (const double Side : {-1.0, 1.0}) C.Ring(Centre + FVector2D(Side * 17.0, -11.0) * U, float(8.5 * U), 0.f, 1.f, float(3.4 * U), Ink, 4);
	Block(0.0, -25.0, 38.0, 4.0);
	Block(0.0, -22.0, 32.0, 14.0);
	C.Circle(Centre + FVector2D(0.0, -8.0) * U, float(32.0 * U), Ink, 4);
	Block(0.0, 6.0, 6.0, 11.0);
	Block(0.0, 16.0, 18.0, 4.0);
	Block(0.0, 20.0, 28.0, 5.0);
}

const sd::story::Trophy* SDTrophyLook::Next(const sd::story::PlayerRecord& Record)
{
	const sd::story::Trophy* Best = nullptr;
	double Nearest = -1.0;
	for (const sd::story::Trophy& T : sd::story::trophies())
	{
		const double Done = double(T.progress(Record)) / T.goal;
		if (Done < 1.0 && Done > Nearest && T.rank != TrophyRank::Crown)
		{
			Best = &T;
			Nearest = Done;
		}
	}
	return Best;
}
