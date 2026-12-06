#include "UI/BattleCommandMenuModel.h"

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
	Options.Add(FBattleCommandOption{
		EBattleCommand::Ascend,
		!Hero.IsAscended() && Hero.Spirit >= BattleRules::MaxSpirit
	});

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
	Step = EBattleMenuStep::ChooseCommand;
}

void FBattleCommandMenuModel::Close()
{
	Step = EBattleMenuStep::Hidden;
	Options.Reset();
	SelectedOption = INDEX_NONE;
	Targets.Reset();
	SelectedTargetSlot = INDEX_NONE;
	bActiveHeroAscended = false;
}

void FBattleCommandMenuModel::MoveSelection(int32 Delta)
{
	if (Delta == 0)
	{
		return;
	}

	if (Step == EBattleMenuStep::ChooseCommand)
	{
		const int32 NumOptions = Options.Num();
		if (NumOptions == 0)
		{
			return;
		}

		bool bAnyEnabled = false;
		for (const FBattleCommandOption& Option : Options)
		{
			if (Option.bEnabled)
			{
				bAnyEnabled = true;
				break;
			}
		}
		if (!bAnyEnabled)
		{
			return;
		}

		int32 Current = Options.IsValidIndex(SelectedOption) ? SelectedOption : 0;
		const int32 Direction = (Delta > 0) ? 1 : -1;
		const int32 Steps = FMath::Abs(Delta);

		for (int32 StepCount = 0; StepCount < Steps; ++StepCount)
		{
			for (int32 Attempt = 0; Attempt < NumOptions; ++Attempt)
			{
				Current = (Current + Direction + NumOptions) % NumOptions;
				if (Options[Current].bEnabled)
				{
					break;
				}
			}
		}
		SelectedOption = Current;
		return;
	}

	if (Step == EBattleMenuStep::ChooseTarget)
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

	if (Step == EBattleMenuStep::ChooseTarget)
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

		FBattleCommandChoice Choice;
		Choice.Command = ChosenCommand;
		Choice.TargetIndex = INDEX_NONE;
		Close();
		return TOptional<FBattleCommandChoice>(Choice);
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

		LastSelectedEnemyCombatantIndex = TargetCombatant;

		FBattleCommandChoice Choice;
		Choice.Command = EBattleCommand::Attack;
		Choice.TargetIndex = TargetCombatant;
		Close();
		return TOptional<FBattleCommandChoice>(Choice);
	}

	return TOptional<FBattleCommandChoice>();
}

bool FBattleCommandMenuModel::Back()
{
	if (Step == EBattleMenuStep::ChooseTarget)
	{
		Step = EBattleMenuStep::ChooseCommand;
		SelectedTargetSlot = INDEX_NONE;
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
	if (Step != EBattleMenuStep::ChooseTarget || !Targets.IsValidIndex(SelectedTargetSlot))
	{
		return INDEX_NONE;
	}
	return Targets[SelectedTargetSlot];
}

bool FBattleCommandMenuModel::IsActiveHeroAscended() const
{
	return bActiveHeroAscended;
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
