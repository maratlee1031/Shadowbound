#include "SDInkFilm.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SDFiles.h"
#include "SDLivingPicture.h"
#include "SDPictures.h"
#include "SDSounds.h"
#include "SDTitlePage.h"
#include "util/Json.h"

using namespace SDTitleLook;

namespace
{
	const FVector2D kMiddle(0.5, 0.5), kFoot(0.5, 1.0);
	const FVector2D kScreen(1920.0, 1080.0);
	constexpr float kTurn = 0.55f;          // seconds one picture takes to become the next
	constexpr float kWordsIn = 0.22f;
	constexpr float kSpeakAt = 0.35f;       // the first moment of a line is silent, a new picture is seen before it
	constexpr float kPause = 0.75f;         // ... and so long after it has been said
	constexpr float kUnspoken = 3.6f;       // a line nobody says
	constexpr float kLeave = 0.7f;
	constexpr float kNear = 0.075f, kNearFor = 14.f;   // a picture grows by so much in so many seconds
	constexpr float kBehind = 0.45f;        // how loud the music is under a voice

	const TCHAR* const kFolder = TEXT("/Game/SD/Sounds/");

	const sd::JsonValue& Book()
	{
		static const sd::JsonValue All = []
		{
			try
			{
				return sd::JsonValue::parse(FSDFiles::Text(TEXT("redmoon.json")));
			}
			catch (const std::exception& E)
			{
				UE_LOG(LogTemp, Error, TEXT("[SD] redmoon.json: %s"), UTF8_TO_TCHAR(E.what()));
				return sd::JsonValue();
			}
		}();
		return All;
	}

	FString TextOf(const sd::JsonValue& In, const char* Key)
	{
		return UTF8_TO_TCHAR(In.string(Key, "").c_str());
	}

	// what stirs in this picture (nothing written: only the wash and the drops that go past)
	FSDPictureMoves MovesOf(const FString& Picture)
	{
		FSDPictureMoves Out;
		const sd::JsonValue* All = Book().isObject() ? Book().find("moves") : nullptr;
		const sd::JsonValue* Mine = All ? All->find(TCHAR_TO_UTF8(*Picture)) : nullptr;
		if (!Mine)
		{
			return Out;
		}
		const auto Read = [Mine](const char* Key, TArray<FSDSoftSpot>& Into)
		{
			const sd::JsonValue* List = Mine->find(Key);
			for (const sd::JsonValue& Spot : List ? List->asArray() : std::vector<sd::JsonValue>())
			{
				const std::vector<sd::JsonValue>& N = Spot.asArray();
				if (N.size() >= 4)
				{
					Into.Add({FVector2f(N[0].asNumber(), N[1].asNumber()), FVector2f(N[2].asNumber(), N[3].asNumber()), N.size() > 4 ? float(N[4].asNumber()) : 1.f});
				}
			}
		};
		Read("sway", Out.Sway);
		Read("breath", Out.Breath);
		Read("mist", Out.Mist);
		Read("still", Out.Still);
		Out.Fog = float(Mine->number("fog", 1.0));
		Out.bPetals = Mine->number("petals", 0.0) > 0.0;
		return Out;
	}

	UTexture2D* PictureAt(const FString& Name)
	{
		const FString File = FSDFiles::At(TEXT("ui/story") / Name);
		return FPaths::FileExists(File) ? FImageUtils::ImportFileAsTexture2D(File) : nullptr;
	}
}

TArray<FString> USDInkFilm::Voices()
{
	TArray<FString> All;
	const sd::JsonValue* Scenes = Book().isObject() ? Book().find("scenes") : nullptr;
	for (const std::string& Name : Scenes ? Scenes->keys() : std::vector<std::string>())
	{
		for (const sd::JsonValue& Line : Scenes->at(Name).at("lines").asArray())
		{
			if (const FString Voice = TextOf(Line, "voice"); !Voice.IsEmpty())
			{
				All.AddUnique(kFolder + Voice);
			}
		}
	}
	return All;
}

