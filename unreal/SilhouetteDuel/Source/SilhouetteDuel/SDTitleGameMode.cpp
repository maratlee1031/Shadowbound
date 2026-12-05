#include "SDTitleGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.h"
#include "SDTitleWidget.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	// the camera drifts round the middle of the stage, never stopping
	const FVector kCentre(0.0, 0.0, 0.0);
	constexpr double kOrbit = 430.0;        // the camera's distance from the middle
	constexpr double kCameraHeight = 140.0;

	// the character page's stage: behind the menu camera, so it never sees it
	const FVector kStoryStage(0.0, 3000.0, 0.0);
	const FLinearColor kStoryTint(0.22f, 0.21f, 0.22f);
	constexpr double kStoryDistance = 340.0;   // its camera: the whole body, room for kicks
	constexpr float kStoryFov = 34.f;
	constexpr float kStoryPause = 0.9f;        // the stance between two moves
	constexpr double kPairDistance = 470.0;    // the camera, when two fighters show a rule
	constexpr float kPairFov = 40.f;
	constexpr float kDemoTurn = 20.f;          // both turned this far to the camera

	// data/kombat.json, characters.<id> (read once)
	TSharedPtr<FJsonObject> KombatOf(const FString& Id)
	{
		static TSharedPtr<FJsonObject> Root;
		if (!Root)
		{
			FString Text;
			const FString Path = FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("data/kombat.json");
			if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
			{
				Root = MakeShared<FJsonObject>();
			}
		}
		const TSharedPtr<FJsonObject>* Chars = nullptr;
		const TSharedPtr<FJsonObject>* Char = nullptr;
		return Root->TryGetObjectField(TEXT("characters"), Chars) && (*Chars)->TryGetObjectField(Id, Char) ? *Char : nullptr;
	}

	// a two-fighter move (a throw, the fatal blow, the fatality): both clips start at `From`, `Distance` apart
	struct FPaired
	{
		FString Attacker, Victim;
		float From = 0.f;
		double Distance = 130.0;
	};
	bool PairedOf(const FString& Id, const FString& Key, FPaired& Out)
	{
		const TSharedPtr<FJsonObject> C = KombatOf(Id);
		const TSharedPtr<FJsonObject>* P = nullptr;
		const TSharedPtr<FJsonObject>* A = nullptr;
		const TSharedPtr<FJsonObject>* V = nullptr;
		if (!C || !C->TryGetObjectField(Key, P) || !(*P)->TryGetObjectField(TEXT("attacker"), A) || !(*P)->TryGetObjectField(TEXT("victim"), V)
			|| !(*A)->TryGetStringField(TEXT("clip"), Out.Attacker) || !(*V)->TryGetStringField(TEXT("clip"), Out.Victim))
		{
			return false;
		}
		double Start = 0.0;
		(*P)->TryGetNumberField(TEXT("start"), Start);
		(*P)->TryGetNumberField(TEXT("distance"), Out.Distance);
		Out.From = float(Start);
		return true;
	}

	// the clips of its special moves (specials[].attack -> attacks.<attack>.clip)
	TArray<FString> SpecialClipsOf(const FString& Id)
	{
		TArray<FString> Out;
		const TSharedPtr<FJsonObject> C = KombatOf(Id);
		const TArray<TSharedPtr<FJsonValue>>* Specials = nullptr;
		const TSharedPtr<FJsonObject>* Attacks = nullptr;
		if (C && C->TryGetArrayField(TEXT("specials"), Specials) && C->TryGetObjectField(TEXT("attacks"), Attacks))
		{
			for (const TSharedPtr<FJsonValue>& V : *Specials)
			{
				const TSharedPtr<FJsonObject>* Special = nullptr;
				const TSharedPtr<FJsonObject>* Attack = nullptr;
				FString Name, Clip;
				if (V->TryGetObject(Special) && (*Special)->TryGetStringField(TEXT("attack"), Name)
					&& (*Attacks)->TryGetObjectField(Name, Attack) && (*Attack)->TryGetStringField(TEXT("clip"), Clip))
				{
					Out.AddUnique(Clip);
				}
			}
		}
		return Out;
	}

	// its raised guard: anims.block's clip and the time the guard is up
	bool BlockPoseOf(const FString& Id, FString& Clip, float& At)
	{
		const TSharedPtr<FJsonObject> C = KombatOf(Id);
		const TSharedPtr<FJsonObject>* Anims = nullptr;
		const TSharedPtr<FJsonObject>* Block = nullptr;
		double To = 0.25;
		if (!C || !C->TryGetObjectField(TEXT("anims"), Anims) || !(*Anims)->TryGetObjectField(TEXT("block"), Block)
			|| !(*Block)->TryGetStringField(TEXT("clip"), Clip))
		{
			return false;
		}
		(*Block)->TryGetNumberField(TEXT("to"), To);
		At = float(To);
		return true;
	}
}

