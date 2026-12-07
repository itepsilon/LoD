#include "UI/BattleCommandMenuModel.h"

namespace
{
	template <typename PredicateType>
	int32 AdvanceEnabledIndexWrapping(int32 CurrentIndex, int32 NumItems, int32 Delta, PredicateType&& IsEnabled)
	{
		if (NumItems <= 0)
		{
			return INDEX_NONE;
		}

		bool bAnyEnabled = false;
		for (int32 Index = 0; Index < NumItems; ++Index)
		{
			if (IsEnabled(Index))
			{
				bAnyEnabled = true;
				break;
			}
		}
		if (!bAnyEnabled)
		{
			return CurrentIndex;
		}

		int32 Current = (CurrentIndex >= 0 && CurrentIndex < NumItems) ? CurrentIndex : 0;
		const int32 Direction = (Delta > 0) ? 1 : -1;
		const int32 Steps = FMath::Abs(Delta);

		for (int32 StepCount = 0; StepCount < Steps; ++StepCount)
		{
			for (int32 Attempt = 0; Attempt < NumItems; ++Attempt)
			{
				Current = (Current + Direction + NumItems) % NumItems;
				if (IsEnabled(Current))
				{
					break;
				}
			}
		}
		return Current;
	}
}

void FBattleCommandMenuModel::Open(const FBattleSimulation& Sim)
{
	const int32 ActiveIndex = Sim.GetActiveCombatant();
	if (ActiveIndex < 0 || ActiveIndex >= Sim.NumCombatants())
	{
		Close();
		return;
	}

	const FCombatantState& Hero = Sim.GetCombatant(ActiveIndex);
	bActiveHeroAscended = Hero.IsAscended();
	RefreshLivingEnemies(Sim);

	Options.Reset();
	Options.Add(FBattleCommandOption{ EBattleCommand::Attack, !Targets.IsEmpty() });
	Options.Add(FBattleCommandOption{ EBattleCommand::Defend, true });
	Options.Add(FBattleCommandOption{ EBattleCommand::Item, Sim.HasAnyUsableItem() });
	if (Hero.IsAscended())
	{
		Options.Add(FBattleCommandOption{
			EBattleCommand::Magic,
			Sim.HasAnyCastableSpell()
		});
	}
	else
	{
		Options.Add(FBattleCommandOption{
			EBattleCommand::Ascend,
			Hero.Spirit >= BattleRules::MaxSpirit
		});
	}

	SelectedOption = INDEX_NONE;
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		if (Options[Index].bEnabled)
		{
			SelectedOption = Index;
			break;
		}
	}

	SelectedTargetSlot = INDEX_NONE;
	bTargetForSpell = false;
	ItemRows.Reset();
	SelectedItemRow = INDEX_NONE;
	SelectedItemSlotIndex = INDEX_NONE;
	SpellRows.Reset();
	SelectedSpellRow = INDEX_NONE;
	SelectedSpellIndex = INDEX_NONE;
	Step = EBattleMenuStep::ChooseCommand;
}

void FBattleCommandMenuModel::Close()
{
	Step = EBattleMenuStep::Hidden;
	Options.Reset();
	SelectedOption = INDEX_NONE;
	Targets.Reset();
	SelectedTargetSlot = INDEX_NONE;
	ItemRows.Reset();
	SelectedItemRow = INDEX_NONE;
	SelectedItemSlotIndex = INDEX_NONE;
	SpellRows.Reset();
	SelectedSpellRow = INDEX_NONE;
	SelectedSpellIndex = INDEX_NONE;
	bActiveHeroAscended = false;
	bTargetForSpell = false;
}

