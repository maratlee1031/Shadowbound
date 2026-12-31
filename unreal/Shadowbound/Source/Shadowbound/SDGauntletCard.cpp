#include "SDGauntletCard.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDHudPart.h"
#include "SDFightInterfaces.h"
#include "SDGauntlet.h"
#include "SDPictures.h"
#include "SDTitlePage.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kX = 150.0;
	constexpr double kNameY = 270.0;
	constexpr double kPowerY = 460.0;
	constexpr double kPowerStep = 150.0;
}

USDGauntletCard* USDGauntletCard::Show(APlayerController* Owner, ISDFightHost* InHost)
{
	const USDGauntlet* Gauntlet = USDGauntlet::Get(Owner);
	USDGauntletCard* Card = Gauntlet && Gauntlet->IsOn() && InHost ? CreateWidget<USDGauntletCard>(Owner, StaticClass()) : nullptr;
	if (Card)
	{
		Card->Host = InHost;
		Card->AddToViewport(45);
	}
	return Card;
}

void USDGauntletCard::BuildLayout(UCanvasPanel* Root)
{
	const sd::story::DuelsRun& Run = *USDGauntlet::Get(this)->Run();
	const sd::fight::Trial::Info* Rule = sd::fight::Trial::find(Run.rival());
	Head.Add(AddText(Root, FString::Printf(TEXT("DUEL %d OF %d"), Run.wins() + 1, int32(Run.rivals().size())), MenuFont(20, true, 300), kGrey, kTopLeft,
		FVector2D(kX, kNameY - 80.0), kLeft));
	Head.Add(AddText(Root, Host->GetFightStatus().Fighters[1].Name.ToUpper(), MenuFont(96, true, 40), kWhite, kTopLeft, FVector2D(kX - 6.0, kNameY), kLeft));
	if (Rule)
	{
		Head.Add(AddText(Root, UTF8_TO_TCHAR(Rule->name.c_str()), MenuFont(46, true, 160), kRed, kTopLeft, FVector2D(kX, kNameY + 88.0), kLeft));
		const FString Says[] = {FString(UTF8_TO_TCHAR(Rule->his.c_str())).ToUpper() + TEXT(" POWER"), TEXT("HOW TO BEAT IT"), TEXT("THEN")};
		const std::string* const Lines[] = {&Rule->does, &Rule->answer, &Rule->harder};
		for (int32 i = 0; i < 3; ++i)
		{
			const double Y = kPowerY + i * kPowerStep;
			Names.Add(AddText(Root, Says[i], MenuFont(18, true, 220), kGrey, kTopLeft, FVector2D(kX, Y), kLeft));
			FString Key, Words = WithButtons(UTF8_TO_TCHAR(Lines[i]->c_str()));
			double X = kX;
			if (Words.StartsWith(TEXT("[")))
			{
				// the button, drawn as a key
				Words.Mid(1).Split(TEXT("]"), &Key, &Words);
				Words.TrimStartInline();
				const double Wide = FMath::Max(62.0, double(FSDHudCanvas::Measure(Key, MenuFont(30, true)).X) + 32.0);
				Caps.Add(AddBox(Root, kWhite, kTopLeft, FVector2D(X, Y + 50.0), FVector2D(Wide, 54.0), kLeft));
				Texts.Add(AddText(Root, Key, MenuFont(30, true), FLinearColor(0.01f, 0.01f, 0.012f), kTopLeft, FVector2D(X + Wide / 2.0, Y + 50.0)));
				CapOf = i;
				X += Wide + 22.0;
			}
			UTextBlock* Text = AddText(Root, Words, MenuFont(i == 1 ? 32 : 28, i == 1, 10), kWhite, kTopLeft, FVector2D(X, Y + 28.0), kTopLeft);
			Text->SetWrapTextAt(760.f);
			Bodies.Add(Text);
		}
	}
	AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(1.0, 1.0), FVector2D(-80.0, -36.0), FVector2D(1.0, 0.5)), TEXT("{A}   FIGHT"));
	NativeTick(FGeometry(), 0.f);
}

void USDGauntletCard::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	// (it waits to be read: only Confirm goes on. A run without anybody at it does so by itself)
	if (For > 1000.f && Time > kFirst + 3 * kEach + kAfter && (FParse::Param(FCommandLine::Get(), TEXT("sdcardgo")) || FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")))) For = Time + kIn;
#if !UE_BUILD_SHIPPING
	if (FString Folder; !bPictured && Time > kFirst + 3 * kEach + 0.5f * kAfter && FParse::Value(FCommandLine::Get(), TEXT("sdshotdir="), Folder))
	{
		bPictured = true;
		FSDPictures::Take(Folder / TEXT("card.png"), true);
	}
#endif
	const float Gone = FMath::Clamp((For - Time) / kIn, 0.f, 1.f);
	for (UTextBlock* T : Head)
	{
		T->SetRenderOpacity(FMath::Min(Gone, FMath::SmoothStep(0.f, 1.f, (Time - 0.2f) / kIn)));
	}
	for (int32 i = 0; i < Names.Num(); ++i)
	{
		const float Since = Time - kFirst - i * kEach;
		if (Since >= 0.f && Lit == i)
		{
			++Lit;
			if (i == 0) Host->IgnitePowers(1, 0);
		}
		const float In = FMath::Min(Gone, FMath::SmoothStep(0.f, 1.f, Since / kIn));
		Names[i]->SetRenderOpacity(In);
		Bodies[i]->SetRenderOpacity(In);
		if (i == CapOf)
		{
			for (UBorder* B : Caps) B->SetRenderOpacity(In);
			for (UTextBlock* T : Texts) T->SetRenderOpacity(In);
		}
	}
}

bool USDGauntletCard::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (Input != ESDMenuInput::Confirm || Time < 0.4f)
	{
		return false;
	}
	For = FMath::Min(For, Time + kIn);
	return true;
}
