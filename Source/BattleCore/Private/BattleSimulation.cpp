#include "BattleSimulation.h"
#include "BattleSetupValidator.h"
#include "BattleDamage.h"
#include "BattleEnemyBrain.h"
#include "BattleMastery.h"

ECommandResult FBattleSimulation::Start(const FBattleSetup& Setup, TArray<FString>* OutErrors)
{
	TArray<FString> ValidationErrors;
	if (!FBattleSetupValidator::Validate(Setup, ValidationErrors))
	{
		if (OutErrors)
		{
			*OutErrors = ValidationErrors;
		}
		return ECommandResult::InvalidSetup;
	}

	Combatants.Reset();
	Timeline.Reset();
	PendingEvents.Reset();
	ChainRun.Reset();
	DialRun.Reset();
	Settings = Setup.Settings;
	Stream.Initialize(Settings.Seed);
	Active = INDEX_NONE;
	StrikeTarget = INDEX_NONE;
	bCounterPending = false;

	for (const FCombatantSetup& CombatantSetup : Setup.Combatants)
	{
		FCombatantState& State = Combatants.AddDefaulted_GetRef();
		State.Setup = CombatantSetup;
		State.HP = CombatantSetup.Stats.MaxHP;
		State.ChainStrikeCompletions = CombatantSetup.ChainStrikeCompletions;
		Timeline.AddCombatant(CombatantSetup.Stats.Speed, CombatantSetup.Side == EBattleSide::Party);
	}

	Phase = EBattlePhase::AwaitingCommand;
	Emit(EBattleEventType::BattleStarted);
	BeginNextTurn();
	return ECommandResult::Ok;
}

const FCombatantState& FBattleSimulation::GetCombatant(int32 Index) const
{
	check(Combatants.IsValidIndex(Index));
	return Combatants[Index];
}

TArray<int32> FBattleSimulation::PreviewTurnOrder(int32 Count) const
{
	return Timeline.Preview(Count);
}

ECommandResult FBattleSimulation::Attack(int32 TargetIndex)
{
	return ECommandResult::WrongPhase; // Implemented in Task 11
}

ECommandResult FBattleSimulation::Ascend()
{
	return ECommandResult::WrongPhase; // Implemented in Task 12
}

ECommandResult FBattleSimulation::StrikePress(double Time)
{
	return ECommandResult::WrongPhase; // Implemented in Task 11
}

ECommandResult FBattleSimulation::AdvanceTime(double Time)
{
	return ECommandResult::WrongPhase; // Implemented in Task 11
}

ECommandResult FBattleSimulation::Defend()
{
	if (Phase != EBattlePhase::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}

	FCombatantState& Defender = Combatants[Active];
	Defender.bDefending = true;
	Emit(EBattleEventType::Defended, Active);

	const int32 MaxHP = Defender.Setup.Stats.MaxHP;
	const int32 HealGoal = FMath::Max(1, FMath::RoundToInt(static_cast<float>(MaxHP) * BattleRules::DefendHealFraction));
	const int32 Restored = FMath::Min(HealGoal, MaxHP - Defender.HP);
	Defender.HP += Restored;
	Emit(EBattleEventType::Healed, Active, Active, Restored);

	EndPartyTurn(true);
	return ECommandResult::Ok;
}

TArray<FBattleEvent> FBattleSimulation::ConsumeEvents()
{
	TArray<FBattleEvent> Events = MoveTemp(PendingEvents);
	PendingEvents.Reset();
	return Events;
}

FBattleEvent& FBattleSimulation::Emit(EBattleEventType Type, int32 Source, int32 Target, int32 Amount)
{
	FBattleEvent& Event = PendingEvents.AddDefaulted_GetRef();
	Event.Type = Type;
	Event.Source = Source;
	Event.Target = Target;
	Event.Amount = Amount;
	return Event;
}

FTimingSettings FBattleSimulation::MakeTimingSettings() const
{
	FTimingSettings Timing;
	Timing.InputLatencyOffset = Settings.InputLatencyOffset;
	Timing.bTimingAssist = Settings.bTimingAssist;
	return Timing;
}

TArray<int32> FBattleSimulation::LivingIndices(EBattleSide Side) const
{
	TArray<int32> Living;
	for (int32 Index = 0; Index < Combatants.Num(); ++Index)
	{
		if (Combatants[Index].Setup.Side == Side && Combatants[Index].IsAlive())
		{
			Living.Add(Index);
		}
	}
	return Living;
}

int32 FBattleSimulation::EffectiveAttack(int32 Index) const
{
	const FCombatantState& Combatant = Combatants[Index];
	float Value = static_cast<float>(Combatant.Setup.Stats.Attack);
	if (Combatant.IsAscended())
	{
		Value *= BattleRules::AscensionStatMultiplier;
	}
	if (Combatant.BuffTurnsRemaining > 0)
	{
		Value *= BattleRules::EnemyBuffAttackMultiplier;
	}
	return FMath::RoundToInt(Value);
}

