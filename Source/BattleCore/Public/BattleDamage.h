#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

struct BATTLECORE_API FBattleDamage
{
	/** max(1, round((Attack * Move * Quality - Defense) * Variance)). */
	static int32 Compute(int32 Attack, int32 Defense, float MoveMultiplier, float QualityMultiplier, float Variance);

	/** Uniform roll in [MinDamageVariance, MaxDamageVariance]. */
	static float RollVariance(FRandomStream& Stream);
};
