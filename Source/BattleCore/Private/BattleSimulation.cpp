#include "BattleSimulation.h"
#include "BattleElements.h"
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
	ItemCatalog = Setup.ItemCatalog;
	Inventory = Setup.Inventory;
	Stream.Initialize(Settings.Seed);
	Active = INDEX_NONE;
	StrikeTarget = INDEX_NONE;
	bCounterPending = false;
	DialHitsLanded = 0;

	for (const FCombatantSetup& CombatantSetup : Setup.Combatants)
	{
		FCombatantState& State = Combatants.AddDefaulted_GetRef();
		State.Setup = CombatantSetup;
		State.HP = (CombatantSetup.Side == EBattleSide::Party && CombatantSetup.InitialHP != INDEX_NONE)
			? CombatantSetup.InitialHP
			: CombatantSetup.Stats.MaxHP;
		State.MP = (CombatantSetup.Side == EBattleSide::Party)
			? (CombatantSetup.InitialMP != INDEX_NONE ? CombatantSetup.InitialMP : CombatantSetup.Stats.MaxMP)
			: 0;
		State.Spirit = (CombatantSetup.Side == EBattleSide::Party) ? CombatantSetup.InitialSpirit : 0;
		State.ChainStrikeCompletions = CombatantSetup.ChainStrikeCompletions;
		State.ActiveStatuses.Reset();
		Timeline.AddCombatant(EffectiveSpeed(Combatants.Num() - 1), CombatantSetup.Side == EBattleSide::Party);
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

const FBattleItemSpec* FBattleSimulation::FindItemSpec(FName InItemId) const
{
	const int32 Index = FindItemCatalogIndex(InItemId);
	return (Index != INDEX_NONE) ? &ItemCatalog[Index] : nullptr;
}

int32 FBattleSimulation::FindItemCatalogIndex(FName InItemId) const
{
	if (InItemId.IsNone())
	{
		return INDEX_NONE;
	}
	for (int32 Index = 0; Index < ItemCatalog.Num(); ++Index)
	{
		if (ItemCatalog[Index].Id == InItemId)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool FBattleSimulation::CanUseItemOnTarget(int32 InSlotIndex, int32 InTargetIndex) const
{
	if (!Inventory.IsValidIndex(InSlotIndex) || Inventory[InSlotIndex].Quantity <= 0)
	{
		return false;
	}
	const FBattleItemSpec* Spec = FindItemSpec(Inventory[InSlotIndex].ItemId);
	if (!Spec)
	{
		return false;
	}

	if (Spec->Effect == EBattleItemEffect::PartyHealHP)
	{
		if (InTargetIndex != INDEX_NONE
			&& (!Combatants.IsValidIndex(InTargetIndex) || Combatants[InTargetIndex].Setup.Side != EBattleSide::Party))
		{
			return false;
		}
		for (const FCombatantState& Ally : Combatants)
		{
			if (Ally.Setup.Side == EBattleSide::Party && Ally.IsAlive() && Ally.HP < Ally.Setup.Stats.MaxHP)
			{
				return true;
			}
		}
		return false;
	}

	if (!Combatants.IsValidIndex(InTargetIndex) || Combatants[InTargetIndex].Setup.Side != EBattleSide::Party)
	{
		return false;
	}
	const FCombatantState& Target = Combatants[InTargetIndex];
	switch (Spec->Effect)
	{
	case EBattleItemEffect::HealHP:
		return Target.IsAlive() && Target.HP < Target.Setup.Stats.MaxHP;
	case EBattleItemEffect::RestoreSpirit:
		return Target.IsAlive() && !Target.IsAscended() && Target.Spirit < BattleRules::MaxSpirit;
	case EBattleItemEffect::ReviveAlly:
		return !Target.IsAlive();
	case EBattleItemEffect::RestoreMP:
		return Target.IsAlive() && Target.Setup.Stats.MaxMP > 0 && Target.MP < Target.Setup.Stats.MaxMP;
	case EBattleItemEffect::PartyHealHP:
		return false;
	}
	return false;
}

bool FBattleSimulation::HasAnyUsableItem() const
{
	for (int32 SlotIdx = 0; SlotIdx < Inventory.Num(); ++SlotIdx)
	{
		const FBattleInventorySlot& Slot = Inventory[SlotIdx];
		if (Slot.Quantity <= 0)
		{
			continue;
		}
		const FBattleItemSpec* Spec = FindItemSpec(Slot.ItemId);
		if (!Spec)
		{
			continue;
		}
		if (Spec->Effect == EBattleItemEffect::PartyHealHP)
		{
			if (CanUseItemOnTarget(SlotIdx, INDEX_NONE))
			{
				return true;
			}
			continue;
		}
		for (int32 TargetIdx = 0; TargetIdx < Combatants.Num(); ++TargetIdx)
		{
			if (CanUseItemOnTarget(SlotIdx, TargetIdx))
			{
				return true;
			}
		}
	}
	return false;
}

bool FBattleSimulation::CanCastSpell(int32 InSpellIndex, int32 InTargetIndex) const
{
	if (Phase != EBattlePhase::AwaitingCommand || !Combatants.IsValidIndex(Active))
	{
		return false;
	}
	const FCombatantState& Hero = Combatants[Active];
	if (Hero.Setup.Side != EBattleSide::Party || !Hero.IsAlive() || !Hero.IsAscended())
	{
		return false;
	}
	if (!Hero.Setup.Spells.IsValidIndex(InSpellIndex))
	{
		return false;
	}
	const FBattleSpellSpec& Spell = Hero.Setup.Spells[InSpellIndex];
	if (Hero.MP < Spell.MPCost)
	{
		return false;
	}

	switch (Spell.Target)
	{
	case EBattleSpellTarget::SingleEnemy:
		if (InTargetIndex == INDEX_NONE)
		{
			return !LivingIndices(EBattleSide::Enemy).IsEmpty();
		}
		return Combatants.IsValidIndex(InTargetIndex)
			&& Combatants[InTargetIndex].Setup.Side == EBattleSide::Enemy
			&& Combatants[InTargetIndex].IsAlive();
	case EBattleSpellTarget::AllEnemies:
		if (InTargetIndex != INDEX_NONE
			&& (!Combatants.IsValidIndex(InTargetIndex)
				|| Combatants[InTargetIndex].Setup.Side != EBattleSide::Enemy
				|| !Combatants[InTargetIndex].IsAlive()))
		{
			return false;
		}
		return !LivingIndices(EBattleSide::Enemy).IsEmpty();
	case EBattleSpellTarget::SingleAlly:
		if (InTargetIndex == INDEX_NONE)
		{
			return !LivingIndices(EBattleSide::Party).IsEmpty();
		}
		return Combatants.IsValidIndex(InTargetIndex)
			&& Combatants[InTargetIndex].Setup.Side == EBattleSide::Party
			&& Combatants[InTargetIndex].IsAlive();
	case EBattleSpellTarget::AllAllies:
		if (InTargetIndex != INDEX_NONE
			&& (!Combatants.IsValidIndex(InTargetIndex)
				|| Combatants[InTargetIndex].Setup.Side != EBattleSide::Party
				|| !Combatants[InTargetIndex].IsAlive()))
		{
			return false;
		}
		return !LivingIndices(EBattleSide::Party).IsEmpty();
	}
	return false;
}

bool FBattleSimulation::HasAnyCastableSpell() const
{
	if (Phase != EBattlePhase::AwaitingCommand || !Combatants.IsValidIndex(Active))
	{
		return false;
	}
	const FCombatantState& Hero = Combatants[Active];
	if (Hero.Setup.Side != EBattleSide::Party || !Hero.IsAlive() || !Hero.IsAscended())
	{
		return false;
	}
	for (int32 SpellIdx = 0; SpellIdx < Hero.Setup.Spells.Num(); ++SpellIdx)
	{
		if (CanCastSpell(SpellIdx, INDEX_NONE))
		{
			return true;
		}
	}
	return false;
}

int32 FBattleSimulation::EffectiveSpeed(int32 Index) const
{
	check(Combatants.IsValidIndex(Index));
	const FCombatantState& Combatant = Combatants[Index];
	int32 BaseSpeed = Combatant.Setup.Stats.Speed;
	if (Combatant.Setup.IsBoss() && Combatant.Setup.BossPhases.IsValidIndex(Combatant.BossPhaseIndex))
	{
		BaseSpeed += Combatant.Setup.BossPhases[Combatant.BossPhaseIndex].BonusSpeed;
	}
	if (Combatant.HasStatus(EBattleStatus::Haste))
	{
		return FMath::Max(1, FMath::RoundToInt(static_cast<float>(BaseSpeed) * BattleRules::HasteSpeedMultiplier));
	}
	return FMath::Max(1, BaseSpeed);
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
	CandidateSetup.ItemCatalog = ItemCatalog;
	CandidateSetup.Inventory = Inventory;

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
	if (FBattleEnemyBrain::RollCounter(Combatants[TargetIndex].GetActiveBehavior(), Stream))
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

ECommandResult FBattleSimulation::UseItem(int32 InSlotIndex, int32 InTargetIndex)
{
	if (Phase != EBattlePhase::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}
	if (!Inventory.IsValidIndex(InSlotIndex) || Inventory[InSlotIndex].Quantity <= 0)
	{
		return ECommandResult::InvalidItem;
	}
	const int32 CatalogIdx = FindItemCatalogIndex(Inventory[InSlotIndex].ItemId);
	if (CatalogIdx == INDEX_NONE)
	{
		return ECommandResult::InvalidItem;
	}
	if (!CanUseItemOnTarget(InSlotIndex, InTargetIndex))
	{
		return ECommandResult::InvalidTarget;
	}

	const FBattleItemSpec Spec = ItemCatalog[CatalogIdx];
	--Inventory[InSlotIndex].Quantity;
	if (Inventory[InSlotIndex].Quantity <= 0)
	{
		Inventory.RemoveAt(InSlotIndex);
	}

	const int32 EventTarget = (Spec.Effect == EBattleItemEffect::PartyHealHP) ? INDEX_NONE : InTargetIndex;
	FBattleEvent& UsedEvent = Emit(EBattleEventType::ItemUsed, Active, EventTarget);
	UsedEvent.Index = CatalogIdx;

	switch (Spec.Effect)
	{
	case EBattleItemEffect::HealHP:
	{
		FCombatantState& TargetState = Combatants[InTargetIndex];
		const int32 Restored = FMath::Min(Spec.Potency, TargetState.Setup.Stats.MaxHP - TargetState.HP);
		TargetState.HP += Restored;
		if (Restored > 0)
		{
			Emit(EBattleEventType::Healed, Active, InTargetIndex, Restored);
		}
		break;
	}
	case EBattleItemEffect::RestoreSpirit:
		AddSpirit(InTargetIndex, Spec.Potency);
		break;
	case EBattleItemEffect::ReviveAlly:
	{
		FCombatantState& TargetState = Combatants[InTargetIndex];
		const int32 Restored = FMath::Clamp(
			FMath::RoundToInt(static_cast<float>(TargetState.Setup.Stats.MaxHP) * (static_cast<float>(Spec.Potency) / 100.0f)),
			1,
			TargetState.Setup.Stats.MaxHP);
		TargetState.HP = Restored;
		TargetState.bDefending = false;
		Timeline.SetAlive(InTargetIndex, true);
		Emit(EBattleEventType::Revived, Active, InTargetIndex, Restored);
		break;
	}
	case EBattleItemEffect::PartyHealHP:
		for (int32 Idx = 0; Idx < Combatants.Num(); ++Idx)
		{
			FCombatantState& Ally = Combatants[Idx];
			if (Ally.Setup.Side == EBattleSide::Party && Ally.IsAlive() && Ally.HP < Ally.Setup.Stats.MaxHP)
			{
				const int32 Restored = FMath::Min(Spec.Potency, Ally.Setup.Stats.MaxHP - Ally.HP);
				Ally.HP += Restored;
				if (Restored > 0)
				{
					Emit(EBattleEventType::Healed, Active, Idx, Restored);
				}
			}
		}
		break;
	case EBattleItemEffect::RestoreMP:
	{
		FCombatantState& TargetState = Combatants[InTargetIndex];
		const int32 Restored = FMath::Min(Spec.Potency, TargetState.Setup.Stats.MaxMP - TargetState.MP);
		TargetState.MP += Restored;
		if (Restored > 0)
		{
			Emit(EBattleEventType::MPChanged, InTargetIndex, INDEX_NONE, TargetState.MP);
		}
		break;
	}
	}

	EndPartyTurn(true);
	return ECommandResult::Ok;
}

ECommandResult FBattleSimulation::CastSpell(int32 InSpellIndex, int32 InTargetIndex)
{
	if (Phase != EBattlePhase::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}
	FCombatantState& Hero = Combatants[Active];
	if (!Hero.IsAscended())
	{
		return ECommandResult::NotAscended;
	}
	if (!Hero.Setup.Spells.IsValidIndex(InSpellIndex))
	{
		return ECommandResult::InvalidSpell;
	}
	const FBattleSpellSpec Spell = Hero.Setup.Spells[InSpellIndex];
	if (Hero.MP < Spell.MPCost)
	{
		return ECommandResult::InsufficientMP;
	}

	TArray<int32> Targets;
	int32 EventTarget = INDEX_NONE;
	switch (Spell.Target)
	{
	case EBattleSpellTarget::SingleEnemy:
		if (!Combatants.IsValidIndex(InTargetIndex)
			|| Combatants[InTargetIndex].Setup.Side != EBattleSide::Enemy
			|| !Combatants[InTargetIndex].IsAlive())
		{
			return ECommandResult::InvalidTarget;
		}
		Targets.Add(InTargetIndex);
		EventTarget = InTargetIndex;
		break;
	case EBattleSpellTarget::AllEnemies:
		if (InTargetIndex != INDEX_NONE
			&& (!Combatants.IsValidIndex(InTargetIndex)
				|| Combatants[InTargetIndex].Setup.Side != EBattleSide::Enemy
				|| !Combatants[InTargetIndex].IsAlive()))
		{
			return ECommandResult::InvalidTarget;
		}
		Targets = LivingIndices(EBattleSide::Enemy);
		if (Targets.IsEmpty())
		{
			return ECommandResult::InvalidTarget;
		}
		break;
	case EBattleSpellTarget::SingleAlly:
		if (!Combatants.IsValidIndex(InTargetIndex)
			|| Combatants[InTargetIndex].Setup.Side != EBattleSide::Party
			|| !Combatants[InTargetIndex].IsAlive())
		{
			return ECommandResult::InvalidTarget;
		}
		Targets.Add(InTargetIndex);
		EventTarget = InTargetIndex;
		break;
	case EBattleSpellTarget::AllAllies:
		if (InTargetIndex != INDEX_NONE
			&& (!Combatants.IsValidIndex(InTargetIndex)
				|| Combatants[InTargetIndex].Setup.Side != EBattleSide::Party
				|| !Combatants[InTargetIndex].IsAlive()))
		{
			return ECommandResult::InvalidTarget;
		}
		Targets = LivingIndices(EBattleSide::Party);
		if (Targets.IsEmpty())
		{
			return ECommandResult::InvalidTarget;
		}
		break;
	}

	Hero.MP -= Spell.MPCost;
	Emit(EBattleEventType::MPChanged, Active, INDEX_NONE, Hero.MP);

	FBattleEvent& CastEvent = Emit(EBattleEventType::SpellCast, Active, EventTarget, Spell.MPCost);
	CastEvent.Index = InSpellIndex;
	CastEvent.Element = Spell.Element;

	for (const int32 TargetIdx : Targets)
	{
		if (!Combatants[TargetIdx].IsAlive())
		{
			continue;
		}
		if (Spell.DamageMultiplier > 0.0f)
		{
			EAffinityResult Affinity = EAffinityResult::Neutral;
			const int32 Damage = ComputeDamage(
				Active,
				TargetIdx,
				Spell.DamageMultiplier * Hero.Setup.Passives.SpellPowerMultiplier,
				BattleRules::GoodQualityMultiplier,
				Spell.Element,
				&Affinity);
			ApplyDamage(Active, TargetIdx, Damage, Spell.Element, Affinity);
		}
		if (Spell.HealAmount > 0 && Combatants[TargetIdx].IsAlive())
		{
			FCombatantState& Recipient = Combatants[TargetIdx];
			const int32 ScaledHeal = FMath::Max(
				1,
				FMath::RoundToInt(static_cast<float>(Spell.HealAmount) * Hero.Setup.Passives.SpellPowerMultiplier));
			const int32 Restored = FMath::Min(ScaledHeal, Recipient.Setup.Stats.MaxHP - Recipient.HP);
			Recipient.HP += Restored;
			if (Restored > 0)
			{
				Emit(EBattleEventType::Healed, Active, TargetIdx, Restored);
			}
		}
		if (Spell.InflictStatus != EBattleStatus::None && Combatants[TargetIdx].IsAlive())
		{
			ApplyStatus(Active, TargetIdx, Spell.InflictStatus, Spell.StatusTurns);
		}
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
	int32 BaseAttack = Combatant.Setup.Stats.Attack;
	if (Combatant.Setup.IsBoss() && Combatant.Setup.BossPhases.IsValidIndex(Combatant.BossPhaseIndex))
	{
		BaseAttack += Combatant.Setup.BossPhases[Combatant.BossPhaseIndex].BonusAttack;
	}
	float Value = static_cast<float>(BaseAttack);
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
	if (Combatant.HasStatus(EBattleStatus::Sunder))
	{
		Value *= BattleRules::SunderDefenseMultiplier;
	}
	return FMath::RoundToInt(Value);
}

int32 FBattleSimulation::ComputeDamage(
	int32 Source,
	int32 Target,
	float MoveMultiplier,
	float QualityMultiplier,
	EBattleElement AttackElement,
	EAffinityResult* OutAffinity)
{
	const EAffinityResult Affinity = FBattleElements::EvaluateAffinity(AttackElement, Combatants[Target].GetActiveElement());
	if (OutAffinity)
	{
		*OutAffinity = Affinity;
	}
	int32 BaseDamage = FBattleDamage::Compute(
		EffectiveAttack(Source),
		EffectiveDefense(Target),
		MoveMultiplier,
		QualityMultiplier,
		FBattleDamage::RollVariance(Stream));
	if (AttackElement != EBattleElement::None)
	{
		BaseDamage = FMath::Max(1, FMath::RoundToInt(static_cast<float>(BaseDamage) * FBattleElements::AffinityMultiplier(Affinity)));
	}
	return BaseDamage;
}

void FBattleSimulation::ApplyDamage(
	int32 Source,
	int32 Target,
	int32 Amount,
	EBattleElement Element,
	EAffinityResult Affinity)
{
	FCombatantState& Victim = Combatants[Target];
	if (!Victim.IsAlive())
	{
		return;
	}

	int32 FinalAmount = Amount;
	if (Victim.bDefending)
	{
		FinalAmount = FMath::Max(1, FMath::RoundToInt(static_cast<float>(FinalAmount) * BattleRules::DefendDamageMultiplier));
	}
	if (Victim.HasStatus(EBattleStatus::Barrier))
	{
		FinalAmount = FMath::Max(1, FMath::RoundToInt(static_cast<float>(FinalAmount) * BattleRules::BarrierDamageMultiplier));
	}
	if (Element != EBattleElement::None && Victim.Setup.Passives.HasElementWard(Element))
	{
		FinalAmount = FMath::Max(1, FMath::RoundToInt(static_cast<float>(FinalAmount) * BattleRules::ElementWardDamageMultiplier));
	}
	Victim.HP = FMath::Max(0, Victim.HP - FinalAmount);
	FBattleEvent& DamageEvent = Emit(EBattleEventType::DamageDealt, Source, Target, FinalAmount);
	DamageEvent.Element = Element;
	DamageEvent.Affinity = Affinity;

	if (!Victim.IsAlive())
	{
		Victim.bJudgmentCharged = false;
		Victim.JudgmentCooldownTurns = 0;
		Timeline.SetAlive(Target, false);
		Victim.ActiveStatuses.Reset();
		Timeline.SetSpeed(Target, EffectiveSpeed(Target));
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
	else if (Victim.Setup.IsBoss())
	{
		EvaluateBossPhaseShift(Target);
	}
}

void FBattleSimulation::EvaluateBossPhaseShift(int32 TargetIndex)
{
	if (!Combatants.IsValidIndex(TargetIndex))
	{
		return;
	}
	FCombatantState& Victim = Combatants[TargetIndex];
	if (!Victim.IsAlive() || !Victim.Setup.IsBoss() || Victim.Setup.Stats.MaxHP <= 0)
	{
		return;
	}

	const float HPRatio = static_cast<float>(Victim.HP) / static_cast<float>(Victim.Setup.Stats.MaxHP);
	int32 TargetPhase = Victim.BossPhaseIndex;
	for (int32 Idx = Victim.BossPhaseIndex + 1; Idx < Victim.Setup.BossPhases.Num(); ++Idx)
	{
		if (HPRatio <= Victim.Setup.BossPhases[Idx].MaxHPPercentThreshold + 1e-6f)
		{
			TargetPhase = Idx;
		}
	}
	if (TargetPhase == Victim.BossPhaseIndex)
	{
		return;
	}

	Victim.BossPhaseIndex = TargetPhase;

	for (int32 StatusIdx = Victim.ActiveStatuses.Num() - 1; StatusIdx >= 0; --StatusIdx)
	{
		const EBattleStatus StatusType = Victim.ActiveStatuses[StatusIdx].Type;
		if (StatusType == EBattleStatus::Burn || StatusType == EBattleStatus::Sunder)
		{
			Victim.ActiveStatuses.RemoveAt(StatusIdx);
			FBattleEvent& Expired = Emit(EBattleEventType::StatusExpired, TargetIndex, TargetIndex, 0);
			Expired.Index = static_cast<int32>(StatusType);
		}
	}

	Victim.bJudgmentCharged = false;
	Timeline.SetSpeed(TargetIndex, EffectiveSpeed(TargetIndex));

	FBattleEvent& ShiftEvent = Emit(EBattleEventType::BossPhaseShifted, TargetIndex, TargetIndex, Victim.BossPhaseIndex + 1);
	ShiftEvent.Index = Victim.BossPhaseIndex;
	ShiftEvent.Element = Victim.GetActiveElement();
}

void FBattleSimulation::ApplyStatus(int32 SourceIndex, int32 TargetIndex, EBattleStatus InStatus, int32 InTurns)
{
	if (InStatus == EBattleStatus::None || InTurns <= 0 || !Combatants.IsValidIndex(TargetIndex))
	{
		return;
	}
	FCombatantState& Target = Combatants[TargetIndex];
	if (!Target.IsAlive())
	{
		return;
	}
	if (Target.Setup.Passives.IsImmuneToStatus(InStatus))
	{
		FBattleEvent& Resisted = Emit(EBattleEventType::StatusResisted, SourceIndex, TargetIndex, 0);
		Resisted.Index = static_cast<int32>(InStatus);
		return;
	}

	const bool bSkipNext = (TargetIndex == Active);
	FActiveStatus* Existing = Target.ActiveStatuses.FindByPredicate(
		[InStatus](const FActiveStatus& Entry) { return Entry.Type == InStatus; });
	if (Existing)
	{
		Existing->TurnsRemaining = FMath::Max(Existing->TurnsRemaining, InTurns);
		Existing->bSkipNextEndTick = bSkipNext;
	}
	else
	{
		FActiveStatus NewStatus;
		NewStatus.Type = InStatus;
		NewStatus.TurnsRemaining = InTurns;
		NewStatus.bSkipNextEndTick = bSkipNext;
		Target.ActiveStatuses.Add(NewStatus);
	}

	if (InStatus == EBattleStatus::Haste)
	{
		Timeline.SetSpeed(TargetIndex, EffectiveSpeed(TargetIndex));
	}

	FBattleEvent& Applied = Emit(EBattleEventType::StatusApplied, SourceIndex, TargetIndex, InTurns);
	Applied.Index = static_cast<int32>(InStatus);
}

void FBattleSimulation::TickCombatantStatuses(int32 CombatantIndex)
{
	if (!Combatants.IsValidIndex(CombatantIndex))
	{
		return;
	}
	TArray<FActiveStatus>& Statuses = Combatants[CombatantIndex].ActiveStatuses;
	for (int32 Idx = Statuses.Num() - 1; Idx >= 0; --Idx)
	{
		FActiveStatus& Entry = Statuses[Idx];
		if (Entry.bSkipNextEndTick)
		{
			Entry.bSkipNextEndTick = false;
			continue;
		}
		--Entry.TurnsRemaining;
		if (Entry.TurnsRemaining <= 0)
		{
			const EBattleStatus RemovedType = Entry.Type;
			Statuses.RemoveAt(Idx);
			FBattleEvent& Expired = Emit(EBattleEventType::StatusExpired, CombatantIndex, CombatantIndex, 0);
			Expired.Index = static_cast<int32>(RemovedType);
			if (RemovedType == EBattleStatus::Haste)
			{
				Timeline.SetSpeed(CombatantIndex, EffectiveSpeed(CombatantIndex));
			}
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
		}
		if (Current.HasStatus(EBattleStatus::Burn))
		{
			const int32 RawBurn = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Current.Setup.Stats.MaxHP) * BattleRules::BurnMaxHPFraction));
			const EAffinityResult BurnAffinity = FBattleElements::EvaluateAffinity(EBattleElement::Ember, Current.GetActiveElement());
			const int32 BurnAmt = FMath::Max(1, FMath::RoundToInt(static_cast<float>(RawBurn) * FBattleElements::AffinityMultiplier(BurnAffinity)));
			FBattleEvent& TickEvent = Emit(EBattleEventType::StatusTicked, Active, Active, BurnAmt);
			TickEvent.Index = static_cast<int32>(EBattleStatus::Burn);
			TickEvent.Element = EBattleElement::Ember;
			TickEvent.Affinity = BurnAffinity;
			ApplyDamage(Active, Active, BurnAmt, EBattleElement::Ember, BurnAffinity);
			if (!Current.IsAlive())
			{
				CheckBattleEnd();
				continue;
			}
		}

		if (Current.Setup.Side == EBattleSide::Party)
		{
			Phase = EBattlePhase::AwaitingCommand;
			return;
		}
		RunEnemyTurn(Active);
	}
}

void FBattleSimulation::RunEnemyTurn(int32 EnemyIndex)
{
	FCombatantState& Enemy = Combatants[EnemyIndex];

	if (Enemy.bJudgmentCharged)
	{
		Enemy.bJudgmentCharged = false;
		Enemy.JudgmentCooldownTurns = FMath::Max(0, Enemy.Setup.BossJudgment.CooldownTurns);
		const EBattleElement JudgmentElement = Enemy.GetActiveElement();
		const EBattleStatus JudgmentStatus = Enemy.GetActiveStrongAttackStatus();

		FBattleEvent& Unleashed = Emit(EBattleEventType::BossJudgmentUnleashed, EnemyIndex, INDEX_NONE, 0);
		Unleashed.Element = JudgmentElement;

		const TArray<int32> LivingParty = LivingIndices(EBattleSide::Party);
		for (const int32 AllyIdx : LivingParty)
		{
			if (!Combatants[AllyIdx].IsAlive())
			{
				continue;
			}
			EAffinityResult Affinity = EAffinityResult::Neutral;
			const int32 Damage = ComputeDamage(
				EnemyIndex,
				AllyIdx,
				Enemy.Setup.BossJudgment.DamageMultiplier,
				1.0f,
				JudgmentElement,
				&Affinity);
			ApplyDamage(EnemyIndex, AllyIdx, Damage, JudgmentElement, Affinity);
			if (Combatants[AllyIdx].IsAlive() && JudgmentStatus != EBattleStatus::None)
			{
				ApplyStatus(EnemyIndex, AllyIdx, JudgmentStatus, BattleRules::DefaultStatusTurns);
			}
		}

		if (Enemy.BuffTurnsRemaining > 0)
		{
			--Enemy.BuffTurnsRemaining;
			if (Enemy.BuffTurnsRemaining == 0)
			{
				Emit(EBattleEventType::EnemyBuffEnded, EnemyIndex);
			}
		}
		TickCombatantStatuses(EnemyIndex);
		CheckBattleEnd();
		return;
	}

	if (Enemy.JudgmentCooldownTurns > 0)
	{
		--Enemy.JudgmentCooldownTurns;
	}

	const float EffectiveJudgmentWeight = (Enemy.Setup.IsBoss()
		&& Enemy.JudgmentCooldownTurns == 0
		&& Enemy.Setup.BossPhases.IsValidIndex(Enemy.BossPhaseIndex))
		? Enemy.Setup.BossPhases[Enemy.BossPhaseIndex].JudgmentWeight
		: 0.0f;

	const EEnemyAction Action = FBattleEnemyBrain::ChooseAction(Enemy.GetActiveBehavior(), Stream, EffectiveJudgmentWeight);

	if (Action == EEnemyAction::JudgmentWindup)
	{
		FBattleEvent& Chosen = Emit(EBattleEventType::EnemyActionChosen, EnemyIndex, INDEX_NONE);
		Chosen.Index = static_cast<int32>(Action);
		Enemy.bJudgmentCharged = true;
		FBattleEvent& Windup = Emit(EBattleEventType::BossJudgmentWindup, EnemyIndex, INDEX_NONE, 0);
		Windup.Element = Enemy.GetActiveElement();
		if (Enemy.BuffTurnsRemaining > 0)
		{
			--Enemy.BuffTurnsRemaining;
			if (Enemy.BuffTurnsRemaining == 0)
			{
				Emit(EBattleEventType::EnemyBuffEnded, EnemyIndex);
			}
		}
		TickCombatantStatuses(EnemyIndex);
		return;
	}

	if (Action == EEnemyAction::Buff)
	{
		FBattleEvent& Chosen = Emit(EBattleEventType::EnemyActionChosen, EnemyIndex, INDEX_NONE);
		Chosen.Index = static_cast<int32>(Action);
		Enemy.BuffTurnsRemaining = BattleRules::EnemyBuffTurns;
		Emit(EBattleEventType::EnemyBuffed, EnemyIndex, INDEX_NONE, BattleRules::EnemyBuffTurns);
		TickCombatantStatuses(EnemyIndex);
		return;
	}

	const int32 Target = FBattleEnemyBrain::ChooseTarget(LivingIndices(EBattleSide::Party), Stream);
	FBattleEvent& Chosen = Emit(EBattleEventType::EnemyActionChosen, EnemyIndex, Target);
	Chosen.Index = static_cast<int32>(Action);
	if (Target != INDEX_NONE)
	{
		const EBattleElement AttackElement = (Action == EEnemyAction::StrongAttack)
			? Enemy.GetActiveElement()
			: EBattleElement::None;
		EAffinityResult Affinity = EAffinityResult::Neutral;
		const int32 Damage = ComputeDamage(
			EnemyIndex,
			Target,
			FBattleEnemyBrain::MoveMultiplier(Action),
			1.0f,
			AttackElement,
			&Affinity);
		ApplyDamage(EnemyIndex, Target, Damage, AttackElement, Affinity);
		const EBattleStatus StrongStatus = Enemy.GetActiveStrongAttackStatus();
		if (Action == EEnemyAction::StrongAttack
			&& Combatants[Target].IsAlive()
			&& StrongStatus != EBattleStatus::None)
		{
			ApplyStatus(EnemyIndex, Target, StrongStatus, BattleRules::DefaultStatusTurns);
		}
	}
	if (Enemy.BuffTurnsRemaining > 0)
	{
		--Enemy.BuffTurnsRemaining;
		if (Enemy.BuffTurnsRemaining == 0)
		{
			Emit(EBattleEventType::EnemyBuffEnded, EnemyIndex);
		}
	}
	TickCombatantStatuses(EnemyIndex);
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
	if (Current.IsAlive())
	{
		TickCombatantStatuses(Active);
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
		const int32 BaseSpirit = FBattleMastery::SpiritForBeat(Beat.SpiritGain, Judgement.Result, Level);
		const int32 FinalSpirit = (BaseSpirit > 0)
			? FMath::Max(1, FMath::RoundToInt(static_cast<float>(BaseSpirit) * Attacker.Setup.Passives.SpiritGainMultiplier))
			: 0;
		AddSpirit(Active, FinalSpirit);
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
			const FCombatantState& Attacker = Combatants[Active];
			const float MoveMultiplier = Attacker.Setup.AscendedStrike.MoveMultiplier;
			const EBattleElement AttackElement = Attacker.Setup.Element;
			EAffinityResult Affinity = EAffinityResult::Neutral;
			const int32 Damage = ComputeDamage(
				Active,
				StrikeTarget,
				MoveMultiplier,
				BattleRules::GoodQualityMultiplier,
				AttackElement,
				&Affinity);
			ApplyDamage(Active, StrikeTarget, Damage, AttackElement, Affinity);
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
