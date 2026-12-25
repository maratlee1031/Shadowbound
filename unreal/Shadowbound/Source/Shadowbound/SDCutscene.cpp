#include "SDCutscene.h"

#include <algorithm>

#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SDBlood.h"
#include "SDControls.h"
#include "SDCutHead.h"
#include "SDDarkSelf.h"
#include "SDFiles.h"
#include "SDGameInstance.h"
#include "SDHudPart.h"
#include "SDLettering.h"
#include "SDPictures.h"
#include "SDPlaceStage.h"
#include "SDShowcaseFighter.h"
#include "SDSounds.h"
#include "SDStain.h"
#include "SDStoryMode.h"
#include "SDTitlePage.h"
#include "UnrealClient.h"

using namespace SDTitleLook;

static const TCHAR* const kSoftEdge = TEXT("/Game/SD/Materials/M_ShadowSoft.M_ShadowSoft");   // (round a shadow that lies on the floor)

// no black model with an edge: cm over which a film's shadow thins out, and how far smoke tears it
static const FVector2f& FilmEdge()
{
	static const FVector2f Look = []
	{
		FVector2f L(5.5f, 4.f);
		FString Text, Wide, Torn;   // (testing: -sdsoft=5.5,4)
		if (FParse::Value(FCommandLine::Get(), TEXT("sdsoft="), Text, false) && Text.Split(TEXT(","), &Wide, &Torn))
		{
			L = FVector2f(FCString::Atof(*Wide), FCString::Atof(*Torn));
		}
		return L;
	}();
	return Look;
}

// ---- what lies over the picture ----

void USDCutsceneWidget::BuildLayout(UCanvasPanel* Root)
{
	Black = AddBox(Root, FLinearColor::Black, FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));
	AddBox(Root, FLinearColor::Black, FVector2D(0.5, 0.0), FVector2D(0.0, kBar), FVector2D(6000.0, 1000.0), FVector2D(0.5, 1.0));
	AddBox(Root, FLinearColor::Black, FVector2D(0.5, 1.0), FVector2D(0.0, -kBar), FVector2D(6000.0, 1000.0), FVector2D(0.5, 0.0));
	Words = AddText(Root, TEXT(""), MenuFont(30, false, 20), kWhite, FVector2D(0.5, 1.0), FVector2D(0.0, -kBar * 0.5));
	Speaker = AddText(Root, TEXT(""), MenuFont(15, false, 320), kGrey, FVector2D(0.5, 1.0), FVector2D(0.0, -kBar * 0.5 - 38.0));
	Waiting = AddText(Root, TEXT("LOADING"), MenuFont(18, false, 300), kGrey, FVector2D(0.5, 1.0), FVector2D(0.0, -kBar * 0.5));
	Hint = AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(1.0, 1.0), FVector2D(-60.0, -kBar * 0.5), FVector2D(1.0, 0.5)),
		TEXT("{B}   SKIP"));
}

void USDCutsceneWidget::SetWords(const FString& Who, const FString& Line, float Shown)
{
	SetText(Words, Line);
	Words->SetRenderOpacity(Shown);
	SetText(Speaker, Who);
	Speaker->SetRenderOpacity(Shown);
}

void USDCutsceneWidget::SetBlack(float Alpha)
{
	Black->SetRenderOpacity(Alpha);
}

void USDCutsceneWidget::SetTitle(const FString& Line, float Shown, float InTime)
{
	Title = Line;
	TitleShown = Shown;
	TitleTime = InTime;
}

void USDCutsceneWidget::SetLoading(bool bLoading)
{
	Waiting->SetRenderOpacity(bLoading ? 1.f : 0.f);
	static const bool bFilmOnly = FParse::Param(FCommandLine::Get(), TEXT("sdfilmonly"));   // (testing: the picture alone)
	Hint->SetRenderOpacity(bLoading || bFilmOnly ? 0.f : 0.7f);
}

void USDCutsceneWidget::SetTask(const FString& Button, const FString& Word, float Filled, bool bRest, bool bAgain)
{
	bTask = !Button.IsEmpty();
	if (bTask)   // (else what was there fades away as it is)
	{
		TaskButton = Button;
		TaskWord = Word;
		TaskFilled = Filled;
		bTaskRest = bRest;
		bTaskAgain = bAgain;
	}
}

void USDCutsceneWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TaskShown = FMath::Clamp(TaskShown + (bTask ? 6.f : -4.f) * InDeltaTime, 0.f, 1.f);
	TaskPress = FMath::Max(0.f, TaskPress - 7.f * InDeltaTime);
	TaskBeat = GetWorld() ? float(FMath::Fmod(kTaskBeats * GetWorld()->GetUnpausedTimeSeconds(), 1.0)) : 0.f;   // (the game's own time: a filmed run's pictures come slower than that)
}

void USDCutsceneWidget::SetCard(const FString& Name, const FString& Role, sd::story::FilmCard::Place Place, float Shown)
{
	CardName = Name;
	CardRole = Role;
	CardPlace = Place;
	CardShown = Shown;
}

void USDCutsceneWidget::DrawCard(const FSDHudCanvas& Canvas) const
{
	using EPlace = sd::story::FilmCard::Place;
	const FLinearColor Pale(0.92f, 0.92f, 0.94f), Dim(0.62f, 0.62f, 0.65f);
	const FVector2D Size = Canvas.Size();
	if (CardPlace == EPlace::Middle)   // a chapter: which one, small, over its name
	{
		const FVector2D Middle(Size.X * 0.5, Size.Y * 0.5);
		Canvas.Text(CardRole, MenuFont(19, false, 460), Middle - FVector2D(0.0, 62.0), Dim, FVector2D(0.5, 0.5));
		Canvas.Text(CardName, MenuFont(58, false, 340), Middle, Pale, FVector2D(0.5, 0.5));
		Canvas.Box(Middle + FVector2D(-60.0 * CardShown, 58.0), FVector2D(120.0 * CardShown, 2.0), Pale.CopyWithNewOpacity(0.5f));
		return;
	}
	const bool bLeft = CardPlace == EPlace::Left;
	const FVector2D Pivot(bLeft ? 0.0 : 1.0, 0.5);
	const FVector2D At(bLeft ? 150.0 : Size.X - 150.0, Size.Y - kBar - 120.0);
	// (a thin line that grows out from the side, the name over it and the rest under it)
	const float Wide = 300.f * CardShown;
	Canvas.ShadowText(CardName, MenuFont(38, false, 260), At - FVector2D(0.0, 30.0), Pale, Pivot, 2.f);
	Canvas.Box(At - FVector2D(bLeft ? 0.0 : Wide, 0.0), FVector2D(Wide, 2.0), Pale.CopyWithNewOpacity(0.55f));
	Canvas.ShadowText(CardRole, MenuFont(20, false, 120), At + FVector2D(0.0, 24.0), Pale.CopyWithNewOpacity(0.85f), Pivot, 2.f);
}

