#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Templates/Atomic.h"
#include "BattleAnimInstance.generated.h"

class UAnimSequenceBase;

/**
 * Game-thread pose request passed to UBattleAnimInstance for evaluation and crossfading.
 */
USTRUCT()
struct ASCENDANTGAME_API FBattleAnimPoseRequest
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> ActiveSequence = nullptr;

	float ActiveTimeSeconds = 0.0f;
	bool bActiveLooping = true;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> PreviousSequence = nullptr;

	float PreviousTimeSeconds = 0.0f;
	bool bPreviousLooping = true;

	float BlendAlpha = 1.0f;
};

/**
 * Worker-thread proxy that evaluates and blends requested UAnimSequenceBase clips into FPoseContext.
 */
USTRUCT()
struct ASCENDANTGAME_API FBattleAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

public:
	FBattleAnimInstanceProxy() = default;
	explicit FBattleAnimInstanceProxy(UAnimInstance* InAnimInstance)
		: FAnimInstanceProxy(InAnimInstance)
	{
	}
	FBattleAnimInstanceProxy(const FBattleAnimInstanceProxy& Other)
		: FAnimInstanceProxy(Other)
		, ActiveSeq(Other.ActiveSeq)
		, ActiveTime(Other.ActiveTime)
		, bActiveLooping(Other.bActiveLooping)
		, PrevSeq(Other.PrevSeq)
		, PrevTime(Other.PrevTime)
		, bPrevLooping(Other.bPrevLooping)
		, BlendAlpha(Other.BlendAlpha)
		, EvaluationCount(Other.EvaluationCount.Load())
	{
	}
	FBattleAnimInstanceProxy(FBattleAnimInstanceProxy&& Other)
		: FAnimInstanceProxy(Other)
		, ActiveSeq(Other.ActiveSeq)
		, ActiveTime(Other.ActiveTime)
		, bActiveLooping(Other.bActiveLooping)
		, PrevSeq(Other.PrevSeq)
		, PrevTime(Other.PrevTime)
		, bPrevLooping(Other.bPrevLooping)
		, BlendAlpha(Other.BlendAlpha)
		, EvaluationCount(Other.EvaluationCount.Load())
	{
	}
	FBattleAnimInstanceProxy& operator=(const FBattleAnimInstanceProxy& Other)
	{
		if (this != &Other)
		{
			FAnimInstanceProxy::operator=(Other);
			ActiveSeq = Other.ActiveSeq;
			ActiveTime = Other.ActiveTime;
			bActiveLooping = Other.bActiveLooping;
			PrevSeq = Other.PrevSeq;
			PrevTime = Other.PrevTime;
			bPrevLooping = Other.bPrevLooping;
			BlendAlpha = Other.BlendAlpha;
			EvaluationCount.Store(Other.EvaluationCount.Load());
		}
		return *this;
	}
	FBattleAnimInstanceProxy& operator=(FBattleAnimInstanceProxy&& Other)
	{
		if (this != &Other)
		{
			FAnimInstanceProxy::operator=(MoveTemp(Other));
			ActiveSeq = Other.ActiveSeq;
			ActiveTime = Other.ActiveTime;
			bActiveLooping = Other.bActiveLooping;
			PrevSeq = Other.PrevSeq;
			PrevTime = Other.PrevTime;
			bPrevLooping = Other.bPrevLooping;
			BlendAlpha = Other.BlendAlpha;
			EvaluationCount.Store(Other.EvaluationCount.Load());
		}
		return *this;
	}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	void IncrementEvaluationCount() { ++EvaluationCount; }
	uint32 GetEvaluationCount() const { return EvaluationCount.Load(); }

private:
	const UAnimSequenceBase* ActiveSeq = nullptr;
	float ActiveTime = 0.0f;
	bool bActiveLooping = true;

	const UAnimSequenceBase* PrevSeq = nullptr;
	float PrevTime = 0.0f;
	bool bPrevLooping = true;

	float BlendAlpha = 1.0f;
	TAtomic<uint32> EvaluationCount{ 0 };
};

/**
 * Pure-C++ UAnimInstance that evaluates and crossfades UAnimSequence clips without any AnimBlueprint graph.
 */
UCLASS(Transient)
class ASCENDANTGAME_API UBattleAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Updates the pending pose request, clamping times >= 0 and BlendAlpha into [0, 1]. */
	void SetPoseRequest(const FBattleAnimPoseRequest& InRequest);

	/** Returns the latest clamped pose request. */
	const FBattleAnimPoseRequest& GetPoseRequest() const { return PendingRequest; }

	/** Returns the number of times FBattleAnimInstanceProxy::Evaluate has run. */
	uint32 GetEvaluationCount() const;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	UPROPERTY(Transient)
	FBattleAnimPoseRequest PendingRequest;

	FBattleAnimInstanceProxy BattleProxy;
	bool bProxyInitialized = false;
};
