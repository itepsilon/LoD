#include "Field/SelesVillageLayout.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include <cmath>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSelesVillageLayoutSpec, "Ascendant.Game.Seles.Layout", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FSelesVillageLayoutSpec)

void FSelesVillageLayoutSpec::Define()
{
	It(TEXT("builds deterministic Seles Raid Aftermath layout with all landmarks, 3 burned cottages, 12 gravestones, and valid bounds"), [this]()
	{
		const FSelesVillagePlacement Layout = FSelesVillageLayout::BuildSelesAftermath();

		TestEqual(TEXT("3 intact cottages placed"), Layout.IntactCottages.Num(), 3);
		TestEqual(TEXT("3 burned cottages placed"), Layout.BurnedCottages.Num(), 3);
		TestEqual(TEXT("3 burn sites match burned cottages"), Layout.BurnSites.Num(), 3);
		TestEqual(TEXT("2 village timber gates placed"), Layout.TimberGates.Num(), 2);
		TestEqual(TEXT("4 gate side-post blockers placed"), Layout.GatePostBlockers.Num(), 4);
		TestEqual(TEXT("12 graveyard headstones placed"), Layout.Gravestones.Num(), 12);
		TestEqual(TEXT("3 training dummies placed"), Layout.TrainingProps.Num(), 3);
		TestEqual(TEXT("4 village clutter props placed"), Layout.ClutterProps.Num(), 4);
		TestTrue(TEXT("Split-rail fences placed"), Layout.SplitRailFences.Num() >= 18);
		TestTrue(TEXT("Palisade fences placed"), Layout.PalisadeFences.Num() >= 18);
		TestTrue(TEXT("Stone graveyard walls placed"), Layout.StoneWalls.Num() >= 16);
		TestTrue(TEXT("Pine trees frame valley"), Layout.PineTrees.Num() >= 25);
		TestTrue(TEXT("Autumn trees add dusk contrast"), Layout.AutumnTrees.Num() >= 8);

		const FVector Spawn = FSelesVillageLayout::GetVillageSpawnLocation();
		TestTrue(TEXT("Hero spawn is within playable bounds"), FSelesVillageLayout::IsLocationWithinPlayableBounds(Spawn));
		TestTrue(TEXT("Hero spawn positioned at SE arrival trail +92 cm"), Spawn.Equals(FVector(-2950.0, 3300.0, 162.0), 0.05));
		TestNearlyEqual(TEXT("Hero spawn yaw faces NW"), FSelesVillageLayout::GetVillageSpawnYaw(), -140.0f, 0.01f);
		TestFalse(TEXT("Far out-of-bounds rejected"), FSelesVillageLayout::IsLocationWithinPlayableBounds(FVector(9000.0, 0.0, 0.0)));
		TestFalse(TEXT("Fallen Z rejected"), FSelesVillageLayout::IsLocationWithinPlayableBounds(FVector(0.0, 0.0, -400.0)));
		TestFalse(TEXT("NaN location rejected"), FSelesVillageLayout::IsLocationWithinPlayableBounds(FVector(NAN, 0.0, 0.0)));

		// Elevation parity with build_seles_world.py::sample_terrain_height_m * 100.0 (sub-millimeter precision)
		const double SquareZ = FSelesVillageLayout::SampleTerrainHeightCm(0.0, 0.0);
		const double SpawnGroundZ = FSelesVillageLayout::SampleTerrainHeightCm(-2950.0, 3300.0);
		const double GraveyardZ = FSelesVillageLayout::SampleTerrainHeightCm(2250.0, -2500.0);
		const double CreekZ = FSelesVillageLayout::SampleTerrainHeightCm(-1750.0, 2100.0);
		const double ManorZ = FSelesVillageLayout::SampleTerrainHeightCm(-550.0, -2350.0);
		const double Intact1Z = FSelesVillageLayout::SampleTerrainHeightCm(1150.0, -650.0);
		const double NorthTrainingZ = FSelesVillageLayout::SampleTerrainHeightCm(3000.0, -150.0);
		const double NorthGateZ = FSelesVillageLayout::SampleTerrainHeightCm(3850.0, 450.0);
		const double SEGateZ = FSelesVillageLayout::SampleTerrainHeightCm(-2350.0, 2700.0);
		const double SETrailBehindZ = FSelesVillageLayout::SampleTerrainHeightCm(-3600.0, 4200.0);
		const double StairMidZ = FSelesVillageLayout::SampleTerrainHeightCm(1025.0, -1975.0);
		const double SESlopeMidZ = FSelesVillageLayout::SampleTerrainHeightCm(-2650.0, 3000.0);
		const double CreekBankZ = FSelesVillageLayout::SampleTerrainHeightCm(-1900.0, 2250.0);
		const double BoundaryNWZ = FSelesVillageLayout::SampleTerrainHeightCm(4900.0, -4700.0);
		const double BoundarySEZ = FSelesVillageLayout::SampleTerrainHeightCm(-4900.0, 4900.0);

		TestNearlyEqual(TEXT("Central square at Z=0"), SquareZ, 0.0, 0.01);
		TestNearlyEqual(TEXT("SE spawn ground at Z=+70 cm"), SpawnGroundZ, 70.0, 0.01);
		TestNearlyEqual(TEXT("NW graveyard plateau at Z=+220 cm"), GraveyardZ, 220.0, 0.01);
		TestNearlyEqual(TEXT("Creek bed at Z=-90 cm"), CreekZ, -90.0, 0.01);
		TestNearlyEqual(TEXT("Manor pad at Z=0 cm"), ManorZ, 0.0, 0.01);
		TestNearlyEqual(TEXT("Intact Cottage 1 pad at Z=+15 cm"), Intact1Z, 15.0, 0.01);
		TestNearlyEqual(TEXT("North training clearing at Z=+55 cm"), NorthTrainingZ, 55.0, 0.01);
		TestNearlyEqual(TEXT("North gate pad at Z=+60 cm"), NorthGateZ, 60.0, 0.01);
		TestNearlyEqual(TEXT("SE gate pad at Z=+15 cm"), SEGateZ, 15.0, 0.01);
		TestNearlyEqual(TEXT("SE trail behind spawn at Z=+180 cm"), SETrailBehindZ, 180.0, 0.01);
		TestNearlyEqual(TEXT("Graveyard stair midpoint matches Blender formula"), StairMidZ, 110.0, 0.01);
		TestNearlyEqual(TEXT("SE arrival slope midpoint matches Blender formula"), SESlopeMidZ, 26.830128, 0.01);
		TestNearlyEqual(TEXT("Creek bank slope matches Blender formula"), CreekBankZ, -31.385061, 0.01);
		TestNearlyEqual(TEXT("NW cliff rim matches Blender formula"), BoundaryNWZ, 1194.310581, 0.01);
		TestNearlyEqual(TEXT("SE pass rim matches Blender formula"), BoundarySEZ, 318.624003, 0.01);
		TestTrue(TEXT("Graveyard plateau elevated above square"), GraveyardZ > SquareZ + 180.0);
		TestTrue(TEXT("Creek bed carved below square"), CreekZ < SquareZ - 50.0);

		// Key landmarks match render_seles_overview.py transforms
		TestTrue(TEXT("Well placed at (0, 0, 0)"), Layout.WellTransform.GetLocation().Equals(FVector(0.0, 0.0, 0.0), 0.05));
		TestTrue(TEXT("Manor placed at (-550, -2350, 0)"), Layout.ManorHouseTransform.GetLocation().Equals(FVector(-550.0, -2350.0, 0.0), 0.05));
		TestTrue(TEXT("Ancient oak placed at (+2850, -2950, +220)"), Layout.AncientTreeTransform.GetLocation().Equals(FVector(2850.0, -2950.0, 220.0), 0.05));
		TestTrue(TEXT("Footbridge placed at (-1750, +2100, -4) spanning creek banks"), Layout.FootbridgeTransform.GetLocation().Equals(FVector(-1750.0, 2100.0, -4.0), 0.05));

		// Burn sites pair cleanly with the 3 burned cottages
		if (Layout.BurnedCottages.Num() == 3 && Layout.BurnSites.Num() == 3)
		{
			for (int32 i = 0; i < Layout.BurnedCottages.Num(); ++i)
			{
				const FVector CottagePos = Layout.BurnedCottages[i].GetLocation();
				const FSelesBurnSiteSpec& Site = Layout.BurnSites[i];
				TestNearlyEqual(TEXT("Burn fire XY matches cottage X"), Site.FireLightLocation.X, CottagePos.X, 0.05);
				TestNearlyEqual(TEXT("Burn fire XY matches cottage Y"), Site.FireLightLocation.Y, CottagePos.Y, 0.05);
				TestNearlyEqual(TEXT("Burn fire sits inside roof cavity at Z+170"), Site.FireLightLocation.Z, CottagePos.Z + 170.0, 0.05);
				TestNearlyEqual(TEXT("Burn smoke sits at Z+320"), Site.SmokeLocation.Z, CottagePos.Z + 320.0, 0.05);
			}
			TestTrue(TEXT("Burn sites have distinct flicker phase offsets"),
				!FMath::IsNearlyEqual(Layout.BurnSites[0].FlickerPhaseOffset, Layout.BurnSites[1].FlickerPhaseOffset, 0.05f)
				&& !FMath::IsNearlyEqual(Layout.BurnSites[1].FlickerPhaseOffset, Layout.BurnSites[2].FlickerPhaseOffset, 0.05f));
		}

		// Gate-post blockers leave >= 320 cm clear walkable archway passage
		if (Layout.TimberGates.Num() == 2 && Layout.GatePostBlockers.Num() == 4)
		{
			for (int32 GateIdx = 0; GateIdx < Layout.TimberGates.Num(); ++GateIdx)
			{
				const FTransform& GateXf = Layout.TimberGates[GateIdx];
				const FSelesGatePostBoxSpec& LeftPost = Layout.GatePostBlockers[GateIdx * 2];
				const FSelesGatePostBoxSpec& RightPost = Layout.GatePostBlockers[GateIdx * 2 + 1];

				const FVector LeftCenter = LeftPost.BoxTransform.GetLocation();
				const FVector RightCenter = RightPost.BoxTransform.GetLocation();
				const double CenterToCenterDist = FVector::Dist2D(LeftCenter, RightCenter);
				const double ClearPassageWidth = CenterToCenterDist - (LeftPost.BoxExtent.X + RightPost.BoxExtent.X);
				TestTrue(
					FString::Printf(TEXT("Gate %d side-post clear width >= 320 cm (%.1f cm)"), GateIdx, ClearPassageWidth),
					ClearPassageWidth >= 320.0);

				// Verify gate centerline remains outside both post boxes and box orientations match gate
				const FVector GatePos = GateXf.GetLocation();
				const FVector LocalLeft = GateXf.InverseTransformPosition(LeftCenter);
				const FVector LocalRight = GateXf.InverseTransformPosition(RightCenter);
				TestTrue(TEXT("Gate blockers flank opposite sides of archway"), LocalLeft.X * LocalRight.X < 0.0);
				TestTrue(TEXT("Left post inner face >= 160 cm from center"), FMath::Abs(LocalLeft.X) - LeftPost.BoxExtent.X >= 160.0 - 0.05);
				TestTrue(TEXT("Right post inner face >= 160 cm from center"), FMath::Abs(LocalRight.X) - RightPost.BoxExtent.X >= 160.0 - 0.05);
				TestNearlyEqual(TEXT("Gate post bottom rests on gate ground Z"), LeftCenter.Z - LeftPost.BoxExtent.Z, GatePos.Z, 0.05);
				TestTrue(TEXT("Left post rotation matches gate rotation"), LeftPost.BoxTransform.GetRotation().Equals(GateXf.GetRotation(), 1e-4));
				TestTrue(TEXT("Right post rotation matches gate rotation"), RightPost.BoxTransform.GetRotation().Equals(GateXf.GetRotation(), 1e-4));
			}
		}

		// No two major buildings overlap (< 700 cm center-to-center)
		TArray<FVector> BuildingCenters;
		BuildingCenters.Add(Layout.ManorHouseTransform.GetLocation());
		for (const FTransform& Xf : Layout.IntactCottages) { BuildingCenters.Add(Xf.GetLocation()); }
		for (const FTransform& Xf : Layout.BurnedCottages) { BuildingCenters.Add(Xf.GetLocation()); }
		for (int32 i = 0; i < BuildingCenters.Num(); ++i)
		{
			for (int32 j = i + 1; j < BuildingCenters.Num(); ++j)
			{
				const double Dist = FVector::Dist2D(BuildingCenters[i], BuildingCenters[j]);
				TestTrue(FString::Printf(TEXT("Buildings %d and %d separated (%.0f cm)"), i, j, Dist), Dist >= 700.0);
			}
		}

		// Determinism check
		const FSelesVillagePlacement SecondLayout = FSelesVillageLayout::BuildSelesAftermath();
		TestEqual(TEXT("Deterministic stone wall count"), Layout.StoneWalls.Num(), SecondLayout.StoneWalls.Num());
		TestEqual(TEXT("Deterministic pine tree count"), Layout.PineTrees.Num(), SecondLayout.PineTrees.Num());
		TestTrue(TEXT("Deterministic manor transform"), Layout.ManorHouseTransform.Equals(SecondLayout.ManorHouseTransform, 1e-4));
	});
}

#endif
