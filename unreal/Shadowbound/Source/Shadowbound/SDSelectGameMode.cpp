#include "SDSelectGameMode.h"

#include "SDControls.h"
#include "SDSettings.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "ContentStreaming.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDShowcaseFighter.h"
#include "SDSelectWidget.h"

namespace
{
	// each side's character stands on a stage of its own, far from the other, and has its own camera: its
	// picture fills its half of the screen, so the two never overlap (the column of tiles hides the seam)
	const FVector kStage[2] = {FVector(-400.0, 0.0, 0.0), FVector(400.0, 0.0, 0.0)};
	// each half's picture, in pixels: drawn at twice the screen's size and shrunk, so hair and edges come out smooth
	constexpr int32 kHalfWidth = 2 * 960;
	constexpr int32 kHalfHeight = 2 * 1080;
	// muted, not black: faces and clothes still show
	const FLinearColor kTint[2] = {FLinearColor(0.22f, 0.21f, 0.22f), FLinearColor(0.22f, 0.21f, 0.22f)};
	const FLinearColor kSideLight[2] = {FLinearColor(1.f, 0.12f, 0.08f), FLinearColor(0.25f, 0.45f, 1.f)};
	// a side still choosing: close (head and shoulders), looking this far from the camera towards the middle
	// of the screen. Once it has chosen: turned further towards the other side (the two face off, faces still
	// showing), further back, from the waist up, so its taunt has room. Framed by the height of the model's
	// head. (Measured from where the face looks: each stance stands side-on and turns its head its own way.)
	constexpr float kFrontTurn = 12.f;
	constexpr double kNearDistance = 120.0;
	constexpr double kNearBelowHead = 12.0;   // the middle of the picture, below the head bone: the face in its upper
											  // part, the shoulders and the chest under it
	constexpr float kNearFov = 30.f;
	constexpr float kFaceOffTurn = 25.f;
	constexpr float kStartTurn = 60.f;     // (until the first pose is measured)
	constexpr double kFarDistance = 150.0;
	// the camera this far below the middle of its picture, looking up a little at the face: the neck long and the
	// chest out (from above, a body leaning forward looks as if its head stuck out from its shoulders)
	constexpr double kCameraBelow = 14.0;
	constexpr double kFarBelowHead = 30.0;
	constexpr float kFarFov = 40.f;
	constexpr double kOutwards = 6.0;       // each character sits a little towards the outer edge of its half
	constexpr float kMinTaunt = 1.4f;       // "VS" waits at least this long after a side chooses
	constexpr float kVersusTime = 2.2f;
	// close-ups of faces and hair want the smoothest anti-aliasing there is, so while this screen is up:
	// classic temporal AA gathering many frames (hair drawn as scattered dots blends into strands)
	// instead of TSR, which left more of the dots. The fights keep the normal settings.
	const TCHAR* const kCloseUpSettings[][2] = {
		{TEXT("r.AntiAliasingMethod"), TEXT("2")},
		{TEXT("r.TemporalAASamples"), TEXT("32")},
		{TEXT("r.TemporalAACurrentFrameWeight"), TEXT("0.02")},
		{TEXT("r.TemporalAAFilterSize"), TEXT("1.5")},
	};
}

USDScreenWidget* ASDSelectGameMode::CreateScreen()
{
	SelectScreen = CreateWidget<USDSelectWidget>(GetWorld(), USDSelectWidget::StaticClass());
	SelectScreen->Init(Roster, bVersusCpu);
	TArray<FSDStageCard> Cards;
	for (const FSDPlace* P : Places)
	{
		Cards.Add({FString(P->Id), FString(P->Name)});
	}
	SelectScreen->SetStages(Cards);
	return SelectScreen;
}

