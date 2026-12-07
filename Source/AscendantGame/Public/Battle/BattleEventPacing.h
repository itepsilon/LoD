#pragma once

#include "CoreMinimal.h"
#include "BattleEvents.h"
#include "BattleEventPacing.generated.h"

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FBattleEventPacing
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Pacing") float BattleStarted = 1.2f;
	UPROPERTY(EditAnywhere, Category="Pacing") float TurnStarted = 0.45f;
	UPROPERTY(EditAnywhere, Category="Pacing") float EnemyActionChosen = 0.55f;
	UPROPERTY(EditAnywhere, Category="Pacing") float EnemyBuffed = 0.8f;
	UPROPERTY(EditAnywhere, Category="Pacing") float EnemyBuffEnded = 0.3f;
	UPROPERTY(EditAnywhere, Category="Pacing") float DamageDealt = 0.45f;
	UPROPERTY(EditAnywhere, Category="Pacing") float Healed = 0.5f;
	UPROPERTY(EditAnywhere, Category="Pacing") float Defended = 0.6f;
	UPROPERTY(EditAnywhere, Category="Pacing") float ItemUsed = 0.55f;
	UPROPERTY(EditAnywhere, Category="Pacing") float Revived = 0.70f;
	UPROPERTY(EditAnywhere, Category="Pacing") float SpellCast = 0.75f;
	UPROPERTY(EditAnywhere, Category="Pacing") float StatusTicked = 0.45f;
	UPROPERTY(EditAnywhere, Category="Pacing") float Ascended = 1.6f;
	UPROPERTY(EditAnywhere, Category="Pacing") float AscensionEnded = 0.8f;
	UPROPERTY(EditAnywhere, Category="Pacing") float CombatantDefeated = 0.9f;
	UPROPERTY(EditAnywhere, Category="Pacing") float StrikeEnded = 0.7f;   // ChainStrikeEnded and AscendedStrikeEnded
	UPROPERTY(EditAnywhere, Category="Pacing") float MasteryLevelUp = 1.0f;
	UPROPERTY(EditAnywhere, Category="Pacing") float BattleEnded = 0.5f;   // Victory and Defeat
	UPROPERTY(EditAnywhere, Category="Pacing") float SafetyTimeout = 4.0f;

	/** Minimum presentation time; every other event type is 0. */
	float MinDuration(EBattleEventType Type) const;

	/** All durations 0, SafetyTimeout kept: for fast tests/auto-play. */
	static FBattleEventPacing Instant();
};
