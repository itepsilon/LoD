#include "UI/BattleText.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleTextSpec, "Ascendant.Game.Text", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleTextSpec)

void FBattleTextSpec::Define()
{
	It(TEXT("registers BattleUI idempotently and resolves every declared key"), [this]()
	{
		BattleText::RegisterStringTable();
		BattleText::RegisterStringTable();

		TestEqual(TEXT("table id"), BattleText::TableId(), FName(TEXT("BattleUI")));
		TestFalse(TEXT("missing key reports false"), BattleText::HasKey(TEXT("NonExistent_Key_For_Test")));

		const TArray<const TCHAR*>& Keys = BattleText::AllKeys();
		TestTrue(TEXT("has at least 50 keys"), Keys.Num() >= 50);
		for (const TCHAR* Key : Keys)
		{
			TestTrue(FString::Printf(TEXT("HasKey %s"), Key), BattleText::HasKey(Key));
			const FText Resolved = BattleText::Get(Key);
			TestFalse(FString::Printf(TEXT("non-empty %s"), Key), Resolved.IsEmpty());
			TestTrue(FString::Printf(TEXT("from string table %s"), Key), Resolved.IsFromStringTable());
		}
	});

	It(TEXT("formats parameterized strings with localized numbers"), [this]()
	{
		const FText Formatted = BattleText::Format(TEXT("Victory_XP"), { FText::AsNumber(120) });
		TestTrue(TEXT("contains 120"), Formatted.ToString().Contains(TEXT("120")));
		TestTrue(TEXT("contains XP"), Formatted.ToString().Contains(TEXT("XP")));

		const FText DialHits = BattleText::Format(TEXT("Label_DialHits"), { FText::AsNumber(3), FText::AsNumber(5) });
		TestTrue(TEXT("contains 3 and 5"), DialHits.ToString().Contains(TEXT("3")) && DialHits.ToString().Contains(TEXT("5")));

		const FText PercentText = BattleText::Format(TEXT("Options_PercentValue"), { FText::AsNumber(85) });
		TestEqual(TEXT("percent formatted"), PercentText.ToString(), FString(TEXT("85%")));
	});
}

#endif
