#include "Audio/BattleAudioCuePlanner.h"
#include "BattleBeatJudge.h"
#include "BattleEnemyBrain.h"

namespace
{
	FBattleSoundRequest MakeCue(
		EBattleSoundCue InCue,
		float InVolume = 1.0f,
		float InPitch = 1.0f,
		int32 InSource = INDEX_NONE,
		bool bInAllowOverride = false)
	{
		FBattleSoundRequest Req;
		Req.Cue = InCue;
		Req.VolumeMultiplier = InVolume;
		Req.PitchMultiplier = InPitch;
		Req.SourceCombatant = InSource;
		Req.bAllowAttackOverride = bInAllowOverride;
		Req.bIsUISound = false;
		return Req;
	}
}

float FBattleAudioCuePlanner::ComboPitchForLandedIndex(int32 InLandedIndex)
{
	const int32 ClampedIndex = FMath::Max(0, InLandedIndex);
	const int32 Semitones = FMath::Min(ClampedIndex * 2, 10);
	return FMath::Pow(2.0f, static_cast<float>(Semitones) / 12.0f);
}

FBattleMusicMix FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState InFlowState, const FBattleSimulation& InSim)
{
	FBattleMusicMix Target;
	if (InFlowState == EBattleFlowState::Idle || InFlowState == EBattleFlowState::Finished || InSim.IsOver())
	{
		return Target;
	}

	Target.Base = 1.0f;
	Target.Strike = (InFlowState == EBattleFlowState::Striking) ? 1.0f : 0.0f;

	for (int32 Idx = 0; Idx < InSim.NumCombatants(); ++Idx)
	{
		const FCombatantState& Combatant = InSim.GetCombatant(Idx);
		if (Combatant.Setup.Side == EBattleSide::Party && Combatant.IsAlive() && Combatant.IsAscended())
		{
			Target.Ascended = 1.0f;
			break;
		}
	}
	return Target;
}

float FBattleAudioCuePlanner::StepChannel(float Current, float Target, float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f || FMath::IsNearlyEqual(Current, Target, 1e-5f))
	{
		return FMath::IsNearlyEqual(Current, Target, 1e-5f) ? Target : Current;
	}

	const float HalfLife = (Target > Current) ? AttackHalfLifeSeconds : ReleaseHalfLifeSeconds;
	if (HalfLife <= 0.0f)
	{
		return Target;
	}
	const float Alpha = 1.0f - FMath::Pow(0.5f, DeltaSeconds / HalfLife);
	return FMath::Lerp(Current, Target, FMath::Clamp(Alpha, 0.0f, 1.0f));
}

FBattleMusicMix FBattleAudioCuePlanner::StepMusicMix(
	const FBattleMusicMix& InCurrent,
	const FBattleMusicMix& InTarget,
	float InDeltaSeconds)
{
	FBattleMusicMix Next;
	Next.Base = StepChannel(InCurrent.Base, InTarget.Base, InDeltaSeconds);
	Next.Strike = StepChannel(InCurrent.Strike, InTarget.Strike, InDeltaSeconds);
	Next.Ascended = StepChannel(InCurrent.Ascended, InTarget.Ascended, InDeltaSeconds);
	return Next;
}

void FBattleAudioCuePlanner::Reset()
{
	AnticipatedBeatMask = 0;
	LandedInCurrentStrike = 0;
	bWasNeedleInZone = false;
	bPendingCounterRetaliation = false;
}

