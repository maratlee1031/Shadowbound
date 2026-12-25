#include "SDStoryPage.h"

#include <algorithm>

#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "SDFiles.h"
#include "SDGameInstance.h"
#include "SDStoryMode.h"
#include "SDTitleGameMode.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;
using sd::story::StoryProgress;

namespace
{
	const FLinearColor kLocked(0.22f, 0.22f, 0.235f);
	// the Endless page's list
	constexpr double kTop = 230.0;
	constexpr double kLeftX = kMargin + kIndent;
	constexpr double kHeroStep = 190.0;

	// the still behind the Story page, and how it comes in and slowly draws near
	const FVector2D kStill(1920.0, 785.0);
	constexpr float kStillIn = 0.7f;        // seconds
	constexpr float kStillNear = 0.045f;    // this much larger in the end ...
	constexpr float kStillTime = 16.f;      // ... after so many seconds
	// the words over it
	constexpr double kWordsX = 130.0;
	constexpr double kNumberY = 296.0;
	constexpr double kTitleY = 362.0;
	constexpr double kAboutY = 430.0;
	constexpr double kActionY = 580.0;
	constexpr double kActionStep = 48.0;
	constexpr double kFightTop = 446.0;
	constexpr double kFightStep = 42.0;
	constexpr double kStarsX = 470.0;       // from the words' left
	// the row of chapters
	constexpr double kCardsY = 826.0;
	constexpr double kCardsWide = 1660.0;
	constexpr double kCardGap = 20.0;
	constexpr double kCardMost = 316.0;     // a card is no wider
	constexpr double kCardShape = 0.41;     // its height of its width
	constexpr float kCardDim = 0.3f;        // how lit one is that is not chosen

	FString StarsOf(uint32 Stars, int32 Of)
	{
		FString Row;
		for (int32 i = 0; i < Of; ++i)
		{
			Row += (Stars >> i & 1) ? TEXT("\xE735") : TEXT("\xE734");
		}
		return Row;
	}

	FString NumberOf(int32 Index)
	{
		static const TCHAR* const Words[] = {TEXT("ONE"), TEXT("TWO"), TEXT("THREE"), TEXT("FOUR"), TEXT("FIVE"), TEXT("SIX"),
			TEXT("SEVEN"), TEXT("EIGHT"), TEXT("NINE"), TEXT("TEN")};
		return Index < UE_ARRAY_COUNT(Words) ? FString(Words[Index]) : FString::FromInt(Index + 1);
	}

	UTexture2D* LoadStill(const FString& Name)
	{
		const FString File = FSDFiles::At(TEXT("ui/story") / (Name + TEXT(".jpg")));
		return FPaths::FileExists(File) ? FImageUtils::ImportFileAsTexture2D(File) : nullptr;
	}

	// a picture in an image, or plain black
	void Show(UImage* In, UTexture2D* Picture)
	{
		if (Picture)
		{
			In->SetBrush(FSlateBrush());   // (the black one's colour would stay and darken the picture)
			In->SetBrushFromTexture(Picture);
		}
		else
		{
			In->SetBrush(FSlateColorBrush(FLinearColor::Black));
		}
	}

	FString Upper(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str())).ToUpper();
	}
}

// ---- the story ----

