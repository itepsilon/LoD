#include "Arena/BattleCombatantActor.h"
#include "Audio/BattleAudioCuePlanner.h"
#include "Audio/BattleAudioPlayer.h"
#include "Battle/BattleDirector.h"
#include "Battle/BattleEventPacing.h"
#include "Battle/BattleFlow.h"
#include "Blueprint/UserWidget.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/AscendantBattleGameMode.h"
#include "Misc/AutomationTest.h"
#include "UI/BattleCommandMenuModel.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UObject/Package.h"
#include "VFX/BattleVfxCuePlanner.h"
#include "VFX/BattleVfxPlayer.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedItemBattleWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create(const TCHAR* URLString = TEXT("/Engine/Maps/Entry?NoBattle"))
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
			FURL TravelURL(nullptr, URLString, TRAVEL_Absolute);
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

		~FScopedItemBattleWorld()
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
}

BEGIN_DEFINE_SPEC(FBattleItemCommandAndPresentationSpec, "Ascendant.Game.Battle.ItemsAndRevive", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleItemCommandAndPresentationSpec)

void FBattleItemCommandAndPresentationSpec::Define()
{
	It(TEXT("uses SunleafTonic and DawnsparkBalm in battle standing a defeated hero back up and recording Victory progression"), [this]()
	{
		FScopedItemBattleWorld TestWorld;
		if (!TestTrue(TEXT("Created world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc = AscendantTestFixtures::MakeTransientEncounter(2, 1, 7);
		Enc->Party[0]->MaxHP = 420;
		Enc->Party[0]->Attack = 450;
		Enc->Party[0]->Speed = 12;
		Enc->Party[1]->MaxHP = 240;
		Enc->Party[1]->Attack = 450;
		Enc->Party[1]->Speed = 40;
		Enc->Enemies[0]->MaxHP = 900;
		Enc->Enemies[0]->Attack = 240;
		Enc->Enemies[0]->Speed = 35;
		Enc->Enemies[0]->XPReward = 200;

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
		Campaign->AddStartingItem(Balm, 2);
		Campaign->AddHeroEntry(Enc->Party[0], { Enc->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc->Party[1], { Enc->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc, { Tonic }, { 1 });

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		Sub->InitializeWithDefinition(Campaign);
		// Start Hero 1 low so the fast enemy knocks them out
		Sub->GetMutableStateForTesting().Party[1].CurrentHP = 10;

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Enc;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		TestEqual(TEXT("GetItemDisplayName resolves Tonic"), Director->GetItemDisplayName(TEXT("SunleafTonic")).ToString(), FString(TEXT("Sunleaf Tonic")));

		auto AdvanceToAwaiting = [&]()
		{
			for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++S)
			{
				FakeNow += 0.033;
				TestWorld.Tick(0.033f);
			}
		};

		AdvanceToAwaiting();
		for (int32 Guard = 0; Guard < 6 && Director->GetSimulation().GetCombatant(0).IsAlive() && Director->GetSimulation().GetCombatant(1).IsAlive(); ++Guard)
		{
			Director->SubmitCommand(EBattleCommand::Defend);
			AdvanceToAwaiting();
		}

		const int32 FallenIdx = !Director->GetSimulation().GetCombatant(1).IsAlive() ? 1 : (!Director->GetSimulation().GetCombatant(0).IsAlive() ? 0 : INDEX_NONE);
		if (!TestTrue(TEXT("A party hero fell in battle"), FallenIdx != INDEX_NONE))
		{
			return;
		}
		ABattleCombatantActor* FallenActor = Director->GetCombatantActor(FallenIdx);
		TestTrue(TEXT("Fallen actor entered defeated visual state"), FallenActor && FallenActor->IsDefeatedVisual());

		// Find DawnsparkBalm slot index and revive fallen hero
		const TArray<FBattleInventorySlot>& Inv = Director->GetSimulation().GetInventory();
		const int32 BalmSlot = Inv.IndexOfByPredicate([](const FBattleInventorySlot& Slot) { return Slot.ItemId == TEXT("DawnsparkBalm"); });
		TestTrue(TEXT("DawnsparkBalm slot found"), BalmSlot != INDEX_NONE);
		TestEqual(TEXT("SubmitItemCommand revived fallen ally"), Director->SubmitItemCommand(BalmSlot, FallenIdx), ECommandResult::Ok);
		AdvanceToAwaiting();

		TestFalse(TEXT("Revived actor exited defeated visual state"), FallenActor && FallenActor->IsDefeatedVisual());
		TestTrue(TEXT("Revived combatant is alive in sim"), Director->GetSimulation().GetCombatant(FallenIdx).IsAlive());

		const UBattleAudioPlayer* Audio = Director->GetAudioPlayer();
		if (TestNotNull(TEXT("Audio player created"), Audio))
		{
			TestTrue(TEXT("Heal sound triggered on ItemUsed/Revived"), Audio->GetTriggeredCueCount(EBattleSoundCue::Heal) >= 2);
		}
		const UBattleVfxPlayer* Vfx = Director->GetVfxPlayer();
		if (TestNotNull(TEXT("Vfx player created"), Vfx))
		{
			TestTrue(TEXT("HealShimmer VFX triggered on Revived"), Vfx->GetTriggeredBurstCount(EBattleVfxCue::HealShimmer) >= 1);
		}

		// Ensure at least one hero is injured, use SunleafTonic, then win battle to verify Victory progression
		const int32 TonicSlot = Director->GetSimulation().GetInventory().IndexOfByPredicate(
			[](const FBattleInventorySlot& Slot) { return Slot.ItemId == TEXT("SunleafTonic"); });
		if (TestTrue(TEXT("SunleafTonic slot found"), TonicSlot != INDEX_NONE))
		{
			const int32 InjuredHero = (Director->GetSimulation().GetCombatant(FallenIdx).HP < Director->GetSimulation().GetCombatant(FallenIdx).Setup.Stats.MaxHP)
				? FallenIdx
				: (1 - FallenIdx);
			if (TestTrue(TEXT("SunleafTonic usable on injured hero"), Director->GetSimulation().CanUseItemOnTarget(TonicSlot, InjuredHero)))
			{
				const int32 HPBefore = Director->GetSimulation().GetCombatant(InjuredHero).HP;
				TestEqual(TEXT("SubmitItemCommand used SunleafTonic"), Director->SubmitItemCommand(TonicSlot, InjuredHero), ECommandResult::Ok);
				AdvanceToAwaiting();
				TestTrue(TEXT("SunleafTonic healed hero HP"), Director->GetSimulation().GetCombatant(InjuredHero).HP > HPBefore);
			}
		}

		// Boost attack or keep attacking with AutoStrike until Victory
		Director->ApplyAccessibility(0.0f, false, true);
		for (int32 TurnGuard = 0; TurnGuard < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++TurnGuard)
		{
			if (Director->GetFlowState() == EBattleFlowState::AwaitingCommand)
			{
				if (Director->GetSimulation().GetCombatant(2).IsAlive())
				{
					Director->SubmitCommand(EBattleCommand::Attack, 2);
				}
			}
			for (int32 Step = 0; Step < 25 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
			{
				FakeNow += 0.15;
				TestWorld.Tick(0.033f);
			}
		}

		TestEqual(TEXT("Battle reached Finished"), Director->GetFlowState(), EBattleFlowState::Finished);
		TestEqual(TEXT("Battle ended in Victory"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		TestTrue(TEXT("Director recorded campaign Victory summary"), Director->HasCampaignVictorySummary());
		TestEqual(TEXT("Victory summary earned 200 XP"), Director->GetLastVictorySummary().EarnedXP, 200);
		TestTrue(TEXT("OuterSteps marked cleared"), Sub->GetState().ClearedEncounters.Contains(TEXT("OuterSteps")));
	});

	It(TEXT("launches unlocked campaign encounters renders item command widget steps and toggles GameMode bUseCampaignState"), [this]()
	{
		FScopedItemBattleWorld TestWorld;
		if (!TestTrue(TEXT("Created world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc0 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 11);
		Enc0->Enemies[0]->MaxHP = 30;
		Enc0->Enemies[0]->XPReward = 200;

		UBattleEncounterDefinition* Enc1 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 13);
		Enc1->Party = Enc0->Party;
		Enc1->Enemies[0]->MaxHP = 400;
		Enc1->Enemies[0]->XPReward = 320;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, {}, {});
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc1, {}, {});

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		Sub->InitializeWithDefinition(Campaign);
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 120;

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		TestFalse(TEXT("Raw spawned director defaults bUseCampaignState to false"), Director->bUseCampaignState);
		Director->Pacing = FBattleEventPacing::Instant();
		TestFalse(TEXT("Locked encounter 1 rejected before clearing 0"), Director->LaunchCampaignEncounter(1));
		TestTrue(TEXT("Unlocked encounter 0 launches"), Director->LaunchCampaignEncounter(0));
		TestTrue(TEXT("LaunchCampaignEncounter enabled bUseCampaignState"), Director->bUseCampaignState);

		// Render ChooseItem and ChooseAllyTarget in UBattleCommandMenuWidget cleanly with and without custom ItemNameOf
		UBattleCommandMenuWidget* MenuWidget = CreateWidget<UBattleCommandMenuWidget>(TestWorld.World, UBattleCommandMenuWidget::StaticClass());
		if (TestNotNull(TEXT("MenuWidget created"), MenuWidget))
		{
			FBattleCommandMenuModel Menu;
			Menu.Open(Director->GetSimulation());
			Menu.SelectIndex(2); // Item
			Menu.Confirm(Director->GetSimulation());
			TestEqual(TEXT("Menu in ChooseItem"), Menu.GetStep(), EBattleMenuStep::ChooseItem);
			MenuWidget->ShowModel(
				Menu,
				[Director](int32 Idx) { return Director->GetCombatantName(Idx); },
				[Director](FName ItemId) { return Director->GetItemDisplayName(ItemId); });
			TestEqual(TEXT("Widget visible in ChooseItem"), MenuWidget->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

			Menu.Confirm(Director->GetSimulation());
			TestEqual(TEXT("Menu in ChooseAllyTarget"), Menu.GetStep(), EBattleMenuStep::ChooseAllyTarget);
			MenuWidget->ShowModel(Menu, [Director](int32 Idx) { return Director->GetCombatantName(Idx); });
			TestEqual(TEXT("Widget visible in ChooseAllyTarget"), MenuWidget->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		}

		// Win encounter 0 so encounter 1 unlocks, then launch encounter 1
		double FakeNow = 10.0;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		Director->ApplyAccessibility(0.0f, false, true);
		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		for (int32 Step = 0; Step < 30 && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}
		TestTrue(TEXT("Encounter 0 won"), Director->HasCampaignVictorySummary());
		TestTrue(TEXT("Encounter 1 now launches via LaunchCampaignEncounter"), Director->LaunchCampaignEncounter(1));
		TestTrue(TEXT("Director switched to Enc1"), Director->Encounter == Enc1);

		// Verify AscendantBattleGameMode URL option rules for bUseCampaignState
		{
			FScopedItemBattleWorld CampaignModeWorld;
			if (TestTrue(TEXT("Created default GameMode world"), CampaignModeWorld.Create(TEXT("/Engine/Maps/Entry"))))
			{
				const AAscendantBattleGameMode* GM = CampaignModeWorld.World->GetAuthGameMode<AAscendantBattleGameMode>();
				if (TestNotNull(TEXT("Default GameMode spawned"), GM))
				{
					const ABattleDirector* GMDir = GM->GetDirector();
					if (TestNotNull(TEXT("Default GameMode director spawned"), GMDir))
					{
						TestTrue(TEXT("Default GameMode enables bUseCampaignState"), GMDir->bUseCampaignState);
					}
				}
			}
		}
		{
			FScopedItemBattleWorld NoCampaignWorld;
			if (TestTrue(TEXT("Created NoCampaign GameMode world"), NoCampaignWorld.Create(TEXT("/Engine/Maps/Entry?NoCampaign"))))
			{
				const AAscendantBattleGameMode* GM = NoCampaignWorld.World->GetAuthGameMode<AAscendantBattleGameMode>();
				if (TestNotNull(TEXT("NoCampaign GameMode spawned"), GM))
				{
					const ABattleDirector* GMDir = GM->GetDirector();
					if (TestNotNull(TEXT("NoCampaign GameMode director spawned"), GMDir))
					{
						TestFalse(TEXT("NoCampaign disables bUseCampaignState"), GMDir->bUseCampaignState);
					}
				}
			}
		}
		{
			FScopedItemBattleWorld AutoPlayWorld;
			if (TestTrue(TEXT("Created AutoPlay GameMode world"), AutoPlayWorld.Create(TEXT("/Engine/Maps/Entry?AutoPlay=1"))))
			{
				const AAscendantBattleGameMode* GM = AutoPlayWorld.World->GetAuthGameMode<AAscendantBattleGameMode>();
				if (TestNotNull(TEXT("AutoPlay GameMode spawned"), GM))
				{
					const ABattleDirector* GMDir = GM->GetDirector();
					if (TestNotNull(TEXT("AutoPlay GameMode director spawned"), GMDir))
					{
						TestFalse(TEXT("AutoPlay disables bUseCampaignState"), GMDir->bUseCampaignState);
					}
				}
			}
		}
	});

	It(TEXT("paces ItemUsed and Revived events and maps audio VFX and anim revive cues"), [this]()
	{
		const FBattleEventPacing DefaultPacing;
		TestNearlyEqual(TEXT("ItemUsed pacing 0x55s"), DefaultPacing.MinDuration(EBattleEventType::ItemUsed), 0.55f, 1e-4f);
		TestNearlyEqual(TEXT("Revived pacing 0x70s"), DefaultPacing.MinDuration(EBattleEventType::Revived), 0.70f, 1e-4f);

		const FBattleEventPacing InstantPacing = FBattleEventPacing::Instant();
		TestNearlyEqual(TEXT("Instant ItemUsed pacing is 0"), InstantPacing.MinDuration(EBattleEventType::ItemUsed), 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Instant Revived pacing is 0"), InstantPacing.MinDuration(EBattleEventType::Revived), 0.0f, 1e-4f);

		FBattleAnimPlanner Planner;
		Planner.Reset();
		Planner.NotifyDefeat();
		Planner.Tick(0.70f, false);
		TestEqual(TEXT("Defeat enters DefeatCollapse"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DefeatCollapse);
		Planner.NotifyRevive();
		TestEqual(TEXT("NotifyRevive returns to Idle"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::Idle);
		TestTrue(TEXT("Idle pose loops after revive"), Planner.GetCurrentSample().bActiveLooping);

		FBattleSimulation Sim;
		Sim.Start(AscendantTestFixtures::MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		FBattleAudioCuePlanner AudioPlanner;
		TArray<FBattleSoundRequest> Sounds;

		FBattleEvent ItemEvt;
		ItemEvt.Type = EBattleEventType::ItemUsed;
		ItemEvt.Source = 0;
		ItemEvt.Target = 0;
		AudioPlanner.PlanForEvent(ItemEvt, Sim, Sounds);
		if (TestEqual(TEXT("ItemUsed emits one sound"), Sounds.Num(), 1))
		{
			TestEqual(TEXT("ItemUsed cue is Heal"), Sounds[0].Cue, EBattleSoundCue::Heal);
			TestNearlyEqual(TEXT("ItemUsed volume 0x85"), Sounds[0].VolumeMultiplier, 0.85f, 1e-4f);
		}

		Sounds.Reset();
		FBattleEvent ReviveEvt;
		ReviveEvt.Type = EBattleEventType::Revived;
		ReviveEvt.Source = 0;
		ReviveEvt.Target = 0;
		ReviveEvt.Amount = 150;
		AudioPlanner.PlanForEvent(ReviveEvt, Sim, Sounds);
		if (TestEqual(TEXT("Revived emits one sound"), Sounds.Num(), 1))
		{
			TestEqual(TEXT("Revived cue is Heal"), Sounds[0].Cue, EBattleSoundCue::Heal);
			TestNearlyEqual(TEXT("Revived volume 1x0"), Sounds[0].VolumeMultiplier, 1.0f, 1e-4f);
			TestNearlyEqual(TEXT("Revived pitch 1x15"), Sounds[0].PitchMultiplier, 1.15f, 1e-4f);
		}

		TArray<FBattleVfxCombatantAnchor> Anchors;
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 0.0, 0.0), FVector(-300.0, 0.0, 135.0), FLinearColor::Red });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 135.0), FLinearColor::Blue });
		FBattleVfxCuePlanner VfxPlanner;
		VfxPlanner.Reset(2);
		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> Auras;
		VfxPlanner.PlanForEvent(ReviveEvt, Sim, Anchors, Bursts, Auras);
		if (TestEqual(TEXT("Revived emits one VFX burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Revived burst is HealShimmer"), Bursts[0].Cue, EBattleVfxCue::HealShimmer);
			TestNearlyEqual(TEXT("Revived burst scale 1x25"), Bursts[0].Scale, 1.25f, 1e-4f);
			TestEqual(TEXT("Revived burst target is 0"), Bursts[0].TargetCombatant, 0);
		}
	});
}

#endif
