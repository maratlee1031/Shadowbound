#include "SDPauseMenu.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "SDPauseWidget.h"

namespace
{
	// the buttons that open the menu (and close it again)
	const FKey kPauseKeys[] = {EKeys::Escape, EKeys::Gamepad_Special_Right};
	// every button the menu reacts to: none may still be held when the fight goes on
	const FKey kMenuKeys[] = {EKeys::Escape, EKeys::Gamepad_Special_Right, EKeys::Enter, EKeys::SpaceBar, EKeys::J,
		EKeys::Gamepad_FaceButton_Bottom, EKeys::BackSpace, EKeys::K, EKeys::Gamepad_FaceButton_Right};
}

void ASDPauseMenu::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	switch (State)
	{
	case EState::Closed:
		for (int32 Player = 0; Player < 2; ++Player)
		{
			if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, Player))
			{
				for (const FKey& K : kPauseKeys)
				{
					if (PC->WasInputKeyJustPressed(K))
					{
						Open(Player);
						return;   // (this press must not reach the menu too)
					}
				}
			}
		}
		break;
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
	for (int32 Player = 0; Player < 2; ++Player)
	{
		if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, Player))
		{
			for (const FKey& K : kMenuKeys)
			{
				if (PC->IsInputKeyDown(K))
				{
					return true;
				}
			}
		}
	}
	return false;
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
