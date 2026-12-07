#include "Battle/BattleDirector.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/BattlePlayerController.h"
#include "Input/AscendantInputSettings.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleCombatantStatusWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattleOptionsWidget.h"
#include "UI/BattlePopupLayerWidget.h"
#include "UI/BattlePopupQueue.h"
#include "UI/BattleResultsWidget.h"
#include "UI/BattleText.h"
#include "UI/FieldHUDWidget.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedElementalTestWorld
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
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BattleElementalMagicWorld"));
			if (!GameInstance || !World)
			{
				return false;
			}

			World->bShouldSimulatePhysics = false;
			FWorldContext& WorldCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldCtx.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			WorldCtx.SetCurrentWorld(World);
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

		~FScopedElementalTestWorld()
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

	struct FScopedUserSettingsIsolation
	{
		UAscendantUserSettings* Settings = nullptr;
		bool bOrigAutoStrike = false;
		bool bOrigTimingAssist = false;
		EAscendCinematicMode OrigCinematicMode = EAscendCinematicMode::Full;
		float SavedLatencyOffsetMs = 0.0f;

		FScopedUserSettingsIsolation()
		{
			Settings = UAscendantUserSettings::Get();
			if (Settings)
			{
				bOrigAutoStrike = Settings->IsAutoStrikeEnabled();
				bOrigTimingAssist = Settings->IsTimingAssistEnabled();
				OrigCinematicMode = Settings->GetAscendCinematicMode();
				SavedLatencyOffsetMs = Settings->GetInputLatencyOffsetMs();
				Settings->SetAutoStrikeEnabled(false);
				Settings->SetTimingAssistEnabled(false);
				Settings->SetAscendCinematicMode(EAscendCinematicMode::Off);
				Settings->SetInputLatencyOffsetMs(0.0f);
			}
		}

		~FScopedUserSettingsIsolation()
		{
			if (Settings)
			{
				Settings->SetAutoStrikeEnabled(bOrigAutoStrike);
				Settings->SetTimingAssistEnabled(bOrigTimingAssist);
				Settings->SetAscendCinematicMode(OrigCinematicMode);
				Settings->SetInputLatencyOffsetMs(SavedLatencyOffsetMs);
			}
		}
	};
}

BEGIN_DEFINE_SPEC(FBattleElementalMagicWorldSpec, "Ascendant.Game.Battle.ElementalMagic", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleElementalMagicWorldSpec)

