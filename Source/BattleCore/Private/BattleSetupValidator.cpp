#include "BattleSetupValidator.h"

namespace
{
	void ValidateChainStrike(const FString& Label, const FChainStrikeDefinition& Chain, double WindowScale, TArray<FString>& OutErrors)
	{
		if (Chain.Beats.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Chain Strike '%s' has no beats"), *Label, *Chain.Id.ToString()));
			return;
		}
		for (int32 BeatIndex = 0; BeatIndex < Chain.Beats.Num(); ++BeatIndex)
		{
			const FBeatDefinition& Beat = Chain.Beats[BeatIndex];
			if (!FMath::IsFinite(Beat.TargetTime) || Beat.TargetTime < 0.0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d TargetTime must be finite and not negative"), *Label, BeatIndex));
			}
			if (!FMath::IsFinite(Beat.PerfectWindow) || Beat.PerfectWindow <= 0.0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d PerfectWindow must be finite and greater than 0"), *Label, BeatIndex));
			}
			if (!FMath::IsFinite(Beat.GoodWindow) || (FMath::IsFinite(Beat.PerfectWindow) && Beat.PerfectWindow > Beat.GoodWindow))
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d PerfectWindow must not exceed GoodWindow and GoodWindow must be finite"), *Label, BeatIndex));
			}
			if (!FMath::IsFinite(Beat.DamageMultiplier) || Beat.DamageMultiplier <= 0.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d DamageMultiplier must be finite and greater than 0"), *Label, BeatIndex));
			}
			if (Beat.SpiritGain < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d SpiritGain must not be negative"), *Label, BeatIndex));
			}
			if (BeatIndex > 0)
			{
				const FBeatDefinition& Previous = Chain.Beats[BeatIndex - 1];
				if (FMath::IsFinite(Previous.TargetTime) && FMath::IsFinite(Previous.GoodWindow)
					&& FMath::IsFinite(Beat.TargetTime) && FMath::IsFinite(Beat.GoodWindow))
				{
					const double PreviousEnd = Previous.TargetTime + Previous.GoodWindow * WindowScale;
					const double CurrentStart = Beat.TargetTime - Beat.GoodWindow * WindowScale;
					if (CurrentStart < PreviousEnd)
					{
						OutErrors.Add(FString::Printf(TEXT("%s: beat %d timing window overlaps beat %d"), *Label, BeatIndex, BeatIndex - 1));
					}
				}
			}
		}
	}

	void ValidateAscendedStrike(const FString& Label, const FAscendedStrikeDefinition& Dial, TArray<FString>& OutErrors)
	{
		if (!FMath::IsFinite(Dial.SweepPeriod) || Dial.SweepPeriod <= 0.0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike SweepPeriod must be greater than 0"), *Label));
		}
		if (Dial.Zones.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike needs at least one zone"), *Label));
		}
		for (int32 ZoneIndex = 0; ZoneIndex < Dial.Zones.Num(); ++ZoneIndex)
		{
			const FDialZone& Zone = Dial.Zones[ZoneIndex];
			if (!FMath::IsFinite(Zone.Start) || !FMath::IsFinite(Zone.End)
				|| Zone.Start < 0.0f || Zone.Start >= Zone.End || Zone.End > 1.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike zone %d must satisfy 0 <= Start < End <= 1"), *Label, ZoneIndex));
			}
		}
		if (Dial.MaxPresses <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike MaxPresses must be greater than 0"), *Label));
		}
		if (!FMath::IsFinite(Dial.MoveMultiplier) || Dial.MoveMultiplier <= 0.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike MoveMultiplier must be greater than 0"), *Label));
		}
	}

	void ValidateBehavior(const FString& Label, const FEnemyBehavior& Behavior, bool bRequirePositiveTotal, TArray<FString>& OutErrors)
	{
		const bool bWeightsFinite = FMath::IsFinite(Behavior.BasicWeight)
			&& FMath::IsFinite(Behavior.StrongWeight)
			&& FMath::IsFinite(Behavior.BuffWeight);
		if (!bWeightsFinite)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: enemy action weights must be finite"), *Label));
		}
		else
		{
			if (Behavior.BasicWeight < 0.0f || Behavior.StrongWeight < 0.0f || Behavior.BuffWeight < 0.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: enemy action weights must not be negative"), *Label));
			}
			if (bRequirePositiveTotal && Behavior.BasicWeight + Behavior.StrongWeight + Behavior.BuffWeight <= 0.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: enemy action weights must sum to more than 0"), *Label));
			}
		}
		if (!FMath::IsFinite(Behavior.CounterChance) || Behavior.CounterChance < 0.0f || Behavior.CounterChance > 1.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: CounterChance must be between 0 and 1"), *Label));
		}
	}

	void ValidateSpells(const FString& Label, const TArray<FBattleSpellSpec>& Spells, TArray<FString>& OutErrors)
	{
		TSet<FName> SpellIds;
		for (int32 SpellIndex = 0; SpellIndex < Spells.Num(); ++SpellIndex)
		{
			const FBattleSpellSpec& Spell = Spells[SpellIndex];
			const FString SpellLabel = FString::Printf(TEXT("%s: Spell[%d] (%s)"), *Label, SpellIndex, *Spell.Id.ToString());
			if (Spell.Id.IsNone())
			{
				OutErrors.Add(FString::Printf(TEXT("%s: Spell Id must not be None"), *SpellLabel));
			}
			else if (SpellIds.Contains(Spell.Id))
			{
				OutErrors.Add(FString::Printf(TEXT("%s: Duplicate Spell Id"), *SpellLabel));
			}
			else
			{
				SpellIds.Add(Spell.Id);
			}

			if (Spell.MPCost < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: MPCost must not be negative"), *SpellLabel));
			}
			if (!FMath::IsFinite(Spell.DamageMultiplier) || Spell.DamageMultiplier < 0.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: DamageMultiplier must be finite and not negative"), *SpellLabel));
			}
			if (Spell.HealAmount < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: HealAmount must not be negative"), *SpellLabel));
			}
			if (FMath::IsFinite(Spell.DamageMultiplier)
				&& Spell.DamageMultiplier <= 0.0f
				&& Spell.HealAmount <= 0
				&& Spell.InflictStatus == EBattleStatus::None)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: Spell must deal damage, heal, or inflict a status"), *SpellLabel));
			}
			if (Spell.InflictStatus != EBattleStatus::None && Spell.StatusTurns <= 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: StatusTurns must be greater than 0 when InflictStatus is set"), *SpellLabel));
			}
		}
	}
}

