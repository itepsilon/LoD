#pragma once

#include "CoreMinimal.h"
#include "Settings/AscendantUserSettings.h"

struct ASCENDANTGAME_API FBattleCinematicContext
{
	EAscendCinematicMode Mode = EAscendCinematicMode::Full;
	bool bAutoPlay = false;
	bool bAllowCinematicsInAutoPlay = false;
	bool bHasSequenceAsset = false;
	float SequenceDurationSeconds = 2.60f;
	float FallbackPacingSeconds = 0.55f;
	FTransform HeroSlotTransform = FTransform::Identity;
	FLinearColor HeroTint = FLinearColor::White;
};

struct ASCENDANTGAME_API FBattleCinematicPlan
{
	bool bShouldPlaySequence = false;
	float PlayRate = 1.0f;
	float HoldDurationSeconds = 0.0f;
	FTransform TransformOrigin = FTransform::Identity;
	FLinearColor KeyLightColor = FLinearColor::White;
	bool bShowLetterbox = false;
};

/**
 * Pure-C++ UObject-free planner for Ascension Sequencer playback, hero-slot origin framing, and hold timing.
 */
class ASCENDANTGAME_API FBattleCinematicPlanner
{
public:
	static constexpr float ShortModePlayRate = 2.2f;
	static constexpr float MaxFallbackHoldSeconds = 0.55f;

	static FBattleCinematicPlan PlanAscendCinematic(const FBattleCinematicContext& InContext);
};
