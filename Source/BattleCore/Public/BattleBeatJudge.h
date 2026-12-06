#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

struct FTimingSettings
{
	double InputLatencyOffset = 0.0;
	bool bTimingAssist = false;
};

struct BATTLECORE_API FBattleBeatJudge
{
	static double WindowMultiplier(const FTimingSettings& Timing);

	/** Judges a press (seconds since Chain Strike start) against a beat. Boundaries are inclusive. */
	static EBeatResult Judge(const FBeatDefinition& Beat, double PressTime, const FTimingSettings& Timing);

	/** Raw press time after which this beat can no longer be hit. */
	static double WindowEnd(const FBeatDefinition& Beat, const FTimingSettings& Timing);
};
