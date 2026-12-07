#include "VFX/BattleVfxCuePlanner.h"

namespace
{
	constexpr FLinearColor GoldTint(1.0f, 0.85f, 0.30f);
	constexpr FLinearColor VioletCounterTint(0.68f, 0.30f, 0.95f);
	constexpr FLinearColor EmeraldHealTint(0.22f, 0.92f, 0.52f);
	constexpr FLinearColor HeavyImpactTint(1.0f, 0.38f, 0.22f);
	constexpr FLinearColor ShieldAuraTint(0.35f, 0.68f, 0.98f);
	constexpr FLinearColor EnemyBuffTint(0.95f, 0.42f, 0.20f);
	constexpr FLinearColor EmberElementTint(1.0f, 0.36f, 0.12f);
	constexpr FLinearColor GaleElementTint(0.26f, 0.92f, 0.76f);
	constexpr FLinearColor StoneElementTint(0.92f, 0.68f, 0.24f);
	constexpr FLinearColor AstralElementTint(1.0f, 0.90f, 0.42f);
	constexpr FLinearColor EclipseElementTint(0.62f, 0.28f, 0.98f);
}

FLinearColor FBattleVfxCuePlanner::ColorForElement(EBattleElement InElement)
{
	switch (InElement)
	{
	case EBattleElement::Ember:
		return EmberElementTint;
	case EBattleElement::Gale:
		return GaleElementTint;
	case EBattleElement::Stone:
		return StoneElementTint;
	case EBattleElement::Astral:
		return AstralElementTint;
	case EBattleElement::Eclipse:
		return EclipseElementTint;
	case EBattleElement::None:
	default:
		return FLinearColor::White;
	}
}

void FBattleVfxCuePlanner::Reset(int32 InNumCombatants)
{
	ActiveAuraMasks.Reset();
	EnemyBuffAuraActive.Reset();
	JudgmentWindupAuraActive.Reset();
	if (InNumCombatants > 0)
	{
		ActiveAuraMasks.SetNumZeroed(InNumCombatants);
		EnemyBuffAuraActive.SetNumZeroed(InNumCombatants);
		JudgmentWindupAuraActive.SetNumZeroed(InNumCombatants);
	}
	PresentedAlive.Reset();
	bPendingCounterRetaliation = false;
}

uint8 FBattleVfxCuePlanner::AuraBit(EBattleVfxCue InAuraCue)
{
	switch (InAuraCue)
	{
	case EBattleVfxCue::AscensionAura:
		return 1u << 0;
	case EBattleVfxCue::EnemyBuffAura:
		return 1u << 1;
	case EBattleVfxCue::DefendAura:
		return 1u << 2;
	default:
		return 0u;
	}
}

FRotator FBattleVfxCuePlanner::OrientationFromTo(const FVector& From, const FVector& To)
{
	const FVector Delta = To - From;
	return Delta.IsNearlyZero() ? FRotator::ZeroRotator : Delta.Rotation();
}

FBattleVfxCombatantAnchor FBattleVfxCuePlanner::SafeAnchor(
	TConstArrayView<FBattleVfxCombatantAnchor> InAnchors,
	int32 InIndex)
{
	return InAnchors.IsValidIndex(InIndex) ? InAnchors[InIndex] : FBattleVfxCombatantAnchor();
}

void FBattleVfxCuePlanner::EnsureCapacity(int32 InCombatantIndex)
{
	if (InCombatantIndex >= ActiveAuraMasks.Num())
	{
		ActiveAuraMasks.SetNumZeroed(InCombatantIndex + 1);
	}
	if (InCombatantIndex >= EnemyBuffAuraActive.Num())
	{
		EnemyBuffAuraActive.SetNumZeroed(InCombatantIndex + 1);
	}
	if (InCombatantIndex >= JudgmentWindupAuraActive.Num())
	{
		JudgmentWindupAuraActive.SetNumZeroed(InCombatantIndex + 1);
	}
}

bool FBattleVfxCuePlanner::IsPresentedAlive(int32 InCombatantIndex, const FBattleSimulation& InSim) const
{
	if (PresentedAlive.IsValidIndex(InCombatantIndex))
	{
		return PresentedAlive[InCombatantIndex];
	}
	return InCombatantIndex >= 0
		&& InCombatantIndex < InSim.NumCombatants()
		&& InSim.GetCombatant(InCombatantIndex).IsAlive();
}