void FBattleAudioCuePlanner::PlanForEvent(
	const FBattleEvent& InEvent,
	const FBattleSimulation& InSim,
	TArray<FBattleSoundRequest>& OutRequests)
{
	switch (InEvent.Type)
	{
	case EBattleEventType::BattleStarted:
		Reset();
		OutRequests.Add(MakeCue(EBattleSoundCue::BattleStart));
		break;

	case EBattleEventType::TurnStarted:
		if (InEvent.Source >= 0
			&& InEvent.Source < InSim.NumCombatants()
			&& InSim.GetCombatant(InEvent.Source).Setup.Side == EBattleSide::Party)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::TurnReady, 0.80f));
		}
		break;

	case EBattleEventType::ChainStrikeBegan:
		AnticipatedBeatMask = 0;
		LandedInCurrentStrike = 0;
		bPendingCounterRetaliation = false;
		break;

	case EBattleEventType::AscendedStrikeBegan:
		LandedInCurrentStrike = 0;
		bWasNeedleInZone = false;
		bPendingCounterRetaliation = false;
		break;

	case EBattleEventType::BeatJudged:
		if (InEvent.BeatResult == EBeatResult::Perfect || InEvent.BeatResult == EBeatResult::Good)
		{
			const float Pitch = ComboPitchForLandedIndex(LandedInCurrentStrike);
			++LandedInCurrentStrike;
			const bool bPerfect = (InEvent.BeatResult == EBeatResult::Perfect);
			OutRequests.Add(MakeCue(
				bPerfect ? EBattleSoundCue::StrikePerfect : EBattleSoundCue::StrikeGood,
				bPerfect ? 1.0f : 0.88f,
				Pitch,
				InEvent.Source,
				/*bInAllowOverride=*/true));
		}
		else
		{
			bPendingCounterRetaliation = InEvent.bFlag;
			OutRequests.Add(MakeCue(EBattleSoundCue::StrikeMiss, 0.92f));
		}
		break;

	case EBattleEventType::ChainStrikeEnded:
		AnticipatedBeatMask = 0;
		LandedInCurrentStrike = 0;
		bPendingCounterRetaliation = false;
		if (InEvent.bFlag)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::ChainComplete, 1.0f, 1.0f));
		}
		break;

	case EBattleEventType::DialJudged:
		if (InEvent.bFlag)
		{
			const float Pitch = ComboPitchForLandedIndex(LandedInCurrentStrike);
			++LandedInCurrentStrike;
			OutRequests.Add(MakeCue(EBattleSoundCue::DialHit, 0.95f, Pitch, InEvent.Source, /*bInAllowOverride=*/true));
		}
		else
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::DialMiss, 0.90f));
		}
		break;

	case EBattleEventType::AscendedStrikeEnded:
		LandedInCurrentStrike = 0;
		bWasNeedleInZone = false;
		break;

	case EBattleEventType::EnemyActionChosen:
	{
		const EEnemyAction Action = static_cast<EEnemyAction>(InEvent.Index);
		if (Action == EEnemyAction::StrongAttack)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::EnemyHeavyAttack, 1.0f, 1.0f, InEvent.Source, true));
		}
		else if (Action == EEnemyAction::BasicAttack)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::EnemyAttack, 0.92f, 1.0f, InEvent.Source, true));
		}
		break;
	}

	case EBattleEventType::EnemyBuffed:
		OutRequests.Add(MakeCue(EBattleSoundCue::EnemyBuff, 0.95f));
		break;

	case EBattleEventType::BossPhaseShifted:
		OutRequests.Add(MakeCue(EBattleSoundCue::AscendTransform, 1.0f, 0.92f));
		break;

	case EBattleEventType::BossJudgmentWindup:
		OutRequests.Add(MakeCue(EBattleSoundCue::CounterWarning, 0.95f, 0.85f));
		break;

	case EBattleEventType::BossJudgmentUnleashed:
		OutRequests.Add(MakeCue(EBattleSoundCue::EnemyHeavyAttack, 1.0f, 0.88f));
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
				OutRequests.Add(MakeCue(EBattleSoundCue::CounterAttack, 1.0f));
			}

			bool bHeavy = false;
			if (InEvent.Target >= 0 && InEvent.Target < InSim.NumCombatants())
			{
				const int32 VictimMaxHP = InSim.GetCombatant(InEvent.Target).Setup.Stats.MaxHP;
				bHeavy = (VictimMaxHP > 0) && (InEvent.Amount * 5 >= VictimMaxHP);
			}
			OutRequests.Add(MakeCue(bHeavy ? EBattleSoundCue::DamageHeavy : EBattleSoundCue::DamageLight, bHeavy ? 1.0f : 0.90f));
		}
		break;
	}

	case EBattleEventType::Defended:
		OutRequests.Add(MakeCue(EBattleSoundCue::Defend, 0.92f));
		break;

	case EBattleEventType::Healed:
		OutRequests.Add(MakeCue(EBattleSoundCue::Heal, 0.90f));
		break;

	case EBattleEventType::ItemUsed:
		OutRequests.Add(MakeCue(EBattleSoundCue::Heal, 0.85f));
		break;

	case EBattleEventType::Revived:
		OutRequests.Add(MakeCue(EBattleSoundCue::Heal, 1.0f, 1.15f));
		break;

	case EBattleEventType::SpellCast:
	{
		bool bAllySpell = false;
		if (InEvent.Source >= 0 && InEvent.Source < InSim.NumCombatants())
		{
			const TArray<FBattleSpellSpec>& Spells = InSim.GetCombatant(InEvent.Source).Setup.Spells;
			if (Spells.IsValidIndex(InEvent.Index))
			{
				const EBattleSpellTarget TargetMode = Spells[InEvent.Index].Target;
				bAllySpell = (TargetMode == EBattleSpellTarget::SingleAlly || TargetMode == EBattleSpellTarget::AllAllies);
			}
		}

		if (bAllySpell)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::Heal, 0.95f, 1.08f));
		}
		else
		{
			float ElementPitch = 1.0f;
			switch (InEvent.Element)
			{
			case EBattleElement::Ember:   ElementPitch = 1.05f; break;
			case EBattleElement::Gale:    ElementPitch = 1.15f; break;
			case EBattleElement::Stone:   ElementPitch = 0.95f; break;
			case EBattleElement::Astral:  ElementPitch = 1.12f; break;
			case EBattleElement::Eclipse: ElementPitch = 0.98f; break;
			case EBattleElement::None:
			default:                      ElementPitch = 1.0f;  break;
			}
			OutRequests.Add(MakeCue(EBattleSoundCue::AscendTransform, 0.85f, ElementPitch));
		}
		break;
	}

	case EBattleEventType::StatusApplied:
	{
		const EBattleStatus Status = static_cast<EBattleStatus>(InEvent.Index);
		if (Status == EBattleStatus::Barrier || Status == EBattleStatus::Haste)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::Heal, 0.80f, 1.12f));
		}
		else if (Status == EBattleStatus::Burn || Status == EBattleStatus::Sunder)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::EnemyBuff, 0.85f, 0.92f));
		}
		break;
	}

	case EBattleEventType::StatusTicked:
		OutRequests.Add(MakeCue(EBattleSoundCue::DamageLight, 0.75f, 1.05f));
		break;

	case EBattleEventType::StatusResisted:
		OutRequests.Add(MakeCue(EBattleSoundCue::Defend, 0.85f, 1.18f));
		break;

	case EBattleEventType::Ascended:
		OutRequests.Add(MakeCue(EBattleSoundCue::AscendTransform, 1.0f));
		break;

	case EBattleEventType::AscensionEnded:
		OutRequests.Add(MakeCue(EBattleSoundCue::AscensionEnd, 0.88f));
		break;

	case EBattleEventType::MasteryLevelUp:
		OutRequests.Add(MakeCue(EBattleSoundCue::MasteryUp, 1.0f));
		break;

	case EBattleEventType::CombatantDefeated:
		OutRequests.Add(MakeCue(EBattleSoundCue::CombatantDefeated, 1.0f));
		break;

	case EBattleEventType::Victory:
		OutRequests.Add(MakeCue(EBattleSoundCue::VictoryStinger, 1.0f));
		break;

	case EBattleEventType::Defeat:
		OutRequests.Add(MakeCue(EBattleSoundCue::DefeatStinger, 1.0f));
		break;

	default:
		break;
	}
}

