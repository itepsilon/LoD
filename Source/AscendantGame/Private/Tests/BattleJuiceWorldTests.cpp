#include "Audio/BattleAudioPlayer.h"
#include "VFX/BattleVfxPlayer.h"
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Data/BattleJuiceTheme.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "NiagaraSystem.h"
#include "Sound/SoundWave.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedJuiceTestWorld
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

		~FScopedJuiceTestWorld()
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

BEGIN_DEFINE_SPEC(FBattleJuiceWorldSpec, "Ascendant.Game.Battle.JuiceWorld", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleJuiceWorldSpec)

void FBattleJuiceWorldSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("drives audio cues combo pitch music mix bursts and combatant auras headlessly with zero warnings"), [this]()
	{
		FScopedJuiceTestWorld TestWorld;
		if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
		{
			return;
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		if (!TestNotNull(TEXT("Director spawned"), Director))
		{
			return;
		}

		UBattleJuiceTheme* Theme = NewObject<UBattleJuiceTheme>(GetTransientPackage());
		Theme->SetSound(EBattleSoundCue::BattleStart, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceStart")));
		Theme->SetSound(EBattleSoundCue::BeatAnticipation, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceAnticipation")));
		Theme->SetSound(EBattleSoundCue::StrikePerfect, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuicePerfect")));
		Theme->SetSound(EBattleSoundCue::ChainComplete, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceChainComplete")));
		Theme->SetSound(EBattleSoundCue::Defend, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceDefend")));
		Theme->SetSound(EBattleSoundCue::MenuConfirm, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceMenuConfirm")));
		Theme->SetSound(EBattleSoundCue::VictoryStinger, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceVictory")));
		Theme->SetSound(EBattleSoundCue::DefeatStinger, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceDefeat")));
		Theme->SetMusicStems(
			NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceMusicBase")),
			NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceMusicStrike")),
			NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceMusicAscended")));
		Theme->SetEffect(EBattleVfxCue::PerfectHit, NewObject<UNiagaraSystem>(GetTransientPackage(), TEXT("NS_JuicePerfect")));
		Theme->SetEffect(EBattleVfxCue::DefendAura, NewObject<UNiagaraSystem>(GetTransientPackage(), TEXT("NS_JuiceDefendAura")));

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 42);
		Encounter->Enemies[0]->MaxHP = 900;
		Encounter->Party[0]->JuiceOverrides.AttackImpactSoundOverride = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_HeroImpactOverride"));
		Encounter->Enemies[0]->JuiceOverrides.HitVfxOverride = NewObject<UNiagaraSystem>(GetTransientPackage(), TEXT("NS_EnemyHitOverride"));
		Encounter->SetJuiceTheme(Theme);

		double FakeNow = 50.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->bAutoPlay = false;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		UBattleAudioPlayer* Audio = Director->GetAudioPlayer();
		UBattleVfxPlayer* Vfx = Director->GetVfxPlayer();
		if (!TestNotNull(TEXT("AudioPlayer created"), Audio) || !TestNotNull(TEXT("VfxPlayer created"), Vfx))
		{
			return;
		}

		// Preloaded sounds (8 cue SFX + 3 music stems + 1 hero override = 12) and systems (2 theme + 1 enemy override = 3) are GC-rooted
		TestEqual(TEXT("Preloaded sounds include theme stems and combatant override"), Audio->GetPreloadedSoundCount(), 12);
		TestEqual(TEXT("Preloaded VFX systems include theme and combatant override"), Vfx->GetPreloadedSystemCount(), 3);

		Audio->SetUserAudioSettings(75, 80, true);
		TestEqual(TEXT("Music volume 75"), Audio->GetMusicVolumePercent(), 75);
		TestEqual(TEXT("SFX volume 80"), Audio->GetSfxVolumePercent(), 80);

		FakeNow += 0.05;
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("BattleStart sound triggered"), Audio->GetTriggeredCueCount(EBattleSoundCue::BattleStart), 1);
		TestEqual(TEXT("Reached AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestTrue(TEXT("Music Base stem ramped above zero"), Audio->GetCurrentMusicMix().Base > 0.0f);

		// Defend activates DefendAura on hero 0, and next hero TurnStarted clears it
		TestEqual(TEXT("Submit Defend"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
		ABattleCombatantActor* HeroActor = Director->GetCombatantActor(0);
		if (!TestNotNull(TEXT("Hero actor valid"), HeroActor))
		{
			return;
		}

		// With Instant pacing, Defended + enemy turn + next hero TurnStarted present on next tick; hold on Defended first to inspect aura
		Director->RestartBattle();
		Audio->SetUserAudioSettings(75, 80, true);
		HeroActor = Director->GetCombatantActor(0);
		FakeNow += 0.05;
		TestWorld.Tick(0.05f);

		int32 HoldOnDefend = INDEX_NONE;
		Director->OnPresentEvent.AddLambda([Director, &HoldOnDefend](const FBattleEvent& Evt, bool)
		{
			if (Evt.Type == EBattleEventType::Defended && HoldOnDefend == INDEX_NONE)
			{
				HoldOnDefend = Director->AcquirePresentationHold();
			}
		});
		Director->SubmitCommand(EBattleCommand::Defend);
		FakeNow += 0.02;
		TestWorld.Tick(0.02f);
		TestTrue(TEXT("DefendAura active while defending"), HeroActor->HasLogicalAura(EBattleVfxCue::DefendAura));

		Director->ReleasePresentationHold(HoldOnDefend);
		FakeNow += 0.05;
		TestWorld.Tick(0.05f);
		TestFalse(TEXT("DefendAura cleared on hero next turn"), HeroActor->HasLogicalAura(EBattleVfxCue::DefendAura));

		// Start Chain Strike, tick into Beat 0 anticipation window, then land 3 Perfect beats
		TestEqual(TEXT("Submit Attack"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 300.0;
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("Entered Striking"), Director->GetFlowState(), EBattleFlowState::Striking);

		// Beat 0 TargetTime = 0.8 -> anticipation at >= 0.62
		FakeNow = 300.65;
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("BeatAnticipation fired once"), Audio->GetTriggeredCueCount(EBattleSoundCue::BeatAnticipation), 1);
		TestTrue(TEXT("Music Strike stem ramped above zero"), Audio->GetCurrentMusicMix().Strike > 0.0f);

		Director->StrikePressedAt(300.8);
		Director->StrikePressedAt(301.4);
		Director->StrikePressedAt(302.0);
		TestEqual(TEXT("Three StrikePerfect cues triggered"), Audio->GetTriggeredCueCount(EBattleSoundCue::StrikePerfect), 3);
		TestNearlyEqual(
			TEXT("Third beat pitch was +4 semitones"),
			Audio->GetLastPitchMultiplier(),
			FBattleAudioCuePlanner::ComboPitchForLandedIndex(2),
			1e-4f);
		TestEqual(TEXT("Three PerfectHit bursts triggered"), Vfx->GetTriggeredBurstCount(EBattleVfxCue::PerfectHit), 3);

		FakeNow += 0.05;
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("ChainComplete triggered on full chain"), Audio->GetTriggeredCueCount(EBattleSoundCue::ChainComplete), 1);

		Audio->PlayUICue(EBattleSoundCue::MenuConfirm);
		TestEqual(TEXT("PlayUICue increments MenuConfirm"), Audio->GetTriggeredCueCount(EBattleSoundCue::MenuConfirm), 1);

		// Dispatch VictoryStinger and DefeatStinger cleanly, then verify RestartBattle resets audio/VFX state and keeps preloads rooted
		FBattleEvent VictoryEvt;
		VictoryEvt.Type = EBattleEventType::Victory;
		Audio->HandleBattleEvent(VictoryEvt, Director->GetSimulation());
		TestEqual(TEXT("VictoryStinger dispatched"), Audio->GetTriggeredCueCount(EBattleSoundCue::VictoryStinger), 1);

		FBattleEvent DefeatEvt;
		DefeatEvt.Type = EBattleEventType::Defeat;
		Audio->HandleBattleEvent(DefeatEvt, Director->GetSimulation());
		TestEqual(TEXT("DefeatStinger dispatched"), Audio->GetTriggeredCueCount(EBattleSoundCue::DefeatStinger), 1);

		Director->RestartBattle();
		TestEqual(TEXT("RestartBattle resets VictoryStinger count"), Audio->GetTriggeredCueCount(EBattleSoundCue::VictoryStinger), 0);
		TestEqual(TEXT("RestartBattle resets DefeatStinger count"), Audio->GetTriggeredCueCount(EBattleSoundCue::DefeatStinger), 0);
		TestEqual(TEXT("RestartBattle resets PerfectHit burst count"), Vfx->GetTriggeredBurstCount(EBattleVfxCue::PerfectHit), 0);
		TestEqual(TEXT("RestartBattle preserves preloaded sounds"), Audio->GetPreloadedSoundCount(), 12);
		TestEqual(TEXT("RestartBattle preserves preloaded VFX systems"), Vfx->GetPreloadedSystemCount(), 3);

		// Shutdown releases strong GC references
		Audio->Shutdown();
		Vfx->Shutdown(TConstArrayView<TObjectPtr<ABattleCombatantActor>>());
		TestEqual(TEXT("Shutdown clears preloaded sounds"), Audio->GetPreloadedSoundCount(), 0);
		TestEqual(TEXT("Shutdown clears preloaded VFX systems"), Vfx->GetPreloadedSystemCount(), 0);
	});
}

#endif
