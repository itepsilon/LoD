#pragma once

#include "CoreMinimal.h"
#include "BattleProgression.h"
#include "BattleTypes.h"

struct FFieldZoneSpec
{
	FName ZoneId;
	FName LocalizationKey;
	double MinX = 0.0;
	double MaxX = 0.0;
	double FloorZ = 0.0;
	bool bHostile = false;
	int32 EncounterIndex = INDEX_NONE;
	float ThreatTriggerDistanceCm = 0.0f;
};

struct FFieldReliquarySpec
{
	FName ReliquaryId;
	FVector Location = FVector::ZeroVector;
	float YawDegrees = 0.0f;
	TArray<FBattleInventorySlot> Contents;
	TArray<FName> GearItems;
};

struct FFieldGuardianSpec
{
	FName GuardianId;
	FName MatchingEncounterId;
	int32 EncounterIndex = 0;
	FString EnemyAssetPath;
	FVector PatrolStart = FVector::ZeroVector;
	FVector PatrolEnd = FVector::ZeroVector;
	float PatrolSpeed = 160.0f;
	float SightRadius = 750.0f;
	float EngageRadius = 190.0f;
	float IdleYawDegrees = 90.0f;
};

struct FFieldSanctumPlacement
{
	TArray<FFieldZoneSpec> Zones;
	TArray<FFieldReliquarySpec> Reliquaries;
	TArray<FFieldGuardianSpec> Guardians;

	TArray<FTransform> Walkways;
	TArray<FTransform> Staircases;
	TArray<FTransform> Columns;
	TArray<FTransform> BrokenArches;
	TArray<FTransform> Balustrades;
	TArray<FTransform> Braziers;
	TArray<FTransform> Monoliths;
	FTransform InnerDaisTransform = FTransform::Identity;
	FTransform InnerRuneRingTransform = FTransform::Identity;
};

/**
 * Deterministic 3-terrace spatial layout for L_SanctumApproach (Sanctuary Forecourt -> Outer Steps -> Shattered Colonnade -> Inner Sanctum Dais).
 */
class ASCENDANTGAME_API FFieldSanctumLayout
{
public:
	static FFieldSanctumPlacement BuildSanctumApproach();

	static FVector GetShrineSpawnLocation() { return FVector(300.0, 0.0, 92.0); }
	static float GetShrineSpawnYaw() { return 0.0f; }
	static FVector GetShrineLocation() { return FVector(900.0, 0.0, 0.0); }

	static int32 FindZoneAtLocation(const FFieldSanctumPlacement& InPlacement, const FVector& InLocation);

	/** Clamps a zone's desired EncounterIndex down to the highest unlocked encounter in InState. */
	static int32 ResolveRoamingEncounterIndex(
		const FCampaignState& InState,
		const TArray<FEncounterCampaignSpec>& InEncounters,
		int32 InDesiredEncounterIndex);

	/** Maps a Slice 3A EncounterId (OuterSteps / ColonnadeWardens / ShatteredDaisVanguard) to its Milestone GuardianId for Save v1->v2 migration. */
	static FName FindGuardianIdForEncounterId(FName InEncounterId);

	static bool IsLocationWithinPlayableBounds(const FVector& InLocation);
};
