#include "SDScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Fonts/CompositeFont.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> USDScreenWidget::RebuildWidget()
{
	// a widget made in C++ has an empty tree: build it the first time it is shown
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		RootPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = RootPanel;
		BuildLayout(RootPanel);
	}
	return Super::RebuildWidget();
}

FSlateFontInfo USDScreenWidget::TitleFont(int32 Size)
{
	static const TSharedPtr<const FCompositeFont> Display = []() -> TSharedPtr<const FCompositeFont>
	{
		const FString Path = FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("raw_assets/font/Road_Rage/Road_Rage.otf");
		if (!FPaths::FileExists(Path))
		{
			UE_LOG(LogTemp, Warning, TEXT("[SD] display font not found (%s): using the engine's"), *Path);
			return nullptr;
		}
		return MakeShared<FStandaloneCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}();
	return Display ? FSlateFontInfo(Display, Size) : BodyFont(Size);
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
	FSlateFontInfo Font = Condensed[bBold] ? FSlateFontInfo(Condensed[bBold], Size) : FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	Font.LetterSpacing = Spacing;
	return Font;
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
