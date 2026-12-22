#include "SDAskPage.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"

using namespace SDTitleLook;

void USDAskPage::BuildLayout(UCanvasPanel* Root)
{
	const FVector2D Middle(0.5, 0.5);
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.55f), Middle, FVector2D::ZeroVector, FVector2D(6000.0, 380.0));
	AddBox(Root, kRed, Middle, FVector2D(0.0, -190.0), FVector2D(6000.0, 2.0));
	AddBox(Root, kRed, Middle, FVector2D(0.0, 190.0), FVector2D(6000.0, 2.0));
	QuestionText = AddText(Root, TEXT(""), MenuFont(44, true, 60), kWhite, Middle, FVector2D(0.0, -100.0));
	LineText = AddText(Root, TEXT(""), MenuFont(21), kGrey, Middle, FVector2D(0.0, -36.0));
	for (int32 i = 0; i < 2; ++i)
	{
		AnswerTexts.Add(AddText(Root, TEXT(""), MenuFont(28, true), kWhite, Middle, FVector2D(i == 0 ? -190.0 : 190.0, 75.0)));
	}
}

void USDAskPage::Ask(const FString& Question, const FString& Line, const FString& First, TFunction<void()> OnFirst, const FString& Second, TFunction<void()> OnSecond)
{
	SetText(QuestionText, Question);
	SetText(LineText, Line);
	SetText(AnswerTexts[0], First);
	SetText(AnswerTexts[1], Second);
	Answers[0] = MoveTemp(OnFirst);
	Answers[1] = MoveTemp(OnSecond);
	Choice = 0;
	Refresh();
}

void USDAskPage::Refresh()
{
	for (int32 i = 0; i < 2; ++i)
	{
		SetTextColor(AnswerTexts[i], i == Choice ? kRed : kWhite);
	}
}

bool USDAskPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	switch (Input)
	{
	case ESDMenuInput::Left:
	case ESDMenuInput::Up: Choice = 0; break;
	case ESDMenuInput::Right:
	case ESDMenuInput::Down: Choice = 1; break;
	case ESDMenuInput::Back: Choice = 1; [[fallthrough]];
	case ESDMenuInput::Confirm:
	{
		const TFunction<void()> Do = Answers[Choice];   // (a copy: it may ask the next question)
		if (Do) Do();
		return true;
	}
	default: return false;
	}
	Refresh();
	return true;
}
