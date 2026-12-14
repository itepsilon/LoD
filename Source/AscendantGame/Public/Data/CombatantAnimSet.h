#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "Engine/DataAsset.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/PackageName.h"
#include "UObject/SoftObjectPtr.h"
#include "CombatantAnimSet.generated.h"

UENUM(BlueprintType)
enum class EBattleAnimCue : uint8
{
	Idle,
	AscendedIdle,
	RunForward,
	ReturnHome,
	SlashA,
	SlashB,
	StrikeFinisher,
	DialSlash,
	WhiffRecoil,
	EnemyAttack,
	EnemyHeavyAttack,
	CounterAttack,
	EnemyBuff,
	HitLight,
	HitHeavy,
	DefendLoop,
	AscendTransform,
	VictoryLoop,
	DefeatCollapse,
	SlashSpin,
	SlashThrust,
	SlashUppercut,
	SlashLeapSlam,
	SlashKick
};

ASCENDANTGAME_API bool IsLoopingBattleAnimCue(EBattleAnimCue InCue);
ASCENDANTGAME_API FName BattleAnimCueToTag(EBattleAnimCue InCue);
ASCENDANTGAME_API EBattleAnimCue BattleAnimCueFromTag(FName InTag);

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FBattleAnimClipSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TSoftObjectPtr<UAnimSequence> Sequence;

	/** Normalized [0..1] contact frame aligned to Beat.TargetTime on strike clips. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation", meta=(ClampMin="0.05", ClampMax="0.95"))
	float ImpactNormalizedTime = 0.45f;
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UCombatantAnimSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TMap<EBattleAnimCue, FBattleAnimClipSpec> Clips;

	/** Optional unarmed exploration clips used on the Field while the weapon is sheathed on the hero's back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation|Field")
	TSoftObjectPtr<UAnimSequence> FieldIdleClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation|Field")
	TSoftObjectPtr<UAnimSequence> FieldWalkClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation|Field")
	TSoftObjectPtr<UAnimSequence> FieldRunClip;

	/** Optional impatient waiting fidget clip played on the Field after prolonged idle; unset returns nullptr. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation|Field")
	TSoftObjectPtr<UAnimSequence> FieldIdleFidgetClip;

	UFUNCTION(BlueprintCallable, Category="Animation")
	void SetSkeletalMesh(USkeletalMesh* InMesh);

	UFUNCTION(BlueprintCallable, Category="Animation")
	void SetClip(EBattleAnimCue InCue, UAnimSequence* InSequence, float InImpactNormalizedTime = 0.45f);

	UFUNCTION(BlueprintCallable, Category="Animation|Field")
	void SetFieldClips(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun, UAnimSequence* InIdleFidget = nullptr);

	USkeletalMesh* ResolveSkeletalMesh() const;

	/** Resolves InCue using the spec fallback chain; writes clamped ImpactNormalizedTime when OutImpactNormalizedTime is non-null. */
	UAnimSequence* ResolveClip(EBattleAnimCue InCue, float* OutImpactNormalizedTime = nullptr) const;

	/** Resolves optional Field exploration clips, falling back cleanly to battle Idle / RunForward clips. */
	UAnimSequence* ResolveFieldIdleClip() const;
	UAnimSequence* ResolveFieldWalkClip() const;
	UAnimSequence* ResolveFieldRunClip() const;

	/** Resolves optional Field waiting fidget clip; returns nullptr when unset without falling back to FieldIdleClip. */
	UAnimSequence* ResolveFieldIdleFidgetClip() const;

	/** Resolves all non-null clips in this set and appends unique strong references to OutClips for GC rooting. */
	void CollectPreloadedClips(TArray<TObjectPtr<UAnimSequence>>& OutClips) const;
};

namespace AscendantAnimData
{
	/** Resolves a soft object reference without logging missing-package warnings when the package does not exist. */
	template <typename TAsset>
	inline TAsset* ResolveSoftAssetQuietly(const TSoftObjectPtr<TAsset>& SoftPtr)
	{
		if (SoftPtr.IsNull())
		{
			return nullptr;
		}
		if (TAsset* Existing = SoftPtr.Get())
		{
			return Existing;
		}
		const FString PackageName = SoftPtr.ToSoftObjectPath().GetLongPackageName();
		if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
		{
			return nullptr;
		}
		return SoftPtr.LoadSynchronous();
	}
}
