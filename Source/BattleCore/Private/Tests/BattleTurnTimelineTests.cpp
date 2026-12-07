#include "BattleTurnTimeline.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleTurnTimelineSpec, "Ascendant.BattleCore.TurnTimeline", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleTurnTimelineSpec)

void FBattleTurnTimelineSpec::Define()
{
	It(TEXT("lets a twice-as-fast combatant act twice as often"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);  // 0
		Timeline.AddCombatant(5, false);  // 1
		TArray<int32> Order;
		for (int32 Turn = 0; Turn < 6; ++Turn)
		{
			Order.Add(Timeline.AdvanceToNextTurn());
		}
		TestTrue(TEXT("order A A B A A B"), Order == TArray<int32>{ 0, 0, 1, 0, 0, 1 });
	});

	It(TEXT("breaks equal-speed ties in favour of the party"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, false); // 0 enemy
		Timeline.AddCombatant(10, true);  // 1 party
		TestEqual(TEXT("first"), Timeline.AdvanceToNextTurn(), 1);
		TestEqual(TEXT("second"), Timeline.AdvanceToNextTurn(), 0);
	});

	It(TEXT("breaks same-side ties by lower slot index"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(7, true); // 0
		Timeline.AddCombatant(7, true); // 1
		TestEqual(TEXT("first"), Timeline.AdvanceToNextTurn(), 0);
		TestEqual(TEXT("second"), Timeline.AdvanceToNextTurn(), 1);
	});

	It(TEXT("skips defeated combatants"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);
		Timeline.AddCombatant(50, false);
		Timeline.SetAlive(1, false);
		for (int32 Turn = 0; Turn < 4; ++Turn)
		{
			TestEqual(TEXT("only the living act"), Timeline.AdvanceToNextTurn(), 0);
		}
	});

	It(TEXT("returns INDEX_NONE when nobody is alive"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);
		Timeline.SetAlive(0, false);
		TestEqual(TEXT("none"), Timeline.AdvanceToNextTurn(), static_cast<int32>(INDEX_NONE));
	});

	It(TEXT("previews upcoming turns without changing state"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);
		Timeline.AddCombatant(5, false);
		const TArray<int32> Preview = Timeline.Preview(6);
		TArray<int32> Actual;
		for (int32 Turn = 0; Turn < 6; ++Turn)
		{
			Actual.Add(Timeline.AdvanceToNextTurn());
		}
		TestTrue(TEXT("preview matches"), Preview == Actual);
	});

	It(TEXT("returns an empty preview for zero or negative counts"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);
		TestEqual(TEXT("zero"), Timeline.Preview(0).Num(), 0);
		TestEqual(TEXT("negative"), Timeline.Preview(-5).Num(), 0);
	});

	It(TEXT("prioritizes higher initiative over Speed and party priority"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(45, false); // 0 enemy
		Timeline.AddCombatant(60, true);  // 1 party
		TestTrue(TEXT("first 5 turns"), Timeline.Preview(5) == TArray<int32>{ 1, 0, 1, 0, 1 });
	});

	It(TEXT("updates Preview order via SetSpeed and clamps non-positive speeds to 1"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);  // 0 slower initially
		Timeline.AddCombatant(12, false); // 1 faster initially

		TestTrue(TEXT("faster combatant acts first initially"), Timeline.Preview(2) == TArray<int32>{ 1, 0 });

		// Boost combatant 0 so it overtakes combatant 1
		Timeline.SetSpeed(0, 20);
		TestTrue(TEXT("speed boost lets slower combatant overtake"), Timeline.Preview(3) == TArray<int32>{ 0, 1, 0 });

		// Lower speed back to revert order
		Timeline.SetSpeed(0, 10);
		TestTrue(TEXT("lowering speed restores original order"), Timeline.Preview(2) == TArray<int32>{ 1, 0 });

		// Non-positive speeds clamp strictly to 1 (verified against Speed 2 and equal Speed 1)
		Timeline.SetSpeed(0, 0);
		Timeline.SetSpeed(1, 2);
		TestTrue(TEXT("zero speed clamps to 1 vs speed 2"), Timeline.Preview(6) == TArray<int32>{ 1, 1, 0, 1, 1, 0 });

		Timeline.SetSpeed(1, -5);
		TestTrue(TEXT("negative speed clamps to 1 tying with clamped zero"), Timeline.Preview(4) == TArray<int32>{ 0, 1, 0, 1 });

		// Out-of-range indices are safely ignored
		Timeline.SetSpeed(-1, 50);
		Timeline.SetSpeed(99, 50);
		TestTrue(TEXT("out of range SetSpeed leaves preview unchanged"), Timeline.Preview(4) == TArray<int32>{ 0, 1, 0, 1 });
	});
}

#endif
