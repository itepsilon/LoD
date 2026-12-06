#include "BattleEnemyBrain.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleEnemyBrainSpec, "Ascendant.BattleCore.EnemyBrain", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleEnemyBrainSpec)

void FBattleEnemyBrainSpec::Define()
{
	It(TEXT("only picks actions with weight"), [this]()
	{
		FRandomStream Stream(5);
		FEnemyBehavior StrongOnly;
		StrongOnly.BasicWeight = 0.0f;
		StrongOnly.StrongWeight = 1.0f;
		for (int32 Roll = 0; Roll < 200; ++Roll)
		{
			if (FBattleEnemyBrain::ChooseAction(StrongOnly, Stream) != EEnemyAction::StrongAttack)
			{
				AddError(TEXT("picked an action with zero weight"));
				return;
			}
		}
	});

	It(TEXT("follows the weight distribution"), [this]()
	{
		FRandomStream Stream(99);
		FEnemyBehavior Mixed;
		Mixed.BasicWeight = 1.0f;
		Mixed.StrongWeight = 1.0f;
		Mixed.BuffWeight = 2.0f;
		int32 Counts[3] = { 0, 0, 0 };
		const int32 Rolls = 10000;
		for (int32 Roll = 0; Roll < Rolls; ++Roll)
		{
			++Counts[static_cast<int32>(FBattleEnemyBrain::ChooseAction(Mixed, Stream))];
		}
		const float Total = static_cast<float>(Rolls);
		TestEqual(TEXT("basic ~25%"), static_cast<float>(Counts[0]) / Total, 0.25f, 0.03f);
		TestEqual(TEXT("strong ~25%"), static_cast<float>(Counts[1]) / Total, 0.25f, 0.03f);
		TestEqual(TEXT("buff ~50%"), static_cast<float>(Counts[2]) / Total, 0.5f, 0.03f);
	});

	It(TEXT("targets only living party members"), [this]()
	{
		FRandomStream Stream(3);
		const TArray<int32> Living = { 0, 2 };
		for (int32 Roll = 0; Roll < 100; ++Roll)
		{
			const int32 Target = FBattleEnemyBrain::ChooseTarget(Living, Stream);
			if (!Living.Contains(Target))
			{
				AddError(TEXT("targeted a non-living slot"));
				return;
			}
		}
		TestEqual(TEXT("empty"), FBattleEnemyBrain::ChooseTarget(TArray<int32>(), Stream), static_cast<int32>(INDEX_NONE));
	});

	It(TEXT("uses the spec move multipliers"), [this]()
	{
		TestEqual(TEXT("basic"), FBattleEnemyBrain::MoveMultiplier(EEnemyAction::BasicAttack), 1.0f);
		TestEqual(TEXT("strong"), FBattleEnemyBrain::MoveMultiplier(EEnemyAction::StrongAttack), 1.6f);
	});

	It(TEXT("rolls counters by chance"), [this]()
	{
		FRandomStream Stream(8);
		FEnemyBehavior Never;
		FEnemyBehavior Always;
		Always.CounterChance = 1.0f;
		for (int32 Roll = 0; Roll < 50; ++Roll)
		{
			TestFalse(TEXT("never"), FBattleEnemyBrain::RollCounter(Never, Stream));
			TestTrue(TEXT("always"), FBattleEnemyBrain::RollCounter(Always, Stream));
		}
	});

	It(TEXT("never places a counter on the first beat"), [this]()
	{
		FRandomStream Stream(21);
		TestEqual(TEXT("single beat"), FBattleEnemyBrain::ChooseCounterBeat(1, Stream), static_cast<int32>(INDEX_NONE));
		bool bSawOne = false;
		bool bSawTwo = false;
		for (int32 Roll = 0; Roll < 200; ++Roll)
		{
			const int32 Beat = FBattleEnemyBrain::ChooseCounterBeat(3, Stream);
			if (Beat < 1 || Beat > 2)
			{
				AddError(FString::Printf(TEXT("counter beat %d out of range"), Beat));
				return;
			}
			bSawOne |= (Beat == 1);
			bSawTwo |= (Beat == 2);
		}
		TestTrue(TEXT("both positions used"), bSawOne && bSawTwo);
	});
}

#endif
