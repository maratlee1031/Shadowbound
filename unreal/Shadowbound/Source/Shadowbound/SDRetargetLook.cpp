#include "SDRetargetLook.h"

#include "Animation/AnimInstanceProxy.h"
#include "AnimationRuntime.h"
#include "AnimNodes/AnimNode_RetargetPoseFromMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Retargeter/IKRetargeter.h"

namespace
{
// The engine's retarget node, run as the whole of the model's animation: its source is the component the model is
// attached to (the body playing the clips)
struct FSDRetargetProxy : public FAnimInstanceProxy
{
	explicit FSDRetargetProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	FAnimNode_RetargetPoseFromMesh Node;
	TArray<FSDClosedFist> Fists;
	float ByAngles = 0.f;
	TObjectPtr<UIKRetargeter> Started = nullptr;   // the retargeter the node was set going with

	void Start(UAnimInstance* Instance)
	{
		Started = CastChecked<USDRetargetAnimInstance>(Instance)->Retargeter;
		Node.RetargetFrom = ERetargetSourceMode::ParentSkeletalMeshComponent;
		Node.IKRetargeterAsset = Started;
		FAnimationInitializeContext Context(this);
		Node.Initialize_AnyThread(Context);
	}

	virtual void Initialize(UAnimInstance* Instance) override
	{
		FAnimInstanceProxy::Initialize(Instance);
		Start(Instance);
	}

	virtual void CacheBones() override
	{
		FAnimInstanceProxy::CacheBones();
		FAnimationCacheBonesContext Context(this);
		Node.CacheBones_AnyThread(Context);
	}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		// (the retargeter is given after the instance is made)
		if (Started != CastChecked<USDRetargetAnimInstance>(Instance)->Retargeter)
		{
			Start(Instance);
		}
		Fists = CastChecked<USDRetargetAnimInstance>(Instance)->ClosedFists();
		ByAngles = CastChecked<USDRetargetAnimInstance>(Instance)->ByAngles;
		Node.PreUpdate(Instance);
	}

	virtual void UpdateAnimationNode(const FAnimationUpdateContext& Context) override
	{
		Node.Update_AnyThread(Context);
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		// (the node sets its profile's "IK off" itself, by this: -1 is on at every level of detail, below it off at all)
		Node.LODThresholdForIK = ByAngles >= 1.f ? -2 : INDEX_NONE;
		Node.Evaluate_AnyThread(Output);
		if (ByAngles > 0.f && ByAngles < 1.f)
		{
			FPoseContext Placed(Output), Bent(Output);
			Placed = Output;
			Node.LODThresholdForIK = -2;
			Node.Evaluate_AnyThread(Bent);
			FAnimationPoseData Out(Output);
			FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(Placed), FAnimationPoseData(Bent), 1.f - ByAngles, Out);
		}
		for (const FSDClosedFist& Fist : Fists)
		{
			Fist.Apply(Output);
		}
		return true;
	}
};
}

FAnimInstanceProxy* USDRetargetAnimInstance::CreateAnimInstanceProxy()
{
	return new FSDRetargetProxy(this);
}

void USDRetargetAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
	delete static_cast<FSDRetargetProxy*>(Proxy);
}

USkeletalMeshComponent* USDRetargetAnimInstance::Dress(USkeletalMeshComponent* Body, const FString& ModelPath, const FString& RetargeterPath)
{
	if (!Body || ModelPath.IsEmpty())
	{
		return nullptr;
	}
	USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, *ModelPath);
	UIKRetargeter* Rig = LoadObject<UIKRetargeter>(nullptr, *RetargeterPath);
	if (!Model || !Rig)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] missing model %s or its retargeter %s"), *ModelPath, *RetargeterPath);
		return nullptr;
	}
	USkeletalMeshComponent* Look = NewObject<USkeletalMeshComponent>(Body->GetOwner());
	Look->SetSkeletalMeshAsset(Model);
	Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look->bDisableClothSimulation = true;   // (mirrored, as the body is: see ASDFighterActor's constructor)
	Look->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Look->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Look->SetAnimInstanceClass(USDRetargetAnimInstance::StaticClass());
	Look->SetupAttachment(Body);
	// posed after the body: from its pose of this frame
	Look->PrimaryComponentTick.AddPrerequisite(Body, Body->PrimaryComponentTick);
	Look->RegisterComponent();
	if (USDRetargetAnimInstance* Anim = Cast<USDRetargetAnimInstance>(Look->GetAnimInstance()))
	{
		Anim->Retargeter = Rig;
	}
	// the body goes on being posed and read (it is still "visible"), only not drawn
	Body->SetRenderInMainPass(false);
	Body->SetRenderInDepthPass(false);
	Body->SetCastShadow(false);
	return Look;
}

void USDRetargetAnimInstance::Undress(USkeletalMeshComponent* Body, TObjectPtr<USkeletalMeshComponent>& Look)
{
	if (Look)
	{
		Look->DestroyComponent();
		Look = nullptr;
	}
	if (Body)
	{
		Body->SetRenderInMainPass(true);
		Body->SetRenderInDepthPass(true);
		Body->SetCastShadow(true);
	}
}