void FBattleCommandMenuModel::MoveSelection(int32 Delta)
{
	if (Delta == 0)
	{
		return;
	}

	if (Step == EBattleMenuStep::ChooseCommand)
	{
		SelectedOption = AdvanceEnabledIndexWrapping(
			SelectedOption,
			Options.Num(),
			Delta,
			[this](int32 Index) { return Options[Index].bEnabled; });
		return;
	}

	if (Step == EBattleMenuStep::ChooseItem)
	{
		SelectedItemRow = AdvanceEnabledIndexWrapping(
			SelectedItemRow,
			ItemRows.Num(),
			Delta,
			[this](int32 Index) { return ItemRows[Index].bEnabled; });
		SelectedItemSlotIndex = ItemRows.IsValidIndex(SelectedItemRow)
			? ItemRows[SelectedItemRow].InventorySlotIndex
			: INDEX_NONE;
		return;
	}

	if (Step == EBattleMenuStep::ChooseSpell)
	{
		SelectedSpellRow = AdvanceEnabledIndexWrapping(
			SelectedSpellRow,
			SpellRows.Num(),
			Delta,
			[this](int32 Index) { return SpellRows[Index].bEnabled; });
		SelectedSpellIndex = SpellRows.IsValidIndex(SelectedSpellRow)
			? SpellRows[SelectedSpellRow].SpellIndex
			: INDEX_NONE;
		return;
	}

	if (Step == EBattleMenuStep::ChooseTarget || Step == EBattleMenuStep::ChooseAllyTarget)
	{
		const int32 NumTargets = Targets.Num();
		if (NumTargets == 0)
		{
			return;
		}

		const int32 Current = Targets.IsValidIndex(SelectedTargetSlot) ? SelectedTargetSlot : 0;
		const int32 WrappedDelta = ((Delta % NumTargets) + NumTargets) % NumTargets;
		SelectedTargetSlot = (Current + WrappedDelta) % NumTargets;
	}
}

void FBattleCommandMenuModel::SelectIndex(int32 Index)
{
	if (Step == EBattleMenuStep::ChooseCommand)
	{
		if (Options.IsValidIndex(Index) && Options[Index].bEnabled)
		{
			SelectedOption = Index;
		}
		return;
	}

	if (Step == EBattleMenuStep::ChooseItem)
	{
		if (ItemRows.IsValidIndex(Index) && ItemRows[Index].bEnabled)
		{
			SelectedItemRow = Index;
			SelectedItemSlotIndex = ItemRows[Index].InventorySlotIndex;
		}
		return;
	}

	if (Step == EBattleMenuStep::ChooseSpell)
	{
		if (SpellRows.IsValidIndex(Index) && SpellRows[Index].bEnabled)
		{
			SelectedSpellRow = Index;
			SelectedSpellIndex = SpellRows[Index].SpellIndex;
		}
		return;
	}

	if (Step == EBattleMenuStep::ChooseTarget || Step == EBattleMenuStep::ChooseAllyTarget)
	{
		if (Targets.IsValidIndex(Index))
		{
			SelectedTargetSlot = Index;
		}
	}
}

