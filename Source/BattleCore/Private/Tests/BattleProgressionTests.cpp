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

	It(TEXT("scales MaxMP unlocks Lv 3 spells carries MP across Victory restores MP in Camp and sanitizes legacy MP"), [this]()
	{
		FHeroCampaignSpec RhenSpec;
		RhenSpec.HeroId = TEXT("Rhen");
		RhenSpec.BaseStats = FCombatantStats{ 420, 46, 18, 11, 60 };
		RhenSpec.Chains = { { TEXT("EmberRush"), 1 }, { TEXT("TwinFang"), 2 } };
		RhenSpec.Spells = { { TEXT("CinderFlare"), 1 }, { TEXT("SolarTempest"), 3 } };

		const FCombatantStats ZeroMPBase{ 100, 10, 10, 10, 0 };
		TestEqual(TEXT("Zero base MaxMP stays 0 at Lv 5"), FBattleProgression::ComputeScaledStats(ZeroMPBase, 5).MaxMP, 0);

		const FCombatantStats Lv1Stats = FBattleProgression::ComputeScaledStats(RhenSpec.BaseStats, 1);
		const FCombatantStats Lv3Stats = FBattleProgression::ComputeScaledStats(RhenSpec.BaseStats, 3);
		TestEqual(TEXT("Lv 1 MaxMP is 60"), Lv1Stats.MaxMP, 60);
		TestEqual(TEXT("Lv 3 MaxMP scales +16% to 70"), Lv3Stats.MaxMP, 70);

		const TArray<FBattleItemSpec> Catalog = {
			FBattleItemSpec{ TEXT("MoondewPhial"), EBattleItemEffect::RestoreMP, 40 }
		};
		FCampaignState State = FBattleProgression::MakeInitialState(
			{ RhenSpec },
			{ { TEXT("MoondewPhial"), 2 } });

		TestEqual(TEXT("Initial CurrentMP equals Lv 1 MaxMP"), State.Party[0].CurrentMP, 60);
		TestTrue(TEXT("CinderFlare unlocked at Lv 1"), FBattleProgression::IsSpellUnlocked(RhenSpec, State.Party[0], TEXT("CinderFlare")));
		TestFalse(TEXT("SolarTempest locked at Lv 1"), FBattleProgression::IsSpellUnlocked(RhenSpec, State.Party[0], TEXT("SolarTempest")));

		// Camp RestoreMP rejected at full MP, succeeds when MP spent, clamps to MaxMP
		TestFalse(TEXT("MoondewPhial rejected at full MP"), FBattleProgression::CanUseCampItem(State, { RhenSpec }, Catalog, 0, 0));
		State.Party[0].CurrentMP = 15;
		TestTrue(TEXT("MoondewPhial usable at 15/60 MP"), FBattleProgression::CanUseCampItem(State, { RhenSpec }, Catalog, 0, 0));
		TestTrue(TEXT("UseCampItem MoondewPhial succeeds"), FBattleProgression::UseCampItem(State, { RhenSpec }, Catalog, 0, 0));
		TestEqual(TEXT("MP restored from 15 to 55"), State.Party[0].CurrentMP, 55);
		TestEqual(TEXT("Pouch quantity decremented to 1"), State.Inventory[0].Quantity, 1);
		TestTrue(TEXT("UseCampItem second MoondewPhial succeeds at 55/60 MP"), FBattleProgression::UseCampItem(State, { RhenSpec }, Catalog, 0, 0));
		TestEqual(TEXT("MP clamped to 60 on second MoondewPhial"), State.Party[0].CurrentMP, 60);
		TestEqual(TEXT("Depleted MoondewPhial slot removed"), State.Inventory.Num(), 0);

		// Camp RestoreMP rejected for zero-MaxMP hero
		FHeroCampaignSpec ZeroMPSpec;
		ZeroMPSpec.HeroId = TEXT("Construct");
		ZeroMPSpec.BaseStats = ZeroMPBase;
		const FCampaignState ZeroMPState = FBattleProgression::MakeInitialState({ ZeroMPSpec }, { { TEXT("MoondewPhial"), 1 } });
		TestFalse(TEXT("MoondewPhial rejected when hero has 0 MaxMP"), FBattleProgression::CanUseCampItem(ZeroMPState, { ZeroMPSpec }, Catalog, 0, 0));

		// RestAtCamp restores full HP and full MP
		State.Party[0].CurrentHP = 100;
		State.Party[0].CurrentMP = 10;
		FBattleProgression::RestAtCamp(State, { RhenSpec });
		TestEqual(TEXT("RestAtCamp restored full HP"), State.Party[0].CurrentHP, 420);
		TestEqual(TEXT("RestAtCamp restored full MP"), State.Party[0].CurrentMP, 60);

		// Battle Victory carries MP and unlocks Lv 3 spell SolarTempest
		FBattleSetup BattleSetup;
		BattleSetup.Settings.Seed = 5;
		BattleSetup.Settings.bAutoStrike = true;
		FCombatantSetup HeroSetup;
		HeroSetup.Id = TEXT("Rhen");
		HeroSetup.Side = EBattleSide::Party;
		HeroSetup.Stats = Lv1Stats;
		HeroSetup.InitialHP = 420;
		HeroSetup.InitialMP = 25;
		HeroSetup.ChainStrike.Id = TEXT("EmberRush");
		HeroSetup.ChainStrike.Beats.Add(FBeatDefinition{ 0.5, 0.05, 0.12, 1.0f, 10 });
		HeroSetup.AscendedStrike.SweepPeriod = 1.0;
		HeroSetup.AscendedStrike.Zones.Add(FDialZone{ 0.2f, 0.3f });
		HeroSetup.AscendedStrike.MaxPresses = 3;
		HeroSetup.AscendedStrike.MoveMultiplier = 0.8f;
		FCombatantSetup EnemySetup;
		EnemySetup.Id = TEXT("Dummy");
		EnemySetup.Side = EBattleSide::Enemy;
		EnemySetup.Stats = FCombatantStats{ 1, 1, 0, 1, 0 };
		EnemySetup.Behavior.BasicWeight = 1.0f;
		EnemySetup.XPReward = 400;
		BattleSetup.Combatants = { HeroSetup, EnemySetup };

		FBattleSimulation Sim;
		TestEqual(TEXT("Start ok"), Sim.Start(BattleSetup), ECommandResult::Ok);
		Sim.Attack(1);
		Sim.AdvanceTime(2.0);
		TestEqual(TEXT("Battle won"), Sim.GetPhase(), EBattlePhase::Victory);

		FVictorySummary Summary;
		FBattleProgression::ApplyBattleVictory(State, { RhenSpec }, Sim, 400, {}, TEXT("OuterSteps"), Summary);
		TestEqual(TEXT("Rhen reached Lv 3"), State.Party[0].Level, 3);
		TestEqual(TEXT("CurrentMP carried 25 + 10 level-up delta = 35"), State.Party[0].CurrentMP, 35);
		TestEqual(TEXT("Unlocked 1 spell at Lv 3"), Summary.HeroDeltas[0].UnlockedSpells.Num(), 1);
		if (Summary.HeroDeltas[0].UnlockedSpells.Num() == 1)
		{
			TestEqual(TEXT("Unlocked SolarTempest"), Summary.HeroDeltas[0].UnlockedSpells[0], FName(TEXT("SolarTempest")));
		}

		// ApplyBattleVictory missing-combatant path clamps CurrentMP and adds level-up MaxMP delta
		FHeroCampaignSpec IselleSpec;
		IselleSpec.HeroId = TEXT("Iselle");
		IselleSpec.BaseStats = FCombatantStats{ 330, 38, 12, 15, 75 };
		IselleSpec.Chains = { { TEXT("NeedleDance"), 1 } };
		IselleSpec.Spells = { { TEXT("GaleBlade"), 1 }, { TEXT("TempestHymn"), 3 } };
		FCampaignState TwoHeroState = FBattleProgression::MakeInitialState({ RhenSpec, IselleSpec }, {});
		TwoHeroState.Party[1].CurrentMP = 20;
		FVictorySummary TwoHeroSummary;
		FBattleProgression::ApplyBattleVictory(TwoHeroState, { RhenSpec, IselleSpec }, Sim, 400, {}, TEXT("OuterSteps"), TwoHeroSummary);
		const int32 IselleLv1MaxMP = FBattleProgression::ComputeScaledStats(IselleSpec.BaseStats, 1).MaxMP;
		const int32 IselleLv3MaxMP = FBattleProgression::ComputeScaledStats(IselleSpec.BaseStats, 3).MaxMP;
		TestEqual(TEXT("Bench hero Iselle kept 20 MP plus level-up MaxMP delta"), TwoHeroState.Party[1].CurrentMP, 20 + (IselleLv3MaxMP - IselleLv1MaxMP));
		TestTrue(TEXT("Bench hero Iselle unlocked Lv 3 TempestHymn"), TwoHeroSummary.HeroDeltas[1].UnlockedSpells.Contains(TEXT("TempestHymn")));

		// SanitizeLoadedState fills -1 MP to 100% MaxMP, clamps >MaxMP, and initializes missing heroes to Lv 1 MaxMP
		State.Party[0].CurrentMP = -1;
		FBattleProgression::SanitizeLoadedState(State, { RhenSpec }, Catalog, { { TEXT("OuterSteps"), 1, {} } });
		TestEqual(TEXT("Negative CurrentMP sanitized to 100% Lv 3 MaxMP"), State.Party[0].CurrentMP, Lv3Stats.MaxMP);

		State.Party[0].CurrentMP = 9999;
		FBattleProgression::SanitizeLoadedState(State, { RhenSpec }, Catalog, { { TEXT("OuterSteps"), 1, {} } });
		TestEqual(TEXT("Excessive CurrentMP clamped to MaxMP"), State.Party[0].CurrentMP, Lv3Stats.MaxMP);

		FCampaignState MissingHeroState;
		FBattleProgression::SanitizeLoadedState(MissingHeroState, { RhenSpec }, Catalog, { { TEXT("OuterSteps"), 1, {} } });
		TestEqual(TEXT("Missing hero initialized with Lv 1 MaxMP"), MissingHeroState.Party[0].CurrentMP, Lv1Stats.MaxMP);
	});
}

#endif
