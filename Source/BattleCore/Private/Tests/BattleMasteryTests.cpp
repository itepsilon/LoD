#include "BattleMastery.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleMasterySpec, "Ascendant.BattleCore.Mastery", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleMasterySpec)

void FBattleMasterySpec::Define()
{
	It(TEXT("maps completions to levels at 10, 25 and 50"), [this]()
	{
		TestEqual(TEXT("0"), FBattleMastery::LevelForCompletions(0), 1);
		TestEqual(TEXT("9"), FBattleMastery::LevelForCompletions(9), 1);
		TestEqual(TEXT("10"), FBattleMastery::LevelForCompletions(10), 2);
		TestEqual(TEXT("24"), FBattleMastery::LevelForCompletions(24), 2);
		TestEqual(TEXT("25"), FBattleMastery::LevelForCompletions(25), 3);
		TestEqual(TEXT("49"), FBattleMastery::LevelForCompletions(49), 3);
		TestEqual(TEXT("50"), FBattleMastery::LevelForCompletions(50), 4);
		TestEqual(TEXT("500"), FBattleMastery::LevelForCompletions(500), 4);
	});

	It(TEXT("adds 10 percent per level above 1"), [this]()
	{
		TestEqual(TEXT("level 1"), FBattleMastery::BonusForLevel(1), 0.0f, 1e-6f);
		TestEqual(TEXT("level 4"), FBattleMastery::BonusForLevel(4), 0.3f, 1e-6f);
	});

	It(TEXT("computes Spirit per beat"), [this]()
	{
		TestEqual(TEXT("good L1"), FBattleMastery::SpiritForBeat(10, EBeatResult::Good, 1), 10);
		TestEqual(TEXT("perfect L1"), FBattleMastery::SpiritForBeat(10, EBeatResult::Perfect, 1), 15);
		TestEqual(TEXT("good L3"), FBattleMastery::SpiritForBeat(10, EBeatResult::Good, 3), 12);
		TestEqual(TEXT("perfect L3"), FBattleMastery::SpiritForBeat(10, EBeatResult::Perfect, 3), 18);
		TestEqual(TEXT("good L4"), FBattleMastery::SpiritForBeat(10, EBeatResult::Good, 4), 13);
		TestEqual(TEXT("miss"), FBattleMastery::SpiritForBeat(10, EBeatResult::Miss, 4), 0);
	});
}

#endif