USDInkFilm* USDInkFilm::Play(UWorld* World, const FString& Name)
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const sd::JsonValue* Scenes = Book().isObject() ? Book().find("scenes") : nullptr;
	const sd::JsonValue* Scene = Scenes ? Scenes->find(TCHAR_TO_UTF8(*Name)) : nullptr;
	if (!PC || !Scene)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] story: there is no scene called %s"), *Name);
		return nullptr;
	}
	USDInkFilm* It = CreateWidget<USDInkFilm>(PC, StaticClass());
	It->Music = TextOf(*Scene, "music");
	for (const sd::JsonValue& Line : Scene->at("lines").asArray())
	{
		FSDInkBeat& B = It->Beats.AddDefaulted_GetRef();
		B.Picture = TextOf(Line, "picture");
		B.Who = TextOf(Line, "who");
		B.Words = TextOf(Line, "words");
		B.Voice = TextOf(Line, "voice");
		B.Voice = B.Voice.IsEmpty() ? B.Voice : kFolder + B.Voice;
		B.Seconds = float(Line.number("seconds", kUnspoken));
		B.Eye = FVector2D(Line.number("x", 0.5), Line.number("y", 0.45));
		if (!B.Picture.IsEmpty() && !It->Pictures.Contains(B.Picture))
		{
			It->Pictures.Add(B.Picture, PictureAt(B.Picture + TEXT(".jpg")));
		}
	}
	for (const TCHAR* Part : {TEXT("stroke"), TEXT("fog"), TEXT("flecks")})
	{
		It->Pictures.Add(Part, PictureAt(FString(Part) + TEXT(".png")));
	}
	It->AddToViewport(50);
	It->BuildNow();
	if (USDSounds* Sounds = USDSounds::Get(World))
	{
		if (!It->Music.IsEmpty())
		{
			Sounds->Music(It->Music);
		}
		Sounds->Duck(kBehind);
	}
	It->Go(0);
	It->Show();
	return It;
}

void USDInkFilm::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor::Black, kMiddle, FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));
	for (int32 i = 0; i < 2; ++i)
	{
		USDLivingPicture* Layer = WidgetTree->ConstructWidget<USDLivingPicture>();
		Layer->SetVisibility(ESlateVisibility::HitTestInvisible);
		Layer->SetRenderOpacity(0.f);
		UCanvasPanelSlot* At = Root->AddChildToCanvas(Layer);
		At->SetAnchors(FAnchors(kMiddle.X, kMiddle.Y));
		At->SetAlignment(kMiddle);
		At->SetPosition(FVector2D::ZeroVector);
		At->SetSize(kScreen);
		Layers.Add(Layer);
	}
	Stroke = AddImage(Root, Pictures.FindRef(TEXT("stroke")), kFoot, FVector2D(0.0, 24.0), FVector2D(1920.0, 384.0), kFoot);
	Name = AddText(Root, TEXT(""), MenuFont(23, true, 260), FLinearColor(1.f, 0.13f, 0.09f), kFoot, FVector2D(0.0, -178.0), kMiddle);
	Words = AddText(Root, TEXT(""), MenuFont(34, false, 12), FLinearColor(0.94f, 0.92f, 0.87f), kFoot, FVector2D(0.0, -130.0), FVector2D(0.5, 0.0));   // (one row or two: as far under the name)
	Words->SetWrapTextAt(1560.f);
	Words->SetJustification(ETextJustify::Center);
	Words->SetLineHeightPercentage(1.12f);
	Middle = AddText(Root, TEXT(""), MenuFont(34, false, 60), FLinearColor(0.94f, 0.92f, 0.87f), kMiddle, FVector2D::ZeroVector, kMiddle);
	Middle->SetWrapTextAt(1300.f);
	Middle->SetJustification(ETextJustify::Center);
	Middle->SetLineHeightPercentage(1.35f);
	Black = AddBox(Root, FLinearColor::Black, kMiddle, FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));
	Hint = AddHint(AddText(Root, TEXT(""), MenuFont(15, false, 40), FLinearColor(0.55f, 0.54f, 0.52f), FVector2D(1.0, 1.0), FVector2D(-44.0, -26.0), FVector2D(1.0, 0.5)),
		TEXT("{A}   NEXT          {B}   SKIP"));
}

void USDInkFilm::Go(int32 To)
{
	USDSounds* Sounds = USDSounds::Get(this);
	if (To >= Beats.Num())
	{
		Leaving = 0.f;
		return;
	}
	const FSDInkBeat* Was = Beats.IsValidIndex(Beat) ? &Beats[Beat] : nullptr;
	const FSDInkBeat& B = Beats[To];
	if (!Was || Was->Picture != B.Picture)
	{
		Front = 1 - Front;
		Painted[Front] = B.Picture;
		Eyes[Front] = B.Eye;
		Seen[Front] = 0.f;
		if (UTexture2D* Picture = Pictures.FindRef(B.Picture))
		{
			Layers[Front]->Show(Picture, Pictures.FindRef(TEXT("fog")), Pictures.FindRef(TEXT("flecks")), MovesOf(B.Picture));
		}
	}
	Beat = To;
	Time = 0.f;
	const bool bAlone = B.Picture.IsEmpty();
	SetText(Name, bAlone ? FString() : B.Who);
	SetText(Words, bAlone ? FString() : B.Words);
	SetText(Middle, bAlone ? B.Words : FString());
	if (Sounds)
	{
		Sounds->Say(nullptr);
	}
}

