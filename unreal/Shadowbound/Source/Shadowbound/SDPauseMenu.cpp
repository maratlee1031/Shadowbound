#include "SDPauseMenu.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "SDControls.h"
#include "SDPauseWidget.h"

void ASDPauseMenu::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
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
		Choices->Init(this, Player == 0 ? TEXT("PLAYER 1") : TEXT("PLAYER 2"));
		Choices->AddToViewport(50);   // over the fight's HUD
	}
	Widget = Choices;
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
	// the world stays paused until the button that closed the menu is let go (Tick)
	State = EState::Resuming;
}