bool FBattleVfxCuePlanner::IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const
{
	const uint8 Bit = AuraBit(InAuraCue);
	if (Bit == 0u || !ActiveAuraMasks.IsValidIndex(InCombatantIndex))
	{
		return false;
	}
	return (ActiveAuraMasks[InCombatantIndex] & Bit) != 0u;
}

void FBattleVfxCuePlanner::SetAuraState(
	int32 InCombatantIndex,
	EBattleVfxCue InAuraCue,
	bool bInActive,
	const FLinearColor& InTint,
	TArray<FBattleAuraChange>& OutAuraChanges,
	bool bInForceEmit)
{
	const uint8 Bit = AuraBit(InAuraCue);
	if (InCombatantIndex < 0 || Bit == 0u)
	{
		return;
	}

	EnsureCapacity(InCombatantIndex);
	const bool bCurrentlyActive = (ActiveAuraMasks[InCombatantIndex] & Bit) != 0u;
	if (bCurrentlyActive == bInActive && !bInForceEmit)
	{
		return;
	}

	if (bInActive)
	{
		ActiveAuraMasks[InCombatantIndex] |= Bit;
	}
	else
	{
		ActiveAuraMasks[InCombatantIndex] &= static_cast<uint8>(~Bit);
	}

	FBattleAuraChange Change;
	Change.CombatantIndex = InCombatantIndex;
	Change.AuraCue = InAuraCue;
	Change.bActive = bInActive;
	Change.Tint = InTint;
	OutAuraChanges.Add(Change);
}

void FBattleVfxCuePlanner::EndJudgmentWindupAura(
	int32 InCombatantIndex,
	TArray<FBattleAuraChange>& OutAuraChanges)
{
	if (InCombatantIndex < 0)
	{
		return;
	}

	EnsureCapacity(InCombatantIndex);
	const bool bHadWindup = JudgmentWindupAuraActive[InCombatantIndex];
	JudgmentWindupAuraActive[InCombatantIndex] = false;
	if (EnemyBuffAuraActive[InCombatantIndex])
	{
		if (bHadWindup)
		{
			SetAuraState(InCombatantIndex, EBattleVfxCue::EnemyBuffAura, true, EnemyBuffTint, OutAuraChanges, /*bInForceEmit=*/true);
		}
	}
	else
	{
		SetAuraState(InCombatantIndex, EBattleVfxCue::EnemyBuffAura, false, EnemyBuffTint, OutAuraChanges);
	}
}

void FBattleVfxCuePlanner::ClearAllAurasForCombatant(
	int32 InCombatantIndex,
	TArray<FBattleAuraChange>& OutAuraChanges)
{
	if (InCombatantIndex >= 0)
	{
		EnsureCapacity(InCombatantIndex);
		EnemyBuffAuraActive[InCombatantIndex] = false;
		JudgmentWindupAuraActive[InCombatantIndex] = false;
	}
	SetAuraState(InCombatantIndex, EBattleVfxCue::AscensionAura, false, FLinearColor::White, OutAuraChanges);
	SetAuraState(InCombatantIndex, EBattleVfxCue::EnemyBuffAura, false, FLinearColor::White, OutAuraChanges);
	SetAuraState(InCombatantIndex, EBattleVfxCue::DefendAura, false, FLinearColor::White, OutAuraChanges);
}

