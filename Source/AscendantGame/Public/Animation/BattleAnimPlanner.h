#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"
#include "Data/CombatantAnimSet.h"

struct ASCENDANTGAME_API FBattleAnimClipMetrics
{
	float DurationSeconds = 0.60f;
	float ImpactNormalizedTime = 0.45f;
};

using FBattleAnimMetricsQuery = TFunction<FBattleAnimClipMetrics(EBattleAnimCue)>;

struct ASCENDANTGAME_API FBattleAnimPoseSample
{
	EBattleAnimCue ActiveCue = EBattleAnimCue::Idle;
	float ActiveNormalizedTime = 0.0f;
	bool bActiveLooping = true;

	EBattleAnimCue PreviousCue = EBattleAnimCue::Idle;
	float PreviousNormalizedTime = 0.0f;
	bool bPreviousLooping = true;

	float BlendAlpha = 1.0f;
};

/**
 * Pure-C++ UObject-free combatant animation state machine & beat-warped strike choreographer.
 */
class ASCENDANTGAME_API FBattleAnimPlanner
{
public:
	void Reset(FBattleAnimMetricsQuery InMetricsQuery = nullptr);

	void BeginChainStrike(const TArray<double>& InBeatTargetTimes, const TArray<EBattleAnimCue>& InBeatAnimCues = {});
	void SyncChainStrike(double InDisplayTime, bool bInHitStop);
	void NotifyBeatJudged(int32 InBeatIndex, EBeatResult InResult, double InDisplayTime);

	void BeginAscendedStrike(int32 InMaxPresses);
	void NotifyDialJudged(int32 InPressIndex, bool bInHit);
	void EndStrike(float InReturnHomeDuration);

	void NotifyMoveForward(float InDuration);
	void NotifyReturnHome(float InDuration);
	void NotifyEnemyAttack(bool bInHeavy, float InDuration = 0.38f);
	void NotifyCounterAttack(float InDuration = 0.35f);
	void NotifyEnemyBuff(float InDuration = 0.55f);
	void NotifyHitReaction(bool bInHeavy);

	void SetDefending(bool bInDefending);
	void SetAscended(bool bInAscended);
	void NotifyVictory();
	void NotifyDefeat();
	void NotifyRevive();

	void Tick(float InUndilatedDeltaSeconds, bool bInHitStop);
	const FBattleAnimPoseSample& GetCurrentSample() const { return Sample; }

private:
	enum class EMode : uint8
	{
		BaseLoop,
		OneShot,
		ChainDash,
		ChainWindup,
		ChainContactHold,
		DefeatedClamp
	};

	FBattleAnimClipMetrics QueryMetrics(EBattleAnimCue InCue) const;
	EBattleAnimCue GetBaseLoopCue() const;
	EBattleAnimCue SelectChainBeatCue(int32 InBeatIndex) const;
	void TransitionToCue(EBattleAnimCue InCue, float InStartNormalizedTime, bool bInLooping, float InCrossfadeSeconds);
	void StartOneShot(
		EBattleAnimCue InCue,
		float InStartNormalizedTime,
		float InEndNormalizedTime,
		float InDurationSeconds,
		float InCrossfadeSeconds,
		bool bInClampAtEnd = false);
	void EnterBaseLoop(float InCrossfadeSeconds);
	void BeginNextBeatWindup(double InReleaseDisplayTime);
	void UpdateChainWindupCursor(double InDisplayTime);

	FBattleAnimMetricsQuery MetricsQuery;
	FBattleAnimPoseSample Sample;

	EMode Mode = EMode::BaseLoop;
	float CrossfadeDuration = 0.08f;

	// Persistent state flags
	bool bDefending = false;
	bool bAscended = false;
	bool bCelebrating = false;
	bool bDefeated = false;

	// One-shot playback state
	float OneShotStartNorm = 0.0f;
	float OneShotEndNorm = 1.0f;
	float OneShotElapsed = 0.0f;
	float OneShotDuration = 0.30f;
	bool bOneShotClampAtEnd = false;

	// Chain Strike beat-warping state
	TArray<double> ChainBeatTargets;
	TArray<EBattleAnimCue> ChainBeatCues;
	double ChainDashEndTime = 0.25;
	double CurrentWindupStartTime = 0.25;
	int32 ActiveBeatIndex = 0;
	int32 PendingNextBeatIndex = INDEX_NONE;
	bool bChainFollowThroughPending = false;
	float ContactHoldImpactNorm = 0.45f;

	// Ascended Strike dial state
	int32 DialMaxPresses = 0;
	int32 DialHitsLanded = 0;
};
