#include "Animation/BattleAnimPlanner.h"

namespace
{
	constexpr float CrossfadeActionSeconds = 0.08f;
	constexpr float CrossfadeChainStepSeconds = 0.06f;
	constexpr float CrossfadeReturnBaseSeconds = 0.14f;
	constexpr double MaxDashDurationSeconds = 0.25;
	constexpr double MinBeatLeadBeforeDashEnd = 0.15;
	constexpr double MinWindupWindowSeconds = 0.12;
	constexpr float FollowThroughDurationSeconds = 0.28f;
	constexpr float WhiffRecoilDurationSeconds = 0.32f;
	constexpr float DialSwingDurationSeconds = 0.22f;
	constexpr float AscendTransformDurationSeconds = 0.85f;
	constexpr float DefeatCollapseDurationSeconds = 0.65f;
}

void FBattleAnimPlanner::Reset(FBattleAnimMetricsQuery InMetricsQuery)
{
	MetricsQuery = MoveTemp(InMetricsQuery);
	Sample = FBattleAnimPoseSample();
	Mode = EMode::BaseLoop;
	CrossfadeDuration = CrossfadeActionSeconds;

	bDefending = false;
	bAscended = false;
	bCelebrating = false;
	bDefeated = false;

	OneShotStartNorm = 0.0f;
	OneShotEndNorm = 1.0f;
	OneShotElapsed = 0.0f;
	OneShotDuration = 0.30f;
	bOneShotClampAtEnd = false;

	ChainBeatTargets.Reset();
	ChainBeatCues.Reset();
	ChainDashEndTime = MaxDashDurationSeconds;
	CurrentWindupStartTime = MaxDashDurationSeconds;
	ActiveBeatIndex = 0;
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;
	ContactHoldImpactNorm = 0.45f;

	DialMaxPresses = 0;
	DialHitsLanded = 0;
}

FBattleAnimClipMetrics FBattleAnimPlanner::QueryMetrics(EBattleAnimCue InCue) const
{
	FBattleAnimClipMetrics Metrics;
	if (MetricsQuery)
	{
		Metrics = MetricsQuery(InCue);
	}
	Metrics.DurationSeconds = FMath::Max(0.10f, Metrics.DurationSeconds);
	Metrics.ImpactNormalizedTime = FMath::Clamp(Metrics.ImpactNormalizedTime, 0.05f, 0.95f);
	return Metrics;
}

EBattleAnimCue FBattleAnimPlanner::GetBaseLoopCue() const
{
	if (bDefeated)
	{
		return EBattleAnimCue::DefeatCollapse;
	}
	if (bCelebrating)
	{
		return EBattleAnimCue::VictoryLoop;
	}
	if (bDefending)
	{
		return EBattleAnimCue::DefendLoop;
	}
	if (bAscended)
	{
		return EBattleAnimCue::AscendedIdle;
	}
	return EBattleAnimCue::Idle;
}

EBattleAnimCue FBattleAnimPlanner::SelectChainBeatCue(int32 InBeatIndex) const
{
	if (ChainBeatCues.IsValidIndex(InBeatIndex) && ChainBeatCues[InBeatIndex] != EBattleAnimCue::Idle)
	{
		return ChainBeatCues[InBeatIndex];
	}
	const int32 NumBeats = ChainBeatTargets.Num();
	if (NumBeats >= 2 && InBeatIndex == NumBeats - 1)
	{
		return EBattleAnimCue::StrikeFinisher;
	}
	return ((InBeatIndex % 2) == 0) ? EBattleAnimCue::SlashA : EBattleAnimCue::SlashB;
}

void FBattleAnimPlanner::TransitionToCue(
	EBattleAnimCue InCue,
	float InStartNormalizedTime,
	bool bInLooping,
	float InCrossfadeSeconds)
{
	Sample.PreviousCue = Sample.ActiveCue;
	Sample.PreviousNormalizedTime = Sample.ActiveNormalizedTime;
	Sample.bPreviousLooping = Sample.bActiveLooping;

	Sample.ActiveCue = InCue;
	Sample.ActiveNormalizedTime = FMath::Clamp(InStartNormalizedTime, 0.0f, 1.0f);
	Sample.bActiveLooping = bInLooping;

	CrossfadeDuration = FMath::Max(0.0f, InCrossfadeSeconds);
	Sample.BlendAlpha = (CrossfadeDuration > 1e-4f) ? 0.0f : 1.0f;
}

