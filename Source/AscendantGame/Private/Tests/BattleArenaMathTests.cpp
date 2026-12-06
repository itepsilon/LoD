#include "Arena/BattleFormation.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleArenaMathSpec, "Ascendant.Game.Arena.Math", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleArenaMathSpec)

void FBattleArenaMathSpec::Define()
{
	Describe(TEXT("FBattleFormation"), [this]()
	{
		It(TEXT("places party slots on negative X facing positive X and centers Y"), [this]()
		{
			const FTransform Origin = FTransform::Identity;
			const FTransform Slot0 = FBattleFormation::SlotTransform(EBattleSide::Party, 0, 3, Origin);
			const FTransform Slot1 = FBattleFormation::SlotTransform(EBattleSide::Party, 1, 3, Origin);
			const FTransform Slot2 = FBattleFormation::SlotTransform(EBattleSide::Party, 2, 3, Origin);

			TestNearlyEqual(TEXT("slot 0 X"), Slot0.GetLocation().X, -450.0, 1e-3);
			TestNearlyEqual(TEXT("slot 1 X"), Slot1.GetLocation().X, -450.0, 1e-3);
			TestNearlyEqual(TEXT("slot 2 X"), Slot2.GetLocation().X, -450.0, 1e-3);

			TestNearlyEqual(TEXT("slot 0 Y"), Slot0.GetLocation().Y, -260.0, 1e-3);
			TestNearlyEqual(TEXT("slot 1 Y"), Slot1.GetLocation().Y, 0.0, 1e-3);
			TestNearlyEqual(TEXT("slot 2 Y"), Slot2.GetLocation().Y, 260.0, 1e-3);

			const FVector Forward = Slot1.GetRotation().GetForwardVector();
			TestNearlyEqual(TEXT("party forward X"), Forward.X, 1.0, 1e-3);
			TestNearlyEqual(TEXT("party forward Y"), Forward.Y, 0.0, 1e-3);
		});

		It(TEXT("places enemy slots on positive X facing negative X and respects ArenaOrigin"), [this]()
		{
			const FTransform Origin(FRotator(0.0, 90.0, 0.0), FVector(100.0, 200.0, 50.0));
			const FTransform IdentityEnemy = FBattleFormation::SlotTransform(EBattleSide::Enemy, 0, 1, FTransform::Identity);
			TestNearlyEqual(TEXT("enemy X"), IdentityEnemy.GetLocation().X, 450.0, 1e-3);
			TestNearlyEqual(TEXT("enemy Y"), IdentityEnemy.GetLocation().Y, 0.0, 1e-3);
			TestNearlyEqual(TEXT("enemy forward X"), IdentityEnemy.GetRotation().GetForwardVector().X, -1.0, 1e-3);

			const FTransform RotatedEnemy = FBattleFormation::SlotTransform(EBattleSide::Enemy, 0, 1, Origin);
			TestNearlyEqual(TEXT("transformed X"), RotatedEnemy.GetLocation().X, 100.0, 1e-3);
			TestNearlyEqual(TEXT("transformed Y"), RotatedEnemy.GetLocation().Y, 650.0, 1e-3);
			TestNearlyEqual(TEXT("transformed Z"), RotatedEnemy.GetLocation().Z, 50.0, 1e-3);
			TestNearlyEqual(TEXT("transformed forward Y"), RotatedEnemy.GetRotation().GetForwardVector().Y, -1.0, 1e-3);
		});

		It(TEXT("computes StrikePosition at the requested distance toward the attacker"), [this]()
		{
			const FVector AttackerHome(-450.0, -260.0, 0.0);
			const FVector TargetLocation(450.0, 260.0, 0.0);
			const FVector StrikePos = FBattleFormation::StrikePosition(AttackerHome, TargetLocation, 160.0);

			TestNearlyEqual(TEXT("distance from target"), FVector::Dist(StrikePos, TargetLocation), 160.0, 1e-3);
			const FVector ToStrike = (StrikePos - TargetLocation).GetSafeNormal();
			const FVector ToAttacker = (AttackerHome - TargetLocation).GetSafeNormal();
			TestTrue(TEXT("points toward attacker"), FVector::DotProduct(ToStrike, ToAttacker) > 0.999);
		});
	});

	Describe(TEXT("BattleMotion"), [this]()
	{
		It(TEXT("evaluates LungeAlpha to 0 outside range and 1 at midpoint"), [this]()
		{
			TestNearlyEqual(TEXT("before start"), BattleMotion::LungeAlpha(-0.1f, 0.4f), 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("at start"), BattleMotion::LungeAlpha(0.0f, 0.4f), 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("at midpoint"), BattleMotion::LungeAlpha(0.2f, 0.4f), 1.0f, 1e-4f);
			TestNearlyEqual(TEXT("at end"), BattleMotion::LungeAlpha(0.4f, 0.4f), 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("after end"), BattleMotion::LungeAlpha(0.6f, 0.4f), 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("zero duration"), BattleMotion::LungeAlpha(0.1f, 0.0f), 0.0f, 1e-4f);

			const float Quarter = BattleMotion::LungeAlpha(0.1f, 0.4f);
			TestTrue(TEXT("quarter in (0, 1)"), Quarter > 0.0f && Quarter < 1.0f);
		});

		It(TEXT("keeps FlinchOffset bounded and zero at duration end"), [this]()
		{
			TestNearlyEqual(TEXT("at zero"), BattleMotion::FlinchOffset(0.0f, 0.3f), 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("at duration"), BattleMotion::FlinchOffset(0.3f, 0.3f), 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("after duration"), BattleMotion::FlinchOffset(0.5f, 0.3f), 0.0f, 1e-4f);

			bool bSawNonZero = false;
			for (int32 Step = 1; Step < 30; ++Step)
			{
				const float Sample = BattleMotion::FlinchOffset(0.01f * static_cast<float>(Step), 0.3f);
				TestTrue(TEXT("within [-1, 1]"), Sample >= -1.0f && Sample <= 1.0f);
				bSawNonZero |= FMath::Abs(Sample) > 0.05f;
			}
			TestTrue(TEXT("oscillates during flinch"), bSawNonZero);
		});

		It(TEXT("evaluates EaseInOut monotonically with clamped endpoints"), [this]()
		{
			TestNearlyEqual(TEXT("below zero"), BattleMotion::EaseInOut(-0.5f), 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("at zero"), BattleMotion::EaseInOut(0.0f), 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("at half"), BattleMotion::EaseInOut(0.5f), 0.5f, 1e-4f);
			TestNearlyEqual(TEXT("at one"), BattleMotion::EaseInOut(1.0f), 1.0f, 1e-4f);
			TestNearlyEqual(TEXT("above one"), BattleMotion::EaseInOut(1.5f), 1.0f, 1e-4f);

			float Previous = BattleMotion::EaseInOut(0.0f);
			for (int32 Step = 1; Step <= 10; ++Step)
			{
				const float Current = BattleMotion::EaseInOut(0.1f * static_cast<float>(Step));
				TestTrue(TEXT("monotonic non-decreasing"), Current >= Previous);
				Previous = Current;
			}
		});
	});
}

#endif
