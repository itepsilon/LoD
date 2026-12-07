#include "BattleProgression.h"
#include "BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	TArray<FHeroCampaignSpec> MakeTestHeroSpecs()
	{
		FHeroCampaignSpec Rhen;
		Rhen.HeroId = TEXT("Rhen");
		Rhen.BaseStats = { 420, 46, 18, 11 };
		Rhen.Chains = {
			{ TEXT("EmberRush"), 1 },
			{ TEXT("TwinFang"), 2 },
			{ TEXT("SkyfallEdge"), 4 }
		};

		FHeroCampaignSpec Iselle;
		Iselle.HeroId = TEXT("Iselle");
		Iselle.BaseStats = { 330, 38, 12, 15 };
		Iselle.Chains = {
			{ TEXT("NeedleDance"), 1 },
			{ TEXT("GaleThread"), 2 },
			{ TEXT("AetherSpiral"), 4 }
		};
		return { Rhen, Iselle };
	}

	TArray<FBattleItemSpec> MakeTestCatalog()
	{
		return {
			{ TEXT("SunleafTonic"), EBattleItemEffect::HealHP, 180 },
			{ TEXT("CinderDraught"), EBattleItemEffect::RestoreSpirit, 50 },
			{ TEXT("DawnsparkBalm"), EBattleItemEffect::ReviveAlly, 50 },
			{ TEXT("SanctumMist"), EBattleItemEffect::PartyHealHP, 160 }
		};
	}
}

BEGIN_DEFINE_SPEC(FBattleProgressionSpec, "Ascendant.BattleCore.Progression", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleProgressionSpec)

