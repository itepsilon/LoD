#include "Data/CombatantAnimSet.h"

namespace
{
	constexpr float MinImpactNormalized = 0.05f;
	constexpr float MaxImpactNormalized = 0.95f;
	constexpr float DefaultImpactNormalized = 0.45f;

	struct FBattleAnimCueTagEntry
	{
		EBattleAnimCue Cue;
		const TCHAR* TagName;
	};

	constexpr FBattleAnimCueTagEntry CueTagEntries[] = {
		{ EBattleAnimCue::AscendedIdle, TEXT("AscendedIdle") },
		{ EBattleAnimCue::RunForward, TEXT("RunForward") },
		{ EBattleAnimCue::ReturnHome, TEXT("ReturnHome") },
		{ EBattleAnimCue::SlashA, TEXT("SlashA") },
		{ EBattleAnimCue::SlashB, TEXT("SlashB") },
		{ EBattleAnimCue::StrikeFinisher, TEXT("StrikeFinisher") },
		{ EBattleAnimCue::DialSlash, TEXT("DialSlash") },
		{ EBattleAnimCue::WhiffRecoil, TEXT("WhiffRecoil") },
		{ EBattleAnimCue::EnemyAttack, TEXT("EnemyAttack") },
		{ EBattleAnimCue::EnemyHeavyAttack, TEXT("EnemyHeavyAttack") },
		{ EBattleAnimCue::CounterAttack, TEXT("CounterAttack") },
		{ EBattleAnimCue::EnemyBuff, TEXT("EnemyBuff") },
		{ EBattleAnimCue::HitLight, TEXT("HitLight") },
		{ EBattleAnimCue::HitHeavy, TEXT("HitHeavy") },
		{ EBattleAnimCue::DefendLoop, TEXT("DefendLoop") },
		{ EBattleAnimCue::AscendTransform, TEXT("AscendTransform") },
		{ EBattleAnimCue::VictoryLoop, TEXT("VictoryLoop") },
		{ EBattleAnimCue::DefeatCollapse, TEXT("DefeatCollapse") },
		{ EBattleAnimCue::SlashSpin, TEXT("SlashSpin") },
		{ EBattleAnimCue::SlashThrust, TEXT("SlashThrust") },
		{ EBattleAnimCue::SlashUppercut, TEXT("SlashUppercut") },
		{ EBattleAnimCue::SlashLeapSlam, TEXT("SlashLeapSlam") },
		{ EBattleAnimCue::SlashKick, TEXT("SlashKick") }
	};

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

FName BattleAnimCueToTag(EBattleAnimCue InCue)
{
	if (InCue == EBattleAnimCue::Idle)
	{
		return NAME_None;
	}
	for (const FBattleAnimCueTagEntry& Entry : CueTagEntries)
	{
		if (Entry.Cue == InCue)
		{
			return FName(Entry.TagName);
		}
	}
	return NAME_None;
}

EBattleAnimCue BattleAnimCueFromTag(FName InTag)
{
	if (InTag.IsNone())
	{
		return EBattleAnimCue::Idle;
	}
	for (const FBattleAnimCueTagEntry& Entry : CueTagEntries)
	{
		if (FName(Entry.TagName) == InTag)
		{
			return Entry.Cue;
		}
	}
	return EBattleAnimCue::Idle;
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

void UCombatantAnimSet::SetFieldClips(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun, UAnimSequence* InIdleFidget)
{
	FieldIdleClip = InIdle ? TSoftObjectPtr<UAnimSequence>(InIdle) : TSoftObjectPtr<UAnimSequence>();
	FieldWalkClip = InWalk ? TSoftObjectPtr<UAnimSequence>(InWalk) : TSoftObjectPtr<UAnimSequence>();
	FieldRunClip = InRun ? TSoftObjectPtr<UAnimSequence>(InRun) : TSoftObjectPtr<UAnimSequence>();
	FieldIdleFidgetClip = InIdleFidget ? TSoftObjectPtr<UAnimSequence>(InIdleFidget) : TSoftObjectPtr<UAnimSequence>();
}

UAnimSequence* UCombatantAnimSet::ResolveFieldIdleClip() const
{
	if (UAnimSequence* Seq = AscendantAnimData::ResolveSoftAssetQuietly(FieldIdleClip))
	{
		return Seq;
	}
	return ResolveClip(EBattleAnimCue::Idle);
}

UAnimSequence* UCombatantAnimSet::ResolveFieldWalkClip() const
{
	if (UAnimSequence* Seq = AscendantAnimData::ResolveSoftAssetQuietly(FieldWalkClip))
	{
		return Seq;
	}
	return ResolveFieldRunClip();
}

UAnimSequence* UCombatantAnimSet::ResolveFieldRunClip() const
{
	if (UAnimSequence* Seq = AscendantAnimData::ResolveSoftAssetQuietly(FieldRunClip))
	{
		return Seq;
	}
	return ResolveClip(EBattleAnimCue::RunForward);
}

UAnimSequence* UCombatantAnimSet::ResolveFieldIdleFidgetClip() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(FieldIdleFidgetClip);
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

	case EBattleAnimCue::SlashLeapSlam:
		if (UAnimSequence* Finisher = TryResolveDirectClip(Clips, EBattleAnimCue::StrikeFinisher, OutImpactNormalizedTime))
		{
			return Finisher;
		}
		[[fallthrough]];

	case EBattleAnimCue::SlashB:
	case EBattleAnimCue::StrikeFinisher:
	case EBattleAnimCue::DialSlash:
	case EBattleAnimCue::SlashSpin:
	case EBattleAnimCue::SlashThrust:
	case EBattleAnimCue::SlashUppercut:
	case EBattleAnimCue::SlashKick:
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
	const TSoftObjectPtr<UAnimSequence>* FieldClips[] = { &FieldIdleClip, &FieldIdleFidgetClip, &FieldWalkClip, &FieldRunClip };
	for (const TSoftObjectPtr<UAnimSequence>* SoftPtr : FieldClips)
	{
		if (UAnimSequence* Seq = AscendantAnimData::ResolveSoftAssetQuietly(*SoftPtr))
		{
			OutClips.AddUnique(Seq);
		}
	}
}
