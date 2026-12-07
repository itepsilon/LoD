#include "Campaign/AscendantCampaignSubsystem.h"
#include "Campaign/AscendantSaveGame.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleSetupBuilder.h"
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
	struct FScopedSaveV3SlotCleanup
	{
		UAscendantCampaignSubsystem* Subsystem = nullptr;

		explicit FScopedSaveV3SlotCleanup(UAscendantCampaignSubsystem* InSubsystem, const FString& InPrefix)
			: Subsystem(InSubsystem)
		{
			if (Subsystem)
			{
				Subsystem->SetSlotPrefixForTesting(InPrefix);
				Clean();
			}
		}

		~FScopedSaveV3SlotCleanup()
		{
			Clean();
		}

		void Clean() const
		{
			if (!Subsystem)
			{
				return;
			}
			for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
			{
				Subsystem->DeleteSlot(Slot);
			}
		}
	};

	UCampaignDefinition* MakeSaveV3TestCampaign()
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 31);
		Enc0->Party[0]->MaxMP = 60;
		Enc0->Party[0]->Element = EBattleElementType::Ember;
		Enc0->Party[1]->MaxMP = 80;
		Enc0->Party[1]->Element = EBattleElementType::Gale;
		Enc0->Enemies[0]->Element = EBattleElementType::Gale;
		Enc0->Enemies[0]->StrongAttackStatus = EBattleStatusType::Burn;

		UBattleSpellDefinition* Flare = NewObject<UBattleSpellDefinition>(GetTransientPackage());
		Flare->SpellId = TEXT("CinderFlare");
		Flare->DisplayName = FText::FromString(TEXT("Cinder Flare"));
		Flare->Description = FText::FromString(TEXT("Scorches one foe and inflicts Burn."));
		Flare->Element = EBattleElementType::Ember;
		Flare->Target = EBattleSpellTargetType::SingleEnemy;
		Flare->MPCost = 20;
		Flare->DamageMultiplier = 1.85f;
		Flare->InflictStatus = EBattleStatusType::Burn;
		Flare->StatusTurns = 2;

		UBattleSpellDefinition* Tempest = NewObject<UBattleSpellDefinition>(GetTransientPackage());
		Tempest->SpellId = TEXT("SolarTempest");
		Tempest->DisplayName = FText::FromString(TEXT("Solar Tempest"));
		Tempest->Element = EBattleElementType::Ember;
		Tempest->Target = EBattleSpellTargetType::AllEnemies;
		Tempest->MPCost = 35;
		Tempest->DamageMultiplier = 1.55f;

		UBattleSpellDefinition* GaleMend = NewObject<UBattleSpellDefinition>(GetTransientPackage());
		GaleMend->SpellId = TEXT("GaleMend");
		GaleMend->DisplayName = FText::FromString(TEXT("Gale Mend"));
		GaleMend->Element = EBattleElementType::Gale;
		GaleMend->Target = EBattleSpellTargetType::SingleAlly;
		GaleMend->MPCost = 18;
		GaleMend->HealAmount = 140;
		GaleMend->InflictStatus = EBattleStatusType::Haste;
		GaleMend->StatusTurns = 2;

		Enc0->Party[0]->Spells = { Flare, Tempest };
		Enc0->Party[1]->Spells = { GaleMend };

		UBattleItemDefinition* Moondew = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Moondew->ItemId = TEXT("MoondewPhial");
		Moondew->DisplayName = FText::FromString(TEXT("Moondew Phial"));
		Moondew->Effect = EBattleConsumableEffect::RestoreMP;
		Moondew->Potency = 40;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Moondew);
		Campaign->AddStartingItem(Moondew, 2);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->SetHeroSpellUnlocks(0, { Flare, Tempest }, { 1, 3 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, { Moondew }, { 1 });
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FAscendantSaveV3AndSpellsSpec, "Ascendant.Game.Campaign.SaveV3", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantSaveV3AndSpellsSpec)

