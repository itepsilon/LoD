#include "BattleSimulation.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "Tests/BattleSimTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BattleScriptedTests
{
	FBattleSetup MakeScriptedSetup(int32 Seed)
	{
		using namespace BattleTestFixtures;
		FBattleSetup BattleSetup;
		BattleSetup.Settings.Seed = Seed;

		const TCHAR* HeroIds[] = { TEXT("Vanguard"), TEXT("Warden"), TEXT("Seer") };
		const int32 HeroSpeeds[] = { 12, 10, 8 };
		for (int32 HeroIndex = 0; HeroIndex < 3; ++HeroIndex)
		{
			FCombatantSetup Hero = MakeHero(FName(HeroIds[HeroIndex]), HeroSpeeds[HeroIndex]);
			Hero.Stats.MaxHP = 300;
			Hero.Stats.Defense = 12;
			BattleSetup.Combatants.Add(Hero);
		}

		FCombatantSetup Grunt = MakeEnemy(FName(TEXT("Grunt")));
		Grunt.Stats = FCombatantStats{ 600, 18, 5, 9 };
		Grunt.XPReward = 10;
		BattleSetup.Combatants.Add(Grunt);

		FCombatantSetup Brute = MakeEnemy(FName(TEXT("Brute")));
		Brute.Stats = FCombatantStats{ 900, 24, 8, 6 };
		Brute.Behavior.BasicWeight = 0.6f;
		Brute.Behavior.StrongWeight = 0.4f;
		Brute.XPReward = 20;
		BattleSetup.Combatants.Add(Brute);

		FCombatantSetup Trickster = MakeEnemy(FName(TEXT("Trickster")));
		Trickster.Stats = FCombatantStats{ 500, 16, 4, 11 };
		Trickster.Behavior.BasicWeight = 0.6f;
		Trickster.Behavior.BuffWeight = 0.4f;
		Trickster.Behavior.CounterChance = 0.25f;
		Trickster.XPReward = 15;
		BattleSetup.Combatants.Add(Trickster);

		return BattleSetup;
	}

	/** Policy: Ascend when Spirit is full, otherwise strike the first living enemy with perfect timing. */
	int32 RunScriptedBattle(int32 Seed, TArray<FBattleEvent>& OutEvents, EBattlePhase& OutPhase)
	{
		using namespace BattleSimTestHelpers;
		FBattleSimulation Sim;
		Sim.Start(MakeScriptedSetup(Seed));
		OutEvents = Sim.ConsumeEvents();
		int32 Calls = 1;

		for (int32 Guard = 0; Guard < 1000 && !Sim.IsOver(); ++Guard)
		{
			const FCombatantState& Hero = Sim.GetCombatant(Sim.GetActiveCombatant());
			if (!Hero.IsAscended() && Hero.Spirit >= BattleRules::MaxSpirit)
			{
				Sim.Ascend();
				++Calls;
			}
			else
			{
				int32 Target = INDEX_NONE;
				for (int32 Index = 0; Index < Sim.NumCombatants(); ++Index)
				{
					const FCombatantState& Candidate = Sim.GetCombatant(Index);
					if (Candidate.Setup.Side == EBattleSide::Enemy && Candidate.IsAlive())
					{
						Target = Index;
						break;
					}
				}
				Sim.Attack(Target);
				++Calls;
				if (Sim.GetPhase() == EBattlePhase::ChainStrike)
				{
					Calls += PressPerfectChain(Sim);
				}
				else if (Sim.GetPhase() == EBattlePhase::AscendedStrike)
				{
					Calls += PressPerfectDial(Sim);
				}
			}
			OutEvents.Append(Sim.ConsumeEvents());
		}
		OutPhase = Sim.GetPhase();
		return Calls;
	}

	bool SameEvent(const FBattleEvent& A, const FBattleEvent& B)
	{
		return A.Type == B.Type && A.Source == B.Source && A.Target == B.Target && A.Amount == B.Amount
			&& A.BeatResult == B.BeatResult && A.bFlag == B.bFlag && A.Index == B.Index;
	}
}

BEGIN_DEFINE_SPEC(FBattleScriptedBattleSpec, "Ascendant.BattleCore.ScriptedBattle", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleScriptedBattleSpec)

void FBattleScriptedBattleSpec::Define()
{
	using namespace BattleScriptedTests;
	using namespace BattleSimTestHelpers;

	It(TEXT("wins a full three-versus-three battle with perfect inputs"), [this]()
	{
		TArray<FBattleEvent> Events;
		EBattlePhase FinalPhase = EBattlePhase::NotStarted;
		RunScriptedBattle(2026, Events, FinalPhase);

		TestTrue(TEXT("victory"), FinalPhase == EBattlePhase::Victory);
		TestTrue(TEXT("at least one Ascension"), CountEvents(Events, EBattleEventType::Ascended) >= 1);
		const TArray<FBattleEvent> Wins = FilterEvents(Events, EBattleEventType::Victory);
		TestTrue(TEXT("total XP 45"), Wins.Num() == 1 && Wins[0].Amount == 45);
		for (int32 EnemyIndex = 3; EnemyIndex < 6; ++EnemyIndex)
		{
			const int32 Defeats = Events.FilterByPredicate([EnemyIndex](const FBattleEvent& Event)
			{
				return Event.Type == EBattleEventType::CombatantDefeated && Event.Target == EnemyIndex;
			}).Num();
			TestEqual(TEXT("each enemy defeated exactly once"), Defeats, 1);
		}
	});

	It(TEXT("is deterministic for a given seed"), [this]()
	{
		TArray<FBattleEvent> First;
		TArray<FBattleEvent> Second;
		EBattlePhase FirstPhase = EBattlePhase::NotStarted;
		EBattlePhase SecondPhase = EBattlePhase::NotStarted;
		RunScriptedBattle(7, First, FirstPhase);
		RunScriptedBattle(7, Second, SecondPhase);
		if (!TestEqual(TEXT("same event count"), First.Num(), Second.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < First.Num(); ++Index)
		{
			if (!SameEvent(First[Index], Second[Index]))
			{
				AddError(FString::Printf(TEXT("events diverge at index %d"), Index));
				return;
			}
		}
		TestTrue(TEXT("same outcome"), FirstPhase == SecondPhase);
	});

	It(TEXT("processes commands within the 100 us budget"), [this]()
	{
		int32 TotalCalls = 0;
		const double StartSeconds = FPlatformTime::Seconds();
		for (int32 Seed = 0; Seed < 50; ++Seed)
		{
			TArray<FBattleEvent> Events;
			EBattlePhase FinalPhase = EBattlePhase::NotStarted;
			TotalCalls += RunScriptedBattle(Seed, Events, FinalPhase);
			if (FinalPhase != EBattlePhase::Victory && FinalPhase != EBattlePhase::Defeat)
			{
				AddError(FString::Printf(TEXT("seed %d did not finish"), Seed));
			}
		}
		const double ElapsedMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
		const double MsPerCall = ElapsedMs / static_cast<double>(FMath::Max(1, TotalCalls));
		AddInfo(FString::Printf(TEXT("%d calls, %.4f ms per call"), TotalCalls, MsPerCall));
		TestTrue(TEXT("under 0.1 ms per call"), MsPerCall < 0.1);
	});
}

#endif
