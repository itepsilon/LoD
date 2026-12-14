#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/SelesVillageLayout.h"
#include "Field/SelesVillageStage.h"
#include "Game/FieldPlayerController.h"
#include "Game/SelesFieldGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "PhysicsEngine/BodySetup.h"
#include "UI/FieldHUDWidget.h"
#include "AscendantGameTestFlags.h"
#include <cmath>

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedSelesTestWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create(const TCHAR* InTravelUrl = TEXT("/Engine/Maps/Entry?NoBattle"), bool bInBeginPlay = true)
		{
			if (!GEngine)
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!GameInstance || !World)
			{
				return false;
			}
			World->bShouldSimulatePhysics = false;
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			Ctx.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, InTravelUrl ? InTravelUrl : TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
			World->SetGameMode(TravelURL);
			World->InitializeActorsForPlay(TravelURL);
			if (bInBeginPlay)
			{
				World->BeginPlay();
				return World->HasBegunPlay();
			}
			return true;
		}

		void Tick(float DeltaSeconds)
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}

		~FScopedSelesTestWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				if (GameInstance)
				{
					GameInstance->Shutdown();
				}
				if (GEngine)
				{
					GEngine->DestroyWorldContext(World);
				}
				World->DestroyWorld(false);
				World = nullptr;
			}
		}
	};
}

BEGIN_DEFINE_SPEC(FSelesVillageLayoutSpec, "Ascendant.Game.Seles.Layout", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FSelesVillageLayoutSpec)

