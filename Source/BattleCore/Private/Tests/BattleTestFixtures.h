#pragma once

#include "BattleTypes.h"

/** Shared builders for BattleCore tests. Beats at 0.5 s, 1.0 s, 1.5 s; dial zones centred at 0.25 and 0.75. */
namespace BattleTestFixtures
{
	inline FChainStrikeDefinition MakeThreeBeatChain()
	{
		FChainStrikeDefinition Chain;
		Chain.Id = FName(TEXT("TestChain"));
		for (int32 BeatIndex = 0; BeatIndex < 3; ++BeatIndex)
		{
			FBeatDefinition& Beat = Chain.Beats.AddDefaulted_GetRef();
			Beat.TargetTime = 0.5 + 0.5 * static_cast<double>(BeatIndex);
			Beat.PerfectWindow = 0.05;
			Beat.GoodWindow = 0.12;
			Beat.DamageMultiplier = 1.0f;
			Beat.SpiritGain = 10;
		}
		return Chain;
	}

	inline FAscendedStrikeDefinition MakeDial()
	{
		FAscendedStrikeDefinition Dial;
		Dial.SweepPeriod = 1.0;
		Dial.Zones = { FDialZone{ 0.2f, 0.3f }, FDialZone{ 0.7f, 0.8f } };
		Dial.MaxPresses = 5;
		Dial.MoveMultiplier = 0.8f;
		return Dial;
	}

	inline FCombatantSetup MakeHero(FName Id, int32 Speed = 10)
	{
		FCombatantSetup Hero;
		Hero.Id = Id;
		Hero.Side = EBattleSide::Party;
		Hero.Stats.MaxHP = 100;
		Hero.Stats.Attack = 30;
		Hero.Stats.Defense = 10;
		Hero.Stats.Speed = Speed;
		Hero.ChainStrike = MakeThreeBeatChain();
		Hero.AscendedStrike = MakeDial();
		return Hero;
	}

	inline FCombatantSetup MakeEnemy(FName Id, int32 Speed = 5)
	{
		FCombatantSetup Enemy;
		Enemy.Id = Id;
		Enemy.Side = EBattleSide::Enemy;
		Enemy.Stats.MaxHP = 500;
		Enemy.Stats.Attack = 20;
		Enemy.Stats.Defense = 5;
		Enemy.Stats.Speed = Speed;
		Enemy.Behavior.BasicWeight = 1.0f;
		Enemy.XPReward = 10;
		return Enemy;
	}

	/** Index 0: hero (Speed 10). Index 1: enemy (Speed 5). */
	inline FBattleSetup MakeOneVsOne(int32 Seed = 42)
	{
		FBattleSetup BattleSetup;
		BattleSetup.Combatants.Add(MakeHero(FName(TEXT("Hero"))));
		BattleSetup.Combatants.Add(MakeEnemy(FName(TEXT("Enemy"))));
		BattleSetup.Settings.Seed = Seed;
		return BattleSetup;
	}

	inline bool AnyContains(const TArray<FString>& Messages, const TCHAR* Fragment)
	{
		return Messages.ContainsByPredicate([Fragment](const FString& Message) { return Message.Contains(Fragment); });
	}
}
