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
	struct FScopedSaveV4SlotCleanup
	{
		UAscendantCampaignSubsystem* Subsystem = nullptr;

		explicit FScopedSaveV4SlotCleanup(UAscendantCampaignSubsystem* InSubsystem, const FString& InPrefix)
			: Subsystem(InSubsystem)
		{
			if (Subsystem)
			{
				Subsystem->SetSlotPrefixForTesting(InPrefix);
				Clean();
			}
		}

		~FScopedSaveV4SlotCleanup()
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

	UBattleGearDefinition* MakeTransientGear(
		FName InId,
		const TCHAR* InName,
		EBattleGearSlotType InSlot,
		FName InRestrictedHero = NAME_None,
		int32 InHP = 0,
		int32 InAtk = 0,
		int32 InDef = 0,
		int32 InSpd = 0,
		int32 InMP = 0,
		EBattleElementType InWard = EBattleElementType::None,
		EBattleStatusType InImmune = EBattleStatusType::None,
		float InSpiritBonus = 0.0f,
		float InSpellBonus = 0.0f)
	{
		UBattleGearDefinition* Gear = NewObject<UBattleGearDefinition>(GetTransientPackage());
		Gear->GearId = InId;
		Gear->DisplayName = FText::FromString(InName);
		Gear->Description = FText::FromString(InName);
		Gear->Slot = InSlot;
		Gear->RestrictedHeroId = InRestrictedHero;
		Gear->BonusMaxHP = InHP;
		Gear->BonusAttack = InAtk;
		Gear->BonusDefense = InDef;
		Gear->BonusSpeed = InSpd;
		Gear->BonusMaxMP = InMP;
		Gear->WardElement = InWard;
		Gear->ImmuneStatus = InImmune;
		Gear->SpiritGainBonus = InSpiritBonus;
		Gear->SpellPowerBonus = InSpellBonus;
		return Gear;
	}

	UCampaignDefinition* MakeSaveV4TestCampaign()
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 53);
		Enc0->Party[0]->CombatantId = TEXT("Rhen");
		Enc0->Party[0]->MaxHP = 420;
		Enc0->Party[0]->MaxMP = 60;
		Enc0->Party[1]->CombatantId = TEXT("Iselle");
		Enc0->Party[1]->MaxHP = 330;
		Enc0->Party[1]->MaxMP = 80;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UBattleGearDefinition* IronBlade = MakeTransientGear(TEXT("IronBroadblade"), TEXT("Iron Broadblade"), EBattleGearSlotType::Weapon, TEXT("Rhen"));
		UBattleGearDefinition* SunBlade = MakeTransientGear(TEXT("SunforgedBroadblade"), TEXT("Sunforged Broadblade"), EBattleGearSlotType::Weapon, TEXT("Rhen"), 40, 14, 0, 0, 0, EBattleElementType::None, EBattleStatusType::None, 0.10f, 0.0f);
		SunBlade->bOverrideWeaponTint = true;
		SunBlade->WeaponTint = FLinearColor(1.0f, 0.72f, 0.22f, 1.0f);
		UBattleGearDefinition* ZephyrFoil = MakeTransientGear(TEXT("ZephyrFoil"), TEXT("Zephyr Foil"), EBattleGearSlotType::Weapon, TEXT("Iselle"));
		UBattleGearDefinition* Wayfarer = MakeTransientGear(TEXT("WayfarerBrigandine"), TEXT("Wayfarer Brigandine"), EBattleGearSlotType::Armor);
		UBattleGearDefinition* Stoneward = MakeTransientGear(TEXT("StonewardHauberk"), TEXT("Stoneward Hauberk"), EBattleGearSlotType::Armor, NAME_None, 50, 0, 8, 0, 0, EBattleElementType::Stone);
		UBattleGearDefinition* Vanguard = MakeTransientGear(TEXT("VanguardCrest"), TEXT("Vanguard Crest"), EBattleGearSlotType::Relic, NAME_None, 0, 0, 0, 2, 0, EBattleElementType::None, EBattleStatusType::None, 0.25f, 0.0f);
		UBattleGearDefinition* Cinderward = MakeTransientGear(TEXT("CinderwardTalisman"), TEXT("Cinderward Talisman"), EBattleGearSlotType::Relic, NAME_None, 0, 0, 4, 0, 0, EBattleElementType::Ember, EBattleStatusType::Burn);
		UBattleGearDefinition* Starweaver = MakeTransientGear(TEXT("StarweaverCharm"), TEXT("Starweaver Charm"), EBattleGearSlotType::Relic, NAME_None, 0, 0, 0, 0, 25, EBattleElementType::None, EBattleStatusType::None, 0.0f, 0.25f);

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		for (UBattleGearDefinition* G : { IronBlade, SunBlade, ZephyrFoil, Wayfarer, Stoneward, Vanguard, Cinderward, Starweaver })
		{
			Campaign->AddGear(G);
		}
		Campaign->AddStartingGear(Vanguard, 1);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->SetHeroStarterGear(0, IronBlade, Wayfarer, nullptr);
		Campaign->SetHeroStarterGear(1, ZephyrFoil, Wayfarer, nullptr);
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, { Tonic }, { 1 });
		Campaign->SetEncounterFirstClearGear(0, { Cinderward });
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FAscendantSaveV4AndGearSpec, "Ascendant.Game.Campaign.SaveV4", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantSaveV4AndGearSpec)

