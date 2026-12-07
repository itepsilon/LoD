#pragma once

#include "CoreMinimal.h"
#include "BattleProgression.h"

enum class EBattleCampTab : uint8
{
	PartyChains,
	PouchRest,
	Encounters,
	SaveLoad
};

enum class EBattleCampActionType : uint8
{
	None,
	EquipChain,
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
 * Pure presentation/navigation model for the 4-tab Camp modal (Party & Chains, Pouch & Rest, Encounters, Save & Load).
 */
class ASCENDANTGAME_API FBattleCampModel
{
public:
	static constexpr int32 NumTabs = 4;
	static constexpr int32 NumSaveSlots = 3;

	void Open(EBattleCampTab InInitialTab = EBattleCampTab::PartyChains);
	void SwitchTab(int32 Delta);
	void SetTab(EBattleCampTab InTab);

	void MoveRow(
		int32 Delta,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters);

	void SelectRow(
		int32 InRowIndex,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters);

	void MoveSubOption(
		int32 Delta,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters);

	void SelectSubOption(
		int32 InSubIndex,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog);

	void ClampSelection(
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters);

	FBattleCampAction Confirm(
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters) const;

	FBattleCampAction Back() const;

	int32 GetRowCount(
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FEncounterCampaignSpec>& InEncounters) const;

	int32 GetSubOptionCount(
		int32 RowIndex,
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleItemSpec>& InCatalog) const;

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
