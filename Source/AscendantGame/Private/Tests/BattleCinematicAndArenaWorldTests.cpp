#include "Arena/BattleArena.h"
#include "Arena/BattleCameraRig.h"
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Cinematics/BattleCinematicPlayer.h"
#include "Cinematics/BattleSequenceSeedLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BattleArenaTheme.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "Game/BattlePlayerController.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleHUDWidget.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "LevelSequence.h"
#include "Materials/MaterialInstanceDynamic.h"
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
		UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(HeroSeq, EBattleAscendCameraProfile::Dart);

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

	It(TEXT("preserves authored mesh material slots during hit flash and ascension when bUseAuthoredMeshMaterials is true"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created authored material test world"), TestWorld.Create()))
		{
			return;
		}

		UCombatantDefinition* HeroDef = NewObject<UCombatantDefinition>(GetTransientPackage());
		TestFalse(TEXT("bUseAuthoredMeshMaterials defaults to false"), HeroDef->Visual.bUseAuthoredMeshMaterials);
		HeroDef->SetVisualUseAuthoredMeshMaterials(true);
		TestTrue(TEXT("SetVisualUseAuthoredMeshMaterials enables authored mesh materials"), HeroDef->Visual.bUseAuthoredMeshMaterials);

		USkeletalMesh* HumanoidMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Humanoid/SKM_Humanoid.SKM_Humanoid"));
		if (!TestNotNull(TEXT("SKM_Humanoid loaded"), HumanoidMesh))
		{
			return;
		}
		UStaticMesh* BroadbladeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Weapons/SM_Weapon_Broadblade.SM_Weapon_Broadblade"));

		FLinearColor ExpectedAuthoredBaseColor(0.55f, 0.55f, 0.60f, 1.0f);
		if (HumanoidMesh->GetMaterials().Num() > 0 && HumanoidMesh->GetMaterials()[0].MaterialInterface != nullptr)
		{
			HumanoidMesh->GetMaterials()[0].MaterialInterface->GetVectorParameterValue(
				FMaterialParameterInfo(TEXT("BaseColor")),
				ExpectedAuthoredBaseColor);
		}

		const FLinearColor DistinctBodyTint(0.92f, 0.14f, 0.18f, 1.0f);
		const FLinearColor DistinctWeaponTint(0.96f, 0.78f, 0.24f, 1.0f);
		const FLinearColor PhaseOverrideBodyTint(0.24f, 0.12f, 0.88f, 1.0f);
		const FLinearColor PhaseOverrideWeaponTint(0.75f, 0.25f, 0.92f, 1.0f);
		TestFalse(
			TEXT("DistinctBodyTint differs from SKM_Humanoid authored BaseColor"),
			DistinctBodyTint.Equals(ExpectedAuthoredBaseColor, 1e-2f));

		FCombatantVisualSpec AuthoredVisual;
		AuthoredVisual.SkeletalMesh = HumanoidMesh;
		AuthoredVisual.Tint = DistinctBodyTint;
		AuthoredVisual.WeaponMesh = BroadbladeMesh;
		AuthoredVisual.WeaponTint = DistinctWeaponTint;
		AuthoredVisual.bUseAuthoredMeshMaterials = true;

		ABattleCombatantActor* AuthoredActor = TestWorld.World->SpawnActor<ABattleCombatantActor>();
		if (!TestNotNull(TEXT("Authored combatant actor spawned"), AuthoredActor))
		{
			return;
		}
		AuthoredActor->InitializeCombatant(0, EBattleSide::Party, AuthoredVisual, FTransform::Identity);
		TestTrue(TEXT("Authored actor reports IsUsingAuthoredMeshMaterials true"), AuthoredActor->IsUsingAuthoredMeshMaterials());
		TestTrue(TEXT("Authored actor created at least one body material slot"), AuthoredActor->GetBodyMaterialSlotCount() >= 1);

		USkeletalMeshComponent* AuthoredSkelComp = AuthoredActor->FindComponentByClass<USkeletalMeshComponent>();
		UMaterialInstanceDynamic* AuthoredSlotMid = AuthoredSkelComp ? Cast<UMaterialInstanceDynamic>(AuthoredSkelComp->GetMaterial(0)) : nullptr;
		if (!TestNotNull(TEXT("Authored actor slot 0 MID created"), AuthoredSlotMid))
		{
			return;
		}

		FLinearColor AuthoredBaseColor = FLinearColor::Black;
		const bool bHasBaseColor = AuthoredSlotMid->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), AuthoredBaseColor);
		TestTrue(TEXT("Authored slot MID exposes BaseColor"), bHasBaseColor);
		TestTrue(
			TEXT("Authored slot MID preserves parent authored BaseColor"),
			AuthoredBaseColor.Equals(ExpectedAuthoredBaseColor, 1e-3f));
		TestFalse(
			TEXT("Authored slot MID does not overwrite BaseColor with Visual Tint"),
			AuthoredBaseColor.Equals(DistinctBodyTint, 1e-2f));

		if (BroadbladeMesh != nullptr)
		{
			UStaticMeshComponent* WeaponComp = AuthoredActor->GetWeaponMeshComponent();
			UMaterialInstanceDynamic* WeaponMid = WeaponComp ? Cast<UMaterialInstanceDynamic>(WeaponComp->GetMaterial(0)) : nullptr;
			if (TestNotNull(TEXT("Weapon MID created on authored actor"), WeaponMid))
			{
				FLinearColor WeaponColor = FLinearColor::Black;
				TestTrue(TEXT("Weapon MID exposes BaseColor"), WeaponMid->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), WeaponColor));
				TestTrue(
					TEXT("Weapon MID stays driven by WeaponTint when bUseAuthoredMeshMaterials is true"),
					WeaponColor.Equals(DistinctWeaponTint, 1e-3f));
			}
		}

		// Hit reaction drives HitFlashAlpha 1 -> 0 without overwriting BaseColor
		AuthoredActor->PlayHitReaction(false);
		float HitFlashAlpha = -1.0f;
		TestTrue(
			TEXT("PlayHitReaction writes HitFlashAlpha scalar parameter"),
			AuthoredSlotMid->GetScalarParameterValue(FMaterialParameterInfo(TEXT("HitFlashAlpha")), HitFlashAlpha));
		TestNearlyEqual(TEXT("HitFlashAlpha is 1 during active hit flash"), HitFlashAlpha, 1.0f, 1e-4f);

		FLinearColor BaseColorDuringFlash = FLinearColor::Black;
		AuthoredSlotMid->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), BaseColorDuringFlash);
		TestTrue(
			TEXT("Authored BaseColor stays preserved during hit flash"),
			BaseColorDuringFlash.Equals(ExpectedAuthoredBaseColor, 1e-3f));

		TestWorld.Tick(0.20f);
		float HitFlashAfterTick = -1.0f;
		TestTrue(
			TEXT("HitFlashAlpha readable after flash expires"),
			AuthoredSlotMid->GetScalarParameterValue(FMaterialParameterInfo(TEXT("HitFlashAlpha")), HitFlashAfterTick));
		TestNearlyEqual(TEXT("HitFlashAlpha returns to 0 after hit flash expires"), HitFlashAfterTick, 0.0f, 1e-4f);

		// Ascension drives EmissiveStrength > 0 while preserving authored BaseColor
		AuthoredActor->SetAscended(true);
		float EmissiveStrength = 0.0f;
		TestTrue(
			TEXT("Ascended authored slot MID exposes EmissiveStrength"),
			AuthoredSlotMid->GetScalarParameterValue(FMaterialParameterInfo(TEXT("EmissiveStrength")), EmissiveStrength));
		TestTrue(TEXT("Ascended authored slot MID sets EmissiveStrength above zero"), EmissiveStrength > 0.0f);

		FLinearColor BaseColorWhileAscended = FLinearColor::Black;
		AuthoredSlotMid->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), BaseColorWhileAscended);
		TestTrue(
			TEXT("Authored BaseColor stays preserved while Ascended"),
			BaseColorWhileAscended.Equals(ExpectedAuthoredBaseColor, 1e-3f));

		// Phase tint override clears bUseAuthoredMeshMaterials and applies override tint
		AuthoredActor->SetPhaseTintOverride(PhaseOverrideBodyTint, PhaseOverrideWeaponTint);
		TestFalse(TEXT("SetPhaseTintOverride clears IsUsingAuthoredMeshMaterials"), AuthoredActor->IsUsingAuthoredMeshMaterials());
		FLinearColor PhaseBaseColor = FLinearColor::Black;
		AuthoredSlotMid->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), PhaseBaseColor);
		TestTrue(
			TEXT("SetPhaseTintOverride applies body tint override"),
			PhaseBaseColor.Equals(PhaseOverrideBodyTint, 1e-3f));

		// Non-authored actor preserves legacy tinting behavior
		FCombatantVisualSpec TintedVisual;
		TintedVisual.SkeletalMesh = HumanoidMesh;
		TintedVisual.Tint = DistinctBodyTint;
		TintedVisual.bUseAuthoredMeshMaterials = false;

		ABattleCombatantActor* TintedActor = TestWorld.World->SpawnActor<ABattleCombatantActor>();
		if (!TestNotNull(TEXT("Non-authored combatant actor spawned"), TintedActor))
		{
			return;
		}
		TintedActor->InitializeCombatant(1, EBattleSide::Enemy, TintedVisual, FTransform::Identity);
		TestFalse(TEXT("Non-authored actor reports IsUsingAuthoredMeshMaterials false"), TintedActor->IsUsingAuthoredMeshMaterials());
		TestTrue(TEXT("Non-authored actor created at least one body material slot"), TintedActor->GetBodyMaterialSlotCount() >= 1);

		USkeletalMeshComponent* TintedSkelComp = TintedActor->FindComponentByClass<USkeletalMeshComponent>();
		UMaterialInstanceDynamic* TintedSlotMid = TintedSkelComp ? Cast<UMaterialInstanceDynamic>(TintedSkelComp->GetMaterial(0)) : nullptr;
		if (TestNotNull(TEXT("Non-authored actor slot 0 MID created"), TintedSlotMid))
		{
			FLinearColor TintedBaseColor = FLinearColor::Black;
			TestTrue(TEXT("Non-authored slot MID exposes BaseColor"), TintedSlotMid->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), TintedBaseColor));
			TestTrue(
				TEXT("Non-authored slot MID overwrites BaseColor with Visual Tint"),
				TintedBaseColor.Equals(DistinctBodyTint, 1e-3f));
		}
	});

	It(TEXT("preserves all 6 authored SKM_Dart PBR material slots and weapon tint on DA_Hero_Dart battle combatant"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created DA_Hero_Dart battle test world"), TestWorld.Create()))
		{
			return;
		}

		UCombatantDefinition* DartDef = LoadObject<UCombatantDefinition>(
			nullptr,
			TEXT("/Game/Battle/Heroes/DA_Hero_Dart.DA_Hero_Dart"));
		if (!TestNotNull(TEXT("DA_Hero_Dart loaded"), DartDef))
		{
			return;
		}

		ABattleCombatantActor* DartActor = TestWorld.World->SpawnActor<ABattleCombatantActor>();
		if (!TestNotNull(TEXT("Dart battle combatant actor spawned"), DartActor))
		{
			return;
		}
		DartActor->InitializeCombatant(0, EBattleSide::Party, DartDef->Visual, FTransform::Identity);

		TestTrue(TEXT("Dart actor reports IsUsingAuthoredMeshMaterials true"), DartActor->IsUsingAuthoredMeshMaterials());
		TestEqual(TEXT("Dart actor creates 6 body material slots"), DartActor->GetBodyMaterialSlotCount(), 6);

		USkeletalMeshComponent* DartSkelComp = DartActor->FindComponentByClass<USkeletalMeshComponent>();
		if (!TestNotNull(TEXT("Dart actor skeletal mesh component valid"), DartSkelComp)
			|| !TestEqual(TEXT("Dart skeletal mesh component exposes 6 material slots"), DartSkelComp->GetNumMaterials(), 6))
		{
			return;
		}

		const TCHAR* ExpectedDartMaterialNames[6] = {
			TEXT("M_Dart_CrimsonArmor"),
			TEXT("M_Dart_HairBlonde"),
			TEXT("M_Dart_HeadbandRed"),
			TEXT("M_Dart_Skin"),
			TEXT("M_Dart_DarkCloth"),
			TEXT("M_Dart_BrownLeather")
		};

		TArray<UMaterialInstanceDynamic*> SlotMids;
		TArray<FLinearColor> ExpectedBaseColors;
		SlotMids.Reserve(6);
		ExpectedBaseColors.Reserve(6);

		for (int32 SlotIdx = 0; SlotIdx < 6; ++SlotIdx)
		{
			UMaterialInstanceDynamic* SlotMid = Cast<UMaterialInstanceDynamic>(DartSkelComp->GetMaterial(SlotIdx));
			if (!TestNotNull(FString::Printf(TEXT("Dart slot %d MID created"), SlotIdx), SlotMid))
			{
				return;
			}
			UMaterialInterface* ParentMat = SlotMid->Parent.Get();
			if (!TestNotNull(FString::Printf(TEXT("Dart slot %d MID has parent material"), SlotIdx), ParentMat))
			{
				return;
			}
			TestEqual(
				FString::Printf(TEXT("Dart slot %d inherits %s"), SlotIdx, ExpectedDartMaterialNames[SlotIdx]),
				ParentMat->GetName(),
				FString(ExpectedDartMaterialNames[SlotIdx]));

			FLinearColor ParentBaseColor = FLinearColor::Black;
			TestTrue(
				FString::Printf(TEXT("Dart slot %d parent exposes BaseColor"), SlotIdx),
				ParentMat->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), ParentBaseColor));

			FLinearColor MidBaseColor = FLinearColor::Black;
			TestTrue(
				FString::Printf(TEXT("Dart slot %d MID exposes BaseColor"), SlotIdx),
				SlotMid->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), MidBaseColor));
			TestTrue(
				FString::Printf(TEXT("Dart slot %d MID preserves authored BaseColor"), SlotIdx),
				MidBaseColor.Equals(ParentBaseColor, 1e-3f));
			TestFalse(
				FString::Printf(TEXT("Dart slot %d MID BaseColor not overwritten by Visual Tint"), SlotIdx),
				MidBaseColor.Equals(DartDef->Visual.Tint, 1e-2f));

			SlotMids.Add(SlotMid);
			ExpectedBaseColors.Add(ParentBaseColor);
		}

		// Verify weapon_r broadblade attachment and WeaponTint on WeaponMaterials
		UStaticMeshComponent* WeaponComp = DartActor->GetWeaponMeshComponent();
		if (TestNotNull(TEXT("Dart weapon mesh component valid"), WeaponComp))
		{
			TestNotNull(TEXT("Dart broadblade static mesh assigned"), WeaponComp->GetStaticMesh().Get());
			TestEqual(TEXT("Dart broadblade attached to weapon_r socket"), WeaponComp->GetAttachSocketName(), FName(TEXT("weapon_r")));
			UMaterialInstanceDynamic* WeaponMid = Cast<UMaterialInstanceDynamic>(WeaponComp->GetMaterial(0));
			if (TestNotNull(TEXT("Dart weapon MID created"), WeaponMid))
			{
				FLinearColor WeaponColor = FLinearColor::Black;
				TestTrue(
					TEXT("Dart weapon MID exposes BaseColor"),
					WeaponMid->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), WeaponColor));
				TestTrue(
					TEXT("Dart weapon MID applies Visual WeaponTint"),
					WeaponColor.Equals(DartDef->Visual.WeaponTint, 1e-3f));
			}
		}

		// Hit reaction drives HitFlashAlpha 1 -> 0 across all 6 slots without changing BaseColor
		DartActor->PlayHitReaction(false);
		for (int32 SlotIdx = 0; SlotIdx < 6; ++SlotIdx)
		{
			float FlashAlpha = -1.0f;
			TestTrue(
				FString::Printf(TEXT("Dart slot %d exposes HitFlashAlpha during flash"), SlotIdx),
				SlotMids[SlotIdx]->GetScalarParameterValue(FMaterialParameterInfo(TEXT("HitFlashAlpha")), FlashAlpha));
			TestNearlyEqual(FString::Printf(TEXT("Dart slot %d HitFlashAlpha is 1 during flash"), SlotIdx), FlashAlpha, 1.0f, 1e-4f);

			FLinearColor ColorDuringFlash = FLinearColor::Black;
			SlotMids[SlotIdx]->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), ColorDuringFlash);
			TestTrue(
				FString::Printf(TEXT("Dart slot %d preserves authored BaseColor during flash"), SlotIdx),
				ColorDuringFlash.Equals(ExpectedBaseColors[SlotIdx], 1e-3f));
		}

		TestWorld.Tick(0.25f);
		for (int32 SlotIdx = 0; SlotIdx < 6; ++SlotIdx)
		{
			float FlashAlphaAfter = -1.0f;
			TestTrue(
				FString::Printf(TEXT("Dart slot %d exposes HitFlashAlpha after tick"), SlotIdx),
				SlotMids[SlotIdx]->GetScalarParameterValue(FMaterialParameterInfo(TEXT("HitFlashAlpha")), FlashAlphaAfter));
			TestNearlyEqual(FString::Printf(TEXT("Dart slot %d HitFlashAlpha clears to 0 after 250 ms"), SlotIdx), FlashAlphaAfter, 0.0f, 1e-4f);

			FLinearColor ColorAfterFlash = FLinearColor::Black;
			SlotMids[SlotIdx]->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), ColorAfterFlash);
			TestTrue(
				FString::Printf(TEXT("Dart slot %d preserves authored BaseColor after flash clears"), SlotIdx),
				ColorAfterFlash.Equals(ExpectedBaseColors[SlotIdx], 1e-3f));
		}

		// Ascension drives EmissiveStrength > 0 across all 6 slots without changing BaseColor
		DartActor->SetAscended(true);
		for (int32 SlotIdx = 0; SlotIdx < 6; ++SlotIdx)
		{
			float EmissiveStrength = 0.0f;
			TestTrue(
				FString::Printf(TEXT("Dart slot %d exposes EmissiveStrength while Ascended"), SlotIdx),
				SlotMids[SlotIdx]->GetScalarParameterValue(FMaterialParameterInfo(TEXT("EmissiveStrength")), EmissiveStrength));
			TestTrue(FString::Printf(TEXT("Dart slot %d sets EmissiveStrength above zero while Ascended"), SlotIdx), EmissiveStrength > 0.0f);

			FLinearColor ColorWhileAscended = FLinearColor::Black;
			SlotMids[SlotIdx]->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), ColorWhileAscended);
			TestTrue(
				FString::Printf(TEXT("Dart slot %d preserves authored BaseColor while Ascended"), SlotIdx),
				ColorWhileAscended.Equals(ExpectedBaseColors[SlotIdx], 1e-3f));
		}

		// Transitioning out of authored-material mode mid-flash resets HitFlashAlpha to 0 across all slots
		DartActor->PlayHitReaction(false);
		const FLinearColor OverrideBody(0.20f, 0.30f, 0.90f, 1.0f);
		const FLinearColor OverrideWeapon(0.90f, 0.40f, 0.20f, 1.0f);
		DartActor->SetPhaseTintOverride(OverrideBody, OverrideWeapon);
		TestFalse(TEXT("SetPhaseTintOverride disables authored mesh material mode"), DartActor->IsUsingAuthoredMeshMaterials());
		for (int32 SlotIdx = 0; SlotIdx < 6; ++SlotIdx)
		{
			float FlashAlphaReset = -1.0f;
			TestTrue(
				FString::Printf(TEXT("Dart slot %d exposes HitFlashAlpha after mid-flash phase override"), SlotIdx),
				SlotMids[SlotIdx]->GetScalarParameterValue(FMaterialParameterInfo(TEXT("HitFlashAlpha")), FlashAlphaReset));
			TestNearlyEqual(
				FString::Printf(TEXT("Dart slot %d HitFlashAlpha reset to 0 on mid-flash SetPhaseTintOverride"), SlotIdx),
				FlashAlphaReset,
				0.0f,
				1e-4f);
		}
	});
}

#endif
