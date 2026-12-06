#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

class UCombatantDefinition;
class UEnemyDefinition;
class UBattleEncounterDefinition;

struct ASCENDANTGAME_API FBattleSetupBuilder
{
	static FCombatantSetup MakeHeroSetup(const UCombatantDefinition& Hero);
	static FCombatantSetup MakeEnemySetup(const UEnemyDefinition& Enemy);
	/**
	 * Party first (in order), then enemies. Fails with developer messages on null entries, empty sides,
	 * invalid EquippedChainStrike, or FBattleSetupValidator errors — validated both with the given Settings
	 * and with bTimingAssist forced on, so a player can always toggle Timing Assist safely.
	 */
	static bool Build(const UBattleEncounterDefinition& Encounter, const FBattleSettings& Settings, FBattleSetup& OutSetup, TArray<FString>& OutErrors);
};