USDScreenWidget* ASDTitleGameMode::CreateScreen()
{
	TitleScreen = CreateWidget<USDTitleWidget>(GetWorld(), USDTitleWidget::StaticClass());
	return TitleScreen;
}

void ASDTitleGameMode::BeginPlay()
{
	BuildScene();
	BuildStoryStage();
	Super::BeginPlay();   // (creates the screen)
	if (!TitleScreen)
	{
		return;
	}
	TitleScreen->SetStoryPicture(StoryView->GetCaptureComponent2D()->TextureTarget);
	// the character cards: a live portrait, a sentence and a story about each playable character
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		for (const FSDCharacterInfo& C : GI->GetRoster())
		{
			if (C.IsPlayable())
			{
				Playable.Add(C);
				TitleScreen->AddCharacterCard(C.DisplayName(), ASDShowcaseFighter::TextOf(C.Id, TEXT("intro")),
					ASDShowcaseFighter::TextOf(C.Id, TEXT("style")), ASDShowcaseFighter::TextOf(C.Id, TEXT("story")),
					AddPortrait(C, USDTitleWidget::CardPictureWidth, USDTitleWidget::CardPictureHeight, 40.f, 230.0));
			}
		}
	}
	// How to Play's demonstrations: the first character that has every paired move (else the first)
	for (const FSDCharacterInfo& C : Playable)
	{
		FPaired P;
		if (PairedOf(C.Id, TEXT("throw_forward"), P) && PairedOf(C.Id, TEXT("fatal_blow"), P) && PairedOf(C.Id, TEXT("fatality"), P))
		{
			DemoCharacter = C;
			break;
		}
	}
	if (DemoCharacter.Id.IsEmpty() && Playable.Num() > 0)
	{
		DemoCharacter = Playable[0];
	}
	// -sdstory=N (testing): opens the character page of card N
	int32 Story = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdstory="), Story))
	{
		TitleScreen->ShowStory(Story);
	}
	// -sdpage=controls / -sdpage=rulesN (testing): opens the Controls page or How to Play's page N
	FString Page;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdpage="), Page))
	{
		TitleScreen->OpenPageForTest(Page);
	}
}

void ASDTitleGameMode::BuildStoryStage()
{
	// lit from the front and, in red, from behind; the camera films only while the page is open
	SpawnPointLight(kStoryStage + FVector(-120.0, 260.0, 260.0), 40.f, FLinearColor(0.9f, 0.9f, 1.f), 600.f);
	SpawnPointLight(kStoryStage + FVector(160.0, -150.0, 240.0), 300.f, FLinearColor(1.f, 0.15f, 0.1f), 500.f);
	StoryFighter = GetWorld()->SpawnActor<ASDShowcaseFighter>(kStoryStage, FRotator::ZeroRotator);
	StoryFighter->Mesh->SetVisibility(false);
	DemoPartner = GetWorld()->SpawnActor<ASDShowcaseFighter>(kStoryStage, FRotator::ZeroRotator);
	DemoPartner->Mesh->SetVisibility(false);
	StoryView = GetWorld()->SpawnActor<ASceneCapture2D>(kStoryStage + FVector(0.0, kStoryDistance, 115.0), FRotator(-3.0, -90.0, 0.0));
	USceneCaptureComponent2D* C = StoryView->GetCaptureComponent2D();
	C->TextureTarget = UKismetRenderingLibrary::CreateRenderTarget2D(this, 960, 1080, RTF_RGBA8);
	C->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	C->FOVAngle = kStoryFov;
	C->bCaptureEveryFrame = false;
}

