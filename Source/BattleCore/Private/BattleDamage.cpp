#include "BattleDamage.h"
#include "BattleTypes.h"

int32 FBattleDamage::Compute(int32 Attack, int32 Defense, float MoveMultiplier, float QualityMultiplier, float Variance)
{
	const float Scaled = static_cast<float>(Attack) * MoveMultiplier * QualityMultiplier;
	const float Raw = (Scaled - static_cast<float>(Defense)) * Variance;
	return FMath::Max(1, FMath::RoundToInt(Raw));
}

float FBattleDamage::RollVariance(FRandomStream& Stream)
{
	return Stream.FRandRange(BattleRules::MinDamageVariance, BattleRules::MaxDamageVariance);
}
