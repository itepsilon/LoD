#pragma once

#include "CoreMinimal.h"
#include "BattleElements.h"

/** Tunable rule constants. Values come from the battle system design spec. */
namespace BattleRules
{
	inline constexpr int32 InitiativeThreshold = 100;
	inline constexpr int32 MaxSpirit = 100;
	inline constexpr int32 AscensionTurns = 3;
	inline constexpr float AscensionStatMultiplier = 1.5f;
	inline constexpr float PerfectQualityMultiplier = 1.25f;
	inline constexpr float GoodQualityMultiplier = 1.0f;
	inline constexpr float PerfectSpiritMultiplier = 1.5f;
	inline constexpr float DefendDamageMultiplier = 0.5f;
	inline constexpr float DefendHealFraction = 0.1f;
	inline constexpr double TimingAssistWindowMultiplier = 1.5;
	inline constexpr double MaxInputLatencyOffset = 0.1;
	inline constexpr double JudgeEpsilon = 1e-9;
	inline constexpr float EnemyBasicMultiplier = 1.0f;
	inline constexpr float EnemyStrongMultiplier = 1.6f;
	inline constexpr float EnemyBuffAttackMultiplier = 1.25f;
	inline constexpr int32 EnemyBuffTurns = 2;
	inline constexpr float MinDamageVariance = 0.9f;
	inline constexpr float MaxDamageVariance = 1.1f;
	inline constexpr int32 MasteryThresholds[] = { 10, 25, 50 };
	inline constexpr float MasteryBonusPerLevel = 0.1f;
	inline constexpr int32 TurnPreviewLength = 8;
	inline constexpr int32 MaxPouchItems = 32;
	inline constexpr int32 MaxHeroLevel = 10;
	inline constexpr float ElementWeakMultiplier = 1.5f;
	inline constexpr float ElementResistMultiplier = 0.5f;
	inline constexpr float BurnMaxHPFraction = 0.08f;
	inline constexpr float BarrierDamageMultiplier = 0.65f;
	inline constexpr float SunderDefenseMultiplier = 0.70f;
	inline constexpr float HasteSpeedMultiplier = 1.30f;
	inline constexpr int32 DefaultStatusTurns = 2;
	inline constexpr float ElementWardDamageMultiplier = 0.65f;
}

enum class EBattleItemEffect : uint8
{
	HealHP,
	RestoreSpirit,
	ReviveAlly,
	PartyHealHP,
	RestoreMP
};

enum class EBattleSpellTarget : uint8
{
	SingleEnemy,
	AllEnemies,
	SingleAlly,
	AllAllies
};

struct FBattleSpellSpec
{
	FName Id;
	EBattleElement Element = EBattleElement::None;
	EBattleSpellTarget Target = EBattleSpellTarget::SingleEnemy;
	int32 MPCost = 0;
	float DamageMultiplier = 0.0f;
	int32 HealAmount = 0;
	EBattleStatus InflictStatus = EBattleStatus::None;
	int32 StatusTurns = BattleRules::DefaultStatusTurns;
};

struct FBattleItemSpec
{
	FName Id;
	EBattleItemEffect Effect = EBattleItemEffect::HealHP;
	int32 Potency = 0;
};

struct FBattleInventorySlot
{
	FName ItemId;
	int32 Quantity = 0;
};

enum class EBattleSide : uint8
{
	Party,
	Enemy
};

enum class EBeatResult : uint8
{
	Perfect,
	Good,
	Miss
};

struct FCombatantStats
{
	int32 MaxHP = 1;
	int32 Attack = 0;
	int32 Defense = 0;
	int32 Speed = 1;
	int32 MaxMP = 0;
};

/** One timed press inside a Chain Strike. Times are seconds since the Chain Strike began. */
struct FBeatDefinition
{
	double TargetTime = 0.0;
	double PerfectWindow = 0.05;
	double GoodWindow = 0.12;
	float DamageMultiplier = 1.0f;
	int32 SpiritGain = 0;
	FName AnimCueTag = NAME_None;
};

struct FChainStrikeDefinition
{
	FName Id;
	TArray<FBeatDefinition> Beats;
};

/** Highlighted arc on the Ascended Strike dial, as fractions of one revolution: 0 <= Start < End <= 1. */
struct FDialZone
{
	float Start = 0.0f;
	float End = 0.0f;
};

struct FAscendedStrikeDefinition
{
	double SweepPeriod = 1.2;
	TArray<FDialZone> Zones;
	int32 MaxPresses = 5;
	float MoveMultiplier = 0.8f;
};

struct FEnemyBehavior
{
	float BasicWeight = 1.0f;
	float StrongWeight = 0.0f;
	float BuffWeight = 0.0f;
	/** Chance (0..1) that a Chain Strike targeting this enemy contains a Counter Beat. */
	float CounterChance = 0.0f;
};

struct FBossPhaseSpec
{
	float MaxHPPercentThreshold = 1.0f;
	EBattleElement Element = EBattleElement::None;
	FEnemyBehavior Behavior;
	float JudgmentWeight = 0.0f;
	EBattleStatus StrongAttackStatus = EBattleStatus::None;
	int32 BonusAttack = 0;
	int32 BonusSpeed = 0;
};

struct FBossJudgmentSpec
{
	float DamageMultiplier = 1.45f;
	int32 CooldownTurns = 2;
};

struct BATTLECORE_API FCombatantPassives
{
	uint8 WardElementMask = 0;
	uint8 ImmuneStatusMask = 0;
	float SpiritGainMultiplier = 1.0f;
	float SpellPowerMultiplier = 1.0f;

	bool HasElementWard(EBattleElement InElement) const;
	void AddElementWard(EBattleElement InElement);
	bool IsImmuneToStatus(EBattleStatus InStatus) const;
	void AddStatusImmunity(EBattleStatus InStatus);
};

struct FCombatantSetup
{
	FName Id;
	EBattleSide Side = EBattleSide::Party;
	FCombatantStats Stats;
	EBattleElement Element = EBattleElement::None;
	FCombatantPassives Passives;

	// Party only
	FChainStrikeDefinition ChainStrike;
	int32 ChainStrikeCompletions = 0;
	FAscendedStrikeDefinition AscendedStrike;
	int32 InitialHP = INDEX_NONE;
	int32 InitialMP = INDEX_NONE;
	int32 InitialSpirit = 0;
	TArray<FBattleSpellSpec> Spells;

	// Enemy only
	FEnemyBehavior Behavior;
	int32 XPReward = 0;
	EBattleStatus StrongAttackStatus = EBattleStatus::None;
	TArray<FBossPhaseSpec> BossPhases;
	FBossJudgmentSpec BossJudgment;
	bool IsBoss() const { return Side == EBattleSide::Enemy && !BossPhases.IsEmpty(); }
};

struct FBattleSettings
{
	int32 Seed = 0;
	/** Seconds subtracted from every press timestamp to compensate display/controller lag. */
	double InputLatencyOffset = 0.0;
	/** Accessibility: widens all timing windows and dial zones. */
	bool bTimingAssist = false;
	/** Accessibility: every beat is judged Good and every dial zone is hit automatically. */
	bool bAutoStrike = false;
};

struct FBattleSetup
{
	TArray<FCombatantSetup> Combatants;
	FBattleSettings Settings;
	TArray<FBattleItemSpec> ItemCatalog;
	TArray<FBattleInventorySlot> Inventory;
};
