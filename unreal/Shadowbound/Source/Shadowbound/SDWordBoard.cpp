#include "SDWordBoard.h"

#include "Materials/MaterialInterface.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "SDAnnouncer.h"
#include "SDFateStage.h"
#include "SDFighterActor.h"

namespace
{
	constexpr double kBehind = 220.0;    // cm from the fighters to the board, away from the camera
}

bool FSDStageView::Read(UWorld* World)
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	Eye = PC->PlayerCameraManager->GetCameraLocation();
	View = PC->PlayerCameraManager->GetCameraRotation();
	Forward = View.Vector();
	Up = FRotationMatrix(View).GetUnitAxis(EAxis::Z);
	Fov = PC->PlayerCameraManager->GetFOVAngle();
	Bodies.Reset();
	for (TActorIterator<ASDFighterActor> It(World); It; ++It)
	{
		if (It->Mesh)
		{
			Bodies.Add(It->Mesh->Bounds.Origin);
		}
	}
	Middle = Eye + Forward * 600.0;
	if (Bodies.Num() > 0)
	{
		Middle = FVector::ZeroVector;
		for (const FVector& B : Bodies)
		{
			Middle += B;
		}
		Middle /= Bodies.Num();
	}
	return true;
}

void USDWordBoard::Begin(UWorld* InWorld)
{
	End();
	if (!InWorld)
	{
		return;
	}
	World = InWorld;
	Holder = InWorld->SpawnActor<AActor>();
	Holder->Tags.Add(USDFateStage::KeepTag);
	USceneComponent* Root = NewObject<USceneComponent>(Holder);
	Holder->SetRootComponent(Root);
	Root->RegisterComponent();

	Words = CreateWidget<USDAnnouncer>(InWorld, USDAnnouncer::StaticClass());
	Board = NewObject<UWidgetComponent>(Holder);
	Board->SetupAttachment(Root);
	Board->SetWidgetSpace(EWidgetSpace::World);
	Board->SetBlendMode(EWidgetBlendMode::Transparent);
	Board->SetPivot(FVector2D(0.5f, 0.5f));
	Board->SetTwoSided(true);
	// (the engine's own material would burn the words out on one stage and lose them on another: M_WordBoard)
	if (UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SD/Materials/M_WordBoard.M_WordBoard")))
	{
		Board->SetMaterial(0, Look);
	}
	Board->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Board->SetCastShadow(false);
	Board->RegisterComponent();
	Board->SetWidget(Words);
	Place();
}

void USDWordBoard::Say(const FSDAnnouncement& Call)
{
	if (Words)
	{
		Place();
		Words->Say(Call);
	}
}

void USDWordBoard::Hush()
{
	if (Words)
	{
		Words->Clear();
	}
}

bool USDWordBoard::IsSaying() const
{
	return Words && Words->IsSaying();
}

void USDWordBoard::Place()
{
	FSDStageView S;
	if (!Board || !S.Read(World.Get()))
	{
		return;
	}
	FVector2D Viewport(1920.0, 1080.0);
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(Viewport);
	}
	const double Aspect = Viewport.Y > 0.0 ? Viewport.X / Viewport.Y : 16.0 / 9.0;
	const FVector2D Draw(1920.0, 1920.0 / Aspect);
	if (Board->GetDrawSize() != Draw)
	{
		Board->SetDrawSize(Draw);
	}
	// behind the fighters, square to the camera, as wide as the view is there
	const double Depth = FVector::DotProduct(S.Middle - S.Eye, S.Forward) + kBehind;
	const double Wide = 2.0 * Depth * FMath::Tan(FMath::DegreesToRadians(S.Fov / 2.0));
	const double Scale = Wide / Draw.X;
	Board->SetWorldLocationAndRotation(S.Eye + S.Forward * Depth, FRotationMatrix::MakeFromXZ(-S.Forward, S.Up).Rotator());
	Board->SetWorldScale3D(FVector(1.0, Scale, Scale));
}

void USDWordBoard::Tick(float DeltaSeconds)
{
	if (!Board)
	{
		return;
	}
	Place();
	if (Words)
	{
		Words->Advance(DeltaSeconds);
	}
}

void USDWordBoard::End()
{
	if (Board)
	{
		Board->SetWidget(nullptr);
	}
	if (Holder)
	{
		Holder->Destroy();
	}
	Holder = nullptr;
	Board = nullptr;
	Words = nullptr;
}