void FSelesVillageLayoutSpec::Define()
{
	It(TEXT("builds deterministic Seles Raid Aftermath layout with all landmarks, 3 burned cottages, 12 gravestones, and valid bounds"), [this]()
	{
		const FSelesVillagePlacement Layout = FSelesVillageLayout::BuildSelesAftermath();

		TestEqual(TEXT("1 thatched intact cottage placed"), Layout.IntactCottages.Num(), 1);
		TestEqual(TEXT("2 shingled intact cottages placed"), Layout.ShingledCottages.Num(), 2);
		TestEqual(TEXT("3 total intact cottages placed"), Layout.IntactCottages.Num() + Layout.ShingledCottages.Num(), 3);
		TestEqual(TEXT("3 burned cottages placed"), Layout.BurnedCottages.Num(), 3);
		TestEqual(TEXT("3 burn sites match burned cottages"), Layout.BurnSites.Num(), 3);
		TestEqual(TEXT("2 village timber gates placed"), Layout.TimberGates.Num(), 2);
		TestEqual(TEXT("4 gate side-post blockers placed"), Layout.GatePostBlockers.Num(), 4);
		TestEqual(TEXT("12 graveyard headstones placed"), Layout.Gravestones.Num(), 12);
		TestEqual(TEXT("3 training dummies placed"), Layout.TrainingProps.Num(), 3);
		TestEqual(TEXT("2 archery targets placed"), Layout.ArcheryTargets.Num(), 2);
		TestEqual(TEXT("4 village clutter props placed"), Layout.ClutterProps.Num(), 4);
		TestEqual(TEXT("3 porch lanterns placed"), Layout.PorchLanterns.Num(), 3);
		TestEqual(TEXT("3 lantern light locations placed"), Layout.LanternLightLocations.Num(), 3);
		TestTrue(TEXT("VistaRingTransform finite"), !Layout.VistaRingTransform.ContainsNaN());
		TestTrue(TEXT("WaterfallTransform finite and north of creek"), !Layout.WaterfallTransform.ContainsNaN() && Layout.WaterfallTransform.GetLocation().X > 2500.0);
		TestTrue(
			TEXT("WaterfallTransform plunge apron aligns with -42 cm water surface"),
			Layout.WaterfallTransform.GetLocation().Z >= -55.0 && Layout.WaterfallTransform.GetLocation().Z <= -30.0);
		TestTrue(TEXT("Split-rail fences placed"), Layout.SplitRailFences.Num() >= 18);
		TestTrue(TEXT("Palisade fences placed"), Layout.PalisadeFences.Num() >= 18);
		TestTrue(TEXT("Stone graveyard walls placed"), Layout.StoneWalls.Num() >= 16);
		TestTrue(TEXT("Dense valley forest >= 190 total trees"), (Layout.PineTrees.Num() + Layout.SpruceTrees.Num() + Layout.AutumnTrees.Num()) >= 190);
		TestTrue(TEXT("Pine trees frame valley (>= 65)"), Layout.PineTrees.Num() >= 65);
		TestTrue(TEXT("SpruceTrees >= 80"), Layout.SpruceTrees.Num() >= 80);
		TestTrue(TEXT("Autumn trees add dusk contrast (>= 35)"), Layout.AutumnTrees.Num() >= 35);
		TestTrue(TEXT("CliffBoulders >= 65"), Layout.CliffBoulders.Num() >= 65);
		TestTrue(TEXT("GrassTufts >= 400"), Layout.GrassTufts.Num() >= 400);
		TestTrue(TEXT("FernBushes >= 120"), Layout.FernBushes.Num() >= 120);
		TestTrue(TEXT("WildflowerBushes >= 55"), Layout.WildflowerBushes.Num() >= 55);
		TestTrue(TEXT("CreekReeds >= 70"), Layout.CreekReeds.Num() >= 70);
		TestTrue(TEXT("SteppingStones >= 40"), Layout.SteppingStones.Num() >= 40);
		TestTrue(TEXT("FallenLeaves >= 45"), Layout.FallenLeaves.Num() >= 45);
		TestTrue(TEXT("Charred debris clusters placed (>= 25)"), Layout.CharredDebris.Num() >= 25);
		TestTrue(TEXT("Inner tree trunk blockers placed (>= 6)"), Layout.TreeTrunkBlockers.Num() >= 6);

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

		const FVector SavePointLoc = Layout.SavePointTransform.GetLocation();
		const FVector ChestLoc = Layout.TreasureChestTransform.GetLocation();
		const FVector StardustLoc = Layout.StardustTransform.GetLocation();
		TestTrue(TEXT("SavePoint within playable bounds"), FSelesVillageLayout::IsLocationWithinPlayableBounds(SavePointLoc));
		TestTrue(TEXT("TreasureChest within playable bounds"), FSelesVillageLayout::IsLocationWithinPlayableBounds(ChestLoc));
		TestTrue(TEXT("Stardust within playable bounds"), FSelesVillageLayout::IsLocationWithinPlayableBounds(StardustLoc));
		TestTrue(
			TEXT("SavePoint grounded at (-1050, +1350)"),
			SavePointLoc.Equals(FVector(-1050.0, 1350.0, FSelesVillageLayout::SampleTerrainHeightCm(-1050.0, 1350.0)), 0.05));
		TestNearlyEqual(
			TEXT("SavePoint yaw -135"),
			static_cast<float>(FRotator::NormalizeAxis(Layout.SavePointTransform.Rotator().Yaw)),
			-135.0f,
			0.05f);
		TestTrue(
			TEXT("TreasureChest grounded at (-1080, -780)"),
			ChestLoc.Equals(FVector(-1080.0, -780.0, FSelesVillageLayout::SampleTerrainHeightCm(-1080.0, -780.0)), 0.05));
		TestNearlyEqual(
			TEXT("TreasureChest yaw +30"),
			static_cast<float>(FRotator::NormalizeAxis(Layout.TreasureChestTransform.Rotator().Yaw)),
			30.0f,
			0.05f);
		TestTrue(
			TEXT("Stardust grounded +42 cm at (+2410, -2420)"),
			StardustLoc.Equals(FVector(2410.0, -2420.0, FSelesVillageLayout::SampleTerrainHeightCm(2410.0, -2420.0) + 42.0), 0.05));
		TestTrue(
			TEXT("WeaponRack grounded at (+3350, -520)"),
			Layout.WeaponRackTransform.GetLocation().Equals(
				FVector(3350.0, -520.0, FSelesVillageLayout::SampleTerrainHeightCm(3350.0, -520.0)),
				0.05));
		TestTrue(
			TEXT("LogPile grounded at (+3420, +180)"),
			Layout.LogPileTransform.GetLocation().Equals(
				FVector(3420.0, 180.0, FSelesVillageLayout::SampleTerrainHeightCm(3420.0, 180.0)),
				0.05));

		if (Layout.PorchLanterns.Num() == 3 && Layout.LanternLightLocations.Num() == 3)
		{
			for (int32 LanternIdx = 0; LanternIdx < 3; ++LanternIdx)
			{
				TestTrue(
					FString::Printf(TEXT("LanternLight_%d sits 25 cm above PorchLantern_%d mount"), LanternIdx, LanternIdx),
					Layout.LanternLightLocations[LanternIdx].Equals(
						Layout.PorchLanterns[LanternIdx].GetLocation() + FVector(0.0, 0.0, 25.0),
						0.05));
			}
		}

		for (int32 TrunkIdx = 0; TrunkIdx < Layout.TreeTrunkBlockers.Num(); ++TrunkIdx)
		{
			const FSelesTrunkColliderSpec& Trunk = Layout.TreeTrunkBlockers[TrunkIdx];
			TestNearlyEqual(FString::Printf(TEXT("Trunk_%d radius 42 cm"), TrunkIdx), Trunk.Radius, 42.0f, 0.01f);
			TestNearlyEqual(FString::Printf(TEXT("Trunk_%d half-height 220 cm"), TrunkIdx), Trunk.HalfHeight, 220.0f, 0.01f);
			TestTrue(
				FString::Printf(TEXT("Trunk_%d inside walkable zone bounds"), TrunkIdx),
				Trunk.Location.X >= -4200.0 && Trunk.Location.X <= 4400.0
				&& Trunk.Location.Y >= -4000.0 && Trunk.Location.Y <= 4200.0);
		}

		// Verify scattered foliage avoids cobble plaza, footbridge deck, cottage/manor/burned footprints, and graveyard stairs
		auto DistPointSegment2D = [](const FVector& P, const FVector2D& A, const FVector2D& B) -> double
		{
			const FVector2D Ab = B - A;
			const double AbLen2 = Ab.SizeSquared();
			if (AbLen2 < 1e-8)
			{
				return FVector2D::Distance(FVector2D(P.X, P.Y), A);
			}
			const double T = FMath::Clamp(FVector2D::DotProduct(FVector2D(P.X, P.Y) - A, Ab) / AbLen2, 0.0, 1.0);
			return FVector2D::Distance(FVector2D(P.X, P.Y), A + Ab * T);
		};
		auto VerifyFoliageExclusion = [&](const TCHAR* GroupLabel, const TArray<FTransform>& Transforms)
		{
			for (int32 Idx = 0; Idx < Transforms.Num(); ++Idx)
			{
				const FVector Loc = Transforms[Idx].GetLocation();
				TestTrue(FString::Printf(TEXT("%s_%d outside central cobble plaza"), GroupLabel, Idx), FVector::Dist2D(Loc, FVector::ZeroVector) >= 1240.0 - 0.05);
				TestTrue(FString::Printf(TEXT("%s_%d clear of footbridge deck"), GroupLabel, Idx), FVector::Dist2D(Loc, FVector(-1750.0, 2100.0, 0.0)) >= 450.0 - 0.05);
				TestTrue(FString::Printf(TEXT("%s_%d clear of manor footprint"), GroupLabel, Idx), FVector::Dist2D(Loc, Layout.ManorHouseTransform.GetLocation()) >= 550.0 - 0.05);
				for (const FTransform& CottageXf : Layout.IntactCottages)
				{
					TestTrue(FString::Printf(TEXT("%s_%d clear of intact cottage"), GroupLabel, Idx), FVector::Dist2D(Loc, CottageXf.GetLocation()) >= 480.0 - 0.05);
				}
				for (const FTransform& ShingledXf : Layout.ShingledCottages)
				{
					TestTrue(FString::Printf(TEXT("%s_%d clear of shingled cottage"), GroupLabel, Idx), FVector::Dist2D(Loc, ShingledXf.GetLocation()) >= 480.0 - 0.05);
				}
				for (const FTransform& BurnedXf : Layout.BurnedCottages)
				{
					TestTrue(FString::Printf(TEXT("%s_%d clear of burned cottage interior"), GroupLabel, Idx), FVector::Dist2D(Loc, BurnedXf.GetLocation()) >= 520.0 - 0.05);
				}
				TestTrue(
					FString::Printf(TEXT("%s_%d clear of graveyard stair corridor"), GroupLabel, Idx),
					DistPointSegment2D(Loc, FVector2D(700.0, -1850.0), FVector2D(1350.0, -2100.0)) >= 260.0 - 0.05);
			}
		};
		VerifyFoliageExclusion(TEXT("GrassTuft"), Layout.GrassTufts);
		VerifyFoliageExclusion(TEXT("FernBush"), Layout.FernBushes);
		VerifyFoliageExclusion(TEXT("WildflowerBush"), Layout.WildflowerBushes);

		// Verify finite bounds [-6500, 6500] and gate/footbridge/stair clearances across forest, dressing, and clutter
		const FVector SeGatePos(-2350.0, 2700.0, 0.0);
		const FVector NorthGatePos(3850.0, 450.0, 0.0);
		const FVector FootbridgePos(-1750.0, 2100.0, 0.0);
		const FVector2D StairA(700.0, -1850.0);
		const FVector2D StairB(1350.0, -2100.0);

		auto VerifyTransformsFiniteAndInTerrain = [&](const TCHAR* GroupLabel, const TArray<FTransform>& Transforms)
		{
			for (int32 Idx = 0; Idx < Transforms.Num(); ++Idx)
			{
				const FTransform& Xf = Transforms[Idx];
				const FVector Loc = Xf.GetLocation();
				TestFalse(FString::Printf(TEXT("%s_%d finite"), GroupLabel, Idx), Xf.ContainsNaN());
				TestTrue(
					FString::Printf(TEXT("%s_%d within [-6500, 6500]"), GroupLabel, Idx),
					Loc.X >= -6500.0 && Loc.X <= 6500.0 && Loc.Y >= -6500.0 && Loc.Y <= 6500.0);
			}
		};

		auto VerifyTreesClear = [&](const TCHAR* GroupLabel, const TArray<FTransform>& Transforms)
		{
			VerifyTransformsFiniteAndInTerrain(GroupLabel, Transforms);
			for (int32 Idx = 0; Idx < Transforms.Num(); ++Idx)
			{
				const FVector Loc = Transforms[Idx].GetLocation();
				TestTrue(FString::Printf(TEXT("%s_%d clear of SE Gate"), GroupLabel, Idx), FVector::Dist2D(Loc, SeGatePos) >= 420.0 - 0.05);
				TestTrue(FString::Printf(TEXT("%s_%d clear of North Gate"), GroupLabel, Idx), FVector::Dist2D(Loc, NorthGatePos) >= 420.0 - 0.05);
				TestTrue(FString::Printf(TEXT("%s_%d clear of Footbridge deck"), GroupLabel, Idx), FVector::Dist2D(Loc, FootbridgePos) >= 500.0 - 0.05);
				TestTrue(FString::Printf(TEXT("%s_%d clear of Graveyard Stair ramp"), GroupLabel, Idx), DistPointSegment2D(Loc, StairA, StairB) >= 320.0 - 0.05);
			}
		};

		VerifyTreesClear(TEXT("PineTree"), Layout.PineTrees);
		VerifyTreesClear(TEXT("SpruceTree"), Layout.SpruceTrees);
		VerifyTreesClear(TEXT("AutumnTree"), Layout.AutumnTrees);

		// Verify >= 420 cm pairwise horizontal spacing across all 215 forest trees and exact inner TreeTrunkBlockers match
		TArray<FVector> AllTreeLocs;
		AllTreeLocs.Reserve(Layout.PineTrees.Num() + Layout.SpruceTrees.Num() + Layout.AutumnTrees.Num());
		TArray<FVector> InnerWalkableTrees;
		int32 InnerSpruceCount = 0;
		auto CollectTrees = [&](const TArray<FTransform>& Trees, bool bIsSpruce)
		{
			for (const FTransform& TreeXf : Trees)
			{
				const FVector Loc = TreeXf.GetLocation();
				AllTreeLocs.Add(Loc);
				if (Loc.X >= -4200.0 && Loc.X <= 4400.0 && Loc.Y >= -4000.0 && Loc.Y <= 4200.0)
				{
					InnerWalkableTrees.Add(Loc);
					if (bIsSpruce)
					{
						++InnerSpruceCount;
					}
				}
			}
		};
		CollectTrees(Layout.PineTrees, false);
		CollectTrees(Layout.SpruceTrees, true);
		CollectTrees(Layout.AutumnTrees, false);

		for (int32 i = 0; i < AllTreeLocs.Num(); ++i)
		{
			for (int32 j = i + 1; j < AllTreeLocs.Num(); ++j)
			{
				const double DistCm = FVector::Dist2D(AllTreeLocs[i], AllTreeLocs[j]);
				TestTrue(
					FString::Printf(TEXT("Trees %d and %d separated >= 420 cm (%.1f cm)"), i, j, DistCm),
					DistCm >= 420.0 - 0.05);
			}
		}

		TestTrue(TEXT("Inner walkable SpruceTrees included in trunk blockers"), InnerSpruceCount >= 12);
		TestEqual(TEXT("TreeTrunkBlockers count matches inner walkable trees"), Layout.TreeTrunkBlockers.Num(), InnerWalkableTrees.Num());
		for (int32 TreeIdx = 0; TreeIdx < InnerWalkableTrees.Num(); ++TreeIdx)
		{
			const FVector ExpectedCenter = InnerWalkableTrees[TreeIdx] + FVector(0.0, 0.0, 220.0);
			const bool bFound = Layout.TreeTrunkBlockers.ContainsByPredicate([&](const FSelesTrunkColliderSpec& Spec)
			{
				return Spec.Location.Equals(ExpectedCenter, 0.05);
			});
			TestTrue(FString::Printf(TEXT("Inner tree %d has matching TreeTrunkBlocker"), TreeIdx), bFound);
		}

		VerifyTransformsFiniteAndInTerrain(TEXT("WildflowerBush"), Layout.WildflowerBushes);
		static const TPair<FVector2D, FVector2D> StoneWallSegments[] = {
			{ FVector2D(1420.0, -3280.0), FVector2D(3050.0, -3280.0) },
			{ FVector2D(3050.0, -3280.0), FVector2D(3050.0, -1720.0) },
			{ FVector2D(1420.0, -1720.0), FVector2D(3050.0, -1720.0) },
			{ FVector2D(1420.0, -3280.0), FVector2D(1420.0, -2340.0) },
			{ FVector2D(1420.0, -1920.0), FVector2D(1420.0, -1720.0) },
		};
		constexpr int32 CuratedWildflowerCount = 22;
		for (int32 Idx = 0; Idx < Layout.WildflowerBushes.Num(); ++Idx)
		{
			const FVector Loc = Layout.WildflowerBushes[Idx].GetLocation();
			TestTrue(FString::Printf(TEXT("WildflowerBush_%d clear of SE Gate"), Idx), FVector::Dist2D(Loc, SeGatePos) >= 400.0 - 0.05);
			TestTrue(FString::Printf(TEXT("WildflowerBush_%d clear of North Gate"), Idx), FVector::Dist2D(Loc, NorthGatePos) >= 400.0 - 0.05);
			const double MinTreeClearanceCm = (Idx < CuratedWildflowerCount) ? 100.0 : 180.0;
			for (const FVector& TreeLoc : AllTreeLocs)
			{
				TestTrue(
					FString::Printf(TEXT("WildflowerBush_%d >= %.0f cm from forest tree trunks"), Idx, MinTreeClearanceCm),
					FVector::Dist2D(Loc, TreeLoc) >= MinTreeClearanceCm - 0.05);
			}
			for (const TPair<FVector2D, FVector2D>& Seg : StoneWallSegments)
			{
				TestTrue(
					FString::Printf(TEXT("WildflowerBush_%d >= 120 cm from stone wall centerline"), Idx),
					DistPointSegment2D(Loc, Seg.Key, Seg.Value) >= 120.0 - 0.05);
			}
		}

		VerifyTransformsFiniteAndInTerrain(TEXT("CreekReed"), Layout.CreekReeds);
		for (int32 Idx = 0; Idx < Layout.CreekReeds.Num(); ++Idx)
		{
			const FVector Loc = Layout.CreekReeds[Idx].GetLocation();
			TestTrue(FString::Printf(TEXT("CreekReed_%d clear of Footbridge deck"), Idx), FVector::Dist2D(Loc, FootbridgePos) >= 430.0 - 0.05);
			TestTrue(FString::Printf(TEXT("CreekReed_%d clear of SE Gate"), Idx), FVector::Dist2D(Loc, SeGatePos) >= 400.0 - 0.05);
			TestTrue(FString::Printf(TEXT("CreekReed_%d clear of North Gate"), Idx), FVector::Dist2D(Loc, NorthGatePos) >= 400.0 - 0.05);
			TestTrue(FString::Printf(TEXT("CreekReed_%d clear of Graveyard Stair ramp"), Idx), DistPointSegment2D(Loc, StairA, StairB) >= 260.0 - 0.05);
		}

		VerifyTransformsFiniteAndInTerrain(TEXT("SteppingStone"), Layout.SteppingStones);
		for (int32 Idx = 0; Idx < Layout.SteppingStones.Num(); ++Idx)
		{
			const FVector Loc = Layout.SteppingStones[Idx].GetLocation();
			TestTrue(FString::Printf(TEXT("SteppingStone_%d clear of Footbridge wooden deck"), Idx), FVector::Dist2D(Loc, FootbridgePos) >= 290.0 - 0.05);
			TestTrue(FString::Printf(TEXT("SteppingStone_%d clear of SE Gate threshold (>= 150 cm)"), Idx), FVector::Dist2D(Loc, SeGatePos) >= 150.0 - 0.05);
			TestTrue(FString::Printf(TEXT("SteppingStone_%d clear of North Gate threshold (>= 150 cm)"), Idx), FVector::Dist2D(Loc, NorthGatePos) >= 150.0 - 0.05);
		}

		VerifyTransformsFiniteAndInTerrain(TEXT("FallenLeaf"), Layout.FallenLeaves);
		for (int32 Idx = 0; Idx < Layout.FallenLeaves.Num(); ++Idx)
		{
			const FVector Loc = Layout.FallenLeaves[Idx].GetLocation();
			TestTrue(FString::Printf(TEXT("FallenLeaf_%d clear of SE Gate"), Idx), FVector::Dist2D(Loc, SeGatePos) >= 400.0 - 0.05);
			TestTrue(FString::Printf(TEXT("FallenLeaf_%d clear of North Gate"), Idx), FVector::Dist2D(Loc, NorthGatePos) >= 400.0 - 0.05);
			TestTrue(FString::Printf(TEXT("FallenLeaf_%d clear of Footbridge deck"), Idx), FVector::Dist2D(Loc, FootbridgePos) >= 450.0 - 0.05);
			TestTrue(FString::Printf(TEXT("FallenLeaf_%d clear of Graveyard Stair ramp"), Idx), DistPointSegment2D(Loc, StairA, StairB) >= 260.0 - 0.05);
		}

		VerifyTransformsFiniteAndInTerrain(TEXT("CliffBoulder"), Layout.CliffBoulders);
		VerifyTransformsFiniteAndInTerrain(TEXT("GrassTuft"), Layout.GrassTufts);
		VerifyTransformsFiniteAndInTerrain(TEXT("FernBush"), Layout.FernBushes);
		VerifyTransformsFiniteAndInTerrain(TEXT("ClutterProp"), Layout.ClutterProps);
		for (int32 Idx = 0; Idx < Layout.ClutterProps.Num(); ++Idx)
		{
			const FVector Loc = Layout.ClutterProps[Idx].GetLocation();
			TestTrue(FString::Printf(TEXT("Clutter_%d clear of Manor House"), Idx), FVector::Dist2D(Loc, Layout.ManorHouseTransform.GetLocation()) >= 600.0 - 0.05);
			for (const FTransform& CottageXf : Layout.IntactCottages)
			{
				TestTrue(FString::Printf(TEXT("Clutter_%d clear of IntactCottage"), Idx), FVector::Dist2D(Loc, CottageXf.GetLocation()) >= 550.0 - 0.05);
			}
			for (const FTransform& ShingledXf : Layout.ShingledCottages)
			{
				TestTrue(FString::Printf(TEXT("Clutter_%d clear of ShingledCottage"), Idx), FVector::Dist2D(Loc, ShingledXf.GetLocation()) >= 550.0 - 0.05);
			}
			for (const FTransform& BurnedXf : Layout.BurnedCottages)
			{
				TestTrue(FString::Printf(TEXT("Clutter_%d clear of BurnedCottage"), Idx), FVector::Dist2D(Loc, BurnedXf.GetLocation()) >= 550.0 - 0.05);
			}
		}

		for (int32 BoulderIdx = 0; BoulderIdx < Layout.CliffBoulders.Num(); ++BoulderIdx)
		{
			const FVector BoulderLoc = Layout.CliffBoulders[BoulderIdx].GetLocation();
			TestTrue(
				FString::Printf(TEXT("CliffBoulder_%d clear of footbridge deck"), BoulderIdx),
				FVector::Dist2D(BoulderLoc, FVector(-1750.0, 2100.0, 0.0)) >= 500.0 - 0.05);
			TestTrue(
				FString::Printf(TEXT("CliffBoulder_%d outside central cobble plaza"), BoulderIdx),
				FVector::Dist2D(BoulderLoc, FVector::ZeroVector) >= 1200.0 - 0.05);
			TestTrue(
				FString::Printf(TEXT("CliffBoulder_%d clear of SE Gate"), BoulderIdx),
				FVector::Dist2D(BoulderLoc, SeGatePos) >= 450.0 - 0.05);
			TestTrue(
				FString::Printf(TEXT("CliffBoulder_%d clear of North Gate"), BoulderIdx),
				FVector::Dist2D(BoulderLoc, NorthGatePos) >= 450.0 - 0.05);
			TestTrue(
				FString::Printf(TEXT("CliffBoulder_%d clear of Graveyard Stair ramp"), BoulderIdx),
				DistPointSegment2D(BoulderLoc, StairA, StairB) >= 260.0 - 0.05);
		}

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
				TestNearlyEqual(TEXT("Left gate post bottom rests on gate ground Z"), LeftCenter.Z - LeftPost.BoxExtent.Z, GatePos.Z, 0.05);
				TestNearlyEqual(TEXT("Right gate post bottom rests on gate ground Z"), RightCenter.Z - RightPost.BoxExtent.Z, GatePos.Z, 0.05);
				TestNearlyEqual(TEXT("Left post aligned to gate local Y=0"), LocalLeft.Y, 0.0, 0.05);
				TestNearlyEqual(TEXT("Right post aligned to gate local Y=0"), LocalRight.Y, 0.0, 0.05);
				TestNearlyEqual(TEXT("Gate posts symmetric along local X"), LocalLeft.X, -LocalRight.X, 0.05);
				TestTrue(TEXT("Left post rotation matches gate rotation"), LeftPost.BoxTransform.GetRotation().Equals(GateXf.GetRotation(), 1e-4));
				TestTrue(TEXT("Right post rotation matches gate rotation"), RightPost.BoxTransform.GetRotation().Equals(GateXf.GetRotation(), 1e-4));
			}
		}

		// No two major buildings overlap (< 700 cm center-to-center)
		TArray<FVector> BuildingCenters;
		BuildingCenters.Add(Layout.ManorHouseTransform.GetLocation());
		for (const FTransform& Xf : Layout.IntactCottages) { BuildingCenters.Add(Xf.GetLocation()); }
		for (const FTransform& Xf : Layout.ShingledCottages) { BuildingCenters.Add(Xf.GetLocation()); }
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
		TestTrue(TEXT("Deterministic VistaRing transform"), Layout.VistaRingTransform.Equals(SecondLayout.VistaRingTransform, 1e-4));
		TestTrue(TEXT("Deterministic Waterfall transform"), Layout.WaterfallTransform.Equals(SecondLayout.WaterfallTransform, 1e-4));
		TestEqual(TEXT("Deterministic shingled cottage count"), Layout.ShingledCottages.Num(), SecondLayout.ShingledCottages.Num());
		TestEqual(TEXT("Deterministic stone wall count"), Layout.StoneWalls.Num(), SecondLayout.StoneWalls.Num());
		TestEqual(TEXT("Deterministic pine tree count"), Layout.PineTrees.Num(), SecondLayout.PineTrees.Num());
		TestEqual(TEXT("Deterministic spruce tree count"), Layout.SpruceTrees.Num(), SecondLayout.SpruceTrees.Num());
		TestEqual(TEXT("Deterministic autumn tree count"), Layout.AutumnTrees.Num(), SecondLayout.AutumnTrees.Num());
		TestEqual(TEXT("Deterministic cliff boulder count"), Layout.CliffBoulders.Num(), SecondLayout.CliffBoulders.Num());
		TestEqual(TEXT("Deterministic grass tuft count"), Layout.GrassTufts.Num(), SecondLayout.GrassTufts.Num());
		TestEqual(TEXT("Deterministic fern bush count"), Layout.FernBushes.Num(), SecondLayout.FernBushes.Num());
		TestEqual(TEXT("Deterministic wildflower bush count"), Layout.WildflowerBushes.Num(), SecondLayout.WildflowerBushes.Num());
		TestEqual(TEXT("Deterministic creek reed count"), Layout.CreekReeds.Num(), SecondLayout.CreekReeds.Num());
		TestEqual(TEXT("Deterministic stepping stone count"), Layout.SteppingStones.Num(), SecondLayout.SteppingStones.Num());
		TestEqual(TEXT("Deterministic fallen leaves count"), Layout.FallenLeaves.Num(), SecondLayout.FallenLeaves.Num());
		TestEqual(TEXT("Deterministic charred debris count"), Layout.CharredDebris.Num(), SecondLayout.CharredDebris.Num());
		TestEqual(TEXT("Deterministic trunk blocker count"), Layout.TreeTrunkBlockers.Num(), SecondLayout.TreeTrunkBlockers.Num());
		TestTrue(TEXT("Deterministic manor transform"), Layout.ManorHouseTransform.Equals(SecondLayout.ManorHouseTransform, 1e-4));
		TestTrue(TEXT("Deterministic SavePoint transform"), Layout.SavePointTransform.Equals(SecondLayout.SavePointTransform, 1e-4));
		TestTrue(TEXT("Deterministic TreasureChest transform"), Layout.TreasureChestTransform.Equals(SecondLayout.TreasureChestTransform, 1e-4));
		TestTrue(TEXT("Deterministic Stardust transform"), Layout.StardustTransform.Equals(SecondLayout.StardustTransform, 1e-4));

		AddInfo(FString::Printf(
			TEXT("Seles layout counts: Intact=%d Shingled=%d Burned=%d Gates=%d GatePosts=%d Pines=%d Spruce=%d Autumn=%d Trunks=%d Boulders=%d Grass=%d Ferns=%d Wildflowers=%d Reeds=%d Stones=%d Leaves=%d Debris=%d SplitRail=%d Palisade=%d StoneWalls=%d Gravestones=%d Training=%d Targets=%d Clutter=%d Lanterns=%d LanternLights=%d"),
			Layout.IntactCottages.Num(),
			Layout.ShingledCottages.Num(),
			Layout.BurnedCottages.Num(),
			Layout.TimberGates.Num(),
			Layout.GatePostBlockers.Num(),
			Layout.PineTrees.Num(),
			Layout.SpruceTrees.Num(),
			Layout.AutumnTrees.Num(),
			Layout.TreeTrunkBlockers.Num(),
			Layout.CliffBoulders.Num(),
			Layout.GrassTufts.Num(),
			Layout.FernBushes.Num(),
			Layout.WildflowerBushes.Num(),
			Layout.CreekReeds.Num(),
			Layout.SteppingStones.Num(),
			Layout.FallenLeaves.Num(),
			Layout.CharredDebris.Num(),
			Layout.SplitRailFences.Num(),
			Layout.PalisadeFences.Num(),
			Layout.StoneWalls.Num(),
			Layout.Gravestones.Num(),
			Layout.TrainingProps.Num(),
			Layout.ArcheryTargets.Num(),
			Layout.ClutterProps.Num(),
			Layout.PorchLanterns.Num(),
			Layout.LanternLightLocations.Num()));
	});
}