void ASDTitleGameMode::ShowStory(int32 Index)
{
	if (!StoryFighter || !StoryView)
	{
		return;
	}
	StoryShown = Playable.IsValidIndex(Index) ? Index : -1;
	Demo.Empty();
	DemoPartner->Mesh->SetVisibility(false);
	StoryView->GetCaptureComponent2D()->bCaptureEveryFrame = StoryShown >= 0;
	if (StoryShown < 0)
	{
		StoryFighter->Mesh->SetVisibility(false);
		return;
	}
	StoryFighter->SetActorLocation(kStoryStage);
	// facing right, towards the story, turned a little to the camera; a moment in its stance first
	StoryFighter->SetCharacter(Playable[StoryShown], kStoryTint, true, 30.f);
	StoryFighter->Mesh->SetVisibility(true);
	StoryFighter->PlayIdle();
	StoryMoveLeft = 0.8f;
	StoryView->SetActorLocation(kStoryStage + FVector(0.0, kStoryDistance, 115.0));
}

void ASDTitleGameMode::ShowDemo(const FString& InDemo)
{
	if (!StoryFighter || !DemoPartner || !StoryView || InDemo.IsEmpty() || DemoCharacter.Id.IsEmpty())
	{
		ShowStory(-1);
		return;
	}
	StoryShown = -1;
	Demo = InDemo;
	DemoCount = 0;
	DemoLeft = 0.6f;
	StoryView->GetCaptureComponent2D()->bCaptureEveryFrame = true;
	// one fighter for moves of its own; two (facing each other) to block, throw and finish
	const bool bPair = Demo != TEXT("attacks") && Demo != TEXT("specials");
	StoryFighter->SetCharacter(DemoCharacter, kStoryTint, true, kDemoTurn);
	StoryFighter->Mesh->SetVisibility(true);
	StoryFighter->PlayIdle();
	DemoPartner->SetCharacter(DemoCharacter, kStoryTint, false, kDemoTurn);
	DemoPartner->Mesh->SetVisibility(bPair);
	DemoPartner->PlayIdle();
	StoryFighter->SetActorLocation(kStoryStage - FVector(bPair ? 75.0 : 0.0, 0.0, 0.0));
	DemoPartner->SetActorLocation(kStoryStage + FVector(75.0, 0.0, 0.0));
	StoryView->SetActorLocation(kStoryStage + FVector(0.0, bPair ? kPairDistance : kStoryDistance, 115.0));
	StoryView->GetCaptureComponent2D()->FOVAngle = bPair ? kPairFov : kStoryFov;
}

void ASDTitleGameMode::RunDemoStep()
{
	ASDShowcaseFighter* A = StoryFighter;   // on the left, facing right: the one the rule is about
	ASDShowcaseFighter* B = DemoPartner;
	const FString& Id = DemoCharacter.Id;
	float Length = 0.f;
	if (Demo == TEXT("attacks"))
	{
		Length = A->PlayRandomMove();
	}
	else if (Demo == TEXT("specials"))
	{
		const TArray<FString> Clips = SpecialClipsOf(Id);
		Length = Clips.Num() > 0 ? A->PlayClip(Clips[DemoCount % Clips.Num()]) : A->PlayRandomMove();
	}
	else if (Demo == TEXT("block"))
	{
		// the right one attacks, the left one keeps its guard up
		A->SetActorLocation(kStoryStage - FVector(75.0, 0.0, 0.0));
		B->SetActorLocation(kStoryStage + FVector(75.0, 0.0, 0.0));
		FString Guard;
		float At = 0.25f;
		if (BlockPoseOf(Id, Guard, At))
		{
			A->HoldPose(Guard, At);
		}
		Length = B->PlayRandomMove();
	}
	else
	{
		// a paired move: a throw (forward, then back), the fatal blow, the fatality
		const FString Key = Demo == TEXT("throw") ? (DemoCount % 2 == 0 ? TEXT("throw_forward") : TEXT("throw_back")) : Demo;
		FPaired P;
		if (PairedOf(Id, Key, P))
		{
			A->SetActorLocation(kStoryStage - FVector(0.5 * P.Distance, 0.0, 0.0));
			B->SetActorLocation(kStoryStage + FVector(0.5 * P.Distance, 0.0, 0.0));
			Length = FMath::Max(A->PlayClip(P.Attacker, P.From), B->PlayClip(P.Victim, P.From));
		}
	}
	++DemoCount;
	DemoLeft = FMath::Max(Length, 0.5f) + 1.f;
}

