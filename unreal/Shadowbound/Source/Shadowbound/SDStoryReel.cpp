#include "SDStoryReel.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SDControls.h"
#include "SDCutscene.h"
#include "SDInkFilm.h"
#include "SDPictures.h"
#include "SDSounds.h"
#include "SDStoryMode.h"
#include "SDTitlePage.h"

using namespace SDTitleLook;

namespace
{
	const FVector2D kMiddle(0.5, 0.5);
	constexpr float kWordsAt = 0.3f, kAnswersAt = 1.6f, kFade = 0.6f;   // seconds after it came up
	constexpr float kReadFor = 3.2f;                                   // a line with nothing to answer stays this long
	constexpr float kLeave = 0.7f;                                     // ... and from the answer to the end of it
	constexpr double kApart = 330.0;                                   // each answer this far from the middle
}

// ---- the actor ----

ASDStoryReel::ASDStoryReel()
{
	PrimaryActorTick.bCanEverTick = true;
}

ASDStoryReel* ASDStoryReel::Play(UWorld* World, const FString& Films, ESDStoryQuestion Ask, float Exposure, float Lamps, bool bHold)
{
	ASDStoryReel* It = World->SpawnActor<ASDStoryReel>();
	Films.ParseIntoArray(It->Names, TEXT("+"));
	It->Question = Ask;
	It->FNumber = Exposure;
	It->LampStrength = Lamps;
	It->Camera = World->SpawnActor<ACameraActor>();
	It->Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
	if (bHold && It->Names.Num())
	{
		It->At = 0;
		It->Film = ASDCutscene::Play(World, It->Names[0], FVector::ZeroVector, It->Camera, Exposure, Lamps);
		if (It->Film)
		{
			It->Film->Hold();
		}
	}
	else if (!bHold)
	{
		It->Go();
	}
	return It;
}

bool ASDStoryReel::IsReady() const
{
	return !Film || Film->IsReady();
}

void ASDStoryReel::Go()
{
	bGoing = true;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	Before = PC->GetViewTarget();
	PC->SetViewTarget(Camera);
	if (Film)
	{
		Film->Go();
	}
	else
	{
		NextFilm();
	}
}

void ASDStoryReel::NextFilm()
{
	Film = nullptr;
	USDInkFilm* Was = Ink;
	Ink = nullptr;
	while (!Film && !Ink && ++At < Names.Num())
	{
		if (Names[At].StartsWith(TEXT("ink_")))
		{
			Ink = USDInkFilm::Play(GetWorld(), Names[At]);
			continue;
		}
		Film = ASDCutscene::Play(GetWorld(), Names[At], FVector::ZeroVector, Camera, FNumber, LampStrength);
		if (!Film)
		{
			UE_LOG(LogTemp, Warning, TEXT("[SD] story: there is no film called %s"), *Names[At]);
		}
	}
	if (!Film && !Ink)
	{
		AskNow();
	}
	if (Was)
	{
		Was->RemoveFromParent();   // (what follows is up already: no moment of the fight between them)
	}
}

void ASDStoryReel::AskNow()
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	const sd::story::StoryFight* F = Solo ? Solo->Fight() : nullptr;
	if (Question == ESDStoryQuestion::None || !F)
	{
		SayReason();
		return;
	}
	FString Who, Words, Voice;
	TArray<FString> Answers, Notes;
	if (Question == ESDStoryQuestion::Help)
	{
		Who = TEXT("KING");
		Words = UTF8_TO_TCHAR(F->help.c_str());
		Voice = UTF8_TO_TCHAR(F->helpVoice.c_str());
		Answers = {TEXT("Take his help"), TEXT("Fight alone")};
		Notes = {TEXT("Stronger in this fight. It leaves a mark."), TEXT("")};
	}
	else
	{
		Words = TEXT("Only one of you can go home.");
		for (const sd::story::Ending& E : Solo->Book().endings())
		{
			Answers.Add(UTF8_TO_TCHAR(E.choice.c_str()));
			Notes.Add(UTF8_TO_TCHAR(E.about.c_str()));
		}
	}
	Asked = CreateWidget<USDStoryQuestionWidget>(GetWorld()->GetFirstPlayerController(), USDStoryQuestionWidget::StaticClass());
	Asked->Ask(Who, Words, Answers, Notes);
	Asked->AddToViewport(51);
	if (USDSounds* Sounds = USDSounds::Get(this); Sounds && !Voice.IsEmpty())
	{
		Sounds->Say(*ASDCutscene::VoiceFile(Voice));
	}
}

