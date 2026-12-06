#include "BattleBeatJudge.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleBeatJudgeSpec, "Ascendant.BattleCore.BeatJudge", BATTLECORE_TEST_FLAGS)
	FBeatDefinition Beat;
	FTimingSettings Plain;
END_DEFINE_SPEC(FBattleBeatJudgeSpec)

void FBattleBeatJudgeSpec::Define()
{
	BeforeEach([this]()
	{
		Beat = FBeatDefinition();
		Beat.TargetTime = 1.0;
		Beat.PerfectWindow = 0.05;
		Beat.GoodWindow = 0.12;
		Plain = FTimingSettings();
	});

	It(TEXT("judges an exact press as Perfect"), [this]()
	{
		TestTrue(TEXT("perfect"), FBattleBeatJudge::Judge(Beat, 1.0, Plain) == EBeatResult::Perfect);
	});

	It(TEXT("includes the Perfect boundary"), [this]()
	{
		TestTrue(TEXT("late edge"), FBattleBeatJudge::Judge(Beat, 1.05, Plain) == EBeatResult::Perfect);
		TestTrue(TEXT("early edge"), FBattleBeatJudge::Judge(Beat, 0.95, Plain) == EBeatResult::Perfect);
	});

	It(TEXT("judges just outside Perfect as Good"), [this]()
	{
		TestTrue(TEXT("late"), FBattleBeatJudge::Judge(Beat, 1.051, Plain) == EBeatResult::Good);
		TestTrue(TEXT("early"), FBattleBeatJudge::Judge(Beat, 0.949, Plain) == EBeatResult::Good);
	});

	It(TEXT("includes the Good boundary"), [this]()
	{
		TestTrue(TEXT("late edge"), FBattleBeatJudge::Judge(Beat, 1.12, Plain) == EBeatResult::Good);
		TestTrue(TEXT("early edge"), FBattleBeatJudge::Judge(Beat, 0.88, Plain) == EBeatResult::Good);
	});

	It(TEXT("judges outside Good as Miss"), [this]()
	{
		TestTrue(TEXT("late"), FBattleBeatJudge::Judge(Beat, 1.121, Plain) == EBeatResult::Miss);
		TestTrue(TEXT("early"), FBattleBeatJudge::Judge(Beat, 0.5, Plain) == EBeatResult::Miss);
	});

	It(TEXT("subtracts the input latency offset from presses"), [this]()
	{
		FTimingSettings Laggy;
		Laggy.InputLatencyOffset = 0.1;
		TestTrue(TEXT("late press becomes perfect"), FBattleBeatJudge::Judge(Beat, 1.1, Laggy) == EBeatResult::Perfect);
		TestTrue(TEXT("on-time press becomes good"), FBattleBeatJudge::Judge(Beat, 1.0, Laggy) == EBeatResult::Good);
	});

	It(TEXT("widens windows by 150 percent with Timing Assist"), [this]()
	{
		FTimingSettings Assisted;
		Assisted.bTimingAssist = true;
		TestTrue(TEXT("perfect widened"), FBattleBeatJudge::Judge(Beat, 1.07, Assisted) == EBeatResult::Perfect);
		TestTrue(TEXT("good widened"), FBattleBeatJudge::Judge(Beat, 1.15, Assisted) == EBeatResult::Good);
		TestTrue(TEXT("plain still misses"), FBattleBeatJudge::Judge(Beat, 1.15, Plain) == EBeatResult::Miss);
	});

	It(TEXT("reports when the beat window closes"), [this]()
	{
		TestEqual(TEXT("plain"), FBattleBeatJudge::WindowEnd(Beat, Plain), 1.12, 1e-9);
		FTimingSettings Assisted;
		Assisted.bTimingAssist = true;
		TestEqual(TEXT("assisted"), FBattleBeatJudge::WindowEnd(Beat, Assisted), 1.18, 1e-9);
		FTimingSettings Laggy;
		Laggy.InputLatencyOffset = 0.05;
		TestEqual(TEXT("laggy"), FBattleBeatJudge::WindowEnd(Beat, Laggy), 1.17, 1e-9);
	});
}

#endif