void USDCutsceneWidget::DrawTask(const FSDHudCanvas& Canvas) const
{
	// a wide thin ring round a small button: the ring itself fills as far as it is
	constexpr float kRadius = 96.f, kCap = 50.f;
	const FLinearColor Ink(0.012f, 0.012f, 0.014f), Pale(0.93f, 0.95f, 0.97f);
	const FVector2D Middle(Canvas.Size().X * 0.5, Canvas.Size().Y - kBar - 190.0);
	const float Filled = FMath::Clamp(TaskFilled, 0.f, 1.f);
	const float Radius = kRadius * (1.f + 0.12f * (1.f - TaskShown) - 0.035f * TaskPress);
	Canvas.Circle(Middle, 2.f * Radius, Ink.CopyWithNewOpacity(0.22f));
	Canvas.Ring(Middle, Radius, 0.f, 1.f, 2.f, Pale.CopyWithNewOpacity(bTaskRest ? 0.25f : 0.35f), 1);
	Canvas.Ring(Middle, Radius - 9.f, 0.f, 1.f, 1.f, Pale.CopyWithNewOpacity(0.18f), 1);
	Canvas.Ring(Middle, Radius - 3.f, 0.f, Filled, 12.f, Pale.CopyWithNewOpacity(0.16f), 1);   // (a faint light round it)
	Canvas.Ring(Middle, Radius - 3.f, 0.f, Filled, 6.f, Pale.CopyWithNewOpacity(bTaskRest ? 0.6f : 1.f), 2);
	// every press sends a thin ring out
	if (TaskPress > 0.f)
	{
		Canvas.Ring(Middle, kCap * 0.5f + (Radius - kCap * 0.5f) * (1.f - TaskPress), 0.f, 1.f, 2.f, Pale.CopyWithNewOpacity(0.5f * TaskPress), 2);
	}
	// the button in the middle, light, its name dark on it; one to be left alone is only an outline. One to be pressed again and
	// again grows and shrinks all the time, as fast as a thumb goes
	const float Grown = bTaskAgain ? 1.f + 0.42f * (0.5f - 0.5f * FMath::Cos(UE_TWO_PI * TaskBeat)) : 1.f - 0.1f * TaskPress;
	const FSlateFontInfo Letters = MenuFont(FMath::RoundToInt32((TaskButton.Len() > 2 ? 16.f : 24.f) * Grown), true, 20);
	const float Size = kCap * Grown;
	const float Wide = FMath::Max(Size, float(FSDHudCanvas::Measure(TaskButton, Letters).X) + 26.f);
	const FLinearColor Face = bTaskRest ? Ink.CopyWithNewOpacity(0.8f) : Pale;
	if (Wide > Size)   // (a longer name: a box)
	{
		Canvas.Box(Middle - FVector2D(Wide, Size * 0.8f) * 0.5, FVector2D(Wide, Size * 0.8f), Face, 3);
	}
	else
	{
		Canvas.Circle(Middle, Size, Face, 3);
		if (bTaskRest)
		{
			Canvas.Ring(Middle, Size * 0.5f, 0.f, 1.f, 2.f, Pale.CopyWithNewOpacity(0.6f), 4);
		}
	}
	FSDHudCanvas Over = Canvas;
	Over.Layer += 5;
	Over.Text(TaskButton, Letters, Middle, bTaskRest ? Pale.CopyWithNewOpacity(0.7f) : Ink, FVector2D(0.5, 0.5));
	Over.ShadowText(TaskWord, MenuFont(20, false, 380), FVector2D(Middle.X, Middle.Y + kRadius + 26.0), Pale, FVector2D(0.5, 0.5), 2.f);
}

int32 USDCutsceneWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (CardShown > 0.f && !CardName.IsEmpty())
	{
		DrawCard(FSDHudCanvas{AllottedGeometry, OutDrawElements, Layer + 1, CardShown});
	}
	if (TaskShown > 0.f)
	{
		DrawTask(FSDHudCanvas{AllottedGeometry, OutDrawElements, Layer + 1, TaskShown});
	}
	if (Title.IsEmpty() || TitleShown <= 0.f || !FSDLettering::Get().Has(Title))
	{
		return Layer;
	}
	const FSDHudCanvas C{AllottedGeometry, OutDrawElements, Layer + 1, 1.f};
	const float Tall = float(C.Size().Y) * 0.125f * (1.f + 0.012f * TitleTime);
	FSDLettering::Get().Draw(C, Title, C.Size() * 0.5, Tall, FSDLetterColours::Pale(), TitleShown, 0.42f);
	return Layer + 12;
}

// ---- the film ----

ASDCutscene::ASDCutscene()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

const sd::story::VoiceBook& ASDCutscene::Voices()
{
	static const sd::story::VoiceBook All = []() -> sd::story::VoiceBook
	{
		try
		{
			return sd::story::VoiceBook::parse(FSDFiles::Text(TEXT("voices.json")));
		}
		catch (const std::exception& Error)
		{
			// (the films are still there to read)
			UE_LOG(LogTemp, Error, TEXT("[SD] data/voices.json: %s"), UTF8_TO_TCHAR(Error.what()));
			return {};
		}
	}();
	return All;
}

const std::map<std::string, sd::story::Cutscene>& ASDCutscene::Films()
{
	static const std::map<std::string, sd::story::Cutscene> All = []() -> std::map<std::string, sd::story::Cutscene>
	{
		try
		{
#if !UE_BUILD_SHIPPING
			// (testing: -sdfilms=file, films of another file)
			FString Other, Text;
			if (FParse::Value(FCommandLine::Get(), TEXT("sdfilms="), Other) && FFileHelper::LoadFileToString(Text, *Other))
			{
				return sd::story::Cutscene::parseAll(TCHAR_TO_UTF8(*Text), &Voices());
			}
#endif
			return sd::story::Cutscene::parseAll(FSDFiles::Text(TEXT("cutscenes.json")), &Voices());
		}
		catch (const std::exception& Error)
		{
			UE_LOG(LogTemp, Error, TEXT("[SD] data/cutscenes.json: %s"), UTF8_TO_TCHAR(Error.what()));
			return {};
		}
	}();
	return All;
}

TArray<FString> ASDCutscene::Names()
{
	TArray<FString> All;
	for (const auto& [Name, Film] : Films())
	{
		All.Add(UTF8_TO_TCHAR(Name.c_str()));
	}
	return All;
}

