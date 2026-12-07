#include "Cinematics/BattleCinematicPlanner.h"

FBattleCinematicPlan FBattleCinematicPlanner::PlanAscendCinematic(const FBattleCinematicContext& InContext)
{
	FBattleCinematicPlan Plan;
	const bool bAllowedInCurrentRun = !InContext.bAutoPlay || InContext.bAllowCinematicsInAutoPlay;
	Plan.bShouldPlaySequence = InContext.bHasSequenceAsset
		&& (InContext.Mode != EAscendCinematicMode::Off)
		&& bAllowedInCurrentRun;

	Plan.PlayRate = (InContext.Mode == EAscendCinematicMode::Short) ? ShortModePlayRate : 1.0f;
	if (Plan.bShouldPlaySequence)
	{
		const float ClampedSeqDuration = FMath::Max(0.20f, InContext.SequenceDurationSeconds);
		Plan.HoldDurationSeconds = ClampedSeqDuration / Plan.PlayRate;
	}
	else
	{
		Plan.HoldDurationSeconds = FMath::Max(0.0f, FMath::Min(MaxFallbackHoldSeconds, InContext.FallbackPacingSeconds));
	}

	// Anchor TransformOrigin at the ascending hero's slot location facing +X toward the enemy formation.
	Plan.TransformOrigin = FTransform(FRotator::ZeroRotator, InContext.HeroSlotTransform.GetLocation(), FVector::OneVector);
	Plan.KeyLightColor = FLinearColor::LerpUsingHSV(InContext.HeroTint, FLinearColor(1.0f, 0.88f, 0.45f, 1.0f), 0.40f);
	Plan.KeyLightColor.A = 1.0f;
	Plan.bShowLetterbox = Plan.bShouldPlaySequence;
	return Plan;
}
