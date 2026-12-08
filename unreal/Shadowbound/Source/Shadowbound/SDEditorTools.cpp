#include "SDEditorTools.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSystem.h"
#include "ReferenceSkeleton.h"

bool USDEditorTools::ReplaceAnimSkeleton(UAnimSequence* Anim, USkeleton* Skeleton)
{
#if WITH_EDITOR
	if (!Anim || !Skeleton)
	{
		return false;
	}
	const bool bOk = Anim->ReplaceSkeleton(Skeleton, false);
	Anim->MarkPackageDirty();
	return bOk;
#else
	return false;
#endif
}

FString USDEditorTools::BoneNames(USkeleton* Skeleton)
{
	if (!Skeleton)
	{
		return FString();
	}
	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	TArray<FString> Names;
	for (int32 i = 0; i < Ref.GetNum(); ++i)
	{
		Names.Add(Ref.GetBoneName(i).ToString());
	}
	return FString::Join(Names, TEXT(","));
}

int32 USDEditorTools::UseSkeletonBoneLengths(USkeleton* Skeleton)
{
#if WITH_EDITOR
	if (!Skeleton)
	{
		return 0;
	}
	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	int32 Set = 0;
	for (int32 i = 0; i < Ref.GetNum(); ++i)
	{
		const FString Name = Ref.GetBoneName(i).ToString();
		const bool bMoves = i == 0 || Name == TEXT("pelvis") || Name.StartsWith(TEXT("ik_"));
		Skeleton->SetBoneTranslationRetargetingMode(i, bMoves ? EBoneTranslationRetargetingMode::Animation : EBoneTranslationRetargetingMode::Skeleton, false);
		++Set;
	}
	Skeleton->MarkPackageDirty();
	return Set;
#else
	return 0;
#endif
}

int32 USDEditorTools::UseAnimationBoneLengths(USkeleton* Skeleton)
{
#if WITH_EDITOR
	if (!Skeleton)
	{
		return 0;
	}
	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	for (int32 i = 0; i < Ref.GetNum(); ++i)
	{
		Skeleton->SetBoneTranslationRetargetingMode(i, EBoneTranslationRetargetingMode::Animation, false);
	}
	Skeleton->MarkPackageDirty();
	return Ref.GetNum();
#else
	return 0;
#endif
}

TArray<FString> USDEditorTools::SetEmitterLocalSpace(UNiagaraSystem* System, bool bLocal, const TArray<FString>& OnlyNames)
{
	TArray<FString> Changed;
#if WITH_EDITOR
	if (!System)
	{
		return Changed;
	}
	System->Modify();
	for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		const FString Name = Handle.GetName().ToString();
		if (OnlyNames.Num() > 0 && !OnlyNames.Contains(Name))
		{
			continue;
		}
		FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
		if (!Data || Data->bLocalSpace == bLocal)
		{
			continue;
		}
		if (UNiagaraEmitter* Emitter = Handle.GetInstance().Emitter)
		{
			Emitter->Modify();
		}
		Data->bLocalSpace = bLocal;
		Changed.Add(Name);
	}
	if (Changed.Num() > 0)
	{
		System->RequestCompile(true);
		System->WaitForCompilationComplete(true, false);
		System->MarkPackageDirty();
	}
#endif
	return Changed;
}
