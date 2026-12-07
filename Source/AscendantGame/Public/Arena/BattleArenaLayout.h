#pragma once

#include "CoreMinimal.h"

struct ASCENDANTGAME_API FBattleArenaPlacement
{
	FTransform DaisTransform = FTransform::Identity;
	FTransform RuneRingTransform = FTransform::Identity;
	TArray<FTransform> ColumnTransforms;
	TArray<FTransform> BrokenArchTransforms;
	TArray<FTransform> BalustradeTransforms;
	TArray<FTransform> BrazierTransforms;
	TArray<FVector> BrazierLightLocations;
	TArray<FTransform> MonolithTransforms;
	TArray<float> MonolithBobPhases;
};

/**
 * Pure-C++ UObject-free architectural layout planner for the Shattered Astral Sanctum arena.
 */
class ASCENDANTGAME_API FBattleArenaLayout
{
public:
	static constexpr double CameraCorridorMinDeg = 55.0;
	static constexpr double CameraCorridorMaxDeg = 125.0;
	static constexpr double ColumnRadius = 1320.0;
	static constexpr double BalustradeRadius = 1275.0;
	static constexpr double BrazierRadius = 1100.0;

	static bool IsAngleInCameraCorridor(double InAngleDegrees);
	static FBattleArenaPlacement Build(const FVector& InArenaCenter);
	static float EvaluateMonolithZOffset(double InTimeSeconds, float InPhaseRadians);
	static float EvaluateBrazierFlickerMultiplier(double InTimeSeconds, int32 InBrazierIndex);
};