void USDInkFilm::Advance(float DeltaSeconds)
{
	if (bDone)
	{
		return;
	}
	const FSDInkBeat& B = Beats[Beat];
	const float Before = Time;
	Time += DeltaSeconds;
	Seen[0] += DeltaSeconds;
	Seen[1] += DeltaSeconds;
	if (Leaving >= 0.f)
	{
		Leaving += DeltaSeconds;
		bDone = Leaving >= kLeave;
	}
	else
	{
		const float From = Beat == 0 ? kSpeakAt + 0.6f : kSpeakAt;
		if (Before < From && Time >= From && !B.Voice.IsEmpty())
		{
			if (USDSounds* Sounds = USDSounds::Get(this))
			{
				Sounds->Say(*B.Voice);
			}
		}
		if (Time >= From + B.Seconds + kPause)
		{
			Go(Beat + 1);
		}
	}
	Show();
	if (bDone)
	{
		if (USDSounds* Sounds = USDSounds::Get(this))
		{
			Sounds->Say(nullptr);
			Sounds->Duck(1.f);
		}
	}
	TakePicture();
}

void USDInkFilm::Show()
{
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bFront = i == Front;
		// (the one before stays whole under the one that comes in: nothing dark between them)
		const float In = FMath::SmoothStep(0.f, kTurn, Seen[bFront ? i : Front]);
		const bool bPaper = !Painted[i].IsEmpty() && Pictures.FindRef(Painted[i]) != nullptr;
		Layers[i]->SetRenderOpacity(!bPaper ? 0.f : bFront ? In : Painted[Front].IsEmpty() ? 1.f - In : In < 1.f ? 1.f : 0.f);
		const float Near = 1.f + kNear * FMath::InterpSinOut(0.f, 1.f, FMath::Min(1.f, Seen[i] / kNearFor));
		Layers[i]->SetRenderTransformPivot(Eyes[i]);
		Layers[i]->SetRenderScale(FVector2D(Near, Near));
		Layers[i]->SetTime(Seen[i]);
	}
	// the front one over the other
	if (UCanvasPanelSlot* Above = Cast<UCanvasPanelSlot>(Layers[Front]->Slot))
	{
		Above->SetZOrder(1);
	}
	if (UCanvasPanelSlot* Under = Cast<UCanvasPanelSlot>(Layers[1 - Front]->Slot))
	{
		Under->SetZOrder(0);
	}
	for (UWidget* W : {static_cast<UWidget*>(Stroke), static_cast<UWidget*>(Name), static_cast<UWidget*>(Words), static_cast<UWidget*>(Middle), static_cast<UWidget*>(Hint)})
	{
		if (UCanvasPanelSlot* At = Cast<UCanvasPanelSlot>(W->Slot))
		{
			At->SetZOrder(2);
		}
	}
	if (UCanvasPanelSlot* At = Cast<UCanvasPanelSlot>(Black->Slot))
	{
		At->SetZOrder(3);
	}
	const float Text = FMath::SmoothStep(0.f, kWordsIn, Time - (Beat == 0 ? 0.5f : 0.05f));
	Words->SetRenderOpacity(Text);
	Name->SetRenderOpacity(Text);
	Middle->SetRenderOpacity(Text);
	const float Turned = FMath::SmoothStep(0.f, kTurn, Seen[Front]);
	Stroke->SetRenderOpacity(Beat == 0 ? (Painted[Front].IsEmpty() ? 0.f : Text) : Painted[Front].IsEmpty() ? 1.f - Turned : Painted[1 - Front].IsEmpty() ? Turned : 1.f);
	const float Dark = Leaving >= 0.f ? FMath::SmoothStep(0.f, kLeave * 0.85f, Leaving) : Beat == 0 ? 1.f - FMath::SmoothStep(0.f, 0.7f, Time) : 0.f;
	Black->SetRenderOpacity(Dark);
}

void USDInkFilm::TakePicture()
{
#if !UE_BUILD_SHIPPING
	// (testing: -sdshots=N, a picture of every Nth frame into -sdshotdir, as the filmed ones do)
	static const int32 Every = [] { int32 N = 0; FParse::Value(FCommandLine::Get(), TEXT("sdshots="), N); return N; }();
	static int32 Frame = 0;
	if (Every > 0 && Frame % Every == 0)
	{
		FString Folder = FPaths::ProjectSavedDir() / TEXT("Shots");
		FParse::Value(FCommandLine::Get(), TEXT("sdshotdir="), Folder);
		if (USDSounds* Sounds = USDSounds::Get(this))
		{
			Sounds->NotePicture(Frame);
		}
		FSDPictures::Take(Folder / FString::Printf(TEXT("f%04d.png"), Frame), true);
	}
	++Frame;
#endif
}

bool USDInkFilm::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (Leaving >= 0.f || Time < 0.15f)   // (one press, one line)
	{
		return true;
	}
	if (Input == ESDMenuInput::Confirm)
	{
		Go(Beat + 1);
	}
	else if (Input == ESDMenuInput::Back)
	{
		Leaving = 0.f;
	}
	return true;
}