BEGIN_DEFINE_SPEC(FSelesVillageStageSpec, "Ascendant.Game.Seles.Stage", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FSelesVillageStageSpec)

void FSelesVillageStageSpec::Define()
{
	It(TEXT("spawns ASelesVillageStage with idempotent layout build, walkable gate arch collision, golden late-afternoon atmosphere, and smooth fire flicker"), [this]()
	{
		FScopedSelesTestWorld TestWorld;
		if (!TestTrue(TEXT("Created Seles stage test world"), TestWorld.Create()))
		{
			return;
		}

		const FSelesVillagePlacement Layout = FSelesVillageLayout::BuildSelesAftermath();
		ASelesVillageStage* Stage = TestWorld.World->SpawnActor<ASelesVillageStage>();
		if (!TestNotNull(TEXT("ASelesVillageStage spawned"), Stage))
		{
			return;
		}

		// Idempotent double BuildFromLayout() (on top of OnConstruction) produces identical counts
		Stage->BuildFromLayout(Layout);
		Stage->BuildFromLayout(Layout);

		TestEqual(TEXT("3 total intact cottages populated"), Stage->GetIntactCottageCount(), 3);
		TestEqual(TEXT("1 thatched intact cottage populated"), Stage->GetIntactCottagesHISM() ? Stage->GetIntactCottagesHISM()->GetInstanceCount() : -1, 1);
		TestEqual(TEXT("2 shingled intact cottages populated"), Stage->GetShingledCottagesHISM() ? Stage->GetShingledCottagesHISM()->GetInstanceCount() : -1, 2);
		TestEqual(TEXT("3 burned cottages populated"), Stage->GetBurnedCottageCount(), 3);
		TestEqual(TEXT("2 timber gates populated"), Stage->GetTimberGatesHISM() ? Stage->GetTimberGatesHISM()->GetInstanceCount() : -1, 2);
		TestEqual(TEXT("12 gravestones populated"), Stage->GetGravestonesHISM() ? Stage->GetGravestonesHISM()->GetInstanceCount() : -1, 12);
		TestEqual(TEXT("4 gate post blockers active"), Stage->GetGatePostColliderCount(), 4);
		TestEqual(TEXT("Tree trunk blockers match layout"), Stage->GetTreeTrunkColliderCount(), Layout.TreeTrunkBlockers.Num());
		TestTrue(TEXT("Tree trunk blockers active (>= 6)"), Stage->GetTreeTrunkColliderCount() >= 6);
		TestEqual(TEXT("3 fire lights active"), Stage->GetFireLightCount(), 3);
		TestEqual(TEXT("3 lantern lights active"), Stage->GetLanternLightCount(), 3);
		TestEqual(TEXT("3 smoke plume 3D meshes active"), Stage->GetSmokePlumeMeshCount(), 3);
		TestEqual(TEXT("3 fire flame 3D meshes active"), Stage->GetFireFlameMeshCount(), 3);
		TestEqual(TEXT("3 ember cloud 3D meshes active"), Stage->GetEmberCloudMeshCount(), 3);
		const bool bHasAuthoredSmokeMesh = FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_SmokePlume"));
		const bool bHasAuthoredEmberMesh = FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_EmberCloud"));
		TestEqual(TEXT("Legacy smoke Niagara components suppressed iff 3D smoke mesh exists"), Stage->GetSmokeComponentCount(), bHasAuthoredSmokeMesh ? 0 : 3);
		TestEqual(TEXT("Legacy ember Niagara components suppressed iff 3D ember mesh exists"), Stage->GetEmberComponentCount(), bHasAuthoredEmberMesh ? 0 : 3);
		TestEqual(TEXT("Pine tree instances match layout"), Stage->GetPineTreesHISM() ? Stage->GetPineTreesHISM()->GetInstanceCount() : -1, Layout.PineTrees.Num());
		TestEqual(TEXT("Spruce tree instances match layout"), Stage->GetSpruceTreesHISM() ? Stage->GetSpruceTreesHISM()->GetInstanceCount() : -1, Layout.SpruceTrees.Num());
		TestEqual(TEXT("Autumn tree instances match layout"), Stage->GetAutumnTreesHISM() ? Stage->GetAutumnTreesHISM()->GetInstanceCount() : -1, Layout.AutumnTrees.Num());
		TestEqual(TEXT("Cliff boulder instances match layout"), Stage->GetCliffBouldersHISM() ? Stage->GetCliffBouldersHISM()->GetInstanceCount() : -1, Layout.CliffBoulders.Num());
		TestTrue(TEXT("Cliff boulders populated (>= 35)"), (Stage->GetCliffBouldersHISM() ? Stage->GetCliffBouldersHISM()->GetInstanceCount() : 0) >= 35);
		TestEqual(TEXT("Grass tuft instances match layout"), Stage->GetGrassTuftsHISM() ? Stage->GetGrassTuftsHISM()->GetInstanceCount() : -1, Layout.GrassTufts.Num());
		TestTrue(TEXT("Grass tufts populated (>= 200)"), (Stage->GetGrassTuftsHISM() ? Stage->GetGrassTuftsHISM()->GetInstanceCount() : 0) >= 200);
		TestEqual(TEXT("Fern bush instances match layout"), Stage->GetFernBushesHISM() ? Stage->GetFernBushesHISM()->GetInstanceCount() : -1, Layout.FernBushes.Num());
		TestTrue(TEXT("Fern bushes populated (>= 70)"), (Stage->GetFernBushesHISM() ? Stage->GetFernBushesHISM()->GetInstanceCount() : 0) >= 70);
		TestEqual(TEXT("Wildflower bush instances match layout"), Stage->GetWildflowerBushesHISM() ? Stage->GetWildflowerBushesHISM()->GetInstanceCount() : -1, Layout.WildflowerBushes.Num());
		TestEqual(TEXT("Creek reed instances match layout"), Stage->GetCreekReedsHISM() ? Stage->GetCreekReedsHISM()->GetInstanceCount() : -1, Layout.CreekReeds.Num());
		TestEqual(TEXT("Stepping stone instances match layout"), Stage->GetSteppingStonesHISM() ? Stage->GetSteppingStonesHISM()->GetInstanceCount() : -1, Layout.SteppingStones.Num());
		TestEqual(TEXT("Fallen leaf instances match layout"), Stage->GetFallenLeavesHISM() ? Stage->GetFallenLeavesHISM()->GetInstanceCount() : -1, Layout.FallenLeaves.Num());
		TestEqual(TEXT("Charred debris instances match layout"), Stage->GetCharredDebrisHISM() ? Stage->GetCharredDebrisHISM()->GetInstanceCount() : -1, Layout.CharredDebris.Num());
		TestEqual(TEXT("Split-rail fence instances match layout"), Stage->GetSplitRailFencesHISM() ? Stage->GetSplitRailFencesHISM()->GetInstanceCount() : -1, Layout.SplitRailFences.Num());
		TestEqual(TEXT("Palisade fence instances match layout"), Stage->GetPalisadeFencesHISM() ? Stage->GetPalisadeFencesHISM()->GetInstanceCount() : -1, Layout.PalisadeFences.Num());
		TestEqual(TEXT("Stone wall instances match layout"), Stage->GetStoneWallsHISM() ? Stage->GetStoneWallsHISM()->GetInstanceCount() : -1, Layout.StoneWalls.Num());
		TestEqual(TEXT("Training dummy instances match layout"), Stage->GetTrainingPropsHISM() ? Stage->GetTrainingPropsHISM()->GetInstanceCount() : -1, Layout.TrainingProps.Num());
		TestEqual(TEXT("Archery target instances match layout"), Stage->GetArcheryTargetsHISM() ? Stage->GetArcheryTargetsHISM()->GetInstanceCount() : -1, Layout.ArcheryTargets.Num());
		TestEqual(TEXT("Clutter instances match layout"), Stage->GetClutterHISM() ? Stage->GetClutterHISM()->GetInstanceCount() : -1, Layout.ClutterProps.Num());
		TestEqual(TEXT("Porch lantern instances match layout"), Stage->GetPorchLanternsHISM() ? Stage->GetPorchLanternsHISM()->GetInstanceCount() : -1, Layout.PorchLanterns.Num());

		const bool bAllPrimaryAuthoredMeshesExist =
			FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Terrain"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_ManorHouse"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Well"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_AncientTree"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Footbridge"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CottageIntact"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CottageShingled"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CottageBurned"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_TimberGate"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CliffBoulder"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_SavePoint"))
			&& FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_TreasureChest"));
		TestEqual(
			TEXT("Authored mesh flag matches all 12 primary/hero package presences"),
			Stage->IsUsingAuthoredMeshes(),
			bAllPrimaryAuthoredMeshesExist);

		auto VerifyHeroStaticMesh = [this](const TCHAR* Label, const UStaticMeshComponent* Comp)
		{
			if (TestNotNull(Label, Comp))
			{
				TestTrue(FString::Printf(TEXT("%s is visible"), Label), Comp->IsVisible());
				TestNotNull(FString::Printf(TEXT("%s has assigned mesh"), Label), Comp->GetStaticMesh().Get());
			}
		};
		VerifyHeroStaticMesh(TEXT("TerrainComp"), Stage->GetTerrainComp());
		VerifyHeroStaticMesh(TEXT("VistaRingComp"), Stage->GetVistaRingComp());
		VerifyHeroStaticMesh(TEXT("WaterComp"), Stage->GetWaterComp());
		VerifyHeroStaticMesh(TEXT("WaterfallComp"), Stage->GetWaterfallComp());
		if (const UStaticMeshComponent* Terrain = Stage->GetTerrainComp())
		{
			TestFalse(TEXT("TerrainComp disables distance field lighting to avoid single-sided DFAO blotches"), static_cast<bool>(Terrain->bAffectDistanceFieldLighting));
		}
		if (const UStaticMeshComponent* VistaRing = Stage->GetVistaRingComp())
		{
			TestFalse(TEXT("VistaRingComp does not cast shadows"), static_cast<bool>(VistaRing->CastShadow));
			TestFalse(TEXT("VistaRingComp disables distance field lighting"), static_cast<bool>(VistaRing->bAffectDistanceFieldLighting));
		}
		if (const UStaticMeshComponent* Waterfall = Stage->GetWaterfallComp())
		{
			TestFalse(TEXT("WaterfallComp does not cast shadows"), static_cast<bool>(Waterfall->CastShadow));
		}
		VerifyHeroStaticMesh(TEXT("ManorComp"), Stage->GetManorComp());
		VerifyHeroStaticMesh(TEXT("WellComp"), Stage->GetWellComp());
		VerifyHeroStaticMesh(TEXT("AncientTreeComp"), Stage->GetAncientTreeComp());
		VerifyHeroStaticMesh(TEXT("FootbridgeComp"), Stage->GetFootbridgeComp());
		VerifyHeroStaticMesh(TEXT("SavePointComp"), Stage->GetSavePointComp());
		VerifyHeroStaticMesh(TEXT("TreasureChestComp"), Stage->GetTreasureChestComp());
		VerifyHeroStaticMesh(TEXT("StardustGlintComp"), Stage->GetStardustGlintComp());
		VerifyHeroStaticMesh(TEXT("WeaponRackComp"), Stage->GetWeaponRackComp());
		VerifyHeroStaticMesh(TEXT("LogPileComp"), Stage->GetLogPileComp());

		auto VerifyBlockingCollision = [this](const TCHAR* Label, const UPrimitiveComponent* Comp)
		{
			if (TestNotNull(Label, Comp))
			{
				TestEqual(FString::Printf(TEXT("%s has QueryAndPhysics collision"), Label), Comp->GetCollisionEnabled(), ECollisionEnabled::QueryAndPhysics);
				TestEqual(FString::Printf(TEXT("%s uses ECC_WorldStatic"), Label), Comp->GetCollisionObjectType(), ECC_WorldStatic);
				TestEqual(FString::Printf(TEXT("%s blocks Pawn"), Label), Comp->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
				TestEqual(FString::Printf(TEXT("%s blocks Visibility"), Label), Comp->GetCollisionResponseToChannel(ECC_Visibility), ECR_Block);
				TestEqual(FString::Printf(TEXT("%s blocks WorldDynamic"), Label), Comp->GetCollisionResponseToChannel(ECC_WorldDynamic), ECR_Block);
			}
		};

		VerifyBlockingCollision(TEXT("TerrainComp"), Stage->GetTerrainComp());
		VerifyBlockingCollision(TEXT("FootbridgeComp"), Stage->GetFootbridgeComp());
		VerifyBlockingCollision(TEXT("ManorComp"), Stage->GetManorComp());
		VerifyBlockingCollision(TEXT("WellComp"), Stage->GetWellComp());
		VerifyBlockingCollision(TEXT("AncientTreeComp"), Stage->GetAncientTreeComp());
		VerifyBlockingCollision(TEXT("SavePointComp"), Stage->GetSavePointComp());
		VerifyBlockingCollision(TEXT("TreasureChestComp"), Stage->GetTreasureChestComp());
		VerifyBlockingCollision(TEXT("WeaponRackComp"), Stage->GetWeaponRackComp());
		VerifyBlockingCollision(TEXT("LogPileComp"), Stage->GetLogPileComp());
		VerifyBlockingCollision(TEXT("IntactCottagesHISM"), Stage->GetIntactCottagesHISM());
		VerifyBlockingCollision(TEXT("ShingledCottagesHISM"), Stage->GetShingledCottagesHISM());
		VerifyBlockingCollision(TEXT("BurnedCottagesHISM"), Stage->GetBurnedCottagesHISM());
		VerifyBlockingCollision(TEXT("CliffBouldersHISM"), Stage->GetCliffBouldersHISM());
		VerifyBlockingCollision(TEXT("CharredDebrisHISM"), Stage->GetCharredDebrisHISM());
		VerifyBlockingCollision(TEXT("SplitRailFencesHISM"), Stage->GetSplitRailFencesHISM());
		VerifyBlockingCollision(TEXT("PalisadeFencesHISM"), Stage->GetPalisadeFencesHISM());
		VerifyBlockingCollision(TEXT("StoneWallsHISM"), Stage->GetStoneWallsHISM());
		VerifyBlockingCollision(TEXT("GravestonesHISM"), Stage->GetGravestonesHISM());
		VerifyBlockingCollision(TEXT("TrainingPropsHISM"), Stage->GetTrainingPropsHISM());
		VerifyBlockingCollision(TEXT("ArcheryTargetsHISM"), Stage->GetArcheryTargetsHISM());
		VerifyBlockingCollision(TEXT("ClutterHISM"), Stage->GetClutterHISM());

		for (int32 PostIdx = 0; PostIdx < 4; ++PostIdx)
		{
			const UBoxComponent* PostBox = Stage->GetGatePostCollider(PostIdx);
			VerifyBlockingCollision(*FString::Printf(TEXT("GatePostCollider_%d"), PostIdx), PostBox);
			if (PostBox && Layout.GatePostBlockers.IsValidIndex(PostIdx))
			{
				const FSelesGatePostBoxSpec& Spec = Layout.GatePostBlockers[PostIdx];
				TestTrue(
					FString::Printf(TEXT("GatePostCollider_%d matches extent"), PostIdx),
					PostBox->GetUnscaledBoxExtent().Equals(Spec.BoxExtent, 0.1));
				TestTrue(
					FString::Printf(TEXT("GatePostCollider_%d matches location"), PostIdx),
					PostBox->GetRelativeLocation().Equals(Spec.BoxTransform.GetLocation(), 0.1));
			}
		}

		for (int32 TrunkIdx = 0; TrunkIdx < Layout.TreeTrunkBlockers.Num(); ++TrunkIdx)
		{
			const UCapsuleComponent* TrunkCap = Stage->GetTreeTrunkCollider(TrunkIdx);
			VerifyBlockingCollision(*FString::Printf(TEXT("TreeTrunkCollider_%d"), TrunkIdx), TrunkCap);
			if (TrunkCap)
			{
				const FSelesTrunkColliderSpec& Spec = Layout.TreeTrunkBlockers[TrunkIdx];
				TestNearlyEqual(FString::Printf(TEXT("TreeTrunkCollider_%d radius"), TrunkIdx), TrunkCap->GetUnscaledCapsuleRadius(), Spec.Radius, 0.05f);
				TestNearlyEqual(FString::Printf(TEXT("TreeTrunkCollider_%d half-height"), TrunkIdx), TrunkCap->GetUnscaledCapsuleHalfHeight(), Spec.HalfHeight, 0.05f);
				TestTrue(FString::Printf(TEXT("TreeTrunkCollider_%d location"), TrunkIdx), TrunkCap->GetRelativeLocation().Equals(Spec.Location, 0.1));
			}
		}

		auto VerifyNoCollision = [this](const TCHAR* Label, const UPrimitiveComponent* Comp)
		{
			if (TestNotNull(Label, Comp))
			{
				TestEqual(FString::Printf(TEXT("%s has NoCollision"), Label), Comp->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
			}
		};
		VerifyNoCollision(TEXT("TimberGatesHISM"), Stage->GetTimberGatesHISM());
		VerifyNoCollision(TEXT("VistaRingComp"), Stage->GetVistaRingComp());
		VerifyNoCollision(TEXT("WaterComp"), Stage->GetWaterComp());
		VerifyNoCollision(TEXT("WaterfallComp"), Stage->GetWaterfallComp());
		VerifyNoCollision(TEXT("StardustGlintComp"), Stage->GetStardustGlintComp());
		VerifyNoCollision(TEXT("PineTreesHISM"), Stage->GetPineTreesHISM());
		VerifyNoCollision(TEXT("SpruceTreesHISM"), Stage->GetSpruceTreesHISM());
		VerifyNoCollision(TEXT("AutumnTreesHISM"), Stage->GetAutumnTreesHISM());
		VerifyNoCollision(TEXT("GrassTuftsHISM"), Stage->GetGrassTuftsHISM());
		VerifyNoCollision(TEXT("FernBushesHISM"), Stage->GetFernBushesHISM());
		VerifyNoCollision(TEXT("WildflowerBushesHISM"), Stage->GetWildflowerBushesHISM());
		VerifyNoCollision(TEXT("CreekReedsHISM"), Stage->GetCreekReedsHISM());
		VerifyNoCollision(TEXT("SteppingStonesHISM"), Stage->GetSteppingStonesHISM());
		VerifyNoCollision(TEXT("FallenLeavesHISM"), Stage->GetFallenLeavesHISM());
		VerifyNoCollision(TEXT("PorchLanternsHISM"), Stage->GetPorchLanternsHISM());

		auto VerifyDressingCullAndDFL = [this](const TCHAR* Label, const UInstancedStaticMeshComponent* HISM, int32 ExpectedStart, int32 ExpectedEnd)
		{
			if (TestNotNull(Label, HISM))
			{
				int32 StartCull = -1;
				int32 EndCull = -1;
				HISM->GetCullDistances(StartCull, EndCull);
				TestEqual(FString::Printf(TEXT("%s start cull distance"), Label), StartCull, ExpectedStart);
				TestEqual(FString::Printf(TEXT("%s end cull distance"), Label), EndCull, ExpectedEnd);
				TestFalse(FString::Printf(TEXT("%s disables distance field lighting"), Label), static_cast<bool>(HISM->bAffectDistanceFieldLighting));
			}
		};
		VerifyDressingCullAndDFL(TEXT("WildflowerBushesHISM"), Stage->GetWildflowerBushesHISM(), 5500, 7500);
		VerifyDressingCullAndDFL(TEXT("CreekReedsHISM"), Stage->GetCreekReedsHISM(), 5500, 7500);
		VerifyDressingCullAndDFL(TEXT("FallenLeavesHISM"), Stage->GetFallenLeavesHISM(), 4500, 6200);
		const TPair<const TCHAR*, const UInstancedStaticMeshComponent*> TreeHISMs[] = {
			{ TEXT("PineTreesHISM"), Stage->GetPineTreesHISM() },
			{ TEXT("SpruceTreesHISM"), Stage->GetSpruceTreesHISM() },
			{ TEXT("AutumnTreesHISM"), Stage->GetAutumnTreesHISM() },
		};
		for (const auto& Entry : TreeHISMs)
		{
			if (TestNotNull(Entry.Key, Entry.Value))
			{
				TestFalse(FString::Printf(TEXT("%s disables distance field lighting"), Entry.Key), static_cast<bool>(Entry.Value->bAffectDistanceFieldLighting));
			}
		}

		if (const UVolumetricCloudComponent* Cloud = Stage->GetVolumetricCloud(); TestNotNull(TEXT("VolumetricCloud present"), Cloud))
		{
			TestNotNull(TEXT("VolumetricCloud has material assigned"), Cloud->GetMaterial());
			TestNearlyEqual(TEXT("VolumetricCloud bottom altitude 7.0 km"), Cloud->LayerBottomAltitude, 7.0f, 0.05f);
			TestNearlyEqual(TEXT("VolumetricCloud layer height 4.0 km"), Cloud->LayerHeight, 4.0f, 0.05f);
		}

		if (const UDirectionalLightComponent* Sun = Stage->GetSunLight(); TestNotNull(TEXT("SunLight present"), Sun))
		{
			TestNearlyEqual(TEXT("Afternoon SunLight pitch -35.0"), Sun->GetRelativeRotation().Pitch, -35.0, 0.1);
			TestNearlyEqual(TEXT("Afternoon SunLight yaw -44.0"), Sun->GetRelativeRotation().Yaw, -44.0, 0.1);
			TestNearlyEqual(TEXT("Afternoon SunLight intensity 12.8"), Sun->Intensity, 12.8f, 0.05f);
			TestTrue(TEXT("Afternoon SunLight color warm golden sunlight"), Sun->GetLightColor().Equals(FLinearColor(1.0f, 0.89f, 0.73f), 0.02f));
			TestNearlyEqual(TEXT("Afternoon SunLight indirect lighting intensity 1.6"), Sun->IndirectLightingIntensity, 1.6f, 0.02f);
			TestTrue(TEXT("Afternoon SunLight light shaft occlusion enabled"), static_cast<bool>(Sun->bEnableLightShaftOcclusion));
			TestTrue(TEXT("Afternoon SunLight light shaft bloom enabled"), static_cast<bool>(Sun->bEnableLightShaftBloom));
			TestNearlyEqual(TEXT("Afternoon SunLight bloom scale 0.14"), Sun->BloomScale, 0.14f, 0.02f);
			TestNearlyEqual(TEXT("Afternoon SunLight bloom threshold 1.25"), Sun->BloomThreshold, 1.25f, 0.02f);
		}

		if (const USkyLightComponent* Sky = Stage->GetSkyLight(); TestNotNull(TEXT("SkyLight present"), Sky))
		{
			TestNearlyEqual(TEXT("SkyLight intensity 2.0"), Sky->Intensity, 2.0f, 0.02f);
			TestTrue(TEXT("SkyLight real-time capture enabled"), Sky->bRealTimeCapture);
			TestTrue(TEXT("SkyLight lower hemisphere solid color enabled"), Sky->bLowerHemisphereIsBlack);
			TestTrue(TEXT("SkyLight lower hemisphere bounce color"), Sky->LowerHemisphereColor.Equals(FLinearColor(0.28f, 0.27f, 0.22f), 0.01f));
		}

		if (const UExponentialHeightFogComponent* Fog = Stage->GetHeightFog(); TestNotNull(TEXT("HeightFog present"), Fog))
		{
			TestNearlyEqual(TEXT("Afternoon fog density 0.0028"), Fog->FogDensity, 0.0028f, 0.0002f);
			TestNearlyEqual(TEXT("Afternoon fog height falloff 0.16"), Fog->FogHeightFalloff, 0.16f, 0.01f);
			TestNearlyEqual(TEXT("Afternoon fog start distance 2400"), Fog->StartDistance, 2400.0f, 1.0f);
			TestTrue(TEXT("Afternoon fog inscattering crisp sky blue"), Fog->FogInscatteringLuminance.Equals(FLinearColor(0.58f, 0.72f, 0.90f), 0.02f));
			TestTrue(TEXT("Volumetric fog enabled"), Fog->bEnableVolumetricFog);
			TestNearlyEqual(TEXT("Volumetric fog scattering distribution 0.55"), Fog->VolumetricFogScatteringDistribution, 0.55f, 0.02f);
			TestNearlyEqual(TEXT("Volumetric fog extinction scale 0.22"), Fog->VolumetricFogExtinctionScale, 0.22f, 0.02f);
		}

		if (const UPostProcessComponent* PP = Stage->GetPostProcess(); TestNotNull(TEXT("PostProcess present"), PP))
		{
			TestTrue(TEXT("PostProcess is unbound"), static_cast<bool>(PP->bUnbound));
			TestTrue(TEXT("PostProcess overrides AutoExposureMethod"), static_cast<bool>(PP->Settings.bOverride_AutoExposureMethod));
			TestEqual(TEXT("PostProcess AutoExposureMethod is AEM_Histogram"), PP->Settings.AutoExposureMethod, EAutoExposureMethod::AEM_Histogram);
			TestTrue(TEXT("PostProcess overrides AutoExposureMinBrightness"), static_cast<bool>(PP->Settings.bOverride_AutoExposureMinBrightness));
			TestNearlyEqual(TEXT("PostProcess AutoExposureMinBrightness -1.5"), PP->Settings.AutoExposureMinBrightness, -1.5f, 0.01f);
			TestTrue(TEXT("PostProcess overrides AutoExposureMaxBrightness"), static_cast<bool>(PP->Settings.bOverride_AutoExposureMaxBrightness));
			TestNearlyEqual(TEXT("PostProcess AutoExposureMaxBrightness 2.5"), PP->Settings.AutoExposureMaxBrightness, 2.5f, 0.01f);
			TestTrue(TEXT("PostProcess overrides AutoExposureBias"), static_cast<bool>(PP->Settings.bOverride_AutoExposureBias));
			TestNearlyEqual(TEXT("PostProcess AutoExposureBias 0.55"), PP->Settings.AutoExposureBias, 0.55f, 0.01f);
			TestTrue(TEXT("PostProcess overrides FilmSlope"), static_cast<bool>(PP->Settings.bOverride_FilmSlope));
			TestNearlyEqual(TEXT("PostProcess FilmSlope 0.84"), PP->Settings.FilmSlope, 0.84f, 0.01f);
			TestTrue(TEXT("PostProcess overrides FilmToe"), static_cast<bool>(PP->Settings.bOverride_FilmToe));
			TestNearlyEqual(TEXT("PostProcess FilmToe 0.34"), PP->Settings.FilmToe, 0.34f, 0.01f);
			TestTrue(TEXT("PostProcess overrides ColorGain"), static_cast<bool>(PP->Settings.bOverride_ColorGain));
			TestTrue(TEXT("PostProcess ColorGain sunlit highlight"), PP->Settings.ColorGain.Equals(FVector4(1.04, 1.02, 0.98, 1.0), 0.01));
			TestTrue(TEXT("PostProcess overrides ColorGamma"), static_cast<bool>(PP->Settings.bOverride_ColorGamma));
			TestTrue(TEXT("PostProcess ColorGamma bright shadow lift"), PP->Settings.ColorGamma.Equals(FVector4(1.03, 1.03, 1.02, 1.0), 0.01));
			TestTrue(TEXT("PostProcess overrides VignetteIntensity"), static_cast<bool>(PP->Settings.bOverride_VignetteIntensity));
			TestNearlyEqual(TEXT("PostProcess VignetteIntensity 0.08"), PP->Settings.VignetteIntensity, 0.08f, 0.01f);
			TestTrue(TEXT("PostProcess overrides BloomIntensity"), static_cast<bool>(PP->Settings.bOverride_BloomIntensity));
			TestNearlyEqual(TEXT("PostProcess BloomIntensity 0.45"), PP->Settings.BloomIntensity, 0.45f, 0.01f);
			TestTrue(TEXT("PostProcess overrides BloomThreshold"), static_cast<bool>(PP->Settings.bOverride_BloomThreshold));
			TestNearlyEqual(TEXT("PostProcess BloomThreshold 1.4"), PP->Settings.BloomThreshold, 1.4f, 0.01f);
		}

		for (int32 LanternIdx = 0; LanternIdx < 3; ++LanternIdx)
		{
			const UPointLightComponent* Lantern = Stage->GetLanternLight(LanternIdx);
			if (TestNotNull(FString::Printf(TEXT("LanternLight_%d exists"), LanternIdx), Lantern))
			{
				TestTrue(FString::Printf(TEXT("LanternLight_%d visible"), LanternIdx), Lantern->IsVisible());
				TestFalse(FString::Printf(TEXT("LanternLight_%d does not cast shadows"), LanternIdx), static_cast<bool>(Lantern->CastShadows));
				TestTrue(FString::Printf(TEXT("LanternLight_%d warm amber color"), LanternIdx), Lantern->GetLightColor().Equals(FLinearColor(1.0f, 0.68f, 0.32f), 0.02f));
				TestNearlyEqual(FString::Printf(TEXT("LanternLight_%d intensity 1800"), LanternIdx), Lantern->Intensity, 1800.0f, 1.0f);
				TestNearlyEqual(FString::Printf(TEXT("LanternLight_%d attenuation 560"), LanternIdx), Lantern->AttenuationRadius, 560.0f, 1.0f);
				if (Layout.LanternLightLocations.IsValidIndex(LanternIdx))
				{
					TestTrue(
						FString::Printf(TEXT("LanternLight_%d matches location"), LanternIdx),
						Lantern->GetRelativeLocation().Equals(Layout.LanternLightLocations[LanternIdx], 0.1));
				}
			}
		}

		float BeforeIntensities[3] = { 0.0f, 0.0f, 0.0f };
		for (int32 FireIdx = 0; FireIdx < 3; ++FireIdx)
		{
			const FSelesBurnSiteSpec& BurnSpec = Layout.BurnSites[FireIdx];
			const UPointLightComponent* Fire = Stage->GetFireLight(FireIdx);
			if (TestNotNull(FString::Printf(TEXT("FireLight_%d exists"), FireIdx), Fire))
			{
				TestTrue(FString::Printf(TEXT("FireLight_%d visible"), FireIdx), Fire->IsVisible());
				TestTrue(FString::Printf(TEXT("FireLight_%d casts dynamic shadows"), FireIdx), static_cast<bool>(Fire->CastShadows));
				TestTrue(FString::Printf(TEXT("FireLight_%d warm orange color"), FireIdx), Fire->GetLightColor().Equals(FLinearColor(1.0f, 0.42f, 0.10f), 0.02f));
				TestNearlyEqual(FString::Printf(TEXT("FireLight_%d attenuation 1400"), FireIdx), Fire->AttenuationRadius, 1400.0f, 1.0f);
				TestTrue(
					FString::Printf(TEXT("FireLight_%d matches burn site location"), FireIdx),
					Fire->GetRelativeLocation().Equals(BurnSpec.FireLightLocation, 0.1));
				TestTrue(FString::Printf(TEXT("FireLight_%d intensity finite"), FireIdx), FMath::IsFinite(Fire->Intensity));
				TestTrue(FString::Printf(TEXT("FireLight_%d intensity within 6800 +/- 2100"), FireIdx), Fire->Intensity >= 4700.0f && Fire->Intensity <= 8900.0f);
				BeforeIntensities[FireIdx] = Fire->Intensity;
			}
			const UNiagaraComponent* Smoke = Stage->GetSmokePlumeComp(FireIdx);
			if (TestNotNull(FString::Printf(TEXT("SmokePlume_%d exists"), FireIdx), Smoke))
			{
				TestEqual(FString::Printf(TEXT("SmokePlume_%d Niagara visibility"), FireIdx), Smoke->IsVisible(), !bHasAuthoredSmokeMesh);
				TestTrue(
					FString::Printf(TEXT("SmokePlume_%d matches smoke location"), FireIdx),
					Smoke->GetRelativeLocation().Equals(BurnSpec.SmokeLocation, 0.1));
			}
			const UNiagaraComponent* Ember = Stage->GetEmberComp(FireIdx);
			if (TestNotNull(FString::Printf(TEXT("Ember_%d exists"), FireIdx), Ember))
			{
				TestEqual(FString::Printf(TEXT("Ember_%d Niagara visibility"), FireIdx), Ember->IsVisible(), !bHasAuthoredEmberMesh);
				TestTrue(
					FString::Printf(TEXT("Ember_%d matches fire location"), FireIdx),
					Ember->GetRelativeLocation().Equals(BurnSpec.FireLightLocation, 0.1));
			}

			auto VerifyBurnMesh = [&](const TCHAR* MeshLabel, const UStaticMeshComponent* MeshComp)
			{
				if (TestNotNull(FString::Printf(TEXT("%s_%d exists"), MeshLabel, FireIdx), MeshComp))
				{
					TestTrue(FString::Printf(TEXT("%s_%d visible"), MeshLabel, FireIdx), MeshComp->IsVisible());
					TestNotNull(FString::Printf(TEXT("%s_%d has mesh"), MeshLabel, FireIdx), MeshComp->GetStaticMesh().Get());
					TestEqual(FString::Printf(TEXT("%s_%d NoCollision"), MeshLabel, FireIdx), MeshComp->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
					TestFalse(FString::Printf(TEXT("%s_%d no shadow"), MeshLabel, FireIdx), static_cast<bool>(MeshComp->CastShadow));
				}
			};
			VerifyBurnMesh(TEXT("SmokePlumeMesh"), Stage->GetSmokePlumeMeshComp(FireIdx));
			VerifyBurnMesh(TEXT("FireFlameMesh"), Stage->GetFireFlameMeshComp(FireIdx));
			VerifyBurnMesh(TEXT("EmberCloudMesh"), Stage->GetEmberCloudMeshComp(FireIdx));
		}

		double SavePointBeforeZ = 0.0;
		double SavePointBeforeYaw = 0.0;
		float SavePointBeforeLightIntensity = 0.0f;
		double StardustBeforeYaw = 0.0;
		FVector StardustBeforeScale = FVector::OneVector;

		if (const UStaticMeshComponent* SavePoint = Stage->GetSavePointComp())
		{
			SavePointBeforeZ = SavePoint->GetRelativeLocation().Z;
			SavePointBeforeYaw = FRotator::NormalizeAxis(SavePoint->GetRelativeRotation().Yaw);
		}
		if (const UPointLightComponent* SaveLight = Stage->GetSavePointLight(); TestNotNull(TEXT("SavePointLight exists"), SaveLight))
		{
			TestTrue(TEXT("SavePointLight visible"), SaveLight->IsVisible());
			TestTrue(TEXT("SavePointLight cyan color"), SaveLight->GetLightColor().Equals(FLinearColor(0.22f, 0.72f, 1.0f), 0.02f));
			TestNearlyEqual(TEXT("SavePointLight attenuation 680"), SaveLight->AttenuationRadius, 680.0f, 1.0f);
			TestTrue(TEXT("SavePointLight intensity within 2600 +/- 700"), SaveLight->Intensity >= 1900.0f && SaveLight->Intensity <= 3300.0f);
			SavePointBeforeLightIntensity = SaveLight->Intensity;
		}
		if (const UStaticMeshComponent* Stardust = Stage->GetStardustGlintComp())
		{
			StardustBeforeYaw = FRotator::NormalizeAxis(Stardust->GetRelativeRotation().Yaw);
			StardustBeforeScale = Stardust->GetRelativeScale3D();
		}

		TestWorld.Tick(0.25f);

		for (int32 FireIdx = 0; FireIdx < 3; ++FireIdx)
		{
			const UPointLightComponent* Fire = Stage->GetFireLight(FireIdx);
			if (Fire)
			{
				TestTrue(FString::Printf(TEXT("FireLight_%d intensity finite after tick"), FireIdx), FMath::IsFinite(Fire->Intensity));
				TestTrue(FString::Printf(TEXT("FireLight_%d intensity within 6800 +/- 2100 after tick"), FireIdx), Fire->Intensity >= 4700.0f && Fire->Intensity <= 8900.0f);
				TestFalse(
					FString::Printf(TEXT("FireLight_%d intensity flickered after 0.25s tick"), FireIdx),
					FMath::IsNearlyEqual(Fire->Intensity, BeforeIntensities[FireIdx], 1.0f));
			}
		}

		if (const UStaticMeshComponent* SavePoint = Stage->GetSavePointComp())
		{
			const double AfterZ = SavePoint->GetRelativeLocation().Z;
			const double AfterYaw = FRotator::NormalizeAxis(SavePoint->GetRelativeRotation().Yaw);
			TestFalse(TEXT("SavePoint Z bobs after 0.25s tick"), FMath::IsNearlyEqual(AfterZ, SavePointBeforeZ, 0.2));
			TestTrue(TEXT("SavePoint bob amplitude bounded within +/- 6 cm"), FMath::Abs(AfterZ - SavePointBeforeZ) <= 6.1);
			TestFalse(TEXT("SavePoint rotates in yaw after 0.25s tick"), FMath::IsNearlyEqual(AfterYaw, SavePointBeforeYaw, 0.5));
		}
		if (const UPointLightComponent* SaveLight = Stage->GetSavePointLight())
		{
			TestTrue(TEXT("SavePointLight intensity finite after tick"), FMath::IsFinite(SaveLight->Intensity));
			TestTrue(TEXT("SavePointLight intensity within 2600 +/- 700 after tick"), SaveLight->Intensity >= 1900.0f && SaveLight->Intensity <= 3300.0f);
			TestFalse(TEXT("SavePointLight intensity pulses after 0.25s tick"), FMath::IsNearlyEqual(SaveLight->Intensity, SavePointBeforeLightIntensity, 1.0f));
		}
		if (const UStaticMeshComponent* Stardust = Stage->GetStardustGlintComp())
		{
			const double AfterYaw = FRotator::NormalizeAxis(Stardust->GetRelativeRotation().Yaw);
			TestFalse(TEXT("Stardust yaw rotates after 0.25s tick"), FMath::IsNearlyEqual(AfterYaw, StardustBeforeYaw, 0.5));
			TestFalse(TEXT("Stardust scale pulses after 0.25s tick"), Stardust->GetRelativeScale3D().Equals(StardustBeforeScale, 0.01));
		}

		// Verify full idempotency after post-tick rebuild
		Stage->BuildFromLayout(Layout);
		TestEqual(TEXT("Idempotent rebuild preserves 3 total intact cottages"), Stage->GetIntactCottageCount(), 3);
		TestEqual(TEXT("Idempotent rebuild preserves 3 burned cottages"), Stage->GetBurnedCottageCount(), 3);
		TestEqual(TEXT("Idempotent rebuild preserves tree trunk collider count"), Stage->GetTreeTrunkColliderCount(), Layout.TreeTrunkBlockers.Num());
		TestEqual(TEXT("Idempotent rebuild preserves 3 lantern lights"), Stage->GetLanternLightCount(), 3);
		TestEqual(TEXT("Idempotent rebuild preserves 3 smoke plume meshes"), Stage->GetSmokePlumeMeshCount(), 3);
		TestEqual(TEXT("Idempotent rebuild preserves 3 fire flame meshes"), Stage->GetFireFlameMeshCount(), 3);
		TestEqual(TEXT("Idempotent rebuild preserves 3 ember cloud meshes"), Stage->GetEmberCloudMeshCount(), 3);
		TestEqual(TEXT("Idempotent rebuild preserves spruce tree instances"), Stage->GetSpruceTreesHISM() ? Stage->GetSpruceTreesHISM()->GetInstanceCount() : -1, Layout.SpruceTrees.Num());
		TestEqual(TEXT("Idempotent rebuild preserves wildflower bush instances"), Stage->GetWildflowerBushesHISM() ? Stage->GetWildflowerBushesHISM()->GetInstanceCount() : -1, Layout.WildflowerBushes.Num());
		TestEqual(TEXT("Idempotent rebuild preserves creek reed instances"), Stage->GetCreekReedsHISM() ? Stage->GetCreekReedsHISM()->GetInstanceCount() : -1, Layout.CreekReeds.Num());
		TestEqual(TEXT("Idempotent rebuild preserves stepping stone instances"), Stage->GetSteppingStonesHISM() ? Stage->GetSteppingStonesHISM()->GetInstanceCount() : -1, Layout.SteppingStones.Num());
		TestEqual(TEXT("Idempotent rebuild preserves fallen leaf instances"), Stage->GetFallenLeavesHISM() ? Stage->GetFallenLeavesHISM()->GetInstanceCount() : -1, Layout.FallenLeaves.Num());
		TestTrue(TEXT("Idempotent rebuild preserves VistaRing visibility"), Stage->GetVistaRingComp() && Stage->GetVistaRingComp()->IsVisible());
		TestTrue(TEXT("Idempotent rebuild preserves Waterfall visibility"), Stage->GetWaterfallComp() && Stage->GetWaterfallComp()->IsVisible());
	});
}

BEGIN_DEFINE_SPEC(FSelesVillageHeroExplorationSpec, "Ascendant.Game.Seles.HeroExploration", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FSelesVillageHeroExplorationSpec)

void FSelesVillageHeroExplorationSpec::Define()
{
	It(TEXT("spawns ASelesVillageStage and Dart via ASelesFieldGameMode, keeps Dart safely in Seles without Sanctum teleport, and recovers out-of-bounds fall"), [this]()
	{
		FScopedSelesTestWorld TestWorld;
		if (!TestTrue(
			TEXT("Created SelesFieldGameMode world"),
			TestWorld.Create(TEXT("/Engine/Maps/Entry?Game=/Script/AscendantGame.SelesFieldGameMode"))))
		{
			return;
		}

		ASelesFieldGameMode* SelesGM = Cast<ASelesFieldGameMode>(TestWorld.World->GetAuthGameMode());
		if (!TestNotNull(TEXT("ASelesFieldGameMode active"), SelesGM))
		{
			return;
		}

		TestEqual(
			TEXT("SelesFieldGameMode uses AFieldHeroCharacter"),
			SelesGM->DefaultPawnClass.Get(),
			static_cast<UClass*>(AFieldHeroCharacter::StaticClass()));
		TestEqual(
			TEXT("SelesFieldGameMode uses AFieldPlayerController"),
			SelesGM->PlayerControllerClass.Get(),
			static_cast<UClass*>(AFieldPlayerController::StaticClass()));

		int32 StageCount = 0;
		for (TActorIterator<ASelesVillageStage> It(TestWorld.World); It; ++It)
		{
			if (IsValid(*It))
			{
				++StageCount;
			}
		}
		TestEqual(TEXT("Exactly one ASelesVillageStage spawned"), StageCount, 1);

		ASelesVillageStage* Stage = SelesGM->GetStage();
		if (TestNotNull(TEXT("SelesFieldGameMode initialized Stage"), Stage))
		{
			TestEqual(TEXT("Stage built 3 intact cottages"), Stage->GetIntactCottageCount(), 3);
			TestEqual(TEXT("Stage built 3 burned cottages"), Stage->GetBurnedCottageCount(), 3);
		}

		AFieldPlayerController* PC = TestWorld.World->SpawnActor<AFieldPlayerController>();
		if (!TestNotNull(TEXT("AFieldPlayerController spawned"), PC))
		{
			return;
		}
		SelesGM->RestartPlayer(PC);

		AFieldHeroCharacter* Hero = Cast<AFieldHeroCharacter>(PC->GetPawn());
		if (!TestNotNull(TEXT("RestartPlayer spawned and possessed AFieldHeroCharacter"), Hero))
		{
			return;
		}

		const FVector ExpectedSpawn = FSelesVillageLayout::GetVillageSpawnLocation();
		const float ExpectedYaw = FSelesVillageLayout::GetVillageSpawnYaw();
		TestTrue(
			TEXT("Dart spawned at SE arrival trail location"),
			Hero->GetActorLocation().Equals(ExpectedSpawn, 1.0));
		TestNearlyEqual(
			TEXT("Dart faces NW along SE trail"),
			static_cast<float>(FRotator::NormalizeAxis(Hero->GetActorRotation().Yaw)),
			ExpectedYaw,
			0.5f);
		TestNearlyEqual(
			TEXT("ControlRotation pitch set to -12"),
			static_cast<float>(FRotator::NormalizeAxis(PC->GetControlRotation().Pitch)),
			-12.0f,
			0.5f);
		TestNearlyEqual(
			TEXT("ControlRotation yaw matches SE trail spawn"),
			static_cast<float>(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw)),
			ExpectedYaw,
			0.5f);

		TestTrue(TEXT("Dart uses skeletal animation rig"), Hero->IsUsingSkeletalAnim());
		if (TestNotNull(TEXT("Dart resolved skeletal mesh"), Hero->GetResolvedSkeletalMesh()))
		{
			TestEqual(TEXT("Dart resolves SKM_Dart"), Hero->GetResolvedSkeletalMesh()->GetName(), FString(TEXT("SKM_Dart")));
		}
		TestTrue(TEXT("Dart uses authored mesh materials"), Hero->IsUsingAuthoredMeshMaterials());
		TestEqual(TEXT("Dart sheaths sword on weapon_back"), Hero->GetAttachedWeaponSocketName(), FName(TEXT("weapon_back")));

		// Tick world and controller at SE spawn and inside Seles landmarks: never teleports to Sanctum (300, 0, 92) and stays Safe
		const FVector SanctumSpawn(300.0, 0.0, 92.0);
		TestWorld.Tick(0.033f);
		for (int32 Step = 0; Step < 5; ++Step)
		{
			PC->AdvanceFieldSimulationForTesting(0.033f);
		}
		TestTrue(
			TEXT("Ticking at SE spawn keeps Dart at Seles spawn"),
			Hero->GetActorLocation().Equals(ExpectedSpawn, 1.0));
		TestFalse(
			TEXT("Dart was NOT teleported to Sanctum spawn"),
			Hero->GetActorLocation().Equals(SanctumSpawn, 5.0));
		TestEqual(TEXT("Hero ThreatVisualTier remains Safe"), Hero->GetThreatVisualTier(), EFieldThreatTier::Safe);
		TestEqual(TEXT("Controller ThreatModel remains Safe"), PC->GetThreatModel().GetTier(), EFieldThreatTier::Safe);
		if (UFieldHUDWidget* HUD = PC->GetHUDWidget())
		{
			TestEqual(TEXT("HUD displays Seles Village zone"), HUD->GetZoneText().ToString(), FString(TEXT("Seles Village")));
		}

		// Move across village landmarks (Central Square, NW Graveyard) - remains inside Seles
		const FVector SquareSpot(0.0, 0.0, 92.0);
		Hero->SetActorLocation(SquareSpot);
		PC->AdvanceFieldSimulationForTesting(0.05f);
		TestTrue(TEXT("Dart stays at Central Square"), Hero->GetActorLocation().Equals(SquareSpot, 1.0));
		TestEqual(TEXT("Central Square ThreatVisualTier stays Safe"), Hero->GetThreatVisualTier(), EFieldThreatTier::Safe);

		const FVector GraveyardSpot(2250.0, -2500.0, 312.0);
		Hero->SetActorLocation(GraveyardSpot);
		PC->AdvanceFieldSimulationForTesting(0.05f);
		TestTrue(TEXT("Dart stays at NW Graveyard plateau"), Hero->GetActorLocation().Equals(GraveyardSpot, 1.0));
		TestEqual(TEXT("NW Graveyard ThreatVisualTier stays Safe"), Hero->GetThreatVisualTier(), EFieldThreatTier::Safe);

		// Out-of-bounds recovery (Z = -400) cleanly teleports back to Seles spawn, stops velocity, and resets control pitch to -12
		PC->SetControlRotation(FRotator(5.0, 25.0, 0.0));
		if (UCharacterMovementComponent* MoveComp = Hero->GetCharacterMovement())
		{
			MoveComp->Velocity = FVector(180.0, -220.0, -760.0);
		}
		Hero->SetActorLocation(FVector(-2950.0, 3300.0, -400.0));
		PC->AdvanceFieldSimulationForTesting(0.033f);

		TestTrue(
			TEXT("Out-of-bounds Hero recovered to Seles Village spawn location"),
			Hero->GetActorLocation().Equals(ExpectedSpawn, 1.0));
		TestNearlyEqual(
			TEXT("Recovered Hero faces NW"),
			static_cast<float>(FRotator::NormalizeAxis(Hero->GetActorRotation().Yaw)),
			ExpectedYaw,
			0.5f);
		TestNearlyEqual(
			TEXT("OOB recovered ControlRotation pitch reset to -12"),
			static_cast<float>(FRotator::NormalizeAxis(PC->GetControlRotation().Pitch)),
			-12.0f,
			0.5f);
		TestNearlyEqual(
			TEXT("OOB recovered ControlRotation yaw reset to NW"),
			static_cast<float>(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw)),
			ExpectedYaw,
			0.5f);
		if (const UCharacterMovementComponent* MoveComp = Hero->GetCharacterMovement())
		{
			TestTrue(TEXT("Recovered Hero velocity stopped"), MoveComp->Velocity.IsNearlyZero());
		}
		TestEqual(TEXT("Recovered Hero remains Safe"), Hero->GetThreatVisualTier(), EFieldThreatTier::Safe);

		// XY out-of-bounds beyond Seles valley perimeter also recovers to Seles spawn
		Hero->SetActorLocation(FVector(6500.0, 0.0, 120.0));
		PC->AdvanceFieldSimulationForTesting(0.033f);
		TestTrue(
			TEXT("XY out-of-bounds Hero recovered to Seles Village spawn location"),
			Hero->GetActorLocation().Equals(ExpectedSpawn, 1.0));
	});

	It(TEXT("reuses pre-placed ASelesVillageStage without duplicating it and positions pre-possessed pawn on StartPlay"), [this]()
	{
		FScopedSelesTestWorld TestWorld;
		if (!TestTrue(
			TEXT("Created SelesFieldGameMode world prior to BeginPlay"),
			TestWorld.Create(TEXT("/Engine/Maps/Entry?Game=/Script/AscendantGame.SelesFieldGameMode"), false)))
		{
			return;
		}

		ASelesVillageStage* PrePlacedStage = TestWorld.World->SpawnActor<ASelesVillageStage>();
		AFieldPlayerController* PrePC = TestWorld.World->SpawnActor<AFieldPlayerController>();
		AFieldHeroCharacter* PreHero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FVector(500.0, 500.0, 200.0),
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("Pre-placed stage spawned"), PrePlacedStage)
			|| !TestNotNull(TEXT("Pre-placed PC spawned"), PrePC)
			|| !TestNotNull(TEXT("Pre-placed Hero spawned"), PreHero))
		{
			return;
		}
		PrePC->Possess(PreHero);

		TestWorld.World->BeginPlay();
		if (!TestTrue(TEXT("World began play"), TestWorld.World->HasBegunPlay()))
		{
			return;
		}

		ASelesFieldGameMode* SelesGM = Cast<ASelesFieldGameMode>(TestWorld.World->GetAuthGameMode());
		if (!TestNotNull(TEXT("ASelesFieldGameMode active"), SelesGM))
		{
			return;
		}

		int32 StageCount = 0;
		for (TActorIterator<ASelesVillageStage> It(TestWorld.World); It; ++It)
		{
			if (IsValid(*It))
			{
				++StageCount;
			}
		}
		TestEqual(TEXT("Pre-placed ASelesVillageStage was reused without duplication"), StageCount, 1);
		TestEqual(TEXT("GameMode GetStage matches pre-placed Stage"), SelesGM->GetStage(), PrePlacedStage);
		TestEqual(TEXT("Reused Stage built 3 intact cottages"), PrePlacedStage->GetIntactCottageCount(), 3);
		TestEqual(TEXT("Reused Stage built 3 burned cottages"), PrePlacedStage->GetBurnedCottageCount(), 3);

		TestTrue(
			TEXT("Pre-possessed Hero repositioned to Seles spawn on StartPlay"),
			PreHero->GetActorLocation().Equals(FSelesVillageLayout::GetVillageSpawnLocation(), 1.0));
		TestNearlyEqual(
			TEXT("Pre-possessed Hero yaw set to Seles spawn yaw"),
			static_cast<float>(FRotator::NormalizeAxis(PreHero->GetActorRotation().Yaw)),
			FSelesVillageLayout::GetVillageSpawnYaw(),
			0.5f);
	});
}