void USDStoryPage::BuildLayout(UCanvasPanel* Root)
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	const int32 Count = Solo ? int32(Solo->Book().chapters().size()) : 0;
	AddBox(Root, FLinearColor::Black, FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));
	const FVector2D Top(0.5, 0.0);
	StillBefore = AddImage(Root, nullptr, Top, FVector2D::ZeroVector, kStill, Top);
	StillNow = AddImage(Root, nullptr, Top, FVector2D::ZeroVector, kStill, Top);
	Show(StillBefore, nullptr);
	Show(StillNow, nullptr);

	Number = AddText(Root, TEXT(""), MenuFont(19, false, 340), kGrey, kTopLeft, FVector2D(kWordsX, kNumberY), kLeft);
	Title = AddText(Root, TEXT(""), MenuFont(66, false, 60), kWhite, kTopLeft, FVector2D(kWordsX - 4.0, kTitleY), kLeft);
	About = AddText(Root, TEXT(""), MenuFont(23, false, 20), FLinearColor(0.72f, 0.72f, 0.74f), kTopLeft, FVector2D(kWordsX, kAboutY), kTopLeft);
	About->SetWrapTextAt(620.f);
	About->SetLineHeightPercentage(1.25f);
	for (int32 i = 0; i < kActions; ++i)
	{
		const double Y = kActionY + i * kActionStep;
		ActionBars.Add(AddBox(Root, kRed, kTopLeft, FVector2D(kWordsX, Y), FVector2D(4.0, 28.0), kLeft));
		ActionNames.Add(AddText(Root, TEXT(""), MenuFont(23, true, 140), kWhite, kTopLeft, FVector2D(kWordsX + 22.0, Y), kLeft));
	}
	for (int32 i = 0; i < kFights; ++i)
	{
		const double Y = kFightTop + i * kFightStep;
		FightBars.Add(AddBox(Root, kRed, kTopLeft, FVector2D(kWordsX, Y), FVector2D(4.0, 26.0), kLeft));
		FightNames.Add(AddText(Root, TEXT(""), MenuFont(23, true, 20), kWhite, kTopLeft, FVector2D(kWordsX + 22.0, Y), kLeft));
		FightStars.Add(AddText(Root, TEXT(""), IconFont(16), kGrey, kTopLeft, FVector2D(kWordsX + kStarsX, Y), kLeft));
	}
	Rule = AddText(Root, TEXT(""), MenuFont(19, false, 20), kGrey, kTopLeft, FVector2D(kWordsX + kStarsX + 130.0, kFightTop), kLeft);

	const double Wide = Count > 0 ? FMath::Min(kCardMost, (kCardsWide - (Count - 1) * kCardGap) / Count) : 0.0;
	const FVector2D Size(Wide, FMath::RoundToDouble(Wide * kCardShape));
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector2D At(kWordsX + i * (Wide + kCardGap), kCardsY);
		FSDChapterCard& Card = Cards.AddDefaulted_GetRef();
		AddBox(Root, FLinearColor(0.0035f, 0.0035f, 0.004f), kTopLeft, At, Size, kTopLeft);
		Card.Still = AddImage(Root, nullptr, kTopLeft, At, Size, kTopLeft);
		Card.Line = AddBox(Root, kWhite, kTopLeft, At + FVector2D(0.0, Size.Y + 8.0), FVector2D(Wide, 2.0), kTopLeft);
		Card.Name = AddText(Root, TEXT(""), MenuFont(15, false, 160), kGrey, kTopLeft, At + FVector2D(0.0, Size.Y + 30.0), kLeft);
	}
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		for (const FSDCharacterInfo& Who : GI->GetRoster())
		{
			if (Who.IsPlayable())
			{
				const double X = kWordsX + 22.0 + Heroes.Ids.Num() * 160.0;
				Heroes.Names.Add(AddText(Root, Who.DisplayName(), MenuFont(21, true, 40), kWhite, kTopLeft, FVector2D(X, kFightTop + kFights * kFightStep), kLeft));
				Heroes.Ids.Add(Who.Id);
			}
		}
	}
}

void USDStoryPage::LoadStills()
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	if (!Solo || !Cards.Num() || Cards[0].Large)
	{
		return;
	}
	for (int32 i = 0; i < Cards.Num(); ++i)
	{
		const FString Id = UTF8_TO_TCHAR(Solo->Book().chapters()[i].id.c_str());
		Cards[i].Large = LoadStill(Id);
		Show(Cards[i].Still, LoadStill(Id + TEXT("_small")));
	}
}

void USDStoryPage::OnOpened()
{
	LoadStills();
	Part = EPart::Chapters;
	int32 To = ChapterAt;
	if (const USDStoryMode* Solo = USDStoryMode::Get(this))
	{
		const std::vector<sd::story::Chapter>& All = Solo->Book().chapters();
		// back from a fight: on the chapter it was in, or on the one it has opened. Else on the one the player is in
		const sd::story::StoryFight* Last = Solo->Fight();
		if (const sd::story::Chapter* Was = Last ? Solo->Book().chapterOf(Last->id) : nullptr)
		{
			To = int32(Was - All.data());
		}
		while (To + 1 < int32(All.size()) && NextFight(All[To]) < 0 && Solo->Progress().isOpen(Solo->Book(), All[To + 1]))
		{
			++To;
		}
	}
	GoToChapter(To);
	Refresh();
}