void ASDCutscene::WantAll(FSDPreload& Into, const FString& Name, const TArray<FSDCharacterInfo>& Roster)
{
	const auto Found = Films().find(TCHAR_TO_UTF8(*Name));
	if (Found == Films().end())
	{
		return;
	}
	const auto WantThings = [&Into](const std::vector<sd::story::FilmThing>& Those)
	{
		for (const sd::story::FilmThing& T : Those)
		{
			Into.Want(UTF8_TO_TCHAR(T.mesh.c_str()));
			if (!T.look.empty())
			{
				Into.Want(UTF8_TO_TCHAR(T.look.c_str()));
			}
		}
	};
	WantThings(Found->second.things());
	for (const sd::story::FilmShot& S : Found->second.shots())
	{
		WantThings(S.things);
		for (const sd::story::FilmLine& Line : S.lines)
		{
			if (const sd::story::VoiceLine* Voice = Voices().line(Line.voice))
			{
				Into.Want(UTF8_TO_TCHAR(Voice->file.c_str()));
			}
		}
		for (const sd::story::FilmActor& A : S.cast)
		{
			const FSDCharacterInfo* Who = Roster.FindByPredicate([&A](const FSDCharacterInfo& C) { return C.Id == UTF8_TO_TCHAR(A.who.c_str()); });
			if (A.headCut >= 0.0)
			{
				ASDBlood::WantAll(Into);
			}
			if (!Who)
			{
				continue;
			}
			for (const FString& Path : {Who->MeshPath, Who->ModelPath, Who->RetargeterPath})
			{
				Into.Want(Path);
			}
			for (const FSDPropInfo& P : Who->Props)
			{
				Into.Want(P.MeshPath);
			}
			for (const std::string& Each : {A.clip, A.thenClip})
			{
				for (const FString& Clip : ASDShowcaseFighter::ClipsOf(*Who, UTF8_TO_TCHAR(Each.c_str())))
				{
					Into.Want(Clip);
				}
			}
		}
	}
}

ASDCutscene* ASDCutscene::Play(UWorld* World, const FString& Name, const FVector& InCentre, ACameraActor* InCamera, float InExposure, float InLampStrength)
{
	const auto Found = Films().find(TCHAR_TO_UTF8(*Name));
	USDGameInstance* GI = USDGameInstance::Get(World);
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (Found == Films().end() || !GI || !PC || !InCamera)
	{
		return nullptr;
	}
	ASDCutscene* It = World->SpawnActor<ASDCutscene>();
	It->Film = &Found->second;
	It->Centre = InCentre;
	It->Camera = InCamera;
	It->Exposure = InExposure;
	It->LampStrength = InLampStrength;
	It->Roster = GI->GetRoster();
	for (FSDFaceLight(&Pair)[2] : It->Lights)
	{
		Pair[0].Make(It, 1);
		Pair[1].Make(It, 1);
	}
	It->MakeLamps();
	It->Over = CreateWidget<USDCutsceneWidget>(PC, USDCutsceneWidget::StaticClass());
	It->Over->BuildNow();
	It->Over->AddToViewport(50);
	It->Over->SetLoading(true);
	FParse::Value(FCommandLine::Get(), TEXT("sdfilmfrom="), It->Time);   // (testing: from this second on)
	WantAll(It->Preload, Name, It->Roster);
	It->Preload.Start([It] { It->MakeCast(); }, [It] { It->HideCast(); });
	return It;
}

void ASDCutscene::MakeLamps()
{
	for (int32 i = 0; i < kLamps * 2; ++i)
	{
		const bool bOnCast = i % 2 == 1;
		USpotLightComponent* L = NewObject<USpotLightComponent>(this);
		L->SetupAttachment(GetRootComponent());
		L->SetUsingAbsoluteLocation(true);
		L->SetUsingAbsoluteRotation(true);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetSourceRadius(3.f);
		L->SetAttenuationRadius(1600.f);
		// (one for the floor, one for the cast: what somebody throws on the floor is a body of its own, which may get up)
		L->SetCastShadows(bOnCast);
		L->SetVolumetricScatteringIntensity(0.f);
		L->SetLightingChannels(!bOnCast, bOnCast, false);
		L->SetLightColor(FLinearColor(1.f, 0.9f, 0.76f));
		L->RegisterComponent();
		AddInstanceComponent(L);
		Lamps.Add(L);
	}
}

UStaticMeshComponent* ASDCutscene::Put(const sd::story::FilmThing& Thing)
{
	const FString Path = UTF8_TO_TCHAR(Thing.mesh.c_str());
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
	if (!Mesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] film: there is no %s"), *Path);
		return nullptr;
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetWorldTransform(FTransform(FRotator(Thing.pitch, Thing.yaw, Thing.roll), Centre + FVector(Thing.x, Thing.y, Thing.z), FVector(Thing.scale)));
	C->SetLightingChannels(true, true, false);   // (by the stage's lamps and by the lights on the cast)
	C->SetForcedLodModel(1);
	if (UMaterialInterface* Look = Thing.look.empty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, UTF8_TO_TCHAR(Thing.look.c_str())))
	{
		C->SetMaterial(0, UMaterialInstanceDynamic::Create(Look, C));
		C->SetCastShadow(false);
	}
	C->RegisterComponent();
	return C;
}