void FAscendantSaveV4AndGearSpec::Define()
{
	It(TEXT("builds geared combat setups round-trips Save v4 migrates v1 v2 v3 retroactively and grants reliquary gear"), [this]()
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

		const FString Prefix = TEXT("AscendantTest_SaveV4_");
		{
			FScopedSaveV4SlotCleanup SlotCleanup(Sub, Prefix);
			UCampaignDefinition* Campaign = MakeSaveV4TestCampaign();
			Sub->InitializeWithDefinition(Campaign);

			TestEqual(TEXT("Rhen starts with IronBroadblade"), Sub->GetState().Party[0].EquippedGear.WeaponId, FName(TEXT("IronBroadblade")));
			TestEqual(TEXT("Starting Armory has 1 VanguardCrest"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("VanguardCrest")), 1);
			TestTrue(TEXT("Rhen equips VanguardCrest"), Sub->EquipHeroGear(0, EBattleGearSlot::Relic, TEXT("VanguardCrest")));

			// Reliquary_Colonnade grants StonewardHauberk and Reliquary_Overlook grants StarweaverCharm
			int32 NeededSlots = 0;
			TestTrue(
				TEXT("Reliquary_Colonnade grants StonewardHauberk"),
				Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Colonnade"), {}, NeededSlots, { TEXT("StonewardHauberk") }));
			TestEqual(TEXT("Armory owns StonewardHauberk"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StonewardHauberk")), 1);
			TestTrue(TEXT("Rhen equips StonewardHauberk"), Sub->EquipHeroGear(0, EBattleGearSlot::Armor, TEXT("StonewardHauberk")));

			// FBattleSetupBuilder populates effective stats & passives
			FBattleSetup Setup;
			TArray<FString> Errors;
			TestTrue(TEXT("BuildActiveBattleSetup succeeds"), Sub->BuildActiveBattleSetup(FBattleSettings(), Setup, Errors));
			TestEqual(TEXT("Rhen battle MaxHP includes +50 Stoneward"), Setup.Combatants[0].Stats.MaxHP, 470);
			TestTrue(TEXT("Rhen battle has Stone ward"), Setup.Combatants[0].Passives.HasElementWard(EBattleElement::Stone));
			TestNearlyEqual(TEXT("Rhen battle has 1x25 Spirit Surge"), Setup.Combatants[0].Passives.SpiritGainMultiplier, 1.25f, 1e-4f);

			// SaveGame v4 round-trip
			TestTrue(TEXT("SaveToSlot 0 writes v4"), Sub->SaveToSlot(0));
			Sub->StartNewCampaign();
			TestEqual(TEXT("NewCampaign resets Rhen Armor to WayfarerBrigandine"), Sub->GetState().Party[0].EquippedGear.ArmorId, FName(TEXT("WayfarerBrigandine")));
			TestTrue(TEXT("LoadFromSlot 0 restores v4"), Sub->LoadFromSlot(0));
			TestEqual(TEXT("Restored Rhen Armor StonewardHauberk"), Sub->GetState().Party[0].EquippedGear.ArmorId, FName(TEXT("StonewardHauberk")));
			TestEqual(TEXT("Restored Rhen Relic VanguardCrest"), Sub->GetState().Party[0].EquippedGear.RelicId, FName(TEXT("VanguardCrest")));

			// Synthetic v3 -> v4 migration retroactively grants cleared encounter + opened reliquary gear
			UAscendantSaveGame* LegacyV3 = Cast<UAscendantSaveGame>(UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
			LegacyV3->SaveVersion = 3;
			LegacyV3->ClearedEncounters = { TEXT("OuterSteps") };
			LegacyV3->OpenedReliquaries = { TEXT("Reliquary_Colonnade"), TEXT("Reliquary_Overlook") };
			FAscendantSavedHeroState H0;
			H0.HeroId = TEXT("Rhen");
			H0.Level = 1;
			H0.CurrentHP = 400;
			H0.CurrentMP = 45;
			LegacyV3->Party.Add(H0);
			TestTrue(TEXT("Saved synthetic v3"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("1"), 0));
			TestTrue(TEXT("Loaded and migrated v3 to v4"), Sub->LoadFromSlot(1));
			TestEqual(TEXT("Migrated v3 preserves 45 MP"), Sub->GetState().Party[0].CurrentMP, 45);
			TestEqual(TEXT("Migrated v3 owns VanguardCrest"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("VanguardCrest")), 1);
			TestEqual(TEXT("Migrated v3 retroactively granted OuterSteps CinderwardTalisman"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("CinderwardTalisman")), 1);
			TestEqual(TEXT("Migrated v3 retroactively granted Colonnade StonewardHauberk"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StonewardHauberk")), 1);
			TestEqual(TEXT("Migrated v3 retroactively granted Overlook StarweaverCharm"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StarweaverCharm")), 1);

			// Synthetic v2 -> v4 migration fills MP to 60 and retroactively grants cleared encounter + opened reliquary gear
			LegacyV3->SaveVersion = 2;
			TestTrue(TEXT("Saved synthetic v2"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("1"), 0));
			TestTrue(TEXT("Loaded and migrated v2 to v4"), Sub->LoadFromSlot(1));
			TestEqual(TEXT("Migrated v2 fills MaxMP 60"), Sub->GetState().Party[0].CurrentMP, 60);
			TestEqual(TEXT("Migrated v2 owns VanguardCrest"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("VanguardCrest")), 1);
			TestEqual(TEXT("Migrated v2 retroactively granted OuterSteps CinderwardTalisman"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("CinderwardTalisman")), 1);
			TestEqual(TEXT("Migrated v2 retroactively granted Colonnade StonewardHauberk"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StonewardHauberk")), 1);
			TestEqual(TEXT("Migrated v2 retroactively granted Overlook StarweaverCharm"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StarweaverCharm")), 1);

			// Synthetic v1 -> v4 migration fills MP, grants cleared encounter gear, and ignores OpenedReliquaries
			LegacyV3->SaveVersion = 1;
			TestTrue(TEXT("Saved synthetic v1"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("1"), 0));
			TestTrue(TEXT("Loaded and migrated v1 to v4"), Sub->LoadFromSlot(1));
			TestEqual(TEXT("Migrated v1 fills MaxMP 60"), Sub->GetState().Party[0].CurrentMP, 60);
			TestEqual(TEXT("Migrated v1 granted CinderwardTalisman"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("CinderwardTalisman")), 1);
			TestEqual(TEXT("Migrated v1 does not grant Colonnade StonewardHauberk"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StonewardHauberk")), 0);
			TestEqual(TEXT("Migrated v1 does not grant Overlook StarweaverCharm"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StarweaverCharm")), 0);

			// GrantFieldReliquaryLoot rolls back both items and gear when Pouch is at MaxPouchItems
			Sub->StartNewCampaign();
			Sub->GetMutableStateForTesting().Inventory = { FBattleInventorySlot{ TEXT("SunleafTonic"), BattleRules::MaxPouchItems } };
			int32 RollbackNeededSlots = 0;
			TestFalse(
				TEXT("Reliquary with mixed items and gear rejected when Pouch is full"),
				Sub->GrantFieldReliquaryLoot(
					TEXT("Reliquary_Overlook"),
					{ FBattleInventorySlot{ TEXT("SunleafTonic"), 1 } },
					RollbackNeededSlots,
					{ TEXT("StarweaverCharm") }));
			TestEqual(TEXT("NeededSlots reports 1 missing pouch slot"), RollbackNeededSlots, 1);
			TestEqual(TEXT("Pouch count unchanged after rollback"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory), BattleRules::MaxPouchItems);
			TestEqual(TEXT("StarweaverCharm not granted after rollback"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StarweaverCharm")), 0);
			TestFalse(TEXT("Reliquary_Overlook remains unopened after rollback"), Sub->HasOpenedReliquary(TEXT("Reliquary_Overlook")));

			// Reloading v1 into slot 1 so subsequent v5 rejection assertion checks unchanged CurrentMP = 60
			TestTrue(TEXT("Restored v1 state before v5 rejection check"), Sub->LoadFromSlot(1));

			// Reject v0 and v5 without mutating live state
			LegacyV3->SaveVersion = 5;
			TestTrue(TEXT("Saved synthetic v5"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("2"), 0));
			TestFalse(TEXT("Version 5 rejected by GetSlotSummary"), Sub->GetSlotSummary(2).bOccupied);
			TestFalse(TEXT("Version 5 rejected by LoadFromSlot"), Sub->LoadFromSlot(2));
			TestEqual(TEXT("State unmutated after v5 rejection"), Sub->GetState().Party[0].CurrentMP, 60);

			LegacyV3->SaveVersion = 0;
			TestTrue(TEXT("Saved synthetic v0"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("2"), 0));
			TestFalse(TEXT("Version 0 rejected by GetSlotSummary"), Sub->GetSlotSummary(2).bOccupied);
			TestFalse(TEXT("Version 0 rejected by LoadFromSlot"), Sub->LoadFromSlot(2));

			// Gearless campaign migrating v2/v3 save never injects uncataloged Sanctum gear IDs into Armory
			UBattleEncounterDefinition* GearlessEnc = AscendantTestFixtures::MakeTransientEncounter(1, 1, 61);
			GearlessEnc->Party[0]->CombatantId = TEXT("Rhen");
			GearlessEnc->Party[0]->MaxHP = 420;
			GearlessEnc->Party[0]->MaxMP = 60;
			UCampaignDefinition* GearlessCampaign = NewObject<UCampaignDefinition>(GetTransientPackage());
			GearlessCampaign->AddHeroEntry(GearlessEnc->Party[0], { GearlessEnc->Party[0]->ChainStrikes[0] }, { 1 });
			GearlessCampaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, GearlessEnc, {}, {});
			Sub->InitializeWithDefinition(GearlessCampaign);
			LegacyV3->SaveVersion = 2;
			TestTrue(TEXT("Saved v2 for gearless campaign check"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("1"), 0));
			TestTrue(TEXT("Gearless campaign loads v2 cleanly"), Sub->LoadFromSlot(1));
			TestEqual(TEXT("Gearless campaign Armory stays empty after v2 migration"), Sub->GetState().Armory.Num(), 0);

			// Layout reliquary specs check
			const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();
			bool bForecourtNoGear = false;
			bool bColonnadeHasStoneward = false;
			bool bOverlookHasStarweaver = false;
			for (const FFieldReliquarySpec& Rel : Placement.Reliquaries)
			{
				if (Rel.ReliquaryId == TEXT("Reliquary_Forecourt"))
				{
					bForecourtNoGear = Rel.GearItems.IsEmpty();
				}
				else if (Rel.ReliquaryId == TEXT("Reliquary_Colonnade"))
				{
					bColonnadeHasStoneward = Rel.GearItems.Contains(FName(TEXT("StonewardHauberk")));
				}
				else if (Rel.ReliquaryId == TEXT("Reliquary_Overlook"))
				{
					bOverlookHasStarweaver = Rel.GearItems.Contains(FName(TEXT("StarweaverCharm")));
				}
			}
			TestTrue(TEXT("Reliquary_Forecourt has no gear items"), bForecourtNoGear);
			TestTrue(TEXT("Reliquary_Colonnade contains StonewardHauberk"), bColonnadeHasStoneward);
			TestTrue(TEXT("Reliquary_Overlook contains StarweaverCharm"), bOverlookHasStarweaver);
		}

		GI->Shutdown();
	});
}

#endif