void ASDStoryReel::SayReason()
{
	if (Reason.IsEmpty() || bReasonSaid)
	{
		bDone = true;
		return;
	}
	bReasonSaid = true;
	USDStoryQuestionWidget* Line = CreateWidget<USDStoryQuestionWidget>(GetWorld()->GetFirstPlayerController(), USDStoryQuestionWidget::StaticClass());
	Line->Ask(FString(), Reason, {}, {});
	Line->AddToViewport(52);   // (over the question it follows)
	if (Asked)
	{
		Asked->RemoveFromParent();
	}
	Asked = Line;
}

void ASDStoryReel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bGoing || bDone)
	{
		return;
	}
	const FSDControls& Controls = FSDControls::Get();
	for (const ESDMenuInput Input : {ESDMenuInput::Up, ESDMenuInput::Down, ESDMenuInput::Left, ESDMenuInput::Right, ESDMenuInput::Confirm, ESDMenuInput::Back})
	{
		if (!Controls.Menu(0, Input))
		{
			continue;
		}
		if (Asked)
		{
			if (Asked->OnMenuInput(0, Input))
			{
				USDSounds::Play(this, Input == ESDMenuInput::Confirm ? TEXT("ui_confirm") : TEXT("ui_move"));
			}
		}
		else if (Film)
		{
			Film->OnMenuInput(Input);
		}
		else if (Ink)
		{
			Ink->OnMenuInput(0, Input);
		}
	}
	if (Ink)
	{
		Ink->Advance(DeltaSeconds);
		if (Ink->IsDone())
		{
			NextFilm();
		}
	}
	if (Film && Film->IsDone())
	{
		Film->Close();
		NextFilm();
	}
#if !UE_BUILD_SHIPPING
	// (testing: whatever is asked is answered by itself, -sdanswer=0 or 1; with -sdshots a picture of the question first)
	static float Open = 0.f;
	int32 Shots = 0;
	FString Folder;
	if (Asked && Asked->IsOpen() && !bReasonSaid && FParse::Value(FCommandLine::Get(), TEXT("sdshots="), Shots) && FParse::Value(FCommandLine::Get(), TEXT("sdshotdir="), Folder))
	{
		const float Was = Open;
		Open += DeltaSeconds;
		if (Was < 1.5f && Open >= 1.5f)
		{
			FSDPictures::Take(Folder / TEXT("question.png"), true);
		}
	}
	if (int32 Said = -1; (Shots == 0 || Open > 2.f) && Asked && !bReasonSaid && Answered < 0 && FParse::Value(FCommandLine::Get(), TEXT("sdanswer="), Said) && Asked->IsOpen())
	{
		Asked->OnMenuInput(0, Said == 0 ? ESDMenuInput::Left : ESDMenuInput::Right);
		Asked->OnMenuInput(0, ESDMenuInput::Confirm);
	}
#endif
	if (Asked && Asked->Answer() >= 0)
	{
		if (!bReasonSaid)
		{
			Answered = Asked->Answer();
		}
		else
		{
			bDone = true;
		}
		SayReason();
	}
}