BEGIN_DEFINE_SPEC(FSelesVillageContentAssetsSpec, "Ascendant.Game.Seles.ContentAssets", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FSelesVillageContentAssetsSpec)

void FSelesVillageContentAssetsSpec::Define()
{
	It(TEXT("loads all 39 Seles meshes, vertex-blended terrain & AAA VFX/landmark materials, Niagara VFX, L_SelesVillage map, authored stage slots, and walkable line-trace collisions"), [this]()
	{
		struct FSelesMeshExpectation
		{
			const TCHAR* AssetName;
			int32 ExpectedSlots;
			bool bExpectNanite;
			bool bExpectComplexCollision;
		};

		static constexpr FSelesMeshExpectation ExpectedMeshes[] = {
			{ TEXT("SM_Seles_Terrain"), 1, true, true },
			{ TEXT("SM_Seles_VistaRing"), 1, true, false },
			{ TEXT("SM_Seles_CreekWater"), 1, false, false },
			{ TEXT("SM_Seles_Waterfall"), 1, false, false },
			{ TEXT("SM_Seles_ManorHouse"), 1, true, true },
			{ TEXT("SM_Seles_CottageIntact"), 1, true, true },
			{ TEXT("SM_Seles_CottageShingled"), 1, true, true },
			{ TEXT("SM_Seles_CottageBurned"), 1, true, true },
			{ TEXT("SM_Seles_Well"), 1, true, true },
			{ TEXT("SM_Seles_AncientTree"), 1, true, true },
			{ TEXT("SM_Seles_PineTree"), 1, true, false },
			{ TEXT("SM_Seles_SpruceTree"), 1, true, false },
			{ TEXT("SM_Seles_AutumnTree"), 1, true, false },
			{ TEXT("SM_Seles_CliffBoulder"), 1, true, true },
			{ TEXT("SM_Seles_SavePoint"), 1, true, true },
			{ TEXT("SM_Seles_TreasureChest"), 1, true, true },
			{ TEXT("SM_Seles_Footbridge"), 1, true, true },
			{ TEXT("SM_Seles_TimberGate"), 1, true, false },
			{ TEXT("SM_Seles_FenceSplitRail"), 1, true, true },
			{ TEXT("SM_Seles_FencePalisade"), 1, true, true },
			{ TEXT("SM_Seles_StoneWall"), 1, true, true },
			{ TEXT("SM_Seles_Gravestone"), 1, true, true },
			{ TEXT("SM_Seles_TrainingDummy"), 1, true, true },
			{ TEXT("SM_Seles_ArcheryTarget"), 1, true, true },
			{ TEXT("SM_Seles_WeaponRack"), 1, true, true },
			{ TEXT("SM_Seles_LogPile"), 1, true, true },
			{ TEXT("SM_Seles_VillageClutter"), 1, true, true },
			{ TEXT("SM_Seles_CharredDebris"), 1, true, true },
			{ TEXT("SM_Seles_PorchLantern"), 1, true, true },
			{ TEXT("SM_Seles_SmokePlume"), 1, false, false },
			{ TEXT("SM_Seles_FireFlames"), 1, false, false },
			{ TEXT("SM_Seles_EmberCloud"), 1, false, false },
			{ TEXT("SM_Seles_StardustGlint"), 1, false, false },
			{ TEXT("SM_Seles_GrassTuft"), 1, false, false },
			{ TEXT("SM_Seles_FernBush"), 1, false, false },
			{ TEXT("SM_Seles_WildflowerBush"), 1, false, false },
			{ TEXT("SM_Seles_CreekReeds"), 1, false, false },
			{ TEXT("SM_Seles_SteppingStone"), 1, true, false },
			{ TEXT("SM_Seles_FallenLeaves"), 1, false, false },
		};
		static_assert(UE_ARRAY_COUNT(ExpectedMeshes) == 39, "Expected exactly 39 Seles StaticMeshes");

		struct FSelesMeshSlot0MaterialExpectation
		{
			const TCHAR* MeshName;
			const TCHAR* MaterialName;
		};
		static constexpr FSelesMeshSlot0MaterialExpectation ExpectedMeshSlot0Materials[] = {
			{ TEXT("SM_Seles_Terrain"), TEXT("M_Seles_TerrainMaster") },
			{ TEXT("SM_Seles_VistaRing"), TEXT("M_Seles_VistaMountains") },
			{ TEXT("SM_Seles_CreekWater"), TEXT("M_Seles_Water") },
			{ TEXT("SM_Seles_Waterfall"), TEXT("M_Seles_Waterfall") },
			{ TEXT("SM_Seles_PineTree"), TEXT("M_Seles_PineTree") },
			{ TEXT("SM_Seles_SpruceTree"), TEXT("M_Seles_SpruceTree") },
			{ TEXT("SM_Seles_AutumnTree"), TEXT("M_Seles_AutumnTree") },
			{ TEXT("SM_Seles_AncientTree"), TEXT("M_Seles_AncientTree") },
			{ TEXT("SM_Seles_VillageClutter"), TEXT("M_Seles_VillageClutter") },
			{ TEXT("SM_Seles_StoneWall"), TEXT("M_Seles_StoneWall") },
			{ TEXT("SM_Seles_WildflowerBush"), TEXT("M_Seles_WildflowerBush") },
			{ TEXT("SM_Seles_CreekReeds"), TEXT("M_Seles_CreekReeds") },
			{ TEXT("SM_Seles_SteppingStone"), TEXT("M_Seles_Stone") },
			{ TEXT("SM_Seles_FallenLeaves"), TEXT("M_Seles_FallenLeaves") },
		};

		for (const FSelesMeshExpectation& Spec : ExpectedMeshes)
		{
			const FString PackagePath = FString::Printf(TEXT("/Game/Environment/Seles/Meshes/%s"), Spec.AssetName);
			const FString ObjectPath = FString::Printf(TEXT("%s.%s"), *PackagePath, Spec.AssetName);
			TestTrue(FString::Printf(TEXT("Package exists: %s"), *PackagePath), FPackageName::DoesPackageExist(PackagePath));

			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *ObjectPath);
			if (!TestNotNull(FString::Printf(TEXT("StaticMesh loaded: %s"), *ObjectPath), Mesh))
			{
				continue;
			}
			TestTrue(FString::Printf(TEXT("Mesh has valid RenderData: %s"), Spec.AssetName), Mesh->GetRenderData() != nullptr);
			TestEqual(FString::Printf(TEXT("Mesh Nanite state: %s"), Spec.AssetName), static_cast<bool>(Mesh->GetNaniteSettings().bEnabled), Spec.bExpectNanite);

			const TArray<FStaticMaterial>& StaticMats = Mesh->GetStaticMaterials();
			TestEqual(FString::Printf(TEXT("Mesh slot count: %s"), Spec.AssetName), StaticMats.Num(), Spec.ExpectedSlots);
			for (int32 SlotIdx = 0; SlotIdx < StaticMats.Num(); ++SlotIdx)
			{
				const UMaterialInterface* SlotMat = StaticMats[SlotIdx].MaterialInterface.Get();
				if (TestNotNull(FString::Printf(TEXT("%s slot %d has assigned material"), Spec.AssetName, SlotIdx), SlotMat))
				{
					TestTrue(
						FString::Printf(TEXT("%s slot %d uses authored M_Seles_* material (%s)"), Spec.AssetName, SlotIdx, *SlotMat->GetName()),
						SlotMat->GetName().StartsWith(TEXT("M_Seles_")));
					if (SlotIdx == 0)
					{
						for (const FSelesMeshSlot0MaterialExpectation& Slot0Spec : ExpectedMeshSlot0Materials)
						{
							if (FCString::Strcmp(Spec.AssetName, Slot0Spec.MeshName) == 0)
							{
								TestEqual(
									FString::Printf(TEXT("%s uses %s"), Spec.AssetName, Slot0Spec.MaterialName),
									SlotMat->GetName(),
									FString(Slot0Spec.MaterialName));
								break;
							}
						}
					}
				}
			}

			if (Spec.bExpectComplexCollision)
			{
				const UBodySetup* BodySetup = Mesh->GetBodySetup();
				if (TestNotNull(FString::Printf(TEXT("%s has BodySetup"), Spec.AssetName), BodySetup))
				{
					TestEqual(
						FString::Printf(TEXT("%s uses CTF_UseComplexAsSimple"), Spec.AssetName),
						BodySetup->CollisionTraceFlag,
						ECollisionTraceFlag::CTF_UseComplexAsSimple);
				}
			}
		}

		// Verify T_Seles_VfxNoise linear texture
		TestTrue(TEXT("T_Seles_VfxNoise package exists"), FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/Textures/T_Seles_VfxNoise")));
		const UTexture2D* VfxNoiseTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Environment/Seles/Textures/T_Seles_VfxNoise.T_Seles_VfxNoise"));
		if (TestNotNull(TEXT("T_Seles_VfxNoise loaded"), VfxNoiseTex))
		{
			TestFalse(TEXT("T_Seles_VfxNoise is non-sRGB linear"), static_cast<bool>(VfxNoiseTex->SRGB));
		}

		// Verify all 41 Seles materials (triplanar height-blended TerrainMaster, alpine VistaMountains, refractive Water, Waterfall, daylight VFX, subsurface foliage/trees, and PBR sets)
		struct FSelesMatExpectation
		{
			const TCHAR* MatName;
			EBlendMode ExpectedBlendMode;
			bool bExpectUnlit;
			bool bExpectTwoSided;
			EMaterialShadingModel ExpectedShadingModel;
		};
		static constexpr FSelesMatExpectation ExpectedMaterials[] = {
			{ TEXT("M_Seles_TerrainMaster"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_VistaMountains"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_Water"), EBlendMode::BLEND_Translucent, false, true, MSM_DefaultLit },
			{ TEXT("M_Seles_Waterfall"), EBlendMode::BLEND_Translucent, false, true, MSM_DefaultLit },
			{ TEXT("M_Seles_SmokePlume"), EBlendMode::BLEND_Translucent, false, true, MSM_DefaultLit },
			{ TEXT("M_Seles_FireFlame"), EBlendMode::BLEND_Additive, true, true, MSM_Unlit },
			{ TEXT("M_Seles_Embers"), EBlendMode::BLEND_Additive, true, true, MSM_Unlit },
			{ TEXT("M_Seles_Stardust"), EBlendMode::BLEND_Additive, true, true, MSM_Unlit },
			{ TEXT("M_Seles_FoliageGrass"), EBlendMode::BLEND_Opaque, false, true, MSM_TwoSidedFoliage },
			{ TEXT("M_Seles_FoliageFern"), EBlendMode::BLEND_Opaque, false, true, MSM_TwoSidedFoliage },
			{ TEXT("M_Seles_WildflowerBush"), EBlendMode::BLEND_Opaque, false, true, MSM_TwoSidedFoliage },
			{ TEXT("M_Seles_CreekReeds"), EBlendMode::BLEND_Opaque, false, true, MSM_TwoSidedFoliage },
			{ TEXT("M_Seles_FallenLeaves"), EBlendMode::BLEND_Opaque, false, true, MSM_TwoSidedFoliage },
			{ TEXT("M_Seles_SavePoint"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_Lantern"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_CharredWood"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_CottageShingled"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_PineTree"), EBlendMode::BLEND_Opaque, false, false, MSM_Subsurface },
			{ TEXT("M_Seles_SpruceTree"), EBlendMode::BLEND_Opaque, false, false, MSM_Subsurface },
			{ TEXT("M_Seles_AutumnTree"), EBlendMode::BLEND_Opaque, false, false, MSM_Subsurface },
			{ TEXT("M_Seles_CliffBoulder"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_TreasureChest"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_ArcheryTarget"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_VillageClutter"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_StoneWall"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_CliffRock"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_Grass"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_DirtRoad"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_Cobble"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_ScorchedAsh"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_Wood"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_Stone"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_FoliagePine"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_FoliageAutumn"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_Manor"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_CottageIntact"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_CottageBurned"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_Well"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_AncientTree"), EBlendMode::BLEND_Opaque, false, false, MSM_Subsurface },
			{ TEXT("M_Seles_Footbridge"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
			{ TEXT("M_Seles_TimberGate"), EBlendMode::BLEND_Opaque, false, false, MSM_DefaultLit },
		};
		static_assert(UE_ARRAY_COUNT(ExpectedMaterials) == 41, "Expected exactly 41 Seles materials");
		for (const FSelesMatExpectation& MatSpec : ExpectedMaterials)
		{
			const FString MatPkg = FString::Printf(TEXT("/Game/Environment/Seles/Materials/%s"), MatSpec.MatName);
			const FString MatObj = FString::Printf(TEXT("%s.%s"), *MatPkg, MatSpec.MatName);
			TestTrue(FString::Printf(TEXT("Material package exists: %s"), *MatPkg), FPackageName::DoesPackageExist(MatPkg));
			const UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *MatObj);
			if (TestNotNull(FString::Printf(TEXT("Material loaded: %s"), MatSpec.MatName), Mat))
			{
				TestEqual(FString::Printf(TEXT("%s blend mode"), MatSpec.MatName), Mat->GetBlendMode(), MatSpec.ExpectedBlendMode);
				TestEqual(FString::Printf(TEXT("%s IsUnlit"), MatSpec.MatName), Mat->GetShadingModels().IsUnlit(), MatSpec.bExpectUnlit);
				TestTrue(
					FString::Printf(TEXT("%s ShadingModel"), MatSpec.MatName),
					Mat->GetShadingModels().HasShadingModel(MatSpec.ExpectedShadingModel));
				TestEqual(FString::Printf(TEXT("%s IsTwoSided"), MatSpec.MatName), Mat->IsTwoSided(), MatSpec.bExpectTwoSided);
			}
		}

		// Verify Niagara VFX systems
		const TCHAR* SmokePath = TEXT("/Game/Environment/Seles/VFX/NS_Seles_SmokePlume.NS_Seles_SmokePlume");
		const TCHAR* EmberPath = TEXT("/Game/Environment/Seles/VFX/NS_Seles_Embers.NS_Seles_Embers");
		TestTrue(TEXT("NS_Seles_SmokePlume package exists"), FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/VFX/NS_Seles_SmokePlume")));
		TestTrue(TEXT("NS_Seles_Embers package exists"), FPackageName::DoesPackageExist(TEXT("/Game/Environment/Seles/VFX/NS_Seles_Embers")));
		UNiagaraSystem* SmokeSystem = LoadObject<UNiagaraSystem>(nullptr, SmokePath);
		UNiagaraSystem* EmberSystem = LoadObject<UNiagaraSystem>(nullptr, EmberPath);
		TestNotNull(TEXT("NS_Seles_SmokePlume loaded"), SmokeSystem);
		TestNotNull(TEXT("NS_Seles_Embers loaded"), EmberSystem);

		auto VerifyAuthoredComp = [this](const TCHAR* Label, const UStaticMeshComponent* Comp, const TCHAR* ExpectedMeshName = nullptr)
		{
			if (!TestNotNull(Label, Comp))
			{
				return;
			}
			const UStaticMesh* Mesh = Comp->GetStaticMesh().Get();
			if (TestNotNull(FString::Printf(TEXT("%s has StaticMesh"), Label), Mesh))
			{
				TestTrue(
					FString::Printf(TEXT("%s uses authored SM_Seles_* mesh (%s)"), Label, *Mesh->GetName()),
					Mesh->GetName().StartsWith(TEXT("SM_Seles_")));
				if (ExpectedMeshName)
				{
					TestEqual(
						FString::Printf(TEXT("%s uses expected mesh %s"), Label, ExpectedMeshName),
						Mesh->GetName(),
						FString(ExpectedMeshName));
				}
			}
			TestEqual(FString::Printf(TEXT("%s has zero fallback material overrides"), Label), Comp->GetNumOverrideMaterials(), 0);
			if (const UMaterialInterface* Mat0 = Comp->GetMaterial(0); TestNotNull(FString::Printf(TEXT("%s slot 0 material valid"), Label), Mat0))
			{
				TestTrue(
					FString::Printf(TEXT("%s slot 0 is authored M_Seles_* (%s)"), Label, *Mat0->GetName()),
					Mat0->GetName().StartsWith(TEXT("M_Seles_")));
			}
		};

		// Verify /Game/Maps/L_SelesVillage exists, loads, configures SelesFieldGameMode, and pre-places ASelesVillageStage with authored new components
		TestTrue(TEXT("L_SelesVillage package exists"), FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_SelesVillage")));
		const UWorld* SelesMapWorld = LoadObject<UWorld>(nullptr, TEXT("/Game/Maps/L_SelesVillage.L_SelesVillage"));
		if (TestNotNull(TEXT("L_SelesVillage UWorld loaded"), SelesMapWorld))
		{
			if (TestNotNull(TEXT("L_SelesVillage WorldSettings valid"), SelesMapWorld->GetWorldSettings()))
			{
				TestEqual<UClass*>(
					TEXT("L_SelesVillage DefaultGameMode is ASelesFieldGameMode"),
					SelesMapWorld->GetWorldSettings()->DefaultGameMode.Get(),
					ASelesFieldGameMode::StaticClass());
			}
			if (TestNotNull(TEXT("L_SelesVillage PersistentLevel valid"), SelesMapWorld->PersistentLevel.Get()))
			{
				int32 MapStageCount = 0;
				const ASelesVillageStage* MapStage = nullptr;
				for (const AActor* Actor : SelesMapWorld->PersistentLevel->Actors)
				{
					if (const ASelesVillageStage* CandidateStage = Cast<ASelesVillageStage>(Actor))
					{
						++MapStageCount;
						if (!MapStage)
						{
							MapStage = CandidateStage;
						}
					}
				}
				TestEqual(TEXT("L_SelesVillage pre-places exactly one ASelesVillageStage"), MapStageCount, 1);
				if (TestNotNull(TEXT("L_SelesVillage pre-placed ASelesVillageStage valid"), MapStage))
				{
					VerifyAuthoredComp(TEXT("MapStage.TerrainComp"), MapStage->GetTerrainComp(), TEXT("SM_Seles_Terrain"));
					VerifyAuthoredComp(TEXT("MapStage.VistaRingComp"), MapStage->GetVistaRingComp(), TEXT("SM_Seles_VistaRing"));
					VerifyAuthoredComp(TEXT("MapStage.WaterComp"), MapStage->GetWaterComp(), TEXT("SM_Seles_CreekWater"));
					VerifyAuthoredComp(TEXT("MapStage.WaterfallComp"), MapStage->GetWaterfallComp(), TEXT("SM_Seles_Waterfall"));
					VerifyAuthoredComp(TEXT("MapStage.SpruceTreesHISM"), MapStage->GetSpruceTreesHISM(), TEXT("SM_Seles_SpruceTree"));
					VerifyAuthoredComp(TEXT("MapStage.WildflowerBushesHISM"), MapStage->GetWildflowerBushesHISM(), TEXT("SM_Seles_WildflowerBush"));
					VerifyAuthoredComp(TEXT("MapStage.CreekReedsHISM"), MapStage->GetCreekReedsHISM(), TEXT("SM_Seles_CreekReeds"));
					VerifyAuthoredComp(TEXT("MapStage.SteppingStonesHISM"), MapStage->GetSteppingStonesHISM(), TEXT("SM_Seles_SteppingStone"));
					VerifyAuthoredComp(TEXT("MapStage.FallenLeavesHISM"), MapStage->GetFallenLeavesHISM(), TEXT("SM_Seles_FallenLeaves"));
					TestTrue(TEXT("MapStage.SpruceTreesHISM has instances"), MapStage->GetSpruceTreesHISM() && MapStage->GetSpruceTreesHISM()->GetInstanceCount() > 0);
					TestTrue(TEXT("MapStage.WildflowerBushesHISM has instances"), MapStage->GetWildflowerBushesHISM() && MapStage->GetWildflowerBushesHISM()->GetInstanceCount() > 0);
					TestTrue(TEXT("MapStage.CreekReedsHISM has instances"), MapStage->GetCreekReedsHISM() && MapStage->GetCreekReedsHISM()->GetInstanceCount() > 0);
					TestTrue(TEXT("MapStage.SteppingStonesHISM has instances"), MapStage->GetSteppingStonesHISM() && MapStage->GetSteppingStonesHISM()->GetInstanceCount() > 0);
					TestTrue(TEXT("MapStage.FallenLeavesHISM has instances"), MapStage->GetFallenLeavesHISM() && MapStage->GetFallenLeavesHISM()->GetInstanceCount() > 0);
				}
			}
		}

		// Spawn ASelesVillageStage in a clean world and verify authored meshes, zero overrides, VFX, and walkable collisions
		FScopedSelesTestWorld TestWorld;
		if (!TestTrue(TEXT("Created Seles content verification test world"), TestWorld.Create()))
		{
			return;
		}

		ASelesVillageStage* Stage = TestWorld.World->SpawnActor<ASelesVillageStage>();
		if (!TestNotNull(TEXT("ASelesVillageStage spawned"), Stage))
		{
			return;
		}
		Stage->BuildFromLayout(FSelesVillageLayout::BuildSelesAftermath());

		TestTrue(TEXT("ASelesVillageStage IsUsingAuthoredMeshes() is true"), Stage->IsUsingAuthoredMeshes());

		VerifyAuthoredComp(TEXT("TerrainComp"), Stage->GetTerrainComp(), TEXT("SM_Seles_Terrain"));
		VerifyAuthoredComp(TEXT("VistaRingComp"), Stage->GetVistaRingComp(), TEXT("SM_Seles_VistaRing"));
		VerifyAuthoredComp(TEXT("WaterComp"), Stage->GetWaterComp(), TEXT("SM_Seles_CreekWater"));
		VerifyAuthoredComp(TEXT("WaterfallComp"), Stage->GetWaterfallComp(), TEXT("SM_Seles_Waterfall"));
		VerifyAuthoredComp(TEXT("ManorComp"), Stage->GetManorComp());
		VerifyAuthoredComp(TEXT("WellComp"), Stage->GetWellComp());
		VerifyAuthoredComp(TEXT("AncientTreeComp"), Stage->GetAncientTreeComp());
		VerifyAuthoredComp(TEXT("FootbridgeComp"), Stage->GetFootbridgeComp());
		VerifyAuthoredComp(TEXT("SavePointComp"), Stage->GetSavePointComp());
		VerifyAuthoredComp(TEXT("TreasureChestComp"), Stage->GetTreasureChestComp());
		VerifyAuthoredComp(TEXT("StardustGlintComp"), Stage->GetStardustGlintComp());
		VerifyAuthoredComp(TEXT("WeaponRackComp"), Stage->GetWeaponRackComp());
		VerifyAuthoredComp(TEXT("LogPileComp"), Stage->GetLogPileComp());
		VerifyAuthoredComp(TEXT("IntactCottagesHISM"), Stage->GetIntactCottagesHISM());
		VerifyAuthoredComp(TEXT("ShingledCottagesHISM"), Stage->GetShingledCottagesHISM());
		VerifyAuthoredComp(TEXT("BurnedCottagesHISM"), Stage->GetBurnedCottagesHISM());
		VerifyAuthoredComp(TEXT("TimberGatesHISM"), Stage->GetTimberGatesHISM());
		VerifyAuthoredComp(TEXT("PineTreesHISM"), Stage->GetPineTreesHISM(), TEXT("SM_Seles_PineTree"));
		VerifyAuthoredComp(TEXT("SpruceTreesHISM"), Stage->GetSpruceTreesHISM(), TEXT("SM_Seles_SpruceTree"));
		VerifyAuthoredComp(TEXT("AutumnTreesHISM"), Stage->GetAutumnTreesHISM(), TEXT("SM_Seles_AutumnTree"));
		VerifyAuthoredComp(TEXT("CliffBouldersHISM"), Stage->GetCliffBouldersHISM(), TEXT("SM_Seles_CliffBoulder"));
		VerifyAuthoredComp(TEXT("GrassTuftsHISM"), Stage->GetGrassTuftsHISM(), TEXT("SM_Seles_GrassTuft"));
		VerifyAuthoredComp(TEXT("FernBushesHISM"), Stage->GetFernBushesHISM(), TEXT("SM_Seles_FernBush"));
		VerifyAuthoredComp(TEXT("WildflowerBushesHISM"), Stage->GetWildflowerBushesHISM(), TEXT("SM_Seles_WildflowerBush"));
		VerifyAuthoredComp(TEXT("CreekReedsHISM"), Stage->GetCreekReedsHISM(), TEXT("SM_Seles_CreekReeds"));
		VerifyAuthoredComp(TEXT("SteppingStonesHISM"), Stage->GetSteppingStonesHISM(), TEXT("SM_Seles_SteppingStone"));
		VerifyAuthoredComp(TEXT("FallenLeavesHISM"), Stage->GetFallenLeavesHISM(), TEXT("SM_Seles_FallenLeaves"));
		VerifyAuthoredComp(TEXT("CharredDebrisHISM"), Stage->GetCharredDebrisHISM());
		VerifyAuthoredComp(TEXT("SplitRailFencesHISM"), Stage->GetSplitRailFencesHISM());
		VerifyAuthoredComp(TEXT("PalisadeFencesHISM"), Stage->GetPalisadeFencesHISM());
		VerifyAuthoredComp(TEXT("StoneWallsHISM"), Stage->GetStoneWallsHISM());
		VerifyAuthoredComp(TEXT("GravestonesHISM"), Stage->GetGravestonesHISM());
		VerifyAuthoredComp(TEXT("TrainingPropsHISM"), Stage->GetTrainingPropsHISM());
		VerifyAuthoredComp(TEXT("ArcheryTargetsHISM"), Stage->GetArcheryTargetsHISM());
		VerifyAuthoredComp(TEXT("ClutterHISM"), Stage->GetClutterHISM());
		VerifyAuthoredComp(TEXT("PorchLanternsHISM"), Stage->GetPorchLanternsHISM());

		TestNotNull(TEXT("SavePointLight component exists"), Stage->GetSavePointLight());
		TestNotNull(TEXT("VolumetricCloud component exists"), Stage->GetVolumetricCloud());
		TestEqual(TEXT("3 authored 3D SmokePlume meshes active"), Stage->GetSmokePlumeMeshCount(), 3);
		TestEqual(TEXT("3 authored 3D FireFlames meshes active"), Stage->GetFireFlameMeshCount(), 3);
		TestEqual(TEXT("3 authored 3D EmberCloud meshes active"), Stage->GetEmberCloudMeshCount(), 3);
		TestEqual(TEXT("Legacy Niagara SmokePlume components suppressed"), Stage->GetSmokeComponentCount(), 0);
		TestEqual(TEXT("Legacy Niagara Ember components suppressed"), Stage->GetEmberComponentCount(), 0);

		for (int32 BurnIdx = 0; BurnIdx < 3; ++BurnIdx)
		{
			const UNiagaraComponent* SmokeComp = Stage->GetSmokePlumeComp(BurnIdx);
			if (TestNotNull(FString::Printf(TEXT("SmokePlume_%d exists"), BurnIdx), SmokeComp))
			{
				TestEqual(FString::Printf(TEXT("SmokePlume_%d binds NS_Seles_SmokePlume"), BurnIdx), SmokeComp->GetAsset(), SmokeSystem);
				TestFalse(FString::Printf(TEXT("SmokePlume_%d legacy Niagara suppressed"), BurnIdx), SmokeComp->IsVisible());
			}
			const UNiagaraComponent* EmberComp = Stage->GetEmberComp(BurnIdx);
			if (TestNotNull(FString::Printf(TEXT("Ember_%d exists"), BurnIdx), EmberComp))
			{
				TestEqual(FString::Printf(TEXT("Ember_%d binds NS_Seles_Embers"), BurnIdx), EmberComp->GetAsset(), EmberSystem);
				TestFalse(FString::Printf(TEXT("Ember_%d legacy Niagara suppressed"), BurnIdx), EmberComp->IsVisible());
			}
			VerifyAuthoredComp(*FString::Printf(TEXT("SmokePlumeMesh_%d"), BurnIdx), Stage->GetSmokePlumeMeshComp(BurnIdx));
			VerifyAuthoredComp(*FString::Printf(TEXT("FireFlameMesh_%d"), BurnIdx), Stage->GetFireFlameMeshComp(BurnIdx));
			VerifyAuthoredComp(*FString::Printf(TEXT("EmberCloudMesh_%d"), BurnIdx), Stage->GetEmberCloudMeshComp(BurnIdx));
		}

		// Line-trace vertically down against spawned ASelesVillageStage to verify real walkable collision
		const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(SelesContentAssetsTrace), false);
		auto TraceDownAt = [&](const TCHAR* Label, const FVector& Start, double MinZ, double MaxZ, const UPrimitiveComponent* ExpectedComp)
		{
			FHitResult Hit;
			const FVector End(Start.X, Start.Y, -500.0);
			const bool bHit = TestWorld.World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, TraceParams);
			if (TestTrue(FString::Printf(TEXT("%s vertical trace hit"), Label), bHit))
			{
				TestEqual(FString::Printf(TEXT("%s trace hit Stage actor"), Label), Hit.GetActor(), static_cast<AActor*>(Stage));
				if (ExpectedComp)
				{
					TestEqual(FString::Printf(TEXT("%s trace hit expected component"), Label), Hit.GetComponent(), const_cast<UPrimitiveComponent*>(ExpectedComp));
				}
				TestTrue(
					FString::Printf(TEXT("%s hit Z %.2f cm within [%.1f, %.1f] cm"), Label, Hit.ImpactPoint.Z, MinZ, MaxZ),
					Hit.ImpactPoint.Z >= MinZ && Hit.ImpactPoint.Z <= MaxZ);
				AddInfo(FString::Printf(TEXT("%s line-trace hit %s at Z=%.2f cm"), Label, *GetNameSafe(Hit.GetComponent()), Hit.ImpactPoint.Z));
			}
		};

		const FVector VillageSpawn = FSelesVillageLayout::GetVillageSpawnLocation();
		const double SpawnGroundZ = FSelesVillageLayout::SampleTerrainHeightCm(VillageSpawn.X, VillageSpawn.Y);
		TraceDownAt(
			TEXT("VillageSpawn"),
			VillageSpawn + FVector(0.0, 0.0, 150.0),
			SpawnGroundZ - 15.0,
			SpawnGroundZ + 15.0,
			Stage->GetTerrainComp());

		// Footbridge deck sits above creek bed (-90 cm) and creek water (-42 cm)
		TraceDownAt(
			TEXT("FootbridgeCenter"),
			FVector(-1750.0, 2100.0, 300.0),
			-10.0,
			60.0,
			Stage->GetFootbridgeComp());

		// Central cobble square just outside the 150cm well footprint hits flat cobble ground near Z = 0
		TraceDownAt(
			TEXT("CentralSquarePlaza"),
			FVector(400.0, 0.0, 300.0),
			-10.0,
			10.0,
			Stage->GetTerrainComp());

		// Central well center (0, 0, 300) hits the well structure collider above cobble ground
		TraceDownAt(
			TEXT("CentralSquareWell"),
			FVector(0.0, 0.0, 300.0),
			50.0,
			300.0,
			Stage->GetWellComp());

		// Save Point crystal pedestal at (-1050, +1350) hits SavePointComp, and adjacent approach hits terrain
		const double SavePointGroundZ = FSelesVillageLayout::SampleTerrainHeightCm(-1050.0, 1350.0);
		TraceDownAt(
			TEXT("SavePointBeacon"),
			FVector(-1050.0, 1350.0, SavePointGroundZ + 350.0),
			SavePointGroundZ + 50.0,
			SavePointGroundZ + 280.0,
			Stage->GetSavePointComp());
		TraceDownAt(
			TEXT("SavePointGround"),
			FVector(-1250.0, 1350.0, SavePointGroundZ + 300.0),
			SavePointGroundZ - 15.0,
			SavePointGroundZ + 15.0,
			Stage->GetTerrainComp());
	});
}

#endif
