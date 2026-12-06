#include "BattleSimulation.h"
#include "BattleSetupValidator.h"
#include "BattleDamage.h"
#include "BattleEnemyBrain.h"
#include "BattleMastery.h"

ECommandResult FBattleSimulation::Start(const FBattleSetup& Setup, TArray<FString>* OutErrors)
{
	if (OutErrors)
	{
		OutErrors->Reset();
	}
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
	DialHitsLanded = 0;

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

const FChainStrikeRun* FBattleSimulation::GetActiveChainRun() const
{
	return (Phase == EBattlePhase::ChainStrike && ChainRun.IsSet()) ? &ChainRun.GetValue() : nullptr;
}

const FAscendedStrikeRun* FBattleSimulation::GetActiveDialRun() const
{
	return (Phase == EBattlePhase::AscendedStrike && DialRun.IsSet()) ? &DialRun.GetValue() : nullptr;
}

ECommandResult FBattleSimulation::UpdateAccessibility(double InputLatencyOffset, bool bTimingAssist, bool bAutoStrike)
{
	if (Phase != EBattlePhase::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}

	FBattleSetup CandidateSetup;
	CandidateSetup.Combatants.Reserve(Combatants.Num());
	for (const FCombatantState& State : Combatants)
	{
		CandidateSetup.Combatants.Add(State.Setup);
	}
	CandidateSetup.Settings = Settings;
	CandidateSetup.Settings.InputLatencyOffset = InputLatencyOffset;
	CandidateSetup.Settings.bTimingAssist = bTimingAssist;
	CandidateSetup.Settings.bAutoStrike = bAutoStrike;

	TArray<FString> ValidationErrors;
	if (!FBattleSetupValidator::Validate(CandidateSetup, ValidationErrors))
	{
		return ECommandResult::InvalidSetup;
	}

	Settings.InputLatencyOffset = InputLatencyOffset;
	Settings.bTimingAssist = bTimingAssist;
	Settings.bAutoStrike = bAutoStrike;
	return ECommandResult::Ok;
}

ECommandResult FBattleSimulation::Attack(int32 TargetIndex)
{
	if (Phase != EBattlePhase::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}
	if (!Combatants.IsValidIndex(TargetIndex)
		|| Combatants[TargetIndex].Setup.Side != EBattleSide::Enemy
		|| !Combatants[TargetIndex].IsAlive())
	{
		return ECommandResult::InvalidTarget;
	}

	const FCombatantState& Attacker = Combatants[Active];
	const FTimingSettings Timing = MakeTimingSettings();
	StrikeTarget = TargetIndex;

	if (Attacker.IsAscended())
	{
		DialRun.Emplace(Attacker.Setup.AscendedStrike, Timing, Settings.bAutoStrike);
		DialHitsLanded = 0;
		Phase = EBattlePhase::AscendedStrike;
		Emit(EBattleEventType::AscendedStrikeBegan, Active, TargetIndex, Attacker.Setup.AscendedStrike.MaxPresses);
		return ECommandResult::Ok;
	}

	int32 CounterBeat = INDEX_NONE;
	if (FBattleEnemyBrain::RollCounter(Combatants[TargetIndex].Setup.Behavior, Stream))
	{
		CounterBeat = FBattleEnemyBrain::ChooseCounterBeat(Attacker.Setup.ChainStrike.Beats.Num(), Stream);
	}
	ChainRun.Emplace(Attacker.Setup.ChainStrike, Timing, Settings.bAutoStrike, CounterBeat);
	bCounterPending = false;
	Phase = EBattlePhase::ChainStrike;
	Emit(EBattleEventType::ChainStrikeBegan, Active, TargetIndex, Attacker.Setup.ChainStrike.Beats.Num());
	if (CounterBeat != INDEX_NONE)
	{
		FBattleEvent& Scheduled = Emit(EBattleEventType::CounterBeatScheduled, TargetIndex, Active);
		Scheduled.Index = CounterBeat;
	}
	return ECommandResult::Ok;
}

ECommandResult FBattleSimulation::Ascend()
{
	if (Phase != EBattlePhase::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}
	FCombatantState& Hero = Combatants[Active];
	if (Hero.IsAscended())
	{
		return ECommandResult::AlreadyAscended;
	}
	if (Hero.Spirit < BattleRules::MaxSpirit)
	{
		return ECommandResult::SpiritNotFull;
	}

	Hero.Spirit = 0;
	Emit(EBattleEventType::SpiritChanged, Active, INDEX_NONE, 0);
	Hero.AscendedTurnsRemaining = BattleRules::AscensionTurns;
	Emit(EBattleEventType::Ascended, Active, INDEX_NONE, BattleRules::AscensionTurns);

	EndPartyTurn(false); // the transformation turn does not count toward the Ascended turns
	return ECommandResult::Ok;
}

ECommandResult FBattleSimulation::StrikePress(double Time)
{
	if (Phase == EBattlePhase::ChainStrike)
	{
		const TOptional<FBeatJudgement> Judgement = ChainRun->Press(Time);
		if (Judgement.IsSet())
		{
			ProcessChainJudgements({ Judgement.GetValue() });
		}
		if (ChainRun->IsFinished())
		{
			FinishChainStrike();
		}
		return ECommandResult::Ok;
	}
	if (Phase == EBattlePhase::AscendedStrike)
	{
		const TOptional<FDialJudgement> Judgement = DialRun->Press(Time);
		if (Judgement.IsSet())
		{
			ProcessDialJudgements({ Judgement.GetValue() });
		}
		if (DialRun->IsFinished() || !Combatants[StrikeTarget].IsAlive())
		{
			FinishAscendedStrike();
		}
		return ECommandResult::Ok;
	}
	return ECommandResult::WrongPhase;
}

ECommandResult FBattleSimulation::AdvanceTime(double Time)
{
	if (Phase == EBattlePhase::ChainStrike)
	{
		ProcessChainJudgements(ChainRun->Tick(Time));
		if (ChainRun->IsFinished())
		{
			FinishChainStrike();
		}
		return ECommandResult::Ok;
	}
	if (Phase == EBattlePhase::AscendedStrike)
	{
		ProcessDialJudgements(DialRun->Tick(Time));
		if (DialRun->IsFinished() || !Combatants[StrikeTarget].IsAlive())
		{
			FinishAscendedStrike();
		}
		return ECommandResult::Ok;
	}
	return ECommandResult::WrongPhase;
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
	if (Restored > 0)
	{
		Emit(EBattleEventType::Healed, Active, Active, Restored);
	}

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
		if (Victim.BuffTurnsRemaining > 0)
		{
			Victim.BuffTurnsRemaining = 0;
			Emit(EBattleEventType::EnemyBuffEnded, Target);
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

	if (Action == EEnemyAction::Buff)
	{
		FBattleEvent& Chosen = Emit(EBattleEventType::EnemyActionChosen, EnemyIndex, INDEX_NONE);
		Chosen.Index = static_cast<int32>(Action);
		Enemy.BuffTurnsRemaining = BattleRules::EnemyBuffTurns;
		Emit(EBattleEventType::EnemyBuffed, EnemyIndex, INDEX_NONE, BattleRules::EnemyBuffTurns);
		return;
	}

	const int32 Target = FBattleEnemyBrain::ChooseTarget(LivingIndices(EBattleSide::Party), Stream);
	FBattleEvent& Chosen = Emit(EBattleEventType::EnemyActionChosen, EnemyIndex, Target);
	Chosen.Index = static_cast<int32>(Action);
	if (Target != INDEX_NONE)
	{
		ApplyDamage(EnemyIndex, Target, ComputeDamage(EnemyIndex, Target, FBattleEnemyBrain::MoveMultiplier(Action), 1.0f));
	}
	if (Enemy.BuffTurnsRemaining > 0)
	{
		--Enemy.BuffTurnsRemaining;
		if (Enemy.BuffTurnsRemaining == 0)
		{
			Emit(EBattleEventType::EnemyBuffEnded, EnemyIndex);
		}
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

void FBattleSimulation::AddSpirit(int32 Index, int32 Amount)
{
	FCombatantState& Hero = Combatants[Index];
	if (Amount <= 0 || Hero.IsAscended())
	{
		return;
	}
	const int32 NewSpirit = FMath::Min(BattleRules::MaxSpirit, Hero.Spirit + Amount);
	if (NewSpirit != Hero.Spirit)
	{
		Hero.Spirit = NewSpirit;
		Emit(EBattleEventType::SpiritChanged, Index, INDEX_NONE, NewSpirit);
	}
}

void FBattleSimulation::ProcessChainJudgements(const TArray<FBeatJudgement>& Judgements)
{
	for (const FBeatJudgement& Judgement : Judgements)
	{
		FBattleEvent& Judged = Emit(EBattleEventType::BeatJudged, Active, StrikeTarget);
		Judged.BeatResult = Judgement.Result;
		Judged.bFlag = Judgement.bCounterBeat;
		Judged.Index = Judgement.BeatIndex;

		if (Judgement.Result == EBeatResult::Miss)
		{
			bCounterPending = Judgement.bCounterBeat;
			continue;
		}

		const FCombatantState& Attacker = Combatants[Active];
		const FBeatDefinition& Beat = Attacker.Setup.ChainStrike.Beats[Judgement.BeatIndex];
		const int32 Level = FBattleMastery::LevelForCompletions(Attacker.ChainStrikeCompletions);
		const float MoveMultiplier = Beat.DamageMultiplier * (1.0f + FBattleMastery::BonusForLevel(Level));
		const float QualityMultiplier = (Judgement.Result == EBeatResult::Perfect)
			? BattleRules::PerfectQualityMultiplier
			: BattleRules::GoodQualityMultiplier;

		if (Combatants[StrikeTarget].IsAlive())
		{
			ApplyDamage(Active, StrikeTarget, ComputeDamage(Active, StrikeTarget, MoveMultiplier, QualityMultiplier));
		}
		AddSpirit(Active, FBattleMastery::SpiritForBeat(Beat.SpiritGain, Judgement.Result, Level));
	}
}

void FBattleSimulation::FinishChainStrike()
{
	const bool bComplete = ChainRun->IsComplete();
	const int32 Landed = ChainRun->NumLanded();

	if (bCounterPending && Combatants[StrikeTarget].IsAlive() && Combatants[Active].IsAlive())
	{
		ApplyDamage(StrikeTarget, Active,
			ComputeDamage(StrikeTarget, Active, BattleRules::EnemyBasicMultiplier, BattleRules::GoodQualityMultiplier));
	}

	FBattleEvent& Ended = Emit(EBattleEventType::ChainStrikeEnded, Active, StrikeTarget, Landed);
	Ended.bFlag = bComplete;

	if (bComplete)
	{
		FCombatantState& Attacker = Combatants[Active];
		const int32 OldLevel = FBattleMastery::LevelForCompletions(Attacker.ChainStrikeCompletions);
		++Attacker.ChainStrikeCompletions;
		const int32 NewLevel = FBattleMastery::LevelForCompletions(Attacker.ChainStrikeCompletions);
		if (NewLevel > OldLevel)
		{
			Emit(EBattleEventType::MasteryLevelUp, Active, INDEX_NONE, NewLevel);
		}
	}

	ChainRun.Reset();
	bCounterPending = false;
	StrikeTarget = INDEX_NONE;
	EndPartyTurn(true);
}

void FBattleSimulation::ProcessDialJudgements(const TArray<FDialJudgement>& Judgements)
{
	for (const FDialJudgement& Judgement : Judgements)
	{
		FBattleEvent& Judged = Emit(EBattleEventType::DialJudged, Active, StrikeTarget);
		Judged.bFlag = Judgement.bHit;
		Judged.Index = Judgement.PressIndex;

		if (Judgement.bHit && Combatants[StrikeTarget].IsAlive())
		{
			++DialHitsLanded;
			const float MoveMultiplier = Combatants[Active].Setup.AscendedStrike.MoveMultiplier;
			ApplyDamage(Active, StrikeTarget, ComputeDamage(Active, StrikeTarget, MoveMultiplier, BattleRules::GoodQualityMultiplier));
			if (!Combatants[StrikeTarget].IsAlive())
			{
				break;
			}
		}
	}
}

void FBattleSimulation::FinishAscendedStrike()
{
	Emit(EBattleEventType::AscendedStrikeEnded, Active, StrikeTarget, DialHitsLanded);
	DialRun.Reset();
	DialHitsLanded = 0;
	StrikeTarget = INDEX_NONE;
	EndPartyTurn(true);
}