TOptional<FBattleCommandChoice> FBattleCommandMenuModel::Confirm(const FBattleSimulation& Sim)
{
	if (Step == EBattleMenuStep::ChooseCommand)
	{
		if (!Options.IsValidIndex(SelectedOption) || !Options[SelectedOption].bEnabled)
		{
			return TOptional<FBattleCommandChoice>();
		}

		const EBattleCommand ChosenCommand = Options[SelectedOption].Command;
		if (ChosenCommand == EBattleCommand::Attack)
		{
			bTargetForSpell = false;
			RefreshLivingEnemies(Sim);
			if (Targets.IsEmpty())
			{
				return TOptional<FBattleCommandChoice>();
			}

			const int32 RememberedSlot = Targets.IndexOfByKey(LastSelectedEnemyCombatantIndex);
			SelectedTargetSlot = (RememberedSlot != INDEX_NONE) ? RememberedSlot : 0;
			Step = EBattleMenuStep::ChooseTarget;
			return TOptional<FBattleCommandChoice>();
		}

		if (ChosenCommand == EBattleCommand::Item)
		{
			bTargetForSpell = false;
			RefreshItemRows(Sim);
			SelectedItemRow = INDEX_NONE;
			SelectedItemSlotIndex = INDEX_NONE;
			for (int32 RowIdx = 0; RowIdx < ItemRows.Num(); ++RowIdx)
			{
				if (ItemRows[RowIdx].bEnabled)
				{
					SelectedItemRow = RowIdx;
					SelectedItemSlotIndex = ItemRows[RowIdx].InventorySlotIndex;
					break;
				}
			}
			if (SelectedItemRow == INDEX_NONE)
			{
				return TOptional<FBattleCommandChoice>();
			}
			Step = EBattleMenuStep::ChooseItem;
			return TOptional<FBattleCommandChoice>();
		}

		if (ChosenCommand == EBattleCommand::Magic)
		{
			bTargetForSpell = false;
			RefreshSpellRows(Sim);
			SelectedSpellRow = INDEX_NONE;
			SelectedSpellIndex = INDEX_NONE;
			for (int32 RowIdx = 0; RowIdx < SpellRows.Num(); ++RowIdx)
			{
				if (SpellRows[RowIdx].bEnabled)
				{
					SelectedSpellRow = RowIdx;
					SelectedSpellIndex = SpellRows[RowIdx].SpellIndex;
					break;
				}
			}
			if (SelectedSpellRow == INDEX_NONE)
			{
				return TOptional<FBattleCommandChoice>();
			}
			Step = EBattleMenuStep::ChooseSpell;
			return TOptional<FBattleCommandChoice>();
		}

		FBattleCommandChoice Choice;
		Choice.Command = ChosenCommand;
		Choice.TargetIndex = INDEX_NONE;
		Choice.ItemSlotIndex = INDEX_NONE;
		Choice.SpellIndex = INDEX_NONE;
		Close();
		return TOptional<FBattleCommandChoice>(Choice);
	}

	if (Step == EBattleMenuStep::ChooseSpell)
	{
		if (!SpellRows.IsValidIndex(SelectedSpellRow) || !SpellRows[SelectedSpellRow].bEnabled)
		{
			return TOptional<FBattleCommandChoice>();
		}

		const FBattleCommandMenuSpellRow& Row = SpellRows[SelectedSpellRow];
		SelectedSpellIndex = Row.SpellIndex;

		if (Row.Target == EBattleSpellTarget::AllEnemies || Row.Target == EBattleSpellTarget::AllAllies)
		{
			if (!Sim.CanCastSpell(Row.SpellIndex, INDEX_NONE))
			{
				return TOptional<FBattleCommandChoice>();
			}

			FBattleCommandChoice Choice;
			Choice.Command = EBattleCommand::Magic;
			Choice.TargetIndex = INDEX_NONE;
			Choice.ItemSlotIndex = INDEX_NONE;
			Choice.SpellIndex = Row.SpellIndex;
			Close();
			return TOptional<FBattleCommandChoice>(Choice);
		}

		RefreshSpellTargets(Sim, Row.SpellIndex);
		if (Targets.IsEmpty())
		{
			return TOptional<FBattleCommandChoice>();
		}

		bTargetForSpell = true;
		if (Row.Target == EBattleSpellTarget::SingleEnemy)
		{
			const int32 RememberedSlot = Targets.IndexOfByKey(LastSelectedEnemyCombatantIndex);
			SelectedTargetSlot = (RememberedSlot != INDEX_NONE) ? RememberedSlot : 0;
			Step = EBattleMenuStep::ChooseTarget;
		}
		else
		{
			SelectedTargetSlot = 0;
			Step = EBattleMenuStep::ChooseAllyTarget;
		}
		return TOptional<FBattleCommandChoice>();
	}

	if (Step == EBattleMenuStep::ChooseTarget)
	{
		if (!Targets.IsValidIndex(SelectedTargetSlot))
		{
			return TOptional<FBattleCommandChoice>();
		}

		const int32 TargetCombatant = Targets[SelectedTargetSlot];
		if (TargetCombatant < 0 || TargetCombatant >= Sim.NumCombatants() || !Sim.GetCombatant(TargetCombatant).IsAlive())
		{
			return TOptional<FBattleCommandChoice>();
		}

		if (bTargetForSpell)
		{
			if (!Sim.CanCastSpell(SelectedSpellIndex, TargetCombatant))
			{
				return TOptional<FBattleCommandChoice>();
			}

			LastSelectedEnemyCombatantIndex = TargetCombatant;

			FBattleCommandChoice Choice;
			Choice.Command = EBattleCommand::Magic;
			Choice.TargetIndex = TargetCombatant;
			Choice.ItemSlotIndex = INDEX_NONE;
			Choice.SpellIndex = SelectedSpellIndex;
			Close();
			return TOptional<FBattleCommandChoice>(Choice);
		}

		LastSelectedEnemyCombatantIndex = TargetCombatant;

		FBattleCommandChoice Choice;
		Choice.Command = EBattleCommand::Attack;
		Choice.TargetIndex = TargetCombatant;
		Choice.ItemSlotIndex = INDEX_NONE;
		Choice.SpellIndex = INDEX_NONE;
		Close();
		return TOptional<FBattleCommandChoice>(Choice);
	}

	if (Step == EBattleMenuStep::ChooseItem)
	{
		if (!ItemRows.IsValidIndex(SelectedItemRow) || !ItemRows[SelectedItemRow].bEnabled)
		{
			return TOptional<FBattleCommandChoice>();
		}

		const FBattleCommandMenuItemRow& Row = ItemRows[SelectedItemRow];
		SelectedItemSlotIndex = Row.InventorySlotIndex;
		bTargetForSpell = false;

		if (Row.Effect == EBattleItemEffect::PartyHealHP)
		{
			if (!Sim.CanUseItemOnTarget(Row.InventorySlotIndex, INDEX_NONE))
			{
				return TOptional<FBattleCommandChoice>();
			}

			FBattleCommandChoice Choice;
			Choice.Command = EBattleCommand::Item;
			Choice.TargetIndex = INDEX_NONE;
			Choice.ItemSlotIndex = Row.InventorySlotIndex;
			Choice.SpellIndex = INDEX_NONE;
			Close();
			return TOptional<FBattleCommandChoice>(Choice);
		}

		RefreshEligibleAllies(Sim, Row.InventorySlotIndex);
		if (Targets.IsEmpty())
		{
			return TOptional<FBattleCommandChoice>();
		}

		SelectedTargetSlot = 0;
		Step = EBattleMenuStep::ChooseAllyTarget;
		return TOptional<FBattleCommandChoice>();
	}

	if (Step == EBattleMenuStep::ChooseAllyTarget)
	{
		if (!Targets.IsValidIndex(SelectedTargetSlot))
		{
			return TOptional<FBattleCommandChoice>();
		}

		const int32 TargetCombatant = Targets[SelectedTargetSlot];
		if (bTargetForSpell)
		{
			if (!Sim.CanCastSpell(SelectedSpellIndex, TargetCombatant))
			{
				return TOptional<FBattleCommandChoice>();
			}

			FBattleCommandChoice Choice;
			Choice.Command = EBattleCommand::Magic;
			Choice.TargetIndex = TargetCombatant;
			Choice.ItemSlotIndex = INDEX_NONE;
			Choice.SpellIndex = SelectedSpellIndex;
			Close();
			return TOptional<FBattleCommandChoice>(Choice);
		}

		if (!Sim.CanUseItemOnTarget(SelectedItemSlotIndex, TargetCombatant))
		{
			return TOptional<FBattleCommandChoice>();
		}

		FBattleCommandChoice Choice;
		Choice.Command = EBattleCommand::Item;
		Choice.TargetIndex = TargetCombatant;
		Choice.ItemSlotIndex = SelectedItemSlotIndex;
		Choice.SpellIndex = INDEX_NONE;
		Close();
		return TOptional<FBattleCommandChoice>(Choice);
	}

	return TOptional<FBattleCommandChoice>();
}

