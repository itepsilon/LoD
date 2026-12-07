#include "UI/BattleCommandMenuModel.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleCommandMenuModelSpec, "Ascendant.Game.UI.CommandMenu", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCommandMenuModelSpec)

void FBattleCommandMenuModelSpec::Define()
{
	It(TEXT("builds Attack Defend Item Ascend options and enables Ascend only at full Spirit while not Ascended"), [this]()
	{
		FBattleSetup Setup = AscendantTestFixtures::MakeOneVsOne(42);
		Setup.Settings.bAutoStrike = true;
		Setup.Combatants[0].Stats.MaxHP = 400;
		Setup.Combatants[1].Stats.MaxHP = 600;
		for (FBeatDefinition& Beat : Setup.Combatants[0].ChainStrike.Beats)
		{
			Beat.SpiritGain = 50;
		}

		FBattleSimulation Sim;
		Sim.Start(Setup);
		Sim.ConsumeEvents();

		FBattleCommandMenuModel Menu;
		TestTrue(TEXT("starts Hidden"), Menu.GetStep() == EBattleMenuStep::Hidden);

		Menu.Open(Sim);
		TestTrue(TEXT("ChooseCommand after Open"), Menu.GetStep() == EBattleMenuStep::ChooseCommand);
		TestEqual(TEXT("four command options"), Menu.GetOptions().Num(), 4);
		TestTrue(TEXT("Attack enabled"),
			Menu.GetOptions()[0].Command == EBattleCommand::Attack && Menu.GetOptions()[0].bEnabled);
		TestTrue(TEXT("Defend enabled"),
			Menu.GetOptions()[1].Command == EBattleCommand::Defend && Menu.GetOptions()[1].bEnabled);
		TestTrue(TEXT("Item disabled when pouch empty"),
			Menu.GetOptions()[2].Command == EBattleCommand::Item && !Menu.GetOptions()[2].bEnabled);
		TestTrue(TEXT("Ascend disabled at zero Spirit"),
			Menu.GetOptions()[3].Command == EBattleCommand::Ascend && !Menu.GetOptions()[3].bEnabled);
		TestEqual(TEXT("selects first enabled option"), Menu.GetSelectedOption(), 0);
		TestFalse(TEXT("hero not Ascended"), Menu.IsActiveHeroAscended());

		// Land a full auto-strike chain to reach 100 Spirit.
		Sim.Attack(1);
		Sim.AdvanceTime(3.0);
		Sim.ConsumeEvents();

		Menu.Open(Sim);
		TestTrue(TEXT("Ascend enabled at 100 Spirit"), Menu.GetOptions()[3].bEnabled);
		TestFalse(TEXT("still not Ascended before Ascend command"), Menu.IsActiveHeroAscended());

		// Ascend: Spirit resets to 0 and hero becomes Ascended.
		Sim.Ascend();
		Sim.ConsumeEvents();

		Menu.Open(Sim);
		TestTrue(TEXT("hero reported as Ascended"), Menu.IsActiveHeroAscended());
		TestFalse(TEXT("Ascend disabled while already Ascended"), Menu.GetOptions()[3].bEnabled);
	});

	It(TEXT("wraps selection and skips disabled options in ChooseCommand"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(AscendantTestFixtures::MakeOneVsOne());
		Sim.ConsumeEvents();

		FBattleCommandMenuModel Menu;
		Menu.Open(Sim); // Options: 0 = Attack (enabled), 1 = Defend (enabled), 2 = Item (disabled), 3 = Ascend (disabled)
		TestEqual(TEXT("initial 0"), Menu.GetSelectedOption(), 0);

		Menu.MoveSelection(1);
		TestEqual(TEXT("down to Defend"), Menu.GetSelectedOption(), 1);

		Menu.MoveSelection(1);
		TestEqual(TEXT("skips disabled Item and Ascend and wraps to Attack"), Menu.GetSelectedOption(), 0);

		Menu.MoveSelection(-1);
		TestEqual(TEXT("up from Attack skips disabled Ascend and Item to Defend"), Menu.GetSelectedOption(), 1);
	});

	It(TEXT("enters ChooseTarget on Attack excludes defeated enemies cycles targets and supports Back"), [this]()
	{
		FBattleSetup Setup = AscendantTestFixtures::MakeThreeVsThree(7);
		Setup.Settings.bAutoStrike = true;
		Setup.Combatants[3].Stats.MaxHP = 1;   // Enemy at index 3 will fall in one strike
		Setup.Combatants[4].Stats.MaxHP = 500;
		Setup.Combatants[5].Stats.MaxHP = 500;

		FBattleSimulation Sim;
		Sim.Start(Setup);
		Sim.ConsumeEvents();

		FBattleCommandMenuModel Menu;
		TestFalse(TEXT("Back false when Hidden"), Menu.Back());

		Menu.Open(Sim);
		TestFalse(TEXT("Back false in ChooseCommand"), Menu.Back());
		TestEqual(TEXT("no target combatant in ChooseCommand"), Menu.GetSelectedTargetCombatant(), INDEX_NONE);

		const TOptional<FBattleCommandChoice> StepResult = Menu.Confirm(Sim);
		TestFalse(TEXT("Attack in ChooseCommand returns unset choice"), StepResult.IsSet());
		TestTrue(TEXT("now in ChooseTarget"), Menu.GetStep() == EBattleMenuStep::ChooseTarget);
		TestEqual(TEXT("three living enemies"), Menu.GetTargets().Num(), 3);
		TestEqual(TEXT("first target is combatant 3"), Menu.GetSelectedTargetCombatant(), 3);

		TestTrue(TEXT("Back returns true from ChooseTarget"), Menu.Back());
		TestTrue(TEXT("returned to ChooseCommand"), Menu.GetStep() == EBattleMenuStep::ChooseCommand);
		TestEqual(TEXT("target combatant cleared outside ChooseTarget"), Menu.GetSelectedTargetCombatant(), INDEX_NONE);

		// Defeat enemy 3 and verify it is excluded when reopening.
		Sim.Attack(3);
		Sim.AdvanceTime(3.0);
		Sim.ConsumeEvents();

		Menu.Open(Sim);
		Menu.Confirm(Sim);
		TestEqual(TEXT("two living enemies remain"), Menu.GetTargets().Num(), 2);
		TestEqual(TEXT("targets[0] is 4"), Menu.GetTargets()[0], 4);
		TestEqual(TEXT("targets[1] is 5"), Menu.GetTargets()[1], 5);
		TestEqual(TEXT("selected target is 4"), Menu.GetSelectedTargetCombatant(), 4);

		Menu.MoveSelection(-1);
		TestEqual(TEXT("wraps target backward to 5"), Menu.GetSelectedTargetCombatant(), 5);

		Menu.MoveSelection(1);
		TestEqual(TEXT("wraps target forward to 4"), Menu.GetSelectedTargetCombatant(), 4);
	});

	It(TEXT("returns final choice and hides menu when confirming Defend"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(AscendantTestFixtures::MakeOneVsOne());
		Sim.ConsumeEvents();

		FBattleCommandMenuModel Menu;
		Menu.Open(Sim);
		Menu.MoveSelection(1); // Defend

		const TOptional<FBattleCommandChoice> Choice = Menu.Confirm(Sim);
		TestTrue(TEXT("choice set"), Choice.IsSet());
		TestTrue(TEXT("command is Defend"), Choice->Command == EBattleCommand::Defend);
		TestEqual(TEXT("Defend has no target"), Choice->TargetIndex, INDEX_NONE);
		TestTrue(TEXT("menu hidden after Confirm"), Menu.GetStep() == EBattleMenuStep::Hidden);
	});

	It(TEXT("remembers last selected target across Open and falls back when that target dies"), [this]()
	{
		FBattleSetup Setup = AscendantTestFixtures::MakeThreeVsThree(7);
		Setup.Settings.bAutoStrike = true;
		Setup.Combatants[3].Stats.MaxHP = 500;
		Setup.Combatants[4].Stats.MaxHP = 100; // Survives first 3-beat chain (~75 dmg), dies on second
		Setup.Combatants[5].Stats.MaxHP = 500;

		FBattleSimulation Sim;
		Sim.Start(Setup);
		Sim.ConsumeEvents();

		FBattleCommandMenuModel Menu;
		Menu.Open(Sim);
		Menu.Confirm(Sim);       // ChooseTarget (defaults to slot 0 -> combatant 3)
		Menu.MoveSelection(1);   // Slot 1 -> combatant 4
		const TOptional<FBattleCommandChoice> FirstChoice = Menu.Confirm(Sim);
		TestTrue(TEXT("confirmed Attack on 4"),
			FirstChoice.IsSet() && FirstChoice->Command == EBattleCommand::Attack && FirstChoice->TargetIndex == 4);
		TestTrue(TEXT("menu hidden"), Menu.GetStep() == EBattleMenuStep::Hidden);

		// Execute first attack; enemy 4 survives.
		Sim.Attack(4);
		Sim.AdvanceTime(3.0);
		Sim.ConsumeEvents();
		TestTrue(TEXT("enemy 4 still alive"), Sim.GetCombatant(4).IsAlive());

		// Next hero opens menu -> Attack -> remembers enemy 4.
		Menu.Open(Sim);
		Menu.Confirm(Sim);
		TestEqual(TEXT("remembered enemy 4"), Menu.GetSelectedTargetCombatant(), 4);
		TestEqual(TEXT("remembered slot 1"), Menu.GetSelectedTargetSlot(), 1);

		const TOptional<FBattleCommandChoice> SecondChoice = Menu.Confirm(Sim);
		TestTrue(TEXT("second confirm on 4"), SecondChoice.IsSet() && SecondChoice->TargetIndex == 4);

		// Execute second attack; enemy 4 is now defeated.
		Sim.Attack(4);
		Sim.AdvanceTime(3.0);
		Sim.ConsumeEvents();
		TestFalse(TEXT("enemy 4 now defeated"), Sim.GetCombatant(4).IsAlive());

		// Next Open falls back to first living enemy (combatant 3).
		Menu.Open(Sim);
		Menu.Confirm(Sim);
		TestEqual(TEXT("fell back to first living enemy 3"), Menu.GetSelectedTargetCombatant(), 3);
		TestEqual(TEXT("selected slot 0"), Menu.GetSelectedTargetSlot(), 0);
	});

	It(TEXT("ignores invalid and disabled indices in SelectIndex"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(AscendantTestFixtures::MakeThreeVsThree(7));
		Sim.ConsumeEvents();

		FBattleCommandMenuModel Menu;
		Menu.Open(Sim);

		Menu.SelectIndex(2); // Item is disabled
		TestEqual(TEXT("disabled Item ignored"), Menu.GetSelectedOption(), 0);
		Menu.SelectIndex(3); // Ascend is disabled
		TestEqual(TEXT("disabled Ascend ignored"), Menu.GetSelectedOption(), 0);

		Menu.SelectIndex(-1);
		Menu.SelectIndex(99);
		TestEqual(TEXT("out-of-range option ignored"), Menu.GetSelectedOption(), 0);

		Menu.SelectIndex(1); // Defend is enabled
		TestEqual(TEXT("enabled Defend selected"), Menu.GetSelectedOption(), 1);

		Menu.SelectIndex(0);
		Menu.Confirm(Sim); // ChooseTarget with 3 enemies (slots 0..2 -> combatants 3..5)

		Menu.SelectIndex(2);
		TestEqual(TEXT("target slot 2 selected"), Menu.GetSelectedTargetSlot(), 2);
		TestEqual(TEXT("target combatant 5"), Menu.GetSelectedTargetCombatant(), 5);

		Menu.SelectIndex(5); // Out of range for 3 target slots
		TestEqual(TEXT("out-of-range target slot ignored"), Menu.GetSelectedTargetSlot(), 2);
	});

	It(TEXT("navigates ChooseItem and ChooseAllyTarget for single-target and party consumables with Back support"), [this]()
	{
		FBattleSetup Setup = AscendantTestFixtures::MakeThreeVsThree(7);
		Setup.Combatants[0].Stats.MaxHP = 400;
		Setup.Combatants[0].InitialHP = 150;
		Setup.Combatants[1].Stats.MaxHP = 300;
		Setup.Combatants[1].InitialHP = 300;
		Setup.Combatants[2].Stats.MaxHP = 300;
		Setup.Combatants[2].InitialHP = 220;
		Setup.ItemCatalog = {
			FBattleItemSpec{ TEXT("SunleafTonic"), EBattleItemEffect::HealHP, 180 },
			FBattleItemSpec{ TEXT("DawnsparkBalm"), EBattleItemEffect::ReviveAlly, 50 },
			FBattleItemSpec{ TEXT("SanctumMist"), EBattleItemEffect::PartyHealHP, 160 }
		};
		Setup.Inventory = {
			FBattleInventorySlot{ TEXT("DawnsparkBalm"), 1 },
			FBattleInventorySlot{ TEXT("SunleafTonic"), 2 },
			FBattleInventorySlot{ TEXT("SanctumMist"), 1 }
		};

		FBattleSimulation Sim;
		TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
		Sim.ConsumeEvents();

		FBattleCommandMenuModel Menu;
		Menu.Open(Sim);
		TestEqual(TEXT("four options"), Menu.GetOptions().Num(), 4);
		TestTrue(TEXT("Item option enabled"), Menu.GetOptions()[2].Command == EBattleCommand::Item && Menu.GetOptions()[2].bEnabled);

		Menu.SelectIndex(2);
		const TOptional<FBattleCommandChoice> EnterItems = Menu.Confirm(Sim);
		TestFalse(TEXT("Confirming Item does not finish immediately"), EnterItems.IsSet());
		TestEqual(TEXT("Entered ChooseItem"), Menu.GetStep(), EBattleMenuStep::ChooseItem);
		TestEqual(TEXT("Three item rows"), Menu.GetItemRows().Num(), 3);
		TestFalse(TEXT("DawnsparkBalm disabled when all allies alive"), Menu.GetItemRows()[0].bEnabled);
		TestTrue(TEXT("SunleafTonic enabled"), Menu.GetItemRows()[1].bEnabled);
		TestTrue(TEXT("SanctumMist enabled"), Menu.GetItemRows()[2].bEnabled);
		TestEqual(TEXT("Auto-selects first enabled row SunleafTonic"), Menu.GetSelectedItemRow(), 1);
		TestEqual(TEXT("SelectedItemSlotIndex matches SunleafTonic slot 1"), Menu.GetSelectedItemSlotIndex(), 1);

		// Confirm SunleafTonic -> enters ChooseAllyTarget with only injured heroes (0 and 2)
		const TOptional<FBattleCommandChoice> EnterAllies = Menu.Confirm(Sim);
		TestFalse(TEXT("Confirming single-target item opens ally targets"), EnterAllies.IsSet());
		TestEqual(TEXT("Entered ChooseAllyTarget"), Menu.GetStep(), EBattleMenuStep::ChooseAllyTarget);
		TestEqual(TEXT("Two injured allies eligible"), Menu.GetTargets().Num(), 2);
		TestEqual(TEXT("First eligible ally is 0"), Menu.GetTargets()[0], 0);
		TestEqual(TEXT("Second eligible ally is 2"), Menu.GetTargets()[1], 2);
		TestEqual(TEXT("Selected ally defaults to 0"), Menu.GetSelectedTargetCombatant(), 0);

		// Back returns ChooseAllyTarget -> ChooseItem
		TestTrue(TEXT("Back from ChooseAllyTarget succeeds"), Menu.Back());
		TestEqual(TEXT("Returned to ChooseItem"), Menu.GetStep(), EBattleMenuStep::ChooseItem);

		// Move forward skips disabled DawnsparkBalm (0) and selects SanctumMist (2)
		Menu.MoveSelection(1);
		TestEqual(TEXT("Moved to SanctumMist row 2"), Menu.GetSelectedItemRow(), 2);
		TestEqual(TEXT("SelectedItemSlotIndex matches SanctumMist slot 2"), Menu.GetSelectedItemSlotIndex(), 2);

		// Confirming PartyHealHP SanctumMist returns choice immediately with INDEX_NONE target
		const TOptional<FBattleCommandChoice> PartyChoice = Menu.Confirm(Sim);
		TestTrue(TEXT("PartyHealHP returns final choice immediately"), PartyChoice.IsSet());
		if (PartyChoice.IsSet())
		{
			TestEqual(TEXT("Choice command is Item"), PartyChoice->Command, EBattleCommand::Item);
			TestEqual(TEXT("PartyHealHP target is INDEX_NONE"), PartyChoice->TargetIndex, INDEX_NONE);
			TestEqual(TEXT("PartyHealHP slot is 2"), PartyChoice->ItemSlotIndex, 2);
		}
		TestEqual(TEXT("Menu hidden after PartyHealHP confirm"), Menu.GetStep(), EBattleMenuStep::Hidden);

		// Back from ChooseItem -> ChooseCommand, and verify single-target confirm returns target & slot
		Menu.Open(Sim);
		Menu.SelectIndex(2);
		Menu.Confirm(Sim); // ChooseItem (row 1 SunleafTonic)
		TestTrue(TEXT("Back from ChooseItem succeeds"), Menu.Back());
		TestEqual(TEXT("Returned to ChooseCommand"), Menu.GetStep(), EBattleMenuStep::ChooseCommand);

		Menu.Confirm(Sim); // back to ChooseItem
		Menu.Confirm(Sim); // into ChooseAllyTarget
		Menu.MoveSelection(1); // ally 2
		const TOptional<FBattleCommandChoice> SingleChoice = Menu.Confirm(Sim);
		TestTrue(TEXT("Single-target item returns final choice"), SingleChoice.IsSet());
		if (SingleChoice.IsSet())
		{
			TestEqual(TEXT("Choice command is Item"), SingleChoice->Command, EBattleCommand::Item);
			TestEqual(TEXT("Single-target ally is 2"), SingleChoice->TargetIndex, 2);
			TestEqual(TEXT("Single-target item slot is 1"), SingleChoice->ItemSlotIndex, 1);
		}
		TestEqual(TEXT("Menu hidden after confirm"), Menu.GetStep(), EBattleMenuStep::Hidden);
	});
}

#endif
