#include "SDFightMenu.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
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
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, Player);
	if (!PC)
	{
		return;
	}
	// the same buttons as the other menus (the keyboard only ever reaches player 0); Start goes back too
	struct FButton
	{
		ESDMenuInput Input;
		TArray<FKey> Keys;
	};
	const FButton Buttons[] = {
		{ESDMenuInput::Up, {EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up}},
		{ESDMenuInput::Down, {EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down}},
		{ESDMenuInput::Confirm, {EKeys::Enter, EKeys::SpaceBar, EKeys::J, EKeys::Gamepad_FaceButton_Bottom}},
		{ESDMenuInput::Back, {EKeys::Escape, EKeys::BackSpace, EKeys::K, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_Special_Right}},
	};
	for (const FButton& Button : Buttons)
	{
		// (a choice may have closed the menu or left the fight already)
		if (Widget && !bLeaving && Button.Keys.ContainsByPredicate([PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); }))
		{
			Widget->OnMenuInput(Player, Button.Input);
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