void FBattleVfxCuePlanner::PlanForEvent(
	const FBattleEvent& InEvent,
	const FBattleSimulation& InSim,
	TConstArrayView<FBattleVfxCombatantAnchor> InAnchors,
	TArray<FBattleVfxSpawnRequest>& OutBursts,
	TArray<FBattleAuraChange>& OutAuraChanges)
{
	const FBattleVfxCombatantAnchor SourceAnchor = SafeAnchor(InAnchors, InEvent.Source);
	const FBattleVfxCombatantAnchor TargetAnchor = SafeAnchor(InAnchors, InEvent.Target);

	switch (InEvent.Type)
	{
	case EBattleEventType::BattleStarted:
		Reset(InSim.NumCombatants());
		PresentedAlive.Init(true, InSim.NumCombatants());
		break;

	case EBattleEventType::TurnStarted:
		SetAuraState(InEvent.Source, EBattleVfxCue::DefendAura, false, ShieldAuraTint, OutAuraChanges);
		break;

	case EBattleEventType::ChainStrikeBegan:
	case EBattleEventType::ChainStrikeEnded:
		bPendingCounterRetaliation = false;
		break;

	case EBattleEventType::CounterBeatScheduled:
	{
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::CounterFlash;
		Burst.Location = SourceAnchor.FocusLocation;
		Burst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
		Burst.Scale = 1.2f;
		Burst.Tint = VioletCounterTint;
		OutBursts.Add(Burst);
		break;
	}

	case EBattleEventType::BeatJudged:
		if (InEvent.BeatResult == EBeatResult::Perfect || InEvent.BeatResult == EBeatResult::Good)
		{
			const bool bPerfect = (InEvent.BeatResult == EBeatResult::Perfect);
			FBattleVfxSpawnRequest Burst;
			Burst.Cue = bPerfect ? EBattleVfxCue::PerfectHit : EBattleVfxCue::GoodHit;
			Burst.Location = TargetAnchor.FocusLocation;
			Burst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
			Burst.Scale = bPerfect ? 1.35f : 1.0f;
			Burst.Tint = bPerfect
				? FLinearColor::LerpUsingHSV(SourceAnchor.BaseTint, GoldTint, 0.55f)
				: SourceAnchor.BaseTint;
			Burst.TargetCombatant = InEvent.Target;
			Burst.bAllowHitVfxOverride = true;
			OutBursts.Add(Burst);
		}
		else if (InEvent.bFlag)
		{
			bPendingCounterRetaliation = true;
		}
		break;

	case EBattleEventType::DialJudged:
		if (InEvent.bFlag)
		{
			FBattleVfxSpawnRequest Burst;
			Burst.Cue = EBattleVfxCue::GoodHit;
			Burst.Location = TargetAnchor.FocusLocation;
			Burst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
			Burst.Scale = 1.0f;
			Burst.Tint = FLinearColor::LerpUsingHSV(SourceAnchor.BaseTint, GoldTint, 0.35f);
			Burst.TargetCombatant = InEvent.Target;
			Burst.bAllowHitVfxOverride = true;
			OutBursts.Add(Burst);
		}
		break;

	case EBattleEventType::DamageDealt:
	{
		const bool bEnemyAttacker = (InEvent.Source >= 0
			&& InEvent.Source < InSim.NumCombatants()
			&& InEvent.Source != InEvent.Target
			&& InSim.GetCombatant(InEvent.Source).Setup.Side == EBattleSide::Enemy);
		if (bEnemyAttacker)
		{
			if (bPendingCounterRetaliation)
			{
				bPendingCounterRetaliation = false;
				FBattleVfxSpawnRequest CounterBurst;
				CounterBurst.Cue = EBattleVfxCue::CounterFlash;
				CounterBurst.Location = TargetAnchor.FocusLocation;
				CounterBurst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
				CounterBurst.Scale = 1.2f;
				CounterBurst.Tint = VioletCounterTint;
				OutBursts.Add(CounterBurst);
			}

			bool bHeavy = false;
			if (InEvent.Target >= 0 && InEvent.Target < InSim.NumCombatants())
			{
				const int32 VictimMaxHP = InSim.GetCombatant(InEvent.Target).Setup.Stats.MaxHP;
				bHeavy = (VictimMaxHP > 0) && (InEvent.Amount * 5 >= VictimMaxHP);
			}

			FBattleVfxSpawnRequest HitBurst;
			HitBurst.Cue = bHeavy ? EBattleVfxCue::HeavyHit : EBattleVfxCue::EnemyHit;
			HitBurst.Location = TargetAnchor.FocusLocation;
			HitBurst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
			HitBurst.Scale = bHeavy ? 1.3f : 0.95f;
			HitBurst.Tint = bHeavy ? HeavyImpactTint : SourceAnchor.BaseTint;
			HitBurst.TargetCombatant = InEvent.Target;
			HitBurst.bAllowHitVfxOverride = true;
			OutBursts.Add(HitBurst);
		}
		break;
	}

	case EBattleEventType::Healed:
	{
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::HealShimmer;
		Burst.Location = TargetAnchor.FocusLocation;
		Burst.Rotation = FRotator::ZeroRotator;
		Burst.Scale = 1.0f;
		Burst.Tint = EmeraldHealTint;
		OutBursts.Add(Burst);
		break;
	}

	case EBattleEventType::Revived:
	{
		if (PresentedAlive.IsValidIndex(InEvent.Target))
		{
			PresentedAlive[InEvent.Target] = true;
		}
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::HealShimmer;
		Burst.Location = TargetAnchor.FocusLocation;
		Burst.Rotation = FRotator::ZeroRotator;
		Burst.Scale = 1.25f;
		Burst.Tint = GoldTint;
		Burst.TargetCombatant = InEvent.Target;
		OutBursts.Add(Burst);
		break;
	}

	case EBattleEventType::SpellCast:
	{
		EBattleSpellTarget TargetMode = (InEvent.Target != INDEX_NONE)
			? EBattleSpellTarget::SingleEnemy
			: EBattleSpellTarget::AllEnemies;
		EBattleElement SpellElement = InEvent.Element;

		if (InEvent.Source >= 0 && InEvent.Source < InSim.NumCombatants())
		{
			const TArray<FBattleSpellSpec>& Spells = InSim.GetCombatant(InEvent.Source).Setup.Spells;
			if (Spells.IsValidIndex(InEvent.Index))
			{
				TargetMode = Spells[InEvent.Index].Target;
				if (SpellElement == EBattleElement::None)
				{
					SpellElement = Spells[InEvent.Index].Element;
				}
			}
		}

		const bool bAllySpell = (TargetMode == EBattleSpellTarget::SingleAlly || TargetMode == EBattleSpellTarget::AllAllies);
		const FLinearColor SpellTint = (SpellElement != EBattleElement::None)
			? ColorForElement(SpellElement)
			: (bAllySpell ? EmeraldHealTint : GoldTint);

		auto EmitSpellBurst = [&](int32 TargetIndex)
		{
			const FBattleVfxCombatantAnchor Anchor = SafeAnchor(InAnchors, TargetIndex);
			FBattleVfxSpawnRequest Burst;
			Burst.Cue = bAllySpell ? EBattleVfxCue::HealShimmer : EBattleVfxCue::HeavyHit;
			Burst.Location = Anchor.FocusLocation;
			Burst.Rotation = bAllySpell
				? FRotator::ZeroRotator
				: OrientationFromTo(SourceAnchor.FocusLocation, Anchor.FocusLocation);
			Burst.Scale = bAllySpell ? 1.15f : 1.25f;
			Burst.Tint = SpellTint;
			Burst.TargetCombatant = TargetIndex;
			OutBursts.Add(Burst);
		};

		if (TargetMode == EBattleSpellTarget::AllEnemies || TargetMode == EBattleSpellTarget::AllAllies)
		{
			const EBattleSide TargetSide = (TargetMode == EBattleSpellTarget::AllAllies)
				? EBattleSide::Party
				: EBattleSide::Enemy;
			for (int32 CombatantIdx = 0; CombatantIdx < InSim.NumCombatants(); ++CombatantIdx)
			{
				const FCombatantState& State = InSim.GetCombatant(CombatantIdx);
				if (State.Setup.Side == TargetSide && IsPresentedAlive(CombatantIdx, InSim))
				{
					EmitSpellBurst(CombatantIdx);
				}
			}
		}
		else if (InEvent.Target >= 0 && InEvent.Target < InSim.NumCombatants())
		{
			EmitSpellBurst(InEvent.Target);
		}
		break;
	}

	case EBattleEventType::StatusTicked:
	{
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::GoodHit;
		Burst.Location = TargetAnchor.FocusLocation;
		Burst.Rotation = FRotator::ZeroRotator;
		Burst.Scale = 0.85f;
		Burst.Tint = ColorForElement(EBattleElement::Ember);
		Burst.TargetCombatant = InEvent.Target;
		OutBursts.Add(Burst);
		break;
	}

	case EBattleEventType::StatusResisted:
	{
		if (InAnchors.IsValidIndex(InEvent.Target))
		{
			FBattleVfxSpawnRequest Burst;
			Burst.Cue = EBattleVfxCue::GoodHit;
			Burst.Location = InAnchors[InEvent.Target].FocusLocation;
			Burst.Rotation = FRotator::ZeroRotator;
			Burst.Scale = 0.90f;
			Burst.Tint = ShieldAuraTint;
			Burst.TargetCombatant = InEvent.Target;
			OutBursts.Add(Burst);
		}
		break;
	}

	case EBattleEventType::Defended:
		SetAuraState(InEvent.Source, EBattleVfxCue::DefendAura, true, ShieldAuraTint, OutAuraChanges);
		break;

	case EBattleEventType::Ascended:
	{
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::AscendExplosion;
		Burst.Location = SourceAnchor.FocusLocation;
		Burst.Rotation = FRotator::ZeroRotator;
		Burst.Scale = 1.5f;
		Burst.Tint = GoldTint;
		OutBursts.Add(Burst);

		const FLinearColor AscendAuraTint = FLinearColor::LerpUsingHSV(SourceAnchor.BaseTint, GoldTint, 0.6f);
		SetAuraState(InEvent.Source, EBattleVfxCue::AscensionAura, true, AscendAuraTint, OutAuraChanges);
		break;
	}

	case EBattleEventType::AscensionEnded:
		SetAuraState(InEvent.Source, EBattleVfxCue::AscensionAura, false, GoldTint, OutAuraChanges);
		break;

	case EBattleEventType::EnemyBuffed:
		if (InEvent.Source >= 0)
		{
			EnsureCapacity(InEvent.Source);
			EnemyBuffAuraActive[InEvent.Source] = true;
			if (!JudgmentWindupAuraActive[InEvent.Source])
			{
				SetAuraState(InEvent.Source, EBattleVfxCue::EnemyBuffAura, true, EnemyBuffTint, OutAuraChanges);
			}
		}
		break;

	case EBattleEventType::EnemyBuffEnded:
		if (InEvent.Source >= 0)
		{
			EnsureCapacity(InEvent.Source);
			EnemyBuffAuraActive[InEvent.Source] = false;
			if (!JudgmentWindupAuraActive[InEvent.Source])
			{
				SetAuraState(InEvent.Source, EBattleVfxCue::EnemyBuffAura, false, EnemyBuffTint, OutAuraChanges);
			}
		}
		break;

	case EBattleEventType::BossJudgmentWindup:
	{
		if (InEvent.Source >= 0)
		{
			const FLinearColor ElementTint = (InEvent.Element != EBattleElement::None)
				? ColorForElement(InEvent.Element)
				: GoldTint;
			EnsureCapacity(InEvent.Source);
			JudgmentWindupAuraActive[InEvent.Source] = true;
			SetAuraState(InEvent.Source, EBattleVfxCue::EnemyBuffAura, true, ElementTint, OutAuraChanges, /*bInForceEmit=*/true);
		}
		break;
	}

	case EBattleEventType::BossPhaseShifted:
	{
		const FLinearColor ElementTint = (InEvent.Element != EBattleElement::None)
			? ColorForElement(InEvent.Element)
			: GoldTint;
		EndJudgmentWindupAura(InEvent.Source, OutAuraChanges);

		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::AscendExplosion;
		Burst.Location = SourceAnchor.FocusLocation;
		Burst.Rotation = FRotator::ZeroRotator;
		Burst.Scale = 1.25f;
		Burst.Tint = ElementTint;
		Burst.TargetCombatant = InEvent.Source;
		OutBursts.Add(Burst);
		break;
	}

	case EBattleEventType::BossJudgmentUnleashed:
	{
		const FLinearColor ElementTint = (InEvent.Element != EBattleElement::None)
			? ColorForElement(InEvent.Element)
			: GoldTint;
		EndJudgmentWindupAura(InEvent.Source, OutAuraChanges);

		for (int32 CombatantIdx = 0; CombatantIdx < InSim.NumCombatants(); ++CombatantIdx)
		{
			const FCombatantState& State = InSim.GetCombatant(CombatantIdx);
			if (State.Setup.Side == EBattleSide::Party && IsPresentedAlive(CombatantIdx, InSim))
			{
				const FBattleVfxCombatantAnchor Anchor = SafeAnchor(InAnchors, CombatantIdx);
				FBattleVfxSpawnRequest Burst;
				Burst.Cue = EBattleVfxCue::HeavyHit;
				Burst.Location = Anchor.FocusLocation;
				Burst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, Anchor.FocusLocation);
				Burst.Scale = 1.10f;
				Burst.Tint = ElementTint;
				Burst.TargetCombatant = CombatantIdx;
				OutBursts.Add(Burst);
			}
		}
		break;
	}

	case EBattleEventType::CombatantDefeated:
	{
		if (PresentedAlive.IsValidIndex(InEvent.Target))
		{
			PresentedAlive[InEvent.Target] = false;
		}
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::DefeatBurst;
		Burst.Location = TargetAnchor.FocusLocation;
		Burst.Rotation = FRotator::ZeroRotator;
		Burst.Scale = 1.25f;
		Burst.Tint = TargetAnchor.BaseTint;
		OutBursts.Add(Burst);

		ClearAllAurasForCombatant(InEvent.Target, OutAuraChanges);
		break;
	}

	default:
		break;
	}
}
