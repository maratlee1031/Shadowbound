#include "SDStoryPage.h"

#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

void USDStoryPage::BuildLayout(UCanvasPanel* Root)
{
	// the left half: the character moving (on the stage, behind the menu); the right: its name, how it
	// fights, its story, over a shade
	constexpr double X = 1040.0;
	AddRightShade(Root, 760.0, 420.0, 0.6f);
	NameText = AddText(Root, TEXT(""), MenuFont(64, true, 20), kWhite, kTopLeft, FVector2D(X, 300.0), kLeft);
	StyleText = AddText(Root, TEXT(""), MenuFont(18, true, 200), kRed, kTopLeft, FVector2D(X, 362.0), kLeft);
	AddBox(Root, kRed, kTopLeft, FVector2D(X, 394.0), FVector2D(80.0, 3.0), kLeft);
	StoryText = AddText(Root, TEXT(""), MenuFont(21), FLinearColor(0.82f, 0.82f, 0.84f), kTopLeft, FVector2D(X, 424.0), FVector2D(0.0, 0.0));
	StoryText->SetAutoWrapText(true);
	StoryText->SetWrapTextAt(760.f);
	StoryText->SetLineHeightPercentage(1.25f);
	AddText(Root, TEXT("Up / Down   Other characters"), MenuFont(15), kGrey, kTopLeft, FVector2D(X, 760.0), kLeft);
}

void USDStoryPage::ShowCharacter(const FSDCharacterCard& Card)
{
	SetText(NameText, Card.Name);
	SetText(StyleText, Card.Style.ToUpper());
	SetText(StoryText, Card.Story);
}

bool USDStoryPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	// up / down (or left / right): the other characters; back: the menu, the cursor still on the card
	if (!TitleScreen)
	{
		return false;
	}
	switch (Input)
	{
	case ESDMenuInput::Back: TitleScreen->ShowMenu(); return true;
	case ESDMenuInput::Up:
	case ESDMenuInput::Left: TitleScreen->ShowOtherStory(-1); return true;
	case ESDMenuInput::Down:
	case ESDMenuInput::Right: TitleScreen->ShowOtherStory(1); return true;
	default: return false;
	}
}
