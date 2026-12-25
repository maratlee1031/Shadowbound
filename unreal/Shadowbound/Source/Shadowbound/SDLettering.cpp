#include "SDLettering.h"

#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "SDFiles.h"
#include "SDHudPart.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

FSDLetterColours FSDLetterColours::Gold()
{
	return {FLinearColor(1.f, 0.6f, 0.03f, 1.f), FLinearColor(0.022f, 0.012f, 0.005f, 0.78f), FLinearColor(1.f, 0.45f, 0.02f, 0.5f)};
}

FSDLetterColours FSDLetterColours::Blood()
{
	return {FLinearColor(0.75f, 0.006f, 0.008f, 1.f), FLinearColor(0.075f, 0.002f, 0.004f, 0.85f), FLinearColor(0.7f, 0.01f, 0.01f, 0.45f)};
}

FSDLetterColours FSDLetterColours::Pale()
{
	return {FLinearColor(0.85f, 0.82f, 0.74f, 1.f), FLinearColor(0.7f, 0.67f, 0.6f, 0.95f), FLinearColor(0.f, 0.f, 0.f, 0.6f)};
}

const FSDLettering& FSDLettering::Get()
{
	static const FSDLettering Set(TEXT("ui/lettering"));
	return Set;
}

const FSDLettering& FSDLettering::Tall()
{
	static const FSDLettering Set(TEXT("ui/lettering/tall"));
	return Set;
}

FSDLettering::FSDLettering(const TCHAR* Folder)
{
	const FString Dir = FSDFiles::At(Folder);
	FString Text;
	TSharedPtr<FJsonObject> Json;
	const TSharedPtr<FJsonObject>* List = nullptr;
	if (!FFileHelper::LoadFileToString(Text, *(Dir / TEXT("letters.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json)
		|| !Json->TryGetObjectField(TEXT("letters"), List))
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] no lettering in %s: the announcer uses a font"), *Dir);
		return;
	}
	const TCHAR* Files[Sheets] = {TEXT("body.png"), TEXT("glow.png"), TEXT("edge.png")};
	for (int32 s = 0; s < Sheets; ++s)
	{
		Pictures[s].Reset(FImageUtils::ImportFileAsTexture2D(Dir / Files[s]));
		if (!Pictures[s])
		{
			return;
		}
	}
	const float Cap = Json->GetNumberField(TEXT("cap"));
	const float PadPixels = Json->GetNumberField(TEXT("pad"));
	const FVector2f Sheet(Json->GetNumberField(TEXT("width")), Json->GetNumberField(TEXT("height")));
	const float High = Cap + 2.f * PadPixels;
	Pad = PadPixels / Cap;
	for (const auto& Entry : (*List)->Values)
	{
		const TArray<TSharedPtr<FJsonValue>>& Where = Entry.Value->AsArray();
		const FVector2f At(Where[0]->AsNumber(), Where[1]->AsNumber());
		const float Wide = Where[2]->AsNumber();
		FLetter Letter;
		Letter.Width = (Wide - 2.f * PadPixels) / Cap;
		for (int32 s = 0; s < Sheets; ++s)
		{
			Letter.Brush[s].SetResourceObject(Pictures[s].Get());
			Letter.Brush[s].ImageSize = FVector2D(Wide, High);
			Letter.Brush[s].DrawAs = ESlateBrushDrawType::Image;
			Letter.Brush[s].SetUVRegion(FBox2f(At / Sheet, (At + FVector2f(Wide, High)) / Sheet));
		}
		Letters.Add(FString(Entry.Key)[0], Letter);
	}
}

bool FSDLettering::Has(const FString& Line) const
{
	for (const TCHAR C : Line)
	{
		if (C != TEXT(' ') && !Letters.Contains(C))
		{
			return false;
		}
	}
	return IsThere();
}

float FSDLettering::WidthOf(const FString& Line, float Height, float Gap) const
{
	float Wide = 0.f;
	for (const TCHAR C : Line)
	{
		const FLetter* L = Letters.Find(C);
		Wide += (L ? L->Width : kSpace) + Gap;
	}
	return FMath::Max(0.f, Wide - Gap) * Height;
}

void FSDLettering::Draw(const FSDHudCanvas& Canvas, const FString& Line, const FVector2D& Centre, float Height, const FSDLetterColours& Colours,
	float Alpha, float Gap) const
{
	const FLinearColor Tints[Sheets] = {Colours.Body, Colours.Glow, Colours.Edge};
	for (int32 s = 0; s < Sheets; ++s)   // (a letter's light is over its neighbour's body, under every edge)
	{
		FVector2D At(Centre.X - WidthOf(Line, Height, Gap) / 2.f, Centre.Y - Height / 2.f);
		FLinearColor Tint = Tints[s];
		Tint.A *= Alpha;
		for (const TCHAR C : Line)
		{
			const FLetter* L = Letters.Find(C);
			if (L)
			{
				Canvas.Image(L->Brush[s], At - FVector2D(Pad, Pad) * Height, FVector2D(L->Width + 2.f * Pad, 1.f + 2.f * Pad) * Height, Tint, s);
			}
			At.X += ((L ? L->Width : kSpace) + Gap) * Height;
		}
	}
}
