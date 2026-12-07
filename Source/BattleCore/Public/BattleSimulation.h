#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Misc/Optional.h"
#include "BattleTypes.h"
#include "BattleEvents.h"
#include "BattleTurnTimeline.h"
#include "BattleChainStrike.h"
#include "BattleAscendedStrike.h"

enum class EBattlePhase : uint8
{
	NotStarted,
	AwaitingCommand,
	ChainStrike,
	AscendedStrike,
	Victory,
	Defeat
};

enum class ECommandResult : uint8
{
	Ok,
	InvalidSetup,
	WrongPhase,
	InvalidTarget,
	InvalidItem,
	SpiritNotFull,
	AlreadyAscended
};

struct FCombatantState
{
	FCombatantSetup Setup;
	int32 HP = 0;
	int32 Spirit = 0;
	bool bDefending = false;
	int32 AscendedTurnsRemaining = 0;
	int32 BuffTurnsRemaining = 0;
	int32 ChainStrikeCompletions = 0;

	bool IsAlive() const { return HP > 0; }
	bool IsAscended() const { return AscendedTurnsRemaining > 0; }
};

/**
 * Pure-rules battle. Feed it commands; read the ordered event stream with ConsumeEvents().
 * Enemy turns resolve instantly; the presentation layer paces playback of the events.
 * Invalid commands return an error and never change state.
 */
class BATTLECORE_API FBattleSimulation
{
public:
	ECommandResult Start(const FBattleSetup& Setup, TArray<FString>* OutErrors = nullptr);

	EBattlePhase GetPhase() const { return Phase; }
	bool IsOver() const { return Phase == EBattlePhase::Victory || Phase == EBattlePhase::Defeat; }
	int32 GetActiveCombatant() const { return Active; }
	int32 NumCombatants() const { return Combatants.Num(); }
	const FCombatantState& GetCombatant(int32 Index) const;
	TArray<int32> PreviewTurnOrder(int32 Count = BattleRules::TurnPreviewLength) const;
	const FBattleSettings& GetSettings() const { return Settings; }
	int32 GetStrikeTarget() const { return StrikeTarget; }
	/** Active Chain Strike run, or nullptr outside the ChainStrike phase. */
	const FChainStrikeRun* GetActiveChainRun() const;
	/** Active Ascended Strike run, or nullptr outside the AscendedStrike phase. */
	const FAscendedStrikeRun* GetActiveDialRun() const;
	const TArray<FBattleInventorySlot>& GetInventory() const { return Inventory; }
	const TArray<FBattleItemSpec>& GetItemCatalog() const { return ItemCatalog; }
	const FBattleItemSpec* FindItemSpec(FName InItemId) const;
	int32 FindItemCatalogIndex(FName InItemId) const;
	bool CanUseItemOnTarget(int32 InSlotIndex, int32 InTargetIndex) const;
	bool HasAnyUsableItem() const;
	/**
	 * Changes accessibility settings between turns. Allowed only in AwaitingCommand (else WrongPhase).
	 * Returns InvalidSetup (and changes nothing) if the offset is non-finite or outside +/-MaxInputLatencyOffset,
	 * or if any party Chain Strike would fail FBattleSetupValidator under the new settings. Seed is never changed.
	 */
	ECommandResult UpdateAccessibility(double InputLatencyOffset, bool bTimingAssist, bool bAutoStrike);

	/** Party turn: Chain Strike (or Ascended Strike while Ascended) against a living enemy. */
	ECommandResult Attack(int32 TargetIndex);
	ECommandResult Defend();
	ECommandResult Ascend();
	ECommandResult UseItem(int32 InSlotIndex, int32 InTargetIndex = INDEX_NONE);

	/** Timed input. Time is seconds since the current strike began (as shown on screen). */
	ECommandResult StrikePress(double Time);
	/** Call every frame during a strike so expired windows are judged. */
	ECommandResult AdvanceTime(double Time);

	TArray<FBattleEvent> ConsumeEvents();

private:
	FBattleEvent& Emit(EBattleEventType Type, int32 Source = INDEX_NONE, int32 Target = INDEX_NONE, int32 Amount = 0);
	FTimingSettings MakeTimingSettings() const;
	TArray<int32> LivingIndices(EBattleSide Side) const;
	int32 EffectiveAttack(int32 Index) const;
	int32 EffectiveDefense(int32 Index) const;
	int32 ComputeDamage(int32 Source, int32 Target, float MoveMultiplier, float QualityMultiplier);
	void ApplyDamage(int32 Source, int32 Target, int32 Amount);
	void AddSpirit(int32 Index, int32 Amount);
	bool CheckBattleEnd();
	void BeginNextTurn();
	void RunEnemyTurn(int32 EnemyIndex);
	void EndPartyTurn(bool bCountAscensionTurn);
	void ProcessChainJudgements(const TArray<FBeatJudgement>& Judgements);
	void FinishChainStrike();
	void ProcessDialJudgements(const TArray<FDialJudgement>& Judgements);
	void FinishAscendedStrike();

	TArray<FCombatantState> Combatants;
	FBattleTurnTimeline Timeline;
	FRandomStream Stream;
	FBattleSettings Settings;
	EBattlePhase Phase = EBattlePhase::NotStarted;
	int32 Active = INDEX_NONE;
	int32 StrikeTarget = INDEX_NONE;
	bool bCounterPending = false;
	TOptional<FChainStrikeRun> ChainRun;
	TOptional<FAscendedStrikeRun> DialRun;
	int32 DialHitsLanded = 0;
	TArray<FBattleItemSpec> ItemCatalog;
	TArray<FBattleInventorySlot> Inventory;
	TArray<FBattleEvent> PendingEvents;
};