void USDStoryPage::GoToChapter(int32 To)
{
	To = FMath::Clamp(To, 0, FMath::Max(0, Cards.Num() - 1));
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	if (!Solo || !Cards.IsValidIndex(To))
	{
		return;
	}
	ChapterAt = To;
	ActionAt = 0;
	StillBefore->SetBrush(StillNow->GetBrush());
	StillBefore->SetRenderTransform(StillNow->GetRenderTransform());
	Show(StillNow, Solo->Progress().isOpen(Solo->Book(), *Chapter()) ? Cards[To].Large.Get() : nullptr);
	Shown = 0.f;
}

void USDStoryPage::Update(float DeltaTime, bool bOpen)
{
	if (!bOpen || !StillNow)
	{
		return;
	}
	Shown += DeltaTime;
	StillNow->SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, Shown / kStillIn));
	const float Near = 1.f + kStillNear * FMath::InterpEaseOut(0.f, 1.f, FMath::Min(1.f, Shown / kStillTime), 1.6f);
	StillNow->SetRenderScale(FVector2D(Near, Near));
	if (Refused > 0.f)
	{
		Refused = FMath::Max(0.f, Refused - DeltaTime * 1.5f);
		Refresh();
	}
}

const sd::story::Chapter* USDStoryPage::Chapter() const
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	return Solo && ChapterAt < int32(Solo->Book().chapters().size()) ? &Solo->Book().chapters()[ChapterAt] : nullptr;
}

int32 USDStoryPage::NextFight(const sd::story::Chapter& C) const
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	for (int32 i = 0; Solo && i < int32(C.fights.size()); ++i)
	{
		if (!Solo->Progress().won(C.fights[i].id) && Solo->Progress().isPlayable(Solo->Book(), C.fights[i].id))
		{
			return i;
		}
	}
	return -1;
}

int32 USDStoryPage::FirstFight(const sd::story::Chapter& C) const
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	for (int32 i = 0; Solo && i < int32(C.fights.size()); ++i)
	{
		if (Solo->Progress().isPlayable(Solo->Book(), C.fights[i].id))
		{
			return i;
		}
	}
	return 0;
}

bool USDStoryPage::HasWonAny(const sd::story::Chapter& C) const
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	return Solo && std::any_of(C.fights.begin(), C.fights.end(), [Solo](const sd::story::StoryFight& F) { return Solo->Progress().won(F.id); });
}

void USDStoryPage::Refresh()
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	const sd::story::Chapter* C = Chapter();
	if (!Solo || !C)
	{
		return;
	}
	const bool bOpen = Solo->Progress().isOpen(Solo->Book(), *C), bList = Part != EPart::Chapters;
	SetText(Number, TEXT("CHAPTER ") + NumberOf(ChapterAt));
	SetText(Title, bOpen ? Upper(C->title) : FString(TEXT("LOCKED")));
	SetTextColor(Title, bOpen ? kWhite : kGrey);
	FString Words = UTF8_TO_TCHAR(C->about.c_str());
	if (!bOpen)
	{
		Words = C->chapters > 0 ? FString(TEXT("Finish the chapter before this one first.")) : FString::Printf(TEXT("Opens at %d stars."), C->stars);
	}
	SetText(About, bList ? FString() : Words);
	SetTextColor(About, FMath::Lerp(FLinearColor(0.72f, 0.72f, 0.74f), kRed, Refused));

	const bool bWon = HasWonAny(*C);
	const FString Actions[kActions] = {NextFight(*C) < 0 ? TEXT("PLAY AGAIN") : bWon ? TEXT("CONTINUE") : TEXT("BEGIN"), TEXT("FIGHTS")};
	for (int32 i = 0; i < kActions; ++i)
	{
		const bool bThere = bOpen && !bList && (i == 0 || bWon);
		SetText(ActionNames[i], bThere ? Actions[i] : FString());
		SetTextColor(ActionNames[i], i == ActionAt ? kWhite : kGrey);
		ActionBars[i]->SetBrushColor(bThere && i == ActionAt ? kRed : FLinearColor::Transparent);
	}
	RefreshFights();
	RefreshCards();
}

