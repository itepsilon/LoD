#pragma once

#include "CoreMinimal.h"

struct ASCENDANTGAME_API FBattlePromptMath
{
	static constexpr double RingLeadTime = 0.7;

	/** Radius shrinking linearly from MaxRadius (at TargetTime - RingLeadTime) to TargetRadius (at TargetTime); clamped. */
	static float RingRadius(double TimeToTarget, float TargetRadius, float MaxRadius);

	/** Visible from TimeToTarget <= RingLeadTime until the beat window has closed (TimeToTarget >= -GoodWindowScaled). */
	static bool IsRingVisible(double TimeToTarget, double GoodWindowScaled);

	/** Needle angle in degrees, 0 = up, clockwise: Position * 360. */
	static float NeedleAngleDegrees(double Position);

	/** Zone drawn as judged: center ± half-width × Scale, may wrap; returns start/end in revolutions (End may exceed 1). */
	static void ZoneArc(float Start, float End, double Scale, double& OutStart, double& OutEnd);
};
