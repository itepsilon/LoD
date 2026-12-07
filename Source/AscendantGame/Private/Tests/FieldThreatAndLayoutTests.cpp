#include "Field/FieldSanctumLayout.h"
#include "Field/FieldThreatModel.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFieldThreatModelSpec, "Ascendant.Game.Field.ThreatModel", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldThreatModelSpec)

void FFieldThreatModelSpec::Define()
{
	It(TEXT("accumulates Threat by horizontal movement distance transitions tiers and resets in Safe zones"), [this]()
	{
		FFieldThreatModel Model;
		TestEqual(TEXT("Starts Safe"), Model.GetTier(), EFieldThreatTier::Safe);
		TestNearlyEqual(TEXT("Starts at zero Threat"), Model.GetThreatMeter(), 0.0f);

		// Safe zone ignores movement
		Model.SetZone(0, false, 0.0f);
		TestFalse(TEXT("Safe zone never triggers"), Model.AdvanceMovement(5000.0f, 1.0f));
		TestEqual(TEXT("Remains Safe"), Model.GetTier(), EFieldThreatTier::Safe);

		// Hostile zone with 2000 cm trigger distance
		Model.SetZone(1, true, 2000.0f);
		TestEqual(TEXT("Enters hostile zone at Low tier"), Model.GetTier(), EFieldThreatTier::Low);

		TestFalse(TEXT("Standing still adds zero Threat"), Model.AdvanceMovement(0.0f, 5.0f));
		TestNearlyEqual(TEXT("Threat still zero"), Model.GetThreatMeter(), 0.0f);

		// 1000 cm -> 0.50 (Rising)
		TestFalse(TEXT("Half distance does not trigger"), Model.AdvanceMovement(1000.0f, 1.0f));
		TestNearlyEqual(TEXT("Threat at 0.50"), Model.GetThreatMeter(), 0.50f, 0.001f);
		TestEqual(TEXT("0.50 is Rising tier"), Model.GetTier(), EFieldThreatTier::Rising);

		// +700 cm -> 0.85 (Imminent)
		TestFalse(TEXT("85 percent does not trigger yet"), Model.AdvanceMovement(700.0f, 1.0f));
		TestEqual(TEXT("0.85 is Imminent tier"), Model.GetTier(), EFieldThreatTier::Imminent);

		// +350 cm -> >= 1.0 (Triggers)
		TestTrue(TEXT("Crossing 1.0 triggers roaming encounter"), Model.AdvanceMovement(350.0f, 0.5f));
		TestNearlyEqual(TEXT("Clamped at 1.0"), Model.GetThreatMeter(), 1.0f, 0.001f);

		// Returning to Safe zone clears Threat immediately
		Model.SetZone(0, false, 0.0f);
		TestNearlyEqual(TEXT("Safe zone resets Threat to zero"), Model.GetThreatMeter(), 0.0f);
		TestEqual(TEXT("Tier back to Safe"), Model.GetTier(), EFieldThreatTier::Safe);
	});

	It(TEXT("suppresses Threat buildup during the post-battle grace period then resumes cleanly"), [this]()
	{
		FFieldThreatModel Model;
		Model.SetZone(1, true, 1000.0f);
		Model.Reset(0.0f, 2.5f);

		TestTrue(TEXT("Grace active initially"), Model.IsInGracePeriod());
		TestFalse(TEXT("Movement during grace ignored"), Model.AdvanceMovement(2000.0f, 1.5f));
		TestNearlyEqual(TEXT("Threat still zero while in grace"), Model.GetThreatMeter(), 0.0f);
		TestTrue(TEXT("1.0s grace still remaining"), Model.IsInGracePeriod());

		// Tick through remaining 1.0s grace
		TestFalse(TEXT("Grace expiry tick does not count movement"), Model.AdvanceMovement(500.0f, 1.0f));
		TestFalse(TEXT("Grace expired"), Model.IsInGracePeriod());

		// Next movement accumulates normally
		TestFalse(TEXT("500 cm builds 0.5 Threat"), Model.AdvanceMovement(500.0f, 0.5f));
		TestNearlyEqual(TEXT("Threat now 0.5"), Model.GetThreatMeter(), 0.5f, 0.001f);
	});
}

BEGIN_DEFINE_SPEC(FFieldSanctumLayoutSpec, "Ascendant.Game.Field.Layout", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldSanctumLayoutSpec)