void ASDStoryReel::Close()
{
	if (Film)
	{
		Film->Close();
	}
	if (Ink)
	{
		Ink->RemoveFromParent();
	}
	if (Asked)
	{
		Asked->RemoveFromParent();
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && bGoing && Before)
	{
		PC->SetViewTarget(Before);
	}
	Camera->Destroy();
	Destroy();
}

// ---- the question ----

void USDStoryQuestionWidget::Ask(const FString& InWho, const FString& InWords, const TArray<FString>& InAnswers, const TArray<FString>& InNotes)
{
	Who = InWho;
	Words = InWords;
	Answers = InAnswers;
	Notes = InNotes;
}

void USDStoryQuestionWidget::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor::Black, kMiddle, FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));
	Rest.Add(AddText(Root, Who, MenuFont(17, true, 400), kGrey, kMiddle, FVector2D(0.0, -150.0), kMiddle));
	Rest.Add(AddText(Root, Words, MenuFont(38, false, 20), kWhite, kMiddle, FVector2D(0.0, Answers.Num() ? -96.0 : 0.0), kMiddle));
	for (int32 i = 0; i < Answers.Num(); ++i)
	{
		const double X = i == 0 ? -kApart : kApart;
		Marks.Add(AddBox(Root, kRed, kMiddle, FVector2D(X, 102.0), FVector2D(64.0, 3.0), kMiddle));
		Lines.Add(AddText(Root, Answers[i], MenuFont(34, true, 40), kWhite, kMiddle, FVector2D(X, 64.0), kMiddle));
		Under.Add(AddText(Root, Notes[i], MenuFont(19, false, 20), kGrey, kMiddle, FVector2D(X, 136.0), kMiddle));
	}
	if (Answers.IsEmpty())
	{
		return;
	}
	AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(0.5, 1.0), FVector2D(0.0, -36.0), kMiddle),
		TEXT("LEFT RIGHT   CHOOSE          {A}   CONFIRM"));
	Refresh();
}

void USDStoryQuestionWidget::Refresh()
{
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		SetTextColor(Lines[i], i == Choice ? kWhite : kGrey);
		Marks[i]->SetBrushColor(i == Choice ? kRed : FLinearColor::Transparent);
	}
}

void USDStoryQuestionWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	if (Answers.IsEmpty() && Leaving < 0.f && Time > kReadFor)
	{
		Leaving = 0.f;
	}
	if (Leaving >= 0.f)
	{
		Leaving += DeltaTime;
		if (Leaving >= kLeave)
		{
			Chosen = Choice;
		}
	}
	const float Gone = Leaving < 0.f ? 1.f : 1.f - FMath::SmoothStep(0.f, kLeave * 0.8f, Leaving);
	const float There = FMath::SmoothStep(0.f, kFade, Time - kWordsAt) * Gone, Open = FMath::SmoothStep(0.f, kFade, Time - kAnswersAt);
	for (UTextBlock* T : Rest)
	{
		T->SetRenderOpacity(There);
	}
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		const float One = Open * (i == Choice ? FMath::Min(1.f, Gone * 1.6f) : Gone);   // (the answer goes last)
		Lines[i]->SetRenderOpacity(One);
		Under[i]->SetRenderOpacity(One);
		Marks[i]->SetRenderOpacity(One);
	}
}

bool USDStoryQuestionWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (Time < (Answers.IsEmpty() ? kWordsAt : kAnswersAt) || Leaving >= 0.f)
	{
		return false;
	}
	if (Input == ESDMenuInput::Confirm)
	{
		Leaving = 0.f;
		return !Answers.IsEmpty();
	}
	if (Answers.IsEmpty())
	{
		return false;
	}
	const int32 To = Input == ESDMenuInput::Left || Input == ESDMenuInput::Up ? 0 : Input == ESDMenuInput::Right || Input == ESDMenuInput::Down ? Answers.Num() - 1 : Choice;
	const bool bMoved = To != Choice;
	Choice = To;
	Refresh();
	return bMoved;
}