bool FBattleSetupValidator::Validate(const FBattleSetup& Setup, TArray<FString>& OutErrors)
{
	OutErrors.Reset();

	if (!FMath::IsFinite(Setup.Settings.InputLatencyOffset)
		|| FMath::Abs(Setup.Settings.InputLatencyOffset) > BattleRules::MaxInputLatencyOffset)
	{
		OutErrors.Add(FString::Printf(TEXT("InputLatencyOffset %.3f must be within +/-%.3f seconds"),
			Setup.Settings.InputLatencyOffset, BattleRules::MaxInputLatencyOffset));
	}

	const double WindowScale = Setup.Settings.bTimingAssist ? BattleRules::TimingAssistWindowMultiplier : 1.0;
	int32 NumParty = 0;
	int32 NumEnemies = 0;

	for (int32 Index = 0; Index < Setup.Combatants.Num(); ++Index)
	{
		const FCombatantSetup& Combatant = Setup.Combatants[Index];
		const FString Label = FString::Printf(TEXT("Combatant %d (%s)"), Index, *Combatant.Id.ToString());

		if (Combatant.Stats.MaxHP <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: MaxHP must be greater than 0"), *Label));
		}
		if (Combatant.Stats.Attack < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Attack must not be negative"), *Label));
		}
		if (Combatant.Stats.Defense < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Defense must not be negative"), *Label));
		}
		if (Combatant.Stats.Speed <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Speed must be greater than 0"), *Label));
		}
		if (Combatant.Stats.MaxMP < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: MaxMP must not be negative"), *Label));
		}
		if (!FMath::IsFinite(Combatant.Passives.SpiritGainMultiplier) || Combatant.Passives.SpiritGainMultiplier < 1.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Passives.SpiritGainMultiplier must be finite and >= 1.0"), *Label));
		}
		if (!FMath::IsFinite(Combatant.Passives.SpellPowerMultiplier) || Combatant.Passives.SpellPowerMultiplier < 1.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Passives.SpellPowerMultiplier must be finite and >= 1.0"), *Label));
		}

		if (Combatant.Side == EBattleSide::Party)
		{
			++NumParty;
			ValidateChainStrike(Label, Combatant.ChainStrike, WindowScale, OutErrors);
			ValidateAscendedStrike(Label, Combatant.AscendedStrike, OutErrors);
			ValidateSpells(Label, Combatant.Spells, OutErrors);
			if (Combatant.ChainStrikeCompletions < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: ChainStrikeCompletions must not be negative"), *Label));
			}
			if (Combatant.InitialHP != INDEX_NONE && (Combatant.InitialHP <= 0 || Combatant.InitialHP > Combatant.Stats.MaxHP))
			{
				OutErrors.Add(FString::Printf(TEXT("%s: InitialHP must be INDEX_NONE or between 1 and MaxHP"), *Label));
			}
			if (Combatant.InitialMP != INDEX_NONE && (Combatant.InitialMP < 0 || Combatant.InitialMP > Combatant.Stats.MaxMP))
			{
				OutErrors.Add(FString::Printf(TEXT("%s: InitialMP must be INDEX_NONE or between 0 and MaxMP"), *Label));
			}
			if (Combatant.InitialSpirit < 0 || Combatant.InitialSpirit > BattleRules::MaxSpirit)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: InitialSpirit must be between 0 and %d"), *Label, BattleRules::MaxSpirit));
			}
		}
		else
		{
			++NumEnemies;
			ValidateBehavior(Label, Combatant.Behavior, Combatant.BossPhases.IsEmpty(), OutErrors);
			if (Combatant.XPReward < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: XPReward must not be negative"), *Label));
			}
		}

		if (!Combatant.BossPhases.IsEmpty())
		{
			if (Combatant.Side != EBattleSide::Enemy)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: only Enemy combatants may define BossPhases"), *Label));
			}
			bool bAnyJudgmentWeight = false;
			float PrevThreshold = 2.0f;
			for (int32 PhaseIdx = 0; PhaseIdx < Combatant.BossPhases.Num(); ++PhaseIdx)
			{
				const FBossPhaseSpec& PhaseSpec = Combatant.BossPhases[PhaseIdx];
				if (!FMath::IsFinite(PhaseSpec.MaxHPPercentThreshold))
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d].MaxHPPercentThreshold must be finite"), *Label, PhaseIdx));
				}
				else if (PhaseIdx == 0)
				{
					if (!FMath::IsNearlyEqual(PhaseSpec.MaxHPPercentThreshold, 1.0f, 1e-4f))
					{
						OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[0].MaxHPPercentThreshold must be 1.0"), *Label));
					}
					PrevThreshold = PhaseSpec.MaxHPPercentThreshold;
				}
				else
				{
					if (PhaseSpec.MaxHPPercentThreshold <= 0.0f || PhaseSpec.MaxHPPercentThreshold >= PrevThreshold)
					{
						OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d].MaxHPPercentThreshold must be strictly descending in (0, 1)"), *Label, PhaseIdx));
					}
					PrevThreshold = PhaseSpec.MaxHPPercentThreshold;
				}

				const FEnemyBehavior& B = PhaseSpec.Behavior;
				if (!FMath::IsFinite(B.BasicWeight) || !FMath::IsFinite(B.StrongWeight) || !FMath::IsFinite(B.BuffWeight)
					|| !FMath::IsFinite(PhaseSpec.JudgmentWeight)
					|| B.BasicWeight < 0.0f || B.StrongWeight < 0.0f || B.BuffWeight < 0.0f || PhaseSpec.JudgmentWeight < 0.0f)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d] weights must be finite and >= 0"), *Label, PhaseIdx));
				}
				else if ((B.BasicWeight + B.StrongWeight + B.BuffWeight + PhaseSpec.JudgmentWeight) <= 0.0f)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d] total action weight must be > 0"), *Label, PhaseIdx));
				}
				if (!FMath::IsFinite(B.CounterChance) || B.CounterChance < 0.0f || B.CounterChance > 1.0f)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d].CounterChance must be in [0, 1]"), *Label, PhaseIdx));
				}
				if (PhaseSpec.BonusAttack < 0 || PhaseSpec.BonusSpeed < 0)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d] BonusAttack and BonusSpeed must be >= 0"), *Label, PhaseIdx));
				}
				if (PhaseSpec.JudgmentWeight > 0.0f)
				{
					bAnyJudgmentWeight = true;
				}
			}
			if (bAnyJudgmentWeight)
			{
				if (!FMath::IsFinite(Combatant.BossJudgment.DamageMultiplier) || Combatant.BossJudgment.DamageMultiplier <= 0.0f)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossJudgment.DamageMultiplier must be finite and > 0"), *Label));
				}
				if (Combatant.BossJudgment.CooldownTurns < 0)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossJudgment.CooldownTurns must be >= 0"), *Label));
				}
			}
		}
	}

	if (NumParty == 0)
	{
		OutErrors.Add(TEXT("Setup needs at least one party combatant"));
	}
	if (NumEnemies == 0)
	{
		OutErrors.Add(TEXT("Setup needs at least one enemy combatant"));
	}

	TSet<FName> CatalogIds;
	for (int32 CatalogIndex = 0; CatalogIndex < Setup.ItemCatalog.Num(); ++CatalogIndex)
	{
		const FBattleItemSpec& Spec = Setup.ItemCatalog[CatalogIndex];
		const FString ItemLabel = FString::Printf(TEXT("ItemCatalog[%d] (%s)"), CatalogIndex, *Spec.Id.ToString());
		if (Spec.Id.IsNone())
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Item Id must not be None"), *ItemLabel));
		}
		else if (CatalogIds.Contains(Spec.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Duplicate Item Id"), *ItemLabel));
		}
		else
		{
			CatalogIds.Add(Spec.Id);
		}

		if (Spec.Potency <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Potency must be greater than 0"), *ItemLabel));
		}
		if (Spec.Effect == EBattleItemEffect::ReviveAlly && Spec.Potency > 100)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: ReviveAlly Potency must not exceed 100"), *ItemLabel));
		}
	}

	int64 TotalPouchItems = 0;
	for (int32 SlotIndex = 0; SlotIndex < Setup.Inventory.Num(); ++SlotIndex)
	{
		const FBattleInventorySlot& Slot = Setup.Inventory[SlotIndex];
		const FString SlotLabel = FString::Printf(TEXT("Inventory[%d] (%s)"), SlotIndex, *Slot.ItemId.ToString());
		if (Slot.ItemId.IsNone() || !CatalogIds.Contains(Slot.ItemId))
		{
			OutErrors.Add(FString::Printf(TEXT("%s: ItemId is not in ItemCatalog"), *SlotLabel));
		}
		if (Slot.Quantity <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Quantity must be greater than 0"), *SlotLabel));
		}
		else
		{
			TotalPouchItems += Slot.Quantity;
		}
	}
	if (TotalPouchItems > BattleRules::MaxPouchItems)
	{
		OutErrors.Add(FString::Printf(TEXT("Inventory total quantity %lld exceeds MaxPouchItems (%d)"),
			static_cast<long long>(TotalPouchItems), BattleRules::MaxPouchItems));
	}

	return OutErrors.IsEmpty();
}
