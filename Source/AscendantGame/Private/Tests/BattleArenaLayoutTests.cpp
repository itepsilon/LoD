#include "Arena/BattleArenaLayout.h"
#include "Arena/BattleFormation.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleArenaLayoutSpec, "Ascendant.Game.Arena.Layout", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleArenaLayoutSpec)

void FBattleArenaLayoutSpec::Define()
{
	It(TEXT("places sanctum architecture deterministically at Z zero while keeping the +Y camera corridor unobstructed"), [this]()
	{
		const FVector Center(100.0, -50.0, 0.0);
		const FBattleArenaPlacement Layout = FBattleArenaLayout::Build(Center);

		TestTrue(TEXT("Dais centered at ArenaCenter Z=0"), Layout.DaisTransform.GetLocation().Equals(Center, 1e-3));
		TestNearlyEqual(TEXT("RuneRing sits just above Z=0"), static_cast<float>(Layout.RuneRingTransform.GetLocation().Z), 0.5f, 1e-3f);

		TestEqual(TEXT("10 fluted columns placed"), Layout.ColumnTransforms.Num(), 10);
		TestEqual(TEXT("4 broken arches placed"), Layout.BrokenArchTransforms.Num(), 4);
		TestEqual(TEXT("10 balustrade curbs placed"), Layout.BalustradeTransforms.Num(), 10);
		TestEqual(TEXT("6 braziers placed"), Layout.BrazierTransforms.Num(), 6);
		TestEqual(TEXT("6 brazier lights placed"), Layout.BrazierLightLocations.Num(), 6);
		TestEqual(TEXT("8 outer monoliths placed"), Layout.MonolithTransforms.Num(), 8);
		TestEqual(TEXT("8 monolith bob phases generated"), Layout.MonolithBobPhases.Num(), 8);

		auto AngleFromCenterDeg = [&Center](const FVector& Pos) -> double
		{
			const FVector Delta = Pos - Center;
			double Deg = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
			if (Deg < 0.0)
			{
				Deg += 360.0;
			}
			return Deg;
		};

		// No tall column, arch, or brazier may sit inside [55..125] deg (+Y camera viewing corridor) or inside combat zone (< 950 cm).
		for (const FTransform& Col : Layout.ColumnTransforms)
		{
			const double Dist2D = FVector::Dist2D(Col.GetLocation(), Center);
			TestTrue(TEXT("column outside combat zone"), Dist2D >= 1250.0);
			TestFalse(TEXT("column outside +Y camera corridor"), FBattleArenaLayout::IsAngleInCameraCorridor(AngleFromCenterDeg(Col.GetLocation())));
		}
		for (const FTransform& Arch : Layout.BrokenArchTransforms)
		{
			TestFalse(TEXT("broken arch outside +Y camera corridor"), FBattleArenaLayout::IsAngleInCameraCorridor(AngleFromCenterDeg(Arch.GetLocation())));
		}
		for (int32 BrazierIdx = 0; BrazierIdx < Layout.BrazierTransforms.Num(); ++BrazierIdx)
		{
			const FVector BrazierPos = Layout.BrazierTransforms[BrazierIdx].GetLocation();
			TestTrue(TEXT("brazier outside combatant formation"), FVector::Dist2D(BrazierPos, Center) >= 1000.0);
			TestFalse(TEXT("brazier outside +Y camera corridor"), FBattleArenaLayout::IsAngleInCameraCorridor(AngleFromCenterDeg(BrazierPos)));
			TestTrue(TEXT("brazier light sits above pedestal"), Layout.BrazierLightLocations[BrazierIdx].Z > BrazierPos.Z + 120.0);
		}
		for (const FTransform& Mono : Layout.MonolithTransforms)
		{
			TestTrue(TEXT("monolith floats outside inner sanctum"), FVector::Dist2D(Mono.GetLocation(), Center) >= 1600.0);
			TestTrue(TEXT("monolith elevated above floor"), Mono.GetLocation().Z >= 150.0);
		}

		// Bob and flicker helpers remain bounded and smooth
		const float BobA = FBattleArenaLayout::EvaluateMonolithZOffset(0.0, 0.0f);
		const float BobB = FBattleArenaLayout::EvaluateMonolithZOffset(1.25, 0.0f);
		TestTrue(TEXT("monolith bob bounded within +/- 30 cm"), FMath::Abs(BobA) <= 30.0f && FMath::Abs(BobB) <= 30.0f);
		TestTrue(TEXT("monolith bob varies over time"), !FMath::IsNearlyEqual(BobA, BobB, 1e-3f));

		const float Flicker = FBattleArenaLayout::EvaluateBrazierFlickerMultiplier(0.73, 2);
		TestTrue(TEXT("brazier flicker stays in subtle [0.85..1.15] band"), Flicker >= 0.85f && Flicker <= 1.15f);
	});
}

#endif
