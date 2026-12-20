#include "SDMovePair.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ASDMovePair::ASDMovePair()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto MakeBody = [this](const TCHAR* Name)
	{
		USkeletalMeshComponent* Body = CreateDefaultSubobject<USkeletalMeshComponent>(Name);
		Body->SetupAttachment(RootComponent);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetCastShadow(false);
		Body->PrimaryComponentTick.bStartWithTickEnabled = false;   // posed by hand (Show)
		Body->bDisableClothSimulation = true;
		return Body;
	};
	Attacker = MakeBody(TEXT("Attacker"));
	Victim = MakeBody(TEXT("Victim"));
	const auto MakeHand = [this](const TCHAR* Name, FName Bone)
	{
		UStaticMeshComponent* Hand = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Hand->SetupAttachment(Attacker, Bone);
		Hand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hand->SetCastShadow(false);
		return Hand;
	};
	RightHand = MakeHand(TEXT("RightHand"), TEXT("hand_r"));
	LeftHand = MakeHand(TEXT("LeftHand"), TEXT("hand_l"));
}

void ASDMovePair::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Arrange();
}

void ASDMovePair::BeginPlay()
{
	Super::BeginPlay();
	Arrange();
}

void ASDMovePair::Arrange()
{
	// the mannequin faces +Y in its own space: the attacker faces +X, the victim it or away from it
	Attacker->SetSkeletalMeshAsset(AttackerMesh);
	Attacker->SetRelativeLocationAndRotation(FVector(-0.5 * Distance, 0.0, 0.0), FRotator(0.0, -90.0, 0.0));
	Victim->SetSkeletalMeshAsset(VictimMesh);
	Victim->SetRelativeLocationAndRotation(FVector(0.5 * Distance, 0.0, 0.0), FRotator(0.0, bFromBehind ? -90.0 : 90.0, 0.0));
	Give(RightHand, Weapon, RightGrip);
	Give(LeftHand, bTwoWeapons ? Weapon.Get() : nullptr, LeftGrip);
	bArranged = true;
}

void ASDMovePair::Give(UStaticMeshComponent* Hand, UStaticMesh* Held, const FTransform& At)
{
	Hand->SetStaticMesh(Held);
	Hand->SetRelativeTransform(At);
}

void ASDMovePair::Tick(float DeltaSeconds)
{
	// -sdpairat=X,Y,Z,Yaw[,Pitch] (testing): the fly-about camera stands there, looking that way (once)
	static bool bParked = false;
	// -sdpairtour=X:Y,X:Y,... (testing): the camera goes from one pair (its X and Y) to the next every 2.4 s
	FString Tour;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdpairtour="), Tour, false))
	{
		TArray<FString> Stops;
		Tour.ParseIntoArray(Stops, TEXT(","));
		APlayerController* Player = GetWorld()->GetFirstPlayerController();
		static double Start = -1.0;
		if (Player && Player->GetPawn() && Stops.Num() > 0)
		{
			if (Start < 0.0)
			{
				Start = GetWorld()->GetTimeSeconds() + 3.0;   // (the map comes up first)
			}
			const int32 At = FMath::Clamp(int32((GetWorld()->GetTimeSeconds() - Start) / 2.4), 0, Stops.Num() - 1);
			TArray<FString> XY;
			Stops[At].ParseIntoArray(XY, TEXT(":"));
			if (XY.Num() >= 2)
			{
				Player->GetPawn()->SetActorLocation(FVector(FCString::Atod(*XY[0]), FCString::Atod(*XY[1]) - 270.0, 150.0));
				Player->SetControlRotation(FRotator(-4.0, 90.0, 0.0));
			}
		}
	}
	FString At;
	if (!bParked && FParse::Value(FCommandLine::Get(), TEXT("sdpairat="), At, false))
	{
		TArray<FString> P;
		At.ParseIntoArray(P, TEXT(","));
		APlayerController* Player = GetWorld()->GetFirstPlayerController();
		if (P.Num() >= 4 && Player && Player->GetPawn())
		{
			Player->GetPawn()->SetActorLocation(FVector(FCString::Atod(*P[0]), FCString::Atod(*P[1]), FCString::Atod(*P[2])));
			Player->SetControlRotation(FRotator(P.Num() > 4 ? FCString::Atod(*P[4]) : -5.0, FCString::Atod(*P[3]), 0.0));
			bParked = true;
		}
	}
	Super::Tick(DeltaSeconds);
	if (!bArranged)   // (loaded with its map in the editor: nothing has put it together yet)
	{
		Arrange();
	}
	const float Length = FMath::Max(AttackerClip ? AttackerClip->GetPlayLength() : 0.f, VictimClip ? VictimClip->GetPlayLength() : 0.f);
	Time = FMath::Fmod(Time + DeltaSeconds, Length + Rest + UE_KINDA_SMALL_NUMBER);
	if (Attacker->WasRecentlyRendered(0.5f) || Victim->WasRecentlyRendered(0.5f))
	{
		Show(Attacker, AttackerClip, Time);
		Show(Victim, VictimClip, Time);
	}
}

void ASDMovePair::Show(USkeletalMeshComponent* Body, const UAnimSequence* Clip, float Time)
{
	if (!Clip || !Body->GetSkeletalMeshAsset())
	{
		return;
	}
	UAnimSingleNodeInstance* Player = Body->GetSingleNodeInstance();
	if (!Player || Player->GetCurrentAsset() != Clip)
	{
		Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Body->SetAnimation(const_cast<UAnimSequence*>(Clip));
		Player = Body->GetSingleNodeInstance();
		if (!Player)
		{
			return;
		}
		// the body goes where its clip takes it
		Player->SetRootMotionMode(ERootMotionMode::NoRootMotionExtraction);
		Player->SetPlaying(false);
	}
	Player->SetPosition(FMath::Min(Time, Clip->GetPlayLength()), false);
	Body->TickAnimation(0.f, false);
	Body->RefreshBoneTransforms();
}
