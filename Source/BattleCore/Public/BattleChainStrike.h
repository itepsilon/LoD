#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "BattleTypes.h"
#include "BattleBeatJudge.h"

struct FBeatJudgement
{
	int32 BeatIndex = INDEX_NONE;
	EBeatResult Result = EBeatResult::Miss;
	bool bCounterBeat = false;
};

/**
 * One Chain Strike in progress. Times are seconds since the Chain Strike began.
 * Any press is judged against the current beat; a Miss ends the chain.
 */
class BATTLECORE_API FChainStrikeRun
{
public:
	FChainStrikeRun(const FChainStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike, int32 InCounterBeatIndex = INDEX_NONE);

	/** Judges the current beat. Returns unset when finished or in auto-strike mode. */
	TOptional<FBeatJudgement> Press(double Time);

	/** Misses beats whose window has closed (manual) or lands due beats as Good (auto-strike). */
	TArray<FBeatJudgement> Tick(double Time);

	bool IsFinished() const { return bFinished; }
	bool IsComplete() const { return bFinished && Landed == Definition.Beats.Num(); }
	int32 GetCurrentBeat() const { return CurrentBeat; }
	int32 NumLanded() const { return Landed; }
	int32 GetCounterBeatIndex() const { return CounterBeatIndex; }
	const FChainStrikeDefinition& GetDefinition() const { return Definition; }
	const FTimingSettings& GetTiming() const { return Timing; }

private:
	FBeatJudgement JudgeCurrent(EBeatResult Result);

	FChainStrikeDefinition Definition;
	FTimingSettings Timing;
	bool bAutoStrike = false;
	int32 CounterBeatIndex = INDEX_NONE;
	int32 CurrentBeat = 0;
	int32 Landed = 0;
	bool bFinished = false;
};