void ASDCutscene::MakeCast()
{
	for (const sd::story::FilmThing& T : Film->things())
	{
		Put(T);
	}
	for (const sd::story::FilmShot& S : Film->shots())
	{
		for (const sd::story::FilmThing& T : S.things)
		{
			if (UStaticMeshComponent* C = Put(T))
			{
				Things.Add(C);
				ThingsShot.Add(First.Num());
			}
		}
		First.Add(Cast.Num());
		for (const sd::story::FilmActor& A : S.cast)
		{
			const FSDCharacterInfo* Who = Roster.FindByPredicate([&A](const FSDCharacterInfo& C) { return C.Id == UTF8_TO_TCHAR(A.who.c_str()); });
			ASDShowcaseFighter* Body = GetWorld()->SpawnActor<ASDShowcaseFighter>(Centre + FVector(A.x, A.y, A.z), FRotator::ZeroRotator);
			FSDCharacterInfo Info = Who ? *Who : Roster[0];
			for (const std::string& Word : A.without)
			{
				Info.Props.RemoveAll([&Word](const FSDPropInfo& P) { return P.MeshPath.Contains(UTF8_TO_TCHAR(Word.c_str())); });
			}
			Body->SetCharacter(Info, FLinearColor(0.35f, 0.35f, 0.36f), true);
			if (A.sheathed)
			{
				Body->PutAway();
			}
			Body->LetSpeak();
			Body->SetLitBy(false, A.lit, !A.lit);   // (the second channel: nobody's light)
			if (A.shadow && A.lying.empty())
			{
				Body->BecomeDarkSelf();
				if (USDDarkSelf* Dark = Body->FindComponentByClass<USDDarkSelf>())
				{
					Dark->InLight(float(A.form));
				}
			}
			else if (A.shadow)
			{
				Body->TurnIntoShadow();
				if (!A.lit)
				{
					Body->DimShadow();
				}
			}
			if (!A.lying.empty())   // (drawn once behind the opening's black, as everybody is)
			{
				Body->LieAsShadow(Centre + FVector(A.x, A.y, A.z), FVector2D(0.0, 1.0), 1.f, 0.5f);
			}
			// (Shura's arm: as much of it as the story has made black by now)
			const USDStoryMode* Solo = A.stained == 1 && A.who == "oni" ? USDStoryMode::Get(this) : nullptr;
			FSDStain::Put(Body->Shown(), Solo && Solo->IsOn() ? Solo->Marks() : A.stained);
			Body->WantSharp(float(Film->seconds()) + 15.f);
			Cast.Add(Body);
		}
	}
	First.Add(Cast.Num());
	bMade = true;
}

void ASDCutscene::Hold()
{
	bHeld = true;
	Over->SetVisibility(ESlateVisibility::Collapsed);
}

void ASDCutscene::Go()
{
	bHeld = false;
	Over->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (bMade && bWarming)   // (behind the black it opens with, as ever)
	{
		for (ASDShowcaseFighter* A : Cast)
		{
			A->SetActorHiddenInGame(false);
		}
	}
}

FString ASDCutscene::VoiceFile(const FString& Line)
{
	const sd::story::VoiceLine* Voice = Voices().line(TCHAR_TO_UTF8(*Line));
	return Voice ? FString(UTF8_TO_TCHAR(Voice->file.c_str())) : FString();
}

void ASDCutscene::HideCast()
{
	for (ASDShowcaseFighter* A : Cast)
	{
		A->SetActorHiddenInGame(true);
	}
	for (UStaticMeshComponent* C : Things)
	{
		C->SetVisibility(false);
	}
}

ASDShowcaseFighter* ASDCutscene::Actor(int32 InShot) const
{
	return Cast.IsValidIndex(First[Shot] + InShot) ? Cast[First[Shot] + InShot].Get() : nullptr;
}

FVector ASDCutscene::HeadOf(int32 InShot) const
{
	const ASDShowcaseFighter* A = Actor(InShot);
	return A ? A->HeadLocation() : Centre + FVector(0.0, 0.0, 160.0);
}

void ASDCutscene::Begin(int32 To)
{
	if (bWarming && !Film->shots()[To].black)
	{
		bWarming = false;
		HideCast();
	}
	EndCut();
	if (Shot >= 0)
	{
		for (int32 i = First[Shot]; i < First[Shot + 1]; ++i)
		{
			Cast[i]->SetActorHiddenInGame(true);
		}
	}
	for (int32 i = 0; i < HeadsAt.Num(); ++i)
	{
		UE_LOG(LogTemp, Log, TEXT("[SD] film: shot %d head %d across %.2f..%.2f down %.2f..%.2f"), Shot, i, HeadsAt[i].Min.X, HeadsAt[i].Max.X, HeadsAt[i].Min.Y, HeadsAt[i].Max.Y);
	}
	HeadsAt.Reset();
	Shot = To;
	Heard = 0;
	for (int32 i = 0; i < Things.Num(); ++i)
	{
		Things[i]->SetVisibility(bWarming || ThingsShot[i] == Shot);
	}
	const sd::story::FilmShot& S = Film->shots()[Shot];
	for (int32 i = 0; i < int32(S.cast.size()); ++i)
	{
		const sd::story::FilmActor& A = S.cast[i];
		ASDShowcaseFighter* Body = Actor(i);
		Body->SetActorHiddenInGame(false);
		Body->SetActorRotation(FRotator(0.0, A.byBody ? A.turn - 90.0 : A.turn, 0.0));   // (its model looks along its own +Y)
		float Pace = float(A.speed);
		if (A.clip.empty())
		{
			Body->SetSpeed(Pace);
			Body->PlayIdle();
		}
		else
		{
			const FString Clip = UTF8_TO_TCHAR(A.clip.c_str());
			// (a walk: its feet as fast as it goes)
			if (const double Own = A.loop && A.moves ? Body->ClipPace(Clip) : 0.0; Own > 1.0)
			{
				Pace = float(FVector2D::Distance(FVector2D(A.x, A.y), FVector2D(A.toX, A.toY)) / (S.seconds - A.moveFrom) / Own);
			}
			Body->SetSpeed(Pace);
			Body->PlayClip(Clip, float(A.from), A.loop);
			if (const double Length = Body->ClipLength(Clip); !A.loop && A.byBody && A.from + S.seconds * Pace > Length)
			{
				UE_LOG(LogTemp, Warning, TEXT("[SD] film: shot %d outlasts %s (%.2f of %.2f seconds)"), Shot, *Clip, A.from + S.seconds * Pace, Length);
			}
		}
		Body->PoseByAngles(float(A.byAngles(0.0)));
		// turned till its face, not its body, looks that way: a stance stands side-on
		Body->PoseNow();
		if (const FVector Face = Body->FaceFacing(); !A.byBody && !Face.IsNearlyZero())
		{
			Body->AddActorWorldRotation(FRotator(0.0, FMath::FindDeltaAngleDegrees(Face.Rotation().Yaw, A.turn), 0.0));
		}
		Body->SettleCloth();
		for (FSDFaceLight& L : Lights[i])
		{
			L.SetFighter(UTF8_TO_TCHAR(A.who.c_str()));
		}
	}
	Task = sd::story::FilmTaskRun(S.task, S.seconds);
	bTaskHeld = true;   // (what is still down from before is no press)
	Over->EndTask();
	const bool bLies = std::any_of(S.cast.begin(), S.cast.end(), [](const sd::story::FilmActor& A) { return !A.lying.empty(); });
	FPostProcessSettings& P = Camera->GetCameraComponent()->PostProcessSettings;
	P.WeightedBlendables.Array.Reset();
	if (bLies || bWarming)
	{
		UMaterialInterface* Soft = SoftEdge ? nullptr : LoadObject<UMaterialInterface>(nullptr, kSoftEdge);
		SoftEdge = Soft ? UMaterialInstanceDynamic::Create(Soft, this) : SoftEdge.Get();
		if (SoftEdge)
		{
			SoftEdge->SetScalarParameterValue(TEXT("Film"), FilmEdge().Y);
			P.AddBlendable(SoftEdge, 1.f);
		}
	}
	Lived = 0.f;
	Act(0.f);
	if (Blood && std::none_of(S.cast.begin(), S.cast.end(), [](const sd::story::FilmActor& A) { return A.headCut >= 0.0; }))
	{
		Blood->Clear();
	}
	Stage(0.f);
	Anchor = S.camera.lookWho >= 0 ? HeadOf(S.camera.lookWho) : Centre;
	bFollows = false;
	Sharp = 0.f;
	UE_LOG(LogTemp, Log, TEXT("[SD] film: shot %d"), Shot);
}

