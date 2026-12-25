#include "SDGauntletCard.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "SDFightInterfaces.h"
#include "SDGauntlet.h"
#include "SDTitlePage.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kX = 150.0;
	constexpr double kNameY = 410.0;
	constexpr double kPowerY = 560.0;
	constexpr double kPowerStep = 130.0;
}

USDGauntletCard* USDGauntletCard::Show(APlayerController* Owner, ISDFightHost* InHost)
{
	const USDGauntlet* Gauntlet = USDGauntlet::Get(Owner);
	USDGauntletCard* Card = Gauntlet && Gauntlet->IsOn() && InHost ? CreateWidget<USDGauntletCard>(Owner, StaticClass()) : nullptr;
	if (Card)
	{
		Card->Host = InHost;
		Card->For = kFirst + kEach * (int32(Gauntlet->Run()->next().powers.size()) - 1) + kAfter;
		Card->AddToViewport(45);
	}
	return Card;
}

void USDGauntletCard::BuildLayout(UCanvasPanel* Root)
{
	const sd::story::GauntletRun& Run = *USDGauntlet::Get(this)->Run();
	Head.Add(AddText(Root, FString::Printf(TEXT("RIVAL %d OF %d"), Run.number(), sd::story::GauntletRun::kFights), MenuFont(20, true, 300), kGrey, kTopLeft,
		FVector2D(kX, kNameY - 86.0), kLeft));
	Head.Add(AddText(Root, Host->GetFightStatus().Fighters[1].Name.ToUpper(), MenuFont(104, true, 40), kWhite, kTopLeft, FVector2D(kX - 6.0, kNameY), kLeft));
	for (int32 i = 0; i < int32(Run.next().powers.size()); ++i)
	{
		const sd::story::HeldPower& P = Run.next().powers[i];
		const double Y = kPowerY + i * kPowerStep;
		Names.Add(AddText(Root, USDGauntlet::NameOf(P.id, P.level), MenuFont(44, true, 120), kRed, kTopLeft, FVector2D(kX, Y), kLeft));
		// (a higher level does all that those below it do, too)
		Texts.Add(AddText(Root, USDGauntlet::TextOf(P.id, 1), MenuFont(26, false, 10), kWhite, kTopLeft, FVector2D(kX, Y + 48.0), kLeft));
	}
	AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(1.0, 1.0), FVector2D(-80.0, -36.0), FVector2D(1.0, 0.5)), TEXT("{A}   FIGHT"));
	NativeTick(FGeometry(), 0.f);
}

void USDGauntletCard::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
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
			Host->IgnitePowers(1, i);
		}
		const float In = FMath::SmoothStep(0.f, 1.f, Since / kIn);
		Names[i]->SetRenderOpacity(FMath::Min(Gone, In));
		Names[i]->SetRenderTranslation(FVector2D(-24.0 * (1.0 - In), 0.0));
		Texts[i]->SetRenderOpacity(FMath::Min(Gone, FMath::SmoothStep(0.f, 1.f, (Since - 0.2f) / kIn)));
	}
}

bool USDGauntletCard::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (Input != ESDMenuInput::Confirm || Time < 0.4f)
	{
		return false;
	}
	Time = FMath::Max(Time, For - kIn);
	return true;
}