void FBattleAudioCuePlanner::TickChainStrike(
	const FChainStrikeRun& InRun,
	double InDisplayTime,
	bool bInAudioGuideEnabled,
	bool bInAutoStrike,
	TArray<FBattleSoundRequest>& OutRequests)
{
	if (!bInAudioGuideEnabled || bInAutoStrike || InRun.IsFinished())
	{
		return;
	}

	const FChainStrikeDefinition& Def = InRun.GetDefinition();
	const double WindowMult = FBattleBeatJudge::WindowMultiplier(InRun.GetTiming());
	const int32 CounterBeatIdx = InRun.GetCounterBeatIndex();
	const int32 MaxTrackableBeats = FMath::Min(Def.Beats.Num(), 64);

	for (int32 BeatIndex = FMath::Max(0, InRun.GetCurrentBeat()); BeatIndex < MaxTrackableBeats; ++BeatIndex)
	{
		const uint64 Bit = (1ull << static_cast<uint32>(BeatIndex));
		if ((AnticipatedBeatMask & Bit) != 0)
		{
			continue;
		}

		const FBeatDefinition& Beat = Def.Beats[BeatIndex];
		const bool bIsCounter = (BeatIndex == CounterBeatIdx);
		const double LeadSeconds = bIsCounter ? CounterAnticipationLead : NormalAnticipationLead;
		const double GoodWindowScaled = Beat.GoodWindow * WindowMult;
		const double DeltaToBeat = Beat.TargetTime - InDisplayTime;

		if (DeltaToBeat <= LeadSeconds && DeltaToBeat >= -GoodWindowScaled)
		{
			AnticipatedBeatMask |= Bit;
			OutRequests.Add(MakeCue(
				bIsCounter ? EBattleSoundCue::CounterWarning : EBattleSoundCue::BeatAnticipation,
				bIsCounter ? 0.96f : 0.72f));
		}
	}
}

void FBattleAudioCuePlanner::TickDialStrike(
	const FAscendedStrikeRun& InRun,
	double InDisplayTime,
	bool bInAudioGuideEnabled,
	bool bInAutoStrike,
	TArray<FBattleSoundRequest>& OutRequests)
{
	if (InRun.IsFinished())
	{
		bWasNeedleInZone = false;
		return;
	}

	const bool bInZoneNow = InRun.IsInZone(InRun.NeedlePosition(InDisplayTime));
	if (bInAudioGuideEnabled && !bInAutoStrike && bInZoneNow && !bWasNeedleInZone)
	{
		OutRequests.Add(MakeCue(EBattleSoundCue::DialZoneEnter, 0.75f));
	}
	bWasNeedleInZone = bInZoneNow;
}