void USDStoryPage::RefreshFights()
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	const sd::story::Chapter& C = *Chapter();
	const StoryProgress& Done = Solo->Progress();
	const bool bList = Part != EPart::Chapters;
	for (int32 i = 0; i < kFights; ++i)
	{
		const bool bThere = bList && i < int32(C.fights.size());
		const bool bHere = bThere && i == FightAt;
		const bool bCan = bThere && Done.isPlayable(Solo->Book(), C.fights[i].id), bKnown = bCan || (bThere && Done.won(C.fights[i].id));
		SetText(FightNames[i], !bThere ? FString() : bKnown ? FString(UTF8_TO_TCHAR(C.fights[i].title.c_str())) : FString(TEXT(". . .")));
		SetText(FightStars[i], bCan ? StarsOf(Done.starsOf(C.fights[i].id), int32(C.fights[i].goals.size())) : FString());
		SetTextColor(FightNames[i], bHere && bCan ? kWhite : bCan ? kGrey : kLocked);
		FightBars[i]->SetBrushColor(bHere ? kRed : FLinearColor::Transparent);
	}
	const bool bRule = bList && Done.isOpen(Solo->Book(), C.fights[FightAt].id);
	SetText(Rule, bRule ? FString(UTF8_TO_TCHAR(C.fights[FightAt].rule.c_str())) : FString());
	if (UCanvasPanelSlot* At = Cast<UCanvasPanelSlot>(Rule->Slot))
	{
		At->SetPosition(FVector2D(kWordsX + kStarsX + 130.0, kFightTop + FightAt * kFightStep));   // (beside the chosen one)
	}
	for (int32 i = 0; i < Heroes.Names.Num(); ++i)
	{
		Heroes.Names[i]->SetRenderOpacity(Part == EPart::Heroes ? 1.f : 0.f);
		SetTextColor(Heroes.Names[i], i == Heroes.At ? kRed : kGrey);
	}
}

void USDStoryPage::RefreshCards()
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	for (int32 i = 0; i < Cards.Num(); ++i)
	{
		const sd::story::Chapter& One = Solo->Book().chapters()[i];
		const bool bOpen = Solo->Progress().isOpen(Solo->Book(), One), bHere = i == ChapterAt;
		const float Lit = bHere ? 1.f : kCardDim;
		Cards[i].Still->SetColorAndOpacity(FLinearColor(Lit, Lit, Lit, bOpen ? 1.f : 0.f));
		Cards[i].Line->SetBrushColor(bHere ? kWhite : FLinearColor::Transparent);
		SetText(Cards[i].Name, bOpen ? Upper(One.title) : FString(TEXT("LOCKED")));
		SetTextColor(Cards[i].Name, bHere ? kWhite : bOpen ? kGrey : kLocked);
	}
}

void USDStoryPage::Start()
{
	if (USDStoryMode* Solo = USDStoryMode::Get(this))
	{
		const sd::story::Chapter& C = *Chapter();
		Solo->StartFight(UTF8_TO_TCHAR(C.fights[FightAt].id.c_str()), C.hero.empty() ? Heroes.Chosen() : FString(UTF8_TO_TCHAR(C.hero.c_str())));
	}
}

