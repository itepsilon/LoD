#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "BattleSimulation.h"
#include "Battle/BattleFlow.h"

struct FBattleCommandOption
{
	EBattleCommand Command = EBattleCommand::Attack;
	bool bEnabled = true;
};

struct FBattleCommandChoice
{
	EBattleCommand Command = EBattleCommand::Attack;
	int32 TargetIndex = INDEX_NONE;
	int32 ItemSlotIndex = INDEX_NONE;
	int32 SpellIndex = INDEX_NONE;
};

struct FBattleCommandMenuItemRow
{
	int32 InventorySlotIndex = INDEX_NONE;
	FName ItemId;
	int32 Quantity = 0;
	EBattleItemEffect Effect = EBattleItemEffect::HealHP;
	bool bEnabled = false;
};

struct FBattleCommandMenuSpellRow
{
	int32 SpellIndex = INDEX_NONE;
	FName SpellId;
	int32 MPCost = 0;
	EBattleElement Element = EBattleElement::None;
	EBattleSpellTarget Target = EBattleSpellTarget::SingleEnemy;
	bool bEnabled = false;
};

enum class EBattleMenuStep : uint8
{
	Hidden,
	ChooseCommand,
	ChooseTarget,
	ChooseItem,
	ChooseAllyTarget,
	ChooseSpell
};

class ASCENDANTGAME_API FBattleCommandMenuModel
{
public:
	/** Options for the active hero: Attack, Defend, Item (enabled when HasAnyUsableItem), Ascend (or Magic while Ascended). Selects first enabled option. */
	void Open(const FBattleSimulation& Sim);
	void Close();

	/** ChooseCommand/ChooseItem/ChooseSpell: wraps, skips disabled. ChooseTarget/ChooseAllyTarget: cycles eligible targets. */
	void MoveSelection(int32 Delta);

	/** Mouse/touch: selects an option, item row, spell row, or target slot by index; ignored if invalid/disabled. */
	void SelectIndex(int32 Index);

	/** Advances through sub-menus (Attack -> ChooseTarget, Item -> ChooseItem -> ChooseAllyTarget, Magic -> ChooseSpell -> ChooseTarget/ChooseAllyTarget) or returns the final choice and hides the menu. */
	TOptional<FBattleCommandChoice> Confirm(const FBattleSimulation& Sim);

	/** Steps back through active sub-menus to ChooseCommand. Returns false when nothing to go back to. */
	bool Back();

	EBattleMenuStep GetStep() const;
	const TArray<FBattleCommandOption>& GetOptions() const;
	int32 GetSelectedOption() const;
	const TArray<int32>& GetTargets() const;     // combatant indices of living enemies or eligible allies
	int32 GetSelectedTargetSlot() const;         // index into GetTargets()
	int32 GetSelectedTargetCombatant() const;    // INDEX_NONE unless ChooseTarget or ChooseAllyTarget
	bool IsActiveHeroAscended() const;           // Attack label becomes Cmd_AscendedStrike

	const TArray<FBattleCommandMenuItemRow>& GetItemRows() const;
	int32 GetSelectedItemRow() const;
	int32 GetSelectedItemSlotIndex() const;

	const TArray<FBattleCommandMenuSpellRow>& GetSpellRows() const;
	int32 GetSelectedSpellRow() const;
	int32 GetSelectedSpellIndex() const;

private:
	void RefreshLivingEnemies(const FBattleSimulation& Sim);
	void RefreshItemRows(const FBattleSimulation& Sim);
	void RefreshEligibleAllies(const FBattleSimulation& Sim, int32 InSlotIndex);
	void RefreshSpellRows(const FBattleSimulation& Sim);
	void RefreshSpellTargets(const FBattleSimulation& Sim, int32 InSpellIndex);

	EBattleMenuStep Step = EBattleMenuStep::Hidden;
	TArray<FBattleCommandOption> Options;
	int32 SelectedOption = INDEX_NONE;
	TArray<int32> Targets;
	int32 SelectedTargetSlot = INDEX_NONE;
	int32 LastSelectedEnemyCombatantIndex = INDEX_NONE;
	bool bActiveHeroAscended = false;
	bool bTargetForSpell = false;

	TArray<FBattleCommandMenuItemRow> ItemRows;
	int32 SelectedItemRow = INDEX_NONE;
	int32 SelectedItemSlotIndex = INDEX_NONE;

	TArray<FBattleCommandMenuSpellRow> SpellRows;
	int32 SelectedSpellRow = INDEX_NONE;
	int32 SelectedSpellIndex = INDEX_NONE;
};
