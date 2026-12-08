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

ASDPauseMenu::ASDPauseMenu()
{
	PrimaryActorTick.bCanEverTick = true;
	// the one thing in the fight that keeps going while the world is paused
	PrimaryActorTick.bTickEvenWhenPaused = true;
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
		ReadPlayer(1);
		break;
	case EState::Resuming:
		if (!AnyMenuButtonHeld())
		{
			UGameplayStatics::SetGamePaused(this, false);
			State = EState::Closed;
		}
		break;
	case EState::Leaving:
		break;
	}
}

void ASDPauseMenu::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Widget)
	{
		Widget->RemoveFromParent();
		Widget = nullptr;
	}
	Super::EndPlay(Reason);
}

void ASDPauseMenu::Open(int32 Player)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return;
	}
	UGameplayStatics::SetGamePaused(this, true);
	Widget = CreateWidget<USDPauseWidget>(PC, USDPauseWidget::StaticClass());
	if (Widget)
	{
		Widget->Init(this, Player == 0 ? TEXT("PLAYER 1") : TEXT("PLAYER 2"));
		Widget->AddToViewport(50);   // over the fight's HUD
	}
	State = EState::Open;
	UE_LOG(LogTemp, Log, TEXT("[SD] paused by player %d"), Player + 1);
}

void ASDPauseMenu::ReadPlayer(int32 Player)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, Player);
	if (!PC || !Widget)
	{
		return;
	}
	auto Pressed = [PC](std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys)
		{
			if (PC->WasInputKeyJustPressed(K))
			{
				return true;
			}
		}
		return false;
	};
	// the same buttons as the other menus (the keyboard only ever reaches player 0); Start closes the menu here
	if (Pressed({EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up}))
	{
		Widget->OnMenuInput(Player, ESDMenuInput::Up);
	}
	if (Pressed({EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down}))
	{
		Widget->OnMenuInput(Player, ESDMenuInput::Down);
	}
	if (Pressed({EKeys::Enter, EKeys::SpaceBar, EKeys::J, EKeys::Gamepad_FaceButton_Bottom}))
	{
		Widget->OnMenuInput(Player, ESDMenuInput::Confirm);
	}
	// (a choice above may have closed the menu or left the fight already)
	if (State == EState::Open && Widget
		&& Pressed({EKeys::Escape, EKeys::BackSpace, EKeys::K, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_Special_Right}))
	{
		Widget->OnMenuInput(Player, ESDMenuInput::Back);
	}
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
	if (Widget)
	{
		Widget->RemoveFromParent();
		Widget = nullptr;
	}
	// the world stays paused until the button that closed the menu is let go (Tick)
	State = EState::Resuming;
}

void ASDPauseMenu::Restart()
{
	// the same two, the same looks (the select screen's setup is still in the game instance)
	Go(ESDScreen::Fight);
}

void ASDPauseMenu::CharacterSelect()
{
	Go(ESDScreen::Select);
}

void ASDPauseMenu::MainMenu()
{
	Go(ESDScreen::Title);
}

void ASDPauseMenu::Go(ESDScreen Screen)
{
	if (State == EState::Leaving)
	{
		return;
	}
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		// (the world stays paused till the next screen has loaded: the fight never takes another frame)
		State = EState::Leaving;
		GI->OpenScreen(Screen);
	}
}