void ASDSelectGameMode::BeginPlay()
{
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		// the playable characters first, the ones still to come after them
		for (const FSDCharacterInfo& C : GI->GetRoster()) if (C.IsPlayable()) Roster.Add(C);
		for (const FSDCharacterInfo& C : GI->GetRoster()) if (!C.IsPlayable()) Roster.Add(C);
		bVersusCpu = (!GI->HasMatchSetup() || GI->GetMatchSetup().bVersusCpu) && !FParse::Param(FCommandLine::Get(), TEXT("sdversus"));
		bCpuFights = bVersusCpu && !GI->GetMatchSetup().bPractice;
		LevelCursor = FMath::Clamp(GI->GetMatchSetup().CpuLevel, 0, USDLevelPicker::kLevels - 1);   // (the last match's again)
	}
	FSDControls::Get().SetTwoPlayers(!bVersusCpu);
	// start on the first playable character, the right side one further if there is one
	for (int32 i = 0; i < Roster.Num(); ++i)
	{
		if (Roster[i].IsPlayable())
		{
			Cursor[0] = Cursor[1] = i;
			break;
		}
	}
	FParse::Value(FCommandLine::Get(), TEXT("sdlock="), AutoLock);
	FParse::Value(FCommandLine::Get(), TEXT("sdlevel="), LevelCursor);   // (testing: the computer's level)
	Places = FSDPlace::All();
	// the place of the last match again (test switch: -sdstage=temple)
	FString Last = USDGameInstance::Get(this) ? USDGameInstance::Get(this)->GetMatchSetup().Stage : FString(FSDPlace::Main);
	FParse::Value(FCommandLine::Get(), TEXT("sdstage="), Last);
	StageCursor = FMath::Max(0, Places.IndexOfByPredicate([&Last](const FSDPlace* P) { return Last.Equals(P->Id, ESearchCase::IgnoreCase); }));
	FString Hover, Next;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdhover="), Hover, false))
	{
		Hover.Split(TEXT(","), &Hover, &Next);
		for (int32 i = 0; i < Roster.Num(); ++i)
		{
			if (Roster[i].Id.Equals(Hover, ESearchCase::IgnoreCase))
			{
				Cursor[0] = i;
			}
			if (Roster[i].Id.Equals(Next, ESearchCase::IgnoreCase))
			{
				HoverNext = i;
			}
		}
	}
	for (const auto& Setting : kCloseUpSettings)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Setting[0]))
		{
			SavedSettings.Emplace(Setting[0], Var->GetString());
			Var->Set(Setting[1], ECVF_SetByCode);
		}
	}
	WantAll();
	BuildScene();
	Super::BeginPlay();   // (creates the screen)
	SelectScreen->SetHalves(Views[0]->GetCaptureComponent2D()->TextureTarget, Views[1]->GetCaptureComponent2D()->TextureTarget);
	SelectScreen->ShowCursor(0, Cursor[0]);
	SelectScreen->ShowCursor(1, Cursor[1]);
}

void ASDSelectGameMode::WantAll()
{
	for (const FSDCharacterInfo& C : Roster)
	{
		for (const FString& Path : {C.MeshPath, C.ModelPath, C.RetargeterPath})
		{
			Preload.Want(Path);
		}
		for (const FSDPropInfo& P : C.Props)
		{
			Preload.Want(P.MeshPath);
		}
		for (const FString& Clip : ASDShowcaseFighter::ClipsOf(C))
		{
			Preload.Want(Clip);
		}
	}
	Preload.Start();
}

void ASDSelectGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	// the fight gets the anti-aliasing it had before
	for (const TPair<FString, FString>& Saved : SavedSettings)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(*Saved.Key))
		{
			Var->Set(*Saved.Value, ECVF_SetByCode);
			UE_LOG(LogTemp, Log, TEXT("[SD] %s back to %s"), *Saved.Key, *Var->GetString());
		}
	}
	SavedSettings.Reset();
	Super::EndPlay(Reason);
}

void ASDSelectGameMode::BuildScene()
{
	// a stand-in stage until the real backdrop: a dark floor fading into haze
	SpawnShape(TEXT("Plane"), FVector(0.0, 0.0, 0.0), FVector(80.0, 80.0, 1.0), FLinearColor(0.02f, 0.02f, 0.022f));
	SpawnFog(FLinearColor(0.04f, 0.03f, 0.035f), 0.01f);

	// a faint cold fill from the front; each side lit from behind in its own colour
	SpawnLight(FRotator(-12.0, -95.0, 0.0), 1.5f, FLinearColor(0.75f, 0.8f, 0.95f), false, 2);
	for (int32 s = 0; s < 2; ++s)
	{
		const double X = s == 0 ? -1.0 : 1.0;
		SpawnPointLight(kStage[s] + FVector(X * 150.0, -100.0, 230.0), 500.f, kSideLight[s], 380.f);
		SpawnPointLight(kStage[s] + FVector(X * 40.0, 210.0, 230.0), 25.f, FLinearColor(0.9f, 0.9f, 1.f), 300.f);
	}
	SpawnLook(0.f, 0.55f);
	// (the screen is covered by the two halves; this camera only has to exist)
	Camera = SpawnCamera(FVector(0.0, 300.0, 150.0), FRotator(0.0, -90.0, 0.0), 50.f);
	for (int32 s = 0; s < 2; ++s)
	{
		Showcase[s] = GetWorld()->SpawnActor<ASDShowcaseFighter>(kStage[s], FRotator::ZeroRotator);
		Turn[s] = kStartTurn;
		ShowHovered(s);
		// the side's camera, drawing into its half of the screen
		Views[s] = GetWorld()->SpawnActor<ASceneCapture2D>(kStage[s] + FVector(0.0, kNearDistance, 150.0), FRotator(0.0, -90.0, 0.0));
		USceneCaptureComponent2D* C = Views[s]->GetCaptureComponent2D();
		C->TextureTarget = UKismetRenderingLibrary::CreateRenderTarget2D(this, kHalfWidth, kHalfHeight, RTF_RGBA8);
		C->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		C->FOVAngle = kNearFov;
		C->bCaptureEveryFrame = true;
		// temporal anti-aliasing (it needs the frames before): hair and fur are drawn as scattered dots
		// that only blend into soft strands over several frames, and edges lose their jaggies
		C->bAlwaysPersistRenderingState = true;
		C->ShowFlags.SetAntiAliasing(true);
		C->ShowFlags.SetTemporalAA(true);
	}
	// (the stages are far apart, but in case a long taunt wanders: neither camera shows the other side)
	for (int32 s = 0; s < 2; ++s)
	{
		Views[s]->GetCaptureComponent2D()->HiddenActors.Add(Showcase[1 - s]);
	}
}

