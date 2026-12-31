#include "SDSelectGameMode.h"
#include "SDSounds.h"

#include "SDControls.h"
#include "SDSettings.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDShowcaseFighter.h"
#include "SDSelectWidget.h"
#include "SDOnline.h"
#include "SDVoteBoard.h"

namespace
{
	// online: what the rounds can be
	struct FRules { int32 Rounds, Seconds; const TCHAR* Big; const TCHAR* Name; const TCHAR* Note; };
	const FRules kRules[] = {
		{1, 60, TEXT("1"), TEXT("Sudden"), TEXT("One round, 60 seconds")},
		{2, 90, TEXT("3"), TEXT("Classic"), TEXT("Best of three, 90 seconds")},
		{3, 90, TEXT("5"), TEXT("Long war"), TEXT("Best of five, 90 seconds")},
		{2, 0, TEXT("--"), TEXT("No clock"), TEXT("Best of three, to the end")}};
	constexpr float kLeaveFor = 2.5f;

	// one picture of the two, face to face with whoever chooses: a black room, each one's head and shoulders filling its half,
	// half of the face lit by one hard light from the outside (FSDFaceLight), the rest in the dark. The heads are held in
	// their places (the bodies hang from them, whatever the stance); the camera is on +Y
	constexpr double kHeadApart = 26.0;        // cm, each head from the picture's middle
	constexpr double kHeadHeight = 160.0;
	constexpr double kCameraAway = 300.0;
	constexpr double kCameraDown = 40.0;       // under the heads, looking up at them
	constexpr double kHeadUp = 3.0;            // the picture's middle is this far under the heads' bones
	constexpr float kLens = 18.6f;
	constexpr float kLensVersus = 16.8f;        // both chosen: it closes in on them
	constexpr double kSway = 5.0;              // cm the camera drifts to either side
	constexpr float kSoft = 60.f;              // mm (the sensor): shoulders and weapons go out of focus
	constexpr float kKey = 54.f;               // cd
	constexpr float kEdge = 5.f, kEdgeChosen = 18.f;   // its own colour round the dark half; it flares up as it is chosen
	const FLinearColor kTint(0.22f, 0.21f, 0.22f);
	// how far each looks from the camera towards the other: still choosing, and chosen (measured from where the face
	// looks: each stance stands side-on and turns its head its own way)
	constexpr float kFrontTurn = 8.f;
	constexpr float kFaceOffTurn = 26.f;
	constexpr float kStartTurn = 60.f;     // (until the first pose is measured)
	constexpr float kMinTaunt = 1.4f;       // "VS" waits this long after a side chooses
	constexpr float kVersusTime = 2.2f;
	constexpr float kAloneTime = 0.7f;      // (no "VS" to be read)
}

USDScreenWidget* ASDSelectGameMode::CreateScreen()
{
	SelectScreen = CreateWidget<USDSelectWidget>(GetWorld(), USDSelectWidget::StaticClass());
	SelectScreen->Init(Roster, bVersusCpu, Alone());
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
		if (USDOnline* Room = USDOnline::Get(this); Room && Room->HasRoom())
		{
			Online = Room;
		}
		bVersusCpu = !Online && (!GI->HasMatchSetup() || GI->GetMatchSetup().bVersusCpu) && !FParse::Param(FCommandLine::Get(), TEXT("sdversus"));
		bCpuFights = bVersusCpu && !GI->GetMatchSetup().bPractice && !FParse::Param(FCommandLine::Get(), TEXT("sdpractice"));
		LevelCursor = FMath::Clamp(GI->GetMatchSetup().CpuLevel, 0, USDLevelPicker::kLevels - 1);   // (the last match's again)
	}
	FSDControls::Get().SetTwoPlayers(!bVersusCpu && !Online);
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
	if (Online)
	{
		for (int32 s = 0; s < 2; ++s)
		{
			const sd::net::LobbyState* Who = s == Online->Self() ? Online->Mine() : Online->Theirs();
			const int32 At = Who ? Roster.IndexOfByPredicate([Who](const FSDCharacterInfo& C) { return C.IsPlayable() && C.Id == UTF8_TO_TCHAR(Who->hero.c_str()); }) : INDEX_NONE;
			Cursor[s] = At != INDEX_NONE ? At : Cursor[s];
		}
	}
	BuildScene();
	WantAll();
	Super::BeginPlay();   // (creates the screen)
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
	// and every one drawn once behind the loading screen: its materials' shaders are only made as it is first seen, and
	// till then parts of it are missing
	Preload.Start([this] { Rehearse(); }, [this]
	{
		for (ASDShowcaseFighter* F : Rehearsing)
		{
			F->Destroy();
		}
		Rehearsing.Reset();
	});
}