void FBattleAnimPlanner::StartOneShot(
	EBattleAnimCue InCue,
	float InStartNormalizedTime,
	float InEndNormalizedTime,
	float InDurationSeconds,
	float InCrossfadeSeconds,
	bool bInClampAtEnd)
{
	OneShotStartNorm = FMath::Clamp(InStartNormalizedTime, 0.0f, 1.0f);
	OneShotEndNorm = FMath::Clamp(InEndNormalizedTime, OneShotStartNorm, 1.0f);
	OneShotElapsed = 0.0f;
	OneShotDuration = FMath::Max(0.05f, InDurationSeconds);
	bOneShotClampAtEnd = bInClampAtEnd;
	Mode = EMode::OneShot;
	TransitionToCue(InCue, OneShotStartNorm, false, InCrossfadeSeconds);
}

void FBattleAnimPlanner::EnterBaseLoop(float InCrossfadeSeconds)
{
	if (bDefeated)
	{
		Mode = EMode::DefeatedClamp;
		Sample.ActiveCue = EBattleAnimCue::DefeatCollapse;
		Sample.ActiveNormalizedTime = 1.0f;
		Sample.bActiveLooping = false;
		return;
	}
	Mode = EMode::BaseLoop;
	const EBattleAnimCue BaseCue = GetBaseLoopCue();
	if (Sample.ActiveCue != BaseCue)
	{
		TransitionToCue(BaseCue, 0.0f, IsLoopingBattleAnimCue(BaseCue), InCrossfadeSeconds);
	}
	else
	{
		Sample.bActiveLooping = IsLoopingBattleAnimCue(BaseCue);
	}
}

void FBattleAnimPlanner::BeginChainStrike(const TArray<double>& InBeatTargetTimes, const TArray<EBattleAnimCue>& InBeatAnimCues)
{
	if (bDefeated)
	{
		return;
	}
	ChainBeatTargets = InBeatTargetTimes;
	ChainBeatCues = InBeatAnimCues;
	ActiveBeatIndex = 0;
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;

	if (ChainBeatTargets.Num() == 0)
	{
		EnterBaseLoop(CrossfadeActionSeconds);
		return;
	}

	ChainDashEndTime = FMath::Max(0.0, FMath::Min(MaxDashDurationSeconds, ChainBeatTargets[0] - MinBeatLeadBeforeDashEnd));
	CurrentWindupStartTime = ChainDashEndTime;

	if (ChainDashEndTime > 1e-4)
	{
		Mode = EMode::ChainDash;
		TransitionToCue(EBattleAnimCue::RunForward, 0.0f, true, CrossfadeActionSeconds);
	}
	else
	{
		Mode = EMode::ChainWindup;
		TransitionToCue(SelectChainBeatCue(0), 0.0f, false, CrossfadeActionSeconds);
	}
}

void FBattleAnimPlanner::BeginNextBeatWindup(double InReleaseDisplayTime)
{
	ActiveBeatIndex = PendingNextBeatIndex;
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;

	if (!ChainBeatTargets.IsValidIndex(ActiveBeatIndex))
	{
		EnterBaseLoop(CrossfadeReturnBaseSeconds);
		return;
	}

	const double NextTargetTime = ChainBeatTargets[ActiveBeatIndex];
	CurrentWindupStartTime = FMath::Min(InReleaseDisplayTime, NextTargetTime - MinWindupWindowSeconds);
	Mode = EMode::ChainWindup;
	TransitionToCue(SelectChainBeatCue(ActiveBeatIndex), 0.0f, false, CrossfadeChainStepSeconds);
	UpdateChainWindupCursor(InReleaseDisplayTime);
}

