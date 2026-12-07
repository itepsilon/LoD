#include "Animation/BattleAnimInstance.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAsset.h"

namespace
{
	const UAnimSequenceBase* ValidateSequenceForMesh(
		const UAnimSequenceBase* InSequence,
		const USkinnedAsset* InSkinnedAsset)
	{
		if (!InSequence || !InSkinnedAsset)
		{
			return nullptr;
		}
		const USkeleton* SeqSkeleton = InSequence->GetSkeleton();
		if (!SeqSkeleton || !SeqSkeleton->IsCompatibleMesh(InSkinnedAsset))
		{
			return nullptr;
		}
		return InSequence;
	}
}

void FBattleAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	ActiveSeq = nullptr;
	PrevSeq = nullptr;
	ActiveTime = 0.0f;
	PrevTime = 0.0f;
	bActiveLooping = true;
	bPrevLooping = true;
	BlendAlpha = 1.0f;

	const UBattleAnimInstance* BattleAnim = Cast<UBattleAnimInstance>(InAnimInstance);
	if (!BattleAnim)
	{
		return;
	}

	const USkeletalMeshComponent* SkelComp = BattleAnim->GetSkelMeshComponent();
	const USkinnedAsset* SkinnedAsset = SkelComp ? SkelComp->GetSkinnedAsset() : nullptr;
	if (!SkinnedAsset)
	{
		return;
	}

	const FBattleAnimPoseRequest& Req = BattleAnim->GetPoseRequest();
	ActiveSeq = ValidateSequenceForMesh(Req.ActiveSequence.Get(), SkinnedAsset);
	ActiveTime = FMath::Max(0.0f, Req.ActiveTimeSeconds);
	bActiveLooping = Req.bActiveLooping;

	PrevSeq = ValidateSequenceForMesh(Req.PreviousSequence.Get(), SkinnedAsset);
	PrevTime = FMath::Max(0.0f, Req.PreviousTimeSeconds);
	bPrevLooping = Req.bPreviousLooping;

	BlendAlpha = FMath::Clamp(Req.BlendAlpha, 0.0f, 1.0f);
}

bool FBattleAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	IncrementEvaluationCount();
	Output.ResetToRefPose();

	if (!ActiveSeq)
	{
		return true;
	}

	FAnimationPoseData ActivePoseData(Output);
	const FAnimExtractContext ActiveContext(
		static_cast<double>(ActiveTime),
		/*InbExtractRootMotion=*/false,
		FDeltaTimeRecord(),
		bActiveLooping);

	if (PrevSeq && BlendAlpha < 0.999f)
	{
		const FAnimExtractContext PrevContext(
			static_cast<double>(PrevTime),
			/*InbExtractRootMotion=*/false,
			FDeltaTimeRecord(),
			bPrevLooping);

		if (BlendAlpha <= 0.001f)
		{
			PrevSeq->GetAnimationPose(ActivePoseData, PrevContext);
			return true;
		}

		// BlendTwoPosesTogether forbids aliasing OutAnimationPoseData with either source pose.
		FPoseContext ActivePoseContext(Output);
		ActivePoseContext.ResetToRefPose();
		FAnimationPoseData ActiveSourcePoseData(ActivePoseContext);
		ActiveSeq->GetAnimationPose(ActiveSourcePoseData, ActiveContext);

		FPoseContext PrevPoseContext(Output);
		PrevPoseContext.ResetToRefPose();
		FAnimationPoseData PrevPoseData(PrevPoseContext);
		PrevSeq->GetAnimationPose(PrevPoseData, PrevContext);

		FAnimationRuntime::BlendTwoPosesTogether(
			PrevPoseData,
			ActiveSourcePoseData,
			1.0f - BlendAlpha,
			ActivePoseData);
		return true;
	}

	ActiveSeq->GetAnimationPose(ActivePoseData, ActiveContext);
	return true;
}

void UBattleAnimInstance::SetPoseRequest(const FBattleAnimPoseRequest& InRequest)
{
	PendingRequest = InRequest;
	PendingRequest.ActiveTimeSeconds = FMath::Max(0.0f, PendingRequest.ActiveTimeSeconds);
	PendingRequest.PreviousTimeSeconds = FMath::Max(0.0f, PendingRequest.PreviousTimeSeconds);
	PendingRequest.BlendAlpha = FMath::Clamp(PendingRequest.BlendAlpha, 0.0f, 1.0f);
}

uint32 UBattleAnimInstance::GetEvaluationCount() const
{
	if (!bProxyInitialized)
	{
		return 0u;
	}
	if (IsInGameThread())
	{
		return GetProxyOnGameThread<FBattleAnimInstanceProxy>().GetEvaluationCount();
	}
	return BattleProxy.GetEvaluationCount();
}

FAnimInstanceProxy* UBattleAnimInstance::CreateAnimInstanceProxy()
{
	BattleProxy = FBattleAnimInstanceProxy(this);
	bProxyInitialized = true;
	return &BattleProxy;
}

void UBattleAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	(void)InProxy;
	bProxyInitialized = false;
}
