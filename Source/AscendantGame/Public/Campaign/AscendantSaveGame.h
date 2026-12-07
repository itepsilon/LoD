#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "AscendantSaveGame.generated.h"

USTRUCT()
struct FAscendantSavedChainMastery
{
	GENERATED_BODY()

	UPROPERTY()
	FName ChainId;

	UPROPERTY()
	int32 Completions = 0;
};

USTRUCT()
struct FAscendantSavedHeroState
{
	GENERATED_BODY()

	UPROPERTY()
	FName HeroId;

	UPROPERTY()
	int32 Level = 1;

	UPROPERTY()
	int32 XP = 0;

	UPROPERTY()
	int32 CurrentHP = 1;

	UPROPERTY()
	int32 CurrentMP = -1;

	UPROPERTY()
	int32 CurrentSpirit = 0;

	UPROPERTY()
	FName EquippedChainId;

	UPROPERTY()
	TArray<FAscendantSavedChainMastery> ChainMastery;

	UPROPERTY()
	FName EquippedWeaponId;

	UPROPERTY()
	FName EquippedArmorId;

	UPROPERTY()
	FName EquippedRelicId;
};

USTRUCT()
struct FAscendantSavedItemSlot
{
	GENERATED_BODY()

	UPROPERTY()
	FName ItemId;

	UPROPERTY()
	int32 Quantity = 0;
};

USTRUCT()
struct FAscendantSavedGearSlot
{
	GENERATED_BODY()

	UPROPERTY()
	FName GearId;

	UPROPERTY()
	int32 Quantity = 0;
};

UCLASS()
class ASCENDANTGAME_API UAscendantSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentSaveVersion = 4;

	UPROPERTY()
	int32 SaveVersion = CurrentSaveVersion;

	UPROPERTY()
	FString SavedTimestampUtc;

	UPROPERTY()
	int32 ActiveEncounterIndex = 0;

	UPROPERTY()
	TArray<FName> ClearedEncounters;

	UPROPERTY()
	TArray<FAscendantSavedHeroState> Party;

	UPROPERTY()
	TArray<FAscendantSavedItemSlot> Inventory;

	UPROPERTY()
	TArray<FAscendantSavedGearSlot> Armory;

	UPROPERTY()
	bool bHasSavedFieldTransform = false;

	UPROPERTY()
	FVector FieldPlayerLocation = FVector::ZeroVector;

	UPROPERTY()
	float FieldPlayerYaw = 0.0f;

	UPROPERTY()
	TArray<FName> OpenedReliquaries;

	UPROPERTY()
	TArray<FName> DefeatedGuardians;

	UPROPERTY()
	float FieldThreatMeter = 0.0f;
};
