#include "BattleMastery.h"

int32 FBattleMastery::LevelForCompletions(int32 Completions)
{
	int32 Level = 1;
	for (const int32 Threshold : BattleRules::MasteryThresholds)
	{
		if (Completions >= Threshold)
		{
			++Level;
		}
	}
	return Level;
}

float FBattleMastery::BonusForLevel(int32 Level)
{
	return BattleRules::MasteryBonusPerLevel * static_cast<float>(FMath::Max(0, Level - 1));
}

int32 FBattleMastery::SpiritForBeat(int32 BaseGain, EBeatResult Result, int32 MasteryLevel)
{
	if (Result == EBeatResult::Miss)
	{
		return 0;
	}
	const float Quality = (Result == EBeatResult::Perfect) ? BattleRules::PerfectSpiritMultiplier : 1.0f;
	return FMath::RoundToInt(static_cast<float>(BaseGain) * Quality * (1.0f + BonusForLevel(MasteryLevel)));
}
