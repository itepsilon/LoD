#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UBattleItemDefinition* MakeTransientItem(FName InId, const TCHAR* InName, EBattleConsumableEffect InEffect, int32 InPotency)
	{
		UBattleItemDefinition* Item = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Item->ItemId = InId;
		Item->DisplayName = FText::FromString(InName);
		Item->Description = FText::FromString(InName);
		Item->Effect = InEffect;
		Item->Potency = InPotency;
		return Item;
	}

	UCampaignDefinition* MakeTransientCampaignDef(UBattleEncounterDefinition*& OutEncA, UBattleEncounterDefinition*& OutEncB)
	{
		using namespace AscendantTestFixtures;
		OutEncA = MakeTransientEncounter(2, 1, 11);
		OutEncA->Enemies[0]->XPReward = 200;

		UChainStrikeDefinition* ChainLv2 = NewObject<UChainStrikeDefinition>(GetTransientPackage());
		ChainLv2->ChainId = TEXT("TwinFang_Test");
		ChainLv2->DisplayName = FText::FromString(TEXT("Twin Fang"));
		FBeatSpec B1; B1.TargetTime = 0.70; B1.PerfectWindow = 0.05; B1.GoodWindow = 0.11; B1.DamageMultiplier = 0.9f; B1.SpiritGain = 15;
		FBeatSpec B2; B2.TargetTime = 1.25; B2.PerfectWindow = 0.05; B2.GoodWindow = 0.11; B2.DamageMultiplier = 1.1f; B2.SpiritGain = 15;
		ChainLv2->Beats = { B1, B2 };
		OutEncA->Party[0]->ChainStrikes.Add(ChainLv2);

		OutEncB = MakeTransientEncounter(2, 1, 22);
		OutEncB->Party = OutEncA->Party;
		OutEncB->Enemies[0]->XPReward = 320;

		UBattleItemDefinition* Tonic = MakeTransientItem(TEXT("SunleafTonic"), TEXT("Sunleaf Tonic"), EBattleConsumableEffect::HealHP, 180);
		UBattleItemDefinition* Balm = MakeTransientItem(TEXT("DawnsparkBalm"), TEXT("Dawnspark Balm"), EBattleConsumableEffect::ReviveAlly, 50);

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->Items = { Tonic, Balm };
		Campaign->StartingInventory = { { Tonic, 3 }, { Balm, 1 } };

		for (int32 Idx = 0; Idx < OutEncA->Party.Num(); ++Idx)
		{
			FHeroCampaignEntry HeroEntry;
			HeroEntry.Hero = OutEncA->Party[Idx];
			for (int32 CIdx = 0; CIdx < OutEncA->Party[Idx]->ChainStrikes.Num(); ++CIdx)
			{
				FHeroChainUnlockDef Unlock;
				Unlock.ChainStrike = OutEncA->Party[Idx]->ChainStrikes[CIdx];
				Unlock.UnlockLevel = (CIdx == 0) ? 1 : 2;
				HeroEntry.ChainUnlocks.Add(Unlock);
			}
			Campaign->Heroes.Add(HeroEntry);
		}

		FCampaignEncounterEntry EntryA;
		EntryA.EncounterId = TEXT("OuterSteps");
		EntryA.DisplayName = FText::FromString(TEXT("Outer Steps"));
		EntryA.RecommendedLevel = 1;
		EntryA.Encounter = OutEncA;
		EntryA.GuaranteedDrops = { { Tonic, 2 } };

		FCampaignEncounterEntry EntryB;
		EntryB.EncounterId = TEXT("ColonnadeWardens");
		EntryB.DisplayName = FText::FromString(TEXT("Colonnade Wardens"));
		EntryB.RecommendedLevel = 2;
		EntryB.Encounter = OutEncB;

		Campaign->Encounters = { EntryA, EntryB };
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FAscendantCampaignSubsystemSpec, "Ascendant.Game.Campaign.Subsystem", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantCampaignSubsystemSpec)

