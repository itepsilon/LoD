#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

struct BATTLECORE_API FBattleMastery
{
	/** Level 1 at start; +1 at each threshold in BattleRules::MasteryThresholds. */
	static int32 LevelForCompletions(int32 Completions);

	/** Additive damage/Spirit bonus: MasteryBonusPerLevel per level above 1. */
	static float BonusForLevel(int32 Level);

	/** Good = base * (1 + bonus); Perfect = base * 1.5 * (1 + bonus); Miss = 0. Rounded. */
	static int32 SpiritForBeat(int32 BaseGain, EBeatResult Result, int32 MasteryLevel);
};
