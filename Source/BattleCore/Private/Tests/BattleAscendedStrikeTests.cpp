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
}

#endif