void FBattleAnimPlanner::UpdateChainWindupCursor(double InDisplayTime)
{
	if (!ChainBeatTargets.IsValidIndex(ActiveBeatIndex))
	{
		return;
	}

	const EBattleAnimCue Cue = SelectChainBeatCue(ActiveBeatIndex);
	const float ImpactNorm = QueryMetrics(Cue).ImpactNormalizedTime;
	const double TargetTime = ChainBeatTargets[ActiveBeatIndex];
	const double WindupStart = FMath::Min(CurrentWindupStartTime, TargetTime - MinWindupWindowSeconds);

	if (InDisplayTime <= TargetTime)
	{
		const double Span = FMath::Max(0.05, TargetTime - WindupStart);
		const double Alpha = FMath::Clamp((InDisplayTime - WindupStart) / Span, 0.0, 1.0);
		Sample.ActiveNormalizedTime = static_cast<float>(Alpha) * ImpactNorm;
	}
	else
	{
		const double LateAlpha = FMath::Clamp((InDisplayTime - TargetTime) / 0.15, 0.0, 1.0);
		const float TensionCap = FMath::Min(ImpactNorm + 0.06f, 0.95f);
		Sample.ActiveNormalizedTime = FMath::Lerp(ImpactNorm, TensionCap, static_cast<float>(LateAlpha));
	}
}

void FBattleAnimPlanner::SyncChainStrike(double InDisplayTime, bool bInHitStop)
{
	if (bDefeated || ChainBeatTargets.Num() == 0)
	{
		return;
	}

	if (Mode == EMode::ChainContactHold)
	{
		if (bInHitStop)
		{
			Sample.ActiveNormalizedTime = ContactHoldImpactNorm;
			return;
		}
		if (PendingNextBeatIndex != INDEX_NONE && ChainBeatTargets.IsValidIndex(PendingNextBeatIndex))
		{
			BeginNextBeatWindup(InDisplayTime);
		}
		else if (bChainFollowThroughPending)
		{
			bChainFollowThroughPending = false;
			StartOneShot(
				Sample.ActiveCue,
				ContactHoldImpactNorm,
				1.0f,
				FollowThroughDurationSeconds,
				0.0f,
				false);
		}
		return;
	}

	if (bInHitStop)
	{
		return;
	}

	if (Mode == EMode::ChainDash)
	{
		if (InDisplayTime < ChainDashEndTime)
		{
			return;
		}
		Mode = EMode::ChainWindup;
		CurrentWindupStartTime = ChainDashEndTime;
		TransitionToCue(SelectChainBeatCue(ActiveBeatIndex), 0.0f, false, CrossfadeActionSeconds);
	}

	if (Mode == EMode::ChainWindup)
	{
		UpdateChainWindupCursor(InDisplayTime);
	}
}

void FBattleAnimPlanner::NotifyBeatJudged(int32 InBeatIndex, EBeatResult InResult, double InDisplayTime)
{
	if (bDefeated)
	{
		return;
	}

	if (InResult == EBeatResult::Miss)
	{
		PendingNextBeatIndex = INDEX_NONE;
		bChainFollowThroughPending = false;
		StartOneShot(EBattleAnimCue::WhiffRecoil, 0.0f, 1.0f, WhiffRecoilDurationSeconds, CrossfadeChainStepSeconds, false);
		return;
	}

	const int32 EffectiveBeatIndex = ChainBeatTargets.IsValidIndex(InBeatIndex) ? InBeatIndex : ActiveBeatIndex;
	const EBattleAnimCue Cue = SelectChainBeatCue(EffectiveBeatIndex);
	const float ImpactNorm = QueryMetrics(Cue).ImpactNormalizedTime;
	if (Sample.ActiveCue != Cue)
	{
		TransitionToCue(Cue, ImpactNorm, false, 0.0f);
	}
	else
	{
		CrossfadeDuration = 0.0f;
		Sample.BlendAlpha = 1.0f;
	}
	ContactHoldImpactNorm = FMath::Max(Sample.ActiveNormalizedTime, ImpactNorm);
	Sample.ActiveNormalizedTime = ContactHoldImpactNorm;
	Sample.bActiveLooping = false;

	const bool bHasNextBeat = ChainBeatTargets.IsValidIndex(EffectiveBeatIndex + 1);
	PendingNextBeatIndex = bHasNextBeat ? (EffectiveBeatIndex + 1) : INDEX_NONE;
	bChainFollowThroughPending = !bHasNextBeat;
	Mode = EMode::ChainContactHold;
	(void)InDisplayTime;
}

