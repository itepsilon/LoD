#include "UI/BattlePromptMath.h"

float FBattlePromptMath::RingRadius(double TimeToTarget, float TargetRadius, float MaxRadius)
{
	if (RingLeadTime <= 0.0)
	{
		return TargetRadius;
	}
	const float Alpha = FMath::Clamp(static_cast<float>(TimeToTarget / RingLeadTime), 0.0f, 1.0f);
	return FMath::Lerp(TargetRadius, MaxRadius, Alpha);
}

bool FBattlePromptMath::IsRingVisible(double TimeToTarget, double GoodWindowScaled)
{
	return TimeToTarget <= RingLeadTime && TimeToTarget >= -GoodWindowScaled;
}

float FBattlePromptMath::NeedleAngleDegrees(double Position)
{
	if (!FMath::IsFinite(Position))
	{
		return 0.0f;
	}
	const double Wrapped = Position - FMath::FloorToDouble(Position);
	return static_cast<float>(Wrapped * 360.0);
}

void FBattlePromptMath::ZoneArc(float Start, float End, double Scale, double& OutStart, double& OutEnd)
{
	const double StartD = static_cast<double>(Start);
	const double EndD = static_cast<double>(End);
	const double Center = 0.5 * (StartD + EndD);
	const double HalfWidth = FMath::Clamp(0.5 * FMath::Max(0.0, EndD - StartD) * Scale, 0.0, 0.5);

	double ArcStart = Center - HalfWidth;
	double ArcEnd = Center + HalfWidth;
	if (ArcStart < 0.0)
	{
		ArcStart += 1.0;
		ArcEnd += 1.0;
	}

	OutStart = ArcStart;
	OutEnd = ArcEnd;
}
