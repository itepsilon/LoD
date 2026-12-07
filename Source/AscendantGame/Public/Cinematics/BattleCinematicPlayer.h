#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BattleCinematicPlayer.generated.h"

class ABattleDirector;
class AActor;
class ALevelSequenceActor;
class UBattleEncounterDefinition;
class ULevelSequence;
class ULevelSequencePlayer;
class UWorld;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBattleCinematicStateChanged, bool /*bActive*/);

/**
 * Thin UE runtime controller for Sequencer Ascension transformation cinematics.
 */
UCLASS(Transient)
class ASCENDANTGAME_API UBattleCinematicPlayer : public UObject
{
	GENERATED_BODY()

public:
	void InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter);
	bool StartAscendCinematic(
		ABattleDirector& InDirector,
		int32 InHeroCombatantIndex,
		const FTransform& InHeroSlotTransform,
		const FLinearColor& InHeroTint);
	void TickCinematic(float InUndilatedDeltaSeconds);
	void SkipActiveCinematic();
	void Shutdown();

	bool IsCinematicActive() const { return bCinematicActive; }
	bool IsHoldingPresentation() const { return bCinematicActive || ActiveHoldId != INDEX_NONE; }
	ULevelSequence* GetActiveSequence() const { return ActiveSequence.Get(); }
	FTransform GetActiveTransformOrigin() const { return ActiveTransformOrigin; }
	int32 GetPreloadedSequenceCount() const { return PreloadedSequences.Num(); }

	FOnBattleCinematicStateChanged OnCinematicStateChanged;

private:
	ULevelSequence* ResolveAscendSequenceForHero(int32 InHeroCombatantIndex) const;
	void FinishCinematicInternal(bool bRestoreViewTarget);

	TWeakObjectPtr<UWorld> CachedWorld;
	TWeakObjectPtr<const UBattleEncounterDefinition> CachedEncounter;
	TWeakObjectPtr<ABattleDirector> ActiveDirector;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULevelSequence>> PreloadedSequences;

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequence> ActiveSequence;

	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> ActiveSequenceActor;

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequencePlayer> ActiveSequencePlayer;

	UPROPERTY(Transient)
	TObjectPtr<AActor> ActiveKeyLightActor;

	FTransform ActiveTransformOrigin = FTransform::Identity;
	int32 ActiveHoldId = INDEX_NONE;
	float ElapsedSeconds = 0.0f;
	float ExpectedDurationSeconds = 0.0f;
	bool bCinematicActive = false;
};
