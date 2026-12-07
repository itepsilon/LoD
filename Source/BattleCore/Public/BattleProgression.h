#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"
#include "BattleSimulation.h"

struct FChainUnlockEntry
{
	FName ChainId;
	int32 UnlockLevel = 1;
};

struct FSpellUnlockEntry
{
	FName SpellId;
	int32 UnlockLevel = 1;
};

struct FHeroCampaignSpec
{
	FName HeroId;
	FCombatantStats BaseStats;
	TArray<FChainUnlockEntry> Chains;
	TArray<FSpellUnlockEntry> Spells;
};

struct FEncounterDropSpec
{
	FName ItemId;
	int32 Quantity = 1;
};

struct FEncounterCampaignSpec
{
	FName EncounterId;
	int32 RecommendedLevel = 1;
	TArray<FEncounterDropSpec> GuaranteedDrops;
};

struct FHeroProgressState
{
	FName HeroId;
	int32 Level = 1;
	int32 XP = 0;
	int32 CurrentHP = 1;
	int32 CurrentMP = 0;
	int32 CurrentSpirit = 0;
	FName EquippedChainId;
	TMap<FName, int32> ChainCompletions;
};

struct FCampaignState
{
	TArray<FHeroProgressState> Party;
	TArray<FBattleInventorySlot> Inventory;
	TSet<FName> ClearedEncounters;
	int32 ActiveEncounterIndex = 0;
};

struct FHeroVictoryDelta
{
	FName HeroId;
	int32 OldLevel = 1;
	int32 NewLevel = 1;
	FCombatantStats OldStats;
	FCombatantStats NewStats;
	FName UsedChainId;
	int32 OldMasteryRank = 1;
	int32 NewMasteryRank = 1;
	TArray<FName> UnlockedChains;
	TArray<FName> UnlockedSpells;
	bool bRevivedFromKO = false;
};

struct FGrantedItemDrop
{
	FName ItemId;
	int32 GrantedQuantity = 0;
};

struct FVictorySummary
{
	int32 EarnedXP = 0;
	TArray<FHeroVictoryDelta> HeroDeltas;
	TArray<FGrantedItemDrop> GrantedDrops;
	int32 OverflowItemCount = 0;
	bool bFirstClearOfEncounter = false;
};

class BATTLECORE_API FBattleProgression
{
public:
	static int32 XPForLevel(int32 InLevel);
	static int32 LevelForXP(int32 InXP);
	static FCombatantStats ComputeScaledStats(const FCombatantStats& InBaseStats, int32 InLevel);
	static int32 GetMasteryRank(int32 InCompletions);
	static int32 NextMasteryThreshold(int32 InCompletions);

	static FCampaignState MakeInitialState(
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleInventorySlot>& InStartingInventory);

	static int32 TotalPouchCount(const TArray<FBattleInventorySlot>& InInventory);
	static int32 AddItemsToPouch(
		TArray<FBattleInventorySlot>& InOutInventory,
		FName InItemId,
		int32 InQuantity);

	static bool IsChainUnlocked(
		const FHeroCampaignSpec& InSpec,
		const FHeroProgressState& InHeroState,
		FName InChainId);
	static bool IsSpellUnlocked(
		const FHeroCampaignSpec& InSpec,
		const FHeroProgressState& InHeroState,
		FName InSpellId);
	static bool EquipChainStrike(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		int32 InHeroIndex,
		FName InChainId);

	static bool IsEncounterUnlocked(
		const FCampaignState& InState,
		const TArray<FEncounterCampaignSpec>& InEncounters,
		int32 InEncounterIndex);

	static void ApplyBattleVictory(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const FBattleSimulation& InFinishedSim,
		int32 InEarnedXP,
		const TArray<FEncounterDropSpec>& InDrops,
		FName InClearedEncounterId,
		FVictorySummary& OutSummary);

	static bool CanUseCampItem(
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const TArray<FBattleItemSpec>& InCatalog,
		int32 InSlotIndex,
		int32 InTargetHeroIndex);
	static bool UseCampItem(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const TArray<FBattleItemSpec>& InCatalog,
		int32 InSlotIndex,
		int32 InTargetHeroIndex);
	static void RestAtCamp(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs);

	static void SanitizeLoadedState(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters);
};
