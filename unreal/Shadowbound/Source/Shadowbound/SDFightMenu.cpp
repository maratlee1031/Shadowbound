#include "SDFightMenu.h"
#include "SDSounds.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "SDControls.h"
#include "SDFightSettings.h"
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
	HearMusic(1.f);
	Super::EndPlay(Reason);
}

void ASDFightMenu::HearMusic(float Share) const
{
	if (USDSounds* Sounds = USDSounds::Get(this))
	{
		Sounds->Behind(Share);
	}
}

void ASDFightMenu::OpenSettings()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (Settings || !Widget || !PC)
	{
		return;
	}
	Settings = CreateWidget<USDFightSettings>(PC, USDFightSettings::StaticClass());
	Settings->Init([this] { CloseSettings(); });
	Settings->AddToViewport(60);
	Widget->SetVisibility(ESlateVisibility::Hidden);
	HearMusic(1.f);
}

void ASDFightMenu::CloseSettings()
{
	if (Settings)
	{
		Settings->RemoveFromParent();
		Settings = nullptr;
		HearMusic(MusicBehind());
	}
	if (Widget)
	{
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void ASDFightMenu::CloseWidget()
{
	CloseSettings();
	if (Widget)
	{
		Widget->RemoveFromParent();
		Widget = nullptr;
	}
}

void ASDFightMenu::Press(int32 Player, ESDMenuInput Input)
{
	USDScreenWidget* Shown = Settings ? static_cast<USDScreenWidget*>(Settings) : Widget.Get();
	if (Shown && Shown->OnMenuInput(Player, Input))
	{
		USDSounds::Menu(this, Input);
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
			Press(Player, Input);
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
