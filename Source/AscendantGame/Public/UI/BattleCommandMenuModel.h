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
};

enum class EBattleMenuStep : uint8
{
	Hidden,
	ChooseCommand,
	ChooseTarget
};

class ASCENDANTGAME_API FBattleCommandMenuModel
{
public:
	/** Options for the active hero: Attack, Defend, Ascend (enabled only when Spirit is full and not Ascended). Selects first enabled option. */
	void Open(const FBattleSimulation& Sim);
	void Close();

	/** ChooseCommand: wraps, skips disabled. ChooseTarget: cycles living enemies. */
	void MoveSelection(int32 Delta);

	/** Mouse/touch: selects an option (ChooseCommand) or target slot (ChooseTarget) by index; ignored if invalid/disabled. */
	void SelectIndex(int32 Index);

	/** Attack in ChooseCommand -> ChooseTarget (keeps last target if still alive, else first living enemy) and returns unset. Otherwise returns the final choice and hides the menu. */
	TOptional<FBattleCommandChoice> Confirm(const FBattleSimulation& Sim);

	/** ChooseTarget -> ChooseCommand. Returns false when nothing to go back to. */
	bool Back();

	EBattleMenuStep GetStep() const;
	const TArray<FBattleCommandOption>& GetOptions() const;
	int32 GetSelectedOption() const;
	const TArray<int32>& GetTargets() const;     // combatant indices of living enemies
	int32 GetSelectedTargetSlot() const;         // index into GetTargets()
	int32 GetSelectedTargetCombatant() const;    // INDEX_NONE unless ChooseTarget
	bool IsActiveHeroAscended() const;           // Attack label becomes Cmd_AscendedStrike

private:
	void RefreshLivingEnemies(const FBattleSimulation& Sim);

	EBattleMenuStep Step = EBattleMenuStep::Hidden;
	TArray<FBattleCommandOption> Options;
	int32 SelectedOption = INDEX_NONE;
	TArray<int32> Targets;
	int32 SelectedTargetSlot = INDEX_NONE;
	int32 LastSelectedEnemyCombatantIndex = INDEX_NONE;
	bool bActiveHeroAscended = false;
};