bool USDStoryPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	const sd::story::Chapter* C = Chapter();
	if (!Solo || !C)
	{
		if (Input == ESDMenuInput::Back && TitleScreen) TitleScreen->ShowMenu();
		return true;
	}
	const int32 By = Input == ESDMenuInput::Down || Input == ESDMenuInput::Right ? 1 : -1;
	const bool bOpen = Solo->Progress().isOpen(Solo->Book(), *C);
	switch (Input)
	{
	case ESDMenuInput::Up:
	case ESDMenuInput::Down:
		if (Part == EPart::Chapters) ActionAt = FMath::Clamp(ActionAt + By, 0, bOpen && HasWonAny(*C) ? 1 : 0);
		else if (Part == EPart::Fights) FightAt = FMath::Clamp(FightAt + By, 0, int32(C->fights.size()) - 1);
		break;
	case ESDMenuInput::Left:
	case ESDMenuInput::Right:
		if (Part == EPart::Heroes) Heroes.Step(By);
		else if (Part == EPart::Chapters && Cards.IsValidIndex(ChapterAt + By)) GoToChapter(ChapterAt + By);
		break;
	case ESDMenuInput::Confirm:
		if (!bOpen) { Refused = 1.f; break; }
		if (Part == EPart::Chapters)
		{
			const int32 Next = NextFight(*C);
			FightAt = Next < 0 ? FirstFight(*C) : Next;
			if (ActionAt > 0) { Part = EPart::Fights; break; }
		}
		else if (!Solo->Progress().isPlayable(Solo->Book(), C->fights[FightAt].id)) break;
		if (C->hero.empty() && Part != EPart::Heroes) { Part = EPart::Heroes; break; }   // (who will it be?)
		Start();
		return true;
	case ESDMenuInput::Back:
		if (Part == EPart::Heroes && ActionAt > 0) Part = EPart::Fights;
		else if (Part != EPart::Chapters) Part = EPart::Chapters;
		else { if (TitleScreen) TitleScreen->ShowMenu(); return true; }
		break;
	default: return false;
	}
	Refresh();
	return true;
}

// ---- Endless ----

void USDEndlessPage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.5f), FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));   // (the words stand out)
	const TCHAR* Lines[] = {
		TEXT("One round against one rival after another. Your health is carried on."),
		TEXT("After each win, choose one of three boons. Every fifth rival is a shadow."),
		TEXT("Lose once and the run is over."),
	};
	double Y = kTop;
	for (const TCHAR* Line : Lines)
	{
		AddText(Root, Line, MenuFont(24, false, 10), kWhite, kTopLeft, FVector2D(kLeftX, Y), kLeft);
		Y += 42.0;
	}
	Boons = AddText(Root, TEXT(""), MenuFont(19, false, 40), kGrey, kTopLeft, FVector2D(kLeftX, Y + 24.0), kLeft);
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		for (const FSDCharacterInfo& Who : GI->GetRoster())
		{
			if (Who.IsPlayable())
			{
				const double X = kLeftX + Heroes.Ids.Num() * kHeroStep;
				Heroes.Names.Add(AddText(Root, Who.DisplayName(), MenuFont(27, true, 40), kWhite, kTopLeft, FVector2D(X, 540.0), kLeft));
				Heroes.Notes.Add(AddText(Root, TEXT(""), MenuFont(18, false, 40), kGrey, kTopLeft, FVector2D(X, 582.0), kLeft));
				Heroes.Ids.Add(Who.Id);
			}
		}
	}
}

void USDEndlessPage::Refresh()
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	if (!Solo)
	{
		return;
	}
	for (int32 i = 0; i < Heroes.Names.Num(); ++i)
	{
		const int32 Best = Solo->Progress().bestOf(TCHAR_TO_UTF8(*Heroes.Ids[i]));
		SetTextColor(Heroes.Names[i], i == Heroes.At ? kRed : kWhite);
		SetText(Heroes.Notes[i], Best > 0 ? FString::Printf(TEXT("Best %d"), Best) : FString());
	}
	int32 Open = 0, NextAt = 0;
	for (const sd::story::Boon& B : sd::story::EndlessRun::boons())
	{
		if (Solo->Stars() >= B.stars) ++Open;
		else if (!NextAt) NextAt = B.stars;
	}
	const int32 All = int32(sd::story::EndlessRun::boons().size());
	SetText(Boons, NextAt ? FString::Printf(TEXT("%d of %d boons open. The next one at %d story stars."), Open, All, NextAt) : FString(TEXT("All boons open.")));
}

bool USDEndlessPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	switch (Input)
	{
	case ESDMenuInput::Left: Heroes.Step(-1); break;
	case ESDMenuInput::Right: Heroes.Step(1); break;
	case ESDMenuInput::Confirm:
		if (USDStoryMode* Solo = USDStoryMode::Get(this)) Solo->StartEndless(Heroes.Chosen());
		return true;
	case ESDMenuInput::Back:
		if (TitleScreen) TitleScreen->ShowMenu();
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