bool FBattleCommandMenuModel::Back()
{
	if (Step == EBattleMenuStep::ChooseAllyTarget)
	{
		Step = bTargetForSpell ? EBattleMenuStep::ChooseSpell : EBattleMenuStep::ChooseItem;
		bTargetForSpell = false;
		Targets.Reset();
		SelectedTargetSlot = INDEX_NONE;
		return true;
	}
	if (Step == EBattleMenuStep::ChooseTarget)
	{
		if (bTargetForSpell)
		{
			Step = EBattleMenuStep::ChooseSpell;
			bTargetForSpell = false;
			Targets.Reset();
			SelectedTargetSlot = INDEX_NONE;
			return true;
		}
		Step = EBattleMenuStep::ChooseCommand;
		SelectedTargetSlot = INDEX_NONE;
		return true;
	}
	if (Step == EBattleMenuStep::ChooseSpell)
	{
		Step = EBattleMenuStep::ChooseCommand;
		SpellRows.Reset();
		SelectedSpellRow = INDEX_NONE;
		SelectedSpellIndex = INDEX_NONE;
		bTargetForSpell = false;
		return true;
	}
	if (Step == EBattleMenuStep::ChooseItem)
	{
		Step = EBattleMenuStep::ChooseCommand;
		ItemRows.Reset();
		SelectedItemRow = INDEX_NONE;
		SelectedItemSlotIndex = INDEX_NONE;
		return true;
	}
	return false;
}

