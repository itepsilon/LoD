#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

/** Checks a battle setup before simulation. Messages are developer-facing diagnostics. */
struct BATTLECORE_API FBattleSetupValidator
{
	/** Returns true when valid. OutErrors is reset and filled with one message per problem. */
	static bool Validate(const FBattleSetup& Setup, TArray<FString>& OutErrors);
};