int32 FBattleSimulation::EffectiveDefense(int32 Index) const
{
	const FCombatantState& Combatant = Combatants[Index];
	float Value = static_cast<float>(Combatant.Setup.Stats.Defense);
	if (Combatant.IsAscended())
	{
		Value *= BattleRules::AscensionStatMultiplier;
	}
	return FMath::RoundToInt(Value);
}

int32 FBattleSimulation::ComputeDamage(int32 Source, int32 Target, float MoveMultiplier, float QualityMultiplier)
{
	return FBattleDamage::Compute(EffectiveAttack(Source), EffectiveDefense(Target), MoveMultiplier, QualityMultiplier,
		FBattleDamage::RollVariance(Stream));
}

void FBattleSimulation::ApplyDamage(int32 Source, int32 Target, int32 Amount)
{
	FCombatantState& Victim = Combatants[Target];
	if (!Victim.IsAlive())
	{
		return;
	}

	int32 FinalAmount = Amount;
	if (Victim.bDefending)
	{
		FinalAmount = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Amount) * BattleRules::DefendDamageMultiplier));
	}
	Victim.HP = FMath::Max(0, Victim.HP - FinalAmount);
	Emit(EBattleEventType::DamageDealt, Source, Target, FinalAmount);

	if (!Victim.IsAlive())
	{
		Timeline.SetAlive(Target, false);
		Emit(EBattleEventType::CombatantDefeated, Source, Target);
		if (Victim.IsAscended())
		{
			Victim.AscendedTurnsRemaining = 0;
			Emit(EBattleEventType::AscensionEnded, Target);
		}
	}
}

bool FBattleSimulation::CheckBattleEnd()
{
	if (IsOver())
	{
		return true;
	}
	if (LivingIndices(EBattleSide::Enemy).IsEmpty())
	{
		int32 TotalXP = 0;
		for (const FCombatantState& Combatant : Combatants)
		{
			if (Combatant.Setup.Side == EBattleSide::Enemy)
			{
				TotalXP += Combatant.Setup.XPReward;
			}
		}
		Phase = EBattlePhase::Victory;
		Emit(EBattleEventType::Victory, INDEX_NONE, INDEX_NONE, TotalXP);
		return true;
	}
	if (LivingIndices(EBattleSide::Party).IsEmpty())
	{
		Phase = EBattlePhase::Defeat;
		Emit(EBattleEventType::Defeat);
		return true;
	}
	return false;
}

void FBattleSimulation::BeginNextTurn()
{
	while (!IsOver())
	{
		Active = Timeline.AdvanceToNextTurn();
		if (Active == INDEX_NONE)
		{
			CheckBattleEnd();
			return;
		}

		Emit(EBattleEventType::TurnStarted, Active);
		FCombatantState& Current = Combatants[Active];
		if (Current.Setup.Side == EBattleSide::Party)
		{
			Current.bDefending = false;
			Phase = EBattlePhase::AwaitingCommand;
			return;
		}
		RunEnemyTurn(Active);
	}
}

void FBattleSimulation::RunEnemyTurn(int32 EnemyIndex)
{
	FCombatantState& Enemy = Combatants[EnemyIndex];
	const EEnemyAction Action = FBattleEnemyBrain::ChooseAction(Enemy.Setup.Behavior, Stream);
	FBattleEvent& Chosen = Emit(EBattleEventType::EnemyActionChosen, EnemyIndex);
	Chosen.Index = static_cast<int32>(Action);

	if (Action == EEnemyAction::Buff)
	{
		Enemy.BuffTurnsRemaining = BattleRules::EnemyBuffTurns;
		Emit(EBattleEventType::EnemyBuffed, EnemyIndex, INDEX_NONE, BattleRules::EnemyBuffTurns);
		return;
	}

	const int32 Target = FBattleEnemyBrain::ChooseTarget(LivingIndices(EBattleSide::Party), Stream);
	if (Target != INDEX_NONE)
	{
		ApplyDamage(EnemyIndex, Target, ComputeDamage(EnemyIndex, Target, FBattleEnemyBrain::MoveMultiplier(Action), 1.0f));
	}
	if (Enemy.BuffTurnsRemaining > 0)
	{
		--Enemy.BuffTurnsRemaining;
	}
	CheckBattleEnd();
}

void FBattleSimulation::EndPartyTurn(bool bCountAscensionTurn)
{
	FCombatantState& Current = Combatants[Active];
	if (bCountAscensionTurn && Current.IsAscended())
	{
		--Current.AscendedTurnsRemaining;
		if (!Current.IsAscended())
		{
			Emit(EBattleEventType::AscensionEnded, Active);
		}
	}
	if (CheckBattleEnd())
	{
		return;
	}
	BeginNextTurn();
}
