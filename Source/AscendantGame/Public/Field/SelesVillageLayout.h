#pragma once

#include "CoreMinimal.h"

struct FSelesBurnSiteSpec
{
	FVector FireLightLocation = FVector::ZeroVector;
	FVector SmokeLocation = FVector::ZeroVector;
	float FlickerPhaseOffset = 0.0f;
};

struct FSelesGatePostBoxSpec
{
	FTransform BoxTransform = FTransform::Identity;
	FVector BoxExtent = FVector(50.0, 50.0, 220.0);
};

struct FSelesTrunkColliderSpec
{
	FVector Location = FVector::ZeroVector;
	float Radius = 42.0f;
	float HalfHeight = 220.0f;
};

struct FSelesVillagePlacement
{
	FTransform TerrainTransform = FTransform::Identity;
	FTransform VistaRingTransform = FTransform::Identity;
	FTransform CreekWaterTransform = FTransform::Identity;
	FTransform WaterfallTransform = FTransform::Identity;
	FTransform ManorHouseTransform = FTransform::Identity;
	FTransform WellTransform = FTransform::Identity;
	FTransform AncientTreeTransform = FTransform::Identity;
	FTransform FootbridgeTransform = FTransform::Identity;
	FTransform WeaponRackTransform = FTransform::Identity;
	FTransform LogPileTransform = FTransform::Identity;
	FTransform SavePointTransform = FTransform::Identity;
	FTransform TreasureChestTransform = FTransform::Identity;
	FTransform StardustTransform = FTransform::Identity;

	TArray<FTransform> IntactCottages;
	TArray<FTransform> ShingledCottages;
	TArray<FTransform> BurnedCottages;
	TArray<FTransform> TimberGates;
	TArray<FSelesGatePostBoxSpec> GatePostBlockers;
	TArray<FSelesTrunkColliderSpec> TreeTrunkBlockers;

	TArray<FTransform> PineTrees;
	TArray<FTransform> SpruceTrees;
	TArray<FTransform> AutumnTrees;
	TArray<FTransform> CliffBoulders;
	TArray<FTransform> GrassTufts;
	TArray<FTransform> FernBushes;
	TArray<FTransform> WildflowerBushes;
	TArray<FTransform> CreekReeds;
	TArray<FTransform> SteppingStones;
	TArray<FTransform> FallenLeaves;
	TArray<FTransform> CharredDebris;
	TArray<FTransform> SplitRailFences;
	TArray<FTransform> PalisadeFences;
	TArray<FTransform> StoneWalls;
	TArray<FTransform> Gravestones;
	TArray<FTransform> TrainingProps;
	TArray<FTransform> ArcheryTargets;
	TArray<FTransform> ClutterProps;
	TArray<FTransform> PorchLanterns;

	TArray<FSelesBurnSiteSpec> BurnSites;
	TArray<FVector> LanternLightLocations;
};

/**
 * Deterministic spatial layout and analytical ground elevation model for L_SelesVillage (Raid Aftermath).
 * Coordinate frame: +X North, +Y East, +Z Up, centered on the central stone well at (0, 0, 0).
 */
class ASCENDANTGAME_API FSelesVillageLayout
{
public:
	static FSelesVillagePlacement BuildSelesAftermath();

	/** Analytical elevation in cm matching SM_Seles_Terrain's sculpted vertex surface. */
	static double SampleTerrainHeightCm(double InX, double InY);

	static FVector GetVillageSpawnLocation();
	static float GetVillageSpawnYaw() { return -140.0f; }

	static bool IsLocationWithinPlayableBounds(const FVector& InLocation);
};