void ASDCutscene::Act(float Into)
{
	const sd::story::FilmShot& S = Film->shots()[Shot];
	for (int32 i = 0; i < int32(S.cast.size()); ++i)
	{
		if (const sd::story::FilmActor& A = S.cast[i]; !A.beats.empty() && !A.clip.empty())
		{
			Actor(i)->HoldPose(UTF8_TO_TCHAR(A.clipNow(Into).c_str()), float(A.clipAt(Into)));
		}
	}
}

void ASDCutscene::Cut(float Into, float DeltaSeconds)
{
	const sd::story::FilmShot& S = Film->shots()[Shot];
	Heads.SetNum(int32(S.cast.size()));
	for (int32 i = 0; i < Heads.Num(); ++i)
	{
		const sd::story::FilmActor& A = S.cast[i];
		if (A.headCut < 0.0 || Into < A.headCut)
		{
			continue;
		}
		USkeletalMeshComponent* Body = Actor(i)->Shown();
		const double Facing = FMath::Cos(FMath::DegreesToRadians(A.turn)) >= 0.0 ? 1.0 : -1.0;
		const double ToUs = Camera->GetActorLocation().Y < Actor(i)->GetActorLocation().Y ? -1.0 : 1.0;
		if (!Blood)
		{
			Blood = GetWorld()->SpawnActor<ASDBlood>();
		}
		const FVector Neck = Body->GetBoneLocation(TEXT("head"));
		const FTransform Joint = Body->GetSocketTransform(TEXT("neck_01"));
		if (!Heads[i].IsValid())
		{
			Heads[i] = ASDCutHead::Cut(*Body, Facing);
			if (!Heads[i].IsValid())
			{
				continue;
			}
			if (A.headFalls >= 0.0)   // (a flat sheet along the blade's way, then a little running from the cut: the head is still on)
			{
				if (A.headCut > 0.0)   // (0: it was cut in the shot before)
				{
					Blood->Splash(Neck, FVector(-Facing, 0.25, 0.12), 520.0, 0.16, 26, FVector(0.0, 5.0, 0.0));
				}
				Blood->Pour(Body, TEXT("neck_01"), Joint.InverseTransformPosition(Neck), FVector(Facing * 0.5, 0.6, 0.0), 35.0, 0.6, FMath::Clamp(A.headFalls - A.headCut, 0.05, 1.0), 26.0);
			}
			else   // (it has been lying there since the shot before)
			{
				Heads[i]->Fall(ToUs);
				for (double Gone = 0.0; Gone < -A.headFalls; Gone += 1.0 / 60.0)
				{
					Heads[i]->Advance(1.0 / 60.0);
				}
			}
		}
		if (Into >= A.headFalls && !Heads[i]->IsFalling())
		{
			Heads[i]->Fall(ToUs);
			const FVector Open = FMath::Lerp(Joint.GetLocation(), Neck, 0.6);
			Blood->Pour(Body, TEXT("neck_01"), Joint.InverseTransformPosition(Open), FVector(Facing * 0.12, 0.12, 1.0), 300.0, 0.13, 1.2, 170.0, 2.6);
		}
		Heads[i]->Advance(DeltaSeconds);
	}
	if (Blood)
	{
		Blood->Advance(DeltaSeconds);
	}
}

void ASDCutscene::EndCut()
{
	for (const TWeakObjectPtr<ASDCutHead>& Head : Heads)
	{
		if (Head.IsValid())
		{
			Head->PutBack();
		}
	}
	Heads.Reset();
}

