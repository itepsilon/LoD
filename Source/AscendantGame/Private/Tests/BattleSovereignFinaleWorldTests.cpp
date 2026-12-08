#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Field/FieldGuardianActor.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/FieldSanctumLayout.h"
#include "Game/AscendantFieldGameMode.h"
#include "Game/BattlePlayerController.h"
#include "Game/FieldPlayerController.h"
#include "Misc/AutomationTest.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleBossBannerWidget.h"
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
	struct FScopedSovereignUserSettingsIsolation
	{
		float SavedLatency = 0.0f;
		bool bSavedAssist = false;
		bool bSavedAuto = false;
		EAscendCinematicMode SavedCinematic = EAscendCinematicMode::Full;
		bool bCaptured = false;

		FScopedSovereignUserSettingsIsolation()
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

		~FScopedSovereignUserSettingsIsolation()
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

	struct FScopedSovereignSaveCleanup
	{
		UAscendantCampaignSubsystem* Subsystem = nullptr;

		FScopedSovereignSaveCleanup(UAscendantCampaignSubsystem* InSub, const TCHAR* InPrefix)
			: Subsystem(InSub)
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

		~FScopedSovereignSaveCleanup()
		{
			CleanAll();
		}
	};

	struct FScopedSovereignWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create(const TCHAR* InTravelUrl)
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
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			WorldContext.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, InTravelUrl, TRAVEL_Absolute);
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

		~FScopedSovereignWorld()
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

	UCampaignDefinition* MakeSovereignFinaleCampaign()
	{
		using namespace AscendantTestFixtures;

		UBattleEncounterDefinition* BossEnc = MakeTransientEncounter(2, 1, 77);
		BossEnc->Party[0]->CombatantId = TEXT("Dart");
		BossEnc->Party[0]->DisplayName = FText::FromString(TEXT("Dart"));
		BossEnc->Party[0]->MaxHP = 2000;
		BossEnc->Party[0]->MaxMP = 80;
		BossEnc->Party[0]->Attack = 65;
		BossEnc->Party[0]->Defense = 10;
		BossEnc->Party[0]->Speed = 16;

		BossEnc->Party[1]->CombatantId = TEXT("Iselle");
		BossEnc->Party[1]->DisplayName = FText::FromString(TEXT("Iselle"));
		BossEnc->Party[1]->MaxHP = 2000;
		BossEnc->Party[1]->MaxMP = 100;
		BossEnc->Party[1]->Attack = 65;
		BossEnc->Party[1]->Defense = 10;
		BossEnc->Party[1]->Speed = 14;

		UEnemyDefinition* Sovereign = BossEnc->Enemies[0];
		Sovereign->EnemyId = TEXT("SanctumSovereign");
		Sovereign->DisplayName = FText::FromString(TEXT("Sanctum Sovereign"));
		Sovereign->MaxHP = 1000;
		Sovereign->Attack = 55;
		Sovereign->Defense = 10;
		Sovereign->Speed = 12;
		Sovereign->Element = EBattleElementType::Astral;
		Sovereign->BasicWeight = 1.0f;
		Sovereign->StrongWeight = 0.0f;
		Sovereign->BuffWeight = 0.0f;
		Sovereign->CounterChance = 0.0f;
		Sovereign->XPReward = 400;
		Sovereign->Visual.Tint = FLinearColor(0.92f, 0.78f, 0.34f, 1.0f);
		Sovereign->ClearBossPhases();
		// Phase I: Astral (100% -> 65%)
		Sovereign->AddBossPhase(1.00f, EBattleElementType::Astral, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, EBattleStatusType::None, 0, 0);
		// Phase II: Ember (<= 65% -> 30%) - deterministic Judgment Windup on next boss turn
		Sovereign->AddBossPhase(0.65f, EBattleElementType::Ember, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, EBattleStatusType::Burn, 8, 2);
		// Phase III: Eclipse (<= 30%)
		Sovereign->AddBossPhase(0.30f, EBattleElementType::Eclipse, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, EBattleStatusType::Sunder, 14, 4);
		Sovereign->SetBossJudgment(1.45f, 2);

		UBattleGearDefinition* AstralCrown = NewObject<UBattleGearDefinition>(GetTransientPackage());
		AstralCrown->GearId = TEXT("AstralCrown");
		AstralCrown->DisplayName = FText::FromString(TEXT("Astral Crown"));
		AstralCrown->Description = FText::FromString(TEXT("Crown of the restored Sanctum."));
		AstralCrown->Slot = EBattleGearSlotType::Relic;
		AstralCrown->BonusMaxHP = 60;
		AstralCrown->BonusMaxMP = 30;
		AstralCrown->BonusAttack = 10;
		AstralCrown->BonusDefense = 10;
		AstralCrown->BonusSpeed = 2;
		AstralCrown->WardElement = EBattleElementType::Eclipse;
		AstralCrown->SpiritGainBonus = 0.25f;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddGear(AstralCrown);
		Campaign->AddHeroEntry(BossEnc->Party[0], { BossEnc->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(BossEnc->Party[1], { BossEnc->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(
			TEXT("SanctumSovereign"),
			FText::FromString(TEXT("Sanctum Sovereign")),
			5,
			BossEnc,
			{},
			{});
		Campaign->SetEncounterFirstClearGear(0, { AstralCrown });
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FBattleSovereignFinaleWorldSpec, "Ascendant.Game.Battle.SovereignFinale", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSovereignFinaleWorldSpec)

void FBattleSovereignFinaleWorldSpec::Define()
{
	It(TEXT("hides BossBanner in non-boss battles and drives 3-phase Sovereign banner tint windup popups and Campaign Clear"), [this]()
	{
		FScopedSovereignUserSettingsIsolation SettingsGuard;
		FScopedSovereignWorld TestWorld;
		if (!TestTrue(TEXT("Created Sovereign finale test world"), TestWorld.Create(TEXT("/Engine/Maps/Entry?NoBattle"))))
		{
			return;
		}

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			return;
		}
		FScopedSovereignSaveCleanup SaveGuard(Sub, TEXT("AscendantTest_SovereignFinale_"));

		// Spawn Director and bind BattlePlayerController BEFORE StartBattle so HUD receives BattleStarted.
		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		ABattlePlayerController* BattlePC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("BattlePC valid"), BattlePC)
			|| !TestNotNull(TEXT("BattleHUD valid"), BattlePC->GetHUDWidget())
			|| !TestNotNull(TEXT("BossBanner valid"), BattlePC->GetHUDWidget()->GetBossBannerWidget())
			|| !TestNotNull(TEXT("PopupLayer valid"), BattlePC->GetHUDWidget()->GetPopupLayerWidget()))
		{
			return;
		}

		UBattleHUDWidget* HUD = BattlePC->GetHUDWidget();
		UBattleBossBannerWidget* BossBanner = HUD->GetBossBannerWidget();
		UBattlePopupLayerWidget* PopupLayer = HUD->GetPopupLayerWidget();

		// 1. Non-boss battle collapses BossBannerWidget
		UBattleEncounterDefinition* NonBossEnc = AscendantTestFixtures::MakeTransientEncounter(2, 1, 101);
		Director->bUseCampaignState = false;
		Director->Encounter = NonBossEnc;
		TestTrue(TEXT("Non-boss battle started"), Director->StartBattle());
		FakeNow += 0.05;
		TestWorld.Tick(0.033f);
		TestEqual(TEXT("BossBanner collapsed in non-boss battle"), BossBanner->GetVisibility(), ESlateVisibility::Collapsed);

		// 2. Launch 3-phase Sanctum Sovereign campaign encounter
		UCampaignDefinition* Campaign = MakeSovereignFinaleCampaign();
		Sub->InitializeWithDefinition(Campaign);
		Director->bUseCampaignState = true;

		bool bSawPhase2Event = false;
		bool bSawPhase2Popup = false;
		bool bSawWindupEvent = false;
		bool bSawWindupPopup = false;
		bool bSawWindupWarningVisible = false;
		bool bSawUnleashEvent = false;
		bool bSawUnleashPopup = false;
		bool bSawUnleashWarningCleared = false;
		bool bSawPhase3Event = false;
		bool bSawPhase3Banner = false;
		bool bSawPhase3Tint = false;
		bool bSawPhase3Popup = false;

		auto PopupQueueHasText = [PopupLayer](const TCHAR* ExpectedText) -> bool
		{
			for (const FBattlePopup& Popup : PopupLayer->GetQueue().GetPopups())
			{
				if (Popup.Text.ToString() == ExpectedText)
				{
					return true;
				}
			}
			return false;
		};

		Director->OnPresentEvent.AddLambda([&](const FBattleEvent& Ev, bool)
		{
			if (Ev.Type == EBattleEventType::BossPhaseShifted)
			{
				if (Ev.Amount == 2)
				{
					bSawPhase2Event = true;
				}
				else if (Ev.Amount == 3)
				{
					bSawPhase3Event = true;
				}
			}
			else if (Ev.Type == EBattleEventType::BossJudgmentWindup)
			{
				bSawWindupEvent = true;
			}
			else if (Ev.Type == EBattleEventType::BossJudgmentUnleashed)
			{
				bSawUnleashEvent = true;
			}
		});

		TestTrue(TEXT("Sovereign campaign encounter started"), Director->LaunchCampaignEncounter(0));
		Director->ApplyAccessibility(0.0f, false, true);

		auto AdvanceUntilCommandOrFinished = [&](int32 MaxSteps)
		{
			for (int32 Step = 0; Step < MaxSteps; ++Step)
			{
				const EBattleFlowState State = Director->GetFlowState();
				if (State == EBattleFlowState::AwaitingCommand || State == EBattleFlowState::Finished)
				{
					break;
				}
				FakeNow += 0.10;
				TestWorld.Tick(0.033f);
				if (PopupQueueHasText(TEXT("PHASE II — Ember!")))
				{
					bSawPhase2Popup = true;
				}
				if (PopupQueueHasText(TEXT("PHASE III — Eclipse!")))
				{
					bSawPhase3Popup = true;
				}
				if (PopupQueueHasText(TEXT("GATHERING RADIANCE!")))
				{
					bSawWindupPopup = true;
				}
				if (PopupQueueHasText(TEXT("SOVEREIGN JUDGMENT!")))
				{
					bSawUnleashPopup = true;
				}
				if (bSawWindupEvent && !bSawUnleashEvent && BossBanner->IsWarningVisible())
				{
					bSawWindupWarningVisible = true;
				}
				if (bSawUnleashEvent && !BossBanner->IsWarningVisible())
				{
					bSawUnleashWarningCleared = true;
				}
				if (bSawPhase3Event)
				{
					if (BossBanner->GetPhaseBadgeText().ToString() == TEXT("PHASE III • ECLIPSE"))
					{
						bSawPhase3Banner = true;
					}
					if (const ABattleCombatantActor* BossActor = Director->GetCombatantActor(2))
					{
						if (BossActor->GetBaseTint().Equals(FLinearColor(0.48f, 0.20f, 0.78f, 1.0f), 0.02f))
						{
							bSawPhase3Tint = true;
						}
					}
				}
			}
		};

		// Drain BattleStarted event into HUD before checking Phase I banner
		AdvanceUntilCommandOrFinished(20);

		// Verify Phase I banner
		TestNotEqual(TEXT("BossBanner visible in Sovereign encounter"), BossBanner->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual(TEXT("BossBanner name is Sanctum Sovereign"), BossBanner->GetBossNameText().ToString(), FString(TEXT("Sanctum Sovereign")));
		TestEqual(TEXT("BossBanner Phase I Astral"), BossBanner->GetPhaseBadgeText().ToString(), FString(TEXT("PHASE I • ASTRAL")));
		TestFalse(TEXT("BossBanner warning initially hidden"), BossBanner->IsWarningVisible());

		// 3. Attack Sovereign until Phase II (<= 65% HP, Ember) triggers
		for (int32 Turn = 0; Turn < 8 && !bSawPhase2Event && Director->GetFlowState() != EBattleFlowState::Finished; ++Turn)
		{
			AdvanceUntilCommandOrFinished(40);
			if (Director->GetFlowState() == EBattleFlowState::AwaitingCommand && !bSawPhase2Event)
			{
				TestEqual(TEXT("Attack submitted toward Phase II"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
				AdvanceUntilCommandOrFinished(40);
			}
		}

		TestTrue(TEXT("Observed BossPhaseShifted into Phase II"), bSawPhase2Event);
		TestEqual(TEXT("BossBanner updated to Phase II Ember"), BossBanner->GetPhaseBadgeText().ToString(), FString(TEXT("PHASE II • EMBER")));
		const ABattleCombatantActor* BossActor = Director->GetCombatantActor(2);
		if (TestNotNull(TEXT("Phase II boss actor valid"), BossActor))
		{
			TestTrue(
				TEXT("Sovereign 3D body tint shifted to Ember crimson-gold"),
				BossActor->GetBaseTint().Equals(FLinearColor(0.96f, 0.36f, 0.14f, 1.0f), 0.02f));
		}
		TestTrue(TEXT("PopupLayer received PHASE II Ember popup"), bSawPhase2Popup || PopupQueueHasText(TEXT("PHASE II — Ember!")));

		// 4. Defend through Sovereign's Windup turn
		for (int32 Turn = 0; Turn < 6 && !bSawWindupEvent && Director->GetFlowState() != EBattleFlowState::Finished; ++Turn)
		{
			AdvanceUntilCommandOrFinished(40);
			if (Director->GetFlowState() == EBattleFlowState::AwaitingCommand && !bSawWindupEvent)
			{
				TestEqual(TEXT("Defend submitted awaiting Windup"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
				AdvanceUntilCommandOrFinished(40);
			}
		}
		TestTrue(TEXT("Observed BossJudgmentWindup"), bSawWindupEvent);
		TestTrue(TEXT("BossBanner warning visible during Windup"), bSawWindupWarningVisible || BossBanner->IsWarningVisible());
		TestTrue(TEXT("PopupLayer received GATHERING RADIANCE popup"), bSawWindupPopup || PopupQueueHasText(TEXT("GATHERING RADIANCE!")));

		// 5. Record living hero HP, then Defend through Sovereign's Unleash turn
		const int32 PreUnleashHP0 = Director->GetSimulation().GetCombatant(0).HP;
		const int32 PreUnleashHP1 = Director->GetSimulation().GetCombatant(1).HP;
		for (int32 Turn = 0; Turn < 6 && !bSawUnleashEvent && Director->GetFlowState() != EBattleFlowState::Finished; ++Turn)
		{
			AdvanceUntilCommandOrFinished(40);
			if (Director->GetFlowState() == EBattleFlowState::AwaitingCommand && !bSawUnleashEvent)
			{
				TestEqual(TEXT("Defend submitted awaiting Unleash"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
				AdvanceUntilCommandOrFinished(40);
			}
		}
		TestTrue(TEXT("Observed BossJudgmentUnleashed"), bSawUnleashEvent);
		TestTrue(TEXT("BossBanner warning cleared after Unleash"), bSawUnleashWarningCleared || !BossBanner->IsWarningVisible());
		TestTrue(TEXT("PopupLayer received SOVEREIGN JUDGMENT popup"), bSawUnleashPopup || PopupQueueHasText(TEXT("SOVEREIGN JUDGMENT!")));
		TestTrue(TEXT("Hero 0 took AoE Judgment damage"), Director->GetSimulation().GetCombatant(0).HP < PreUnleashHP0);
		TestTrue(TEXT("Hero 1 took AoE Judgment damage"), Director->GetSimulation().GetCombatant(1).HP < PreUnleashHP1);

		// 6. Push past 30% HP into Phase III (Eclipse) and defeat Sovereign
		for (int32 Turn = 0; Turn < 16 && Director->GetFlowState() != EBattleFlowState::Finished; ++Turn)
		{
			AdvanceUntilCommandOrFinished(40);
			if (Director->GetFlowState() == EBattleFlowState::AwaitingCommand)
			{
				TestEqual(TEXT("Attack submitted toward Phase III and Victory"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
				AdvanceUntilCommandOrFinished(40);
			}
		}

		TestTrue(TEXT("Observed BossPhaseShifted into Phase III"), bSawPhase3Event);
		TestTrue(TEXT("BossBanner displayed Phase III Eclipse"), bSawPhase3Banner || BossBanner->GetPhaseBadgeText().ToString() == TEXT("PHASE III • ECLIPSE"));
		TestTrue(TEXT("Sovereign 3D tint shifted to Eclipse royal-violet"), bSawPhase3Tint);
		TestTrue(TEXT("PopupLayer received PHASE III Eclipse popup"), bSawPhase3Popup || PopupQueueHasText(TEXT("PHASE III — Eclipse!")));

		TestEqual(TEXT("Sovereign defeated"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		TestTrue(TEXT("Campaign subsystem reports IsCampaignCleared true"), Sub->IsCampaignCleared());

		UBattleResultsWidget* ResultsWidget = HUD->GetResultsWidget();
		if (TestNotNull(TEXT("ResultsWidget valid"), ResultsWidget))
		{
			TestEqual(TEXT("Results title is SANCTUM RECLAIMED"), ResultsWidget->GetTitleText().ToString(), FString(TEXT("SANCTUM RECLAIMED")));
			const FString Details = ResultsWidget->GetDetailsText().ToString();
			TestTrue(TEXT("Results details contain Campaign Clear"), Details.Contains(TEXT("Campaign Clear")));
			TestTrue(TEXT("Results details contain Acquired Astral Crown"), Details.Contains(TEXT("Acquired Astral Crown!")));
		}

		// 7. Open Camp from Victory Results -> verify ★ SANCTUM CLEAR header, Save Slot ★ CLEAR badge, and Sovereign Rematch
		BattlePC->HandleConfirm(); // Selected button 1 = Camp & Party (no next encounter)
		UBattleCampWidget* CampWidget = HUD->GetCampWidget();
		if (TestNotNull(TEXT("CampWidget valid"), CampWidget))
		{
			TestTrue(TEXT("Camp title shows SANCTUM CLEAR badge"), CampWidget->GetTitleText().ToString().Contains(TEXT("★ SANCTUM CLEAR")));

			// Switch to SaveLoad tab (PartyChains -> SaveLoad via -1 wrap)
			BattlePC->SwitchCampTab(-1);
			TestEqual(TEXT("Camp switched to SaveLoad tab"), BattlePC->GetCampModel().GetActiveTab(), EBattleCampTab::SaveLoad);

			// Save to Slot 0 (Row 0, Sub 0 = Save)
			BattlePC->HandleConfirm();
			TestTrue(TEXT("Save slot 0 marked campaign cleared"), Sub->GetSlotSummary(0).bCampaignCleared);
			TestTrue(TEXT("Save slot 0 badge contains CLEAR tag"), CampWidget->GetRowBadgeText(0).ToString().Contains(TEXT("★ CLEAR")));

			// Switch to Encounters tab and launch Sovereign Rematch cleanly
			BattlePC->SwitchCampTab(-1);
			TestEqual(TEXT("Camp switched to Encounters tab"), BattlePC->GetCampModel().GetActiveTab(), EBattleCampTab::Encounters);
			BattlePC->HandleConfirm();
			AdvanceUntilCommandOrFinished(20);

			TestNotEqual(TEXT("Rematch battle active"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
			TestNotEqual(TEXT("Rematch battle started"), Director->GetSimulation().GetPhase(), EBattlePhase::NotStarted);
			TestEqual(TEXT("Rematch BossBanner reset to Phase I Astral"), BossBanner->GetPhaseBadgeText().ToString(), FString(TEXT("PHASE I • ASTRAL")));
			TestFalse(TEXT("Rematch BossBanner warning cleared"), BossBanner->IsWarningVisible());
		}
	});

	It(TEXT("keeps stationary apex Sovereign guardian non-aggro and pacifies field Threat after Campaign Clear"), [this]()
	{
		FScopedSovereignUserSettingsIsolation SettingsGuard;
		FScopedSovereignWorld TestWorld;
		if (!TestTrue(
			TEXT("Created field pacification test world"),
			TestWorld.Create(TEXT("/Engine/Maps/Entry?Game=/Script/AscendantGame.AscendantFieldGameMode?NoField"))))
		{
			return;
		}

		// 1. Stationary apex Sovereign guardian holds IdleYawDegrees=180, never proximity-aggros at Dist==0, and remains interactable
		FFieldGuardianSpec ApexSpec;
		ApexSpec.GuardianId = TEXT("Guardian_SanctumSovereign");
		ApexSpec.MatchingEncounterId = TEXT("SanctumSovereign");
		ApexSpec.EncounterIndex = 0;
		ApexSpec.PatrolStart = FVector(13150.0, 0.0, 480.0);
		ApexSpec.PatrolEnd = FVector(13150.0, 0.0, 480.0);
		ApexSpec.PatrolSpeed = 0.0f;
		ApexSpec.SightRadius = 0.0f;
		ApexSpec.EngageRadius = 0.0f;
		ApexSpec.IdleYawDegrees = 180.0f;

		AFieldGuardianActor* ApexGuardian = TestWorld.World->SpawnActor<AFieldGuardianActor>(
			ApexSpec.PatrolStart,
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("ApexGuardian spawned"), ApexGuardian))
		{
			return;
		}
		ApexGuardian->InitializeGuardian(ApexSpec, /*bInDefeated=*/false, /*bInUnlocked=*/true);
		TestTrue(
			TEXT("ApexGuardian initialized with yaw near 180 degrees"),
			FMath::Abs(FMath::FindDeltaAngleDegrees(ApexGuardian->GetActorRotation().Yaw, 180.0)) < 0.5);

		bool bTriggeredEngage = true;
		ApexGuardian->UpdateAlertAndPatrol(0.10f, ApexSpec.PatrolStart, /*bCanAggro=*/true, bTriggeredEngage);
		TestFalse(TEXT("Zero-radius ApexGuardian never triggers proximity engage at Dist 0"), bTriggeredEngage);
		TestTrue(
			TEXT("Stationary ApexGuardian holds IdleYawDegrees after patrol update"),
			FMath::Abs(FMath::FindDeltaAngleDegrees(ApexGuardian->GetActorRotation().Yaw, 180.0)) < 0.5);
		TestTrue(
			TEXT("Stationary ApexGuardian remains at dais throne position"),
			ApexGuardian->GetActorLocation().Equals(ApexSpec.PatrolStart, 0.5));
		TestTrue(TEXT("Stationary ApexGuardian CanInteract is true"), ApexGuardian->CanInteract());

		// 2. Mark campaign cleared -> walking 3000 cm in OuterSteps keeps Threat at 0 with Sanctum Reclaimed badge and zero roaming battles
		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			return;
		}
		UCampaignDefinition* Campaign = MakeSovereignFinaleCampaign();
		Sub->InitializeWithDefinition(Campaign);
		Sub->GetMutableStateForTesting().ClearedEncounters.Add(TEXT("SanctumSovereign"));
		TestTrue(TEXT("Campaign marked cleared"), Sub->IsCampaignCleared());

		AFieldPlayerController* FieldPC = TestWorld.World->SpawnActor<AFieldPlayerController>();
		const FVector OuterStepsStart(3200.0, 0.0, 240.0);
		AFieldHeroCharacter* FieldHero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			OuterStepsStart,
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("FieldPC spawned"), FieldPC) || !TestNotNull(TEXT("FieldHero spawned"), FieldHero))
		{
			return;
		}
		FieldPC->Possess(FieldHero);
		FieldPC->AdvanceFieldSimulationForTesting(0.05f);

		// Walk 3000 cm across OuterSteps (30 steps of 100 cm)
		for (int32 Step = 1; Step <= 30; ++Step)
		{
			FieldHero->SetActorLocation(OuterStepsStart + FVector(static_cast<double>(Step) * 100.0, 0.0, 0.0));
			FieldPC->AdvanceFieldSimulationForTesting(0.10f);
		}

		TestNearlyEqual(TEXT("Threat meter remains 0 after walking 3000 cm post-clear"), FieldPC->GetThreatModel().GetThreatMeter(), 0.0f);
		TestFalse(TEXT("No roaming battle triggered after Campaign Clear"), FieldPC->IsBattleTransitionActive());
		if (TestNotNull(TEXT("FieldHUD valid"), FieldPC->GetHUDWidget()))
		{
			TestEqual(
				TEXT("Field HUD threat badge reads Sanctum Reclaimed star"),
				FieldPC->GetHUDWidget()->GetThreatTierText().ToString(),
				FString(TEXT("Sanctum Reclaimed ★")));
			TestNearlyEqual(TEXT("Field HUD threat percent is 0"), FieldPC->GetHUDWidget()->GetThreatPercent(), 0.0f);
		}

		// Also verify Shrine rest preserves pacified badge
		FieldPC->HandleShrineInteract(nullptr);
		if (UFieldHUDWidget* FieldHUD = FieldPC->GetHUDWidget())
		{
			TestEqual(
				TEXT("Shrine rest preserves Sanctum Reclaimed badge"),
				FieldHUD->GetThreatTierText().ToString(),
				FString(TEXT("Sanctum Reclaimed ★")));
		}
	});
}

#endif