int32 ASDSelectGameMode::SideOf(int32 Player) const
{
	if (bVersusCpu)
	{
		// player 1 chooses their own fighter, then the computer's
		return Player == 0 ? (bLocked[0] ? 1 : 0) : -1;
	}
	return Player;
}

void ASDSelectGameMode::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (bVersus)
	{
		return;
	}
	if (Choice(Step))
	{
		OnStripInput(Player, Input);
		return;
	}
	const int32 Side = SideOf(Player);
	if (Side < 0)
	{
		return;
	}
	switch (Input)
	{
	// the tiles run in reading order: left / right step one tile, up / down a whole row
	case ESDMenuInput::Up: if (!bLocked[Side]) MoveCursor(Side, -SelectScreen->GetColumns()); break;
	case ESDMenuInput::Left: if (!bLocked[Side]) MoveCursor(Side, -1); break;
	case ESDMenuInput::Down: if (!bLocked[Side]) MoveCursor(Side, +SelectScreen->GetColumns()); break;
	case ESDMenuInput::Right: if (!bLocked[Side]) MoveCursor(Side, +1); break;
	case ESDMenuInput::Confirm: if (!bLocked[Side]) Lock(Side); break;
	case ESDMenuInput::Back:
		if (bVersusCpu)
		{
			// back undoes the last choice; with none made it goes back to the title
			if (bLocked[1]) Unlock(1);
			else if (bLocked[0]) Unlock(0);
			else if (USDGameInstance* GI = USDGameInstance::Get(this)) GI->OpenScreen(ESDScreen::Title);
		}
		else if (bLocked[Side])
		{
			Unlock(Side);
		}
		else if (!bLocked[0] && !bLocked[1])
		{
			if (USDGameInstance* GI = USDGameInstance::Get(this)) GI->OpenScreen(ESDScreen::Title);
		}
		break;
	default: break;
	}
}

void ASDSelectGameMode::MoveCursor(int32 Side, int32 Step)
{
	if (Roster.Num() == 0)
	{
		return;
	}
	Cursor[Side] = (Cursor[Side] + Step + Roster.Num()) % Roster.Num();
	SelectScreen->ShowCursor(Side, Cursor[Side]);
	ShowHovered(Side);
}

void ASDSelectGameMode::ShowHovered(int32 Side)
{
	if (!Roster.IsValidIndex(Cursor[Side]) || !Showcase[Side])
	{
		return;
	}
	// against the computer its side stays empty until the player has chosen
	const bool bHidden = bVersusCpu && Side == 1 && !bLocked[0];
	FSDCharacterInfo Info = Roster[Cursor[Side]];
	if (bHidden)
	{
		Info.MeshPath.Empty();
	}
	if (Info.Id != Showcase[Side]->GetCharacterId() || bHidden || !Showcase[Side]->Mesh->IsVisible())
	{
		// the left one faces right, the right one left (its mirror image), turned towards the camera
		Showcase[Side]->SetCharacter(Info, kTint[Side], Side == 0, Turn[Side]);
		if (Views[Side])
		{
			// (this picture is blended from many before it: without a cut the one before shows through the new one)
			Views[Side]->GetCaptureComponent2D()->bCameraCutThisFrame = true;
		}
	}
}