void FBattleAnimPlanner::BeginAscendedStrike(int32 InMaxPresses)
{
	if (bDefeated)
	{
		return;
	}
	ChainBeatTargets.Reset();
	ChainBeatCues.Reset();
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;
	DialMaxPresses = FMath::Max(1, InMaxPresses);
	DialHitsLanded = 0;
	StartOneShot(EBattleAnimCue::RunForward, 0.0f, 1.0f, static_cast<float>(MaxDashDurationSeconds), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyDialJudged(int32 InPressIndex, bool bInHit)
{
	(void)InPressIndex;
	if (bDefeated)
	{
		return;
	}
	if (!bInHit)
	{
		StartOneShot(EBattleAnimCue::WhiffRecoil, 0.0f, 1.0f, WhiffRecoilDurationSeconds, CrossfadeChainStepSeconds, false);
		return;
	}

	const bool bIsFinalDialHit = (DialMaxPresses >= 2) && (DialHitsLanded + 1 >= DialMaxPresses);
	const EBattleAnimCue Cue = bIsFinalDialHit
		? EBattleAnimCue::StrikeFinisher
		: (((DialHitsLanded % 2) == 0) ? EBattleAnimCue::DialSlash : EBattleAnimCue::SlashB);
	++DialHitsLanded;

	const float ImpactNorm = QueryMetrics(Cue).ImpactNormalizedTime;
	StartOneShot(Cue, ImpactNorm, 1.0f, DialSwingDurationSeconds, 0.0f, false);
}

void FBattleAnimPlanner::EndStrike(float InReturnHomeDuration)
{
	ChainBeatTargets.Reset();
	ChainBeatCues.Reset();
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;
	if (bDefeated)
	{
		return;
	}
	NotifyReturnHome(InReturnHomeDuration);
}

void FBattleAnimPlanner::NotifyMoveForward(float InDuration)
{
	if (bDefeated || Mode == EMode::ChainDash || Mode == EMode::ChainWindup || Mode == EMode::ChainContactHold)
	{
		return;
	}
	StartOneShot(EBattleAnimCue::RunForward, 0.0f, 1.0f, FMath::Max(0.10f, InDuration), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyReturnHome(float InDuration)
{
	if (bDefeated)
	{
		return;
	}
	StartOneShot(EBattleAnimCue::ReturnHome, 0.0f, 1.0f, FMath::Max(0.12f, InDuration), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyEnemyAttack(bool bInHeavy, float InDuration)
{
	if (bDefeated)
	{
		return;
	}
	const EBattleAnimCue Cue = bInHeavy ? EBattleAnimCue::EnemyHeavyAttack : EBattleAnimCue::EnemyAttack;
	StartOneShot(Cue, 0.0f, 1.0f, FMath::Max(0.20f, InDuration), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyCounterAttack(float InDuration)
{
	if (bDefeated)
	{
		return;
	}
	StartOneShot(EBattleAnimCue::CounterAttack, 0.0f, 1.0f, FMath::Max(0.20f, InDuration), CrossfadeChainStepSeconds, false);
}

void FBattleAnimPlanner::NotifyEnemyBuff(float InDuration)
{
	if (bDefeated)
	{
		return;
	}
	StartOneShot(EBattleAnimCue::EnemyBuff, 0.0f, 1.0f, FMath::Max(0.30f, InDuration), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyHitReaction(bool bInHeavy)
{
	if (bDefeated)
	{
		return;
	}
	const EBattleAnimCue Cue = bInHeavy ? EBattleAnimCue::HitHeavy : EBattleAnimCue::HitLight;
	StartOneShot(Cue, 0.0f, 1.0f, bInHeavy ? 0.34f : 0.24f, CrossfadeChainStepSeconds, false);
}

void FBattleAnimPlanner::SetDefending(bool bInDefending)
{
	bDefending = bInDefending;
	if (!bDefeated && Mode == EMode::BaseLoop)
	{
		EnterBaseLoop(bDefending ? CrossfadeActionSeconds : CrossfadeReturnBaseSeconds);
	}
}

void FBattleAnimPlanner::SetAscended(bool bInAscended)
{
	const bool bWasAscended = bAscended;
	bAscended = bInAscended;
	if (bDefeated)
	{
		return;
	}
	if (bAscended && !bWasAscended)
	{
		StartOneShot(EBattleAnimCue::AscendTransform, 0.0f, 1.0f, AscendTransformDurationSeconds, CrossfadeActionSeconds, false);
	}
	else if (!bAscended && bWasAscended && Mode == EMode::BaseLoop)
	{
		EnterBaseLoop(CrossfadeReturnBaseSeconds);
	}
}

void FBattleAnimPlanner::NotifyVictory()
{
	if (bDefeated)
	{
		return;
	}
	bCelebrating = true;
	EnterBaseLoop(CrossfadeReturnBaseSeconds);
}

void FBattleAnimPlanner::NotifyDefeat()
{
	if (bDefeated)
	{
		return;
	}
	bDefeated = true;
	bDefending = false;
	bCelebrating = false;
	ChainBeatTargets.Reset();
	ChainBeatCues.Reset();
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;
	StartOneShot(EBattleAnimCue::DefeatCollapse, 0.0f, 1.0f, DefeatCollapseDurationSeconds, CrossfadeActionSeconds, true);
}

void FBattleAnimPlanner::NotifyRevive()
{
	if (!bDefeated)
	{
		return;
	}
	bDefeated = false;
	EnterBaseLoop(0.20f);
}

void FBattleAnimPlanner::Tick(float InUndilatedDeltaSeconds, bool bInHitStop)
{
	if (InUndilatedDeltaSeconds <= 0.0f)
	{
		return;
	}

	if (!bInHitStop && Sample.BlendAlpha < 1.0f)
	{
		if (CrossfadeDuration <= 1e-4f)
		{
			Sample.BlendAlpha = 1.0f;
		}
		else
		{
			Sample.BlendAlpha = FMath::Clamp(Sample.BlendAlpha + (InUndilatedDeltaSeconds / CrossfadeDuration), 0.0f, 1.0f);
		}
	}

	if (bInHitStop)
	{
		return;
	}

	if (Mode == EMode::ChainContactHold && bChainFollowThroughPending)
	{
		// If the final beat finished hit-stop while Flow is already in Presenting (so SyncChainStrike is no longer called),
		// begin the follow-through directly from Tick before advancing OneShot below.
		bChainFollowThroughPending = false;
		StartOneShot(
			Sample.ActiveCue,
			ContactHoldImpactNorm,
			1.0f,
			FollowThroughDurationSeconds,
			0.0f,
			false);
	}

	switch (Mode)
	{
	case EMode::BaseLoop:
	case EMode::ChainDash:
	{
		const float Duration = QueryMetrics(Sample.ActiveCue).DurationSeconds;
		Sample.ActiveNormalizedTime = FMath::Fmod(Sample.ActiveNormalizedTime + (InUndilatedDeltaSeconds / Duration), 1.0f);
		if (Sample.ActiveNormalizedTime < 0.0f)
		{
			Sample.ActiveNormalizedTime += 1.0f;
		}
		break;
	}

	case EMode::ChainContactHold:
		break;

	case EMode::OneShot:
	{
		OneShotElapsed += InUndilatedDeltaSeconds;
		const float Progress = FMath::Clamp(OneShotElapsed / OneShotDuration, 0.0f, 1.0f);
		Sample.ActiveNormalizedTime = FMath::Lerp(OneShotStartNorm, OneShotEndNorm, Progress);
		if (OneShotElapsed >= OneShotDuration)
		{
			if (bOneShotClampAtEnd)
			{
				Sample.ActiveNormalizedTime = OneShotEndNorm;
				Mode = EMode::DefeatedClamp;
			}
			else
			{
				EnterBaseLoop(CrossfadeReturnBaseSeconds);
			}
		}
		break;
	}

	case EMode::ChainWindup:
	case EMode::DefeatedClamp:
	default:
		break;
	}
}
