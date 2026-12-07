#include "Campaign/AscendantCampaignSubsystem.h"
#include "Campaign/AscendantSaveGame.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Field/FieldSanctumLayout.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UCampaignDefinition* MakeFieldSaveTestCampaign()
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 11);
		UBattleEncounterDefinition* Enc1 = MakeTransientEncounter(2, 1, 22);
		Enc1->Party = Enc0->Party;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, { Tonic }, { 1 });
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc1, {}, {});
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FAscendantSaveV2MigrationSpec, "Ascendant.Game.Campaign.SaveV2", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantSaveV2MigrationSpec)

void FAscendantSaveV2MigrationSpec::Define()
{
	It(TEXT("round-trips Save v2 field state migrates Save v1 cleanly and rejects invalid versions"), [this]()
	{
		if (!GEngine)
		{
			return;
		}
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		GI->Init();
		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			GI->Shutdown();
			return;
		}

		const FString Prefix = TEXT("AscendantTest_SaveV2_");
		Sub->SetSlotPrefixForTesting(Prefix);
		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}

		UCampaignDefinition* Campaign = MakeFieldSaveTestCampaign();
		Sub->InitializeWithDefinition(Campaign);

		// 1. Reliquary loot grant + pouch-full protection
		int32 NeededSlots = 0;
		TestTrue(
			TEXT("Reliquary grant succeeds when space available"),
			Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Forecourt"), { { TEXT("SunleafTonic"), 2 } }, NeededSlots));
		TestTrue(TEXT("Reliquary recorded opened"), Sub->HasOpenedReliquary(TEXT("Reliquary_Forecourt")));
		TestEqual(TEXT("Pouch now has 4 Tonics"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory), 4);

		// Fill pouch to 31 items, then attempt a 2-item reliquary -> must refuse & stay unopened
		Sub->GetMutableStateForTesting().Inventory = { { TEXT("SunleafTonic"), 31 } };
		NeededSlots = 0;
		TestFalse(
			TEXT("Reliquary refuses when pouch lacks full stack room"),
			Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Colonnade"), { { TEXT("SunleafTonic"), 2 } }, NeededSlots));
		TestEqual(TEXT("Reports 2 needed slots"), NeededSlots, 2);
		TestFalse(TEXT("Unclaimed reliquary stays unopened"), Sub->HasOpenedReliquary(TEXT("Reliquary_Colonnade")));

		// 2. Save v2 round-trip
		Sub->GetMutableStateForTesting().Inventory = { { TEXT("SunleafTonic"), 4 } };
		const FVector SavedLoc(4820.0, 120.0, 240.0);
		Sub->UpdateFieldTransformAndThreat(SavedLoc, 45.0f, 0.62f);
		TestTrue(TEXT("BeginFieldEncounter succeeds"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, SavedLoc, 45.0f));
		Sub->CompleteFieldBattleVictory();
		TestTrue(TEXT("Milestone guardian marked defeated"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));

		TestTrue(TEXT("SaveToSlot 0 writes v2"), Sub->SaveToSlot(0));
		Sub->StartNewCampaign();
		TestFalse(TEXT("NewCampaign clears field opened reliquaries"), Sub->HasOpenedReliquary(TEXT("Reliquary_Forecourt")));
		TestFalse(TEXT("NewCampaign clears defeated guardians"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));

		TestTrue(TEXT("LoadFromSlot 0 restores v2"), Sub->LoadFromSlot(0));
		TestTrue(TEXT("Saved field transform flag restored"), Sub->GetFieldState().bHasSavedFieldTransform);
		TestNearlyEqual(TEXT("Saved X restored"), Sub->GetFieldState().PlayerLocation.X, 4820.0, 0.1);
		TestNearlyEqual(TEXT("Saved Yaw restored"), Sub->GetFieldState().PlayerYaw, 45.0f, 0.1f);
		TestTrue(TEXT("Opened reliquary restored"), Sub->HasOpenedReliquary(TEXT("Reliquary_Forecourt")));
		TestTrue(TEXT("Defeated guardian restored"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));

		// 3. v1 -> v2 migration
		UAscendantSaveGame* LegacyV1 = Cast<UAscendantSaveGame>(UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
		LegacyV1->SaveVersion = 1;
		LegacyV1->SavedTimestampUtc = TEXT("2026-12-06T00:00:00Z");
		LegacyV1->ActiveEncounterIndex = 1;
		LegacyV1->ClearedEncounters = { TEXT("OuterSteps") };
		LegacyV1->Inventory = { { TEXT("SunleafTonic"), 3 } };
		TestTrue(TEXT("Wrote synthetic v1 save to slot 1"), UGameplayStatics::SaveGameToSlot(LegacyV1, Prefix + TEXT("1"), 0));

		TestTrue(TEXT("Slot 1 summary recognizes v1 save"), Sub->GetSlotSummary(1).bOccupied);
		TestTrue(TEXT("LoadFromSlot 1 migrates v1 cleanly"), Sub->LoadFromSlot(1));
		TestFalse(TEXT("Migrated v1 spawns at Shrine (no saved field transform)"), Sub->GetFieldState().bHasSavedFieldTransform);
		TestTrue(TEXT("Migrated v1 maps ClearedEncounters OuterSteps to Guardian_OuterSteps"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));
		TestNearlyEqual(TEXT("Migrated v1 threat is zero"), Sub->GetFieldState().ThreatMeter, 0.0f);

		// 4. Corrupted v2 transform falls back cleanly to Shrine; unsupported v99 rejected
		UAscendantSaveGame* CorruptLoc = Cast<UAscendantSaveGame>(UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
		CorruptLoc->SaveVersion = 2;
		CorruptLoc->bHasSavedFieldTransform = true;
		CorruptLoc->FieldPlayerLocation = FVector(999999.0, 0.0, -5000.0);
		CorruptLoc->FieldThreatMeter = 1.5f;
		UGameplayStatics::SaveGameToSlot(CorruptLoc, Prefix + TEXT("2"), 0);
		TestTrue(TEXT("Corrupted v2 still loads sanitized"), Sub->LoadFromSlot(2));
		TestFalse(TEXT("Out-of-bounds location falls back to Shrine"), Sub->GetFieldState().bHasSavedFieldTransform);
		TestTrue(TEXT("Threat clamped below 1.0"), Sub->GetFieldState().ThreatMeter <= 0.99f);

		CorruptLoc->SaveVersion = 99;
		UGameplayStatics::SaveGameToSlot(CorruptLoc, Prefix + TEXT("2"), 0);
		TestFalse(TEXT("Future version 99 rejected"), Sub->LoadFromSlot(2));

		// 5. Return context: Victory exact-spot vs Defeat Shrine respawn
		const FVector CombatLoc(6000.0, -100.0, 240.0);
		Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, CombatLoc, 90.0f);
		Sub->CompleteFieldBattleVictory();
		Sub->RequestReturnToField();
		FVector SpawnLoc = FVector::ZeroVector;
		float SpawnYaw = 0.0f;
		float GraceSec = 0.0f;
		TestTrue(TEXT("Consumes pending Victory return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Victory returns to pre-battle X"), SpawnLoc.X, 6000.0, 0.1);
		TestNearlyEqual(TEXT("Victory returns to pre-battle Yaw"), SpawnYaw, 90.0f, 0.1f);
		TestNearlyEqual(TEXT("Victory grants 2.5s grace"), GraceSec, 2.5f, 0.01f);

		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 0;
		Sub->BeginFieldEncounter(1, TEXT("Guardian_ColonnadeWardens"), true, FVector(9000.0, 0.0, 480.0), 180.0f);
		Sub->CompleteFieldBattleDefeatOrRetreat(true);
		Sub->RequestReturnToField();
		TestTrue(TEXT("Consumes pending Defeat return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Defeat respawns at Shrine X"), SpawnLoc.X, FFieldSanctumLayout::GetShrineSpawnLocation().X, 0.1);
		TestEqual(TEXT("Defeat keeps Hero 0 alive at >= 1 HP"), Sub->GetState().Party[0].CurrentHP, 1);
		TestFalse(TEXT("Defeat does NOT mark Guardian_ColonnadeWardens defeated"), Sub->IsGuardianDefeated(TEXT("Guardian_ColonnadeWardens")));

		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}
		GI->Shutdown();
	});

	It(TEXT("handles roaming vs milestone encounters retreat vs defeat camp threat reset and version 0 rejection"), [this]()
	{
		if (!GEngine)
		{
			return;
		}
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		GI->Init();
		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			GI->Shutdown();
			return;
		}

		const FString Prefix = TEXT("AscendantTest_SaveV2Edge_");
		Sub->SetSlotPrefixForTesting(Prefix);
		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}

		UCampaignDefinition* Campaign = MakeFieldSaveTestCampaign();
		Sub->InitializeWithDefinition(Campaign);

		// Roaming vs Milestone lock resolution
		TestTrue(TEXT("Encounter 0 unlocked"), Sub->IsEncounterIndexUnlocked(0));
		TestFalse(TEXT("Encounter 1 locked initially"), Sub->IsEncounterIndexUnlocked(1));
		TestFalse(TEXT("Milestone encounter 1 rejected while locked"), Sub->BeginFieldEncounter(1, TEXT("Guardian_ColonnadeWardens"), true, FVector(5000.0, 0.0, 240.0), 0.0f));
		TestFalse(TEXT("No active field encounter after rejection"), Sub->HasActiveFieldEncounter());

		TestTrue(TEXT("Roaming encounter 1 clamps down to unlocked encounter 0"), Sub->BeginFieldEncounter(1, NAME_None, false, FVector(5000.0, 0.0, 240.0), 370.0f));
		TestTrue(TEXT("HasActiveFieldEncounter is true"), Sub->HasActiveFieldEncounter());
		TestEqual(TEXT("Clamped roaming encounter index is 0"), Sub->GetState().ActiveEncounterIndex, 0);
		TestEqual(TEXT("Return context records encounter 0"), Sub->GetFieldReturnContext().EncounterIndex, 0);

		Sub->ClearFieldReturnContext();
		TestFalse(TEXT("ClearFieldReturnContext clears active flag"), Sub->HasActiveFieldEncounter());

		// Retreat (bInWasDefeat == false) clears saved transform & threat without reviving 0-HP hero
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 0;
		TestTrue(TEXT("Roaming encounter begins"), Sub->BeginFieldEncounter(0, NAME_None, false, FVector(5200.0, 0.0, 240.0), 15.0f));
		Sub->UpdateFieldTransformAndThreat(FVector(5200.0, 0.0, 240.0), 15.0f, 0.85f);
		Sub->CompleteFieldBattleDefeatOrRetreat(false);
		TestNearlyEqual(TEXT("Retreat resets ThreatMeter"), Sub->GetFieldState().ThreatMeter, 0.0f);
		TestFalse(TEXT("Retreat clears saved field transform"), Sub->GetFieldState().bHasSavedFieldTransform);
		TestEqual(TEXT("Retreat does not revive 0 HP hero"), Sub->GetState().Party[0].CurrentHP, 0);
		Sub->RequestReturnToField();
		FVector SpawnLoc = FVector::ZeroVector;
		float SpawnYaw = 0.0f;
		float GraceSec = 0.0f;
		TestTrue(TEXT("Consumes pending Retreat return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Retreat respawns at Shrine X"), SpawnLoc.X, FFieldSanctumLayout::GetShrineSpawnLocation().X, 0.1);
		TestFalse(TEXT("ConsumePendingFieldReturn resets active field encounter"), Sub->HasActiveFieldEncounter());

		// RestAtCamp resets ThreatMeter
		Sub->UpdateFieldTransformAndThreat(FVector(4500.0, 0.0, 240.0), 0.0f, 0.77f);
		Sub->RestAtCamp();
		TestNearlyEqual(TEXT("RestAtCamp resets ThreatMeter"), Sub->GetFieldState().ThreatMeter, 0.0f);

		// Reliquary guard checks (NAME_None, duplicate, unknown catalog item, zero qty)
		int32 NeededSlots = 99;
		TestFalse(TEXT("NAME_None reliquary rejected"), Sub->GrantFieldReliquaryLoot(NAME_None, { { TEXT("SunleafTonic"), 1 } }, NeededSlots));
		TestFalse(TEXT("Unknown item reliquary rejected"), Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Forecourt"), { { TEXT("NoSuchItem"), 1 } }, NeededSlots));
		TestFalse(TEXT("Zero qty reliquary rejected"), Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Forecourt"), { { TEXT("SunleafTonic"), 0 } }, NeededSlots));
		TestTrue(TEXT("Valid reliquary succeeds"), Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Forecourt"), { { TEXT("SunleafTonic"), 1 } }, NeededSlots));
		TestFalse(TEXT("Duplicate reliquary open rejected"), Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Forecourt"), { { TEXT("SunleafTonic"), 1 } }, NeededSlots));

		// Version 0 and 99 rejected by both LoadFromSlot and GetSlotSummary without mutating live state
		UAscendantSaveGame* BadVer = Cast<UAscendantSaveGame>(UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
		BadVer->SaveVersion = 0;
		UGameplayStatics::SaveGameToSlot(BadVer, Prefix + TEXT("0"), 0);
		TestFalse(TEXT("Version 0 rejected by GetSlotSummary"), Sub->GetSlotSummary(0).bOccupied);
		TestFalse(TEXT("Version 0 rejected by LoadFromSlot"), Sub->LoadFromSlot(0));
		TestTrue(TEXT("Live reliquary state unmutated after rejected load"), Sub->HasOpenedReliquary(TEXT("Reliquary_Forecourt")));

		BadVer->SaveVersion = 99;
		UGameplayStatics::SaveGameToSlot(BadVer, Prefix + TEXT("0"), 0);
		TestFalse(TEXT("Version 99 rejected by GetSlotSummary"), Sub->GetSlotSummary(0).bOccupied);

		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}
		GI->Shutdown();
	});
}

#endif
