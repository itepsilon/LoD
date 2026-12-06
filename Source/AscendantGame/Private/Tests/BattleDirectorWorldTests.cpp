#include "Battle/BattleDirector.h"
#include "Arena/BattleArena.h"
#include "Arena/BattleCameraRig.h"
#include "Arena/BattleCombatantActor.h"
#include "Game/AscendantBattleGameMode.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/**
	 * Minimal RAII game world for headless automation tests.
	 * Mirrors FTestWorldWrapper while passing ?NoBattle on the travel URL by default so AAscendantBattleGameMode
	 * initializes world play without spawning a background battle of its own.
	 */
	struct FScopedDirectorTestWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create(
			const TCHAR* URLString = TEXT("/Engine/Maps/Entry?NoBattle"),
			TFunction<void(UWorld*)> BeforeBeginPlay = nullptr)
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
			if (BeforeBeginPlay)
			{
				BeforeBeginPlay(World);
			}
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

		~FScopedDirectorTestWorld()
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
}

BEGIN_DEFINE_SPEC(FBattleDirectorWorldSpec, "Ascendant.Game.Battle.DirectorWorld", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleDirectorWorldSpec)

void FBattleDirectorWorldSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("spawns stage actors and drives a 3v3 auto-play battle to completion with zero timeouts"), [this]()
	{
		FScopedDirectorTestWorld TestWorld;
		if (!TestTrue(TEXT("created game world"), TestWorld.Create()))
		{
			return;
		}

		AAscendantBattleGameMode* GameMode = TestWorld.World->GetAuthGameMode<AAscendantBattleGameMode>();
		if (GameMode)
		{
			TestNull(TEXT("NoBattle skipped default director"), GameMode->GetDirector());
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		if (!TestNotNull(TEXT("spawned director"), Director))
		{
			return;
		}

		double FakeNow = 10.0;
		Director->Encounter = MakeTransientEncounter(3, 3, 7);
		Director->Pacing = FBattleEventPacing::Instant();
		Director->bAutoPlay = true;
		Director->SeedOverride = 7;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		TestNotNull(TEXT("camera rig spawned"), Director->GetCameraRig());

		int32 ArenaCount = 0;
		for (TActorIterator<ABattleArena> ArenaIt(TestWorld.World); ArenaIt; ++ArenaIt)
		{
			++ArenaCount;
		}
		TestEqual(TEXT("one arena spawned"), ArenaCount, 1);

		for (int32 CombatantIdx = 0; CombatantIdx < 6; ++CombatantIdx)
		{
			TestNotNull(TEXT("combatant actor spawned"), Director->GetCombatantActor(CombatantIdx));
			TestFalse(TEXT("combatant name non-empty"), Director->GetCombatantName(CombatantIdx).IsEmpty());
		}

		constexpr float StepSeconds = 1.0f / 30.0f;
		constexpr int32 MaxTicks = 30000;
		int32 TicksRun = 0;
		while (Director->GetFlowState() != EBattleFlowState::Finished && TicksRun < MaxTicks)
		{
			FakeNow += static_cast<double>(StepSeconds);
			TestWorld.Tick(StepSeconds);
			++TicksRun;
		}

		TestEqual(TEXT("flow finished"), Director->GetFlowState(), EBattleFlowState::Finished);
		TestTrue(TEXT("simulation over"), Director->GetSimulation().IsOver());
		TestEqual(TEXT("zero playback timeouts"), Director->GetFlow().GetPlaybackTimeoutCount(), 0);
	});

	It(TEXT("returns false from StartBattle when Encounter is null"), [this]()
	{
		FScopedDirectorTestWorld TestWorld;
		if (!TestTrue(TEXT("created game world"), TestWorld.Create()))
		{
			return;
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		if (!TestNotNull(TEXT("spawned director"), Director))
		{
			return;
		}

		AddExpectedError(TEXT("Encounter is null"), EAutomationExpectedErrorFlags::Contains, 1);
		TestFalse(TEXT("StartBattle fails cleanly"), Director->StartBattle());
		TestEqual(TEXT("flow stays Idle"), Director->GetFlowState(), EBattleFlowState::Idle);
	});

	It(TEXT("maps manual commands strikes holds and events to stage presentation"), [this]()
	{
		FScopedDirectorTestWorld TestWorld;
		if (!TestTrue(TEXT("created game world"), TestWorld.Create()))
		{
			return;
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		if (!TestNotNull(TEXT("spawned director"), Director))
		{
			return;
		}

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 42);
		Encounter->Enemies[0]->MaxHP = 800;

		double FakeNow = 100.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->bAutoPlay = false;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		int32 PresentedEvents = 0;
		int32 StateChanges = 0;
		int32 DefendHoldId = INDEX_NONE;
		Director->OnPresentEvent.AddLambda([Director, &PresentedEvents, &DefendHoldId](const FBattleEvent& Event, bool)
		{
			++PresentedEvents;
			if (Event.Type == EBattleEventType::Defended && DefendHoldId == INDEX_NONE)
			{
				DefendHoldId = Director->AcquirePresentationHold();
			}
		});
		Director->OnFlowStateChanged.AddLambda([&StateChanges](EBattleFlowState)
		{
			++StateChanges;
		});

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		TestEqual(TEXT("Overview shot after StartBattle"), Director->GetCameraRig()->GetShot(), EBattleShot::Overview);

		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("AwaitingCommand on hero turn"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestEqual(TEXT("ActorFocus on TurnStarted"), Director->GetCameraRig()->GetShot(), EBattleShot::ActorFocus);
		TestTrue(TEXT("delegates fired"), PresentedEvents >= 2 && StateChanges >= 2);

		TestEqual(TEXT("ApplyAccessibility Ok"), Director->ApplyAccessibility(20.0f, true, false), ECommandResult::Ok);
		TestTrue(TEXT("TimingAssist updated"), Director->GetSimulation().GetSettings().bTimingAssist);
		TestEqual(TEXT("reset accessibility Ok"), Director->ApplyAccessibility(0.0f, false, false), ECommandResult::Ok);

		// Defend and verify presentation hold blocks transition until released.
		TestEqual(TEXT("Defend Ok"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestTrue(TEXT("Defend hold acquired"), DefendHoldId != INDEX_NONE);
		TestEqual(TEXT("held in Presenting"), Director->GetFlowState(), EBattleFlowState::Presenting);

		Director->ReleasePresentationHold(DefendHoldId);
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("resumed to AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		// Attack and land three Perfect timed presses using StrikePressedAt and StrikePressed.
		TestEqual(TEXT("Attack Ok"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 200.0;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("entered Striking"), Director->GetFlowState(), EBattleFlowState::Striking);
		TestEqual(TEXT("StrikeCloseUp during ChainStrike"), Director->GetCameraRig()->GetShot(), EBattleShot::StrikeCloseUp);

		Director->StrikePressedAt(200.8);
		Director->StrikePressedAt(201.4);
		FakeNow = 202.0;
		Director->StrikePressed();
		TestEqual(TEXT("returned to Presenting after final beat"), Director->GetFlowState(), EBattleFlowState::Presenting);

		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("back to AwaitingCommand after post-strike presentation"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestEqual(TEXT("zero playback timeouts"), Director->GetFlow().GetPlaybackTimeoutCount(), 0);
	});

	It(TEXT("reuses arena and camera rig on RestartBattle and respawns combatants"), [this]()
	{
		FScopedDirectorTestWorld TestWorld;
		if (!TestTrue(TEXT("created game world"), TestWorld.Create()))
		{
			return;
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		if (!TestNotNull(TEXT("spawned director"), Director))
		{
			return;
		}

		Director->Encounter = MakeTransientEncounter(2, 2, 19);
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SeedOverride = INDEX_NONE;

		TestTrue(TEXT("initial StartBattle succeeded"), Director->StartBattle());
		const int32 InitialSeed = Director->GetSimulation().GetSettings().Seed;
		ABattleCameraRig* InitialCamera = Director->GetCameraRig();
		ABattleCombatantActor* InitialHero = Director->GetCombatantActor(0);

		Director->RestartBattle();

		int32 ArenaCount = 0;
		for (TActorIterator<ABattleArena> ArenaIt(TestWorld.World); ArenaIt; ++ArenaIt)
		{
			++ArenaCount;
		}
		int32 CameraCount = 0;
		for (TActorIterator<ABattleCameraRig> CamIt(TestWorld.World); CamIt; ++CamIt)
		{
			++CameraCount;
		}

		TestEqual(TEXT("still one arena"), ArenaCount, 1);
		TestEqual(TEXT("still one camera rig"), CameraCount, 1);
		TestTrue(TEXT("camera rig reused"), Director->GetCameraRig() == InitialCamera);
		TestNotNull(TEXT("respawned hero actor"), Director->GetCombatantActor(0));
		TestTrue(TEXT("old hero replaced"), Director->GetCombatantActor(0) != InitialHero);
		TestNotEqual(TEXT("fresh seed chosen"), Director->GetSimulation().GetSettings().Seed, InitialSeed);
		TestEqual(TEXT("Presenting after RestartBattle"), Director->GetFlowState(), EBattleFlowState::Presenting);
	});

	It(TEXT("parses AutoPlay and Seed URL options in AscendantBattleGameMode StartPlay"), [this]()
	{
		ABattleDirector* PreplacedDirector = nullptr;
		FScopedDirectorTestWorld TestWorld;
		const bool bCreated = TestWorld.Create(
			TEXT("/Engine/Maps/Entry?AutoPlay=1&Seed=321"),
			[&PreplacedDirector](UWorld* CreatedWorld)
			{
				PreplacedDirector = CreatedWorld->SpawnActor<ABattleDirector>();
				if (PreplacedDirector)
				{
					PreplacedDirector->Encounter = MakeTransientEncounter(1, 1, 7);
					PreplacedDirector->Pacing = FBattleEventPacing::Instant();
				}
			});
		if (!TestTrue(TEXT("created game world with URL options"), bCreated))
		{
			return;
		}

		AAscendantBattleGameMode* GameMode = TestWorld.World->GetAuthGameMode<AAscendantBattleGameMode>();
		if (!TestNotNull(TEXT("AscendantBattleGameMode active"), GameMode))
		{
			return;
		}

		TestTrue(TEXT("reused preplaced director"), GameMode->GetDirector() == PreplacedDirector);
		TestTrue(TEXT("AutoPlay parsed from URL"), PreplacedDirector->bAutoPlay);
		TestEqual(TEXT("SeedOverride parsed from URL"), PreplacedDirector->SeedOverride, 321);
		TestEqual(TEXT("simulation seed matches URL Seed"), PreplacedDirector->GetSimulation().GetSettings().Seed, 321);
		TestTrue(TEXT("AutoStrike forced by AutoPlay"), PreplacedDirector->GetSimulation().GetSettings().bAutoStrike);
		TestEqual(TEXT("battle auto-started into Presenting"), PreplacedDirector->GetFlowState(), EBattleFlowState::Presenting);
	});
}

#endif