void ASDCutscene::Stage(float Into)
{
	const sd::story::FilmShot& S = Film->shots()[Shot];
	const FVector Eye = Camera->GetActorLocation();
	const float Shown = FMath::Max(float(S.stage), 0.05f);   // (the picture is darkened as a whole)
	const float Out = LampStrength / Shown;   // for lights and the haze; a shadow's shape and its eyes take the place's own exposure out by themselves
	for (int32 i = 0, n = 0; i < Things.Num(); ++i)
	{
		if (ThingsShot[i] == Shot)
		{
			const sd::story::FilmThing& T = S.things[n++];
			if (!T.path.empty())
			{
				const sd::story::FilmThingAt P = T.at(Into);
				Things[i]->SetWorldLocationAndRotation(Centre + FVector(P.x, P.y, P.z), FRotator(P.pitch, P.yaw, P.roll));
			}
			if (UMaterialInstanceDynamic* Look = T.look.empty() ? nullptr : ::Cast<UMaterialInstanceDynamic>(Things[i]->GetMaterial(0)))
			{
				Look->SetScalarParameterValue(TEXT("Glow"), float(FMath::Lerp(T.glow, T.glowTo, FMath::SmoothStep(0.0, S.seconds, double(Into)))) * Out);
			}
		}
	}
	const auto Point = [this](const sd::story::FilmPoint& At) { return Centre + FVector(At.x, At.y, At.z); };
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		const bool bHangs = i / 2 < int32(S.lamps.size());
		Lamps[i]->SetIntensity(0.f);
		if (bHangs)
		{
			const sd::story::FilmLamp& L = S.lamps[i / 2];
			Lamps[i]->SetWorldLocationAndRotation(Point(L.at), (Point(L.to) - Point(L.at)).Rotation());
			Lamps[i]->SetInnerConeAngle(float(L.cone) * 0.72f);
			Lamps[i]->SetOuterConeAngle(float(L.cone));
			Lamps[i]->SetIntensity(float(L.power * (i % 2 == 1 ? L.onCast : 1.0)) * Out);
			Lamps[i]->SetVolumetricScatteringIntensity(i % 2 == 0 ? float(L.beam) : 0.f);
		}
	}
	for (int32 i = 0; i < kMost; ++i)
	{
		ASDShowcaseFighter* Body = i < int32(S.cast.size()) ? Actor(i) : nullptr;
		if (!Body)
		{
			Lights[i][0].SetStrength(0.f, 0.f);
			Lights[i][1].SetStrength(0.f, 0.f);
			continue;
		}
		const sd::story::FilmActor& A = S.cast[i];
		FVector At(A.x, A.y, A.z);
		if (A.moves)
		{
			const float U = FMath::Clamp(float((Into - A.moveFrom) / (S.seconds - A.moveFrom)), 0.f, 1.f);
			At = FMath::Lerp(At, FVector(A.toX, A.toY, A.z), double(A.loop ? U : FMath::InterpEaseInOut(0.f, 1.f, U, 2.f)));
		}
		Body->SetActorLocation(Centre + At);
		Body->PoseByAngles(float(A.byAngles(Into)));
		// (one that gets up opens its eyes when it stands, not before)
		if (A.eyes && (A.lying.empty() || A.lyingAt(Into).rise > 0.96))
		{
			Body->Breathe(Shown);
		}
		if (!A.lying.empty())
		{
			const sd::story::FilmLying L = A.lyingAt(Into);
			const FVector2D Away = S.lamps.empty() ? FVector2D(1.0, 0.0) : FVector2D(Centre + At - Point(S.lamps[0].at)).GetSafeNormal();
			Body->LieAsShadow(Centre + At, Away, float(L.length), float(L.rise));
			if (SoftEdge)
			{
				SoftEdge->SetVectorParameterValue(TEXT("Body"), FLinearColor(Body->Shown()->Bounds.Origin));
				SoftEdge->SetScalarParameterValue(TEXT("Form"), float(A.form) / Shown * FMath::SmoothStep(0.15f, 0.7f, float(L.rise)));
			}
		}
		// the light from the side the face is turned to, so the half towards us is the dark one; the others from behind
		const FVector Head = Body->HeadLocation();
		const double ToUs = (Eye - Head).Rotation().Yaw;
		const double Side = FMath::FindDeltaAngleDegrees(ToUs, A.turn) > 0.0 ? 1.0 : -1.0;
		Lights[i][0].Aim(Head, ToUs, Side);
		const float Reach = A.lit ? Out : 0.f;
		Lights[i][0].SetStrength(float(S.key) * Reach, float(S.rim) * Reach);
		Lights[i][1].Aim(Head, ToUs, -Side);
		Lights[i][1].SetStrength(0.f, float(S.rim) * Reach * 0.6f);
	}
}

FVector ASDCutscene::Followed(const sd::story::FilmCamera& C) const
{
	if (C.follow != "both")
	{
		return Actor(C.lookWho)->Shown()->GetBoneLocation(UTF8_TO_TCHAR(C.follow.c_str()));
	}
	FBox Two(ForceInit);
	for (int32 i = 0; i < 2; ++i)
	{
		Two += Actor(i)->Shown()->GetBoneLocation(TEXT("head"));
		Two += Actor(i)->Shown()->GetBoneLocation(TEXT("pelvis"));
	}
	return Two.GetCenter();
}

void ASDCutscene::Look(float Into, float DeltaSeconds)
{
	const sd::story::FilmShot& S = Film->shots()[Shot];
	const sd::story::FilmCamera& C = S.camera;
	double U = FMath::Clamp(Into / S.seconds, 0.0, 1.0);
	if (C.moveFrom >= 0.0)
	{
		U = FMath::SmoothStep(C.moveFrom, S.seconds, double(Into));
	}
	// (one just come on may not sit yet when the shot begins, the King's armour least of all: the camera is on the head there is)
	if (C.lookWho >= 0 && Into < 0.1f && FVector::Dist(HeadOf(C.lookWho), Anchor) > 15.0)
	{
		Anchor = HeadOf(C.lookWho);
	}
	if (!C.follow.empty())
	{
		// (there at once as the shot begins: the bones are where the shot has them only now)
		const FVector Goes = Followed(C);
		Anchor = bFollows && Into >= 0.05f ? FMath::VInterpTo(Anchor, Goes, DeltaSeconds, kFollow) : Goes;
		bFollows = true;
	}
	const auto Between = [this, U](const sd::story::FilmPoint& A, const sd::story::FilmPoint& B)
	{
		return Anchor + FMath::Lerp(FVector(A.x, A.y, A.z), FVector(B.x, B.y, B.z), U);
	};
	const FVector At = Between(C.from, C.to);
	const FVector To = Between(C.look, C.lookTo);
	Camera->SetActorLocationAndRotation(At, FRotator((To - At).Rotation().Pitch, (To - At).Rotation().Yaw, C.roll));
	UCameraComponent* Lens = Camera->GetCameraComponent();
	Lens->SetFieldOfView(float(C.fov));
#if !UE_BUILD_SHIPPING
	CheckFrame(float(C.fov));
#endif

	// sharp on a face, or over from one to the other
	const FVector Ahead = Camera->GetActorForwardVector();
	double Want = C.onPoint ? FVector::DotProduct(Centre + FVector(C.focusOn.x, C.focusOn.y, C.focusOn.z) - At, Ahead)
		: FVector::DotProduct(HeadOf(C.focusWho) - At, Ahead) - 9.0;   // (the face, a little before the head's bone)
	if (C.focusTo >= 0)
	{
		const double Other = FVector::DotProduct(HeadOf(C.focusTo) - At, Ahead) - 9.0;
		Want = FMath::Lerp(Want, Other, double(FMath::SmoothStep(0.f, kRack, float(Into - C.focusAt))));
	}
	Sharp = Sharp <= 0.f ? float(Want) : FMath::FInterpTo(Sharp, float(Want), DeltaSeconds, 10.f);
	// a shadow the lens is sharp on has no blur of the lens at its outline: it thins out by itself, and over a wider piece
	for (int32 i = 0; SoftEdge && i < FMath::Min(kMost, int32(S.cast.size())); ++i)
	{
		if (!S.cast[i].lying.empty())
		{
			const float Off = float(FMath::Abs(FVector::DotProduct(HeadOf(i) - At, Ahead) - 9.0 - Sharp)) / FMath::Max(Sharp, 10.f);
			const float Keen = 1.f - FMath::SmoothStep(0.05f, 0.25f, Off);
			SoftEdge->SetScalarParameterValue(TEXT("Keen"), Keen);
			SoftEdge->SetScalarParameterValue(TEXT("Wide"), FilmEdge().X * (1.f + 0.5f * Keen));
		}
	}
	const float Stop = kStop / FMath::Max(float(C.blur), 0.1f);
	FPostProcessSettings& P = Lens->PostProcessSettings;
	P.bOverride_DepthOfFieldFocalDistance = P.bOverride_DepthOfFieldFstop = P.bOverride_DepthOfFieldMinFstop = P.bOverride_DepthOfFieldSensorWidth = true;
	P.DepthOfFieldFocalDistance = FMath::Max(Sharp, 10.f);
	P.DepthOfFieldFstop = P.DepthOfFieldMinFstop = Stop;
	P.DepthOfFieldSensorWidth = kSensor;
	// (a lens opened wider lets more light in: taken out again)
	const float Lit = float(S.stage) * FMath::Square(Stop / Exposure);
	P.bOverride_SceneColorTint = true;
	P.SceneColorTint = FLinearColor(Lit, Lit, Lit);
	for (ASDShowcaseFighter* Body : Cast)
	{
		if (USDDarkSelf* Dark = Body->IsHidden() ? nullptr : Body->FindComponentByClass<USDDarkSelf>())
		{
			Dark->UnderTint(Lit);
		}
	}
	// (the colours held back, the lamps without a haze round them)
	P.bOverride_ColorSaturation = P.bOverride_BloomIntensity = true;
	P.ColorSaturation = FVector4(1.f, 1.f, 1.f, 0.72f);
	P.BloomIntensity = 0.1f;
	Lens->PostProcessBlendWeight = 1.f;
}

