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

	Describe(TEXT("Armory equipment loadouts and effective stats"), [this]()
	{
		auto MakeGearCatalog = []() -> TArray<FBattleGearSpec>
		{
			TArray<FBattleGearSpec> Gear;

			FBattleGearSpec IronBlade;
			IronBlade.Id = TEXT("IronBroadblade");
			IronBlade.Slot = EBattleGearSlot::Weapon;
			IronBlade.RestrictedHeroId = TEXT("Rhen");
			Gear.Add(IronBlade);

			FBattleGearSpec SunBlade;
			SunBlade.Id = TEXT("SunforgedBroadblade");
			SunBlade.Slot = EBattleGearSlot::Weapon;
			SunBlade.RestrictedHeroId = TEXT("Rhen");
			SunBlade.StatBonus = { 40, 14, 0, 0, 0 };
			SunBlade.SpiritGainBonus = 0.10f;
			Gear.Add(SunBlade);

			FBattleGearSpec ZephyrFoil;
			ZephyrFoil.Id = TEXT("ZephyrFoil");
			ZephyrFoil.Slot = EBattleGearSlot::Weapon;
			ZephyrFoil.RestrictedHeroId = TEXT("Iselle");
			Gear.Add(ZephyrFoil);

			FBattleGearSpec Wayfarer;
			Wayfarer.Id = TEXT("WayfarerBrigandine");
			Wayfarer.Slot = EBattleGearSlot::Armor;
			Gear.Add(Wayfarer);

			FBattleGearSpec Stoneward;
			Stoneward.Id = TEXT("StonewardHauberk");
			Stoneward.Slot = EBattleGearSlot::Armor;
			Stoneward.StatBonus = { 50, 0, 8, 0, 0 };
			Stoneward.WardElement = EBattleElement::Stone;
			Gear.Add(Stoneward);

			FBattleGearSpec Vanguard;
			Vanguard.Id = TEXT("VanguardCrest");
			Vanguard.Slot = EBattleGearSlot::Relic;
			Vanguard.StatBonus = { 0, 0, 0, 2, 0 };
			Vanguard.SpiritGainBonus = 0.25f;
			Gear.Add(Vanguard);

			FBattleGearSpec Cinderward;
			Cinderward.Id = TEXT("CinderwardTalisman");
			Cinderward.Slot = EBattleGearSlot::Relic;
			Cinderward.StatBonus = { 0, 0, 4, 0, 25 };
			Cinderward.WardElement = EBattleElement::Ember;
			Cinderward.ImmuneStatus = EBattleStatus::Burn;
			Cinderward.SpellPowerBonus = 0.25f;
			Gear.Add(Cinderward);

			return Gear;
		};

		auto MakeTwoHeroes = []() -> TArray<FHeroCampaignSpec>
		{
			FHeroCampaignSpec Rhen;
			Rhen.HeroId = TEXT("Rhen");
			Rhen.BaseStats = { 420, 46, 18, 11, 60 };
			Rhen.Chains = { { TEXT("EmberRush"), 1 } };
			Rhen.StarterGear.WeaponId = TEXT("IronBroadblade");
			Rhen.StarterGear.ArmorId = TEXT("WayfarerBrigandine");

			FHeroCampaignSpec Iselle;
			Iselle.HeroId = TEXT("Iselle");
			Iselle.BaseStats = { 330, 38, 13, 15, 80 };
			Iselle.Chains = { { TEXT("NeedleDance"), 1 } };
			Iselle.StarterGear.WeaponId = TEXT("ZephyrFoil");
			Iselle.StarterGear.ArmorId = TEXT("WayfarerBrigandine");

			return { Rhen, Iselle };
		};

		It(TEXT("tracks Owned minus Equipped stock enforces hero weapon restrictions and supports Relic unequip"), [this, MakeGearCatalog, MakeTwoHeroes]()
		{
			const TArray<FBattleGearSpec> Gear = MakeGearCatalog();
			const TArray<FHeroCampaignSpec> Heroes = MakeTwoHeroes();

			FCampaignState State = FBattleProgression::MakeInitialState(
				Heroes,
				{},
				Gear,
				{ { TEXT("VanguardCrest"), 1 } });

			TestEqual(TEXT("Rhen starts with IronBroadblade"), State.Party[0].EquippedGear.WeaponId, FName(TEXT("IronBroadblade")));
			TestEqual(TEXT("Iselle starts with ZephyrFoil"), State.Party[1].EquippedGear.WeaponId, FName(TEXT("ZephyrFoil")));
			TestEqual(TEXT("Starter armor stock covers both heroes"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("WayfarerBrigandine")), 2);
			TestEqual(TEXT("Starter armor available is 0 while both wear it"), FBattleProgression::GetAvailableGearCount(State, TEXT("WayfarerBrigandine")), 0);
			TestEqual(TEXT("VanguardCrest owned 1"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("VanguardCrest")), 1);
			TestEqual(TEXT("VanguardCrest available 1"), FBattleProgression::GetAvailableGearCount(State, TEXT("VanguardCrest")), 1);

			// Hero restriction check
			FBattleProgression::AddGearToArmory(State.Armory, TEXT("SunforgedBroadblade"), 1);
			TestFalse(
				TEXT("Iselle cannot equip Rhen broadblade"),
				FBattleProgression::CanEquipGear(State, Heroes, Gear, 1, EBattleGearSlot::Weapon, TEXT("SunforgedBroadblade")));
			TestTrue(
				TEXT("Rhen equips SunforgedBroadblade"),
				FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Weapon, TEXT("SunforgedBroadblade")));
			TestEqual(TEXT("Rhen full HP grows from 420 to 460"), State.Party[0].CurrentHP, 460);

			// Shared single-copy Relic lock across party
			TestTrue(TEXT("Rhen equips VanguardCrest"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Relic, TEXT("VanguardCrest")));
			TestEqual(TEXT("VanguardCrest available for Iselle is 0"), FBattleProgression::GetAvailableGearCount(State, TEXT("VanguardCrest"), 1), 0);
			TestFalse(
				TEXT("Iselle blocked from equipping VanguardCrest in use"),
				FBattleProgression::CanEquipGear(State, Heroes, Gear, 1, EBattleGearSlot::Relic, TEXT("VanguardCrest")));

			// Cannot unequip Weapon or Armor; can unequip Relic
			TestFalse(TEXT("Cannot unequip Weapon"), FBattleProgression::CanEquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Weapon, NAME_None));
			TestFalse(TEXT("Cannot unequip Armor"), FBattleProgression::CanEquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Armor, NAME_None));
			TestTrue(TEXT("Rhen unequips Relic"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Relic, NAME_None));
			TestTrue(TEXT("Iselle now equips VanguardCrest"), FBattleProgression::EquipGear(State, Heroes, Gear, 1, EBattleGearSlot::Relic, TEXT("VanguardCrest")));

			// Composable passives & HP/MP clamping when removing bonus HP/MP gear
			FBattleProgression::AddGearToArmory(State.Armory, TEXT("StonewardHauberk"), 1);
			FBattleProgression::AddGearToArmory(State.Armory, TEXT("CinderwardTalisman"), 1);
			TestTrue(TEXT("Rhen equips StonewardHauberk"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Armor, TEXT("StonewardHauberk")));
			TestTrue(TEXT("Rhen equips CinderwardTalisman"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Relic, TEXT("CinderwardTalisman")));

			const FCombatantStats EffStats = FBattleProgression::ComputeEffectiveStats(Heroes[0].BaseStats, 1, State.Party[0].EquippedGear, Gear);
			TestEqual(TEXT("Effective MaxHP 420+40+50 = 510"), EffStats.MaxHP, 510);
			TestEqual(TEXT("Effective MaxMP 60+25 = 85"), EffStats.MaxMP, 85);
			TestEqual(TEXT("Effective ATK 46+14 = 60"), EffStats.Attack, 60);
			TestEqual(TEXT("Effective DEF 18+8+4 = 30"), EffStats.Defense, 30);

			const FCombatantPassives EffPassives = FBattleProgression::ComputeEffectivePassives(State.Party[0].EquippedGear, Gear);
			TestTrue(TEXT("Composed Stone ward"), EffPassives.HasElementWard(EBattleElement::Stone));
			TestTrue(TEXT("Composed Ember ward"), EffPassives.HasElementWard(EBattleElement::Ember));
			TestTrue(TEXT("Composed Burn immunity"), EffPassives.IsImmuneToStatus(EBattleStatus::Burn));
			TestNearlyEqual(TEXT("SpiritGainMultiplier 1x10"), EffPassives.SpiritGainMultiplier, 1.10f, 1e-4f);
			TestNearlyEqual(TEXT("SpellPowerMultiplier 1x25"), EffPassives.SpellPowerMultiplier, 1.25f, 1e-4f);

			TestEqual(TEXT("Rhen full MP scaled to 85"), State.Party[0].CurrentMP, 85);
			TestTrue(TEXT("Rhen unequips CinderwardTalisman"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Relic, NAME_None));
			TestEqual(TEXT("Rhen MP clamped down to 60"), State.Party[0].CurrentMP, 60);

			// Non-full HP/MP behavior: equipping +MaxHP/+MaxMP leaves partial HP/MP unchanged; unequipping clamps only when exceeding new max
			FCampaignState PartialState = FBattleProgression::MakeInitialState(Heroes, {}, Gear, {});
			FBattleProgression::AddGearToArmory(PartialState.Armory, TEXT("SunforgedBroadblade"), 1);
			FBattleProgression::AddGearToArmory(PartialState.Armory, TEXT("StonewardHauberk"), 1);
			FBattleProgression::AddGearToArmory(PartialState.Armory, TEXT("CinderwardTalisman"), 1);
			PartialState.Party[0].CurrentHP = 200;
			PartialState.Party[0].CurrentMP = 30;
			TestTrue(TEXT("Equip +40 HP weapon with partial HP"), FBattleProgression::EquipGear(PartialState, Heroes, Gear, 0, EBattleGearSlot::Weapon, TEXT("SunforgedBroadblade")));
			TestTrue(TEXT("Equip +25 MP relic with partial MP"), FBattleProgression::EquipGear(PartialState, Heroes, Gear, 0, EBattleGearSlot::Relic, TEXT("CinderwardTalisman")));
			TestEqual(TEXT("Partial HP stays 200 after equipping +MaxHP weapon"), PartialState.Party[0].CurrentHP, 200);
			TestEqual(TEXT("Partial MP stays 30 after equipping +MaxMP relic"), PartialState.Party[0].CurrentMP, 30);

			// Unequipping while below base max leaves HP/MP untouched
			TestTrue(TEXT("Unequip +25 MP relic while MP below base max"), FBattleProgression::EquipGear(PartialState, Heroes, Gear, 0, EBattleGearSlot::Relic, NAME_None));
			TestEqual(TEXT("Below-max MP stays 30 after unequip"), PartialState.Party[0].CurrentMP, 30);
			TestTrue(TEXT("Swap back to base weapon while HP below base max"), FBattleProgression::EquipGear(PartialState, Heroes, Gear, 0, EBattleGearSlot::Weapon, TEXT("IronBroadblade")));
			TestEqual(TEXT("Below-max HP stays 200 after swap"), PartialState.Party[0].CurrentHP, 200);

			// Re-equip bonus gear, set above base max (but below geared max), then unequip -> clamps to new max
			TestTrue(TEXT("Re-equip SunforgedBroadblade"), FBattleProgression::EquipGear(PartialState, Heroes, Gear, 0, EBattleGearSlot::Weapon, TEXT("SunforgedBroadblade")));
			TestTrue(TEXT("Re-equip CinderwardTalisman"), FBattleProgression::EquipGear(PartialState, Heroes, Gear, 0, EBattleGearSlot::Relic, TEXT("CinderwardTalisman")));
			PartialState.Party[0].CurrentHP = 450; // base 420, geared 460
			PartialState.Party[0].CurrentMP = 75;  // base 60, geared 85
			TestTrue(TEXT("Swap to IronBroadblade clamps 450 HP to 420"), FBattleProgression::EquipGear(PartialState, Heroes, Gear, 0, EBattleGearSlot::Weapon, TEXT("IronBroadblade")));
			TestEqual(TEXT("Over-max HP clamped to 420"), PartialState.Party[0].CurrentHP, 420);
			TestTrue(TEXT("Unequip CinderwardTalisman clamps 75 MP to 60"), FBattleProgression::EquipGear(PartialState, Heroes, Gear, 0, EBattleGearSlot::Relic, NAME_None));
			TestEqual(TEXT("Over-max MP clamped to 60"), PartialState.Party[0].CurrentMP, 60);
		});

		It(TEXT("respects geared MaxHP and MaxMP in Camp items RestAtCamp and ApplyBattleVictory level-up deltas"), [this, MakeGearCatalog, MakeTwoHeroes]()
		{
			const TArray<FBattleGearSpec> Gear = MakeGearCatalog();
			const TArray<FHeroCampaignSpec> Heroes = MakeTwoHeroes();
			const TArray<FBattleItemSpec> ItemCatalog = {
				{ TEXT("SunleafTonic"), EBattleItemEffect::HealHP, 180 },
				{ TEXT("MoondewPhial"), EBattleItemEffect::RestoreMP, 40 }
			};

			FCampaignState State = FBattleProgression::MakeInitialState(
				Heroes,
				{ { TEXT("SunleafTonic"), 2 }, { TEXT("MoondewPhial"), 2 } },
				Gear,
				{ { TEXT("SunforgedBroadblade"), 1 }, { TEXT("StonewardHauberk"), 1 }, { TEXT("CinderwardTalisman"), 1 } });
			TestTrue(TEXT("Equip SunforgedBroadblade"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Weapon, TEXT("SunforgedBroadblade")));
			TestTrue(TEXT("Equip StonewardHauberk"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Armor, TEXT("StonewardHauberk")));
			TestTrue(TEXT("Equip CinderwardTalisman"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Relic, TEXT("CinderwardTalisman")));
			// Geared Lv 1 Rhen MaxHP = 510, MaxMP = 85

			// At baseline full (420 HP / 60 MP), Camp items are usable because geared max is 510 / 85
			State.Party[0].CurrentHP = 420;
			State.Party[0].CurrentMP = 60;
			TestTrue(TEXT("CanUseCampItem HealHP allowed at 420 of 510 geared MaxHP"), FBattleProgression::CanUseCampItem(State, Heroes, ItemCatalog, 0, 0, Gear));
			TestTrue(TEXT("CanUseCampItem RestoreMP allowed at 60 of 85 geared MaxMP"), FBattleProgression::CanUseCampItem(State, Heroes, ItemCatalog, 1, 0, Gear));

			TestTrue(TEXT("UseCampItem HealHP caps at geared 510 MaxHP"), FBattleProgression::UseCampItem(State, Heroes, ItemCatalog, 0, 0, Gear));
			TestEqual(TEXT("Rhen HP healed to geared 510"), State.Party[0].CurrentHP, 510);
			TestFalse(TEXT("CanUseCampItem HealHP rejected at full geared 510"), FBattleProgression::CanUseCampItem(State, Heroes, ItemCatalog, 0, 0, Gear));

			TestTrue(TEXT("UseCampItem RestoreMP caps at geared 85 MaxMP"), FBattleProgression::UseCampItem(State, Heroes, ItemCatalog, 1, 0, Gear));
			TestEqual(TEXT("Rhen MP restored to geared 85"), State.Party[0].CurrentMP, 85);
			TestFalse(TEXT("CanUseCampItem RestoreMP rejected at full geared 85"), FBattleProgression::CanUseCampItem(State, Heroes, ItemCatalog, 1, 0, Gear));

			// RestAtCamp restores to geared MaxHP and MaxMP
			State.Party[0].CurrentHP = 150;
			State.Party[0].CurrentMP = 10;
			FBattleProgression::RestAtCamp(State, Heroes, Gear);
			TestEqual(TEXT("RestAtCamp restores geared 510 MaxHP"), State.Party[0].CurrentHP, 510);
			TestEqual(TEXT("RestAtCamp restores geared 85 MaxMP"), State.Party[0].CurrentMP, 85);

			// ApplyBattleVictory reports geared OldStats and NewStats across level-up (Lv 1 -> Lv 2)
			FBattleSimulation DummySim;
			FVictorySummary Summary;
			FBattleProgression::ApplyBattleVictory(
				State, Heroes, DummySim, 200, {}, TEXT("OuterSteps"), Summary, Gear, {});
			if (TestTrue(TEXT("Victory summary includes hero 0 delta"), !Summary.HeroDeltas.IsEmpty()))
			{
				const FHeroVictoryDelta& RhenDelta = Summary.HeroDeltas[0];
				const FCombatantStats ExpectedLv1 = FBattleProgression::ComputeEffectiveStats(Heroes[0].BaseStats, 1, State.Party[0].EquippedGear, Gear);
				const FCombatantStats ExpectedLv2 = FBattleProgression::ComputeEffectiveStats(Heroes[0].BaseStats, 2, State.Party[0].EquippedGear, Gear);
				TestEqual(TEXT("Rhen leveled from 1 to 2"), RhenDelta.NewLevel, 2);
				TestEqual(TEXT("OldStats MaxHP reflects geared Lv 1"), RhenDelta.OldStats.MaxHP, ExpectedLv1.MaxHP);
				TestEqual(TEXT("OldStats MaxMP reflects geared Lv 1"), RhenDelta.OldStats.MaxMP, ExpectedLv1.MaxMP);
				TestEqual(TEXT("NewStats MaxHP reflects geared Lv 2"), RhenDelta.NewStats.MaxHP, ExpectedLv2.MaxHP);
				TestEqual(TEXT("NewStats MaxMP reflects geared Lv 2"), RhenDelta.NewStats.MaxMP, ExpectedLv2.MaxMP);
				TestEqual(TEXT("NewStats Attack reflects geared Lv 2"), RhenDelta.NewStats.Attack, ExpectedLv2.Attack);
				TestEqual(TEXT("NewStats Defense reflects geared Lv 2"), RhenDelta.NewStats.Defense, ExpectedLv2.Defense);
			}
		});

		It(TEXT("grants FirstClearGearDrops once on first victory and sanitizes corrupt loadouts"), [this, MakeGearCatalog, MakeTwoHeroes]()
		{
			const TArray<FBattleGearSpec> Gear = MakeGearCatalog();
			const TArray<FHeroCampaignSpec> Heroes = MakeTwoHeroes();
			const TArray<FEncounterCampaignSpec> Encounters = { { TEXT("OuterSteps"), 1, {}, { TEXT("CinderwardTalisman") } } };

			FCampaignState State = FBattleProgression::MakeInitialState(Heroes, {}, Gear, {});
			FBattleSimulation DummySim;
			FVictorySummary FirstSummary;
			FBattleProgression::ApplyBattleVictory(
				State, Heroes, DummySim, 100, {}, TEXT("OuterSteps"), FirstSummary, Gear, { TEXT("CinderwardTalisman") });
			TestTrue(TEXT("First clear flag set"), FirstSummary.bFirstClearOfEncounter);
			TestEqual(TEXT("Granted 1 gear on first clear"), FirstSummary.GrantedGearIds.Num(), 1);
			TestEqual(TEXT("Armory owns 1 CinderwardTalisman"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("CinderwardTalisman")), 1);

			FVictorySummary ReplaySummary;
			FBattleProgression::ApplyBattleVictory(
				State, Heroes, DummySim, 100, {}, TEXT("OuterSteps"), ReplaySummary, Gear, { TEXT("CinderwardTalisman") });
			TestFalse(TEXT("Replay is not first clear"), ReplaySummary.bFirstClearOfEncounter);
			TestEqual(TEXT("Replay grants 0 gear"), ReplaySummary.GrantedGearIds.Num(), 0);
			TestEqual(TEXT("Armory still owns 1 CinderwardTalisman"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("CinderwardTalisman")), 1);

			// Corrupt loadouts & over-allocated shared Relic recovered by SanitizeLoadedState
			State.Armory.Add({ TEXT("BogusGear"), 5 });
			State.Party[0].EquippedGear.WeaponId = TEXT("ZephyrFoil"); // wrong hero restriction
			State.Party[0].EquippedGear.RelicId = TEXT("CinderwardTalisman");
			State.Party[1].EquippedGear.RelicId = TEXT("CinderwardTalisman"); // over-allocated (only 1 owned)
			FBattleProgression::SanitizeLoadedState(State, Heroes, {}, Encounters, Gear);

			TestEqual(TEXT("Unknown gear removed"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("BogusGear")), 0);
			TestEqual(TEXT("Invalid weapon fell back to starter"), State.Party[0].EquippedGear.WeaponId, FName(TEXT("IronBroadblade")));
			TestEqual(TEXT("First hero kept CinderwardTalisman"), State.Party[0].EquippedGear.RelicId, FName(TEXT("CinderwardTalisman")));
			TestTrue(TEXT("Over-allocated second hero Relic cleared"), State.Party[1].EquippedGear.RelicId.IsNone());
		});

		It(TEXT("derives IsCampaignCleared when all campaign encounters are cleared"), [this]()
		{
			const TArray<FEncounterCampaignSpec> Encounters = {
				{ TEXT("OuterSteps"), 1, {}, {} },
				{ TEXT("SanctumSovereign"), 5, {}, {} }
			};
			FCampaignState State;
			TestFalse(TEXT("Empty encounter list never cleared"), FBattleProgression::IsCampaignCleared(State, {}));
			TestFalse(TEXT("Unclear campaign returns false"), FBattleProgression::IsCampaignCleared(State, Encounters));
			State.ClearedEncounters.Add(TEXT("OuterSteps"));
			TestFalse(TEXT("Partial clears return false"), FBattleProgression::IsCampaignCleared(State, Encounters));
			State.ClearedEncounters.Add(TEXT("SanctumSovereign"));
			TestTrue(TEXT("All encounters cleared returns true"), FBattleProgression::IsCampaignCleared(State, Encounters));
		});
	});
}

#endif
