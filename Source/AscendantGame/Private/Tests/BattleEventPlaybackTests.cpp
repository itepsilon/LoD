#include "Battle/BattleEventPlayback.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BattleEventPlaybackTestHelpers
{
	FBattleEvent MakeEvent(EBattleEventType Type, int32 Source = INDEX_NONE, int32 Amount = 0)
	{
		FBattleEvent Event;
		Event.Type = Type;
		Event.Source = Source;
		Event.Amount = Amount;
		return Event;
	}
}

BEGIN_DEFINE_SPEC(FBattleEventPlaybackSpec, "Ascendant.Game.Battle.Playback", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleEventPlaybackSpec)

void FBattleEventPlaybackSpec::Define()
{
	using namespace BattleEventPlaybackTestHelpers;

	Describe(TEXT("Pacing"), [this]()
	{
		It(TEXT("maps paced event types to minimum durations and keeps others at zero"), [this]()
		{
			const FBattleEventPacing Pacing;
			TestEqual(TEXT("BattleStarted"), Pacing.MinDuration(EBattleEventType::BattleStarted), 1.2f);
			TestEqual(TEXT("TurnStarted"), Pacing.MinDuration(EBattleEventType::TurnStarted), 0.45f);
			TestEqual(TEXT("ChainStrikeEnded"), Pacing.MinDuration(EBattleEventType::ChainStrikeEnded), 0.7f);
			TestEqual(TEXT("AscendedStrikeEnded"), Pacing.MinDuration(EBattleEventType::AscendedStrikeEnded), 0.7f);
			TestEqual(TEXT("Victory"), Pacing.MinDuration(EBattleEventType::Victory), 0.5f);
			TestEqual(TEXT("Defeat"), Pacing.MinDuration(EBattleEventType::Defeat), 0.5f);
			TestEqual(TEXT("ChainStrikeBegan"), Pacing.MinDuration(EBattleEventType::ChainStrikeBegan), 0.0f);
			TestEqual(TEXT("CounterBeatScheduled"), Pacing.MinDuration(EBattleEventType::CounterBeatScheduled), 0.0f);
			TestEqual(TEXT("BeatJudged"), Pacing.MinDuration(EBattleEventType::BeatJudged), 0.0f);
			TestEqual(TEXT("DialJudged"), Pacing.MinDuration(EBattleEventType::DialJudged), 0.0f);
			TestEqual(TEXT("SpiritChanged"), Pacing.MinDuration(EBattleEventType::SpiritChanged), 0.0f);

			const FBattleEventPacing Instant = FBattleEventPacing::Instant();
			TestEqual(TEXT("Instant BattleStarted"), Instant.MinDuration(EBattleEventType::BattleStarted), 0.0f);
			TestEqual(TEXT("Instant TurnStarted"), Instant.MinDuration(EBattleEventType::TurnStarted), 0.0f);
			TestEqual(TEXT("Instant keeps SafetyTimeout"), Instant.SafetyTimeout, 4.0f);
		});
	});

	Describe(TEXT("Playback"), [this]()
	{
		It(TEXT("preserves queued event order"), [this]()
		{
			FBattleEventPlayback Playback;
			Playback.Enqueue({
				MakeEvent(EBattleEventType::TurnStarted, 0),
				MakeEvent(EBattleEventType::DamageDealt, 0, 25),
				MakeEvent(EBattleEventType::Victory, INDEX_NONE, 40)
			});

			TArray<EBattleEventType> Presented;
			const auto Capture = [&Presented](const FBattleEvent& Event)
			{
				Presented.Add(Event.Type);
			};

			Playback.Tick(0.0, Capture);
			TestEqual(TEXT("first event started"), Presented.Num(), 1);
			TestTrue(TEXT("first is TurnStarted"), Presented[0] == EBattleEventType::TurnStarted);

			Playback.Tick(0.5, Capture);
			TestEqual(TEXT("second event started"), Presented.Num(), 2);
			TestTrue(TEXT("second is DamageDealt"), Presented[1] == EBattleEventType::DamageDealt);

			Playback.Tick(0.5, Capture);
			TestEqual(TEXT("third event started"), Presented.Num(), 3);
			TestTrue(TEXT("third is Victory"), Presented[2] == EBattleEventType::Victory);

			Playback.Tick(0.5, Capture);
			TestTrue(TEXT("playback idle after last"), Playback.IsIdle());
		});

		It(TEXT("respects minimum duration for TurnStarted at 400 ms vs 500 ms"), [this]()
		{
			FBattleEventPlayback Playback;
			Playback.Enqueue({ MakeEvent(EBattleEventType::TurnStarted, 1) });

			int32 PresentCount = 0;
			const auto Capture = [&PresentCount](const FBattleEvent&)
			{
				++PresentCount;
			};

			Playback.Tick(0.0, Capture);
			TestEqual(TEXT("presented once"), PresentCount, 1);
			TestNotNull(TEXT("current active at start"), Playback.GetCurrent());

			Playback.Tick(0.4, Capture);
			TestFalse(TEXT("still playing at 400 ms"), Playback.IsIdle());
			TestNotNull(TEXT("current still active at 400 ms"), Playback.GetCurrent());

			Playback.Tick(0.1, Capture);
			TestTrue(TEXT("finished at 500 ms"), Playback.IsIdle());
			TestNull(TEXT("no current event after finish"), Playback.GetCurrent());
		});

		It(TEXT("keeps a zero-duration event playing when Present acquires a hold until released"), [this]()
		{
			FBattleEventPlayback Playback(FBattleEventPacing::Instant());
			TestEqual(TEXT("AcquireHold while idle returns INDEX_NONE"), Playback.AcquireHold(), INDEX_NONE);

			Playback.Enqueue({
				MakeEvent(EBattleEventType::SpiritChanged, 0, 30),
				MakeEvent(EBattleEventType::TurnStarted, 1)
			});

			int32 HoldId = INDEX_NONE;
			TArray<EBattleEventType> Presented;
			const auto Capture = [&Playback, &HoldId, &Presented](const FBattleEvent& Event)
			{
				Presented.Add(Event.Type);
				if (Event.Type == EBattleEventType::SpiritChanged)
				{
					HoldId = Playback.AcquireHold();
				}
			};

			Playback.Tick(0.0, Capture);
			TestTrue(TEXT("valid hold id"), HoldId != INDEX_NONE);
			TestEqual(TEXT("second event blocked by hold"), Presented.Num(), 1);
			TestFalse(TEXT("not idle while held"), Playback.IsIdle());

			Playback.Tick(1.0, Capture);
			TestEqual(TEXT("still blocked before release"), Presented.Num(), 1);

			Playback.ReleaseHold(HoldId);
			Playback.Tick(0.0, Capture);
			TestEqual(TEXT("second event presented after release"), Presented.Num(), 2);
			TestTrue(TEXT("idle once instant follow-up finishes"), Playback.IsIdle());
		});

		It(TEXT("forces advance on safety timeout logs warning and increments timeout count"), [this]()
		{
			AddExpectedErrorPlain(TEXT("safety timeout"), EAutomationExpectedErrorFlags::Contains, 1);

			FBattleEventPlayback Playback;
			Playback.Enqueue({
				MakeEvent(EBattleEventType::SpiritChanged, 0, 10),
				MakeEvent(EBattleEventType::TurnStarted, 2)
			});

			int32 StuckHold = INDEX_NONE;
			TArray<EBattleEventType> Presented;
			const auto Capture = [&Playback, &StuckHold, &Presented](const FBattleEvent& Event)
			{
				Presented.Add(Event.Type);
				if (Event.Type == EBattleEventType::SpiritChanged)
				{
					StuckHold = Playback.AcquireHold();
				}
			};

			Playback.Tick(0.0, Capture);
			TestEqual(TEXT("stuck on first event"), Presented.Num(), 1);
			TestEqual(TEXT("no timeouts yet"), Playback.GetTimeoutCount(), 0);

			Playback.Tick(3.9, Capture);
			TestEqual(TEXT("not timed out before 4 seconds"), Playback.GetTimeoutCount(), 0);
			TestEqual(TEXT("second event still waiting"), Presented.Num(), 1);

			Playback.Tick(0.2, Capture);
			TestEqual(TEXT("timeout recorded"), Playback.GetTimeoutCount(), 1);
			TestEqual(TEXT("advanced to second event in same tick"), Presented.Num(), 2);
			TestTrue(TEXT("current is now TurnStarted"),
				Playback.GetCurrent() != nullptr && Playback.GetCurrent()->Type == EBattleEventType::TurnStarted);

			// Releasing the timed-out hold later is a harmless no-op.
			Playback.ReleaseHold(StuckHold);
		});

		It(TEXT("presents all queued events in one Tick with Instant pacing"), [this]()
		{
			FBattleEventPlayback Playback(FBattleEventPacing::Instant());
			Playback.Enqueue({
				MakeEvent(EBattleEventType::BattleStarted),
				MakeEvent(EBattleEventType::TurnStarted, 0),
				MakeEvent(EBattleEventType::Defended, 0),
				MakeEvent(EBattleEventType::TurnStarted, 1)
			});

			int32 Count = 0;
			Playback.Tick(0.0, [&Count](const FBattleEvent&) { ++Count; });
			TestEqual(TEXT("all four presented in one tick"), Count, 4);
			TestTrue(TEXT("playback idle"), Playback.IsIdle());
		});

		It(TEXT("drains queued events and finishes current leaving playback idle"), [this]()
		{
			FBattleEventPlayback Playback;
			Playback.Enqueue({
				MakeEvent(EBattleEventType::ChainStrikeBegan, 0),
				MakeEvent(EBattleEventType::CounterBeatScheduled, 1),
				MakeEvent(EBattleEventType::TurnStarted, 0)
			});

			TArray<FBattleEvent> DrainedInPresent;
			TArray<EBattleEventType> Presented;
			Playback.Tick(0.0, [&Playback, &DrainedInPresent, &Presented](const FBattleEvent& Event)
			{
				Presented.Add(Event.Type);
				if (Event.Type == EBattleEventType::ChainStrikeBegan)
				{
					DrainedInPresent = Playback.DrainQueued();
				}
			});

			TestEqual(TEXT("only ChainStrikeBegan presented"), Presented.Num(), 1);
			TestEqual(TEXT("two remaining events drained"), DrainedInPresent.Num(), 2);
			TestTrue(TEXT("first drained is CounterBeatScheduled"),
				DrainedInPresent[0].Type == EBattleEventType::CounterBeatScheduled);
			TestTrue(TEXT("second drained is TurnStarted"),
				DrainedInPresent[1].Type == EBattleEventType::TurnStarted);
			TestTrue(TEXT("playback left idle"), Playback.IsIdle());
			TestEqual(TEXT("zero queued"), Playback.NumQueued(), 0);
		});

		It(TEXT("ignores stale and unknown hold ids without releasing active holds"), [this]()
		{
			FBattleEventPlayback Playback(FBattleEventPacing::Instant());
			Playback.Enqueue({
				MakeEvent(EBattleEventType::SpiritChanged, 0, 10),
				MakeEvent(EBattleEventType::SpiritChanged, 0, 20)
			});

			int32 FirstHold = INDEX_NONE;
			int32 SecondHold = INDEX_NONE;
			int32 Step = 0;
			const auto Capture = [&Playback, &FirstHold, &SecondHold, &Step](const FBattleEvent&)
			{
				++Step;
				if (Step == 1)
				{
					FirstHold = Playback.AcquireHold();
				}
				else if (Step == 2)
				{
					SecondHold = Playback.AcquireHold();
				}
			};

			Playback.Tick(0.0, Capture);
			Playback.ReleaseHold(99999);
			Playback.ReleaseHold(INDEX_NONE);
			Playback.Tick(0.0, Capture);
			TestEqual(TEXT("unknown hold release did not release first hold"), Step, 1);

			Playback.ReleaseHold(FirstHold);
			Playback.Tick(0.0, Capture);
			TestEqual(TEXT("second event started and held"), Step, 2);

			// Re-releasing FirstHold must not release SecondHold.
			Playback.ReleaseHold(FirstHold);
			Playback.Tick(0.0, Capture);
			TestFalse(TEXT("second hold still active"), Playback.IsIdle());

			Playback.ReleaseHold(SecondHold);
			Playback.Tick(0.0, Capture);
			TestTrue(TEXT("idle after second hold released"), Playback.IsIdle());
		});

		It(TEXT("clears current event queue holds and timeout count on Reset"), [this]()
		{
			AddExpectedErrorPlain(TEXT("safety timeout"), EAutomationExpectedErrorFlags::Contains, 1);

			FBattleEventPlayback Playback;
			Playback.Enqueue({
				MakeEvent(EBattleEventType::SpiritChanged, 0, 10),
				MakeEvent(EBattleEventType::BattleStarted),
				MakeEvent(EBattleEventType::TurnStarted, 0)
			});

			Playback.Tick(0.0, [&Playback](const FBattleEvent& Event)
			{
				if (Event.Type == EBattleEventType::SpiritChanged)
				{
					Playback.AcquireHold();
				}
			});
			Playback.Tick(4.1, [](const FBattleEvent&) {});
			TestEqual(TEXT("one timeout before reset"), Playback.GetTimeoutCount(), 1);
			TestFalse(TEXT("not idle before reset"), Playback.IsIdle());

			Playback.Reset();
			TestTrue(TEXT("idle after reset"), Playback.IsIdle());
			TestNull(TEXT("no current event"), Playback.GetCurrent());
			TestEqual(TEXT("zero queued"), Playback.NumQueued(), 0);
			TestEqual(TEXT("timeout count cleared"), Playback.GetTimeoutCount(), 0);
		});
	});
}

#endif