void ASDTitleGameMode::BuildScene()
{
	// a stand-in stage until the real backdrop: a dark floor fading into haze
	SpawnShape(TEXT("Plane"), FVector(0.0, 0.0, 0.0), FVector(80.0, 80.0, 1.0), FLinearColor(0.02f, 0.02f, 0.022f));
	SpawnFog(FLinearColor(0.05f, 0.03f, 0.03f), 0.01f);
	SpawnLight(FRotator(-30.0, -60.0, 0.0), 2.f, FLinearColor(0.75f, 0.8f, 0.95f), true, 2);
	SpawnLight(FRotator(-20.0, 90.0, 0.0), 4.f, FLinearColor(1.f, 0.2f, 0.12f), false, 1);
	SpawnLook(0.f, 0.55f);
	Camera = SpawnCamera(kCentre + FVector(0.0, kOrbit, kCameraHeight), FRotator(0.0, -90.0, 0.0), 50.f);

	UpdateCamera();
}

void ASDTitleGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	UpdateCamera();
	// the character page: one move after another, a breath in the stance between them
	if (StoryShown >= 0 && StoryFighter)
	{
		StoryMoveLeft -= DeltaSeconds;
		if (StoryMoveLeft <= 0.f)
		{
			StoryMoveLeft = FMath::Max(StoryFighter->PlayRandomMove(), 0.5f) + kStoryPause;
		}
		// the moves carry it about (a dash, a flying kick): the camera follows it sideways and keeps its distance
		const FVector Head = HeadOf(StoryFighter);
		const FVector At(Head.X, Head.Y + kStoryDistance, 115.0);
		const FVector Pos = FMath::VInterpTo(StoryView->GetActorLocation(), At, DeltaSeconds, 3.f);
		const FVector Look(Pos.X, Head.Y, 100.0);
		StoryView->SetActorLocationAndRotation(Pos, (Look - Pos).Rotation());
	}
	// How to Play: the demonstration again and again; the camera keeps the fighter (or both) in view
	if (!Demo.IsEmpty() && StoryFighter && DemoPartner)
	{
		DemoLeft -= DeltaSeconds;
		if (DemoLeft <= 0.f)
		{
			RunDemoStep();
		}
		const bool bPair = DemoPartner->Mesh->IsVisible();
		const FVector Head = bPair ? (HeadOf(StoryFighter) + HeadOf(DemoPartner)) / 2 : HeadOf(StoryFighter);
		const FVector At(Head.X, kStoryStage.Y + (bPair ? kPairDistance : kStoryDistance), 115.0);
		const FVector Pos = FMath::VInterpTo(StoryView->GetActorLocation(), At, DeltaSeconds, 2.f);
		const FVector Look(Pos.X, kStoryStage.Y, 100.0);
		StoryView->SetActorLocationAndRotation(Pos, (Look - Pos).Rotation());
	}
}

void ASDTitleGameMode::UpdateCamera()
{
	if (!Camera)
	{
		return;
	}
	// it never stops: a slow swing round the middle, moving in and out a little
	const double Angle = FMath::DegreesToRadians(25.0 * FMath::Sin(Time * 0.11) - 8.0);
	const double Range = kOrbit + 45.0 * FMath::Sin(Time * 0.23);
	const FVector Pos = kCentre + FVector(FMath::Sin(Angle) * Range, FMath::Cos(Angle) * Range, kCameraHeight + 12.0 * FMath::Sin(Time * 0.17));
	const FVector Look = kCentre + FVector(0.0, 0.0, 115.0);
	Camera->SetActorLocationAndRotation(Pos, (Look - Pos).Rotation());
}

void ASDTitleGameMode::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
}

void ASDTitleGameMode::StartSelect(bool bVersusCpu, bool bPractice)
{
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (!GI)
	{
		return;
	}
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.bVersusCpu = bVersusCpu;
	Setup.bPractice = bPractice;
	GI->SetMatchSetup(Setup);
	GI->OpenScreen(ESDScreen::Select);
}