void ASDSelectGameMode::Lock(int32 Side)
{
	if (!Roster[Cursor[Side]].IsPlayable())
	{
		return;
	}
	bLocked[Side] = true;
	SelectScreen->ShowLocked(Side, true);
	const float Taunt = Showcase[Side]->PlayTaunt();
	FocusSide = Side;
	FocusLeft = FMath::Max(kMinTaunt, Taunt + 0.2f);
	if (bVersusCpu && Side == 0)
	{
		ShowHovered(1);   // the computer's side appears
		SelectScreen->ShowCursor(1, Cursor[1]);
	}
}

void ASDSelectGameMode::Unlock(int32 Side)
{
	bLocked[Side] = false;
	SelectScreen->ShowLocked(Side, false);
	Showcase[Side]->PlayIdle();
	if (FocusSide == Side)
	{
		FocusLeft = 0.f;
	}
	if (bVersusCpu && Side == 0)
	{
		ShowHovered(1);   // the computer's side goes again
	}
}

int32* ASDSelectGameMode::Choice(EStep Of)
{
	switch (Of)
	{
	case EStep::Level: return &LevelCursor;
	case EStep::Stage: return &StageCursor;
	default: return nullptr;
	}
}

int32 ASDSelectGameMode::Choices(EStep Of) const
{
	switch (Of)
	{
	case EStep::Level: return bCpuFights ? USDLevelPicker::kLevels : 0;
	case EStep::Stage: return Places.Num();
	default: return 0;
	}
}

ASDSelectGameMode::EStep ASDSelectGameMode::Beside(EStep From, int32 Way) const
{
	int32 At = int32(From) + Way;
	while (At > int32(EStep::Fighters) && At < int32(EStep::Done) && Choices(EStep(At)) < 2)
	{
		At += Way;
	}
	return EStep(FMath::Clamp(At, int32(EStep::Fighters), int32(EStep::Done)));
}

void ASDSelectGameMode::ShowChoice(EStep Of, bool bShow)
{
	switch (Of)
	{
	case EStep::Level: SelectScreen->ShowLevel(bShow ? LevelCursor : -1); break;
	case EStep::Stage: SelectScreen->ShowStage(bShow ? StageCursor : -1); break;
	default: break;
	}
}

void ASDSelectGameMode::GoTo(EStep Next)
{
	ShowChoice(Step, false);
	Step = Next;
	StepTime = 0.f;
	ShowChoice(Step, true);
	if (Step == EStep::Done)
	{
		bVersus = true;
		VersusLeft = kVersusTime;
		SelectScreen->ShowVersus();
	}
}

void ASDSelectGameMode::OnStripInput(int32 Player, ESDMenuInput Input)
{
	// against the computer the player picks it; with two players, either
	if (bVersusCpu && Player != 0)
	{
		return;
	}
	auto Move = [this](int32 By)
	{
		int32& Now = *Choice(Step);
		Now = (Now + By + Choices(Step)) % Choices(Step);
		ShowChoice(Step, true);
	};
	switch (Input)
	{
	case ESDMenuInput::Up:
	case ESDMenuInput::Left:
	case ESDMenuInput::PrevTab: Move(-1); break;
	case ESDMenuInput::Down:
	case ESDMenuInput::Right:
	case ESDMenuInput::NextTab: Move(+1); break;
	case ESDMenuInput::Confirm: GoTo(Beside(Step, +1)); break;
	case ESDMenuInput::Back:
		GoTo(Beside(Step, -1));
		if (Step == EStep::Fighters)
		{
			// the last choice undone (against the computer, its fighter; else the player's own)
			Unlock(bVersusCpu ? 1 : Player);
		}
		break;
	default: break;
	}
}

void ASDSelectGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Preload.Advance();
	Time += DeltaSeconds;
	if (HoverNext >= 0 && Time > 2.f)
	{
		MoveCursor(0, HoverNext - Cursor[0]);
		HoverNext = -1;
	}
	if (AutoLock > 0 && Time > 1.5f && !bLocked[0])
	{
		Lock(0);
	}
	if (AutoLock > 1 && Time > 4.f && bLocked[0] && !bLocked[1])
	{
		Lock(1);
	}
	if (FocusLeft > 0.f)
	{
		FocusLeft -= DeltaSeconds;
		if (FocusLeft <= 0.f)
		{
			FocusSide = -1;
		}
	}
	// both chosen and the last taunt over: what is left to choose, then "VS", then the fight
	if (Step == EStep::Fighters && bLocked[0] && bLocked[1] && FocusSide < 0)
	{
		GoTo(Beside(Step, +1));
	}
	if (Choice(Step))
	{
		StepTime += DeltaSeconds;
		if (StepTime > 3.f && (AutoLock == 2 || (AutoLock == 4 && Step == EStep::Level)))
		{
			GoTo(Beside(Step, +1));
		}
	}
	if (bVersus)
	{
		VersusLeft -= DeltaSeconds;
		if (VersusLeft <= 0.f)
		{
			bVersus = false;   // (once)
			bLocked[0] = bLocked[1] = false;
			Step = EStep::Fighters;
			StartFight();
		}
	}
	UpdateViews(DeltaSeconds);
}

