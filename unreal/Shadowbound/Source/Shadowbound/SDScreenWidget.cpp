#include "SDScreenWidget.h"

#include "SDControls.h"

#include "Engine/Texture2D.h"
#include "TextureResource.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> USDScreenWidget::RebuildWidget()
{
	// a widget made in C++ has an empty tree: build it the first time it is shown
	BuildNow();
	return Super::RebuildWidget();
}

void USDScreenWidget::BuildNow()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		RootPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = RootPanel;
		BuildLayout(RootPanel);
	}
}

FString USDScreenWidget::WithButtons(const FString& Text)
{
	const FSDControls& C = FSDControls::Get();
	const bool bKeys = C.OnKeyboard(0);
	const ESDPadKind Kind = C.PadKind(0);
	const bool bSwitch = Kind == ESDPadKind::Switch;   // (its A is on the right)
	auto Name = [&](ESDPadButton Button, const TCHAR* Key) { return bKeys ? FString(Key) : SDPadLook::NameOf(Button, Kind); };
	return Text.Replace(TEXT("{BLOCK}"), *(TEXT("[") + C.Label(0, ESDAction::Block) + TEXT("]"))).Replace(TEXT("{THROW}"), *(TEXT("[") + C.Label(0, ESDAction::Throw) + TEXT("]")))
		.Replace(TEXT("{JUMP}"), *(TEXT("[") + (bKeys ? C.Label(0, ESDAction::Up) : FString(TEXT("UP"))) + TEXT("]")))   // (a pad: the stick)
		.Replace(TEXT("{A}"), *Name(bSwitch ? ESDPadButton::East : ESDPadButton::South, TEXT("Enter")))
		.Replace(TEXT("{B}"), *Name(bSwitch ? ESDPadButton::South : ESDPadButton::East, TEXT("Esc")))
		.Replace(TEXT("{LB}"), *Name(ESDPadButton::LB, TEXT("Q"))).Replace(TEXT("{RB}"), *Name(ESDPadButton::RB, TEXT("E")));
}

UTextBlock* USDScreenWidget::AddHint(UTextBlock* Block, const FString& Text)
{
	HintLines.Add(Block, Text);
	SetText(Block, WithButtons(Text));
	return Block;
}

void USDScreenWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const FString Now = HintLines.Num() > 0 ? WithButtons(TEXT("{A}{B}{LB}{RB}")) : FString();
	if (Now != HintsFor)
	{
		HintsFor = Now;
		for (const auto& [Block, Text] : HintLines) SetText(Block, WithButtons(Text));
	}
}

FSlateFontInfo USDScreenWidget::BodyFont(int32 Size)
{
	return FCoreStyle::GetDefaultFontStyle("Bold", Size);
}

FSlateFontInfo USDScreenWidget::MenuFont(int32 Size, bool bBold, int32 Spacing)
{
	// thin and narrow, like a fighting game's menus: Bahnschrift (every Windows 10 / 11 has it), its
	// "SemiLight Condensed" and "SemiBold Condensed" styles. It is one variable font file; FreeType picks a
	// named style from the sub-face index's upper 16 bits (styles counted from 1, in the file's order).
	static const TSharedPtr<const FCompositeFont> Condensed[2] = {
		[]() -> TSharedPtr<const FCompositeFont> { return LoadWindowsFont(TEXT("bahnschrift.ttf"), 12 << 16); }(),
		[]() -> TSharedPtr<const FCompositeFont> { return LoadWindowsFont(TEXT("bahnschrift.ttf"), 14 << 16); }()};
	OpenQuietly(Condensed);
	FSlateFontInfo Font = Condensed[bBold] ? FSlateFontInfo(Condensed[bBold], Size) : FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	Font.LetterSpacing = Spacing;
	return Font;
}

void USDScreenWidget::OpenQuietly(const TSharedPtr<const FCompositeFont> (&Fonts)[2])
{
	// the engine does not expect named styles: opening such a font works, but it writes a report about it, and
	// the game stands still for seconds. So both are opened here once, with reports off for that moment.
	static bool bDone = false;
	if (bDone || !FSlateApplication::IsInitialized() || !IsInGameThread())
	{
		return;
	}
	bDone = true;
	IConsoleVariable* const Reports[] = {IConsoleManager::Get().FindConsoleVariable(TEXT("core.EnsureState")),
		IConsoleManager::Get().FindConsoleVariable(TEXT("core.EnsureAlwaysEnabled"))};
	int32 Before[2] = {};
	for (int32 i = 0; i < 2; ++i)
	{
		if (!Reports[i]) continue;
		Before[i] = Reports[i]->GetInt();
		Reports[i]->Set(0, ECVF_SetByCode);
	}
	for (const TSharedPtr<const FCompositeFont>& Font : Fonts)
	{
		if (Font) FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(TEXT("A"), FSlateFontInfo(Font, 20));
	}
	for (int32 i = 0; i < 2; ++i)
	{
		if (Reports[i]) Reports[i]->Set(Before[i], ECVF_SetByCode);
	}
}

