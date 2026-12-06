#include "BattleAscendedStrike.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleAscendedStrikeSpec, "Ascendant.BattleCore.AscendedStrike", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAscendedStrikeSpec)

void FBattleAscendedStrikeSpec::Define()
{
	using namespace BattleTestFixtures;

	It(TEXT("lands up to five hits inside zones"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		const double Presses[] = { 0.25, 0.75, 1.25, 1.75, 2.25 };
		for (const double PressTime : Presses)
		{
			const TOptional<FDialJudgement> Judged = Run.Press(PressTime);
			TestTrue(TEXT("hit"), Judged.IsSet() && Judged->bHit);
		}
		TestEqual(TEXT("hits"), Run.NumHits(), 5);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestFalse(TEXT("sixth press ignored"), Run.Press(2.75).IsSet());
	});

	It(TEXT("ends on a press outside every zone"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		const TOptional<FDialJudgement> Judged = Run.Press(0.5);
		TestTrue(TEXT("miss"), Judged.IsSet() && !Judged->bHit && Judged->PressIndex == 0);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestEqual(TEXT("hits"), Run.NumHits(), 0);
	});

	It(TEXT("times out after a full sweep without a press"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		Run.Press(0.25);
		TestEqual(TEXT("still running"), Run.Tick(1.0).Num(), 0);
		const TArray<FDialJudgement> TimedOut = Run.Tick(1.3);
		TestTrue(TEXT("one miss"), TimedOut.Num() == 1 && !TimedOut[0].bHit);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestEqual(TEXT("hits"), Run.NumHits(), 1);
	});

	It(TEXT("widens zones with Timing Assist"), [this]()
	{
		FAscendedStrikeRun Plain(MakeDial(), FTimingSettings(), false);
		const TOptional<FDialJudgement> PlainPress = Plain.Press(0.32);
		TestTrue(TEXT("plain miss"), PlainPress.IsSet() && !PlainPress->bHit);

		FTimingSettings Assisted;
		Assisted.bTimingAssist = true;
		FAscendedStrikeRun Widened(MakeDial(), Assisted, false);
		const TOptional<FDialJudgement> WidenedPress = Widened.Press(0.32);
		TestTrue(TEXT("assisted hit"), WidenedPress.IsSet() && WidenedPress->bHit);
	});

	It(TEXT("applies the input latency offset"), [this]()
	{
		FTimingSettings Laggy;
		Laggy.InputLatencyOffset = 0.05;
		FAscendedStrikeRun Run(MakeDial(), Laggy, false);
		const TOptional<FDialJudgement> Judged = Run.Press(0.33);
		TestTrue(TEXT("hit"), Judged.IsSet() && Judged->bHit);
	});

	It(TEXT("auto-strikes at zone centres"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), true);
		TestFalse(TEXT("press ignored"), Run.Press(0.25).IsSet());
		TestEqual(TEXT("first centre"), Run.Tick(0.5).Num(), 1);
		TestFalse(TEXT("not finished"), Run.IsFinished());
		TestEqual(TEXT("remaining"), Run.Tick(10.0).Num(), 4);
		TestEqual(TEXT("hits"), Run.NumHits(), 5);
		TestTrue(TEXT("finished"), Run.IsFinished());
	});

	It(TEXT("reports the needle position"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		TestEqual(TEXT("wraps"), Run.NeedlePosition(1.25), 0.25, 1e-9);
	});

	It(TEXT("hits a zone touching the wrap boundary at zero"), [this]()
	{
		FAscendedStrikeDefinition Dial = MakeDial();
		Dial.Zones = { FDialZone{ 0.95f, 1.0f } };
		FAscendedStrikeRun Run(Dial, FTimingSettings(), false);
		const TOptional<FDialJudgement> Judged = Run.Press(1.0);
		TestTrue(TEXT("wrapped boundary hit"), Judged.IsSet() && Judged->bHit);
	});

	It(TEXT("wraps Timing Assist widening across the zero boundary"), [this]()
	{
		FAscendedStrikeDefinition Dial = MakeDial();
		Dial.Zones = { FDialZone{ 0.0f, 0.1f } };

		FTimingSettings Assisted;
		Assisted.bTimingAssist = true;
		FAscendedStrikeRun Widened(Dial, Assisted, false);
		const TOptional<FDialJudgement> WidenedPress = Widened.Press(0.98);
		TestTrue(TEXT("assisted wrap hit"), WidenedPress.IsSet() && WidenedPress->bHit);

		FAscendedStrikeRun Plain(Dial, FTimingSettings(), false);
		const TOptional<FDialJudgement> PlainPress = Plain.Press(0.98);
		TestTrue(TEXT("plain wrap miss"), PlainPress.IsSet() && !PlainPress->bHit);
	});

	It(TEXT("does not time out on a tick exactly one sweep later"), [this]()
	{
		FAscendedStrikeDefinition Dial = MakeDial();
		Dial.SweepPeriod = 1.2;
		Dial.Zones = { FDialZone{ 0.05f, 0.15f }, FDialZone{ 0.25f, 0.35f } };
		FAscendedStrikeRun Run(Dial, FTimingSettings(), false);
		const TOptional<FDialJudgement> First = Run.Press(0.12);
		TestTrue(TEXT("first hit"), First.IsSet() && First->bHit);
		TestEqual(TEXT("no timeout at exact sweep boundary"), Run.Tick(0.12 + 1.2).Num(), 0);
		TestFalse(TEXT("still running"), Run.IsFinished());

		FAscendedStrikeRun SecondZoneRun(Dial, FTimingSettings(), false);
		const TOptional<FDialJudgement> Second = SecondZoneRun.Press(0.36);
		TestTrue(TEXT("second zone hit"), Second.IsSet() && Second->bHit);
		TestEqual(TEXT("no timeout on second zone exact sweep"), SecondZoneRun.Tick(0.36 + 1.2).Num(), 0);
		TestFalse(TEXT("second zone still running"), SecondZoneRun.IsFinished());
	});

	It(TEXT("ends on a late press more than one sweep after the last hit"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		const TOptional<FDialJudgement> First = Run.Press(0.25);
		TestTrue(TEXT("first hit"), First.IsSet() && First->bHit);
		const TOptional<FDialJudgement> Late = Run.Press(1.75);
		TestTrue(TEXT("late press misses"), Late.IsSet() && !Late->bHit);
		TestTrue(TEXT("finished"), Run.IsFinished());
	});

	It(TEXT("treats a second press in the same zone pass as a miss"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		const TOptional<FDialJudgement> First = Run.Press(0.22);
		TestTrue(TEXT("first hit"), First.IsSet() && First->bHit);
		const TOptional<FDialJudgement> Repeat = Run.Press(0.26);
		TestTrue(TEXT("repeat miss"), Repeat.IsSet() && !Repeat->bHit);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestEqual(TEXT("hits"), Run.NumHits(), 1);
	});

	It(TEXT("rejects an early press shifted negative by input latency offset"), [this]()
	{
		FAscendedStrikeDefinition Dial = MakeDial();
		Dial.SweepPeriod = 1.0;
		Dial.Zones = { FDialZone{ 0.9f, 1.0f } };
		FTimingSettings Laggy;
		Laggy.InputLatencyOffset = 0.1;
		FAscendedStrikeRun Run(Dial, Laggy, false);
		const TOptional<FDialJudgement> Early = Run.Press(0.05);
		TestTrue(TEXT("early miss"), Early.IsSet() && !Early->bHit);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestEqual(TEXT("hits"), Run.NumHits(), 0);
	});

	It(TEXT("starts finished and returns zero position for non-positive SweepPeriod"), [this]()
	{
		FAscendedStrikeDefinition Dial = MakeDial();
		Dial.SweepPeriod = 0.0;
		FAscendedStrikeRun Run(Dial, FTimingSettings(), false);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestEqual(TEXT("needle position"), Run.NeedlePosition(0.5), 0.0, 1e-9);
	});
}

#endif