void FBattleProgressionSpec::Define()
{
	It(TEXT("computes XP levels scaled stats chain unlocks and equips unlocked Chain Strikes"), [this]()
	{
		TestEqual(TEXT("0 XP is Lv 1"), FBattleProgression::LevelForXP(0), 1);
		TestEqual(TEXT("149 XP is Lv 1"), FBattleProgression::LevelForXP(149), 1);
		TestEqual(TEXT("150 XP is Lv 2"), FBattleProgression::LevelForXP(150), 2);
		TestEqual(TEXT("650 XP is Lv 4"), FBattleProgression::LevelForXP(650), 4);
		TestEqual(TEXT("99999 XP caps at Lv 10"), FBattleProgression::LevelForXP(99999), BattleRules::MaxHeroLevel);

		const FCombatantStats Base = { 420, 46, 18, 11 };
		const FCombatantStats Lv1 = FBattleProgression::ComputeScaledStats(Base, 1);
		const FCombatantStats Lv2 = FBattleProgression::ComputeScaledStats(Base, 2);
		const FCombatantStats Lv3 = FBattleProgression::ComputeScaledStats(Base, 3);
		TestEqual(TEXT("Lv 1 preserves base MaxHP"), Lv1.MaxHP, 420);
		TestEqual(TEXT("Lv 2 scales MaxHP by +8 percent"), Lv2.MaxHP, FMath::RoundToInt(420.0f * 1.08f));
		TestEqual(TEXT("Lv 2 keeps odd-delta Speed"), Lv2.Speed, 11);
		TestEqual(TEXT("Lv 3 adds +1 Speed"), Lv3.Speed, 12);

		const TArray<FHeroCampaignSpec> Specs = MakeTestHeroSpecs();
		FCampaignState State = FBattleProgression::MakeInitialState(Specs, { { TEXT("SunleafTonic"), 4 } });

		TestEqual(TEXT("Party has 2 heroes"), State.Party.Num(), 2);
		TestEqual(TEXT("Rhen starts equipped with EmberRush"), State.Party[0].EquippedChainId, FName(TEXT("EmberRush")));
		TestFalse(TEXT("Cannot equip Lv 2 TwinFang at Lv 1"), FBattleProgression::EquipChainStrike(State, Specs, 0, TEXT("TwinFang")));

		State.Party[0].Level = 2;
		TestTrue(TEXT("Can equip TwinFang at Lv 2"), FBattleProgression::EquipChainStrike(State, Specs, 0, TEXT("TwinFang")));
		TestEqual(TEXT("EquippedChainId updated to TwinFang"), State.Party[0].EquippedChainId, FName(TEXT("TwinFang")));
	});

	It(TEXT("applies Victory XP level-ups 1-HP KO revival Mastery rank-ups and 32-item pouch cap"), [this]()
	{
		const TArray<FHeroCampaignSpec> Specs = MakeTestHeroSpecs();
		FCampaignState State = FBattleProgression::MakeInitialState(Specs, { { TEXT("SunleafTonic"), 30 } });
		State.Party[0].ChainCompletions.Add(TEXT("EmberRush"), 9);

		FBattleSetup Setup;
		Setup.Settings.Seed = 5;
		Setup.Settings.bAutoStrike = true;
		Setup.ItemCatalog = MakeTestCatalog();
		Setup.Inventory = State.Inventory;

		FCombatantSetup RhenSetup;
		RhenSetup.Id = TEXT("Rhen");
		RhenSetup.Side = EBattleSide::Party;
		RhenSetup.Stats = Specs[0].BaseStats;
		RhenSetup.ChainStrike.Id = TEXT("EmberRush");
		RhenSetup.ChainStrike.Beats = { { 0.50, 0.05, 0.12, 5.0f, 35 } };
		RhenSetup.ChainStrikeCompletions = 9;
		RhenSetup.AscendedStrike.Zones = { { 0.2f, 0.4f } };

		FCombatantSetup IselleSetup = RhenSetup;
		IselleSetup.Id = TEXT("Iselle");
		IselleSetup.Stats = Specs[1].BaseStats;
		IselleSetup.InitialHP = 1;
		IselleSetup.ChainStrike.Id = TEXT("NeedleDance");
		IselleSetup.ChainStrikeCompletions = 0;

		FCombatantSetup EnemySetup;
		EnemySetup.Id = TEXT("Warden");
		EnemySetup.Side = EBattleSide::Enemy;
		EnemySetup.Stats = { 120, 150, 5, 50 };
		EnemySetup.Behavior = { 1.0f, 0.0f, 0.0f, 0.0f };
		EnemySetup.XPReward = 200;

		Setup.Combatants = { RhenSetup, IselleSetup, EnemySetup };

		FBattleSimulation Sim;
		TestEqual(TEXT("Sim started"), Sim.Start(Setup), ECommandResult::Ok);
		Sim.ConsumeEvents();

		for (int32 Guard = 0; Guard < 12 && Sim.GetCombatant(1).IsAlive() && Sim.GetPhase() == EBattlePhase::AwaitingCommand; ++Guard)
		{
			TestEqual(TEXT("Party defends until Warden KOs 1-HP Iselle"), Sim.Defend(), ECommandResult::Ok);
			Sim.ConsumeEvents();
		}
		TestFalse(TEXT("Iselle is KO'd before Victory"), Sim.GetCombatant(1).IsAlive());
		TestEqual(TEXT("Rhen holds active turn for finishing blow"), Sim.GetActiveCombatant(), 0);

		TestEqual(TEXT("Rhen attacks Warden"), Sim.Attack(2), ECommandResult::Ok);
		Sim.AdvanceTime(2.0);
		Sim.ConsumeEvents();
		TestEqual(TEXT("Battle reached Victory"), Sim.GetPhase(), EBattlePhase::Victory);

		const TArray<FEncounterDropSpec> Drops = {
			{ TEXT("SunleafTonic"), 2 },
			{ TEXT("CinderDraught"), 3 }
		};
		FVictorySummary Summary;
		FBattleProgression::ApplyBattleVictory(State, Specs, Sim, 200, Drops, TEXT("OuterSteps"), Summary);

		TestEqual(TEXT("Summary records 200 XP"), Summary.EarnedXP, 200);
		TestTrue(TEXT("OuterSteps marked cleared"), State.ClearedEncounters.Contains(TEXT("OuterSteps")));
		TestEqual(TEXT("Rhen leveled to Lv 2"), State.Party[0].Level, 2);
		TestEqual(TEXT("Iselle leveled to Lv 2"), State.Party[1].Level, 2);
		TestEqual(TEXT("Rhen EmberRush completions persisted at 10"), State.Party[0].ChainCompletions[TEXT("EmberRush")], 10);
		TestEqual(TEXT("Mastery rank for 10 completions is 2"), FBattleProgression::GetMasteryRank(10), 2);
		if (TestEqual(TEXT("Summary records two hero deltas"), Summary.HeroDeltas.Num(), 2))
		{
			TestTrue(TEXT("Summary captured TwinFang unlock"), Summary.HeroDeltas[0].UnlockedChains.Contains(TEXT("TwinFang")));
			TestTrue(TEXT("Iselle revived from KO"), Summary.HeroDeltas[1].bRevivedFromKO);
			const int32 ExpectedIselleHP = 1 + (Summary.HeroDeltas[1].NewStats.MaxHP - Summary.HeroDeltas[1].OldStats.MaxHP);
			TestEqual(TEXT("Iselle revived to 1 HP plus Lv 2 MaxHP delta"), State.Party[1].CurrentHP, ExpectedIselleHP);
		}
		TestEqual(TEXT("Total pouch clamped at 32 items"), FBattleProgression::TotalPouchCount(State.Inventory), 32);
		TestEqual(TEXT("3 items reported as overflow"), Summary.OverflowItemCount, 3);
	});

	It(TEXT("handles Camp healing Rest encounter unlock gating and corrupted save sanitization"), [this]()
	{
		const TArray<FHeroCampaignSpec> Specs = MakeTestHeroSpecs();
		const TArray<FBattleItemSpec> Catalog = MakeTestCatalog();
		FCampaignState State = FBattleProgression::MakeInitialState(
			Specs,
			{ { TEXT("SunleafTonic"), 1 }, { TEXT("CinderDraught"), 1 }, { TEXT("SanctumMist"), 1 } });

		State.Party[0].CurrentHP = 100;
		State.Party[1].CurrentHP = 330;

		TestFalse(TEXT("RestoreSpirit disallowed in Camp"), FBattleProgression::UseCampItem(State, Specs, Catalog, 1, 0));
		TestFalse(TEXT("HealHP disallowed on full-HP Iselle"), FBattleProgression::UseCampItem(State, Specs, Catalog, 0, 1));
		TestTrue(TEXT("HealHP succeeds on injured Rhen"), FBattleProgression::UseCampItem(State, Specs, Catalog, 0, 0));
		TestEqual(TEXT("Rhen healed from 100 to 280 in Camp"), State.Party[0].CurrentHP, 280);

		FBattleProgression::RestAtCamp(State, Specs);
		TestEqual(TEXT("Camp Rest restores Rhen to 420"), State.Party[0].CurrentHP, 420);

		TArray<FEncounterCampaignSpec> Encounters = {
			{ TEXT("OuterSteps"), 1, {} },
			{ TEXT("ColonnadeWardens"), 2, {} }
		};
		TestTrue(TEXT("Encounter 0 unlocked initially"), FBattleProgression::IsEncounterUnlocked(State, Encounters, 0));
		TestFalse(TEXT("Encounter 1 locked before OuterSteps clear"), FBattleProgression::IsEncounterUnlocked(State, Encounters, 1));
		State.ClearedEncounters.Add(TEXT("OuterSteps"));
		TestTrue(TEXT("Encounter 1 unlocked after OuterSteps clear"), FBattleProgression::IsEncounterUnlocked(State, Encounters, 1));

		State.Party[0].Level = 99;
		State.Party[0].XP = -50;
		State.Party[0].CurrentHP = 99999;
		State.Party[0].EquippedChainId = TEXT("BogusChain");
		State.Inventory = { { TEXT("SunleafTonic"), 50 }, { TEXT("UnknownItem"), 5 } };
		FBattleProgression::SanitizeLoadedState(State, Specs, Catalog, Encounters);

		TestEqual(TEXT("Sanitized XP non-negative"), State.Party[0].XP, 0);
		TestEqual(TEXT("Sanitized Level matches XP (Lv 1)"), State.Party[0].Level, 1);
		TestEqual(TEXT("Sanitized CurrentHP clamped to Lv 1 MaxHP"), State.Party[0].CurrentHP, 420);
		TestEqual(TEXT("Sanitized EquippedChainId falls back to EmberRush"), State.Party[0].EquippedChainId, FName(TEXT("EmberRush")));
		TestEqual(TEXT("Sanitized pouch pruned unknown item and clamped to 32"), FBattleProgression::TotalPouchCount(State.Inventory), 32);
	});
}

#endif
