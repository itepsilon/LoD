#include "BattleDamage.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleDamageSpec, "Ascendant.BattleCore.Damage", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleDamageSpec)

void FBattleDamageSpec::Define()
{
	Describe(TEXT("Compute"), [this]()
	{
		It(TEXT("subtracts defense from scaled attack"), [this]()
		{
			TestEqual(TEXT("damage"), FBattleDamage::Compute(30, 10, 1.0f, 1.0f, 1.0f), 20);
		});

		It(TEXT("applies the quality multiplier before defense and rounds half up"), [this]()
		{
			// 30 * 1.25 = 37.5; 37.5 - 10 = 27.5 -> 28
			TestEqual(TEXT("damage"), FBattleDamage::Compute(30, 10, 1.0f, 1.25f, 1.0f), 28);
		});

		It(TEXT("applies the move multiplier"), [this]()
		{
			// 20 * 1.6 = 32; 32 - 10 = 22
			TestEqual(TEXT("damage"), FBattleDamage::Compute(20, 10, 1.6f, 1.0f, 1.0f), 22);
		});

		It(TEXT("applies variance after defense"), [this]()
		{
			TestEqual(TEXT("low"), FBattleDamage::Compute(30, 10, 1.0f, 1.0f, 0.9f), 18);
			TestEqual(TEXT("high"), FBattleDamage::Compute(30, 10, 1.0f, 1.0f, 1.1f), 22);
		});

		It(TEXT("never deals less than 1"), [this]()
		{
			TestEqual(TEXT("defense exceeds attack"), FBattleDamage::Compute(5, 50, 1.0f, 1.0f, 1.0f), 1);
			TestEqual(TEXT("zero attack"), FBattleDamage::Compute(0, 0, 1.0f, 1.0f, 1.0f), 1);
		});
	});

	Describe(TEXT("RollVariance"), [this]()
	{
		It(TEXT("stays within 90 and 110 percent"), [this]()
		{
			FRandomStream Stream(1234);
			for (int32 Roll = 0; Roll < 1000; ++Roll)
			{
				const float Variance = FBattleDamage::RollVariance(Stream);
				if (Variance < 0.9f || Variance > 1.1f)
				{
					AddError(FString::Printf(TEXT("variance %f out of range"), Variance));
					return;
				}
			}
		});

		It(TEXT("is deterministic for a given seed"), [this]()
		{
			FRandomStream First(77);
			FRandomStream Second(77);
			for (int32 Roll = 0; Roll < 20; ++Roll)
			{
				TestEqual(TEXT("same roll"), FBattleDamage::RollVariance(First), FBattleDamage::RollVariance(Second));
			}
		});
	});
}

#endif
