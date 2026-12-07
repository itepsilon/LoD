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
	int32 CurrentSpirit = 0;

	UPROPERTY()
	FName EquippedChainId;

	UPROPERTY()
	TArray<FAscendantSavedChainMastery> ChainMastery;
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

UCLASS()
class ASCENDANTGAME_API UAscendantSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentSaveVersion = 1;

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
};