void FAscendantSaveV3AndSpellsSpec::Define()
{
	It(TEXT("converts spell definitions builds elemental setups and validates null spells"), [this]()
	{
		using namespace AscendantTestFixtures;

		UBattleSpellDefinition* FallbackSpell = NewObject<UBattleSpellDefinition>(
			GetTransientPackage(),
			FName(TEXT("DA_Spell_FallbackId")));
		FallbackSpell->SpellId = NAME_None;
		FallbackSpell->DisplayName = FText::FromString(TEXT("Fallback Ward"));
		FallbackSpell->Element = EBattleElementType::Astral;
		FallbackSpell->Target = EBattleSpellTargetType::AllAllies;
		FallbackSpell->MPCost = 25;
		FallbackSpell->HealAmount = 90;
		FallbackSpell->InflictStatus = EBattleStatusType::Barrier;
		FallbackSpell->StatusTurns = 3;

		TestEqual(TEXT("EffectiveId falls back to object FName"), FallbackSpell->EffectiveId(), FName(TEXT("DA_Spell_FallbackId")));
		const FBattleSpellSpec CoreSpell = FallbackSpell->ToCore();
		TestEqual(TEXT("Core Spell Id"), CoreSpell.Id, FName(TEXT("DA_Spell_FallbackId")));
		TestEqual(TEXT("Core Spell Element"), CoreSpell.Element, EBattleElement::Astral);
		TestEqual(TEXT("Core Spell Target"), CoreSpell.Target, EBattleSpellTarget::AllAllies);
		TestEqual(TEXT("Core Spell MPCost"), CoreSpell.MPCost, 25);
		TestEqual(TEXT("Core Spell HealAmount"), CoreSpell.HealAmount, 90);
		TestEqual(TEXT("Core Spell InflictStatus"), CoreSpell.InflictStatus, EBattleStatus::Barrier);
		TestEqual(TEXT("Core Spell StatusTurns"), CoreSpell.StatusTurns, 3);

		UBattleItemDefinition* Moondew = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Moondew->ItemId = TEXT("MoondewPhial");
		Moondew->DisplayName = FText::FromString(TEXT("Moondew Phial"));
		Moondew->Effect = EBattleConsumableEffect::RestoreMP;
		Moondew->Potency = 40;
		const FBattleItemSpec CoreItem = Moondew->ToCore();
		TestEqual(TEXT("RestoreMP maps to core EBattleItemEffect"), CoreItem.Effect, EBattleItemEffect::RestoreMP);
		TestEqual(TEXT("RestoreMP potency preserved"), CoreItem.Potency, 40);

		// FBattleSetupBuilder::Build copies MaxMP, Element, Spells, StrongAttackStatus
		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 77);
		Encounter->Party[0]->MaxMP = 55;
		Encounter->Party[0]->Element = EBattleElementType::Stone;
		Encounter->Party[0]->Spells = { FallbackSpell };
		Encounter->Enemies[0]->Element = EBattleElementType::Eclipse;
		Encounter->Enemies[0]->StrongAttackStatus = EBattleStatusType::Sunder;

		FBattleSetup Setup;
		TArray<FString> Errors;
		TestTrue(TEXT("Build succeeds with valid spell"), FBattleSetupBuilder::Build(*Encounter, FBattleSettings(), Setup, Errors));
		TestEqual(TEXT("Hero MaxMP copied"), Setup.Combatants[0].Stats.MaxMP, 55);
		TestEqual(TEXT("Hero Element copied"), Setup.Combatants[0].Element, EBattleElement::Stone);
		TestEqual(TEXT("Hero Spells copied"), Setup.Combatants[0].Spells.Num(), 1);
		TestEqual(TEXT("Hero Spell 0 Id copied"), Setup.Combatants[0].Spells[0].Id, FName(TEXT("DA_Spell_FallbackId")));
		TestEqual(TEXT("Enemy Element copied"), Setup.Combatants[1].Element, EBattleElement::Eclipse);
		TestEqual(TEXT("Enemy StrongAttackStatus copied"), Setup.Combatants[1].StrongAttackStatus, EBattleStatus::Sunder);

		// Null entry in Hero->Spells must fail Build cleanly
		Encounter->Party[0]->Spells.Add(nullptr);
		TestFalse(TEXT("Build rejects null entry in Hero Spells"), FBattleSetupBuilder::Build(*Encounter, FBattleSettings(), Setup, Errors));
		TestTrue(TEXT("Error mentions Spells"), AnyContains(Errors, TEXT("Spells")));
	});

	It(TEXT("builds level-gated spells round-trips Save v3 MP migrates v1 and v2 to full MP and seeds Moondew in Colonnade"), [this]()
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

		const FString Prefix = TEXT("AscendantTest_SaveV3_");
		{
			FScopedSaveV3SlotCleanup SlotCleanup(Sub, Prefix);

			UCampaignDefinition* Campaign = MakeSaveV3TestCampaign();
			TestNotNull(TEXT("FindSpellDefinition finds CinderFlare on hero 0"), Campaign->FindSpellDefinition(0, TEXT("CinderFlare")));
			TestNotNull(TEXT("FindSpellDefinition falls back to Hero Spells for hero 1"), Campaign->FindSpellDefinition(1, TEXT("GaleMend")));
			TestNull(TEXT("FindSpellDefinition returns null for unknown spell"), Campaign->FindSpellDefinition(0, TEXT("UnknownSpell")));
			TestNotNull(TEXT("FindAnySpellDefinition finds SolarTempest across heroes"), Campaign->FindAnySpellDefinition(TEXT("SolarTempest")));
			TestNotNull(TEXT("FindAnySpellDefinition finds GaleMend across heroes"), Campaign->FindAnySpellDefinition(TEXT("GaleMend")));

			Sub->InitializeWithDefinition(Campaign);

			// 1. Level-gated spells & InitialMP in BuildActiveBattleSetup
			TestEqual(TEXT("Hero 0 starts at 60 MP"), Sub->GetState().Party[0].CurrentMP, 60);
			TestEqual(TEXT("Hero 1 starts at 80 MP"), Sub->GetState().Party[1].CurrentMP, 80);
			Sub->GetMutableStateForTesting().Party[0].CurrentMP = 22;

			FBattleSettings Settings;
			Settings.Seed = 9;
			FBattleSetup Lv1Setup;
			TArray<FString> Errors;
			TestTrue(TEXT("BuildActiveBattleSetup ok at Lv 1"), Sub->BuildActiveBattleSetup(Settings, Lv1Setup, Errors));
			TestEqual(TEXT("Hero 0 has 1 spell at Lv 1"), Lv1Setup.Combatants[0].Spells.Num(), 1);
			TestEqual(TEXT("Hero 0 Lv 1 spell is CinderFlare"), Lv1Setup.Combatants[0].Spells[0].Id, FName(TEXT("CinderFlare")));
			TestEqual(TEXT("Hero 0 InitialMP is 22"), Lv1Setup.Combatants[0].InitialMP, 22);
			TestEqual(TEXT("Hero 0 Element is Ember"), Lv1Setup.Combatants[0].Element, EBattleElement::Ember);
			TestEqual(TEXT("Hero 1 without SpellUnlocks preserves Hero Spells"), Lv1Setup.Combatants[1].Spells.Num(), 1);
			TestEqual(TEXT("Hero 1 spell is GaleMend"), Lv1Setup.Combatants[1].Spells[0].Id, FName(TEXT("GaleMend")));
			TestEqual(TEXT("Enemy 0 Element is Gale"), Lv1Setup.Combatants[2].Element, EBattleElement::Gale);
			TestEqual(TEXT("Enemy 0 StrongAttackStatus is Burn"), Lv1Setup.Combatants[2].StrongAttackStatus, EBattleStatus::Burn);

			Sub->GetMutableStateForTesting().Party[0].Level = 3;
			Sub->GetMutableStateForTesting().Party[0].XP = FBattleProgression::XPForLevel(3);
			FBattleSetup Lv3Setup;
			TestTrue(TEXT("BuildActiveBattleSetup ok at Lv 3"), Sub->BuildActiveBattleSetup(Settings, Lv3Setup, Errors));
			TestEqual(TEXT("Hero 0 has 2 spells at Lv 3"), Lv3Setup.Combatants[0].Spells.Num(), 2);
			TestEqual(TEXT("Hero 0 Lv 3 second spell is SolarTempest"), Lv3Setup.Combatants[0].Spells[1].Id, FName(TEXT("SolarTempest")));

			// 2. SaveGame v3 MP round-trip (including exact 0 MP preservation)
			Sub->GetMutableStateForTesting().Party[0].CurrentMP = 33;
			Sub->GetMutableStateForTesting().Party[1].CurrentMP = 0;
			TestTrue(TEXT("SaveToSlot 0 writes v3"), Sub->SaveToSlot(0));
			Sub->StartNewCampaign();
			TestEqual(TEXT("NewCampaign resets Hero 0 MP to 60"), Sub->GetState().Party[0].CurrentMP, 60);
			TestEqual(TEXT("NewCampaign resets Hero 1 MP to 80"), Sub->GetState().Party[1].CurrentMP, 80);
			TestTrue(TEXT("LoadFromSlot 0 restores v3"), Sub->LoadFromSlot(0));
			TestEqual(TEXT("Restored Hero 0 CurrentMP 33"), Sub->GetState().Party[0].CurrentMP, 33);
			TestEqual(TEXT("Restored Hero 1 CurrentMP 0 preserved in v3"), Sub->GetState().Party[1].CurrentMP, 0);

			// 3. Synthetic v2 -> v3 migration fills 100% scaled MaxMP
			UAscendantSaveGame* LegacyV2 = Cast<UAscendantSaveGame>(UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
			LegacyV2->SaveVersion = 2;
			FAscendantSavedHeroState H0;
			H0.HeroId = Campaign->Heroes[0].Hero->CombatantId;
			H0.XP = FBattleProgression::XPForLevel(3);
			H0.Level = 3;
			H0.CurrentHP = 200;
			H0.CurrentMP = 0; // Old v2 files never serialized CurrentMP; migration MUST ignore it when SaveVersion < 3
			LegacyV2->Party.Add(H0);
			TestTrue(TEXT("Saved synthetic v2 to slot 1"), UGameplayStatics::SaveGameToSlot(LegacyV2, Prefix + TEXT("1"), 0));
			TestTrue(TEXT("LoadFromSlot 1 migrates v2 to v3"), Sub->LoadFromSlot(1));
			TestEqual(TEXT("Migrated v2 Hero 0 MP filled to 100% Lv 3 MaxMP (70)"), Sub->GetState().Party[0].CurrentMP, 70);

			// 4. Synthetic v1 -> v3 migration fills 100% scaled MaxMP
			Sub->GetMutableStateForTesting().Party[0].CurrentMP = 5;
			LegacyV2->SaveVersion = 1;
			TestTrue(TEXT("Saved synthetic v1 to slot 1"), UGameplayStatics::SaveGameToSlot(LegacyV2, Prefix + TEXT("1"), 0));
			TestTrue(TEXT("LoadFromSlot 1 migrates v1 to v3"), Sub->LoadFromSlot(1));
			TestEqual(TEXT("Migrated v1 Hero 0 MP filled to 100% Lv 3 MaxMP (70)"), Sub->GetState().Party[0].CurrentMP, 70);

			// 5. Reject future SaveVersion and 0 without mutating state
			LegacyV2->SaveVersion = UAscendantSaveGame::CurrentSaveVersion + 1;
			TestTrue(TEXT("Saved synthetic future version to slot 2"), UGameplayStatics::SaveGameToSlot(LegacyV2, Prefix + TEXT("2"), 0));
			TestFalse(TEXT("Future version rejected by GetSlotSummary"), Sub->GetSlotSummary(2).bOccupied);
			TestFalse(TEXT("Future version rejected by LoadFromSlot"), Sub->LoadFromSlot(2));
			TestEqual(TEXT("State unmutated after future version rejection"), Sub->GetState().Party[0].CurrentMP, 70);

			LegacyV2->SaveVersion = 0;
			TestTrue(TEXT("Saved synthetic v0 to slot 2"), UGameplayStatics::SaveGameToSlot(LegacyV2, Prefix + TEXT("2"), 0));
			TestFalse(TEXT("Version 0 rejected by GetSlotSummary"), Sub->GetSlotSummary(2).bOccupied);
			TestFalse(TEXT("Version 0 rejected by LoadFromSlot"), Sub->LoadFromSlot(2));
			TestEqual(TEXT("State unmutated after v0 rejection"), Sub->GetState().Party[0].CurrentMP, 70);

			// 6. Field layout Reliquary_Colonnade grants MoondewPhial alongside CinderDraught; Forecourt untouched
			const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();
			bool bColonnadeHasMoondew = false;
			bool bColonnadeHasCinder = false;
			bool bForecourtOnlySunleaf = false;
			for (const FFieldReliquarySpec& Rel : Placement.Reliquaries)
			{
				if (Rel.ReliquaryId == TEXT("Reliquary_Colonnade"))
				{
					for (const FBattleInventorySlot& Loot : Rel.Contents)
					{
						if (Loot.ItemId == TEXT("MoondewPhial") && Loot.Quantity == 1)
						{
							bColonnadeHasMoondew = true;
						}
						if (Loot.ItemId == TEXT("CinderDraught") && Loot.Quantity == 2)
						{
							bColonnadeHasCinder = true;
						}
					}
				}
				else if (Rel.ReliquaryId == TEXT("Reliquary_Forecourt"))
				{
					bForecourtOnlySunleaf = (Rel.Contents.Num() == 1
						&& Rel.Contents[0].ItemId == TEXT("SunleafTonic")
						&& Rel.Contents[0].Quantity == 2);
				}
			}
			TestTrue(TEXT("Reliquary_Colonnade includes 1x MoondewPhial"), bColonnadeHasMoondew);
			TestTrue(TEXT("Reliquary_Colonnade keeps 2x CinderDraught"), bColonnadeHasCinder);
			TestTrue(TEXT("Reliquary_Forecourt stays 2x SunleafTonic"), bForecourtOnlySunleaf);
		}

		GI->Shutdown();
	});
}

#endif