void FAscendantCampaignSubsystemSpec::Define()
{
	It(TEXT("builds campaign battle setups records Victory progression and round-trips 3-slot SaveGame persistence"), [this]()
	{
		if (!GEngine)
		{
			return;
		}
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		GI->Init();

		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem initialized"), Sub))
		{
			GI->Shutdown();
			return;
		}

		Sub->SetSlotPrefixForTesting(TEXT("AscendantTest_Spec3A_"));
		auto CleanSlots = [Sub]()
		{
			for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
			{
				Sub->DeleteSlot(Slot);
			}
		};
		CleanSlots();

		Sub->InitializeWithDefinition(nullptr);
		TestNull(TEXT("ActiveCampaignDef cleared before campaign initialization"), Sub->GetCampaignDefinition());
		TestFalse(TEXT("SaveToSlot 0 returns false when ActiveCampaignDef is null"), Sub->SaveToSlot(0));
		TestFalse(TEXT("Slot 0 stays unoccupied after rejected SaveToSlot"), Sub->GetSlotSummary(0).bOccupied);

		UBattleEncounterDefinition* EncA = nullptr;
		UBattleEncounterDefinition* EncB = nullptr;
		UCampaignDefinition* CampaignDef = MakeTransientCampaignDef(EncA, EncB);
		Sub->InitializeWithDefinition(CampaignDef);

		TestEqual(TEXT("Starts on encounter 0"), Sub->GetState().ActiveEncounterIndex, 0);
		TestEqual(TEXT("Starts with 4 total pouch items"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory), 4);
		TestFalse(TEXT("Slot 0 initially empty"), Sub->GetSlotSummary(0).bOccupied);

		FBattleSettings Settings;
		Settings.Seed = 9;
		Settings.bAutoStrike = true;
		FBattleSetup Setup;
		TArray<FString> Errors;
		TestTrue(TEXT("BuildActiveBattleSetup ok"), Sub->BuildActiveBattleSetup(Settings, Setup, Errors));
		TestEqual(TEXT("Zero setup errors"), Errors.Num(), 0);
		TestEqual(TEXT("Setup carries 2 pouch stacks"), Setup.Inventory.Num(), 2);

		FBattleSimulation Sim;
		TestEqual(TEXT("Sim Start ok"), Sim.Start(Setup), ECommandResult::Ok);
		while (!Sim.IsOver())
		{
			if (Sim.GetPhase() == EBattlePhase::AwaitingCommand)
			{
				Sim.Attack(2);
				Sim.AdvanceTime(5.0);
			}
			Sim.ConsumeEvents();
		}
		TestEqual(TEXT("Sim reached Victory"), Sim.GetPhase(), EBattlePhase::Victory);

		FVictorySummary Summary;
		Sub->RecordBattleVictory(Sim, 200, Summary);
		TestEqual(TEXT("Hero 0 reached Lv 2"), Sub->GetState().Party[0].Level, 2);
		TestTrue(TEXT("Equip Lv 2 TwinFang_Test succeeds"), Sub->EquipHeroChainStrike(0, TEXT("TwinFang_Test")));
		TestTrue(TEXT("Encounter 1 now selectable"), Sub->SetActiveEncounterIndex(1));

		TestTrue(TEXT("SaveToSlot 0 succeeded"), Sub->SaveToSlot(0));
		const FAscendantSaveSlotSummary Slot0 = Sub->GetSlotSummary(0);
		TestTrue(TEXT("Slot 0 occupied after save"), Slot0.bOccupied);
		TestEqual(TEXT("Slot 0 summary reports Lv 2"), Slot0.LeadHeroLevel, 2);
		TestEqual(TEXT("Slot 0 summary reports 1 cleared encounter"), Slot0.ClearedEncounterCount, 1);

		Sub->StartNewCampaign();
		TestEqual(TEXT("NewCampaign resets Hero 0 to Lv 1"), Sub->GetState().Party[0].Level, 1);
		TestEqual(TEXT("NewCampaign resets active encounter to 0"), Sub->GetState().ActiveEncounterIndex, 0);

		TestTrue(TEXT("LoadFromSlot 0 succeeded"), Sub->LoadFromSlot(0));
		TestEqual(TEXT("Loaded Hero 0 restored to Lv 2"), Sub->GetState().Party[0].Level, 2);
		TestEqual(TEXT("Loaded Hero 0 equipped TwinFang_Test"), Sub->GetState().Party[0].EquippedChainId, FName(TEXT("TwinFang_Test")));
		TestEqual(TEXT("Loaded active encounter restored to 1"), Sub->GetState().ActiveEncounterIndex, 1);

		TestFalse(TEXT("LoadFromSlot 2 (empty) returns false"), Sub->LoadFromSlot(2));
		TestFalse(TEXT("SaveToSlot -1 returns false"), Sub->SaveToSlot(-1));
		TestEqual(TEXT("Failed load leaves Hero 0 at Lv 2"), Sub->GetState().Party[0].Level, 2);

		CleanSlots();
		TestFalse(TEXT("Slot 0 deleted cleanly"), Sub->GetSlotSummary(0).bOccupied);
		GI->Shutdown();
	});
}

#endif
