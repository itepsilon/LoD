#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

class UCombatantDefinition;
class UEnemyDefinition;
class UBattleEncounterDefinition;
class UCampaignDefinition;
struct FCampaignState;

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

	/**
	 * Builds a base encounter setup via Build(), then overlays campaign item catalog, pouch inventory,
	 * scaled hero stats, persisted HP/Spirit, equipped Chain Strike, and Chain Strike mastery completions.
	 * Re-validates under both Settings and bTimingAssist forced on.
	 */
	static bool BuildForCampaign(
		const UBattleEncounterDefinition& Encounter,
		const UCampaignDefinition& CampaignDef,
		const FCampaignState& CampaignState,
		const FBattleSettings& Settings,
		FBattleSetup& OutSetup,
		TArray<FString>& OutErrors);
};
