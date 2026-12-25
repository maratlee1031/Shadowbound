#include "SDResultMenu.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SDResultWidget.h"

void ASDResultMenu::Show(const FSDMatchResult& Result, const FString& LeftName, const FString& RightName, bool bVersusCpu, const FString& WinnerCalled)
{
	USDResultWidget* Words = CreateWidget<USDResultWidget>(GetWorld()->GetFirstPlayerController(), USDResultWidget::StaticClass());
	if (Words)
	{
		Words->Init(this, Result, LeftName, RightName, bVersusCpu, WinnerCalled);
		Words->AddToViewport(40);   // over the fight's HUD
	}
	Widget = Words;
}

void ASDResultMenu::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ReadPlayer(0);
	ReadPlayer(1);
}
