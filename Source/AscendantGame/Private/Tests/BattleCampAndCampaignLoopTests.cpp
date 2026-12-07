#include "Battle/BattleDirector.h"
#include "Blueprint/WidgetTree.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Components/Overlay.h"
#include "Components/TextBlock.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/BattlePlayerController.h"
#include "Misc/AutomationTest.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattleOptionsModel.h"
#include "UI/BattleOptionsWidget.h"
#include "UI/BattleResultsWidget.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedCampWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create()
		{
			if (!GEngine)
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!GameInstance || !World)
			{
				return false;
			}
			World->bShouldSimulatePhysics = false;
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			Ctx.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
			World->SetGameMode(TravelURL);
			World->InitializeActorsForPlay(TravelURL);
			World->BeginPlay();
			return World->HasBegunPlay();
		}

		void Tick(float DeltaSeconds)
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}

		~FScopedCampWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				if (GameInstance)
				{
					GameInstance->Shutdown();
				}
				if (GEngine)
				{
					GEngine->DestroyWorldContext(World);
				}
				World->DestroyWorld(false);
				World = nullptr;
			}
		}
	};

	struct FScopedSaveSlotGuard
	{
		UAscendantCampaignSubsystem* Subsystem = nullptr;

		FScopedSaveSlotGuard(UAscendantCampaignSubsystem* InSubsystem, const TCHAR* InPrefix)
			: Subsystem(InSubsystem)
		{
			if (Subsystem)
			{
				Subsystem->SetSlotPrefixForTesting(InPrefix);
				CleanAll();
			}
		}

		void CleanAll() const
		{
			if (Subsystem)
			{
				for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
				{
					Subsystem->DeleteSlot(Slot);
				}
			}
		}

		~FScopedSaveSlotGuard()
		{
			CleanAll();
		}
	};
}

BEGIN_DEFINE_SPEC(FBattleCampModelSpec, "Ascendant.Game.UI.CampModel", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCampModelSpec)

