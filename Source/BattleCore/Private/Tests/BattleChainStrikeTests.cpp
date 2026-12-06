#include "BattleChainStrike.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleChainStrikeSpec, "Ascendant.BattleCore.ChainStrike", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleChainStrikeSpec)

void FBattleChainStrikeSpec::Define()
{
	using namespace BattleTestFixtures;

	It(TEXT("completes when every beat is hit"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		const TOptional<FBeatJudgement> First = Run.Press(0.5);
		const TOptional<FBeatJudgement> Second = Run.Press(1.06);
		const TOptional<FBeatJudgement> Third = Run.Press(1.5);
		TestTrue(TEXT("first perfect"), First.IsSet() && First->Result == EBeatResult::Perfect && First->BeatIndex == 0);
		TestTrue(TEXT("second good"), Second.IsSet() && Second->Result == EBeatResult::Good && Second->BeatIndex == 1);
		TestTrue(TEXT("third perfect"), Third.IsSet() && Third->Result == EBeatResult::Perfect && Third->BeatIndex == 2);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestTrue(TEXT("complete"), Run.IsComplete());
		TestEqual(TEXT("landed"), Run.NumLanded(), 3);
	});

	It(TEXT("ends on a late press and keeps earlier hits"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		Run.Press(0.5);
		const TOptional<FBeatJudgement> Late = Run.Press(1.3);
		TestTrue(TEXT("miss"), Late.IsSet() && Late->Result == EBeatResult::Miss && Late->BeatIndex == 1);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestFalse(TEXT("not complete"), Run.IsComplete());
		TestEqual(TEXT("landed"), Run.NumLanded(), 1);
	});

	It(TEXT("treats an early press as a miss"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		const TOptional<FBeatJudgement> Early = Run.Press(0.1);
		TestTrue(TEXT("miss"), Early.IsSet() && Early->Result == EBeatResult::Miss);
		TestTrue(TEXT("finished"), Run.IsFinished());
	});

	It(TEXT("misses a beat whose window expires during Tick"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		TestEqual(TEXT("nothing before window end"), Run.Tick(0.6).Num(), 0);
		const TArray<FBeatJudgement> Expired = Run.Tick(0.63);
		TestEqual(TEXT("one judgement"), Expired.Num(), 1);
		TestTrue(TEXT("miss on beat 0"), Expired.Num() == 1 && Expired[0].Result == EBeatResult::Miss && Expired[0].BeatIndex == 0);
		TestTrue(TEXT("finished"), Run.IsFinished());
	});

	It(TEXT("ignores input after finishing"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		Run.Press(0.1);
		TestFalse(TEXT("press ignored"), Run.Press(1.0).IsSet());
		TestEqual(TEXT("tick ignored"), Run.Tick(5.0).Num(), 0);
	});

	It(TEXT("auto-strikes every beat as Good and ignores presses"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), true);
		TestFalse(TEXT("press ignored"), Run.Press(0.5).IsSet());
		TestEqual(TEXT("one beat due"), Run.Tick(0.5).Num(), 1);
		const TArray<FBeatJudgement> Rest = Run.Tick(2.0);
		TestEqual(TEXT("two more"), Rest.Num(), 2);
		TestTrue(TEXT("good"), Rest.Num() == 2 && Rest[0].Result == EBeatResult::Good && Rest[1].Result == EBeatResult::Good);
		TestTrue(TEXT("complete"), Run.IsComplete());
	});

	It(TEXT("flags the counter beat"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false, 1);
		TestEqual(TEXT("counter index"), Run.GetCounterBeatIndex(), 1);
		const TOptional<FBeatJudgement> First = Run.Press(0.5);
		const TOptional<FBeatJudgement> Second = Run.Press(1.0);
		TestTrue(TEXT("first not counter"), First.IsSet() && !First->bCounterBeat);
		TestTrue(TEXT("second counter"), Second.IsSet() && Second->bCounterBeat);
	});
}

#endif