EBattleMenuStep FBattleCommandMenuModel::GetStep() const
{
	return Step;
}

const TArray<FBattleCommandOption>& FBattleCommandMenuModel::GetOptions() const
{
	return Options;
}

int32 FBattleCommandMenuModel::GetSelectedOption() const
{
	return SelectedOption;
}

const TArray<int32>& FBattleCommandMenuModel::GetTargets() const
{
	return Targets;
}

int32 FBattleCommandMenuModel::GetSelectedTargetSlot() const
{
	return SelectedTargetSlot;
}

int32 FBattleCommandMenuModel::GetSelectedTargetCombatant() const
{
	if ((Step != EBattleMenuStep::ChooseTarget && Step != EBattleMenuStep::ChooseAllyTarget)
		|| !Targets.IsValidIndex(SelectedTargetSlot))
	{
		return INDEX_NONE;
	}
	return Targets[SelectedTargetSlot];
}

bool FBattleCommandMenuModel::IsActiveHeroAscended() const
{
	return bActiveHeroAscended;
}

const TArray<FBattleCommandMenuItemRow>& FBattleCommandMenuModel::GetItemRows() const
{
	return ItemRows;
}

int32 FBattleCommandMenuModel::GetSelectedItemRow() const
{
	return SelectedItemRow;
}

int32 FBattleCommandMenuModel::GetSelectedItemSlotIndex() const
{
	if (Step == EBattleMenuStep::ChooseItem && ItemRows.IsValidIndex(SelectedItemRow))
	{
		return ItemRows[SelectedItemRow].InventorySlotIndex;
	}
	if (Step == EBattleMenuStep::ChooseAllyTarget && !bTargetForSpell)
	{
		return SelectedItemSlotIndex;
	}
	return INDEX_NONE;
}

const TArray<FBattleCommandMenuSpellRow>& FBattleCommandMenuModel::GetSpellRows() const
{
	return SpellRows;
}

int32 FBattleCommandMenuModel::GetSelectedSpellRow() const
{
	return SelectedSpellRow;
}

int32 FBattleCommandMenuModel::GetSelectedSpellIndex() const
{
	if (Step == EBattleMenuStep::ChooseSpell && SpellRows.IsValidIndex(SelectedSpellRow))
	{
		return SpellRows[SelectedSpellRow].SpellIndex;
	}
	if ((Step == EBattleMenuStep::ChooseTarget || Step == EBattleMenuStep::ChooseAllyTarget) && bTargetForSpell)
	{
		return SelectedSpellIndex;
	}
	return INDEX_NONE;
}

