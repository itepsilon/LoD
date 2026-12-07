#include "Battle/BattleEventPacing.h"

float FBattleEventPacing::MinDuration(EBattleEventType Type) const
{
	float Raw = 0.0f;
	switch (Type)
	{
	case EBattleEventType::BattleStarted:
		Raw = BattleStarted;
		break;
	case EBattleEventType::TurnStarted:
		Raw = TurnStarted;
		break;
	case EBattleEventType::EnemyActionChosen:
		Raw = EnemyActionChosen;
		break;
	case EBattleEventType::EnemyBuffed:
	case EBattleEventType::BossPhaseShifted:
	case EBattleEventType::BossJudgmentWindup:
		Raw = EnemyBuffed;
		break;
	case EBattleEventType::EnemyBuffEnded:
		Raw = EnemyBuffEnded;
		break;
	case EBattleEventType::DamageDealt:
		Raw = DamageDealt;
		break;
	case EBattleEventType::Healed:
		Raw = Healed;
		break;
	case EBattleEventType::Defended:
		Raw = Defended;
		break;
	case EBattleEventType::ItemUsed:
		Raw = ItemUsed;
		break;
	case EBattleEventType::Revived:
		Raw = Revived;
		break;
	case EBattleEventType::SpellCast:
	case EBattleEventType::BossJudgmentUnleashed:
		Raw = SpellCast;
		break;
	case EBattleEventType::StatusTicked:
		Raw = StatusTicked;
		break;
	case EBattleEventType::Ascended:
		Raw = Ascended;
		break;
	case EBattleEventType::AscensionEnded:
		Raw = AscensionEnded;
		break;
	case EBattleEventType::CombatantDefeated:
		Raw = CombatantDefeated;
		break;
	case EBattleEventType::ChainStrikeEnded:
	case EBattleEventType::AscendedStrikeEnded:
		Raw = StrikeEnded;
		break;
	case EBattleEventType::MasteryLevelUp:
		Raw = MasteryLevelUp;
		break;
	case EBattleEventType::Victory:
	case EBattleEventType::Defeat:
		Raw = BattleEnded;
		break;
	default:
		Raw = 0.0f;
		break;
	}
	return FMath::Max(0.0f, Raw);
}

FBattleEventPacing FBattleEventPacing::Instant()
{
	FBattleEventPacing Pacing;
	Pacing.BattleStarted = 0.0f;
	Pacing.TurnStarted = 0.0f;
	Pacing.EnemyActionChosen = 0.0f;
	Pacing.EnemyBuffed = 0.0f;
	Pacing.EnemyBuffEnded = 0.0f;
	Pacing.DamageDealt = 0.0f;
	Pacing.Healed = 0.0f;
	Pacing.Defended = 0.0f;
	Pacing.ItemUsed = 0.0f;
	Pacing.Revived = 0.0f;
	Pacing.SpellCast = 0.0f;
	Pacing.StatusTicked = 0.0f;
	Pacing.Ascended = 0.0f;
	Pacing.AscensionEnded = 0.0f;
	Pacing.CombatantDefeated = 0.0f;
	Pacing.StrikeEnded = 0.0f;
	Pacing.MasteryLevelUp = 0.0f;
	Pacing.BattleEnded = 0.0f;
	return Pacing;
}
