#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "VFX/BattleVfxCuePlanner.h"
#include "BattleVfxPlayer.generated.h"

class ABattleCombatantActor;
class UBattleEncounterDefinition;
class UWorld;

UCLASS()
class ASCENDANTGAME_API UBattleVfxPlayer : public UObject
{
	GENERATED_BODY()

public:
	void InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter);
	void Shutdown(TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors);

	void HandleBattleEvent(
		const FBattleEvent& InEvent,
		const FBattleSimulation& InSim,
		TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors);

	int32 GetTriggeredBurstCount(EBattleVfxCue InCue) const;
	int32 GetPreloadedSystemCount() const { return PreloadedSystems.Num(); }
	bool IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const;

	static void ApplyTintIfSupported(class UNiagaraComponent* InComponent, const FLinearColor& InTint);

private:
	bool CanSpawnNiagara() const;
	UNiagaraSystem* ResolveSystemForBurst(const FBattleVfxSpawnRequest& InRequest) const;

	TWeakObjectPtr<UWorld> CachedWorld;

	UPROPERTY(Transient)
	TObjectPtr<UBattleJuiceTheme> ActiveTheme;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraSystem>> PreloadedSystems;

	TArray<FCombatantJuiceOverrides> CombatantOverrides;
	FBattleVfxCuePlanner Planner;
	TArray<FBattleVfxCombatantAnchor> ScratchAnchors;
	TArray<FBattleVfxSpawnRequest> ScratchBursts;
	TArray<FBattleAuraChange> ScratchAuraChanges;
	TMap<EBattleVfxCue, int32> TriggeredBurstCounts;
};
