#include "Arena/BattleCameraRig.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleCameraMathSpec, "Ascendant.Game.Arena.Camera", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCameraMathSpec)

void FBattleCameraMathSpec::Define()
{
	Describe(TEXT("FBattleShotMath shots"), [this]()
	{
		It(TEXT("keeps every shot above the floor and aimed at its subject or framing midpoint"), [this]()
		{
			const FVector ArenaCenter(0.0, 0.0, 20.0);
			const FVector HeroFocus(-450.0, -260.0, 155.0);
			const FVector EnemyFocus(450.0, 260.0, 155.0);

			const EBattleShot AllShots[] = {
				EBattleShot::Overview,
				EBattleShot::ActorFocus,
				EBattleShot::StrikeCloseUp,
				EBattleShot::TargetFocus,
				EBattleShot::Victory
			};

			for (const EBattleShot Shot : AllShots)
			{
				const FVector Subject = (Shot == EBattleShot::Overview)
					? (ArenaCenter + FVector(0.0, 0.0, 110.0))
					: HeroFocus;
				const FTransform View = FBattleShotMath::ComputeShot(Shot, ArenaCenter, Subject, EnemyFocus);
				const FVector CamLoc = View.GetLocation();
				const FVector Forward = View.GetRotation().GetForwardVector();

				TestTrue(TEXT("camera above floor"), CamLoc.Z > ArenaCenter.Z + 100.0);

				const FVector Midpoint = 0.5 * (Subject + EnemyFocus);
				const double DotSubject = FVector::DotProduct(Forward, (Subject - CamLoc).GetSafeNormal());
				const double DotMidpoint = FVector::DotProduct(Forward, (Midpoint - CamLoc).GetSafeNormal());
				TestTrue(TEXT("aimed at subject or midpoint"), FMath::Max(DotSubject, DotMidpoint) > 0.9);
			}
		});

		It(TEXT("frames party on screen left and enemies on screen right in Overview"), [this]()
		{
			const FVector ArenaCenter = FVector::ZeroVector;
			const FVector PartyCenter(-450.0, 0.0, 130.0);
			const FVector EnemyCenter(450.0, 0.0, 130.0);
			const FTransform View = FBattleShotMath::ComputeShot(EBattleShot::Overview, ArenaCenter, PartyCenter, EnemyCenter);

			const FVector CamLoc = View.GetLocation();
			const FVector Forward = View.GetRotation().GetForwardVector();
			const FVector Right = View.GetRotation().GetRightVector();

			const FVector ToParty = (PartyCenter - CamLoc).GetSafeNormal();
			const FVector ToEnemy = (EnemyCenter - CamLoc).GetSafeNormal();

			TestTrue(TEXT("party within view cone"), FVector::DotProduct(Forward, ToParty) > 0.85);
			TestTrue(TEXT("enemy within view cone"), FVector::DotProduct(Forward, ToEnemy) > 0.85);
			TestTrue(TEXT("party on left"), FVector::DotProduct(Right, ToParty) < 0.0);
			TestTrue(TEXT("enemy on right"), FVector::DotProduct(Right, ToEnemy) > 0.0);
		});
	});

	Describe(TEXT("FBattleShotMath smoothing and shake"), [this]()
	{
		It(TEXT("evaluates SmoothingAlpha at zero and half-life and grows monotonically"), [this]()
		{
			TestNearlyEqual(TEXT("zero delta"), FBattleShotMath::SmoothingAlpha(0.0f, 0.18f), 0.0f, 1e-5f);
			TestNearlyEqual(TEXT("one half-life"), FBattleShotMath::SmoothingAlpha(0.18f, 0.18f), 0.5f, 1e-4f);
			TestNearlyEqual(TEXT("two half-lives"), FBattleShotMath::SmoothingAlpha(0.36f, 0.18f), 0.75f, 1e-4f);
			TestNearlyEqual(TEXT("zero half-life snaps"), FBattleShotMath::SmoothingAlpha(0.016f, 0.0f), 1.0f, 1e-5f);
			TestNearlyEqual(TEXT("negative half-life snaps"), FBattleShotMath::SmoothingAlpha(0.016f, -0.5f), 1.0f, 1e-5f);

			float Prev = FBattleShotMath::SmoothingAlpha(0.0f, 0.2f);
			for (int32 Step = 1; Step <= 20; ++Step)
			{
				const float Next = FBattleShotMath::SmoothingAlpha(0.02f * static_cast<float>(Step), 0.2f);
				TestTrue(TEXT("monotonic"), Next >= Prev);
				Prev = Next;
			}
		});

		It(TEXT("keeps ShakeOffset bounded deterministic and zero at or after duration"), [this]()
		{
			constexpr float Duration = 0.30f;
			constexpr float Amplitude = 10.0f;

			TestTrue(TEXT("zero at duration"), FBattleShotMath::ShakeOffset(Duration, Duration, Amplitude, 7).IsNearlyZero());
			TestTrue(TEXT("zero after duration"), FBattleShotMath::ShakeOffset(0.50f, Duration, Amplitude, 7).IsNearlyZero());
			TestTrue(TEXT("zero before start"), FBattleShotMath::ShakeOffset(-0.05f, Duration, Amplitude, 7).IsNearlyZero());

			bool bAnyNonZero = false;
			for (int32 Step = 0; Step < 30; ++Step)
			{
				const float Time = 0.01f * static_cast<float>(Step);
				const FVector SampleA = FBattleShotMath::ShakeOffset(Time, Duration, Amplitude, 42);
				const FVector SampleB = FBattleShotMath::ShakeOffset(Time, Duration, Amplitude, 42);
				TestTrue(TEXT("deterministic"), SampleA.Equals(SampleB, 1e-5));
				TestTrue(TEXT("bounded by amplitude"), SampleA.Size() <= static_cast<double>(Amplitude) + 1e-4);
				bAnyNonZero |= SampleA.Size() > 0.5;
			}
			TestTrue(TEXT("non-zero while active"), bAnyNonZero);

			const FVector SeedA = FBattleShotMath::ShakeOffset(0.05f, Duration, Amplitude, 1);
			const FVector SeedB = FBattleShotMath::ShakeOffset(0.05f, Duration, Amplitude, 99);
			TestFalse(TEXT("different seeds differ"), SeedA.Equals(SeedB, 1e-3));
		});
	});
}

#endif
