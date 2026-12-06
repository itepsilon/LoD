#pragma once

#include "BattleTypes.h"
#include "Data/BattleDefinitions.h"
#include "UObject/Package.h"

/** Shared builders for AscendantGame automation tests. */
namespace AscendantTestFixtures
{
	inline FChainStrikeDefinition MakeThreeBeatChain()
	{
		FChainStrikeDefinition Chain;
		Chain.Id = FName(TEXT("TestChain"));
		const double BeatTimes[3] = { 0.8, 1.4, 2.0 };
		for (int32 BeatIndex = 0; BeatIndex < 3; ++BeatIndex)
		{
			FBeatDefinition& Beat = Chain.Beats.AddDefaulted_GetRef();
			Beat.TargetTime = BeatTimes[BeatIndex];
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
		Hero.Stats.MaxHP = 300;
		Hero.Stats.Attack = 40;
		Hero.Stats.Defense = 15;
		Hero.Stats.Speed = Speed;
		Hero.ChainStrike = MakeThreeBeatChain();
		Hero.AscendedStrike = MakeDial();
		return Hero;
	}

	inline FCombatantSetup MakeEnemy(FName Id, int32 Speed = 5, int32 MaxHP = 120)
	{
		FCombatantSetup Enemy;
		Enemy.Id = Id;
		Enemy.Side = EBattleSide::Enemy;
		Enemy.Stats.MaxHP = MaxHP;
		Enemy.Stats.Attack = 25;
		Enemy.Stats.Defense = 10;
		Enemy.Stats.Speed = Speed;
		Enemy.Behavior.BasicWeight = 1.0f;
		Enemy.XPReward = 20;
		return Enemy;
	}

	/** Index 0: hero (Speed 10). Index 1: enemy (Speed 5, MaxHP 120). */
	inline FBattleSetup MakeOneVsOne(int32 Seed = 42)
	{
		FBattleSetup Setup;
		Setup.Combatants.Add(MakeHero(FName(TEXT("Hero0"))));
		Setup.Combatants.Add(MakeEnemy(FName(TEXT("Enemy0"))));
		Setup.Settings.Seed = Seed;
		return Setup;
	}

	/** Indices 0..2: heroes. Indices 3..5: enemies. */
	inline FBattleSetup MakeThreeVsThree(int32 Seed = 7)
	{
		FBattleSetup Setup;
		Setup.Combatants.Add(MakeHero(FName(TEXT("Hero0")), 12));
		Setup.Combatants.Add(MakeHero(FName(TEXT("Hero1")), 10));
		Setup.Combatants.Add(MakeHero(FName(TEXT("Hero2")), 8));
		Setup.Combatants.Add(MakeEnemy(FName(TEXT("Enemy0")), 6));
		Setup.Combatants.Add(MakeEnemy(FName(TEXT("Enemy1")), 5));
		Setup.Combatants.Add(MakeEnemy(FName(TEXT("Enemy2")), 4));
		Setup.Settings.Seed = Seed;
		return Setup;
	}

	inline bool AnyContains(const TArray<FString>& Messages, const TCHAR* Fragment)
	{
		return Messages.ContainsByPredicate([Fragment](const FString& Message) { return Message.Contains(Fragment); });
	}

	inline UChainStrikeDefinition* MakeTransientChain(const FChainStrikeDefinition& Core)
	{
		UChainStrikeDefinition* Asset = NewObject<UChainStrikeDefinition>(GetTransientPackage());
		Asset->ChainId = Core.Id;
		Asset->DisplayName = FText::FromName(Core.Id.IsNone() ? FName(TEXT("Chain")) : Core.Id);
		Asset->Beats.Reserve(Core.Beats.Num());
		for (const FBeatDefinition& CoreBeat : Core.Beats)
		{
			FBeatSpec& Spec = Asset->Beats.AddDefaulted_GetRef();
			Spec.TargetTime = CoreBeat.TargetTime;
			Spec.PerfectWindow = CoreBeat.PerfectWindow;
			Spec.GoodWindow = CoreBeat.GoodWindow;
			Spec.DamageMultiplier = CoreBeat.DamageMultiplier;
			Spec.SpiritGain = CoreBeat.SpiritGain;
		}
		return Asset;
	}

	inline UCombatantDefinition* MakeTransientHero(FName Id, int32 Speed = 10)
	{
		const FCombatantSetup CoreHero = MakeHero(Id, Speed);
		UCombatantDefinition* Asset = NewObject<UCombatantDefinition>(GetTransientPackage());
		Asset->CombatantId = Id;
		Asset->DisplayName = FText::FromName(Id);
		Asset->MaxHP = CoreHero.Stats.MaxHP;
		Asset->Attack = CoreHero.Stats.Attack;
		Asset->Defense = CoreHero.Stats.Defense;
		Asset->Speed = CoreHero.Stats.Speed;
		Asset->ChainStrikes.Add(MakeTransientChain(CoreHero.ChainStrike));
		Asset->EquippedChainStrike = 0;
		Asset->AscendedStrike.SweepPeriod = CoreHero.AscendedStrike.SweepPeriod;
		Asset->AscendedStrike.MaxPresses = CoreHero.AscendedStrike.MaxPresses;
		Asset->AscendedStrike.MoveMultiplier = CoreHero.AscendedStrike.MoveMultiplier;
		for (const FDialZone& CoreZone : CoreHero.AscendedStrike.Zones)
		{
			FDialZoneSpec& ZoneSpec = Asset->AscendedStrike.Zones.AddDefaulted_GetRef();
			ZoneSpec.Start = CoreZone.Start;
			ZoneSpec.End = CoreZone.End;
		}
		return Asset;
	}

	inline UEnemyDefinition* MakeTransientEnemy(FName Id, int32 Speed = 5, int32 MaxHP = 120)
	{
		const FCombatantSetup CoreEnemy = MakeEnemy(Id, Speed, MaxHP);
		UEnemyDefinition* Asset = NewObject<UEnemyDefinition>(GetTransientPackage());
		Asset->EnemyId = Id;
		Asset->DisplayName = FText::FromName(Id);
		Asset->MaxHP = CoreEnemy.Stats.MaxHP;
		Asset->Attack = CoreEnemy.Stats.Attack;
		Asset->Defense = CoreEnemy.Stats.Defense;
		Asset->Speed = CoreEnemy.Stats.Speed;
		Asset->BasicWeight = CoreEnemy.Behavior.BasicWeight;
		Asset->StrongWeight = CoreEnemy.Behavior.StrongWeight;
		Asset->BuffWeight = CoreEnemy.Behavior.BuffWeight;
		Asset->CounterChance = CoreEnemy.Behavior.CounterChance;
		Asset->XPReward = CoreEnemy.XPReward;
		return Asset;
	}

	inline UBattleEncounterDefinition* MakeTransientEncounter(int32 NumHeroes, int32 NumEnemies, int32 Seed = 7)
	{
		UBattleEncounterDefinition* Asset = NewObject<UBattleEncounterDefinition>(GetTransientPackage());
		Asset->bRandomizeSeed = false;
		Asset->Seed = Seed;
		for (int32 HeroIndex = 0; HeroIndex < NumHeroes; ++HeroIndex)
		{
			Asset->Party.Add(MakeTransientHero(FName(*FString::Printf(TEXT("Hero%d"), HeroIndex)), 12 - HeroIndex));
		}
		for (int32 EnemyIndex = 0; EnemyIndex < NumEnemies; ++EnemyIndex)
		{
			Asset->Enemies.Add(MakeTransientEnemy(FName(*FString::Printf(TEXT("Enemy%d"), EnemyIndex)), 6 - EnemyIndex));
		}
		return Asset;
	}
}