void FBattleCampModelSpec::Define()
{
	It(TEXT("navigates all four Camp tabs equips chains triggers Rest launches encounters and dispatches Save Load"), [this]()
	{
		FHeroCampaignSpec Rhen;
		Rhen.HeroId = TEXT("Rhen");
		Rhen.BaseStats = { 420, 46, 18, 11 };
		Rhen.Chains = { { TEXT("EmberRush"), 1 }, { TEXT("TwinFang"), 2 } };
		const TArray<FHeroCampaignSpec> Heroes = { Rhen };
		const TArray<FBattleItemSpec> Catalog = { { TEXT("SunleafTonic"), EBattleItemEffect::HealHP, 180 } };
		const TArray<FEncounterCampaignSpec> Encounters = {
			{ TEXT("OuterSteps"), 1, {} },
			{ TEXT("ColonnadeWardens"), 2, {} }
		};

		FCampaignState State = FBattleProgression::MakeInitialState(Heroes, { { TEXT("SunleafTonic"), 2 } });
		State.Party[0].Level = 2;
		State.Party[0].CurrentHP = 200;
		State.ClearedEncounters.Add(TEXT("OuterSteps"));

		FBattleCampModel Camp;
		Camp.Open();
		TestEqual(TEXT("Opens on PartyChains tab"), Camp.GetActiveTab(), EBattleCampTab::PartyChains);

		// Sub-index 1 on Hero 0 -> TwinFang
		Camp.MoveSubOption(1, State, Heroes, Catalog, Encounters);
		const FBattleCampAction EquipAct = Camp.Confirm(State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("Confirm equips TwinFang"), EquipAct.Type, EBattleCampActionType::EquipChain);
		TestEqual(TEXT("EquipChain targets TwinFang"), EquipAct.TargetId, FName(TEXT("TwinFang")));

		// Switch to Armory -> Switch to PouchRest -> Row 0 = Rest at Camp
		Camp.SwitchTab(1);
		TestEqual(TEXT("Switched to Armory"), Camp.GetActiveTab(), EBattleCampTab::Armory);
		Camp.SwitchTab(1);
		TestEqual(TEXT("Switched to PouchRest"), Camp.GetActiveTab(), EBattleCampTab::PouchRest);
		const FBattleCampAction RestAct = Camp.Confirm(State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("Row 0 triggers RestAtCamp"), RestAct.Type, EBattleCampActionType::RestAtCamp);

		// Switch to Encounters -> Row 1 = unlocked ColonnadeWardens
		Camp.SwitchTab(1);
		TestEqual(TEXT("Switched to Encounters"), Camp.GetActiveTab(), EBattleCampTab::Encounters);
		Camp.MoveRow(1, State, Heroes, Catalog, Encounters);
		const FBattleCampAction LaunchAct = Camp.Confirm(State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("Confirm launches encounter 1"), LaunchAct.Type, EBattleCampActionType::LaunchEncounter);
		TestEqual(TEXT("Launch index is 1"), LaunchAct.PrimaryIndex, 1);

		// Switch to SaveLoad -> Row 0 Slot 0 Sub 0 = SaveSlot, Sub 1 = LoadSlot
		Camp.SwitchTab(1);
		TestEqual(TEXT("Switched to SaveLoad"), Camp.GetActiveTab(), EBattleCampTab::SaveLoad);
		TestEqual(TEXT("Sub 0 triggers SaveSlot"), Camp.Confirm(State, Heroes, Catalog, Encounters).Type, EBattleCampActionType::SaveSlot);
		Camp.MoveSubOption(1, State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("Sub 1 triggers LoadSlot"), Camp.Confirm(State, Heroes, Catalog, Encounters).Type, EBattleCampActionType::LoadSlot);
	});

	It(TEXT("rejects locked chains and locked encounters validates PouchRest items and supports NewCampaign and Back"), [this]()
	{
		FHeroCampaignSpec Rhen;
		Rhen.HeroId = TEXT("Rhen");
		Rhen.BaseStats = { 420, 46, 18, 11 };
		Rhen.Chains = { { TEXT("EmberRush"), 1 }, { TEXT("TwinFang"), 2 } };
		FHeroCampaignSpec Lyra;
		Lyra.HeroId = TEXT("Lyra");
		Lyra.BaseStats = { 360, 38, 16, 14 };
		Lyra.Chains = { { TEXT("GaleStep"), 1 } };
		const TArray<FHeroCampaignSpec> Heroes = { Rhen, Lyra };

		const TArray<FBattleItemSpec> Catalog = {
			{ TEXT("SunleafTonic"), EBattleItemEffect::HealHP, 180 },
			{ TEXT("DawnsparkBalm"), EBattleItemEffect::ReviveAlly, 50 },
			{ TEXT("SanctumMist"), EBattleItemEffect::PartyHealHP, 160 }
		};
		const TArray<FEncounterCampaignSpec> Encounters = {
			{ TEXT("OuterSteps"), 1, {} },
			{ TEXT("ColonnadeWardens"), 2, {} }
		};

		FCampaignState State = FBattleProgression::MakeInitialState(
			Heroes,
			{ { TEXT("SunleafTonic"), 1 }, { TEXT("DawnsparkBalm"), 1 }, { TEXT("SanctumMist"), 1 } });
		State.Party[1].CurrentHP = 150;

		FBattleCampModel Camp;
		Camp.Open();
		Camp.MoveSubOption(1, State, Heroes, Catalog, Encounters);
		TestEqual(
			TEXT("Locked Lv 2 chain returns None at Lv 1"),
			Camp.Confirm(State, Heroes, Catalog, Encounters).Type,
			EBattleCampActionType::None);

		// Wrap tab backward 0 -> 3 (SaveLoad)
		Camp.SwitchTab(-1);
		TestEqual(TEXT("SwitchTab -1 wraps to SaveLoad"), Camp.GetActiveTab(), EBattleCampTab::SaveLoad);
		Camp.MoveRow(3, State, Heroes, Catalog, Encounters);
		TestEqual(
			TEXT("Row 3 triggers StartNewCampaign"),
			Camp.Confirm(State, Heroes, Catalog, Encounters).Type,
			EBattleCampActionType::StartNewCampaign);

		// Move back to Encounters and verify locked encounter 1 returns None
		Camp.SwitchTab(-1);
		TestEqual(TEXT("Switched to Encounters"), Camp.GetActiveTab(), EBattleCampTab::Encounters);
		Camp.MoveRow(1, State, Heroes, Catalog, Encounters);
		TestEqual(
			TEXT("Locked encounter 1 returns None"),
			Camp.Confirm(State, Heroes, Catalog, Encounters).Type,
			EBattleCampActionType::None);

		// PouchRest item targeting and revive guard
		Camp.SwitchTab(-1);
		TestEqual(TEXT("Switched to PouchRest"), Camp.GetActiveTab(), EBattleCampTab::PouchRest);
		Camp.MoveRow(1, State, Heroes, Catalog, Encounters); // SunleafTonic
		TestEqual(
			TEXT("SunleafTonic invalid on full-HP hero 0"),
			Camp.Confirm(State, Heroes, Catalog, Encounters).Type,
			EBattleCampActionType::None);
		Camp.MoveSubOption(1, State, Heroes, Catalog, Encounters); // Hero 1 (injured)
		const FBattleCampAction HealAct = Camp.Confirm(State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("SunleafTonic valid on injured hero 1"), HealAct.Type, EBattleCampActionType::UseCampItem);
		TestEqual(TEXT("Heal slot is 0"), HealAct.PrimaryIndex, 0);
		TestEqual(TEXT("Heal target is hero 1"), HealAct.SecondaryIndex, 1);

		Camp.MoveRow(1, State, Heroes, Catalog, Encounters); // DawnsparkBalm (revive)
		TestEqual(
			TEXT("Revive item unusable in Camp"),
			Camp.Confirm(State, Heroes, Catalog, Encounters).Type,
			EBattleCampActionType::None);

		Camp.MoveRow(1, State, Heroes, Catalog, Encounters); // SanctumMist (PartyHealHP)
		const FBattleCampAction PartyHealAct = Camp.Confirm(State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("PartyHealHP usable in Camp"), PartyHealAct.Type, EBattleCampActionType::UseCampItem);
		TestEqual(TEXT("PartyHealHP slot is 2"), PartyHealAct.PrimaryIndex, 2);

		Camp.SetStatusMessage(FText::FromString(TEXT("Saved")));
		TestEqual(TEXT("StatusMessage stored"), Camp.GetStatusMessage().ToString(), FString(TEXT("Saved")));
		TestEqual(TEXT("Back returns CloseCamp"), Camp.Back().Type, EBattleCampActionType::CloseCamp);
	});

	It(TEXT("filters Armory sub-options by hero enforces single-copy In Use and validates Relic Unequip"), [this]()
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

		const TArray<FHeroCampaignSpec> Heroes = { Rhen, Iselle };
		const TArray<FBattleItemSpec> Catalog;
		const TArray<FEncounterCampaignSpec> Encounters = { { TEXT("OuterSteps"), 1, {} } };

		TArray<FBattleGearSpec> GearCatalog;
		FBattleGearSpec IronBlade;
		IronBlade.Id = TEXT("IronBroadblade");
		IronBlade.Slot = EBattleGearSlot::Weapon;
		IronBlade.RestrictedHeroId = TEXT("Rhen");
		GearCatalog.Add(IronBlade);

		FBattleGearSpec SunBlade;
		SunBlade.Id = TEXT("SunforgedBroadblade");
		SunBlade.Slot = EBattleGearSlot::Weapon;
		SunBlade.RestrictedHeroId = TEXT("Rhen");
		SunBlade.StatBonus = { 40, 14, 0, 0, 0 };
		GearCatalog.Add(SunBlade);

		FBattleGearSpec ZephyrFoil;
		ZephyrFoil.Id = TEXT("ZephyrFoil");
		ZephyrFoil.Slot = EBattleGearSlot::Weapon;
		ZephyrFoil.RestrictedHeroId = TEXT("Iselle");
		GearCatalog.Add(ZephyrFoil);

		FBattleGearSpec Wayfarer;
		Wayfarer.Id = TEXT("WayfarerBrigandine");
		Wayfarer.Slot = EBattleGearSlot::Armor;
		GearCatalog.Add(Wayfarer);

		FBattleGearSpec Vanguard;
		Vanguard.Id = TEXT("VanguardCrest");
		Vanguard.Slot = EBattleGearSlot::Relic;
		Vanguard.StatBonus = { 0, 0, 0, 2, 0 };
		Vanguard.SpiritGainBonus = 0.25f;
		GearCatalog.Add(Vanguard);

		FCampaignState State = FBattleProgression::MakeInitialState(
			Heroes,
			{},
			GearCatalog,
			{ { TEXT("SunforgedBroadblade"), 1 }, { TEXT("VanguardCrest"), 1 } });

		// Hero-restricted weapon filtering
		const TArray<FName> RhenWeapons = FBattleCampModel::BuildArmorySubOptions(0, State, Heroes, GearCatalog);
		TestEqual(TEXT("Rhen sees 2 own weapons"), RhenWeapons.Num(), 2);
		TestTrue(TEXT("Rhen sees IronBroadblade"), RhenWeapons.Contains(FName(TEXT("IronBroadblade"))));
		TestTrue(TEXT("Rhen sees SunforgedBroadblade"), RhenWeapons.Contains(FName(TEXT("SunforgedBroadblade"))));
		TestFalse(TEXT("Rhen does not see Iselle ZephyrFoil"), RhenWeapons.Contains(FName(TEXT("ZephyrFoil"))));

		const TArray<FName> IselleWeapons = FBattleCampModel::BuildArmorySubOptions(3, State, Heroes, GearCatalog);
		TestEqual(TEXT("Iselle sees 1 own weapon"), IselleWeapons.Num(), 1);
		TestTrue(TEXT("Iselle sees ZephyrFoil"), IselleWeapons.Contains(FName(TEXT("ZephyrFoil"))));
		TestFalse(TEXT("Iselle does not see SunforgedBroadblade"), IselleWeapons.Contains(FName(TEXT("SunforgedBroadblade"))));

		// Relic Unequip rejected when empty, allowed when occupied
		FBattleCampModel Camp;
		Camp.Open(EBattleCampTab::Armory);
		Camp.SelectRow(2, State, Heroes, Catalog, Encounters, GearCatalog); // Rhen Relic
		TestEqual(
			TEXT("Relic Unequip rejected when slot already empty"),
			Camp.Confirm(State, Heroes, Catalog, Encounters, GearCatalog).Type,
			EBattleCampActionType::None);

		Camp.MoveSubOption(1, State, Heroes, Catalog, Encounters, GearCatalog); // VanguardCrest
		const FBattleCampAction EquipRelicAct = Camp.Confirm(State, Heroes, Catalog, Encounters, GearCatalog);
		TestEqual(TEXT("Rhen can equip VanguardCrest"), EquipRelicAct.Type, EBattleCampActionType::EquipGear);
		TestEqual(TEXT("EquipRelic targets Hero 0"), EquipRelicAct.PrimaryIndex, 0);
		TestEqual(TEXT("EquipRelic targets Relic slot"), EquipRelicAct.SecondaryIndex, static_cast<int32>(EBattleGearSlot::Relic));
		TestEqual(TEXT("EquipRelic targets VanguardCrest"), EquipRelicAct.TargetId, FName(TEXT("VanguardCrest")));

		TestTrue(TEXT("Equip VanguardCrest on Rhen"), FBattleProgression::EquipGear(State, Heroes, GearCatalog, 0, EBattleGearSlot::Relic, TEXT("VanguardCrest")));

		// Now Sub 0 (Unequip) on Rhen Relic succeeds
		Camp.SelectSubOption(0, State, Heroes, Catalog, GearCatalog);
		const FBattleCampAction UnequipRelicAct = Camp.Confirm(State, Heroes, Catalog, Encounters, GearCatalog);
		TestEqual(TEXT("Relic Unequip allowed when occupied"), UnequipRelicAct.Type, EBattleCampActionType::EquipGear);
		TestEqual(TEXT("Unequip targets Hero 0"), UnequipRelicAct.PrimaryIndex, 0);
		TestEqual(TEXT("Unequip targets Relic slot"), UnequipRelicAct.SecondaryIndex, static_cast<int32>(EBattleGearSlot::Relic));
		TestTrue(TEXT("Unequip TargetId is None"), UnequipRelicAct.TargetId.IsNone());

		// Single-copy In Use rejection on Iselle Relic row (Row 5)
		Camp.SelectRow(5, State, Heroes, Catalog, Encounters, GearCatalog);
		const TArray<FName> IselleRelics = FBattleCampModel::BuildArmorySubOptions(5, State, Heroes, GearCatalog);
		TestEqual(TEXT("Iselle Relic options include Unequip and VanguardCrest"), IselleRelics.Num(), 2);
		Camp.SelectSubOption(1, State, Heroes, Catalog, GearCatalog);
		TestEqual(
			TEXT("Single-copy VanguardCrest In Use rejected for Iselle"),
			Camp.Confirm(State, Heroes, Catalog, Encounters, GearCatalog).Type,
			EBattleCampActionType::None);
	});
}

