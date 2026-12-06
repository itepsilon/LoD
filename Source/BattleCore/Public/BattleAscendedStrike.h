#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "BattleTypes.h"
#include "BattleBeatJudge.h"

struct FDialJudgement
{
	int32 PressIndex = INDEX_NONE;
	bool bHit = false;
};

/**
 * Ascended Strike dial in progress. The needle sweeps one revolution per SweepPeriod seconds.
 * Each press must land in a zone and come within one sweep of the previous hit (or the start).
 */
class BATTLECORE_API FAscendedStrikeRun
{
public:
	FAscendedStrikeRun(const FAscendedStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike);

	TOptional<FDialJudgement> Press(double Time);
	TArray<FDialJudgement> Tick(double Time);

	bool IsFinished() const { return bFinished; }
	int32 NumHits() const { return Hits; }
	const FAscendedStrikeDefinition& GetDefinition() const { return Definition; }
	const FTimingSettings& GetTiming() const { return Timing; }
	int32 NumPresses() const { return Presses; }
	/** Multiplier applied to zone widths (Timing Assist), for drawing zones exactly as judged. */
	double ZoneScale() const;

	/** Needle position in [0, 1) for the time shown on screen (no latency offset). */
	double NeedlePosition(double DisplayTime) const;
	bool IsInZone(double Position) const;

private:
	int32 FindMatchingZone(double Position) const;
	bool IsTimedOut(double AdjustedTime) const;
	FDialJudgement Register(bool bHit, double Time);
	double NextZoneCenterTime(double After) const;

	FAscendedStrikeDefinition Definition;
	FTimingSettings Timing;
	bool bAutoStrike = false;
	double LastHitTime = 0.0;
	int32 Hits = 0;
	int32 Presses = 0;
	int32 LastHitZoneIndex = INDEX_NONE;
	int32 LastHitPassIndex = INDEX_NONE;
	bool bFinished = false;
};
