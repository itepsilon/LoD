#include "BattleSimulation.h"
#include "BattleSetupValidator.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags BattleConsumableTestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter;

	FCombatantSetup MakeTestHero(FName InId, int32 InMaxHP = 300, int32 InSpeed = 20)
	{
		FCombatantSetup Hero;
		Hero.Id = InId;
		Hero.Side = EBattleSide::Party;
		Hero.Stats = { InMaxHP, 40, 12, InSpeed };
		Hero.ChainStrike.Id = TEXT("BasicChain");
		Hero.ChainStrike.Beats = { { 0.60, 0.05, 0.12, 1.0f, 20 } };
		Hero.AscendedStrike.SweepPeriod = 1.2;
		Hero.AscendedStrike.Zones = { { 0.2f, 0.35f } };
		Hero.AscendedStrike.MaxPresses = 3;
		Hero.AscendedStrike.MoveMultiplier = 0.85f;
		return Hero;
	}

	FCombatantSetup MakeTestEnemy(FName InId, int32 InMaxHP = 500, int32 InSpeed = 5)
	{
		FCombatantSetup Enemy;
		Enemy.Id = InId;
		Enemy.Side = EBattleSide::Enemy;
		Enemy.Stats = { InMaxHP, 35, 10, InSpeed };
		Enemy.Behavior = { 1.0f, 0.0f, 0.0f, 0.0f };
		Enemy.XPReward = 50;
		return Enemy;
	}

	FBattleSetup MakePartyConsumableSetup()
	{
		FBattleSetup Setup;
		Setup.Settings.Seed = 11;
		Setup.Combatants.Add(MakeTestHero(TEXT("Rhen"), 300, 30));
		Setup.Combatants.Add(MakeTestHero(TEXT("Iselle"), 240, 25));
		Setup.Combatants.Add(MakeTestEnemy(TEXT("Sentinel"), 600, 4));
		Setup.ItemCatalog = {
			{ TEXT("SunleafTonic"), EBattleItemEffect::HealHP, 180 },
			{ TEXT("CinderDraught"), EBattleItemEffect::RestoreSpirit, 50 },
			{ TEXT("DawnsparkBalm"), EBattleItemEffect::ReviveAlly, 50 },
			{ TEXT("SanctumMist"), EBattleItemEffect::PartyHealHP, 160 }
		};
		Setup.Inventory = {
			{ TEXT("SunleafTonic"), 2 },
			{ TEXT("CinderDraught"), 1 },
			{ TEXT("DawnsparkBalm"), 1 },
			{ TEXT("SanctumMist"), 1 }
		};
		return Setup;
	}
}

BEGIN_DEFINE_SPEC(FBattleConsumablesSpec, "Ascendant.BattleCore.Consumables", BattleConsumableTestFlags)
END_DEFINE_SPEC(FBattleConsumablesSpec)

