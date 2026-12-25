#include "SDPauseMenu.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SDControls.h"
#include "SDPauseWidget.h"
#include "SDPictures.h"
#include "SDSettings.h"
#include "SDSounds.h"

void ASDPauseMenu::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
	PressForTest();
#endif
	FSDControls::Get().Update(this, State != EState::Closed);
	switch (State)
	{
	case EState::Closed:
	{
		// (a pad unplugged, or another window in front: the fight waits)
		const bool bLost = FSDControls::Get().TakeLost();
		for (int32 Player = 0; Player < 2; ++Player)
		{
			if (FSDControls::Get().Start(Player) || (bLost && Player == 0))
			{
				Open(Player);
				return;   // (this press must not reach the menu too)
			}
		}
		break;
	}
	case EState::Open:
		ReadPlayer(0);
		if (State == EState::Open)
		{
			ReadPlayer(1);
		}
		break;
	case EState::Resuming:
		if (!AnyMenuButtonHeld())
		{
			UGameplayStatics::SetGamePaused(this, false);
			State = EState::Closed;
		}
		break;
	}
}

void ASDPauseMenu::PressForTest()
{
	static const TCHAR* const Names[] = {TEXT("up"), TEXT("down"), TEXT("left"), TEXT("right"), TEXT("ok"), TEXT("back")};
	constexpr int32 kEvery = 40;
	FString Text;
	if (!FParse::Value(FCommandLine::Get(), TEXT("sdpausepress="), Text, false))
	{
		return;
	}
	int32 From = 600;
	FParse::Value(FCommandLine::Get(), TEXT("sdpauseat="), From);
	TArray<FString> Presses;
	Text.ParseIntoArray(Presses, TEXT(","));
	const int32 Now = ++TestFrames - From;
	if (Now == 0)
	{
		Open(0);
	}
	const int32 At = Now / kEvery - 1;
	if (Now > 0 && At > Presses.Num())
	{
		if (USDSounds* Sounds = USDSounds::Get(this))
		{
			Sounds->EndRecording();
		}
		FPlatformMisc::RequestExit(false, TEXT("SD presses done"));
	}
	else if (Now > 0 && Now % kEvery == 0 && Presses.IsValidIndex(At))
	{
		for (int32 i = 0; i < UE_ARRAY_COUNT(Names); ++i)
			if (Presses[At] == Names[i]) Press(0, ESDMenuInput(i));
	}
	else if (Now > 0 && Now % kEvery == kEvery - 3)
	{
		FString Folder = FPaths::ProjectSavedDir() / TEXT("Shots");
		FParse::Value(FCommandLine::Get(), TEXT("sdshotdir="), Folder);
		FSDPictures::Take(Folder / FString::Printf(TEXT("m%02d.png"), At + 1), true);
	}
}

void ASDPauseMenu::Open(int32 Player)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return;
	}
	UGameplayStatics::SetGamePaused(this, true);
	USDPauseWidget* Choices = CreateWidget<USDPauseWidget>(PC, USDPauseWidget::StaticClass());
	if (Choices)
	{
		Choices->Init(this, FSDSettings::Get().Called(Player));
		Choices->AddToViewport(50);   // over the fight's HUD
	}
	Widget = Choices;
	HearMusic(MusicBehind());
	State = EState::Open;
	UE_LOG(LogTemp, Log, TEXT("[SD] paused by player %d"), Player + 1);
}

bool ASDPauseMenu::AnyMenuButtonHeld() const
{
	return FSDControls::Get().MenuHeld();
}

void ASDPauseMenu::Resume()
{
	if (State != EState::Open)
	{
		return;
	}
	CloseWidget();
	HearMusic(1.f);
	// the world stays paused until the button that closed the menu is let go (Tick)
	State = EState::Resuming;
}
