#include "Arena/BattleFormation.h"

FTransform FBattleFormation::SlotTransform(EBattleSide Side, int32 SlotIndex, int32 SlotCount, const FTransform& ArenaOrigin)
{
	const int32 EffectiveCount = FMath::Max(1, SlotCount);
	const double LocalX = (Side == EBattleSide::Party) ? -SideOffset : SideOffset;
	const double LocalY = (static_cast<double>(SlotIndex) - 0.5 * static_cast<double>(EffectiveCount - 1)) * SlotSpacing;
	const FRotator LocalRotation = (Side == EBattleSide::Party)
		? FRotator(0.0, 0.0, 0.0)
		: FRotator(0.0, 180.0, 0.0);

	const FVector WorldLocation = ArenaOrigin.TransformPosition(FVector(LocalX, LocalY, 0.0));
	const FQuat WorldRotation = ArenaOrigin.TransformRotation(LocalRotation.Quaternion());
	return FTransform(WorldRotation, WorldLocation, FVector::OneVector);
}

FVector FBattleFormation::StrikePosition(const FVector& AttackerHome, const FVector& TargetLocation, double Distance)
{
	const FVector Direction = (AttackerHome - TargetLocation).GetSafeNormal(UE_SMALL_NUMBER, FVector(-1.0, 0.0, 0.0));
	return TargetLocation + Direction * FMath::Max(0.0, Distance);
}

float BattleMotion::EaseInOut(float Alpha)
{
	const float Clamped = FMath::Clamp(Alpha, 0.0f, 1.0f);
	return Clamped * Clamped * (3.0f - 2.0f * Clamped);
}

float BattleMotion::LungeAlpha(float Time, float Duration)
{
	if (Duration <= 0.0f || Time <= 0.0f || Time >= Duration)
	{
		return 0.0f;
	}
	const float Half = 0.5f * Duration;
	if (Time <= Half)
	{
		return EaseInOut(Time / Half);
	}
	return EaseInOut((Duration - Time) / Half);
}

float BattleMotion::FlinchOffset(float Time, float Duration)
{
	if (Duration <= 0.0f || Time <= 0.0f || Time >= Duration)
	{
		return 0.0f;
	}
	const float Normalized = Time / Duration;
	const float Envelope = 1.0f - Normalized;
	const float Wave = FMath::Sin(Normalized * UE_TWO_PI * 3.0f);
	return FMath::Clamp(Envelope * Wave, -1.0f, 1.0f);
}