void FBattleConsumablesSpec::Define()
{
	It(TEXT("applies InitialHP and InitialSpirit carry-over and validates 32-item pouch limits"), [this]()
	{
		FBattleSetup Setup = MakePartyConsumableSetup();
		Setup.Combatants[0].InitialHP = 145;
		Setup.Combatants[0].InitialSpirit = 65;
		Setup.Combatants[1].InitialHP = INDEX_NONE;
		Setup.Combatants[1].InitialSpirit = 20;

		FBattleSimulation Sim;
		TestEqual(TEXT("Start succeeded"), Sim.Start(Setup), ECommandResult::Ok);
		TestEqual(TEXT("Hero 0 starts at carried-over 145 HP"), Sim.GetCombatant(0).HP, 145);
		TestEqual(TEXT("Hero 0 starts at carried-over 65 SP"), Sim.GetCombatant(0).Spirit, 65);
		TestEqual(TEXT("Hero 1 defaults to full 240 MaxHP"), Sim.GetCombatant(1).HP, 240);
		TestEqual(TEXT("Hero 1 starts at carried-over 20 SP"), Sim.GetCombatant(1).Spirit, 20);

		FBattleSetup OverflowSetup = Setup;
		OverflowSetup.Inventory[0].Quantity = 30;
		TArray<FString> Errors;
		TestFalse(TEXT("33 pouch items rejected"), FBattleSetupValidator::Validate(OverflowSetup, Errors));

		FBattleSetup BadHPSetup = Setup;
		BadHPSetup.Combatants[0].InitialHP = 0;
		TestFalse(TEXT("zero InitialHP rejected on battle start"), FBattleSetupValidator::Validate(BadHPSetup, Errors));
	});

	It(TEXT("executes HealHP RestoreSpirit and PartyHealHP while rejecting wasted or invalid targets without consuming stock"), [this]()
	{
		FBattleSetup Setup = MakePartyConsumableSetup();
		Setup.Combatants[0].InitialHP = 100;
		Setup.Combatants[0].InitialSpirit = 60;
		Setup.Combatants[1].InitialHP = 240;

		FBattleSimulation Sim;
		TestEqual(TEXT("Start succeeded"), Sim.Start(Setup), ECommandResult::Ok);
		Sim.ConsumeEvents();

		TestEqual(TEXT("HealHP rejects full-HP ally"), Sim.UseItem(0, 1), ECommandResult::InvalidTarget);
		TestEqual(TEXT("HealHP rejects enemy target"), Sim.UseItem(0, 2), ECommandResult::InvalidTarget);
		TestEqual(TEXT("Out-of-range slot returns InvalidItem"), Sim.UseItem(9, 0), ECommandResult::InvalidItem);
		TestEqual(TEXT("SunleafTonic stock unchanged at 2"), Sim.GetInventory()[0].Quantity, 2);

		TestEqual(TEXT("HealHP succeeds on injured Rhen"), Sim.UseItem(0, 0), ECommandResult::Ok);
		TestEqual(TEXT("Rhen healed to 280 HP"), Sim.GetCombatant(0).HP, 280);
		TestEqual(TEXT("SunleafTonic stock decremented to 1"), Sim.GetInventory()[0].Quantity, 1);
		const TArray<FBattleEvent> HealEvents = Sim.ConsumeEvents();
		TestTrue(TEXT("emitted ItemUsed"), HealEvents.ContainsByPredicate([](const FBattleEvent& E) { return E.Type == EBattleEventType::ItemUsed && E.Index == 0; }));
		TestTrue(TEXT("emitted Healed 180"), HealEvents.ContainsByPredicate([](const FBattleEvent& E) { return E.Type == EBattleEventType::Healed && E.Target == 0 && E.Amount == 180; }));
		TestEqual(TEXT("Turn advanced to Iselle"), Sim.GetActiveCombatant(), 1);

		TestEqual(TEXT("RestoreSpirit succeeds on Rhen"), Sim.UseItem(1, 0), ECommandResult::Ok);
		TestEqual(TEXT("Rhen Spirit clamped to 100"), Sim.GetCombatant(0).Spirit, 100);
		TestEqual(TEXT("Depleted CinderDraught slot pruned from inventory"), Sim.GetInventory().Num(), 3);
		Sim.ConsumeEvents();

		TestEqual(TEXT("PartyHealHP heals injured Rhen to full 300"), Sim.UseItem(2, INDEX_NONE), ECommandResult::Ok);
		TestEqual(TEXT("Rhen reached 300 MaxHP"), Sim.GetCombatant(0).HP, 300);
	});

	It(TEXT("revives a fallen ally with DawnsparkBalm at 50 percent MaxHP and restores turn timeline eligibility at zero initiative"), [this]()
	{
		FBattleSetup KoSetup = MakePartyConsumableSetup();
		KoSetup.Settings.Seed = 3;
		KoSetup.Combatants[0] = MakeTestHero(TEXT("Rhen"), 400, 12);
		KoSetup.Combatants[1] = MakeTestHero(TEXT("Iselle"), 20, 40);
		KoSetup.Combatants[2] = MakeTestEnemy(TEXT("Executioner"), 600, 35);
		KoSetup.Combatants[2].Stats.Attack = 200;

		FBattleSimulation KoSim;
		TestEqual(TEXT("KoSim started"), KoSim.Start(KoSetup), ECommandResult::Ok);
		KoSim.ConsumeEvents();

		TestEqual(TEXT("ReviveAlly rejects living ally"), KoSim.UseItem(2, 1), ECommandResult::InvalidTarget);

		for (int32 Guard = 0; Guard < 8 && KoSim.GetCombatant(0).IsAlive() && KoSim.GetCombatant(1).IsAlive(); ++Guard)
		{
			KoSim.Defend();
			KoSim.ConsumeEvents();
		}
		const int32 FallenIdx = !KoSim.GetCombatant(0).IsAlive() ? 0 : (!KoSim.GetCombatant(1).IsAlive() ? 1 : INDEX_NONE);
		if (!TestTrue(TEXT("One hero was KO'd"), FallenIdx != INDEX_NONE))
		{
			return;
		}
		TestFalse(TEXT("Fallen hero excluded from turn preview while KO'd"), KoSim.PreviewTurnOrder(8).Contains(FallenIdx));

		TestEqual(TEXT("DawnsparkBalm revives fallen ally"), KoSim.UseItem(2, FallenIdx), ECommandResult::Ok);
		const int32 ExpectedReviveHP = FMath::Max(1, FMath::RoundToInt(static_cast<float>(KoSim.GetCombatant(FallenIdx).Setup.Stats.MaxHP) * 0.50f));
		const TArray<FBattleEvent> ReviveEvents = KoSim.ConsumeEvents();
		TestTrue(
			TEXT("Emitted Revived event with 50 percent MaxHP"),
			ReviveEvents.ContainsByPredicate([FallenIdx, ExpectedReviveHP](const FBattleEvent& E)
			{
				return E.Type == EBattleEventType::Revived && E.Target == FallenIdx && E.Amount == ExpectedReviveHP;
			}));
		if (KoSim.GetCombatant(FallenIdx).IsAlive())
		{
			TestTrue(TEXT("Revived hero rejoins turn order preview"), KoSim.PreviewTurnOrder(8).Contains(FallenIdx));
		}
	});
}

#endif