void ASDSelectGameMode::Rehearse()
{
	for (int32 i = 0; i < Roster.Num(); ++i)
	{
		const FVector At((i - 0.5 * (Roster.Num() - 1)) * 50.0, -600.0, 60.0);
		ASDShowcaseFighter* F = GetWorld()->SpawnActor<ASDShowcaseFighter>(At, FRotator::ZeroRotator);
		F->SetCharacter(Roster[i], kTint, i % 2 == 0, kStartTurn);   // (some mirrored, as the right side has them)
		F->SetLitBy(true, true);
		Rehearsing.Add(F);
	}
}

void ASDSelectGameMode::BuildScene()
{
	SpawnLook(0.f, 0.6f);   // (the colours held back)
	const FVector Middle(0.0, 0.0, kHeadHeight - kHeadUp);
	Camera = SpawnCamera(Middle + FVector(0.0, kCameraAway, -kCameraDown), FRotator(0.0, -90.0, 0.0), kLens);
	FPostProcessSettings& S = Camera->GetCameraComponent()->PostProcessSettings;
	S.bOverride_DepthOfFieldFocalDistance = S.bOverride_DepthOfFieldSensorWidth = S.bOverride_BloomIntensity = true;
	S.DepthOfFieldFocalDistance = float(kCameraAway) - 8.f;   // (the face, a little before the head's bone)
	S.DepthOfFieldSensorWidth = kSoft;
	S.BloomIntensity = 0.5f;
	for (int32 s = 0; s < 2; ++s)
	{
		Showcase[s] = GetWorld()->SpawnActor<ASDShowcaseFighter>();
		Lights[s].Make(Camera, 1 + s);
		Turn[s] = kStartTurn;
		ShowHovered(s);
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
	if (Online)
	{
		if (Player == 0) OnOnlineInput(Input);
		return;
	}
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
		USDSounds::Menu(this, Input);
		if (bVersusCpu)
		{
			// back undoes the last choice; with none made it goes back to the title
			if (bLocked[1] && !Alone()) Unlock(1);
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
	USDSounds::Menu(this, ESDMenuInput::Right);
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
	// against the computer its side stays empty until the player has chosen (and altogether when there is nobody to choose for it)
	const bool bHidden = Side == 1 && (Alone() || (bVersusCpu && !bLocked[0]));
	FSDCharacterInfo Info = Roster[Cursor[Side]];
	if (bHidden)
	{
		Info.MeshPath.Empty();
	}
	if (Info.Id != Showcase[Side]->GetCharacterId() || bHidden || !Showcase[Side]->Mesh->IsVisible())
	{
		// the left one faces right, the right one left (its mirror image), turned towards the camera
		Showcase[Side]->SetCharacter(Info, kTint, Side == 0, Turn[Side]);
		Showcase[Side]->SetLitBy(false, Side == 0, Side == 1);   // (its new model and weapons)
		Lights[Side].SetFighter(Info.Id);
		Lit[Side] = 0.f;     // it comes up out of the dark
		bPlaced[Side] = false;
	}
}

void ASDSelectGameMode::Lock(int32 Side)
{
	if (!Roster[Cursor[Side]].IsPlayable())
	{
		return;
	}
	USDSounds::Play(this, TEXT("ui_pick"));
	bLocked[Side] = true;
	SelectScreen->ShowLocked(Side, true);
	// (no taunt: so close it would swing the head out of the picture; the match's opening shows it)
	Flare[Side] = 1.f;
	FocusSide = Side;
	FocusLeft = kMinTaunt;
	if (bVersusCpu && Side == 0)
	{
		if (Alone())
		{
			PickDummy();
		}
		ShowHovered(1);   // the computer's side appears
		SelectScreen->ShowCursor(1, Cursor[1]);
	}
}

void ASDSelectGameMode::PickDummy()
{
	TArray<int32> Others;
	for (int32 i = 0; i < Roster.Num(); ++i)
	{
		if (Roster[i].IsPlayable() && i != Cursor[0]) Others.Add(i);
	}
	if (Others.Num() > 0)
	{
		Cursor[1] = Others[FMath::RandHelper(Others.Num())];
	}
	bLocked[1] = true;
	SelectScreen->ShowLocked(1, true);
}

void ASDSelectGameMode::Unlock(int32 Side)
{
	if (Alone())   // (the dummy goes with the choice it came with)
	{
		Side = 0;
		bLocked[1] = false;
		SelectScreen->ShowLocked(1, false);
	}
	bLocked[Side] = false;
	SelectScreen->ShowLocked(Side, false);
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
		VersusLeft = Alone() ? kAloneTime : kVersusTime;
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
		USDSounds::Menu(this, ESDMenuInput::Right);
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
	case ESDMenuInput::Confirm:
		USDSounds::Menu(this, Input);
		GoTo(Beside(Step, +1));
		break;
	case ESDMenuInput::Back:
		USDSounds::Menu(this, Input);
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
	if (Online)
	{
		TickOnline(DeltaSeconds);
		UpdateView(DeltaSeconds);
		return;
	}
	// both chosen and the last one shown: what is left to choose, then "VS", then the fight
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
	UpdateView(DeltaSeconds);
}

// ---- online ----

FString ASDSelectGameMode::WhoIs(int32 Side) const
{
	const bool bMe = Side == Online->Self();
	const sd::net::LobbyState* Who = bMe ? Online->Mine() : Online->Theirs();
	const FString Name = Who ? FString(UTF8_TO_TCHAR(Who->name.c_str())).ToUpper() : FString();
	return !Name.IsEmpty() ? Name : bMe ? FString(TEXT("YOU")) : FString(TEXT("OPPONENT"));
}

void ASDSelectGameMode::OnOnlineInput(ESDMenuInput Input)
{
	sd::net::LobbyState* Mine = Online->Mine();
	const sd::net::LobbyState* Theirs = Online->Theirs();
	const int32 Self = Online->Self();
	if (!Mine || !Theirs || bGone || Step == EStep::Done)
	{
		return;
	}
	USDVoteBoard* Board = SelectScreen->GetBoard();
	const bool bVoting = Step != EStep::Fighters;
	const int32 At = Step == EStep::Fighters ? 0 : Step == EStep::Stage ? 1 : 2;
	const bool bStands = Mine->chosen > At;
	const int32 Cards = Step == EStep::Stage ? Places.Num() : int32(UE_ARRAY_COUNT(kRules));
	const auto Move = [&](int32 By)
	{
		if (bStands || Board->IsDecided())
		{
			return;
		}
		if (!bVoting)
		{
			MoveCursor(Self, By);
			Mine->hero = TCHAR_TO_UTF8(*Roster[Cursor[Self]].Id);
			return;
		}
		VoteAt = (VoteAt + By + Cards) % Cards;
		if (Step == EStep::Stage)
		{
			Mine->stage = TCHAR_TO_UTF8(Places[VoteAt]->Id);
		}
		else
		{
			Mine->rounds = kRules[VoteAt].Rounds;
			Mine->seconds = kRules[VoteAt].Seconds;
		}
	};
	switch (Input)
	{
	case ESDMenuInput::Left: case ESDMenuInput::PrevTab: Move(-1); break;
	case ESDMenuInput::Right: case ESDMenuInput::NextTab: Move(+1); break;
	case ESDMenuInput::Confirm:
		if (!bStands && (bVoting || Roster[Cursor[Self]].IsPlayable()))
		{
			if (!bVoting) Lock(Self);
			Mine->chosen = At + 1;
		}
		break;
	case ESDMenuInput::Back:
		USDSounds::Menu(this, Input);
		// (the fighter can be taken back while the other one still chooses)
		if (!bVoting && bStands && Theirs->chosen == 0)
		{
			Unlock(Self);
			Mine->chosen = 0;
		}
		else if (LeaveAsked > 0.f)
		{
			bGone = true;
			Online->Leave();
			USDGameInstance::Get(this)->TitlePage = TEXT("online");
			USDGameInstance::Get(this)->OpenScreen(ESDScreen::Title);
		}
		else
		{
			LeaveAsked = kLeaveFor;
		}
		break;
	default: break;
	}
}

void ASDSelectGameMode::OpenVote(EStep Of)
{
	Step = Of;
	TArray<FSDVoteCard> Cards;
	const sd::net::LobbyState* Mine = Online->Mine();
	if (Of == EStep::Stage)
	{
		for (const FSDPlace* P : Places)
		{
			Cards.Add({FString(P->Id) + TEXT("_tall"), FString(), FString(P->Name), FString()});
		}
		VoteAt = FMath::Max(0, Places.IndexOfByPredicate([Mine](const FSDPlace* P) { return Mine->stage == TCHAR_TO_UTF8(P->Id); }));
	}
	else
	{
		VoteAt = 1;
		for (int32 i = 0; i < int32(UE_ARRAY_COUNT(kRules)); ++i)
		{
			Cards.Add({FString(), kRules[i].Big, kRules[i].Name, kRules[i].Note});
			if (kRules[i].Rounds == Mine->rounds && kRules[i].Seconds == Mine->seconds) VoteAt = i;
		}
	}
	SelectScreen->GetBoard()->Open(Of == EStep::Stage ? TEXT("WHERE") : TEXT("HOW LONG"), Cards);
	SelectScreen->ShowBoard(true);
}

void ASDSelectGameMode::TickOnline(float DeltaSeconds)
{
	const sd::net::LobbyState* Mine = Online->Mine();
	const sd::net::LobbyState* Theirs = Online->Theirs();
	if (bGone || Online->InMatch())
	{
		return;
	}
	if (!Mine || !Theirs || !Online->HasRoom())
	{
		bGone = true;
		USDGameInstance::Get(this)->TitlePage = TEXT("online");   // (it says there what went wrong)
		USDGameInstance::Get(this)->OpenScreen(ESDScreen::Title);
		return;
	}
	LeaveAsked = FMath::Max(0.f, LeaveAsked - DeltaSeconds);
	const int32 Self = Online->Self(), Other = 1 - Self;
	USDVoteBoard* Board = SelectScreen->GetBoard();
	SelectScreen->SetWho(Self, FString::Printf(TEXT("%s    YOU"), *WhoIs(Self)));
	SelectScreen->SetWho(Other, FString::Printf(TEXT("%s    %d MS"), *WhoIs(Other), Online->PingMs()));
	const int32 At = Step == EStep::Fighters ? 0 : Step == EStep::Stage ? 1 : 2;
	const FString Leave = LeaveAsked > 0.f ? TEXT("{B}   PRESS AGAIN TO LEAVE THE ROOM") : TEXT("{B}   LEAVE");
	SelectScreen->SetHint(Step == EStep::Done ? FString() : Mine->chosen > At ? FString::Printf(TEXT("WAITING FOR %s          %s"), *WhoIs(Other), !At ? TEXT("{B}   TAKE IT BACK") : *Leave)
		: FString::Printf(TEXT("< >   CHOOSE          {A}   CONFIRM          %s"), *Leave));

	// the other one's fighter
	const int32 Theirs0 = Roster.IndexOfByPredicate([Theirs](const FSDCharacterInfo& C) { return C.IsPlayable() && C.Id == UTF8_TO_TCHAR(Theirs->hero.c_str()); });
	if (Theirs0 != INDEX_NONE && Theirs0 != Cursor[Other])
	{
		Cursor[Other] = Theirs0;
		SelectScreen->ShowCursor(Other, Theirs0);
		ShowHovered(Other);
	}
	if ((Theirs->chosen > 0) != bLocked[Other])
	{
		if (bLocked[Other]) Unlock(Other);
		else Lock(Other);
	}

	const int32 Both = Online->Choosing();
	switch (Step)
	{
	case EStep::Fighters:
		if (Both > 0 && bLocked[0] && bLocked[1] && FocusSide < 0)
		{
			OpenVote(EStep::Stage);
		}
		break;
	case EStep::Stage:
	case EStep::Rounds:
	{
		const bool bStage = Step == EStep::Stage;
		const auto CardOf = [this, bStage](const std::string& Place, int32 Rounds, int32 Seconds)
		{
			if (bStage)
			{
				return FMath::Max(0, Places.IndexOfByPredicate([&Place](const FSDPlace* P) { return Place == TCHAR_TO_UTF8(P->Id); }));
			}
			for (int32 i = 0; i < int32(UE_ARRAY_COUNT(kRules)); ++i)
			{
				if (kRules[i].Rounds == Rounds && kRules[i].Seconds == Seconds) return i;
			}
			return 1;
		};
		const int32 Votes[2] = {CardOf(Mine->stage, Mine->rounds, Mine->seconds), CardOf(Theirs->stage, Theirs->rounds, Theirs->seconds)};
		Board->SetVote(Self, Votes[0], Mine->chosen > At, WhoIs(Self));
		Board->SetVote(Other, Votes[1], Theirs->chosen > At, WhoIs(Other));
		if (Both > At && !Board->IsDecided())
		{
			const sd::net::Session::Voted V = Online->Voted();
			const bool bHosts = bStage ? V.hostsStage : V.hostsRounds;
			Board->Decide(CardOf(V.stage, V.rounds, V.seconds), Votes[0] != Votes[1], WhoIs(bHosts ? 0 : 1));
		}
		if (Board->IsSeen())
		{
			if (bStage)
			{
				OpenVote(EStep::Rounds);
			}
			else
			{
				Board->Close();
				SelectScreen->ShowBoard(false);
				Step = EStep::Done;
				bVersus = true;
				VersusLeft = kVersusTime;
				SelectScreen->ShowVersus();
			}
		}
		break;
	}
	case EStep::Done:
		VersusLeft -= DeltaSeconds;
		if (VersusLeft <= 0.f && !Mine->ready)
		{
			Online->SetReady();   // (the fight opens as both are: USDOnline)
		}
		break;
	default: break;
	}
}

void ASDSelectGameMode::UpdateView(float DeltaSeconds)
{
	for (int32 s = 0; s < 2; ++s)
	{
		ASDShowcaseFighter* F = Showcase[s];
		if (!F)
		{
			continue;
		}
		// the body turns till its face looks that far from the camera towards the middle (left: +X, right: -X)
		const double Side = s == 0 ? -1.0 : 1.0;
		const double Want = 90.0 + Side * ((bLocked[s] || bVersus) && !Alone() ? kFaceOffTurn : kFrontTurn);
		const FVector Face = F->FaceFacing();
		if (!Face.IsNearlyZero())
		{
			const double Off = FMath::FindDeltaAngleDegrees(Face.Rotation().Yaw, Want);
			Turn[s] += static_cast<float>(Side * Off * (bPlaced[s] ? FMath::Min(1.0, DeltaSeconds * 5.0) : 1.0));
		}
		F->SetFacing(s == 0, Turn[s]);
		// its head in its place: at once when it is new, then softly, so it still breathes and sways
		const FVector Head = F->HeadLocation() - F->GetActorLocation();
		Hang[s] = bPlaced[s] ? FMath::Lerp(Hang[s], Head, FMath::Min(1.0, DeltaSeconds * 6.0)) : Head;
		bPlaced[s] = !Face.IsNearlyZero();
		const FVector Place(Alone() ? 0.0 : Side * kHeadApart, 0.0, kHeadHeight);
		F->SetActorLocation(Place - Hang[s]);
		Lit[s] = FMath::Min(1.f, Lit[s] + DeltaSeconds / 0.45f);
		Flare[s] = FMath::FInterpTo(Flare[s], 0.f, DeltaSeconds, 2.5f);
		const float On = FMath::SmoothStep(0.f, 1.f, Lit[s]) * (bPlaced[s] ? 1.f : 0.f);
		Lights[s].Aim(Place + FVector(0.0, 0.0, 6.0), Want, -Side);
		Lights[s].SetStrength(On * kKey * (1.f + 1.5f * Flare[s]), On * (bLocked[s] ? kEdgeChosen : kEdge) * (1.f + 3.f * Flare[s]));
	}
	const FVector Middle(0.0, 0.0, kHeadHeight - kHeadUp);
	const FVector At = Middle + FVector(kSway * FMath::Sin(Time * 0.23), kCameraAway, -kCameraDown);
	Camera->SetActorLocationAndRotation(At, (Middle - At).Rotation());
	UCameraComponent* Lens = Camera->GetCameraComponent();
	Lens->SetFieldOfView(FMath::FInterpTo(Lens->FieldOfView, bVersus ? kLensVersus : kLens, DeltaSeconds, 2.5f));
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
	Setup.bSolo = Setup.bGauntlet = Setup.bOnline = false;
	Setup.RoundsToWin = FSDMatchSetup().RoundsToWin;
	Setup.RoundSeconds = FSDMatchSetup().RoundSeconds;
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
