#include "Data/BattleDefinitions.h"
#include "Data/BattleSetupBuilder.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSetupBuilderSpec, "Ascendant.Game.Data.SetupBuilder", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSetupBuilderSpec)

void FBattleSetupBuilderSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("converts hero and enemy definitions into party-first core setups"), [this]()
	{
		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(2, 3, 99);
		Encounter->Party[0]->MaxHP = 420;
		Encounter->Party[0]->Attack = 46;
		Encounter->Party[0]->Defense = 18;
		Encounter->Party[0]->Speed = 11;
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].DamageMultiplier = 1.35f;
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].SpiritGain = 14;
		Encounter->Party[0]->AscendedStrike.SweepPeriod = 1.25;
		Encounter->Party[0]->AscendedStrike.MaxPresses = 6;
		Encounter->Party[0]->AscendedStrike.MoveMultiplier = 0.9f;

		Encounter->Enemies[1]->MaxHP = 720;
		Encounter->Enemies[1]->BasicWeight = 0.5f;
		Encounter->Enemies[1]->StrongWeight = 0.35f;
		Encounter->Enemies[1]->BuffWeight = 0.15f;
		Encounter->Enemies[1]->CounterChance = 0.25f;
		Encounter->Enemies[1]->XPReward = 90;

		FBattleSettings Settings;
		Settings.Seed = 99;
		Settings.InputLatencyOffset = 0.025;
		Settings.bTimingAssist = false;
		Settings.bAutoStrike = false;

		FBattleSetup OutSetup;
		TArray<FString> Errors;
		TestTrue(TEXT("build succeeds"), FBattleSetupBuilder::Build(*Encounter, Settings, OutSetup, Errors));
		TestEqual(TEXT("no errors"), Errors.Num(), 0);
		TestEqual(TEXT("five combatants"), OutSetup.Combatants.Num(), 5);
		TestEqual(TEXT("seed propagated"), OutSetup.Settings.Seed, 99);
		TestEqual(TEXT("latency propagated"), OutSetup.Settings.InputLatencyOffset, 0.025);
		TestFalse(TEXT("timing assist preserved"), OutSetup.Settings.bTimingAssist);

		// Party first (indices 0..1), then enemies (indices 2..4).
		TestTrue(TEXT("slot 0 party"), OutSetup.Combatants[0].Side == EBattleSide::Party);
		TestEqual(TEXT("slot 0 id"), OutSetup.Combatants[0].Id, FName(TEXT("Hero0")));
		TestEqual(TEXT("slot 0 hp"), OutSetup.Combatants[0].Stats.MaxHP, 420);
		TestEqual(TEXT("slot 0 atk"), OutSetup.Combatants[0].Stats.Attack, 46);
		TestEqual(TEXT("slot 0 def"), OutSetup.Combatants[0].Stats.Defense, 18);
		TestEqual(TEXT("slot 0 spd"), OutSetup.Combatants[0].Stats.Speed, 11);
		TestEqual(TEXT("beat multiplier"), OutSetup.Combatants[0].ChainStrike.Beats[0].DamageMultiplier, 1.35f);
		TestEqual(TEXT("beat spirit"), OutSetup.Combatants[0].ChainStrike.Beats[0].SpiritGain, 14);
		TestEqual(TEXT("dial period"), OutSetup.Combatants[0].AscendedStrike.SweepPeriod, 1.25);
		TestEqual(TEXT("dial presses"), OutSetup.Combatants[0].AscendedStrike.MaxPresses, 6);
		TestEqual(TEXT("dial move multiplier"), OutSetup.Combatants[0].AscendedStrike.MoveMultiplier, 0.9f);

		TestTrue(TEXT("slot 1 party"), OutSetup.Combatants[1].Side == EBattleSide::Party);
		TestEqual(TEXT("slot 1 id"), OutSetup.Combatants[1].Id, FName(TEXT("Hero1")));

		TestTrue(TEXT("slot 2 enemy"), OutSetup.Combatants[2].Side == EBattleSide::Enemy);
		TestEqual(TEXT("slot 2 id"), OutSetup.Combatants[2].Id, FName(TEXT("Enemy0")));
		TestTrue(TEXT("slot 3 enemy"), OutSetup.Combatants[3].Side == EBattleSide::Enemy);
		TestEqual(TEXT("slot 3 hp"), OutSetup.Combatants[3].Stats.MaxHP, 720);
		TestEqual(TEXT("slot 3 counter"), OutSetup.Combatants[3].Behavior.CounterChance, 0.25f);
		TestEqual(TEXT("slot 3 xp"), OutSetup.Combatants[3].XPReward, 90);
		TestTrue(TEXT("slot 4 enemy"), OutSetup.Combatants[4].Side == EBattleSide::Enemy);
	});

	It(TEXT("falls back to the asset name when ChainId is None"), [this]()
	{
		UChainStrikeDefinition* Chain = NewObject<UChainStrikeDefinition>(GetTransientPackage(), FName(TEXT("DA_Chain_FallbackName")));
		Chain->ChainId = NAME_None;
		Chain->Beats.AddDefaulted();

		const FChainStrikeDefinition Core = Chain->ToCore();
		TestEqual(TEXT("uses object FName"), Core.Id, FName(TEXT("DA_Chain_FallbackName")));
	});

	It(TEXT("fails cleanly on null entries, empty sides, or invalid EquippedChainStrike"), [this]()
	{
		FBattleSetup OutSetup;
		TArray<FString> Errors;

		UBattleEncounterDefinition* NullHeroEncounter = MakeTransientEncounter(2, 1);
		NullHeroEncounter->Party[1] = nullptr;
		TestFalse(TEXT("null hero rejected"), FBattleSetupBuilder::Build(*NullHeroEncounter, FBattleSettings(), OutSetup, Errors));
		TestTrue(TEXT("mentions null"), AnyContains(Errors, TEXT("null")));

		UBattleEncounterDefinition* EmptyEnemiesEncounter = MakeTransientEncounter(1, 0);
		TestFalse(TEXT("empty enemies rejected"), FBattleSetupBuilder::Build(*EmptyEnemiesEncounter, FBattleSettings(), OutSetup, Errors));
		TestTrue(TEXT("has errors"), Errors.Num() > 0);

		UBattleEncounterDefinition* BadEquippedEncounter = MakeTransientEncounter(1, 1);
		BadEquippedEncounter->Party[0]->EquippedChainStrike = 3;
		TestNull(TEXT("equipped accessor returns nullptr"), BadEquippedEncounter->Party[0]->GetEquippedChainStrike());
		TestFalse(TEXT("bad equipped index rejected"), FBattleSetupBuilder::Build(*BadEquippedEncounter, FBattleSettings(), OutSetup, Errors));
		TestTrue(TEXT("mentions EquippedChainStrike"), AnyContains(Errors, TEXT("EquippedChainStrike")));
	});

	It(TEXT("rejects beats that overlap under Timing Assist even when Timing Assist is off"), [this]()
	{
		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1);
		UChainStrikeDefinition* Chain = Encounter->Party[0]->ChainStrikes[0];
		Chain->Beats.SetNum(2);
		Chain->Beats[0].TargetTime = 0.80;
		Chain->Beats[0].GoodWindow = 0.12;
		// At x1.0: 0.80 + 0.12 = 0.92 <= 1.10 - 0.12 = 0.98 (no overlap).
		// At x1.5: 0.80 + 0.18 = 0.98 >  1.10 - 0.18 = 0.92 (overlap!).
		Chain->Beats[1].TargetTime = 1.10;
		Chain->Beats[1].GoodWindow = 0.12;

		FBattleSettings OffSettings;
		OffSettings.bTimingAssist = false;

		FBattleSetup OutSetup;
		TArray<FString> Errors;
		TestFalse(TEXT("build fails when assist would overlap"), FBattleSetupBuilder::Build(*Encounter, OffSettings, OutSetup, Errors));
		TestTrue(TEXT("diagnostic mentions overlaps"), AnyContains(Errors, TEXT("overlaps")));
	});
}

#endif
