#pragma once

#include "CoreMinimal.h"
#include "Internationalization/Text.h"

namespace BattleText
{
	/** String Table id and namespace: "BattleUI". */
	ASCENDANTGAME_API FName TableId();
	/** Registers Content/Localization/StringTables/BattleUI.csv (LOCTABLE_FROMFILE_GAME). Safe to call repeatedly. */
	ASCENDANTGAME_API void RegisterStringTable();
	ASCENDANTGAME_API bool HasKey(const TCHAR* Key);
	ASCENDANTGAME_API FText Get(const TCHAR* Key);
	ASCENDANTGAME_API FText Format(const TCHAR* Key, FFormatOrderedArguments Args);
	/** Every key the code uses; tests assert each exists in the CSV. */
	ASCENDANTGAME_API const TArray<const TCHAR*>& AllKeys();
}
