#include "Animation/BattleAnimPlanner.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FBattleAnimClipMetrics MakeFixedMetrics(EBattleAnimCue InCue)
	{
		FBattleAnimClipMetrics Metrics;
		Metrics.DurationSeconds = 0.60f;
		Metrics.ImpactNormalizedTime = (InCue == EBattleAnimCue::StrikeFinisher || InCue == EBattleAnimCue::EnemyHeavyAttack) ? 0.48f : 0.45f;
		return Metrics;
	}
}

BEGIN_DEFINE_SPEC(FBattleAnimPlannerSpec, "Ascendant.Game.Anim.Planner", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAnimPlannerSpec)

void FBattleAnimPlannerSpec::Define()
{
	It(TEXT("warps pre-beat windup to hit exact ImpactNormalizedTime at Beat TargetTime on fast and heavy chains"), [this]()
	{
		// Fast chain (Iselle 4-beat cadence: 0.80, 1.22, 1.64, 2.08)
		FBattleAnimPlanner FastPlanner;
		FastPlanner.Reset(&MakeFixedMetrics);
		FastPlanner.BeginChainStrike({ 0.80, 1.22, 1.64, 2.08 });

		FastPlanner.SyncChainStrike(0.10, false);
		TestEqual(TEXT("dash-in plays RunForward"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::RunForward);

		FastPlanner.SyncChainStrike(0.525, false);
		TestEqual(TEXT("beat 0 selects SlashA"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		TestTrue(TEXT("mid-windup strictly below impact"), FastPlanner.GetCurrentSample().ActiveNormalizedTime > 0.10f && FastPlanner.GetCurrentSample().ActiveNormalizedTime < 0.45f);

		FastPlanner.SyncChainStrike(0.80, false);
		TestNearlyEqual(TEXT("beat 0 arrives at exact ImpactNormalizedTime"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);

		// Late-Good press at 0.89 + 0.05s hit-stop still reaches beat 1 (1.22) cleanly.
		FastPlanner.NotifyBeatJudged(0, EBeatResult::Good, 0.89);
		FastPlanner.SyncChainStrike(0.92, true);
		TestEqual(TEXT("hit-stop holds SlashA contact pose"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		TestNearlyEqual(TEXT("hit-stop holds contact cursor"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);

		// Hit-stop releases at 0.94 -> transitions to SlashB windup and hits 0.45 at 1.22.
		FastPlanner.SyncChainStrike(0.94, false);
		TestEqual(TEXT("beat 1 selects SlashB"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashB);
		TestTrue(TEXT("crossfade starts below 1"), FastPlanner.GetCurrentSample().BlendAlpha < 1.0f);
		FastPlanner.SyncChainStrike(1.22, false);
		TestNearlyEqual(TEXT("beat 1 arrives at exact ImpactNormalizedTime"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);

		// Beat 2 -> SlashA, Beat 3 (final) -> StrikeFinisher (Impact 0.48)
		FastPlanner.NotifyBeatJudged(1, EBeatResult::Perfect, 1.22);
		FastPlanner.SyncChainStrike(1.30, false);
		TestEqual(TEXT("beat 2 alternates back to SlashA"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		FastPlanner.SyncChainStrike(1.64, false);
		TestNearlyEqual(TEXT("beat 2 arrives at exact ImpactNormalizedTime"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);

		FastPlanner.NotifyBeatJudged(2, EBeatResult::Perfect, 1.64);
		FastPlanner.SyncChainStrike(1.72, false);
		TestEqual(TEXT("final beat selects StrikeFinisher"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		FastPlanner.SyncChainStrike(2.08, false);
		TestNearlyEqual(TEXT("final beat arrives at finisher ImpactNormalizedTime"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.48f, 1e-4f);

		// Heavy chain (Brannoc 2-beat cadence: 0.95, 1.65)
		FBattleAnimPlanner HeavyPlanner;
		HeavyPlanner.Reset(&MakeFixedMetrics);
		HeavyPlanner.BeginChainStrike({ 0.95, 1.65 });
		HeavyPlanner.SyncChainStrike(0.95, false);
		TestEqual(TEXT("heavy beat 0 selects SlashA"), HeavyPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		TestNearlyEqual(TEXT("heavy beat 0 hits exact impact"), HeavyPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);
		HeavyPlanner.NotifyBeatJudged(0, EBeatResult::Perfect, 0.95);
		HeavyPlanner.SyncChainStrike(1.03, false);
		TestEqual(TEXT("heavy final beat selects StrikeFinisher"), HeavyPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		HeavyPlanner.SyncChainStrike(1.65, false);
		TestNearlyEqual(TEXT("heavy beat 1 hits exact finisher impact"), HeavyPlanner.GetCurrentSample().ActiveNormalizedTime, 0.48f, 1e-4f);
	});

	It(TEXT("plays final-beat follow-through after hit-stop and transitions to WhiffRecoil on Miss"), [this]()
	{
		FBattleAnimPlanner Planner;
		Planner.Reset(&MakeFixedMetrics);
		Planner.BeginChainStrike({ 0.80, 1.40 });
		Planner.SyncChainStrike(0.80, false);
		Planner.NotifyBeatJudged(0, EBeatResult::Perfect, 0.80);
		Planner.SyncChainStrike(0.88, false);
		Planner.SyncChainStrike(1.40, false);

		// Final beat judged with hit-stop active
		Planner.NotifyBeatJudged(1, EBeatResult::Perfect, -1.0);
		Planner.Tick(0.05f, true);
		TestEqual(TEXT("finisher stays active during hit-stop"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		TestNearlyEqual(TEXT("finisher cursor frozen during hit-stop"), Planner.GetCurrentSample().ActiveNormalizedTime, 0.48f, 1e-4f);

		// Release hit-stop -> follow-through advances toward 1.0
		Planner.Tick(0.14f, false);
		TestTrue(TEXT("finisher advances past impact"), Planner.GetCurrentSample().ActiveNormalizedTime > 0.70f);
		Planner.EndStrike(0.30f);
		TestEqual(TEXT("EndStrike plays ReturnHome"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::ReturnHome);
		Planner.Tick(0.35f, false);
		TestEqual(TEXT("ReturnHome settles back to Idle"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::Idle);

		// Miss transitions immediately to WhiffRecoil
		Planner.BeginChainStrike({ 0.80, 1.40 });
		Planner.SyncChainStrike(0.80, false);
		Planner.NotifyBeatJudged(0, EBeatResult::Miss, 0.95);
		TestEqual(TEXT("Miss selects WhiffRecoil"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::WhiffRecoil);

		// Early hit during RunForward snaps immediately to contact pose with BlendAlpha == 1 during hit-stop
		Planner.BeginChainStrike({ 0.80, 1.40 });
		Planner.SyncChainStrike(0.10, false);
		TestEqual(TEXT("early beat still in RunForward"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::RunForward);
		Planner.NotifyBeatJudged(0, EBeatResult::Good, 0.10);
		Planner.SyncChainStrike(0.14, true);
		Planner.Tick(0.05f, true);
		TestEqual(TEXT("early beat snaps to SlashA"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		TestNearlyEqual(TEXT("early beat BlendAlpha is 1 during hit-stop"), Planner.GetCurrentSample().BlendAlpha, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("early beat cursor stays at ImpactNormalizedTime during hit-stop"), Planner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);
	});

	It(TEXT("drives Ascended Strike DialSlash alternation finisher and whiff"), [this]()
	{
		FBattleAnimPlanner Planner;
		Planner.Reset(&MakeFixedMetrics);
		Planner.SetAscended(true);
		Planner.Tick(0.90f, false);
		TestEqual(TEXT("AscendTransform settles into AscendedIdle"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::AscendedIdle);

		Planner.BeginAscendedStrike(3);
		TestEqual(TEXT("AscendedStrike begins with RunForward"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::RunForward);
		Planner.Tick(0.30f, false);
		TestEqual(TEXT("AscendedStrike dash settles into AscendedIdle"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::AscendedIdle);

		Planner.NotifyDialJudged(0, true);
		TestEqual(TEXT("first dial hit plays DialSlash"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DialSlash);
		TestNearlyEqual(TEXT("dial hit BlendAlpha is 1 immediately on contact"), Planner.GetCurrentSample().BlendAlpha, 1.0f, 1e-4f);
		Planner.Tick(0.04f, true);
		TestNearlyEqual(TEXT("dial hit BlendAlpha stays 1 during hit-stop"), Planner.GetCurrentSample().BlendAlpha, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("dial hit holds contact during hit-stop"), Planner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);
		Planner.Tick(0.25f, false);

		Planner.NotifyDialJudged(1, true);
		TestEqual(TEXT("second dial hit alternates SlashB"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashB);
		Planner.Tick(0.25f, false);

		Planner.NotifyDialJudged(2, true);
		TestEqual(TEXT("final dial hit plays StrikeFinisher"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		Planner.Tick(0.25f, false);

		Planner.NotifyDialJudged(3, false);
		TestEqual(TEXT("dial miss plays WhiffRecoil"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::WhiffRecoil);
	});

	It(TEXT("handles DefendLoop enemy actions CounterAttack HitReaction VictoryLoop DefeatCollapse and crossfade BlendAlpha"), [this]()
	{
		FBattleAnimPlanner Planner;
		Planner.Reset(&MakeFixedMetrics);

		Planner.SetDefending(true);
		TestEqual(TEXT("Defend enters DefendLoop"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DefendLoop);
		TestTrue(TEXT("crossfade starts at 0"), Planner.GetCurrentSample().BlendAlpha < 0.01f);
		Planner.Tick(0.04f, false);
		TestTrue(TEXT("crossfade progresses smoothly"), Planner.GetCurrentSample().BlendAlpha > 0.20f && Planner.GetCurrentSample().BlendAlpha < 1.0f);
		Planner.Tick(0.20f, false);
		TestNearlyEqual(TEXT("crossfade reaches 1"), Planner.GetCurrentSample().BlendAlpha, 1.0f, 1e-4f);

		Planner.NotifyHitReaction(true);
		TestEqual(TEXT("heavy hit plays HitHeavy"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::HitHeavy);
		Planner.Tick(0.05f, true);
		TestNearlyEqual(TEXT("hit reaction pauses during hit-stop"), Planner.GetCurrentSample().ActiveNormalizedTime, 0.0f, 1e-4f);
		Planner.Tick(0.40f, false);
		TestEqual(TEXT("after hit reaction returns to DefendLoop"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DefendLoop);

		Planner.SetDefending(false);
		Planner.NotifyCounterAttack(0.35f);
		TestEqual(TEXT("CounterAttack cue selected"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::CounterAttack);
		Planner.Tick(0.40f, false);
		TestEqual(TEXT("CounterAttack returns to Idle"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::Idle);

		Planner.NotifyEnemyAttack(true, 0.40f);
		TestEqual(TEXT("heavy enemy attack selected"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::EnemyHeavyAttack);
		Planner.Tick(0.45f, false);

		Planner.NotifyEnemyBuff(0.50f);
		TestEqual(TEXT("enemy buff selected"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::EnemyBuff);
		Planner.Tick(0.55f, false);

		Planner.NotifyVictory();
		TestEqual(TEXT("victory enters VictoryLoop"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::VictoryLoop);

		Planner.NotifyDefeat();
		TestEqual(TEXT("defeat enters DefeatCollapse"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DefeatCollapse);
		Planner.Tick(1.50f, false);
		TestEqual(TEXT("defeat stays on DefeatCollapse"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DefeatCollapse);
		TestNearlyEqual(TEXT("defeat clamps at 1"), Planner.GetCurrentSample().ActiveNormalizedTime, 1.0f, 1e-4f);
		TestFalse(TEXT("defeat is non-looping"), Planner.GetCurrentSample().bActiveLooping);
	});

	It(TEXT("routes explicit per-beat Addition cues while preserving legacy alternation fallback"), [this]()
	{
		FBattleAnimPlanner Planner;
		Planner.Reset(&MakeFixedMetrics);

		Planner.BeginChainStrike(
			{ 0.80, 1.30, 1.80, 2.35 },
			{ EBattleAnimCue::SlashA, EBattleAnimCue::SlashUppercut, EBattleAnimCue::SlashSpin, EBattleAnimCue::SlashLeapSlam });

		Planner.SyncChainStrike(0.50, false);
		TestEqual(TEXT("explicit beat 0 selects SlashA"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		Planner.SyncChainStrike(0.80, false);
		Planner.NotifyBeatJudged(0, EBeatResult::Perfect, 0.80);

		Planner.SyncChainStrike(0.88, false);
		TestEqual(TEXT("explicit beat 1 selects SlashUppercut"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashUppercut);
		Planner.SyncChainStrike(1.30, false);
		Planner.NotifyBeatJudged(1, EBeatResult::Perfect, 1.30);

		Planner.SyncChainStrike(1.38, false);
		TestEqual(TEXT("explicit beat 2 selects SlashSpin"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashSpin);
		Planner.SyncChainStrike(1.80, false);
		Planner.NotifyBeatJudged(2, EBeatResult::Perfect, 1.80);

		Planner.SyncChainStrike(1.88, false);
		TestEqual(TEXT("explicit beat 3 selects SlashLeapSlam"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashLeapSlam);
		Planner.SyncChainStrike(2.35, false);
		Planner.NotifyBeatJudged(3, EBeatResult::Perfect, 2.35);
		TestEqual(TEXT("explicit beat 3 holds SlashLeapSlam on contact"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashLeapSlam);

		Planner.BeginChainStrike(
			{ 0.80, 1.30, 1.80 },
			{ EBattleAnimCue::Idle, EBattleAnimCue::SlashKick, EBattleAnimCue::Idle });

		Planner.SyncChainStrike(0.50, false);
		TestEqual(TEXT("Idle beat 0 falls back to SlashA"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		Planner.SyncChainStrike(0.80, false);
		Planner.NotifyBeatJudged(0, EBeatResult::Perfect, 0.80);

		Planner.SyncChainStrike(0.88, false);
		TestEqual(TEXT("explicit beat 1 selects SlashKick"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashKick);
		Planner.SyncChainStrike(1.30, false);
		Planner.NotifyBeatJudged(1, EBeatResult::Perfect, 1.30);

		Planner.SyncChainStrike(1.38, false);
		TestEqual(TEXT("Idle final beat 2 falls back to StrikeFinisher"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
	});
}

#endif