void ASDCutscene::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDone || !Film)
	{
		return;
	}
	Preload.Advance();
	if (!Preload.IsReady())
	{
		return;
	}
	if (!bMade)   // (a filmed run draws nothing ahead: FSDPreload::Start)
	{
		// The very first pictures of a model may be a plain grey one: let them be behind the black the film opens with
		MakeCast();
		bWarming = Film->shots()[0].black;
		if (!bWarming || bHeld)
		{
			HideCast();
		}
	}
	if (bHeld)
	{
		return;
	}
	if (Shot >= 0 && !Task.done())
	{
		Work(DeltaSeconds);
	}
	else if (Shot >= 0)
	{
		Time += DeltaSeconds;
	}
	else
	{
		Over->SetLoading(false);
		FSDPlaceMap::TakeSky(GetWorld());
		if (USDSounds* Sounds = USDSounds::Get(this))
		{
			Sounds->Music(UTF8_TO_TCHAR(Film->music().c_str()));
		}
	}
	const sd::story::Cutscene::Moment Now = Film->at(Time);
	if (Now.shot < 0)
	{
		bDone = true;
		return;
	}
	if (Now.shot != Shot)
	{
		Begin(Now.shot);
		if (!Film->shots()[Shot].black)
		{
			Look(float(Now.into), 0.f);   // (the lights are set by where the camera is)
		}
	}
	const sd::story::FilmShot& S = Film->shots()[Shot];
	const float Into = float(Now.into);
	const sd::story::Cutscene::Saying Said = Film->sayingAt(Time);
	Speak(Said);
	if (USDSounds* Sounds = USDSounds::Get(this))
	{
		const bool bSpoken = Time - SaidFrom < Speech.seconds();
		Sounds->Air(UTF8_TO_TCHAR(Film->air().c_str()), float(S.music));
		Sounds->Duck(float(S.music) * (bSpoken ? kStepBack : 1.f), bSpoken ? kStepFade : kMusicFade);
	}
	Lived = Task.done() ? Into : Lived + DeltaSeconds;
	Act(Lived);
	Cut(Into, DeltaSeconds);
	Stage(Into);
	if (!S.black)
	{
		Look(Into, DeltaSeconds);
	}
	for (; Heard < int32(S.sounds.size()) && S.sounds[Heard].at <= Into; ++Heard)
	{
		USDSounds::Play(this, UTF8_TO_TCHAR(S.sounds[Heard].name.c_str()));
	}
	Over->SetWords(UTF8_TO_TCHAR(Said.who.c_str()), UTF8_TO_TCHAR(Said.words.c_str()), float(Said.shown));
	Blink = FMath::Max(0.f, Blink - 3.f * DeltaSeconds);
	Over->SetBlack(FMath::Max(float(Film->blackAt(Time)), Blink));
	Over->SetCard(UTF8_TO_TCHAR(S.card.name.c_str()), UTF8_TO_TCHAR(S.card.role.c_str()), S.card.place, float(S.card.shown(Into, S.seconds)));
	const float Left = float(S.seconds) - Into;
	Over->SetTitle(UTF8_TO_TCHAR(S.title.c_str()), FMath::Min(FMath::SmoothStep(0.f, 0.5f, Into), FMath::SmoothStep(0.f, 0.6f, Left)), Into);
#if !UE_BUILD_SHIPPING
	TakePictures();
#endif
}

// an action by its name in data/cutscenes.json
static ESDAction ActionOf(const std::string& Name)
{
	static const std::map<std::string, ESDAction> All = {{"front_punch", ESDAction::FrontPunch}, {"back_punch", ESDAction::BackPunch},
		{"front_kick", ESDAction::FrontKick}, {"back_kick", ESDAction::BackKick}, {"block", ESDAction::Block}, {"throw", ESDAction::Throw},
		{"boost", ESDAction::Boost}, {"up", ESDAction::Up}, {"down", ESDAction::Down}, {"left", ESDAction::Left}, {"right", ESDAction::Right}};
	const auto It = All.find(Name);
	return It == All.end() ? ESDAction::FrontPunch : It->second;
}

static bool IsDown(ESDAction Action)
{
	const sd::fight::FrameInput In = FSDControls::Get().Fight(0);
	switch (Action)
	{
	case ESDAction::Up: return In.y > 0;
	case ESDAction::Down: return In.y < 0;
	case ESDAction::Left: return In.x < 0;
	case ESDAction::Right: return In.x > 0;
	default: return (In.held & FSDBindings::BitOf(Action)) != 0;
	}
}