TSharedPtr<const FCompositeFont> USDScreenWidget::LoadWindowsFont(const TCHAR* File, int32 SubFace)
{
	const FString Path = FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts") / File;
	if (!FPaths::FileExists(Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] font not found (%s): using the engine's"), *Path);
		return nullptr;
	}
	TSharedRef<FStandaloneCompositeFont> Font = MakeShared<FStandaloneCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	Font->DefaultTypeface.Fonts[0].Font.SetSubFaceIndex(SubFace);
	return Font;
}

FSlateFontInfo USDScreenWidget::IconFont(int32 Size)
{
	static const TSharedPtr<const FCompositeFont> Icons = LoadWindowsFont(TEXT("SegoeIcons.ttf"));
	return Icons ? FSlateFontInfo(Icons, Size) : MenuFont(Size);
}

UTextBlock* USDScreenWidget::AddText(UCanvasPanel* Parent, const FString& Text, int32 Size, const FLinearColor& Color,
	const FVector2D& Anchor, const FVector2D& Offset, const FVector2D& Align)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	Block->SetFont(BodyFont(Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetShadowOffset(FVector2D(2.0, 2.0));
	Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.75f));
	UCanvasPanelSlot* Slot = Parent->AddChildToCanvas(Block);
	Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
	Slot->SetAlignment(Align);
	Slot->SetPosition(Offset);
	Slot->SetAutoSize(true);
	return Block;
}

UTextBlock* USDScreenWidget::AddText(UCanvasPanel* Parent, const FString& Text, const FSlateFontInfo& Font, const FLinearColor& Color,
	const FVector2D& Anchor, const FVector2D& Offset, const FVector2D& Align)
{
	UTextBlock* Block = AddText(Parent, Text, 10, Color, Anchor, Offset, Align);
	Block->SetFont(Font);
	return Block;
}

UImage* USDScreenWidget::AddImage(UCanvasPanel* Parent, UObject* Picture, const FVector2D& Anchor, const FVector2D& Offset,
	const FVector2D& Size, const FVector2D& Align)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (Picture)
	{
		Image->SetBrushResourceObject(Picture);
	}
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* Slot = Parent->AddChildToCanvas(Image);
	Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
	Slot->SetAlignment(Align);
	Slot->SetPosition(Offset);
	Slot->SetSize(Size);
	return Image;
}

UBorder* USDScreenWidget::AddBox(UCanvasPanel* Parent, const FLinearColor& Color, const FVector2D& Anchor, const FVector2D& Offset,
	const FVector2D& Size, const FVector2D& Align)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Box->SetBrushColor(Color);
	Box->SetHorizontalAlignment(HAlign_Center);
	Box->SetVerticalAlignment(VAlign_Center);
	UCanvasPanelSlot* Slot = Parent->AddChildToCanvas(Box);
	Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
	Slot->SetAlignment(Align);
	Slot->SetPosition(Offset);
	Slot->SetSize(Size);
	return Box;
}

TArray<UWidget*> USDScreenWidget::AddRightShade(UCanvasPanel* Parent, double From, double Fade, float MaxAlpha)
{
	// one black picture from From to the right edge: clear at its left, MaxAlpha after Fade pixels (one
	// picture, so no seam between the fade and the rest)
	constexpr int32 kWidth = 256;
	const double Width = 1920.0 - From;
	const float FadePart = float(FMath::Clamp(Fade / Width, 0.01, 1.0));
	UTexture2D* Ramp = UTexture2D::CreateTransient(kWidth, 1, PF_B8G8R8A8);
	Ramp->Filter = TF_Bilinear;
	Ramp->SRGB = false;
	Ramp->AddressX = TA_Clamp;
	Ramp->AddressY = TA_Clamp;
	FColor* Texels = static_cast<FColor*>(Ramp->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 i = 0; i < kWidth; ++i)
	{
		const float U = (i + 0.5f) / kWidth / FadePart;
		Texels[i] = FColor(0, 0, 0, uint8(FMath::RoundToInt(255.f * MaxAlpha * FMath::SmoothStep(0.f, 1.f, U))));
	}
	Ramp->GetPlatformData()->Mips[0].BulkData.Unlock();
	Ramp->UpdateResource();
	return {AddImage(Parent, Ramp, FVector2D::ZeroVector, FVector2D(From, 0.0), FVector2D(Width, 1080.0), FVector2D::ZeroVector)};
}

void USDScreenWidget::SetText(UTextBlock* Block, const FString& Text)
{
	if (Block)
	{
		Block->SetText(FText::FromString(Text));
	}
}

void USDScreenWidget::SetTextColor(UTextBlock* Block, const FLinearColor& Color)
{
	if (Block)
	{
		Block->SetColorAndOpacity(FSlateColor(Color));
	}
}