void FBattleCommandMenuModel::RefreshLivingEnemies(const FBattleSimulation& Sim)
{
	Targets.Reset();
	for (int32 Index = 0; Index < Sim.NumCombatants(); ++Index)
	{
		const FCombatantState& Combatant = Sim.GetCombatant(Index);
		if (Combatant.Setup.Side == EBattleSide::Enemy && Combatant.IsAlive())
		{
			Targets.Add(Index);
		}
	}
}

void FBattleCommandMenuModel::RefreshItemRows(const FBattleSimulation& Sim)
{
	ItemRows.Reset();
	const TArray<FBattleInventorySlot>& Inventory = Sim.GetInventory();
	for (int32 SlotIdx = 0; SlotIdx < Inventory.Num(); ++SlotIdx)
	{
		const FBattleInventorySlot& Slot = Inventory[SlotIdx];
		if (Slot.Quantity <= 0)
		{
			continue;
		}
		const FBattleItemSpec* Spec = Sim.FindItemSpec(Slot.ItemId);
		if (!Spec)
		{
			continue;
		}

		bool bUsable = false;
		if (Spec->Effect == EBattleItemEffect::PartyHealHP)
		{
			bUsable = Sim.CanUseItemOnTarget(SlotIdx, INDEX_NONE);
		}
		else
		{
			for (int32 CombatantIdx = 0; CombatantIdx < Sim.NumCombatants(); ++CombatantIdx)
			{
				if (Sim.CanUseItemOnTarget(SlotIdx, CombatantIdx))
				{
					bUsable = true;
					break;
				}
			}
		}

		FBattleCommandMenuItemRow& Row = ItemRows.AddDefaulted_GetRef();
		Row.InventorySlotIndex = SlotIdx;
		Row.ItemId = Slot.ItemId;
		Row.Quantity = Slot.Quantity;
		Row.Effect = Spec->Effect;
		Row.bEnabled = bUsable;
	}
}

void FBattleCommandMenuModel::RefreshEligibleAllies(const FBattleSimulation& Sim, int32 InSlotIndex)
{
	Targets.Reset();
	for (int32 CombatantIdx = 0; CombatantIdx < Sim.NumCombatants(); ++CombatantIdx)
	{
		if (Sim.CanUseItemOnTarget(InSlotIndex, CombatantIdx))
		{
			Targets.Add(CombatantIdx);
		}
	}
}

void FBattleCommandMenuModel::RefreshSpellRows(const FBattleSimulation& Sim)
{
	SpellRows.Reset();
	const int32 ActiveIndex = Sim.GetActiveCombatant();
	if (ActiveIndex < 0 || ActiveIndex >= Sim.NumCombatants())
	{
		return;
	}
	const FCombatantState& Hero = Sim.GetCombatant(ActiveIndex);
	for (int32 SpellIdx = 0; SpellIdx < Hero.Setup.Spells.Num(); ++SpellIdx)
	{
		const FBattleSpellSpec& Spell = Hero.Setup.Spells[SpellIdx];
		FBattleCommandMenuSpellRow& Row = SpellRows.AddDefaulted_GetRef();
		Row.SpellIndex = SpellIdx;
		Row.SpellId = Spell.Id;
		Row.MPCost = Spell.MPCost;
		Row.Element = Spell.Element;
		Row.Target = Spell.Target;
		Row.bEnabled = Sim.CanCastSpell(SpellIdx, INDEX_NONE);
	}
}

void FBattleCommandMenuModel::RefreshSpellTargets(const FBattleSimulation& Sim, int32 InSpellIndex)
{
	Targets.Reset();
	for (int32 CombatantIdx = 0; CombatantIdx < Sim.NumCombatants(); ++CombatantIdx)
	{
		if (Sim.CanCastSpell(InSpellIndex, CombatantIdx))
		{
			Targets.Add(CombatantIdx);
		}
	}
}
