#pragma once

#include "CoreMinimal.h"
#include "BattleSimulation.h"
#include "Containers/ArrayView.h"
#include "Data/BattleJuiceTheme.h"

struct ASCENDANTGAME_API FBattleVfxCombatantAnchor
{
	FVector BaseLocation = FVector::ZeroVector;
	FVector FocusLocation = FVector::ZeroVector;
	FLinearColor BaseTint = FLinearColor::White;
};

struct ASCENDANTGAME_API FBattleVfxSpawnRequest
{
	EBattleVfxCue Cue = EBattleVfxCue::GoodHit;
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float Scale = 1.0f;
	FLinearColor Tint = FLinearColor::White;
	int32 TargetCombatant = INDEX_NONE;
	bool bAllowHitVfxOverride = false;
};

struct ASCENDANTGAME_API FBattleAuraChange
{
	int32 CombatantIndex = INDEX_NONE;
	EBattleVfxCue AuraCue = EBattleVfxCue::AscensionAura;
	bool bActive = false;
	FLinearColor Tint = FLinearColor::White;
};

/**
 * Pure-C++ UObject-free planner for one-shot world-space Niagara bursts and persistent combatant aura loops.
 */
class ASCENDANTGAME_API FBattleVfxCuePlanner
{
public:
	void Reset(int32 InNumCombatants = 0);

	void PlanForEvent(
		const FBattleEvent& InEvent,
		const FBattleSimulation& InSim,
		TConstArrayView<FBattleVfxCombatantAnchor> InAnchors,
		TArray<FBattleVfxSpawnRequest>& OutBursts,
		TArray<FBattleAuraChange>& OutAuraChanges);

	bool IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const;

	static FLinearColor ColorForElement(EBattleElement InElement);

private:
	static uint8 AuraBit(EBattleVfxCue InAuraCue);
	static FRotator OrientationFromTo(const FVector& From, const FVector& To);
	static FBattleVfxCombatantAnchor SafeAnchor(TConstArrayView<FBattleVfxCombatantAnchor> InAnchors, int32 InIndex);

	void EnsureCapacity(int32 InCombatantIndex);
	bool IsPresentedAlive(int32 InCombatantIndex, const FBattleSimulation& InSim) const;
	void SetAuraState(
		int32 InCombatantIndex,
		EBattleVfxCue InAuraCue,
		bool bInActive,
		const FLinearColor& InTint,
		TArray<FBattleAuraChange>& OutAuraChanges,
		bool bInForceEmit = false);
	void EndJudgmentWindupAura(int32 InCombatantIndex, TArray<FBattleAuraChange>& OutAuraChanges);
	void ClearAllAurasForCombatant(int32 InCombatantIndex, TArray<FBattleAuraChange>& OutAuraChanges);

	TArray<uint8> ActiveAuraMasks;
	TArray<bool> EnemyBuffAuraActive;
	TArray<bool> JudgmentWindupAuraActive;
	TArray<bool> PresentedAlive;
	bool bPendingCounterRetaliation = false;
};