void FFieldSanctumLayoutSpec::Define()
{
	It(TEXT("builds 3 terraces 3 reliquaries 4 guardians and resolves zones and roaming fallbacks cleanly"), [this]()
	{
		const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();

		TestEqual(TEXT("Four defined zones (Forecourt plus 3 hostile terraces)"), Placement.Zones.Num(), 4);
		TestEqual(TEXT("Three Supply Reliquaries"), Placement.Reliquaries.Num(), 3);
		TestEqual(TEXT("Four Milestone Guardians including Apex Sovereign"), Placement.Guardians.Num(), 4);
		if (Placement.Guardians.Num() >= 4)
		{
			const FFieldGuardianSpec& SovereignSpec = Placement.Guardians[3];
			TestEqual(TEXT("Guardian 3 Id is Guardian_SanctumSovereign"), SovereignSpec.GuardianId, FName(TEXT("Guardian_SanctumSovereign")));
			TestEqual(TEXT("Guardian 3 MatchingEncounterId is SanctumSovereign"), SovereignSpec.MatchingEncounterId, FName(TEXT("SanctumSovereign")));
			TestEqual(TEXT("Guardian 3 EncounterIndex is 3"), SovereignSpec.EncounterIndex, 3);
			TestTrue(TEXT("Guardian 3 PatrolStart at (13150, 0, 480)"), SovereignSpec.PatrolStart.Equals(FVector(13150.0, 0.0, 480.0), 0.1));
			TestTrue(TEXT("Guardian 3 PatrolEnd at (13150, 0, 480)"), SovereignSpec.PatrolEnd.Equals(FVector(13150.0, 0.0, 480.0), 0.1));
			TestNearlyEqual(TEXT("Guardian 3 PatrolSpeed is 0"), SovereignSpec.PatrolSpeed, 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("Guardian 3 SightRadius is 0"), SovereignSpec.SightRadius, 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("Guardian 3 EngageRadius is 0"), SovereignSpec.EngageRadius, 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("Guardian 3 IdleYawDegrees is 180"), SovereignSpec.IdleYawDegrees, 180.0f, 1e-4f);
		}
		TestEqual(
			TEXT("FindGuardianIdForEncounterId maps SanctumSovereign"),
			FFieldSanctumLayout::FindGuardianIdForEncounterId(TEXT("SanctumSovereign")),
			FName(TEXT("Guardian_SanctumSovereign")));
		TestTrue(TEXT("Has walkway tiles"), Placement.Walkways.Num() >= 10);
		TestEqual(TEXT("Has two ceremonial staircases"), Placement.Staircases.Num(), 2);
		TestTrue(TEXT("Has columns"), Placement.Columns.Num() >= 12);
		TestTrue(TEXT("Has braziers"), Placement.Braziers.Num() >= 8);

		// Verify zone lookup across promenade
		const int32 ForecourtIdx = FFieldSanctumLayout::FindZoneAtLocation(Placement, FFieldSanctumLayout::GetShrineSpawnLocation());
		TestEqual(TEXT("Shrine spawn is in Sanctuary Forecourt (zone 0)"), ForecourtIdx, 0);
		TestFalse(TEXT("Forecourt is Safe"), Placement.Zones[ForecourtIdx].bHostile);

		const int32 OuterIdx = FFieldSanctumLayout::FindZoneAtLocation(Placement, FVector(5000.0, 0.0, 240.0));
		TestEqual(TEXT("X=5000 is Outer Steps (zone 1)"), OuterIdx, 1);
		TestTrue(TEXT("Outer Steps is Hostile"), Placement.Zones[OuterIdx].bHostile);
		TestEqual(TEXT("Outer Steps tier is 0"), Placement.Zones[OuterIdx].EncounterIndex, 0);

		const int32 ColonnadeIdx = FFieldSanctumLayout::FindZoneAtLocation(Placement, FVector(9000.0, 0.0, 480.0));
		TestEqual(TEXT("X=9000 is Shattered Colonnade (zone 2)"), ColonnadeIdx, 2);
		TestEqual(TEXT("Colonnade tier is 1"), Placement.Zones[ColonnadeIdx].EncounterIndex, 1);

		const int32 DaisIdx = FFieldSanctumLayout::FindZoneAtLocation(Placement, FVector(12200.0, 0.0, 480.0));
		TestEqual(TEXT("X=12200 is Inner Sanctum Dais (zone 3)"), DaisIdx, 3);
		TestEqual(TEXT("Inner Dais tier is 2"), Placement.Zones[DaisIdx].EncounterIndex, 2);

		// Verify roaming encounter fallback when exploring ahead before clearing tier 0
		TArray<FEncounterCampaignSpec> EncSpecs = {
			{ TEXT("OuterSteps"), 1, {} },
			{ TEXT("ColonnadeWardens"), 2, {} },
			{ TEXT("ShatteredDaisVanguard"), 4, {} }
		};
		FCampaignState FreshState;
		TestEqual(
			TEXT("Tier 2 zone clamps to unlocked tier 0 on fresh campaign"),
			FFieldSanctumLayout::ResolveRoamingEncounterIndex(FreshState, EncSpecs, 2),
			0);

		FreshState.ClearedEncounters.Add(TEXT("OuterSteps"));
		TestEqual(
			TEXT("Tier 2 zone clamps to unlocked tier 1 after clearing OuterSteps"),
			FFieldSanctumLayout::ResolveRoamingEncounterIndex(FreshState, EncSpecs, 2),
			1);

		FreshState.ClearedEncounters.Add(TEXT("ColonnadeWardens"));
		TestEqual(
			TEXT("Tier 2 zone unlocks tier 2 after clearing ColonnadeWardens"),
			FFieldSanctumLayout::ResolveRoamingEncounterIndex(FreshState, EncSpecs, 2),
			2);

		// Verify playable bounds check
		TestTrue(TEXT("Shrine spawn within playable bounds"), FFieldSanctumLayout::IsLocationWithinPlayableBounds(FFieldSanctumLayout::GetShrineSpawnLocation()));
		TestFalse(TEXT("Out-of-world Z=-9000 rejected"), FFieldSanctumLayout::IsLocationWithinPlayableBounds(FVector(0.0, 0.0, -9000.0)));
		TestFalse(TEXT("NaN location rejected"), FFieldSanctumLayout::IsLocationWithinPlayableBounds(FVector(NAN, 0.0, 0.0)));
	});
}

#endif
