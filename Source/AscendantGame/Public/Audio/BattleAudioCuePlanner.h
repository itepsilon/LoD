#pragma once

#include "CoreMinimal.h"
#include "Battle/BattleFlow.h"
#include "Data/BattleJuiceTheme.h"

struct ASCENDANTGAME_API FBattleSoundRequest
{
	EBattleSoundCue Cue = EBattleSoundCue::BattleStart;
	float VolumeMultiplier = 1.0f;
	float PitchMultiplier = 1.0f;
	int32 SourceCombatant = INDEX_NONE;
	bool bAllowAttackOverride = false;
	bool bIsUISound = false;
};

struct ASCENDANTGAME_API FBattleMusicMix
{
	float Base = 0.0f;
	float Strike = 0.0f;
	float Ascended = 0.0f;
};

/**
 * Pure-C++ UObject-free planner for rhythmic combat cues, combo pitch progression, and 3-stem dynamic battle music.
 */
class ASCENDANTGAME_API FBattleAudioCuePlanner
{
public:
	static constexpr double NormalAnticipationLead = 0.18;
	static constexpr double CounterAnticipationLead = 0.28;
	static constexpr float AttackHalfLifeSeconds = 0.20f;
	static constexpr float ReleaseHalfLifeSeconds = 0.45f;

	static float ComboPitchForLandedIndex(int32 InLandedIndex);
	static FBattleMusicMix ComputeTargetMusicMix(EBattleFlowState InFlowState, const FBattleSimulation& InSim);
	static FBattleMusicMix StepMusicMix(const FBattleMusicMix& InCurrent, const FBattleMusicMix& InTarget, float InDeltaSeconds);

	void Reset();
	void PlanForEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim, TArray<FBattleSoundRequest>& OutRequests);
	void TickChainStrike(
		const FChainStrikeRun& InRun,
		double InDisplayTime,
		bool bInAudioGuideEnabled,
		bool bInAutoStrike,
		TArray<FBattleSoundRequest>& OutRequests);
	void TickDialStrike(
		const FAscendedStrikeRun& InRun,
		double InDisplayTime,
		bool bInAudioGuideEnabled,
		bool bInAutoStrike,
		TArray<FBattleSoundRequest>& OutRequests);

private:
	static float StepChannel(float Current, float Target, float DeltaSeconds);

	uint64 AnticipatedBeatMask = 0;
	int32 LandedInCurrentStrike = 0;
	bool bWasNeedleInZone = false;
	bool bPendingCounterRetaliation = false;
};