void ASDCutscene::Work(float DeltaSeconds)
{
	using EKind = sd::story::FilmTask::Kind;
	const sd::story::FilmShot& S = Film->shots()[Shot];
	const ESDAction Action = ActionOf(S.task.button);
	const double From = Film->beginOf(Shot);
	const bool bHeldNow = IsDown(Action);
#if !UE_BUILD_SHIPPING
	// (testing: -sdtasks=play does it as a player would; -sdtasks=show lets the shot run as long as it is, the button over it)
	static const FString Test = [] { FString T; FParse::Value(FCommandLine::Get(), TEXT("sdtasks="), T); return T; }();
	static int32 Tick = 0;
	if (Test == TEXT("show"))
	{
		Time += DeltaSeconds;
		const float Part = FMath::Clamp(float((Time - From) / S.seconds), 0.f, 1.f);
		const bool bAsks = S.task.kind != EKind::Moment || (Part >= S.task.from && Part < S.task.until);
		Over->SetTask(bAsks && Part < 1.f ? FSDControls::Get().Label(0, Action) : FString(), UTF8_TO_TCHAR(S.task.word.c_str()), Part, S.task.kind == EKind::LetGo, S.task.kind == EKind::Mash);
		Task = Part < 1.f ? Task : sd::story::FilmTaskRun();
		return;
	}
	if (APlayerController* Player = Test == TEXT("play") ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		// (the very key is pressed, so that all the way from the keyboard to the picture is gone through)
		const bool bWant = S.task.kind == EKind::Mash ? ++Tick % 8 < 3 : S.task.kind == EKind::Moment ? Task.asks() : S.task.kind == EKind::Hold;
		if (bWant != bHeldNow)
		{
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(FSDBindings::Get().Key(0, Action), bWant ? IE_Pressed : IE_Released, bWant ? 1.f : 0.f));
		}
	}
#endif
	const bool bPressed = bHeldNow && !bTaskHeld;
	bTaskHeld = bHeldNow;
	const int32 Missed = Task.misses();
	if (bPressed && Task.asks())
	{
		Over->PressTask();
		FSDControls::Get().Rumble(0, 0.25f, 0.08f);
	}
	Task.update(DeltaSeconds, bPressed, bHeldNow);
	if (Task.misses() > Missed)
	{
		Blink = 1.f;
		Heard = 0;
	}
	Time = From + (Task.done() ? S.seconds : FMath::Min(Task.share() * S.seconds, S.seconds - 0.001));
	for (int32 i = 0; i < int32(S.cast.size()); ++i)   // (what they do goes as the film goes, back too)
	{
		if (const sd::story::FilmActor& A = S.cast[i]; !A.clip.empty() && !A.loop && A.beats.empty())
		{
			Actor(i)->HoldPose(UTF8_TO_TCHAR(A.clip.c_str()), float(A.from + (Time - From) * A.speed));
		}
	}
	const FString Name = !FSDControls::Get().OnKeyboard(0) && Action >= ESDAction::Up ? FString(FSDBindings::NameOf(Action)).ToUpper() : FSDControls::Get().Label(0, Action);
	Over->SetTask(Task.asks() ? Name : FString(), UTF8_TO_TCHAR(S.task.word.c_str()), float(Task.filled()), S.task.kind == EKind::LetGo, S.task.kind == EKind::Mash);
}

void ASDCutscene::Speak(const sd::story::Cutscene::Saying& Said)
{
	const sd::story::VoiceLine* Voice = Voices().line(Said.voice);
	if (Voice && Said.from != SaidFrom)
	{
		SaidFrom = Said.from;
		Speech = sd::story::Speech(*Voice);
		if (USDSounds* Sounds = USDSounds::Get(this); Sounds && Time - Said.from < 0.3)   // (testing begins anywhere: not from the middle of a line)
		{
			Sounds->Say(UTF8_TO_TCHAR(Voice->file.c_str()));
		}
	}
	const std::vector<sd::story::FilmActor>& There = Film->shots()[Shot].cast;
	for (int32 i = 0; i < int32(There.size()); ++i)
	{
		const bool bSpeaks = Voice && !Said.speaker.empty() && There[i].who == Said.speaker && !There[i].shadow;
		Actor(i)->SetFace(bSpeaks ? Speech.at(Time - SaidFrom) : sd::story::Speech::Face());
	}
}

void ASDCutscene::CheckFrame(float Fov)
{
	const int32 People = int32(Film->shots()[Shot].cast.size());
	static const int32 Bodies = [] { int32 N = 0; return FParse::Value(FCommandLine::Get(), TEXT("sdbodies="), N) ? N : FParse::Param(FCommandLine::Get(), TEXT("sdbodies")) ? 30 : 0; }();   // (where the models' own bones are, every so many pictures)
	for (int32 i = 0; Bodies > 0 && Frame % Bodies == 0 && i < People; ++i)
	{
		const USkeletalMeshComponent* Seen = Actor(i)->Shown();
		FString Line;
		for (const TCHAR* Bone : {TEXT("pelvis"), TEXT("spine_03"), TEXT("head"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r")})
		{
			const FVector At = Seen->GetBoneLocation(Bone) - Actor(i)->GetActorLocation();
			Line += FString::Printf(TEXT(" %s %.1f %.1f %.1f"), Bone, At.X, At.Y, At.Z);
		}
		UE_LOG(LogTemp, Log, TEXT("[SD] body %d %d %d%s"), Shot, i, Frame, *Line);
	}
	HeadsAt.SetNum(People, EAllowShrinking::No);
	const double Half = FMath::Tan(FMath::DegreesToRadians(Fov * 0.5));
	for (int32 i = 0; i < People; ++i)
	{
		// (the middle of the face, over the head's bone)
		const FVector At = Camera->GetActorTransform().InverseTransformPositionNoScale(HeadOf(i) + FVector(0.0, 0.0, 9.0));
		if (At.X > 1.0)
		{
			HeadsAt[i] += FVector2D(0.5 + 0.5 * At.Y / (At.X * Half), 0.5 - 0.5 * 2.353 * At.Z / (At.X * Half));
		}
	}
}

void ASDCutscene::TakePictures()
{
	// (testing: -sdshots=N, a picture of every Nth frame into -sdshotdir)
	static int32 Every = [] { int32 N = 0; FParse::Value(FCommandLine::Get(), TEXT("sdshots="), N); return N; }();
	double Until = 0.0;   // (-sdfilmto=seconds: it ends there)
	if (FParse::Value(FCommandLine::Get(), TEXT("sdfilmto="), Until) && Time >= Until)
	{
		bDone = true;
	}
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
}

void ASDCutscene::OnMenuInput(ESDMenuInput Input)
{
	if (Input == ESDMenuInput::Back && Shot >= 0)
	{
		bDone = true;
	}
}

void ASDCutscene::Close()
{
	if (USDSounds* Sounds = USDSounds::Get(this))
	{
		Sounds->Say(nullptr);
		Sounds->Air(FString());
		Sounds->Duck(1.f, kMusicFade);   // (left in the middle of a silent shot: the game's music is as loud as ever)
	}
	EndCut();
	if (Blood)
	{
		Blood->Clear();
		Blood->Destroy();
	}
	if (Over)
	{
		Over->RemoveFromParent();
	}
	for (ASDShowcaseFighter* A : Cast)
	{
		if (A)
		{
			A->Destroy();
		}
	}
	Destroy();
}
