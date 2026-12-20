#include "SDHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFightGameMode.h"
#include "SDFightHUDWidget.h"
#include "SDGameInstance.h"
#include "SDMoveCoach.h"
#include "SDPortraitStudio.h"
#include "SDRoundManager.h"

ASDHUD::ASDHUD()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ASDHUD::Start()
{
	bStarted = true;
	ASDFightGameMode* GM = GetWorld()->GetAuthGameMode<ASDFightGameMode>();
	if (!GM || !GM->GetFight())
	{
		return;
	}
	const bool bPreview = !GM->PreviewLabel.IsEmpty() || FParse::Param(FCommandLine::Get(), TEXT("sdpreview"));
	if (bPreview)
	{
		return;   // the clip preview shows its clip's name only
	}
	Widget = CreateWidget<USDFightHUDWidget>(GetOwningPlayerController(), USDFightHUDWidget::StaticClass());
	if (!Widget)
	{
		return;
	}
	Widget->AddToViewport(0);
	// the faces beside the names: each side's character filmed in a booth of its own
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		Studio = NewObject<USDPortraitStudio>(this);
		const FSDFightStatus S = GM->GetFightStatus();
		UTexture* Pictures[2] = {nullptr, nullptr};
		for (int32 s = 0; s < 2; ++s)
		{
			for (const FSDCharacterInfo& Info : GI->GetRoster())
			{
				if (Info.Id == S.Fighters[s].Id)
				{
					Pictures[s] = Studio->Add(GetWorld(), Info, s);
					break;
				}
			}
		}
		Widget->SetPortraits(Pictures[0], Pictures[1]);
	}
	// training and the scripted runs have no rounds: the host keeps restarting the fight itself
	// (-sdrounds=N: a scripted run with a match of N rounds to win, to see the match's end)
	int32 ScriptRounds = 0;
	const bool bScriptRounds = GM->IsScripted() && FParse::Value(FCommandLine::Get(), TEXT("sdrounds="), ScriptRounds) && ScriptRounds > 0;
	if (GM->bTraining || (GM->IsScripted() && !bScriptRounds))
	{
		Widget->SetClock(-1);
		if (GM->bLessons)
		{
			Coach = NewObject<USDMoveCoach>(this);
			Coach->Begin(GM, GetOwningPlayerController());
		}
		return;
	}
	FSDMatchSetup Setup;
	if (const USDGameInstance* GI = USDGameInstance::Get(this); GI && GI->HasMatchSetup())
	{
		Setup = GI->GetMatchSetup();
	}
	if (bScriptRounds)
	{
		Setup.RoundsToWin = ScriptRounds;
	}
	Rounds = NewObject<USDRoundManager>(this);
	Rounds->Begin(GM, Widget, Setup);
}

void ASDHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bStarted)
	{
		Start();
	}
	if (Rounds)
	{
		Rounds->Tick(DeltaSeconds);
	}
	if (Studio)
	{
		Studio->Tick(DeltaSeconds);
	}
	if (Coach)
	{
		Coach->Tick(DeltaSeconds);
	}
}

void ASDHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Rounds)
	{
		Rounds->End();
		Rounds = nullptr;
	}
	if (Studio)
	{
		Studio->End();
		Studio = nullptr;
	}
	if (Coach)
	{
		Coach->End();
		Coach = nullptr;
	}
	if (Widget)
	{
		Widget->RemoveFromParent();
		Widget = nullptr;
	}
	Super::EndPlay(Reason);
}

void ASDHUD::DrawHUD()
{
	Super::DrawHUD();
	const ASDFightGameMode* GM = GetWorld()->GetAuthGameMode<ASDFightGameMode>();
	if (!GM || !GM->GetFight() || !Canvas)
	{
		return;
	}
	if (!GM->PreviewLabel.IsEmpty())
	{
		DrawText(GM->PreviewLabel, FLinearColor(1.f, 0.4f, 0.3f), 20.f, 20.f, GEngine->GetLargeFont(), 1.5f);
		return;
	}
	// the developer's lines (training note, what the controls read, the controls band) only with -sddevhud
	static const bool bDevLines = FParse::Param(FCommandLine::Get(), TEXT("sddevhud"));
	if (!bDevLines)
	{
		return;
	}
	const float W = Canvas->SizeX, H = Canvas->SizeY;
	UFont* Font = GEngine->GetLargeFont();
	if (GM->bTraining)
	{
		DrawText(TEXT("TRAINING (T): the dummy refills"), FLinearColor(0.6f, 0.9f, 1.f), 20.f, H * 0.45f, Font, 1.f);
	}
	if (!GM->IsScripted())
	{
		// what the game reads from the controls right now
		const sd::fight::FrameInput& In = GM->LastInput;
		const FString Read = FString::Printf(TEXT("INPUT  %s %s  %s%s%s%s%s   pad: %s"),
			In.x < 0 ? TEXT("<") : In.x > 0 ? TEXT(">") : TEXT("-"), In.y < 0 ? TEXT("v") : In.y > 0 ? TEXT("^") : TEXT("-"),
			(In.held & sd::fight::kButton1) ? TEXT("1 ") : TEXT(". "), (In.held & sd::fight::kButton2) ? TEXT("2 ") : TEXT(". "),
			(In.held & sd::fight::kButton3) ? TEXT("3 ") : TEXT(". "), (In.held & sd::fight::kButton4) ? TEXT("4 ") : TEXT(". "),
			(In.held & sd::fight::kBlock) ? TEXT("BLOCK") : TEXT("-"), GM->bPadSeen ? TEXT("working") : TEXT("no button seen yet"));
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f), W * 0.36f, H * 0.17f, W * 0.28f, H * 0.04f);
		DrawText(Read, FLinearColor(0.6f, 1.f, 0.6f), W * 0.37f, H * 0.175f, GEngine->GetSmallFont(), 1.2f);
		// the controls, on a dark band so they read over the bright floor
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f), 0.f, H * 0.915f, W, H * 0.085f);
		DrawText(TEXT("PAD: X Y A B = 1 2 3 4   RT block   LB throw (back+LB)   up: jump   F,F / B,B: dash   View: low HP   Menu: full meter"),
			FLinearColor(1.f, 0.85f, 0.3f), W * 0.05f, H * 0.918f, GEngine->GetSmallFont(), 1.1f);
		DrawText(FString::Printf(TEXT("KEYS: WASD move  U I J K = 1 2 3 4  L block  O throw  H low HP  M meter   |  dummy: %s (7 stand, 8 block, 9 crouch block)  R reset  Esc quit"), *GM->DummyMode),
			FLinearColor(0.8f, 0.8f, 0.8f), W * 0.05f, H * 0.955f, GEngine->GetSmallFont(), 1.f);
	}
}