BEGIN_DEFINE_SPEC(FBattleCampaignLoopSpec, "Ascendant.Game.Battle.CampaignLoop", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCampaignLoopSpec)

void FBattleCampaignLoopSpec::Define()
{
	It(TEXT("completes Prologue levels to Lv 2 equips Lv 2 Chain Strike saves loads and launches Encounter 2"), [this]()
	{
		FScopedCampWorld TestWorld;
		if (!TestTrue(TEXT("Created camp world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc1 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 17);
		Enc1->Enemies[0]->MaxHP = 40;
		Enc1->Enemies[0]->XPReward = 200;

		UChainStrikeDefinition* Chain2 = NewObject<UChainStrikeDefinition>(GetTransientPackage());
		Chain2->ChainId = TEXT("TwinFang_Loop");
		Chain2->DisplayName = FText::FromString(TEXT("Twin Fang"));
		FBeatSpec B1; B1.TargetTime = 0.70; B1.PerfectWindow = 0.05; B1.GoodWindow = 0.11; B1.DamageMultiplier = 1.2f; B1.SpiritGain = 20;
		Chain2->Beats = { B1 };
		Enc1->Party[0]->ChainStrikes.Add(Chain2);

		UBattleEncounterDefinition* Enc2 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 29);
		Enc2->Party = Enc1->Party;
		Enc2->Enemies[0]->MaxHP = 500;
		Enc2->Enemies[0]->XPReward = 320;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc1->Party[0], { Enc1->Party[0]->ChainStrikes[0], Chain2 }, { 1, 2 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc1, { Tonic }, { 2 });
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc2, {}, {});

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		FScopedSaveSlotGuard SlotGuard(Sub, TEXT("AscendantTest_Loop3A_"));
		Sub->InitializeWithDefinition(Campaign);

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 20.0;
		Director->Encounter = Enc1;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		Director->ApplyAccessibility(0.0f, false, true);

		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		for (int32 Step = 0; Step < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}

		TestEqual(TEXT("Battle finished in Victory"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		TestTrue(TEXT("Director recorded campaign Victory summary"), Director->HasCampaignVictorySummary());
		TestEqual(TEXT("Hero reached Lv 2"), Sub->GetState().Party[0].Level, 2);
		TestTrue(TEXT("Pouch gained dropped Tonics to 4"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory) == 4);

		TestTrue(TEXT("Equip Lv 2 TwinFang_Loop"), Sub->EquipHeroChainStrike(0, TEXT("TwinFang_Loop")));
		TestTrue(TEXT("Save to slot 0"), Sub->SaveToSlot(0));
		Sub->StartNewCampaign();
		TestEqual(TEXT("Reset to Lv 1"), Sub->GetState().Party[0].Level, 1);
		TestTrue(TEXT("Reload slot 0"), Sub->LoadFromSlot(0));
		TestEqual(TEXT("Restored Lv 2"), Sub->GetState().Party[0].Level, 2);

		TestTrue(TEXT("Launch Encounter 2 (ColonnadeWardens)"), Director->LaunchCampaignEncounter(1));
		TestEqual(TEXT("Active combatant uses TwinFang_Loop"), Director->GetSimulation().GetCombatant(0).Setup.ChainStrike.Id, FName(TEXT("TwinFang_Loop")));
	});

	It(TEXT("renders rich Victory and Defeat results and 4-tab Camp widget headlessly with click forwarding"), [this]()
	{
		FScopedCampWorld TestWorld;
		if (!TestTrue(TEXT("Created camp world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc1 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 17);
		UChainStrikeDefinition* Chain2 = NewObject<UChainStrikeDefinition>(GetTransientPackage());
		Chain2->ChainId = TEXT("TwinFang_UI");
		Chain2->DisplayName = FText::FromString(TEXT("Twin Fang"));
		FBeatSpec B1; B1.TargetTime = 0.70;
		Chain2->Beats = { B1 };
		Enc1->Party[0]->ChainStrikes.Add(Chain2);

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc1->Party[0], { Enc1->Party[0]->ChainStrikes[0], Chain2 }, { 1, 2 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc1, { Tonic }, { 2 });
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc1, {}, {});

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		FScopedSaveSlotGuard SlotGuard(Sub, TEXT("AscendantTest_UI3A_"));
		Sub->InitializeWithDefinition(Campaign);

		UBattleResultsWidget* Results = CreateWidget<UBattleResultsWidget>(TestWorld.World, UBattleResultsWidget::StaticClass());
		UBattleCampWidget* CampWidget = CreateWidget<UBattleCampWidget>(TestWorld.World, UBattleCampWidget::StaticClass());
		if (!TestNotNull(TEXT("Results widget created"), Results) || !TestNotNull(TEXT("Camp widget created"), CampWidget))
		{
			return;
		}

		FVictorySummary Summary;
		Summary.EarnedXP = 200;
		Summary.OverflowItemCount = 1;
		Summary.GrantedDrops.Add(FGrantedItemDrop{ TEXT("SunleafTonic"), 2 });
		FHeroVictoryDelta Delta;
		Delta.HeroId = Enc1->Party[0]->CombatantId;
		Delta.OldLevel = 1;
		Delta.NewLevel = 2;
		Delta.OldStats = { 300, 40, 15, 12 };
		Delta.NewStats = { 324, 43, 16, 12 };
		Delta.UsedChainId = Enc1->Party[0]->ChainStrikes[0]->ChainId;
		Delta.OldMasteryRank = 1;
		Delta.NewMasteryRank = 2;
		Delta.UnlockedChains.Add(TEXT("TwinFang_UI"));
		Summary.HeroDeltas.Add(Delta);

		Results->ShowCampaignVictory(Summary, Campaign, true, 0);
		bool bSawLevelStatGains = false;
		Results->WidgetTree->ForEachWidget([&bSawLevelStatGains](UWidget* Widget)
		{
			if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
			{
				const FString Str = Text->GetText().ToString();
				if (Str.Contains(TEXT("Lv 1 -> Lv 2")) && Str.Contains(TEXT("+24 HP")))
				{
					bSawLevelStatGains = true;
				}
			}
		});
		TestTrue(TEXT("Campaign Victory renders level-up stat gains"), bSawLevelStatGains);
		TestEqual(TEXT("Campaign Victory starts at Next Encounter 0"), Results->GetSelectedActionIndex(), 0);
		Results->MoveSelection(1);
		TestEqual(TEXT("MoveSelection moves to Camp and Party 1"), Results->GetSelectedActionIndex(), 1);
		Results->MoveSelection(1);
		TestEqual(TEXT("MoveSelection moves to Replay 2"), Results->GetSelectedActionIndex(), 2);
		Results->MoveSelection(1);
		TestEqual(TEXT("MoveSelection wraps back to 0"), Results->GetSelectedActionIndex(), 0);

		Results->ShowCampaignVictory(Summary, Campaign, false, 0);
		TestEqual(TEXT("No next encounter auto-selects Camp and Party 1"), Results->GetSelectedActionIndex(), 1);
		Results->MoveSelection(1);
		TestEqual(TEXT("Skips disabled Next Encounter to Replay 2"), Results->GetSelectedActionIndex(), 2);
		Results->MoveSelection(1);
		TestEqual(TEXT("Wraps back to Camp and Party 1"), Results->GetSelectedActionIndex(), 1);

		Results->ShowCampaignDefeat(0);
		TestEqual(TEXT("Campaign Defeat starts at Retry 0"), Results->GetSelectedActionIndex(), 0);
		Results->MoveSelection(1);
		TestEqual(TEXT("Campaign Defeat moves to Camp and Party 1"), Results->GetSelectedActionIndex(), 1);
		Results->MoveSelection(1);
		TestEqual(TEXT("Campaign Defeat wraps to Retry 0"), Results->GetSelectedActionIndex(), 0);

		// Render all 5 Camp tabs
		FBattleCampModel CampModel;
		CampModel.Open();
		for (int32 TabIdx = 0; TabIdx < FBattleCampModel::NumTabs; ++TabIdx)
		{
			CampWidget->ShowCamp(CampModel, *Sub);
			CampModel.SwitchTab(1);
		}
		int32 ClickedTab = INDEX_NONE;
		CampWidget->OnTabClicked.AddLambda([&ClickedTab](int32 Index) { ClickedTab = Index; });
		CampWidget->WidgetTree->ForEachWidget([](UWidget* Widget)
		{
			if (UBattleClickButton* Btn = Cast<UBattleClickButton>(Widget))
			{
				if (Btn->GetName().Contains(TEXT("CampTabButton_2")))
				{
					Btn->OnClicked.Broadcast();
				}
			}
		});
		TestEqual(TEXT("Clicking tab button 2 broadcasts OnTabClicked 2"), ClickedTab, 2);
	});

	It(TEXT("routes RetreatToCamp without mutating pre-battle state item commands and multi-button Results in ABattlePlayerController"), [this]()
	{
		FScopedCampWorld TestWorld;
		if (!TestTrue(TEXT("Created camp world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc1 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 17);
		Enc1->Party[0]->MaxHP = 420;
		Enc1->Enemies[0]->MaxHP = 40;
		Enc1->Enemies[0]->XPReward = 200;

		UChainStrikeDefinition* Chain2 = NewObject<UChainStrikeDefinition>(GetTransientPackage());
		Chain2->ChainId = TEXT("TwinFang_Ctrl");
		Chain2->DisplayName = FText::FromString(TEXT("Twin Fang"));
		FBeatSpec B1; B1.TargetTime = 0.70; B1.PerfectWindow = 0.05; B1.GoodWindow = 0.11; B1.DamageMultiplier = 1.2f; B1.SpiritGain = 20;
		Chain2->Beats = { B1 };
		Enc1->Party[0]->ChainStrikes.Add(Chain2);

		UBattleEncounterDefinition* Enc2 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 29);
		Enc2->Party = Enc1->Party;
		Enc2->Enemies[0]->MaxHP = 500;
		Enc2->Enemies[0]->XPReward = 320;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc1->Party[0], { Enc1->Party[0]->ChainStrikes[0], Chain2 }, { 1, 2 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc1, { Tonic }, { 2 });
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc2, {}, {});

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		FScopedSaveSlotGuard SlotGuard(Sub, TEXT("AscendantTest_Ctrl3A_"));
		Sub->InitializeWithDefinition(Campaign);
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 180;

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 30.0;
		Director->Encounter = Enc1;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Director in AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("PC spawned"), PC) || !TestNotNull(TEXT("HUD created"), PC->GetHUDWidget()))
		{
			return;
		}
		UBattleHUDWidget* Hud = PC->GetHUDWidget();
		TestNotNull(TEXT("CampWidget hosted in HUD"), Hud->GetCampWidget());

		// 1) Open Options mid-battle -> navigate to RetreatToCamp -> Confirm -> opens Camp without mutating pre-battle state
		PC->OnOptions();
		TestTrue(TEXT("CanRetreatToCamp enabled mid-battle"), PC->GetOptionsModel().CanRetreatToCamp());
		PC->OnNavigate(0, 8);
		TestEqual(TEXT("Selected RetreatToCamp"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::RetreatToCamp);
		PC->HandleConfirm();
		TestEqual(TEXT("CampWidget visible after RetreatToCamp"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		TestEqual(TEXT("Pre-battle HP unmutated"), Sub->GetState().Party[0].CurrentHP, 180);
		TestEqual(TEXT("Pre-battle pouch unmutated"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory), 2);

		// Press Back from Camp mid-battle -> returns cleanly to AwaitingCommand with CommandMenu visible
		PC->HandleBack();
		TestEqual(TEXT("CampWidget collapsed after Back"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual(TEXT("Battle still AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestEqual(TEXT("CommandMenu restored"), Hud->GetCommandMenu()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

		// 2) Use SunleafTonic via Controller MenuModel (ChooseCommand -> Item -> ChooseItem -> ChooseAllyTarget -> SubmitItemCommand)
		PC->OnNavigate(0, 2); // Item
		PC->HandleConfirm();   // ChooseItem
		TestEqual(TEXT("Menu entered ChooseItem"), PC->GetMenuModel().GetStep(), EBattleMenuStep::ChooseItem);
		bool bSawLocalizedItemLabel = false;
		if (Hud->GetCommandMenu() && Hud->GetCommandMenu()->WidgetTree)
		{
			Hud->GetCommandMenu()->WidgetTree->ForEachWidget([&bSawLocalizedItemLabel](UWidget* Widget)
			{
				if (const UTextBlock* Label = Cast<UTextBlock>(Widget))
				{
					if (Label->GetText().ToString().Contains(TEXT("Sunleaf Tonic")))
					{
						bSawLocalizedItemLabel = true;
					}
				}
			});
		}
		TestTrue(TEXT("ChooseItem renders localized item display name via GetItemDisplayName"), bSawLocalizedItemLabel);
		PC->HandleConfirm();   // ChooseAllyTarget
		TestEqual(TEXT("Menu entered ChooseAllyTarget"), PC->GetMenuModel().GetStep(), EBattleMenuStep::ChooseAllyTarget);
		PC->HandleConfirm();   // Uses SunleafTonic on Hero 0 (180 -> 360)
		for (int32 Step = 0; Step < 25 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.05;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Hero 0 healed to 360 via controller Item flow"), Director->GetSimulation().GetCombatant(0).HP, 360);

		// 3) Win battle -> Campaign Victory Results -> navigate to Camp & Party -> equip Lv 2 Chain -> launch Encounter 2
		Director->ApplyAccessibility(0.0f, false, true);
		PC->HandleConfirm(); // ChooseTarget
		PC->HandleConfirm(); // Submit Attack
		for (int32 Step = 0; Step < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Battle reached Finished"), Director->GetFlowState(), EBattleFlowState::Finished);
		TestEqual(TEXT("Results defaults to Next Encounter 0"), Hud->GetResultsWidget()->GetSelectedActionIndex(), 0);

		PC->OnNavigate(1, 0); // Select Camp & Party (1)
		TestEqual(TEXT("Results moved to Camp and Party 1"), Hud->GetResultsWidget()->GetSelectedActionIndex(), 1);
		PC->HandleConfirm();    // Open Camp from Results
		TestEqual(TEXT("Camp opened from Victory Results"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

		// Equip Lv 2 TwinFang_Ctrl in PartyChains, save to slot 0, switch to Encounters, launch Encounter 2
		PC->OnNavigate(1, 0);
		PC->HandleConfirm();
		TestEqual(TEXT("TwinFang_Ctrl equipped via controller Camp confirm"), Sub->GetState().Party[0].EquippedChainId, FName(TEXT("TwinFang_Ctrl")));

		PC->SwitchCampTab(4); // SaveLoad
		PC->HandleConfirm();  // Save slot 0
		TestTrue(TEXT("Slot 0 saved from controller Camp"), Sub->GetSlotSummary(0).bOccupied);

		PC->SwitchCampTab(-1); // Encounters
		PC->OnNavigate(0, 1);  // Encounter 1 (ColonnadeWardens)
		PC->HandleConfirm();   // LaunchCampaignEncounter(1)
		TestEqual(TEXT("Camp collapsed after launching Encounter 2"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		TestTrue(TEXT("Director switched to Enc2"), Director->Encounter == Enc2);
		TestEqual(TEXT("Combatant 0 uses TwinFang_Ctrl"), Director->GetSimulation().GetCombatant(0).Setup.ChainStrike.Id, FName(TEXT("TwinFang_Ctrl")));
	});

	It(TEXT("handles Campaign Defeat Camp Rest UseCampItem NewCampaign clicks and Revived HUD popup"), [this]()
	{
		FScopedCampWorld TestWorld;
		if (!TestTrue(TEXT("Created camp world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc1 = AscendantTestFixtures::MakeTransientEncounter(2, 1, 19);
		Enc1->Party[0]->MaxHP = 50;
		Enc1->Party[0]->Speed = 35;
		Enc1->Party[1]->MaxHP = 50;
		Enc1->Party[1]->Speed = 30;
		Enc1->Enemies[0]->MaxHP = 900;
		Enc1->Enemies[0]->Attack = 300;
		Enc1->Enemies[0]->Speed = 40;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UBattleItemDefinition* Balm = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Balm->ItemId = TEXT("DawnsparkBalm");
		Balm->DisplayName = FText::FromString(TEXT("Dawnspark Balm"));
		Balm->Effect = EBattleConsumableEffect::ReviveAlly;
		Balm->Potency = 50;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddItem(Balm);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddStartingItem(Balm, 1);
		Campaign->AddHeroEntry(Enc1->Party[0], { Enc1->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc1->Party[1], { Enc1->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc1, {}, {});

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		FScopedSaveSlotGuard SlotGuard(Sub, TEXT("AscendantTest_Defeat3A_"));
		Sub->InitializeWithDefinition(Campaign);

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 40.0;
		bool bSawRevivedEvent = false;
		const FDelegateHandle ReviveEvtHandle = Director->OnPresentEvent.AddLambda([&bSawRevivedEvent](const FBattleEvent& Event, bool bLive)
		{
			(void)bLive;
			if (Event.Type == EBattleEventType::Revived)
			{
				bSawRevivedEvent = true;
			}
		});
		Director->Encounter = Enc1;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("PC spawned"), PC) || !TestNotNull(TEXT("HUD valid"), PC->GetHUDWidget()))
		{
			Director->OnPresentEvent.Remove(ReviveEvtHandle);
			return;
		}
		UBattleHUDWidget* Hud = PC->GetHUDWidget();

		// Let enemy knock out one hero, then use Balm via SubmitItemCommand so HUD receives Revived popup event
		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Director entered AwaitingCommand after opening enemy hit"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		bool bReviveExercised = false;
		const int32 BalmSlot = Director->GetSimulation().GetInventory().IndexOfByPredicate(
			[](const FBattleInventorySlot& Slot) { return Slot.ItemId == TEXT("DawnsparkBalm"); });
		if (TestTrue(TEXT("DawnsparkBalm slot found"), BalmSlot != INDEX_NONE))
		{
			const int32 FallenHero = !Director->GetSimulation().GetCombatant(0).IsAlive()
				? 0
				: (!Director->GetSimulation().GetCombatant(1).IsAlive() ? 1 : INDEX_NONE);
			if (TestTrue(TEXT("One party hero KO'd before DawnsparkBalm"), FallenHero != INDEX_NONE))
			{
				TestEqual(TEXT("Revived fallen hero with HUD bound"), Director->SubmitItemCommand(BalmSlot, FallenHero), ECommandResult::Ok);
				bReviveExercised = true;
			}
		}
		TestTrue(TEXT("DawnsparkBalm revive branch exercised"), bReviveExercised);

		// Defend until Defeat
		for (int32 Guard = 0; Guard < 20 && Director->GetFlowState() != EBattleFlowState::Finished; ++Guard)
		{
			if (Director->GetFlowState() == EBattleFlowState::AwaitingCommand)
			{
				PC->HandleMenuIndexClicked(1); // Defend
			}
			for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
			{
				FakeNow += 0.05;
				TestWorld.Tick(0.033f);
			}
		}

		TestTrue(TEXT("Revived event observed on HUD presentation stream"), bSawRevivedEvent);
		TestEqual(TEXT("Battle finished in Defeat"), Director->GetSimulation().GetPhase(), EBattlePhase::Defeat);
		TestEqual(TEXT("Results visible on Defeat"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		TestEqual(TEXT("Defeat defaults to Retry 0"), Hud->GetResultsWidget()->GetSelectedActionIndex(), 0);

		// Click Camp & Party (button 1)
		Hud->GetResultsWidget()->OnIndexClicked.Broadcast(1);
		TestEqual(TEXT("Camp opened from Defeat Results"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

		// Mutate HP to test UseCampItem and RestAtCamp via Camp widget click paths
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 10;
		Hud->GetCampWidget()->OnTabClicked.Broadcast(2); // PouchRest
		TestEqual(TEXT("Switched to PouchRest via click"), PC->GetCampModel().GetActiveTab(), EBattleCampTab::PouchRest);
		Hud->GetCampWidget()->OnRowClicked.Broadcast(1); // Select SunleafTonic
		Hud->GetCampWidget()->OnSubActionClicked.Broadcast(0); // Use on Hero 0 (10 -> 50)
		TestEqual(TEXT("UseCampItem healed Hero 0 to full"), Sub->GetState().Party[0].CurrentHP, 50);
		TestEqual(TEXT("SunleafTonic stack decremented to 1"), Sub->GetState().Inventory[0].Quantity, 1);

		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 12;
		Hud->GetCampWidget()->OnRowClicked.Broadcast(0); // Click Rest at Camp (SubCount == 0 -> immediate RestAtCamp)
		TestEqual(TEXT("RestAtCamp restored Hero 0 HP to max"), Sub->GetState().Party[0].CurrentHP, 50);

		// Click Close button after non-replacing Camp heal/rest -> returns to Defeat Results -> click Retry -> battle restarts
		Hud->GetCampWidget()->OnCloseClicked.Broadcast();
		TestEqual(TEXT("Camp closed on Close button"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual(TEXT("Returned to Defeat Results"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

		Hud->GetResultsWidget()->OnIndexClicked.Broadcast(0); // Retry
		TestNotEqual(TEXT("Retry restarted battle"), Director->GetFlowState(), EBattleFlowState::Finished);
		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}

		// SaveLoad tab via RetreatToCamp -> Save slot 0 -> New Campaign -> Load slot 0 -> Close relaunches loaded state
		PC->OnOptions();
		PC->OnNavigate(0, 8);
		PC->HandleConfirm();
		TestEqual(TEXT("Camp reopened via RetreatToCamp"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

		Hud->GetCampWidget()->OnTabClicked.Broadcast(4); // SaveLoad
		Hud->GetCampWidget()->OnSubActionClicked.Broadcast(0); // Save slot 0
		TestTrue(TEXT("Slot 0 saved"), Sub->GetSlotSummary(0).bOccupied);

		Hud->GetCampWidget()->OnRowClicked.Broadcast(3); // New Campaign
		TestEqual(TEXT("StartNewCampaign reset Tonics to 2"), Sub->GetState().Inventory[0].Quantity, 2);

		Hud->GetCampWidget()->OnRowClicked.Broadcast(0); // Select Slot 0
		Hud->GetCampWidget()->OnSubActionClicked.Broadcast(1); // Load Slot 0
		TestEqual(TEXT("LoadSlot restored Tonics to 1"), Sub->GetState().Inventory[0].Quantity, 1);

		Hud->GetCampWidget()->OnCloseClicked.Broadcast();
		TestEqual(TEXT("Camp closed after LoadSlot"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual(TEXT("Stale Results not shown after LoadSlot close"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		TestNotEqual(TEXT("Close after LoadSlot relaunched encounter"), Director->GetFlowState(), EBattleFlowState::Finished);
		if (TestTrue(TEXT("Relaunched battle has inventory"), !Director->GetSimulation().GetInventory().IsEmpty()))
		{
			TestEqual(TEXT("Relaunched battle uses loaded 1-Tonic pouch"), Director->GetSimulation().GetInventory()[0].Quantity, 1);
		}

		Director->OnPresentEvent.Remove(ReviveEvtHandle);
	});

	It(TEXT("relaunches battle on Camp close after mid-battle mutation or load and hides Next Encounter when locked"), [this]()
	{
		FScopedCampWorld TestWorld;
		if (!TestTrue(TEXT("Created camp world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc1 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 17);
		Enc1->Party[0]->MaxHP = 420;
		Enc1->Enemies[0]->MaxHP = 40;
		Enc1->Enemies[0]->XPReward = 200;

		UBattleEncounterDefinition* Enc2 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 29);
		Enc2->Party = Enc1->Party;
		Enc2->Enemies[0]->MaxHP = 500;
		Enc2->Enemies[0]->XPReward = 320;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc1->Party[0], { Enc1->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc1, { Tonic }, { 1 });
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc2, {}, {});

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		FScopedSaveSlotGuard SlotGuard(Sub, TEXT("AscendantTest_Relaunch3A_"));
		Sub->InitializeWithDefinition(Campaign);
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 180;

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 50.0;
		Director->Encounter = Enc1;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		auto TickUntilAwaiting = [&]()
		{
			for (int32 Step = 0; Step < 25 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
			{
				FakeNow += 0.033;
				TestWorld.Tick(0.033f);
			}
		};
		TickUntilAwaiting();

		ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("PC spawned"), PC) || !TestNotNull(TEXT("HUD created"), PC->GetHUDWidget()))
		{
			return;
		}
		UBattleHUDWidget* Hud = PC->GetHUDWidget();
		TestEqual(TEXT("Initial battle starts hero at 180 HP"), Director->GetSimulation().GetCombatant(0).HP, 180);

		// 1) Mid-battle RetreatToCamp -> RestAtCamp -> Back relaunches battle at full 420 HP
		PC->OnOptions();
		PC->OnNavigate(0, 8);
		PC->HandleConfirm();
		TestEqual(TEXT("Camp visible after RetreatToCamp"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		PC->SwitchCampTab(2); // PouchRest (Row 0 = Rest at Camp)
		PC->HandleConfirm();  // RestAtCamp -> 420 HP
		TestEqual(TEXT("Camp Rest healed subsystem state to 420 HP"), Sub->GetState().Party[0].CurrentHP, 420);

		PC->HandleBack();
		TestEqual(TEXT("Camp collapsed after Back"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		TickUntilAwaiting();
		TestEqual(TEXT("Battle restarted in AwaitingCommand after mid-battle Camp Rest"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestEqual(TEXT("Relaunched battle uses updated 420 HP"), Director->GetSimulation().GetCombatant(0).HP, 420);

		// 2) Mid-battle RetreatToCamp -> LoadSlot -> Back relaunches battle with loaded 250 HP
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 250;
		TestTrue(TEXT("Saved 250 HP state to slot 0"), Sub->SaveToSlot(0));
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 420;

		PC->OnOptions();
		PC->OnNavigate(0, 8);
		PC->HandleConfirm();
		PC->SwitchCampTab(4); // SaveLoad
		PC->OnNavigate(1, 0); // Sub 1 = Load
		PC->HandleConfirm();  // Load slot 0 (250 HP)
		TestEqual(TEXT("Loaded 250 HP into subsystem"), Sub->GetState().Party[0].CurrentHP, 250);

		PC->HandleBack();
		TickUntilAwaiting();
		TestEqual(TEXT("Battle restarted in AwaitingCommand after mid-battle LoadSlot"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestEqual(TEXT("Relaunched battle uses loaded 250 HP"), Director->GetSimulation().GetCombatant(0).HP, 250);

		// 3) bHasNext is false when ActiveIdx + 1 is locked, and closing Camp after StartNewCampaign from Victory Results relaunches instead of returning to stale Results
		Director->ApplyAccessibility(0.0f, false, true);
		PC->HandleConfirm(); // ChooseTarget
		PC->HandleConfirm(); // Attack
		for (int32 Step = 0; Step < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Battle reached Victory"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		TestEqual(TEXT("Unlocked Next Encounter defaults selection to 0"), Hud->GetResultsWidget()->GetSelectedActionIndex(), 0);

		// Simulate ActiveIdx + 1 still locked and refresh Results via Options open/close
		Sub->GetMutableStateForTesting().ClearedEncounters.Reset();
		PC->OnOptions();
		PC->HandleBack();
		TestEqual(TEXT("Locked Next Encounter defaults selection to Camp and Party 1"), Hud->GetResultsWidget()->GetSelectedActionIndex(), 1);
		Hud->GetResultsWidget()->MoveSelection(1);
		TestEqual(TEXT("Locked Next Encounter skips button 0 to Replay 2"), Hud->GetResultsWidget()->GetSelectedActionIndex(), 2);
		Hud->GetResultsWidget()->MoveSelection(1);
		TestEqual(TEXT("Locked Next Encounter wraps back to Camp and Party 1"), Hud->GetResultsWidget()->GetSelectedActionIndex(), 1);

		// Open Camp from Victory Results -> New Campaign -> Back -> relaunches cleanly instead of returning to stale Results
		Hud->GetResultsWidget()->OnIndexClicked.Broadcast(1);
		TestEqual(TEXT("Camp opened from Results"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		Hud->GetCampWidget()->OnTabClicked.Broadcast(4); // SaveLoad
		Hud->GetCampWidget()->OnRowClicked.Broadcast(3); // New Campaign
		PC->HandleBack();
		TestEqual(TEXT("Camp collapsed after New Campaign close"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual(TEXT("Stale Victory Results not restored after New Campaign"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		TickUntilAwaiting();
		TestEqual(TEXT("Relaunched fresh Lv 1 campaign battle after New Campaign"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestEqual(TEXT("Fresh campaign hero starts at Lv 1 full HP 420"), Director->GetSimulation().GetCombatant(0).HP, 420);
	});

	It(TEXT("equips and unequips gear via mid-battle Camp Armory renders Equipped and In Use badges and relaunches with updated stats"), [this]()
	{
		FScopedCampWorld TestWorld;
		if (!TestTrue(TEXT("Created camp world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc1 = AscendantTestFixtures::MakeTransientEncounter(2, 1, 23);
		Enc1->Party[0]->CombatantId = TEXT("Rhen");
		Enc1->Party[0]->DisplayName = FText::FromString(TEXT("Rhen"));
		Enc1->Party[0]->MaxHP = 420;
		Enc1->Party[0]->MaxMP = 60;
		Enc1->Party[0]->Attack = 46;
		Enc1->Party[0]->Defense = 18;
		Enc1->Party[0]->Speed = 11;

		Enc1->Party[1]->CombatantId = TEXT("Iselle");
		Enc1->Party[1]->DisplayName = FText::FromString(TEXT("Iselle"));
		Enc1->Party[1]->MaxHP = 330;
		Enc1->Party[1]->MaxMP = 80;
		Enc1->Party[1]->Speed = 15;

		Enc1->Enemies[0]->MaxHP = 500;
		Enc1->Enemies[0]->Speed = 5;

		auto MakeGear = [](FName Id, const TCHAR* Name, EBattleGearSlotType Slot, FName HeroId) -> UBattleGearDefinition*
		{
			UBattleGearDefinition* G = NewObject<UBattleGearDefinition>(GetTransientPackage());
			G->GearId = Id;
			G->DisplayName = FText::FromString(Name);
			G->Description = FText::FromString(Name);
			G->Slot = Slot;
			G->RestrictedHeroId = HeroId;
			return G;
		};

		UBattleGearDefinition* IronBlade = MakeGear(TEXT("IronBroadblade"), TEXT("Iron Broadblade"), EBattleGearSlotType::Weapon, TEXT("Rhen"));
		UBattleGearDefinition* SunBlade = MakeGear(TEXT("SunforgedBroadblade"), TEXT("Sunforged Broadblade"), EBattleGearSlotType::Weapon, TEXT("Rhen"));
		SunBlade->BonusMaxHP = 40;
		SunBlade->BonusAttack = 14;
		UBattleGearDefinition* ZephyrFoil = MakeGear(TEXT("ZephyrFoil"), TEXT("Zephyr Foil"), EBattleGearSlotType::Weapon, TEXT("Iselle"));
		UBattleGearDefinition* Wayfarer = MakeGear(TEXT("WayfarerBrigandine"), TEXT("Wayfarer Brigandine"), EBattleGearSlotType::Armor, NAME_None);
		UBattleGearDefinition* Vanguard = MakeGear(TEXT("VanguardCrest"), TEXT("Vanguard Crest"), EBattleGearSlotType::Relic, NAME_None);
		Vanguard->BonusSpeed = 2;
		Vanguard->SpiritGainBonus = 0.25f;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		for (UBattleGearDefinition* G : { IronBlade, SunBlade, ZephyrFoil, Wayfarer, Vanguard })
		{
			Campaign->AddGear(G);
		}
		Campaign->AddStartingGear(SunBlade, 1);
		Campaign->AddStartingGear(Vanguard, 1);
		Campaign->AddHeroEntry(Enc1->Party[0], { Enc1->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc1->Party[1], { Enc1->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->SetHeroStarterGear(0, IronBlade, Wayfarer, nullptr);
		Campaign->SetHeroStarterGear(1, ZephyrFoil, Wayfarer, nullptr);
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc1, {}, {});

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		FScopedSaveSlotGuard SlotGuard(Sub, TEXT("AscendantTest_ArmoryMidBattle_"));
		Sub->InitializeWithDefinition(Campaign);

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 60.0;
		Director->Encounter = Enc1;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		auto TickUntilAwaiting = [&]()
		{
			for (int32 Step = 0; Step < 25 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
			{
				FakeNow += 0.033;
				TestWorld.Tick(0.033f);
			}
		};
		TickUntilAwaiting();

		ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("PC spawned"), PC)
			|| !TestNotNull(TEXT("HUD created"), PC->GetHUDWidget())
			|| !TestNotNull(TEXT("CampWidget created"), PC->GetHUDWidget()->GetCampWidget()))
		{
			return;
		}
		UBattleCampWidget* CampWdg = PC->GetHUDWidget()->GetCampWidget();

		TestEqual(TEXT("Initial Rhen MaxHP is 420"), Director->GetSimulation().GetCombatant(0).Setup.Stats.MaxHP, 420);
		TestEqual(TEXT("Initial Rhen Attack is 46"), Director->GetSimulation().GetCombatant(0).Setup.Stats.Attack, 46);
		TestEqual(TEXT("Initial Rhen Speed is 11"), Director->GetSimulation().GetCombatant(0).Setup.Stats.Speed, 11);

		// Open Camp mid-battle -> Armory tab
		PC->OnOptions();
		PC->OnNavigate(0, 8);
		PC->HandleConfirm();
		TestEqual(TEXT("Camp opened mid-battle"), CampWdg->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		PC->SwitchCampTab(1);
		TestEqual(TEXT("Switched to Armory tab"), PC->GetCampModel().GetActiveTab(), EBattleCampTab::Armory);
		TestEqual(TEXT("Starter IronBroadblade renders Equipped badge"), CampWdg->GetSubActionBadgeText(0).ToString(), FString(TEXT("Equipped")));

		// Row 0 (Rhen Weapon): equip SunforgedBroadblade via ExecuteCampAction EquipGear
		PC->OnNavigate(1, 0);
		PC->HandleConfirm();
		TestEqual(TEXT("Rhen equipped SunforgedBroadblade"), Sub->GetState().Party[0].EquippedGear.WeaponId, FName(TEXT("SunforgedBroadblade")));
		TestEqual(TEXT("SunforgedBroadblade renders Equipped badge"), CampWdg->GetSubActionBadgeText(1).ToString(), FString(TEXT("Equipped")));

		// Row 2 (Rhen Relic): equip VanguardCrest
		PC->OnNavigate(0, 2);
		PC->OnNavigate(1, 0);
		PC->HandleConfirm();
		TestEqual(TEXT("Rhen equipped VanguardCrest"), Sub->GetState().Party[0].EquippedGear.RelicId, FName(TEXT("VanguardCrest")));
		TestEqual(TEXT("VanguardCrest renders Equipped badge on Rhen"), CampWdg->GetSubActionBadgeText(1).ToString(), FString(TEXT("Equipped")));

		// Row 5 (Iselle Relic): verify single-copy VanguardCrest renders In Use badge
		PC->OnNavigate(0, 3);
		TestEqual(TEXT("Single-copy VanguardCrest renders In Use badge on Iselle"), CampWdg->GetSubActionBadgeText(1).ToString(), FString(TEXT("In Use")));

		// Close Camp -> bCampStateMutatedWhileOpen relaunches battle with updated effective stats
		PC->HandleBack();
		TestEqual(TEXT("Camp collapsed after Back"), CampWdg->GetVisibility(), ESlateVisibility::Collapsed);
		TickUntilAwaiting();
		TestEqual(TEXT("Battle relaunched in AwaitingCommand after EquipGear"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestEqual(TEXT("Relaunched Rhen MaxHP updated to 460"), Director->GetSimulation().GetCombatant(0).Setup.Stats.MaxHP, 460);
		TestEqual(TEXT("Relaunched Rhen Attack updated to 60"), Director->GetSimulation().GetCombatant(0).Setup.Stats.Attack, 60);
		TestEqual(TEXT("Relaunched Rhen Speed updated to 13"), Director->GetSimulation().GetCombatant(0).Setup.Stats.Speed, 13);

		// Reopen mid-battle Camp -> unequip Rhen Relic -> close relaunches with Speed back to 11
		PC->OnOptions();
		PC->OnNavigate(0, 8);
		PC->HandleConfirm();
		PC->SwitchCampTab(1);
		PC->OnNavigate(0, 2); // Row 2 = Rhen Relic, Sub 0 = Unequip
		PC->HandleConfirm();
		TestTrue(TEXT("Rhen Relic unequipped via mid-battle Camp"), Sub->GetState().Party[0].EquippedGear.RelicId.IsNone());

		PC->HandleBack();
		TickUntilAwaiting();
		TestEqual(TEXT("Battle relaunched after Relic unequip"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestEqual(TEXT("Relaunched Rhen Speed reverted to 11"), Director->GetSimulation().GetCombatant(0).Setup.Stats.Speed, 11);
		TestEqual(TEXT("Relaunched Rhen retains SunforgedBroadblade MaxHP 460"), Director->GetSimulation().GetCombatant(0).Setup.Stats.MaxHP, 460);
	});
}

#endif
