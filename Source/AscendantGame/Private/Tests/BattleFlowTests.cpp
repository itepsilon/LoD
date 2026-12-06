#include "Battle/BattleFlow.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BattleFlowTestHelpers
{
	struct FRecordedFlowEvent
	{
		FBattleEvent Event;
		bool bLive = false;
	};
}

BEGIN_DEFINE_SPEC(FBattleFlowSpec, "Ascendant.Game.Battle.Flow", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleFlowSpec)

void FBattleFlowSpec::Define()
{
	using namespace BattleFlowTestHelpers;

	It(TEXT("begins in Presenting and reaches AwaitingCommand firing OnStateChanged only on transitions"), [this]()
	{
		FBattleFlow Flow(FBattleEventPacing::Instant());
		TArray<EBattleFlowState> States;
		Flow.OnStateChanged.AddLambda([&States](EBattleFlowState NewState)
		{
			States.Add(NewState);
		});

		TestTrue(TEXT("starts Idle"), Flow.GetState() == EBattleFlowState::Idle);
		TestEqual(TEXT("Begin succeeds"), Flow.Begin(AscendantTestFixtures::MakeOneVsOne()), ECommandResult::Ok);
		TestTrue(TEXT("Presenting immediately after Begin"), Flow.GetState() == EBattleFlowState::Presenting);

		Flow.Tick(0.0, 10.0);
		TestTrue(TEXT("reaches AwaitingCommand"), Flow.GetState() == EBattleFlowState::AwaitingCommand);
		Flow.Tick(0.016, 10.016);

		TestEqual(TEXT("exactly two state transitions"), States.Num(), 2);
		TestTrue(TEXT("first state Presenting"), States[0] == EBattleFlowState::Presenting);
		TestTrue(TEXT("second state AwaitingCommand"), States[1] == EBattleFlowState::AwaitingCommand);
	});

	It(TEXT("rejects SubmitCommand outside AwaitingCommand"), [this]()
	{
		FBattleFlow Flow(FBattleEventPacing::Instant());
		TestEqual(TEXT("rejected while Idle"),
			Flow.SubmitCommand(EBattleCommand::Defend), ECommandResult::WrongPhase);

		Flow.Begin(AscendantTestFixtures::MakeOneVsOne());
		TestEqual(TEXT("rejected while Presenting"),
			Flow.SubmitCommand(EBattleCommand::Defend), ECommandResult::WrongPhase);

		Flow.Tick(0.0, 0.0);
		TestEqual(TEXT("Attack accepted in AwaitingCommand"),
			Flow.SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);

		Flow.Tick(0.0, 5.0);
		TestTrue(TEXT("now Striking"), Flow.GetState() == EBattleFlowState::Striking);
		TestEqual(TEXT("rejected while Striking"),
			Flow.SubmitCommand(EBattleCommand::Defend), ECommandResult::WrongPhase);
	});

	It(TEXT("starts strike clock at Presenting tick Now drains CounterBeatScheduled live and judges Perfect presses"), [this]()
	{
		FBattleSetup Setup = AscendantTestFixtures::MakeOneVsOne(42);
		Setup.Combatants[1].Behavior.CounterChance = 1.0f;
		Setup.Combatants[1].Stats.MaxHP = 500;

		FBattleFlow Flow(FBattleEventPacing::Instant());
		TArray<FRecordedFlowEvent> Recorded;
		Flow.OnEvent.AddLambda([&Recorded](const FBattleEvent& Event, bool bLive)
		{
			Recorded.Add(FRecordedFlowEvent{ Event, bLive });
		});

		Flow.Begin(Setup);
		Flow.Tick(0.0, 1.0);
		Recorded.Reset();

		TestEqual(TEXT("Attack Ok"), Flow.SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		TestTrue(TEXT("Presenting before tick"), Flow.GetState() == EBattleFlowState::Presenting);
		TestEqual(TEXT("elapsed zero before Striking"), Flow.GetStrikeElapsed(50.0), 0.0);

		// Present ChainStrikeBegan at Now = 50 s.
		Flow.Tick(0.016, 50.0);
		TestTrue(TEXT("entered Striking"), Flow.GetState() == EBattleFlowState::Striking);
		TestNearlyEqual(TEXT("clock zero at 50 s"), Flow.GetStrikeElapsed(50.0), 0.0, 1e-9);
		TestNearlyEqual(TEXT("clock 800 ms at 50800 ms"), Flow.GetStrikeElapsed(50.8), 0.8, 1e-9);

		TestEqual(TEXT("ChainStrikeBegan and CounterBeatScheduled broadcast"), Recorded.Num(), 2);
		TestTrue(TEXT("ChainStrikeBegan paced"),
			Recorded[0].Event.Type == EBattleEventType::ChainStrikeBegan && !Recorded[0].bLive);
		TestTrue(TEXT("CounterBeatScheduled drained live"),
			Recorded[1].Event.Type == EBattleEventType::CounterBeatScheduled && Recorded[1].bLive);

		Recorded.Reset();

		// Fixture three-beat chain has targets at 800 ms, 1400 ms, and 2000 ms relative to 50 s.
		Flow.StrikePressed(50.8);
		Flow.StrikePressed(51.4);
		Flow.StrikePressed(52.0);

		// Every event emitted during StrikePressed before ChainStrikeEnded must be live;
		// ChainStrikeEnded and later events must wait in Playback until Tick.
		int32 LivePerfectBeats = 0;
		for (const FRecordedFlowEvent& Entry : Recorded)
		{
			TestTrue(TEXT("all immediate strike events marked live"), Entry.bLive);
			TestFalse(TEXT("ChainStrikeEnded not emitted live"),
				Entry.Event.Type == EBattleEventType::ChainStrikeEnded);
			if (Entry.Event.Type == EBattleEventType::BeatJudged && Entry.Event.BeatResult == EBeatResult::Perfect)
			{
				++LivePerfectBeats;
			}
		}
		TestEqual(TEXT("three live Perfect BeatJudged events"), LivePerfectBeats, 3);
		TestTrue(TEXT("returned to Presenting after strike finished"), Flow.GetState() == EBattleFlowState::Presenting);
		TestEqual(TEXT("strike elapsed zero once Striking ended"), Flow.GetStrikeElapsed(52.5), 0.0);

		Recorded.Reset();
		Flow.Tick(0.0, 52.1);
		TestTrue(TEXT("paced post-strike events presented"), Recorded.Num() >= 2);
		TestTrue(TEXT("first paced event is ChainStrikeEnded"),
			Recorded[0].Event.Type == EBattleEventType::ChainStrikeEnded);
		for (const FRecordedFlowEvent& Entry : Recorded)
		{
			TestFalse(TEXT("events from ChainStrikeEnded onward are not live"), Entry.bLive);
		}
		TestTrue(TEXT("back to AwaitingCommand"), Flow.GetState() == EBattleFlowState::AwaitingCommand);
	});

	It(TEXT("broadcasts counter-attack DamageDealt live before pacing ChainStrikeEnded on missed Counter Beat"), [this]()
	{
		FBattleSetup Setup = AscendantTestFixtures::MakeOneVsOne(11);
		Setup.Combatants[1].Behavior.CounterChance = 1.0f;
		Setup.Combatants[0].Stats.MaxHP = 400;
		Setup.Combatants[1].Stats.MaxHP = 400;

		FBattleFlow Flow(FBattleEventPacing::Instant());
		TArray<FRecordedFlowEvent> Recorded;
		Flow.OnEvent.AddLambda([&Recorded](const FBattleEvent& Event, bool bLive)
		{
			Recorded.Add(FRecordedFlowEvent{ Event, bLive });
		});

		Flow.Begin(Setup);
		Flow.Tick(0.0, 0.0);
		Flow.SubmitCommand(EBattleCommand::Attack, 1);
		Flow.Tick(0.0, 10.0);

		const FChainStrikeRun* ActiveRun = Flow.GetSimulation().GetActiveChainRun();
		if (!TestNotNull(TEXT("active chain run"), ActiveRun))
		{
			return;
		}
		const int32 CounterIndex = ActiveRun->GetCounterBeatIndex();
		const TArray<FBeatDefinition>& Beats = ActiveRun->GetDefinition().Beats;
		for (int32 BeatIndex = 0; BeatIndex < CounterIndex; ++BeatIndex)
		{
			Flow.StrikePressed(10.0 + Beats[BeatIndex].TargetTime);
		}

		Recorded.Reset();
		// Press far too early on the Counter Beat so it judges Miss and triggers enemy counter damage.
		Flow.StrikePressed(10.0);

		bool bSawLiveCounterDamage = false;
		for (const FRecordedFlowEvent& Entry : Recorded)
		{
			TestTrue(TEXT("pre-end events are live"), Entry.bLive);
			if (Entry.Event.Type == EBattleEventType::DamageDealt && Entry.Event.Source == 1 && Entry.Event.Target == 0)
			{
				bSawLiveCounterDamage = true;
			}
		}
		TestTrue(TEXT("counter DamageDealt broadcast live"), bSawLiveCounterDamage);
		TestTrue(TEXT("transitioned to Presenting for ChainStrikeEnded"), Flow.GetState() == EBattleFlowState::Presenting);
	});

	It(TEXT("delays AwaitingCommand by at least 450 ms for TurnStarted under default pacing"), [this]()
	{
		FBattleFlow Flow; // default FBattleEventPacing: BattleStarted = 1200 ms, TurnStarted = 450 ms
		Flow.Begin(AscendantTestFixtures::MakeOneVsOne());

		// Start BattleStarted and advance through its 1200 ms so TurnStarted begins at t = 1200 ms.
		Flow.Tick(0.0, 0.0);
		Flow.Tick(1.2, 1.2);
		TestTrue(TEXT("still Presenting when TurnStarted begins"), Flow.GetState() == EBattleFlowState::Presenting);

		Flow.Tick(0.40, 1.60);
		TestTrue(TEXT("still Presenting after 400 ms of TurnStarted"), Flow.GetState() == EBattleFlowState::Presenting);

		Flow.Tick(0.06, 1.66);
		TestTrue(TEXT("reaches AwaitingCommand once 450 ms elapsed"), Flow.GetState() == EBattleFlowState::AwaitingCommand);
	});

	It(TEXT("delays AwaitingCommand while a presentation hold is active"), [this]()
	{
		FBattleFlow Flow(FBattleEventPacing::Instant());
		int32 HoldId = INDEX_NONE;
		Flow.OnEvent.AddLambda([&Flow, &HoldId](const FBattleEvent& Event, bool)
		{
			if (Event.Type == EBattleEventType::TurnStarted)
			{
				HoldId = Flow.AcquireHold();
			}
		});

		Flow.Begin(AscendantTestFixtures::MakeOneVsOne());
		Flow.Tick(0.0, 0.0);
		TestTrue(TEXT("valid hold acquired"), HoldId != INDEX_NONE);
		TestTrue(TEXT("held in Presenting"), Flow.GetState() == EBattleFlowState::Presenting);

		Flow.Tick(0.5, 0.5);
		TestTrue(TEXT("still held in Presenting"), Flow.GetState() == EBattleFlowState::Presenting);

		Flow.ReleaseHold(HoldId);
		Flow.Tick(0.0, 0.5);
		TestTrue(TEXT("reaches AwaitingCommand after ReleaseHold"), Flow.GetState() == EBattleFlowState::AwaitingCommand);
	});

	It(TEXT("completes a scripted auto battle within 20000 60Hz ticks with zero playback timeouts"), [this]()
	{
		FBattleSetup Setup = AscendantTestFixtures::MakeThreeVsThree(7);
		for (FCombatantSetup& Combatant : Setup.Combatants)
		{
			if (Combatant.Side == EBattleSide::Party)
			{
				Combatant.Stats.MaxHP = 320;
			}
			else
			{
				Combatant.Stats.MaxHP = 280;
			}
		}

		FBattleFlow Flow;
		TestEqual(TEXT("Begin Ok"), Flow.Begin(Setup), ECommandResult::Ok);

		bool bAutoStrikeEnabled = false;
		int32 AscendCount = 0;
		constexpr double StepSeconds = 1.0 / 60.0;
		double NowSeconds = 0.0;
		int32 TickCount = 0;

		for (; TickCount < 20000 && Flow.GetState() != EBattleFlowState::Finished; ++TickCount)
		{
			NowSeconds += StepSeconds;
			Flow.Tick(StepSeconds, NowSeconds);

			if (Flow.GetState() == EBattleFlowState::AwaitingCommand)
			{
				if (!bAutoStrikeEnabled)
				{
					TestEqual(TEXT("UpdateAccessibility Ok"),
						Flow.UpdateAccessibility(0.0, false, true), ECommandResult::Ok);
					bAutoStrikeEnabled = true;
				}

				const FBattleSimulation& Sim = Flow.GetSimulation();
				const FCombatantState& Hero = Sim.GetCombatant(Sim.GetActiveCombatant());
				if (!Hero.IsAscended() && Hero.Spirit >= BattleRules::MaxSpirit)
				{
					TestEqual(TEXT("Ascend Ok"), Flow.SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
					++AscendCount;
				}
				else
				{
					int32 FirstLivingEnemy = INDEX_NONE;
					for (int32 Index = 0; Index < Sim.NumCombatants(); ++Index)
					{
						const FCombatantState& Candidate = Sim.GetCombatant(Index);
						if (Candidate.Setup.Side == EBattleSide::Enemy && Candidate.IsAlive())
						{
							FirstLivingEnemy = Index;
							break;
						}
					}
					TestTrue(TEXT("living enemy found"), FirstLivingEnemy != INDEX_NONE);
					TestEqual(TEXT("Attack Ok"),
						Flow.SubmitCommand(EBattleCommand::Attack, FirstLivingEnemy), ECommandResult::Ok);
				}
			}
		}

		TestTrue(TEXT("reached Finished within 20000 ticks"), Flow.GetState() == EBattleFlowState::Finished);
		TestTrue(TEXT("party victorious"), Flow.GetSimulation().GetPhase() == EBattlePhase::Victory);
		TestTrue(TEXT("exercised Ascension"), AscendCount >= 1);
		TestEqual(TEXT("zero playback timeouts"), Flow.GetPlaybackTimeoutCount(), 0);
	});

	It(TEXT("restarts cleanly via Begin and returns to Idle if Begin fails"), [this]()
	{
		FBattleFlow Flow(FBattleEventPacing::Instant());
		Flow.Begin(AscendantTestFixtures::MakeOneVsOne(1));
		Flow.Tick(0.0, 1.0);
		Flow.SubmitCommand(EBattleCommand::Attack, 1);
		Flow.Tick(0.0, 2.0);
		TestTrue(TEXT("mid-strike before restart"), Flow.GetState() == EBattleFlowState::Striking);

		TestEqual(TEXT("restart Ok"), Flow.Begin(AscendantTestFixtures::MakeOneVsOne(99)), ECommandResult::Ok);
		TestTrue(TEXT("Presenting after restart"), Flow.GetState() == EBattleFlowState::Presenting);
		TestEqual(TEXT("strike clock stopped on restart"), Flow.GetStrikeElapsed(10.0), 0.0);

		Flow.Tick(0.0, 3.0);
		TestTrue(TEXT("AwaitingCommand after restart tick"), Flow.GetState() == EBattleFlowState::AwaitingCommand);

		FBattleSetup InvalidSetup;
		TArray<FString> Errors;
		TestEqual(TEXT("invalid Begin rejected"), Flow.Begin(InvalidSetup, &Errors), ECommandResult::InvalidSetup);
		TestTrue(TEXT("errors populated"), !Errors.IsEmpty());
		TestTrue(TEXT("returned to Idle on failed Begin"), Flow.GetState() == EBattleFlowState::Idle);
	});
}

#endif
