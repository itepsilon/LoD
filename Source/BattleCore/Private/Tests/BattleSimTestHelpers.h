#pragma once

#include "BattleSimulation.h"

namespace BattleSimTestHelpers
{
	inline TArray<FBattleEvent> FilterEvents(const TArray<FBattleEvent>& Events, EBattleEventType Type)
	{
		return Events.FilterByPredicate([Type](const FBattleEvent& Event) { return Event.Type == Type; });
	}

	inline int32 CountEvents(const TArray<FBattleEvent>& Events, EBattleEventType Type)
	{
		return FilterEvents(Events, Type).Num();
	}

	inline int32 FindFirst(const TArray<FBattleEvent>& Events, EBattleEventType Type, int32 StartIndex = 0)
	{
		if (StartIndex < 0)
		{
			return INDEX_NONE;
		}
		for (int32 Index = StartIndex; Index < Events.Num(); ++Index)
		{
			if (Events[Index].Type == Type)
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** Presses exactly on every beat of the active hero's Chain Strike. Returns presses made. */
	inline int32 PressPerfectChain(FBattleSimulation& Sim)
	{
		const TArray<FBeatDefinition> Beats = Sim.GetCombatant(Sim.GetActiveCombatant()).Setup.ChainStrike.Beats;
		int32 Presses = 0;
		for (const FBeatDefinition& Beat : Beats)
		{
			if (Sim.GetPhase() != EBattlePhase::ChainStrike)
			{
				break;
			}
			Sim.StrikePress(Beat.TargetTime);
			++Presses;
		}
		return Presses;
	}

	/** Presses at successive zone centres of the active hero's dial. Returns presses made. */
	inline int32 PressPerfectDial(FBattleSimulation& Sim)
	{
		const FAscendedStrikeDefinition Dial = Sim.GetCombatant(Sim.GetActiveCombatant()).Setup.AscendedStrike;
		double Last = 0.0;
		int32 Presses = 0;
		while (Sim.GetPhase() == EBattlePhase::AscendedStrike && Presses < Dial.MaxPresses)
		{
			const double SweepStart = FMath::FloorToDouble(Last / Dial.SweepPeriod) * Dial.SweepPeriod;
			double Best = TNumericLimits<double>::Max();
			for (int32 Sweep = 0; Sweep < 2; ++Sweep)
			{
				for (const FDialZone& Zone : Dial.Zones)
				{
					const double Center = 0.5 * (static_cast<double>(Zone.Start) + static_cast<double>(Zone.End));
					const double Candidate = SweepStart + static_cast<double>(Sweep) * Dial.SweepPeriod + Center * Dial.SweepPeriod;
					if (Candidate > Last + 1e-6 && Candidate < Best)
					{
						Best = Candidate;
					}
				}
			}
			Sim.StrikePress(Best);
			Last = Best;
			++Presses;
		}
		return Presses;
	}

	/** Runs perfect Chain Strikes on EnemyIndex until the active hero has full Spirit. */
	inline void ChargeSpirit(FBattleSimulation& Sim, int32 EnemyIndex)
	{
		for (int32 Guard = 0; Guard < 10; ++Guard)
		{
			if (Sim.GetPhase() != EBattlePhase::AwaitingCommand
				|| Sim.GetCombatant(Sim.GetActiveCombatant()).Spirit >= BattleRules::MaxSpirit)
			{
				return;
			}
			Sim.Attack(EnemyIndex);
			PressPerfectChain(Sim);
		}
	}
}
