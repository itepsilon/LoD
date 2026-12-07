#pragma once

#include "CoreMinimal.h"
#include "BattleProgression.h"

enum class EBattleCampTab : uint8
{
	PartyChains,
	Armory,
	PouchRest,
	Encounters,
	SaveLoad
};

enum class EBattleCampActionType : uint8
{
	None,
	EquipChain,
	EquipGear,
	UseCampItem,
	RestAtCamp,
	LaunchEncounter,
	SaveSlot,
	LoadSlot,
	StartNewCampaign,
	CloseCamp
};

struct FBattleCampAction
{
	EBattleCampActionType Type = EBattleCampActionType::None;
	int32 PrimaryIndex = INDEX_NONE;
	int32 SecondaryIndex = INDEX_NONE;
	FName TargetId = NAME_None;
};

/**
 * Pure presentation/navigation model for the 5-tab Camp modal (Party & Chains, Armory, Pouch & Rest, Encounters, Save & Load).
 */
class ASCENDANTGAME_API FBattleCampModel
{
public:
	static constexpr int32 NumTabs = 5;
	static constexpr int32 NumSaveSlots = 3;

	static TArray<FName> BuildArmorySubOptions(
		int32 InRowIndex,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleGearSpec>& InGearCatalog);

	void Open(EBattleCampTab InInitialTab = EBattleCampTab::PartyChains);
	void SwitchTab(int32 Delta);
	void SetTab(EBattleCampTab InTab);

	void MoveRow(
		int32 Delta,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters,
		const TArray<FBattleGearSpec>& InGearCatalog = {});

	void SelectRow(
		int32 InRowIndex,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters,
		const TArray<FBattleGearSpec>& InGearCatalog = {});

	void MoveSubOption(
		int32 Delta,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters,
		const TArray<FBattleGearSpec>& InGearCatalog = {});

	void SelectSubOption(
		int32 InSubIndex,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FBattleGearSpec>& InGearCatalog = {});

	void ClampSelection(
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters,
		const TArray<FBattleGearSpec>& InGearCatalog = {});

	FBattleCampAction Confirm(
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters,
		const TArray<FBattleGearSpec>& InGearCatalog = {}) const;

	FBattleCampAction Back() const;

	int32 GetRowCount(
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FEncounterCampaignSpec>& InEncounters) const;

	int32 GetSubOptionCount(
		int32 RowIndex,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FBattleGearSpec>& InGearCatalog = {}) const;

	EBattleCampTab GetActiveTab() const { return ActiveTab; }
	int32 GetSelectedRow() const { return SelectedRow; }
	int32 GetSelectedSubIndex() const { return SelectedSubIndex; }

	void SetStatusMessage(const FText& InMessage) { StatusMessage = InMessage; }
	const FText& GetStatusMessage() const { return StatusMessage; }

private:
	EBattleCampTab ActiveTab = EBattleCampTab::PartyChains;
	int32 SelectedRow = 0;
	int32 SelectedSubIndex = 0;
	FText StatusMessage;
};
