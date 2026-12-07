#include "Data/CombatantAnimSet.h"

namespace
{
	constexpr float MinImpactNormalized = 0.05f;
	constexpr float MaxImpactNormalized = 0.95f;
	constexpr float DefaultImpactNormalized = 0.45f;

	UAnimSequence* TryResolveDirectClip(
		const TMap<EBattleAnimCue, FBattleAnimClipSpec>& InClips,
		EBattleAnimCue InCue,
		float* OutImpactNormalizedTime)
	{
		const FBattleAnimClipSpec* Spec = InClips.Find(InCue);
		if (!Spec)
		{
			return nullptr;
		}
		UAnimSequence* Seq = AscendantAnimData::ResolveSoftAssetQuietly(Spec->Sequence);
		if (!Seq)
		{
			return nullptr;
		}
		if (OutImpactNormalizedTime)
		{
			*OutImpactNormalizedTime = FMath::Clamp(Spec->ImpactNormalizedTime, MinImpactNormalized, MaxImpactNormalized);
		}
		return Seq;
	}
}

bool IsLoopingBattleAnimCue(EBattleAnimCue InCue)
{
	switch (InCue)
	{
	case EBattleAnimCue::Idle:
	case EBattleAnimCue::AscendedIdle:
	case EBattleAnimCue::RunForward:
	case EBattleAnimCue::DefendLoop:
	case EBattleAnimCue::VictoryLoop:
		return true;
	default:
		return false;
	}
}

void UCombatantAnimSet::SetSkeletalMesh(USkeletalMesh* InMesh)
{
	SkeletalMesh = TSoftObjectPtr<USkeletalMesh>(InMesh);
}

void UCombatantAnimSet::SetClip(EBattleAnimCue InCue, UAnimSequence* InSequence, float InImpactNormalizedTime)
{
	if (!InSequence)
	{
		Clips.Remove(InCue);
		return;
	}

	FBattleAnimClipSpec Spec;
	Spec.Sequence = TSoftObjectPtr<UAnimSequence>(InSequence);
	Spec.ImpactNormalizedTime = FMath::Clamp(InImpactNormalizedTime, MinImpactNormalized, MaxImpactNormalized);
	Clips.Add(InCue, Spec);
}

USkeletalMesh* UCombatantAnimSet::ResolveSkeletalMesh() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(SkeletalMesh);
}

UAnimSequence* UCombatantAnimSet::ResolveClip(EBattleAnimCue InCue, float* OutImpactNormalizedTime) const
{
	if (OutImpactNormalizedTime)
	{
		*OutImpactNormalizedTime = DefaultImpactNormalized;
	}

	if (UAnimSequence* Direct = TryResolveDirectClip(Clips, InCue, OutImpactNormalizedTime))
	{
		return Direct;
	}

	switch (InCue)
	{
	case EBattleAnimCue::AscendedIdle:
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::SlashB:
	case EBattleAnimCue::StrikeFinisher:
	case EBattleAnimCue::DialSlash:
		if (UAnimSequence* SlashA = TryResolveDirectClip(Clips, EBattleAnimCue::SlashA, OutImpactNormalizedTime))
		{
			return SlashA;
		}
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::EnemyHeavyAttack:
	case EBattleAnimCue::CounterAttack:
		if (UAnimSequence* EnemyAtk = TryResolveDirectClip(Clips, EBattleAnimCue::EnemyAttack, OutImpactNormalizedTime))
		{
			return EnemyAtk;
		}
		if (UAnimSequence* SlashA = TryResolveDirectClip(Clips, EBattleAnimCue::SlashA, OutImpactNormalizedTime))
		{
			return SlashA;
		}
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::EnemyAttack:
		if (UAnimSequence* SlashA = TryResolveDirectClip(Clips, EBattleAnimCue::SlashA, OutImpactNormalizedTime))
		{
			return SlashA;
		}
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::HitHeavy:
		if (UAnimSequence* HitLight = TryResolveDirectClip(Clips, EBattleAnimCue::HitLight, OutImpactNormalizedTime))
		{
			return HitLight;
		}
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::Idle:
		return nullptr;

	default:
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);
	}
}

void UCombatantAnimSet::CollectPreloadedClips(TArray<TObjectPtr<UAnimSequence>>& OutClips) const
{
	for (const TPair<EBattleAnimCue, FBattleAnimClipSpec>& Pair : Clips)
	{
		if (UAnimSequence* Seq = AscendantAnimData::ResolveSoftAssetQuietly(Pair.Value.Sequence))
		{
			OutClips.AddUnique(Seq);
		}
	}
}