void FBattleElementalMagicWorldSpec::Define()
{
	It(TEXT("drives Ascended Magic Weak Burn popups HUD chips Moondew MP restore mouse Strike gating Camp and Victory UI"), [this]()
	{
		if (!GEngine)
		{
			return;
		}

		// 1. Strike UX settings & copy
		const UAscendantInputSettings* InputSettings = GetDefault<UAscendantInputSettings>();
		TestNotNull(TEXT("InputSettings valid"), InputSettings);
		if (InputSettings)
		{
			TestTrue(TEXT("Enter is bound in StrikeKeys"), InputSettings->StrikeKeys.Contains(EKeys::Enter));
			TestTrue(TEXT("SpaceBar is bound in StrikeKeys"), InputSettings->StrikeKeys.Contains(EKeys::SpaceBar));
		}
		TestEqual(
			TEXT("Prompt_Strike shows Space / Click hint"),
			BattleText::Get(TEXT("Prompt_Strike")).ToString(),
			FString(TEXT("Strike! [Space / Click]")));

		// 2. Build transient elemental campaign + battle world (with isolated in-memory user settings)
		FScopedUserSettingsIsolation SettingsGuard;
		FScopedElementalTestWorld TestWorld;
		if (!TestTrue(TEXT("Created elemental test world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc = AscendantTestFixtures::MakeTransientEncounter(2, 1, 13);
		Enc->Party[0]->CombatantId = TEXT("Rhen");
		Enc->Party[0]->DisplayName = FText::FromString(TEXT("Rhen"));
		Enc->Party[0]->MaxMP = 60;
		Enc->Party[0]->Speed = 20;
		Enc->Party[0]->Element = EBattleElementType::Ember;
		Enc->Party[1]->CombatantId = TEXT("Iselle");
		Enc->Party[1]->DisplayName = FText::FromString(TEXT("Iselle"));
		Enc->Party[1]->MaxMP = 80;
		Enc->Party[1]->Speed = 16;
		Enc->Party[1]->Element = EBattleElementType::Gale;
		Enc->Enemies[0]->MaxHP = 900;
		Enc->Enemies[0]->Speed = 8;
		Enc->Enemies[0]->Element = EBattleElementType::Gale;

		UBattleSpellDefinition* CinderFlare = NewObject<UBattleSpellDefinition>(GetTransientPackage());
		CinderFlare->SpellId = TEXT("CinderFlare");
		CinderFlare->DisplayName = FText::FromString(TEXT("Cinder Flare"));
		CinderFlare->Element = EBattleElementType::Ember;
		CinderFlare->Target = EBattleSpellTargetType::SingleEnemy;
		CinderFlare->MPCost = 20;
		CinderFlare->DamageMultiplier = 1.85f;
		CinderFlare->InflictStatus = EBattleStatusType::Burn;
		CinderFlare->StatusTurns = 2;

		UBattleSpellDefinition* SolarTempest = NewObject<UBattleSpellDefinition>(GetTransientPackage());
		SolarTempest->SpellId = TEXT("SolarTempest");
		SolarTempest->DisplayName = FText::FromString(TEXT("Solar Tempest"));
		SolarTempest->Element = EBattleElementType::Ember;
		SolarTempest->Target = EBattleSpellTargetType::AllEnemies;
		SolarTempest->MPCost = 35;
		SolarTempest->DamageMultiplier = 1.55f;

		Enc->Party[0]->Spells = { CinderFlare, SolarTempest };

		UBattleItemDefinition* Moondew = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Moondew->ItemId = TEXT("MoondewPhial");
		Moondew->DisplayName = FText::FromString(TEXT("Moondew Phial"));
		Moondew->Description = FText::FromString(TEXT("Restores 40 MP to one ally."));
		Moondew->Effect = EBattleConsumableEffect::RestoreMP;
		Moondew->Potency = 40;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Moondew);
		Campaign->AddStartingItem(Moondew, 2);
		Campaign->AddHeroEntry(Enc->Party[0], { Enc->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->SetHeroSpellUnlocks(0, { CinderFlare, SolarTempest }, { 1, 3 });
		Campaign->AddHeroEntry(Enc->Party[1], { Enc->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc, { Moondew }, { 1 });

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("Campaign subsystem valid"), Sub))
		{
			return;
		}
		Sub->InitializeWithDefinition(Campaign);
		Sub->GetMutableStateForTesting().Party[0].CurrentSpirit = BattleRules::MaxSpirit;

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		Director->Pacing = FBattleEventPacing::Instant();
		Director->bUseCampaignState = true;
		Director->SeedOverride = 13;
		double FakeClock = 10.0;
		Director->SetTimeSource([&FakeClock]() { return FakeClock; });

		ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("PlayerController spawned"), PC))
		{
			return;
		}

		TestTrue(TEXT("StartBattle ok"), Director->StartBattle());
		TestWorld.Tick(0.05f);

		// Verify mouse strike ignored outside Striking (AwaitingCommand and Options modal)
		TestEqual(TEXT("AwaitingCommand on Rhen"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		PC->OnMouseStrike();
		TestEqual(TEXT("OnMouseStrike ignored while AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		UBattleHUDWidget* HUD = PC->GetHUDWidget();
		if (TestNotNull(TEXT("HUD valid"), HUD))
		{
			if (const UBattleCombatantStatusWidget* RhenRow = HUD->GetPartyRowWidget(0))
			{
				TestEqual(TEXT("Rhen starts at 60/60 MP"), RhenRow->GetMPText().ToString(), FString(TEXT("60/60")));
			}
			PC->OnOptions();
			TestEqual(TEXT("Options modal opened"), HUD->GetOptionsWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			PC->OnMouseStrike();
			TestEqual(TEXT("OnMouseStrike ignored while Options modal open"), HUD->GetOptionsWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			TestEqual(TEXT("Flow still AwaitingCommand during Options"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
			PC->OnOptions();
			TestEqual(TEXT("Options modal closed"), HUD->GetOptionsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		}

		// Ascend Rhen via Director, Defend Iselle -> back to Ascended Rhen
		TestEqual(TEXT("Rhen ascends"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("Iselle defends"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
		TestWorld.Tick(0.05f);

		TestEqual(TEXT("Menu slot 3 is Magic while Ascended"), PC->GetMenuModel().GetOptions()[3].Command, EBattleCommand::Magic);
		TestTrue(TEXT("Magic option enabled"), PC->GetMenuModel().GetOptions()[3].bEnabled);

		// Choose Magic -> ChooseSpell -> Cinder Flare -> Enemy 0
		PC->HandleMenuIndexClicked(3);
		TestEqual(TEXT("Entered ChooseSpell"), PC->GetMenuModel().GetStep(), EBattleMenuStep::ChooseSpell);
		PC->HandleMenuIndexClicked(0);
		TestEqual(TEXT("Entered ChooseTarget for Cinder Flare"), PC->GetMenuModel().GetStep(), EBattleMenuStep::ChooseTarget);
		PC->HandleMenuIndexClicked(0);
		TestWorld.Tick(0.05f);

		// Verify HUD status widgets + popups
		if (HUD)
		{
			if (const UBattleCombatantStatusWidget* RhenRow = HUD->GetPartyRowWidget(0))
			{
				TestEqual(TEXT("Rhen element badge is EMB"), RhenRow->GetElementBadgeText().ToString(), FString(TEXT("EMB")));
				TestEqual(TEXT("Rhen MP text reflects 40/60"), RhenRow->GetMPText().ToString(), FString(TEXT("40/60")));
			}
			if (const UBattleCombatantStatusWidget* EnemyRow = HUD->GetEnemyRowWidget(0))
			{
				TestEqual(TEXT("Enemy element badge is GAL"), EnemyRow->GetElementBadgeText().ToString(), FString(TEXT("GAL")));
				TestEqual(TEXT("Enemy MP text empty when MaxMP is zero"), EnemyRow->GetMPText().ToString(), FString());
				TestEqual(TEXT("Enemy shows 1 active status chip Burn"), EnemyRow->GetVisibleStatusChipCount(), 1);
			}
			if (const UBattlePopupLayerWidget* Popups = HUD->GetPopupLayerWidget())
			{
				bool bFoundWeakPopup = false;
				bool bFoundSpellPopup = false;
				bool bFoundBurnPopup = false;
				for (const FBattlePopup& P : Popups->GetQueue().GetPopups())
				{
					if (P.Style == EBattlePopupStyle::Weak && P.Text.ToString().Contains(TEXT("WEAK!")))
					{
						bFoundWeakPopup = true;
					}
					if (P.Style == EBattlePopupStyle::Status && P.Text.ToString().Contains(TEXT("Cinder Flare")))
					{
						bFoundSpellPopup = true;
					}
					if (P.Style == EBattlePopupStyle::Status && P.Text.ToString().Contains(TEXT("BURN!")))
					{
						bFoundBurnPopup = true;
					}
				}
				TestTrue(TEXT("Queued WEAK! damage popup"), bFoundWeakPopup);
				TestTrue(TEXT("Queued Cinder Flare spell popup"), bFoundSpellPopup);
				TestTrue(TEXT("Queued BURN! status popup"), bFoundBurnPopup);
			}
		}

		// Use Moondew Phial on Rhen on Iselle's turn -> MP 40 -> 60 + "+20 MP" popup
		TestEqual(TEXT("Iselle uses Moondew Phial on Rhen"), Director->SubmitItemCommand(0, 0), ECommandResult::Ok);
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("Rhen MP restored to 60"), Director->GetSimulation().GetCombatant(0).MP, 60);
		if (HUD)
		{
			if (const UBattleCombatantStatusWidget* RhenRow = HUD->GetPartyRowWidget(0))
			{
				TestEqual(TEXT("Rhen HUD MP restored to 60/60"), RhenRow->GetMPText().ToString(), FString(TEXT("60/60")));
			}
			if (const UBattlePopupLayerWidget* Popups = HUD->GetPopupLayerWidget())
			{
				bool bFoundRestoreMPPopup = false;
				for (const FBattlePopup& P : Popups->GetQueue().GetPopups())
				{
					if (P.Style == EBattlePopupStyle::Heal && P.Text.ToString() == TEXT("+20 MP"))
					{
						bFoundRestoreMPPopup = true;
					}
				}
				TestTrue(TEXT("Queued +20 MP restore popup"), bFoundRestoreMPPopup);
			}
		}

		// Verify OnMouseStrike registers a hit during Chain Strike (Rhen defends -> Iselle non-Ascended Chain Strike)
		if (TestEqual(TEXT("Back to AwaitingCommand on Rhen"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand))
		{
			TestEqual(TEXT("Rhen defends to hand turn to Iselle"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
			TestWorld.Tick(0.05f);
			TestEqual(TEXT("Iselle is active for Chain Strike"), Director->GetSimulation().GetActiveCombatant(), 1);
			TestEqual(TEXT("Iselle starts Chain Strike"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
			TestWorld.Tick(0.05f);
			TestEqual(TEXT("Now in Striking"), Director->GetFlowState(), EBattleFlowState::Striking);
			const FChainStrikeRun* ChainRun = Director->GetSimulation().GetActiveChainRun();
			if (TestNotNull(TEXT("Active ChainStrikeRun exists"), ChainRun))
			{
				TestEqual(TEXT("ChainStrike starts with 0 beats landed"), ChainRun->NumLanded(), 0);
				FakeClock += 0.8;
				PC->OnMouseStrike();
				TestEqual(TEXT("OnMouseStrike registered beat 0 hit during ChainStrike"), ChainRun->NumLanded(), 1);
			}
		}

		// 3. Camp Moondew Phial via FBattleCampModel + UBattleCampWidget
		Sub->GetMutableStateForTesting().Party[0].CurrentMP = 15;
		FBattleCampModel CampModel;
		CampModel.Open(EBattleCampTab::PouchRest);
		TArray<FHeroCampaignSpec> HeroSpecs;
		TArray<FBattleItemSpec> Catalog;
		TArray<FBattleInventorySlot> StartInv;
		TArray<FEncounterCampaignSpec> EncSpecs;
		Campaign->BuildCoreSpecs(HeroSpecs, Catalog, StartInv, EncSpecs);
		CampModel.SelectRow(1, Sub->GetState(), HeroSpecs, Catalog, EncSpecs); // Slot 0 MoondewPhial
		TestEqual(TEXT("MoondewPhial exposes 2 hero sub-targets in Camp"), CampModel.GetSubOptionCount(1, Sub->GetState(), HeroSpecs, Catalog), 2);

		UBattleCampWidget* CampWdg = CreateWidget<UBattleCampWidget>(TestWorld.World, UBattleCampWidget::StaticClass());
		if (TestNotNull(TEXT("Camp widget created"), CampWdg))
		{
			CampWdg->ShowCamp(CampModel, *Sub);
			TestEqual(
				TEXT("Camp PouchRest shows Restore MP target button for Rhen"),
				CampWdg->GetSubActionLabelText(0).ToString(),
				FString(TEXT("Restore Rhen (15/60 MP)")));
		}

		const FBattleCampAction CampAction = CampModel.Confirm(Sub->GetState(), HeroSpecs, Catalog, EncSpecs);
		TestEqual(TEXT("Camp confirm produces UseCampItem"), CampAction.Type, EBattleCampActionType::UseCampItem);
		TestTrue(TEXT("Subsystem UseCampItem restores MP"), Sub->UseCampItem(CampAction.PrimaryIndex, CampAction.SecondaryIndex));
		TestEqual(TEXT("Rhen Camp MP restored from 15 to 55"), Sub->GetState().Party[0].CurrentMP, 55);

		if (CampWdg)
		{
			CampModel.SetTab(EBattleCampTab::PartyChains);
			CampWdg->ShowCamp(CampModel, *Sub);
			TestTrue(
				TEXT("Camp PartyChains badge shows Rhen MP 55/60"),
				CampWdg->GetRowBadgeText(0).ToString().Contains(TEXT("55/60 MP")));
			const FString CampDetail = CampWdg->GetDetailText().ToString();
			TestTrue(TEXT("Camp PartyChains detail shows Ascended Spells header"), CampDetail.Contains(TEXT("Ascended Spells")));
			TestTrue(TEXT("Camp PartyChains detail lists unlocked Cinder Flare"), CampDetail.Contains(TEXT("Cinder Flare")));
			TestTrue(TEXT("Camp PartyChains detail lists locked Solar Tempest Lv 3"), CampDetail.Contains(TEXT("Solar Tempest (Lv 3)")));
		}

		// 4. Victory Results Lv 3 spell unlock + Field HUD MP strip
		FVictorySummary MockSummary;
		MockSummary.EarnedXP = 400;
		FHeroVictoryDelta& D0 = MockSummary.HeroDeltas.AddDefaulted_GetRef();
		D0.HeroId = TEXT("Rhen");
		D0.OldLevel = 2;
		D0.NewLevel = 3;
		D0.UnlockedSpells.Add(TEXT("SolarTempest"));
		UBattleResultsWidget* ResultsWdg = CreateWidget<UBattleResultsWidget>(TestWorld.World, UBattleResultsWidget::StaticClass());
		if (TestNotNull(TEXT("Results widget created"), ResultsWdg))
		{
			ResultsWdg->ShowCampaignVictory(MockSummary, Campaign, false, 0, false);
			TestTrue(
				TEXT("Victory results display Lv 3 spell unlock line"),
				ResultsWdg->GetDetailsText().ToString().Contains(TEXT("Rhen learned Solar Tempest!")));
		}

		UFieldHUDWidget* FieldHUD = CreateWidget<UFieldHUDWidget>(TestWorld.World, UFieldHUDWidget::StaticClass());
		if (TestNotNull(TEXT("FieldHUD created"), FieldHUD))
		{
			FieldHUD->RefreshPartyStrip(*Sub);
			TestEqual(TEXT("FieldHUD renders 2 party rows"), FieldHUD->GetPartyRowCount(), 2);
			TestEqual(TEXT("FieldHUD row 0 shows Rhen MP"), FieldHUD->GetPartyMPText(0).ToString(), FString(TEXT("55/60 MP")));
			TestEqual(TEXT("FieldHUD row 1 shows Iselle MP"), FieldHUD->GetPartyMPText(1).ToString(), FString(TEXT("80/80 MP")));
		}
	});

	It(TEXT("assigns elemental popup lifetimes and collapses unused status card elements cleanly"), [this]()
	{
		FBattlePopupQueue Queue;
		Queue.Add(FText::FromString(TEXT("120 WEAK!")), FVector::ZeroVector, EBattlePopupStyle::Weak);
		Queue.Add(FText::FromString(TEXT("40 RESIST")), FVector::ZeroVector, EBattlePopupStyle::Resist);
		Queue.Add(FText::FromString(TEXT("BURN!")), FVector::ZeroVector, EBattlePopupStyle::Status);

		if (TestEqual(TEXT("Three elemental popups queued"), Queue.GetPopups().Num(), 3))
		{
			TestNearlyEqual(TEXT("Weak popup lifetime is 1x15 s"), Queue.GetPopups()[0].Lifetime, 1.15f, 1e-4f);
			TestNearlyEqual(TEXT("Resist popup lifetime is 1x0 s"), Queue.GetPopups()[1].Lifetime, 1.0f, 1e-4f);
			TestNearlyEqual(TEXT("Status popup lifetime is 1x15 s"), Queue.GetPopups()[2].Lifetime, 1.15f, 1e-4f);
		}

		if (!GEngine)
		{
			return;
		}
		FScopedElementalTestWorld TestWorld;
		if (!TestTrue(TEXT("Created widget test world"), TestWorld.Create()))
		{
			return;
		}

		UBattleCombatantStatusWidget* Card = CreateWidget<UBattleCombatantStatusWidget>(TestWorld.World, UBattleCombatantStatusWidget::StaticClass());
		if (!TestNotNull(TEXT("Status card widget created"), Card))
		{
			return;
		}

		FBattleStatusRow EmptyRow;
		EmptyRow.Side = EBattleSide::Enemy;
		EmptyRow.Name = FText::FromString(TEXT("Shade"));
		EmptyRow.HP = 100;
		EmptyRow.MaxHP = 100;
		EmptyRow.MP = 0;
		EmptyRow.MaxMP = 0;
		EmptyRow.Element = EBattleElement::None;
		Card->SetRow(EmptyRow);

		TestEqual(TEXT("None element clears badge text"), Card->GetElementBadgeText().ToString(), FString());
		TestEqual(TEXT("Zero MaxMP clears MP text"), Card->GetMPText().ToString(), FString());
		TestEqual(TEXT("No active statuses shows 0 chips"), Card->GetVisibleStatusChipCount(), 0);

		FBattleStatusRow ActiveRow = EmptyRow;
		ActiveRow.Side = EBattleSide::Party;
		ActiveRow.MP = 30;
		ActiveRow.MaxMP = 60;
		ActiveRow.Element = EBattleElement::Astral;
		ActiveRow.ActiveStatuses.Add(FActiveStatus{ EBattleStatus::Barrier, 2, false });
		ActiveRow.ActiveStatuses.Add(FActiveStatus{ EBattleStatus::Haste, 1, false });
		Card->SetRow(ActiveRow);

		TestEqual(TEXT("Astral element shows AST badge"), Card->GetElementBadgeText().ToString(), FString(TEXT("AST")));
		TestEqual(TEXT("Positive MaxMP formats MP text"), Card->GetMPText().ToString(), FString(TEXT("30/60")));
		TestEqual(TEXT("Two active statuses show 2 chips"), Card->GetVisibleStatusChipCount(), 2);
	});
}

#endif