void ASDSelectGameMode::UpdateViews(float DeltaSeconds)
{
	for (int32 s = 0; s < 2; ++s)
	{
		ASDShowcaseFighter* F = Showcase[s];
		if (!F || !Views[s])
		{
			continue;
		}
		// chosen: turned to face the other side, from the waist up; still choosing: the face, close. The
		// body turns till its face looks that far from the camera towards the middle (left: +X, right: -X);
		// not while it taunts, which may spin it
		const bool bChosen = bLocked[s] || bVersus;
		const double Side = s == 0 ? -1.0 : 1.0;
		const double Want = 90.0 + Side * (bChosen ? kFaceOffTurn : kFrontTurn);
		const FVector Face = F->FaceFacing();
		if (!Face.IsNearlyZero() && !(FocusSide == s && FocusLeft > 0.f))
		{
			const double Off = FMath::FindDeltaAngleDegrees(Face.Rotation().Yaw, Want);
			Turn[s] += static_cast<float>(Side * Off * FMath::Min(1.0, DeltaSeconds * 5.0));
		}
		F->SetFacing(s == 0, Turn[s]);

		// the head (followed slowly, so a taunt does not shake the picture)
		if (F->Mesh->IsVisible() && F->Mesh->GetSkeletalMeshAsset())
		{
			const FVector Now = F->HeadLocation();
			Head[s] = Head[s].Z < 0.0 ? Now : FMath::VInterpTo(Head[s], Now, DeltaSeconds, 1.5f);
		}
		const FVector H = Head[s].Z < 0.0 ? kStage[s] + FVector(0.0, 0.0, 160.0) : Head[s];
		const double Middle = H.Z - (bChosen ? kFarBelowHead : kNearBelowHead - ASDShowcaseFighter::NumberOf(F->GetCharacterId(), TEXT("closeUpLift")));
		const double X = H.X + (s == 0 ? kOutwards : -kOutwards);
		const FVector At(X, kStage[s].Y + (bChosen ? kFarDistance : kNearDistance), Middle - kCameraBelow);
		const FVector Look(X, kStage[s].Y, Middle);

		USceneCaptureComponent2D* C = Views[s]->GetCaptureComponent2D();
		const FVector Pos = FMath::VInterpTo(Views[s]->GetActorLocation(), At, DeltaSeconds, 4.f);
		const FRotator Rot = FMath::RInterpTo(Views[s]->GetActorRotation(), (Look - Pos).Rotation(), DeltaSeconds, 6.f);
		Views[s]->SetActorLocationAndRotation(Pos, Rot);
		C->FOVAngle = FMath::FInterpTo(C->FOVAngle, bChosen ? kFarFov : kNearFov, DeltaSeconds, 4.f);
		// the texture streamer knows only the player's camera: told of this one too, it streams the close-up's
		// textures in at the size this picture shows them (else they stay a size or two down and look rough)
		if (const UTextureRenderTarget2D* Target = C->TextureTarget)
		{
			const float Width = float(Target->SizeX);
			IStreamingManager::Get().AddViewInformation(Pos, Width, Width / FMath::Tan(FMath::DegreesToRadians(C->FOVAngle) / 2.f));
		}
	}
}

void ASDSelectGameMode::StartFight()
{
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (!GI)
	{
		return;
	}
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.bVersusCpu = bVersusCpu;
	Setup.Characters[0] = Roster[Cursor[0]].Id;
	Setup.Characters[1] = Roster[Cursor[1]].Id;
	Setup.CpuLevel = LevelCursor;
	if (bCpuFights)
	{
		FSDSettings::Get().SetCpuLevel(LevelCursor);
	}
	Setup.Stage = Places.IsValidIndex(StageCursor) ? FString(Places[StageCursor]->Id) : FString(FSDPlace::Main);
	GI->SetMatchSetup(Setup);
	GI->OpenScreen(ESDScreen::Fight);
}
