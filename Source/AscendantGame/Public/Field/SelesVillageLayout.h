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

struct FSelesVillagePlacement
{
	FTransform TerrainTransform = FTransform::Identity;
	FTransform CreekWaterTransform = FTransform::Identity;
	FTransform ManorHouseTransform = FTransform::Identity;
	FTransform WellTransform = FTransform::Identity;
	FTransform AncientTreeTransform = FTransform::Identity;
	FTransform FootbridgeTransform = FTransform::Identity;

	TArray<FTransform> IntactCottages;
	TArray<FTransform> BurnedCottages;
	TArray<FTransform> TimberGates;
	TArray<FSelesGatePostBoxSpec> GatePostBlockers;

	TArray<FTransform> PineTrees;
	TArray<FTransform> AutumnTrees;
	TArray<FTransform> SplitRailFences;
	TArray<FTransform> PalisadeFences;
	TArray<FTransform> StoneWalls;
	TArray<FTransform> Gravestones;
	TArray<FTransform> TrainingProps;
	TArray<FTransform> ClutterProps;

	TArray<FSelesBurnSiteSpec> BurnSites;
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
