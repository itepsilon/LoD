#include "Cinematics/BattleCinematicPlanner.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleCinematicPlannerSpec, "Ascendant.Game.Cinematics.Planner", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCinematicPlannerSpec)

void FBattleCinematicPlannerSpec::Define()
{
	It(TEXT("plans Full Short and Off modes with accurate play rates holds and hero TransformOrigin"), [this]()
	{
		FBattleCinematicContext Ctx;
		Ctx.bHasSequenceAsset = true;
		Ctx.SequenceDurationSeconds = 2.60f;
		Ctx.FallbackPacingSeconds = 1.20f;
		Ctx.HeroSlotTransform = FTransform(FRotator(0.0, 35.0, 0.0), FVector(-340.0, 180.0, 0.0), FVector(1.12, 1.12, 1.12));
		Ctx.HeroTint = FLinearColor(0.82f, 0.25f, 0.20f, 1.0f);

		// Full mode
		Ctx.Mode = EAscendCinematicMode::Full;
		const FBattleCinematicPlan FullPlan = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestTrue(TEXT("Full plays sequence"), FullPlan.bShouldPlaySequence);
		TestTrue(TEXT("Full shows letterbox"), FullPlan.bShowLetterbox);
		TestNearlyEqual(TEXT("Full PlayRate is 1"), FullPlan.PlayRate, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Full hold equals 2x60s"), FullPlan.HoldDurationSeconds, 2.60f, 1e-3f);
		TestTrue(TEXT("TransformOrigin preserves hero location"), FullPlan.TransformOrigin.GetLocation().Equals(FVector(-340.0, 180.0, 0.0), 1e-3));
		TestTrue(TEXT("TransformOrigin aligns yaw along +X"), FullPlan.TransformOrigin.GetRotation().GetForwardVector().Equals(FVector::ForwardVector, 1e-3));
		TestTrue(TEXT("TransformOrigin normalizes scale to 1"), FullPlan.TransformOrigin.GetScale3D().Equals(FVector::OneVector, 1e-3));
		TestTrue(TEXT("KeyLightColor warmed toward gold"), FullPlan.KeyLightColor.R > 0.80f && FullPlan.KeyLightColor.G > Ctx.HeroTint.G);

		// Short mode
		Ctx.Mode = EAscendCinematicMode::Short;
		const FBattleCinematicPlan ShortPlan = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestTrue(TEXT("Short plays sequence"), ShortPlan.bShouldPlaySequence);
		TestNearlyEqual(TEXT("Short PlayRate is 2x2"), ShortPlan.PlayRate, 2.2f, 1e-4f);
		TestNearlyEqual(TEXT("Short hold is 2x60 divided by 2x2"), ShortPlan.HoldDurationSeconds, 2.60f / 2.2f, 1e-3f);

		// Off mode
		Ctx.Mode = EAscendCinematicMode::Off;
		const FBattleCinematicPlan OffPlan = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestFalse(TEXT("Off skips sequence"), OffPlan.bShouldPlaySequence);
		TestFalse(TEXT("Off hides letterbox"), OffPlan.bShowLetterbox);
		TestNearlyEqual(TEXT("Off uses compact 0x55s hold"), OffPlan.HoldDurationSeconds, 0.55f, 1e-3f);
	});

	It(TEXT("skips sequence during AutoPlay unless explicitly allowed or when sequence asset is missing"), [this]()
	{
		FBattleCinematicContext Ctx;
		Ctx.Mode = EAscendCinematicMode::Full;
		Ctx.bHasSequenceAsset = true;
		Ctx.SequenceDurationSeconds = 2.60f;
		Ctx.FallbackPacingSeconds = 0.0f; // Instant pacing
		Ctx.bAutoPlay = true;
		Ctx.bAllowCinematicsInAutoPlay = false;

		const FBattleCinematicPlan AutoSkipped = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestFalse(TEXT("AutoPlay skips sequence by default"), AutoSkipped.bShouldPlaySequence);
		TestNearlyEqual(TEXT("Instant pacing yields zero hold"), AutoSkipped.HoldDurationSeconds, 0.0f, 1e-4f);

		Ctx.bAllowCinematicsInAutoPlay = true;
		const FBattleCinematicPlan AutoAllowed = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestTrue(TEXT("bAllowCinematicsInAutoPlay enables sequence"), AutoAllowed.bShouldPlaySequence);
		TestNearlyEqual(TEXT("Allowed AutoPlay uses full duration"), AutoAllowed.HoldDurationSeconds, 2.60f, 1e-3f);

		Ctx.bHasSequenceAsset = false;
		Ctx.FallbackPacingSeconds = 1.20f;
		const FBattleCinematicPlan MissingAsset = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestFalse(TEXT("Missing asset falls back cleanly"), MissingAsset.bShouldPlaySequence);
		TestNearlyEqual(TEXT("Missing asset caps fallback hold at 0x55s"), MissingAsset.HoldDurationSeconds, 0.55f, 1e-3f);
	});
}

#endif
