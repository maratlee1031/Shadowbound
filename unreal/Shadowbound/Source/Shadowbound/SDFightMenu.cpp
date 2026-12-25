#include "SDFightMenu.h"
#include "SDSounds.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "SDControls.h"
#include "SDScreenWidget.h"

ASDFightMenu::ASDFightMenu()
{
	PrimaryActorTick.bCanEverTick = true;
	// it keeps going while the world is paused
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void ASDFightMenu::EndPlay(const EEndPlayReason::Type Reason)
{
	CloseWidget();
	Super::EndPlay(Reason);
}

void ASDFightMenu::CloseWidget()
{
	if (Widget)
	{
		Widget->RemoveFromParent();
		Widget = nullptr;
	}
}

void ASDFightMenu::ReadPlayer(int32 Player)
{
	const FSDControls& Controls = FSDControls::Get();
	// the same buttons as the other menus; Start goes back too
	for (const ESDMenuInput Input : {ESDMenuInput::Up, ESDMenuInput::Down, ESDMenuInput::Left, ESDMenuInput::Right, ESDMenuInput::Confirm, ESDMenuInput::Back})
	{
		// (a choice may have closed the menu or left the fight already)
		if (Widget && !bLeaving && (Controls.Menu(Player, Input) || (Input == ESDMenuInput::Back && Controls.Start(Player))))
		{
			if (Widget->OnMenuInput(Player, Input))
			{
				USDSounds::Menu(this, Input);
			}
			if (Input == ESDMenuInput::Back) return;
		}
	}
}

void ASDFightMenu::Go(ESDScreen Screen)
{
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (GI && !bLeaving)
	{
		bLeaving = true;
		GI->OpenScreen(Screen);
	}
}
