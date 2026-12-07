#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

/**
 * Field usage per event type (unused fields keep their defaults):
 *  BattleStarted        -
 *  TurnStarted          Source = acting combatant
 *  EnemyActionChosen    Source = enemy, Target = targeted hero (or INDEX_NONE for Buff / JudgmentWindup), Index = (int32)EEnemyAction
 *  EnemyBuffed          Source = enemy, Amount = buff turns
 *  EnemyBuffEnded       Source = enemy
 *  ChainStrikeBegan     Source = hero, Target = enemy, Amount = beat count
 *  CounterBeatScheduled Source = enemy, Target = hero, Index = beat index
 *  BeatJudged           Source = hero, Target = enemy, Index = beat index, BeatResult, bFlag = is counter beat
 *  ChainStrikeEnded     Source = hero, Target = enemy, Amount = beats landed, bFlag = complete
 *  MasteryLevelUp       Source = hero, Amount = new mastery level
 *  AscendedStrikeBegan  Source = hero, Target = enemy, Amount = max presses
 *  DialJudged           Source = hero, Target = enemy, Index = press index, bFlag = hit
 *  AscendedStrikeEnded  Source = hero, Target = enemy, Amount = hits
 *  DamageDealt          Source = attacker, Target = victim, Amount = damage, Element, Affinity
 *  Healed               Source = healer, Target = healed, Amount = HP restored
 *  SpiritChanged        Source = hero, Amount = new Spirit value
 *  MPChanged            Source = hero, Amount = new MP value
 *  SpellCast            Source = hero, Target = target combatant (or INDEX_NONE for AoE), Amount = MP cost, Index = spell index, Element
 *  StatusApplied        Source = applier, Target = recipient, Amount = turns granted, Index = (int32)EBattleStatus
 *  StatusTicked         Source = combatant, Target = combatant, Amount = tick amount, Index = (int32)EBattleStatus, Element, Affinity
 *  StatusExpired        Source = combatant, Target = combatant, Index = (int32)EBattleStatus
 *  StatusResisted       Source = applier, Target = immune target, Amount = 0, Index = (int32)EBattleStatus
 *  Defended             Source = hero
 *  ItemUsed             Source = user, Target = target combatant (or INDEX_NONE for PartyHealHP), Index = item catalog index
 *  Revived              Source = user, Target = revived combatant, Amount = HP restored
 *  Ascended             Source = hero, Amount = Ascended turns granted
 *  AscensionEnded       Source = hero
 *  BossPhaseShifted     Source = boss, Target = boss, Amount = 1-based phase number, Index = 0-based phase index, Element = new active element
 *  BossJudgmentWindup   Source = boss, Target = INDEX_NONE, Element = active element
 *  BossJudgmentUnleashed Source = boss, Target = INDEX_NONE, Element = active element
 *  CombatantDefeated    Source = attacker, Target = defeated combatant
 *  Victory              Amount = total XP
 *  Defeat               -
 */
enum class EBattleEventType : uint8
{
	BattleStarted,
	TurnStarted,
	EnemyActionChosen,
	EnemyBuffed,
	EnemyBuffEnded,
	ChainStrikeBegan,
	CounterBeatScheduled,
	BeatJudged,
	ChainStrikeEnded,
	MasteryLevelUp,
	AscendedStrikeBegan,
	DialJudged,
	AscendedStrikeEnded,
	DamageDealt,
	Healed,
	SpiritChanged,
	MPChanged,
	SpellCast,
	StatusApplied,
	StatusTicked,
	StatusExpired,
	StatusResisted,
	Defended,
	ItemUsed,
	Revived,
	Ascended,
	AscensionEnded,
	BossPhaseShifted,
	BossJudgmentWindup,
	BossJudgmentUnleashed,
	CombatantDefeated,
	Victory,
	Defeat
};

struct FBattleEvent
{
	EBattleEventType Type = EBattleEventType::BattleStarted;
	int32 Source = INDEX_NONE;
	int32 Target = INDEX_NONE;
	int32 Amount = 0;
	EBeatResult BeatResult = EBeatResult::Miss;
	bool bFlag = false;
	int32 Index = INDEX_NONE;
	EBattleElement Element = EBattleElement::None;
	EAffinityResult Affinity = EAffinityResult::Neutral;
};
