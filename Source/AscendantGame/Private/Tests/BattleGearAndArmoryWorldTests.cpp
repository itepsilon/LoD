#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/FieldSanctumLayout.h"
#include "Game/AscendantFieldGameMode.h"
#include "Game/BattlePlayerController.h"
#include "Game/FieldPlayerController.h"
#include "Misc/AutomationTest.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattlePopupLayerWidget.h"
#include "UI/BattleResultsWidget.h"
#include "UI/FieldHUDWidget.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedGearUserSettingsIsolation
	{
		float SavedLatency = 0.0f;
		bool bSavedAssist = false;
		bool bSavedAuto = false;
		EAscendCinematicMode SavedCinematic = EAscendCinematicMode::Full;
		bool bCaptured = false;

		FScopedGearUserSettingsIsolation()
		{
			if (UAscendantUserSettings* Settings = UAscendantUserSettings::Get())
			{
				SavedLatency = Settings->GetInputLatencyOffsetMs();
				bSavedAssist = Settings->IsTimingAssistEnabled();
				bSavedAuto = Settings->IsAutoStrikeEnabled();
				SavedCinematic = Settings->GetAscendCinematicMode();
				bCaptured = true;
				Settings->SetInputLatencyOffsetMs(0.0f);
				Settings->SetTimingAssistEnabled(false);
				Settings->SetAutoStrikeEnabled(false);
				Settings->SetAscendCinematicMode(EAscendCinematicMode::Off);
			}
		}

		~FScopedGearUserSettingsIsolation()
		{
			if (bCaptured)
			{
				if (UAscendantUserSettings* Settings = UAscendantUserSettings::Get())
				{
					Settings->SetInputLatencyOffsetMs(SavedLatency);
					Settings->SetTimingAssistEnabled(bSavedAssist);
					Settings->SetAutoStrikeEnabled(bSavedAuto);
					Settings->SetAscendCinematicMode(SavedCinematic);
				}
			}
		}
	};

	struct FScopedGearWorld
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
			World = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("GearAndArmoryTestWorld")), GetTransientPackage());
			if (!GameInstance || !World)
			{
				return false;
			}
			World->bShouldSimulatePhysics = false;
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			WorldContext.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
			World->SetGameMode(TravelURL);
			World->InitializeActorsForPlay(TravelURL);
			World->BeginPlay();
			return World->HasBegunPlay();
		}

		void Tick(float Dt) const
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, Dt);
				++GFrameCounter;
			}
		}

		~FScopedGearWorld()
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

	UCampaignDefinition* MakeArmoryWorldCampaign(
		UBattleGearDefinition*& OutSunBlade,
		UBattleGearDefinition*& OutCinderward)
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 71);
		Enc0->Party[0]->CombatantId = TEXT("Dart");
		Enc0->Party[0]->DisplayName = FText::FromString(TEXT("Dart"));
		Enc0->Party[0]->MaxHP = 420;
		Enc0->Party[0]->MaxMP = 60;
		Enc0->Party[0]->Attack = 46;
		Enc0->Party[0]->Defense = 18;
		Enc0->Party[0]->Speed = 11;

		Enc0->Party[1]->CombatantId = TEXT("Iselle");
		Enc0->Party[1]->DisplayName = FText::FromString(TEXT("Iselle"));
		Enc0->Party[1]->MaxHP = 330;
		Enc0->Party[1]->MaxMP = 80;

		Enc0->Enemies[0]->MaxHP = 40;
		Enc0->Enemies[0]->Attack = 35;
		Enc0->Enemies[0]->Speed = 40;
		Enc0->Enemies[0]->Element = EBattleElementType::Ember;
		Enc0->Enemies[0]->BasicWeight = 0.0f;
		Enc0->Enemies[0]->StrongWeight = 1.0f;
		Enc0->Enemies[0]->BuffWeight = 0.0f;
		Enc0->Enemies[0]->StrongAttackStatus = EBattleStatusType::Burn;
		Enc0->Enemies[0]->XPReward = 200;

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

		UBattleGearDefinition* IronBlade = MakeGear(TEXT("IronBroadblade"), TEXT("Iron Broadblade"), EBattleGearSlotType::Weapon, TEXT("Dart"));
		OutSunBlade = MakeGear(TEXT("SunforgedBroadblade"), TEXT("Sunforged Broadblade"), EBattleGearSlotType::Weapon, TEXT("Dart"));
		OutSunBlade->BonusMaxHP = 40;
		OutSunBlade->BonusAttack = 14;
		OutSunBlade->SpiritGainBonus = 0.10f;
		OutSunBlade->bOverrideWeaponTint = true;
		OutSunBlade->WeaponTint = FLinearColor(1.00f, 0.72f, 0.22f, 1.0f);

		UBattleGearDefinition* ZephyrFoil = MakeGear(TEXT("ZephyrFoil"), TEXT("Zephyr Foil"), EBattleGearSlotType::Weapon, TEXT("Iselle"));
		UBattleGearDefinition* Wayfarer = MakeGear(TEXT("WayfarerBrigandine"), TEXT("Wayfarer Brigandine"), EBattleGearSlotType::Armor, NAME_None);
		OutCinderward = MakeGear(TEXT("CinderwardTalisman"), TEXT("Cinderward Talisman"), EBattleGearSlotType::Relic, NAME_None);
		OutCinderward->BonusDefense = 4;
		OutCinderward->WardElement = EBattleElementType::Ember;
		OutCinderward->ImmuneStatus = EBattleStatusType::Burn;

		UBattleGearDefinition* Starweaver = MakeGear(TEXT("StarweaverCharm"), TEXT("Starweaver Charm"), EBattleGearSlotType::Relic, NAME_None);
		Starweaver->BonusMaxMP = 25;
		Starweaver->SpellPowerBonus = 0.25f;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		for (UBattleGearDefinition* G : { IronBlade, OutSunBlade, ZephyrFoil, Wayfarer, OutCinderward, Starweaver })
		{
			Campaign->AddGear(G);
		}
		Campaign->AddStartingGear(OutSunBlade, 1);
		Campaign->AddStartingGear(OutCinderward, 1);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->SetHeroStarterGear(0, IronBlade, Wayfarer, nullptr);
		Campaign->SetHeroStarterGear(1, ZephyrFoil, Wayfarer, nullptr);
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, {}, {});
		Campaign->SetEncounterFirstClearGear(0, { Starweaver });
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FBattleGearAndArmoryWorldSpec, "Ascendant.Game.Battle.GearAndArmory", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleGearAndArmoryWorldSpec)

void FBattleGearAndArmoryWorldSpec::Define()
{
	It(TEXT("equips gear via 5-tab Camp Armory updates 3D weapon tint renders Burn Immune popup and shows Victory gear drop"), [this]()
	{
		FScopedGearUserSettingsIsolation SettingsGuard;
		FScopedGearWorld TestWorld;
		if (!TestTrue(TEXT("Created gear test world"), TestWorld.Create()))
		{
			return;
		}

		UBattleGearDefinition* SunBlade = nullptr;
		UBattleGearDefinition* Cinderward = nullptr;
		UCampaignDefinition* Campaign = MakeArmoryWorldCampaign(SunBlade, Cinderward);

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		Sub->InitializeWithDefinition(Campaign);

		// 1. Field Camp Armory live stat delta preview + EquipGear updates Dart 3D weapon tint
		AFieldPlayerController* FieldPC = TestWorld.World->SpawnActor<AFieldPlayerController>();
		AFieldHeroCharacter* FieldHero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineSpawnLocation(),
			FRotator::ZeroRotator);
		FieldPC->Possess(FieldHero);
		FieldPC->OpenCampModal();
		FieldPC->SwitchCampTab(1); // Armory
		TestEqual(TEXT("Switched to Armory tab"), FieldPC->GetCampModel().GetActiveTab(), EBattleCampTab::Armory);

		// Row 0 = Dart Weapon; Sub 1 = SunforgedBroadblade
		FieldPC->OnNavigate(1, 0);
		const FString PreviewText = FieldPC->GetHUDWidget()->GetCampWidget()->GetDetailText().ToString();
		TestTrue(TEXT("Armory preview shows stat delta arrow"), PreviewText.Contains(TEXT("->")));
		TestTrue(TEXT("Armory preview shows +10 percent Spirit Gain"), PreviewText.Contains(TEXT("+10% Spirit Gain")));

		FieldPC->HandleConfirm();
		TestEqual(TEXT("Dart equipped SunforgedBroadblade"), Sub->GetState().Party[0].EquippedGear.WeaponId, FName(TEXT("SunforgedBroadblade")));
		TestTrue(
			TEXT("FieldHero weapon tint updated to Sunforged gold"),
			FieldHero->GetCurrentWeaponTint().Equals(SunBlade->WeaponTint, 0.02f));

		// Row 2 = Dart Relic; Sub 1 = CinderwardTalisman
		FieldPC->OnNavigate(0, 2);
		FieldPC->OnNavigate(1, 0);
		const FString RelicPreview = FieldPC->GetHUDWidget()->GetCampWidget()->GetDetailText().ToString();
		TestTrue(TEXT("Relic preview lists Ember Ward"), RelicPreview.Contains(TEXT("Ember Ward (-35%)")));
		TestTrue(TEXT("Relic preview lists Burn Immune"), RelicPreview.Contains(TEXT("Burn Immune")));
		FieldPC->HandleConfirm();
		TestEqual(TEXT("Dart equipped CinderwardTalisman"), Sub->GetState().Party[0].EquippedGear.RelicId, FName(TEXT("CinderwardTalisman")));
		FieldPC->HandleBack();

		// 2. Battle starts with gold weapon tint on Dart actor, Burn Immune popup on enemy StrongAttack, and Victory gear drop line
		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Campaign->Encounters[0].Encounter;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		ABattlePlayerController* BattlePC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("BattlePC valid"), BattlePC)
			|| !TestNotNull(TEXT("BattleHUD valid"), BattlePC->GetHUDWidget())
			|| !TestNotNull(TEXT("PopupLayer valid"), BattlePC->GetHUDWidget()->GetPopupLayerWidget()))
		{
			return;
		}

		bool bSawStatusResisted = false;
		Director->OnPresentEvent.AddLambda([&bSawStatusResisted](const FBattleEvent& Ev, bool)
		{
			if (Ev.Type == EBattleEventType::StatusResisted && static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Burn)
			{
				bSawStatusResisted = true;
			}
		});

		TestTrue(TEXT("Battle started"), Director->StartBattle());

		ABattleCombatantActor* DartActor = Director->GetCombatantActor(0);
		if (TestNotNull(TEXT("Dart battle actor valid"), DartActor))
		{
			TestTrue(TEXT("Battle Dart weapon tint is Sunforged gold"), DartActor->GetWeaponTint().Equals(SunBlade->WeaponTint, 0.02f));
		}

		auto QueueContainsBurnImmune = [&BattlePC]() -> bool
		{
			if (const UBattlePopupLayerWidget* PopupLayer = BattlePC->GetHUDWidget() ? BattlePC->GetHUDWidget()->GetPopupLayerWidget() : nullptr)
			{
				for (const FBattlePopup& Popup : PopupLayer->GetQueue().GetPopups())
				{
					if (Popup.Text.ToString() == TEXT("BURN IMMUNE!") && Popup.Style == EBattlePopupStyle::Resist)
					{
						return true;
					}
				}
			}
			return false;
		};

		// Tick until party command turn (enemy acts first at Speed 40 with Burn StrongAttack)
		bool bSawBurnImmunePopup = QueueContainsBurnImmune();
		for (int32 Step = 0; Step < 25 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.05;
			TestWorld.Tick(0.033f);
			if (bSawStatusResisted && !bSawBurnImmunePopup)
			{
				bSawBurnImmunePopup = QueueContainsBurnImmune();
			}
		}
		TestTrue(TEXT("Observed StatusResisted for Burn"), bSawStatusResisted);
		TestTrue(TEXT("HUD popup queue contains BURN IMMUNE with Resist style"), bSawBurnImmunePopup || QueueContainsBurnImmune());
		TestFalse(TEXT("Dart did not receive Burn"), Director->GetSimulation().GetCombatant(0).HasStatus(EBattleStatus::Burn));

		// Defeat enemy and verify Victory_GearDrop line for Starweaver Charm
		Director->ApplyAccessibility(0.0f, false, true);
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
		for (int32 Step = 0; Step < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Battle won"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		const FString VictoryDetails = BattlePC->GetHUDWidget()->GetResultsWidget()->GetDetailsText().ToString();
		TestTrue(TEXT("Victory details show Acquired Starweaver Charm"), VictoryDetails.Contains(TEXT("Acquired Starweaver Charm!")));
	});
}

#endif
