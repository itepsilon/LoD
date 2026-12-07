#include "Arena/BattleArena.h"
#include "Arena/BattleCameraRig.h"
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Cinematics/BattleCinematicPlayer.h"
#include "Cinematics/BattleSequenceSeedLibrary.h"
#include "Data/BattleArenaTheme.h"
#include "Data/BattleJuiceTheme.h"
#include "Game/BattlePlayerController.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleHUDWidget.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "LevelSequence.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedCineTestWorld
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

		void Tick(float DeltaSeconds)
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}

		~FScopedCineTestWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				World->RemoveFromRoot();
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

	UBattleArenaTheme* MakeTransientArenaTheme()
	{
		UBattleArenaTheme* Theme = NewObject<UBattleArenaTheme>(GetTransientPackage());
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		Theme->SetMeshes(Cylinder, Cylinder, Cube, Cube, Cube, Cube, Cube);
		Theme->SetMaterials(Mat, Mat, Mat);
		return Theme;
	}

	struct FScopedAscendModeRestore
	{
		UAscendantUserSettings* Settings = nullptr;
		EAscendCinematicMode SavedMode = EAscendCinematicMode::Full;

		explicit FScopedAscendModeRestore(EAscendCinematicMode InMode)
			: Settings(UAscendantUserSettings::Get())
		{
			if (Settings)
			{
				SavedMode = Settings->GetAscendCinematicMode();
				Settings->SetAscendCinematicMode(InMode);
			}
		}

		~FScopedAscendModeRestore()
		{
			if (Settings)
			{
				Settings->SetAscendCinematicMode(SavedMode);
			}
		}
	};
}

BEGIN_DEFINE_SPEC(FBattleCinematicAndArenaWorldSpec, "Ascendant.Game.Battle.CinematicsAndArena", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCinematicAndArenaWorldSpec)

void FBattleCinematicAndArenaWorldSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("plays Sequencer Ascension cinematic shows letterbox dims arena sky and skips cleanly on Confirm"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created test world"), TestWorld.Create()))
		{
			return;
		}

		UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get();
		const EAscendCinematicMode SavedMode = UserSettings ? UserSettings->GetAscendCinematicMode() : EAscendCinematicMode::Full;
		if (UserSettings)
		{
			UserSettings->SetAscendCinematicMode(EAscendCinematicMode::Full);
		}

		ULevelSequence* HeroSeq = NewObject<ULevelSequence>(GetTransientPackage());
		UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(HeroSeq, EBattleAscendCameraProfile::Rhen);

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 21);
		// Give hero fast 1-beat 100-SP chain so 1 attack fills Spirit to 100
		Encounter->Party[0]->ChainStrikes[0]->Beats.SetNum(1);
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].TargetTime = 0.50;
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].SpiritGain = 100;
		Encounter->Party[0]->SetAscendSequenceOverride(HeroSeq);
		Encounter->Enemies[0]->MaxHP = 900;
		Encounter->SetArenaTheme(MakeTransientArenaTheme());

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 50.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->Pacing.Ascended = 2.60f;
		Director->bAutoPlay = false;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("PC spawned"), PC) || !TestNotNull(TEXT("Arena spawned"), Director->GetArena()))
		{
			if (UserSettings)
			{
				UserSettings->SetAscendCinematicMode(SavedMode);
			}
			return;
		}

		UBattleHUDWidget* Hud = PC->GetHUDWidget();
		if (!Hud)
		{
			Hud = CreateWidget<UBattleHUDWidget>(TestWorld.World);
			if (Hud)
			{
				Hud->BindDirector(Director);
			}
		}
		if (!TestNotNull(TEXT("HUD widget ready"), Hud))
		{
			if (UserSettings)
			{
				UserSettings->SetAscendCinematicMode(SavedMode);
			}
			return;
		}

		TestTrue(TEXT("Arena uses themed Nanite assembly"), Director->GetArena()->IsUsingArenaTheme());
		TestEqual(TEXT("Arena spawned 10 columns"), Director->GetArena()->GetColumnInstanceCount(), 10);
		TestEqual(TEXT("Arena spawned 6 brazier lights"), Director->GetArena()->GetBrazierLightCount(), 6);
		TestEqual(TEXT("CinematicPlayer preloaded 1 sequence"), Director->GetCinematicPlayer()->GetPreloadedSequenceCount(), 1);

		// Reach hero turn 1 -> Attack -> land beat to gain 100 SP
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 60.0;
		TestWorld.Tick(0.016f);
		Director->StrikePressedAt(60.50);

		for (int32 Step = 0; Step < 30 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Hero reached turn 2 with full SP"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		// Submit Ascend -> triggers Sequencer cinematic, presentation hold, letterbox, and reactive arena mood
		TestEqual(TEXT("Ascend submitted"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);

		TestTrue(TEXT("Cinematic active after Ascended event"), Director->IsCinematicActive());
		TestEqual(TEXT("Flow held in Presenting during cinematic"), Director->GetFlowState(), EBattleFlowState::Presenting);
		TestEqual(TEXT("Active sequence is HeroSeq"), Director->GetCinematicPlayer()->GetActiveSequence(), HeroSeq);
		TestTrue(TEXT("HUD letterbox visible during cinematic"), Hud->IsLetterboxVisible());

		FakeNow += 0.30;
		TestWorld.Tick(0.30f);
		TestTrue(TEXT("Arena Ascension mood ramps up"), Director->GetArena()->GetAscensionMoodAlpha() > 0.40f);

		// Pressing Confirm on ABattlePlayerController skips the active cinematic immediately and releases the hold!
		PC->HandleConfirm();
		TestFalse(TEXT("Cinematic stopped on Confirm skip"), Director->IsCinematicActive());
		TestFalse(TEXT("HUD letterbox hidden after skip"), Hud->IsLetterboxVisible());

		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Battle resumed to AwaitingCommand after skip"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		// Arena mood remains active while the hero's 3 Ascended turns are active
		TestTrue(TEXT("Arena mood stays active while hero is Ascended"), Director->GetArena()->GetAscensionMoodAlpha() > 0.40f);

		if (UserSettings)
		{
			UserSettings->SetAscendCinematicMode(SavedMode);
		}
	});

	It(TEXT("preserves grey-box arena fallback when ArenaTheme is unset and cleans up active cinematic on RestartBattle"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created fallback world"), TestWorld.Create()))
		{
			return;
		}

		UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get();
		const EAscendCinematicMode SavedMode = UserSettings ? UserSettings->GetAscendCinematicMode() : EAscendCinematicMode::Full;
		if (UserSettings)
		{
			UserSettings->SetAscendCinematicMode(EAscendCinematicMode::Full);
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = MakeTransientEncounter(1, 1, 9);
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		if (!TestNotNull(TEXT("Arena spawned"), Director->GetArena()))
		{
			if (UserSettings)
			{
				UserSettings->SetAscendCinematicMode(SavedMode);
			}
			return;
		}
		TestFalse(TEXT("Arena stays in grey-box fallback when ArenaTheme is null"), Director->GetArena()->IsUsingArenaTheme());
		TestEqual(TEXT("Grey-box arena has 0 themed columns"), Director->GetArena()->GetColumnInstanceCount(), 0);
		TestEqual(TEXT("Grey-box arena has 0 brazier lights"), Director->GetArena()->GetBrazierLightCount(), 0);

		Director->RestartBattle();
		TestFalse(TEXT("No active cinematic after RestartBattle"), Director->IsCinematicActive());

		// Now switch to themed encounter, enter an active cinematic, and verify RestartBattle cleans up cleanly without duplicating instances
		ULevelSequence* HeroSeq = NewObject<ULevelSequence>(GetTransientPackage());
		UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(HeroSeq, EBattleAscendCameraProfile::Default);

		UBattleEncounterDefinition* ThemedEncounter = MakeTransientEncounter(1, 1, 33);
		ThemedEncounter->Party[0]->ChainStrikes[0]->Beats.SetNum(1);
		ThemedEncounter->Party[0]->ChainStrikes[0]->Beats[0].TargetTime = 0.50;
		ThemedEncounter->Party[0]->ChainStrikes[0]->Beats[0].SpiritGain = 100;
		ThemedEncounter->Party[0]->SetAscendSequenceOverride(HeroSeq);
		ThemedEncounter->Enemies[0]->MaxHP = 900;
		ThemedEncounter->SetArenaTheme(MakeTransientArenaTheme());

		Director->Encounter = ThemedEncounter;
		Director->Pacing.Ascended = 2.60f;
		TestTrue(TEXT("Themed StartBattle succeeded"), Director->StartBattle());

		UBattleHUDWidget* Hud = CreateWidget<UBattleHUDWidget>(TestWorld.World);
		if (!TestNotNull(TEXT("HUD created"), Hud))
		{
			if (UserSettings)
			{
				UserSettings->SetAscendCinematicMode(SavedMode);
			}
			return;
		}
		Hud->BindDirector(Director);

		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 20.0;
		TestWorld.Tick(0.016f);
		Director->StrikePressedAt(20.50);

		for (int32 Step = 0; Step < 30 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Hero reached turn 2"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		TestEqual(TEXT("Ascend submitted"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestTrue(TEXT("Cinematic active before RestartBattle"), Director->IsCinematicActive());
		TestTrue(TEXT("Letterbox visible before RestartBattle"), Hud->IsLetterboxVisible());

		Director->RestartBattle();
		TestFalse(TEXT("Cinematic stopped by RestartBattle"), Director->IsCinematicActive());
		TestFalse(TEXT("Letterbox hidden by RestartBattle"), Hud->IsLetterboxVisible());
		TestEqual(TEXT("Arena still has exactly 10 columns after RestartBattle"), Director->GetArena()->GetColumnInstanceCount(), 10);
		TestEqual(TEXT("Arena still has exactly 6 brazier lights after RestartBattle"), Director->GetArena()->GetBrazierLightCount(), 6);

		FakeNow += 0.033;
		TestWorld.Tick(0.033f);
		TestEqual(TEXT("Flow reached AwaitingCommand with zero leaked holds"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		if (UserSettings)
		{
			UserSettings->SetAscendCinematicMode(SavedMode);
		}
	});

	It(TEXT("skips active cinematic on Back and hides letterbox cleanly"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created Back skip test world"), TestWorld.Create()))
		{
			return;
		}
		FScopedAscendModeRestore ModeGuard(EAscendCinematicMode::Full);

		ULevelSequence* HeroSeq = NewObject<ULevelSequence>(GetTransientPackage());
		UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(HeroSeq, EBattleAscendCameraProfile::Iselle);

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 51);
		Encounter->Party[0]->ChainStrikes[0]->Beats.SetNum(1);
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].TargetTime = 0.50;
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].SpiritGain = 100;
		Encounter->Party[0]->SetAscendSequenceOverride(HeroSeq);
		Encounter->Enemies[0]->MaxHP = 900;
		Encounter->SetArenaTheme(MakeTransientArenaTheme());

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->Pacing.Ascended = 2.60f;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("PC spawned"), PC))
		{
			return;
		}
		UBattleHUDWidget* Hud = PC->GetHUDWidget();
		if (!Hud)
		{
			Hud = CreateWidget<UBattleHUDWidget>(TestWorld.World);
			if (Hud)
			{
				Hud->BindDirector(Director);
			}
		}
		if (!TestNotNull(TEXT("HUD ready"), Hud))
		{
			return;
		}

		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 20.0;
		TestWorld.Tick(0.016f);
		Director->StrikePressedAt(20.50);
		for (int32 Step = 0; Step < 30 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Hero ready to Ascend"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		TestEqual(TEXT("Ascend submitted"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestTrue(TEXT("Cinematic active before HandleBack"), Director->IsCinematicActive());
		TestTrue(TEXT("Letterbox visible before HandleBack"), Hud->IsLetterboxVisible());

		PC->HandleBack();
		TestFalse(TEXT("Cinematic stopped on HandleBack"), Director->IsCinematicActive());
		TestFalse(TEXT("Letterbox hidden on HandleBack"), Hud->IsLetterboxVisible());

		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Flow resumed to AwaitingCommand after HandleBack"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestEqual(TEXT("PC ViewTarget restored to CameraRig after HandleBack"), PC->GetViewTarget(), static_cast<AActor*>(Director->GetCameraRig()));
	});

	It(TEXT("plays Short mode to natural completion under 1550 ms and restores camera view target"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created Short mode test world"), TestWorld.Create()))
		{
			return;
		}
		FScopedAscendModeRestore ModeGuard(EAscendCinematicMode::Short);

		ULevelSequence* HeroSeq = NewObject<ULevelSequence>(GetTransientPackage());
		UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(HeroSeq, EBattleAscendCameraProfile::Brannoc);

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 61);
		Encounter->Party[0]->ChainStrikes[0]->Beats.SetNum(1);
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].TargetTime = 0.50;
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].SpiritGain = 100;
		Encounter->Party[0]->SetAscendSequenceOverride(HeroSeq);
		Encounter->Enemies[0]->MaxHP = 900;
		Encounter->SetArenaTheme(MakeTransientArenaTheme());

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->Pacing.Ascended = 2.60f;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("PC spawned"), PC))
		{
			return;
		}
		UBattleHUDWidget* Hud = PC->GetHUDWidget();
		if (!Hud)
		{
			Hud = CreateWidget<UBattleHUDWidget>(TestWorld.World);
			if (Hud)
			{
				Hud->BindDirector(Director);
			}
		}
		if (!TestNotNull(TEXT("HUD ready"), Hud))
		{
			return;
		}

		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 20.0;
		TestWorld.Tick(0.016f);
		Director->StrikePressedAt(20.50);
		for (int32 Step = 0; Step < 30 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Hero ready to Ascend in Short mode"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		TestEqual(TEXT("Ascend submitted in Short mode"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestTrue(TEXT("Short mode activates Sequencer cinematic"), Director->IsCinematicActive());
		TestTrue(TEXT("Short mode shows letterbox"), Hud->IsLetterboxVisible());

		constexpr float Dt = 0.033f;
		float ElapsedTicks = 0.0f;
		while (ElapsedTicks < 2.20f && Director->GetFlowState() != EBattleFlowState::AwaitingCommand)
		{
			FakeNow += Dt;
			TestWorld.Tick(Dt);
			ElapsedTicks += Dt;
		}

		TestFalse(TEXT("Short mode finished naturally without manual skip"), Director->IsCinematicActive());
		TestFalse(TEXT("Letterbox hidden after natural Short mode finish"), Hud->IsLetterboxVisible());
		TestEqual(TEXT("Flow returned to AwaitingCommand after Short mode"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestTrue(TEXT("Short mode finished in under 1550 ms"), ElapsedTicks < 1.55f);
		TestEqual(TEXT("PC ViewTarget matches CameraRig after Short mode"), PC->GetViewTarget(), static_cast<AActor*>(Director->GetCameraRig()));
	});

	It(TEXT("completes Off mode compact 550 ms hold without letterbox or stalling at Ascended pacing"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created Off mode test world"), TestWorld.Create()))
		{
			return;
		}
		FScopedAscendModeRestore ModeGuard(EAscendCinematicMode::Off);

		ULevelSequence* HeroSeq = NewObject<ULevelSequence>(GetTransientPackage());
		UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(HeroSeq, EBattleAscendCameraProfile::Default);

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 71);
		Encounter->Party[0]->ChainStrikes[0]->Beats.SetNum(1);
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].TargetTime = 0.50;
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].SpiritGain = 100;
		Encounter->Party[0]->SetAscendSequenceOverride(HeroSeq);
		Encounter->Enemies[0]->MaxHP = 900;
		Encounter->SetArenaTheme(MakeTransientArenaTheme());

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->Pacing.Ascended = 1.60f;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		UBattleHUDWidget* Hud = CreateWidget<UBattleHUDWidget>(TestWorld.World);
		if (!TestNotNull(TEXT("HUD created"), Hud))
		{
			return;
		}
		Hud->BindDirector(Director);

		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 20.0;
		TestWorld.Tick(0.016f);
		Director->StrikePressedAt(20.50);
		for (int32 Step = 0; Step < 30 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Hero ready to Ascend in Off mode"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		TestEqual(TEXT("Ascend submitted in Off mode"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);

		TestFalse(TEXT("Off mode does not activate Sequencer cinematic"), Director->IsCinematicActive());
		TestFalse(TEXT("Off mode does not show letterbox"), Hud->IsLetterboxVisible());
		TestEqual(TEXT("Off mode holds briefly in Presenting for compact burst"), Director->GetFlowState(), EBattleFlowState::Presenting);

		constexpr float Dt = 0.025f;
		float ElapsedTicks = 0.0f;
		while (ElapsedTicks < 1.20f && Director->GetFlowState() != EBattleFlowState::AwaitingCommand)
		{
			FakeNow += Dt;
			TestWorld.Tick(Dt);
			ElapsedTicks += Dt;
		}

		TestEqual(TEXT("Off mode resumed AwaitingCommand after compact hold"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestTrue(TEXT("Off mode finished compact hold within 700 ms instead of 1600 ms stall"), ElapsedTicks <= 0.70f);
		TestFalse(TEXT("Off mode never showed letterbox"), Hud->IsLetterboxVisible());
	});

	It(TEXT("tracks multi-hero Ascension mood tint priority and snaps alpha to zero on RestartBattle"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created multi-hero mood test world"), TestWorld.Create()))
		{
			return;
		}
		FScopedAscendModeRestore ModeGuard(EAscendCinematicMode::Off);

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(2, 1, 81);
		const FLinearColor Hero0Tint(0.92f, 0.22f, 0.18f, 1.0f);
		const FLinearColor Hero1Tint(0.14f, 0.78f, 0.86f, 1.0f);
		Encounter->Party[0]->Visual.Tint = Hero0Tint;
		Encounter->Party[1]->Visual.Tint = Hero1Tint;
		for (int32 HeroIdx = 0; HeroIdx < 2; ++HeroIdx)
		{
			Encounter->Party[HeroIdx]->ChainStrikes[0]->Beats.SetNum(1);
			Encounter->Party[HeroIdx]->ChainStrikes[0]->Beats[0].TargetTime = 0.50;
			Encounter->Party[HeroIdx]->ChainStrikes[0]->Beats[0].SpiritGain = 100;
		}
		Encounter->Enemies[0]->MaxHP = 2500;
		Encounter->SetArenaTheme(MakeTransientArenaTheme());

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->Pacing.Ascended = 0.55f;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		const int32 EnemyIdx = 2;
		bool bHero0Ascended = false;
		bool bHero1Ascended = false;
		for (int32 Turn = 0; Turn < 12 && !bHero1Ascended; ++Turn)
		{
			for (int32 Step = 0; Step < 40 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
			{
				FakeNow += 0.033;
				TestWorld.Tick(0.033f);
			}
			if (Director->GetFlowState() != EBattleFlowState::AwaitingCommand)
			{
				break;
			}

			const FBattleSimulation& Sim = Director->GetSimulation();
			const int32 ActiveIdx = Sim.GetActiveCombatant();
			const FCombatantState& ActiveState = Sim.GetCombatant(ActiveIdx);
			if (ActiveState.Spirit < BattleRules::MaxSpirit && !ActiveState.IsAscended())
			{
				TestEqual(TEXT("Hero attacks to build 100 SP"), Director->SubmitCommand(EBattleCommand::Attack, EnemyIdx), ECommandResult::Ok);
				FakeNow += 1.0;
				TestWorld.Tick(0.016f);
				Director->StrikePressedAt(FakeNow + 0.50);
			}
			else if (!ActiveState.IsAscended() && ActiveState.Spirit >= BattleRules::MaxSpirit)
			{
				TestEqual(TEXT("Hero submits Ascend"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
				FakeNow += 0.016;
				TestWorld.Tick(0.016f);
				if (ActiveIdx == 0)
				{
					bHero0Ascended = true;
				}
				else if (ActiveIdx == 1)
				{
					bHero1Ascended = true;
				}
			}
			else
			{
				TestEqual(TEXT("Ascended Hero0 defends so Hero1 can Ascend"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
			}
		}

		TestTrue(TEXT("Hero 0 ascended"), bHero0Ascended);
		TestTrue(TEXT("Hero 1 ascended while Hero 0 still Ascended"), bHero1Ascended);
		TestTrue(TEXT("Hero 0 remains Ascended"), Director->GetSimulation().GetCombatant(0).IsAscended());
		TestTrue(TEXT("Hero 1 is Ascended"), Director->GetSimulation().GetCombatant(1).IsAscended());

		// Tick enough for mood alpha to ramp up and verify Arena accent matches Hero 1's tint
		FakeNow += 0.30;
		TestWorld.Tick(0.30f);
		TestTrue(TEXT("Arena mood alpha ramped above 0x40"), Director->GetArena()->GetAscensionMoodAlpha() > 0.40f);
		const FLinearColor ExpectedHero1Tint = Director->GetCombatantActor(1)->GetBaseTint();
		TestTrue(
			TEXT("Arena Ascension accent updated to Hero 1 tint"),
			Director->GetArena()->GetAscensionAccentColor().Equals(ExpectedHero1Tint, 1e-3f));

		Director->RestartBattle();
		TestNearlyEqual(
			TEXT("RestartBattle snaps Arena AscensionMoodAlpha immediately to zero"),
			Director->GetArena()->GetAscensionMoodAlpha(),
			0.0f,
			1e-5f);
	});
}

#endif
