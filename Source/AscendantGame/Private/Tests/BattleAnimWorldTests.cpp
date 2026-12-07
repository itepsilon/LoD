#include "Animation/BattleAnimInstance.h"
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Data/CombatantAnimSet.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedAnimWorld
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

		~FScopedAnimWorld()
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

	UCombatantAnimSet* MakeTransientTestAnimSet(USkeletalMesh* Mesh)
	{
		UCombatantAnimSet* Set = NewObject<UCombatantAnimSet>(GetTransientPackage());
		Set->SetSkeletalMesh(Mesh);

		const EBattleAnimCue AllCues[] = {
			EBattleAnimCue::Idle,
			EBattleAnimCue::AscendedIdle,
			EBattleAnimCue::RunForward,
			EBattleAnimCue::ReturnHome,
			EBattleAnimCue::SlashA,
			EBattleAnimCue::SlashB,
			EBattleAnimCue::StrikeFinisher,
			EBattleAnimCue::DialSlash,
			EBattleAnimCue::WhiffRecoil,
			EBattleAnimCue::EnemyAttack,
			EBattleAnimCue::EnemyHeavyAttack,
			EBattleAnimCue::CounterAttack,
			EBattleAnimCue::EnemyBuff,
			EBattleAnimCue::HitLight,
			EBattleAnimCue::HitHeavy,
			EBattleAnimCue::DefendLoop,
			EBattleAnimCue::AscendTransform,
			EBattleAnimCue::VictoryLoop,
			EBattleAnimCue::DefeatCollapse
		};
		for (EBattleAnimCue Cue : AllCues)
		{
			UAnimSequence* Clip = NewObject<UAnimSequence>(GetTransientPackage());
			Set->SetClip(Cue, Clip, (Cue == EBattleAnimCue::StrikeFinisher) ? 0.48f : 0.45f);
		}
		return Set;
	}
}

BEGIN_DEFINE_SPEC(FBattleAnimWorldSpec, "Ascendant.Game.Battle.AnimWorld", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAnimWorldSpec)

void FBattleAnimWorldSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("spawns UBattleAnimInstance attaches weapons drives beat-synced cues defends and collapses without hiding"), [this]()
	{
		FScopedAnimWorld TestWorld;
		if (!TestTrue(TEXT("created anim test world"), TestWorld.Create()))
		{
			return;
		}

		USkeletalMesh* TestMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
		UStaticMesh* TestWeapon = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("SkeletalCube loaded"), TestMesh) || !TestNotNull(TEXT("Cube loaded"), TestWeapon))
		{
			return;
		}

		UCombatantAnimSet* HeroAnimSet = MakeTransientTestAnimSet(TestMesh);
		UCombatantAnimSet* EnemyAnimSet = MakeTransientTestAnimSet(TestMesh);

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 42);
		Encounter->Party[0]->SetVisualAnimSet(HeroAnimSet);
		Encounter->Party[0]->SetVisualWeapon(TestWeapon, FName(TEXT("weapon_r")), FTransform::Identity, FLinearColor(0.85f, 0.85f, 0.90f));
		Encounter->Enemies[0]->MaxHP = 500;
		Encounter->Enemies[0]->SetVisualAnimSet(EnemyAnimSet);

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 100.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->bAutoPlay = false;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		ABattleCombatantActor* HeroActor = Director->GetCombatantActor(0);
		ABattleCombatantActor* EnemyActor = Director->GetCombatantActor(1);
		if (!TestNotNull(TEXT("hero spawned"), HeroActor) || !TestNotNull(TEXT("enemy spawned"), EnemyActor))
		{
			return;
		}

		TestTrue(TEXT("hero uses AnimSet"), HeroActor->IsUsingAnimSet());
		TestNotNull(TEXT("hero has UBattleAnimInstance"), HeroActor->GetBattleAnimInstance());
		TestEqual(TEXT("hero rooted 19 clips"), HeroActor->GetPreloadedClipCount(), 19);
		TestNotNull(TEXT("weapon component created"), HeroActor->GetWeaponMeshComponent());
		TestEqual(TEXT("weapon mesh assigned"), HeroActor->GetWeaponMeshComponent()->GetStaticMesh().Get(), TestWeapon);
		TestTrue(TEXT("weapon visible"), HeroActor->GetWeaponMeshComponent()->IsVisible());

		// Advance into AwaitingCommand
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("AwaitingCommand reached"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		// Defend keeps primitive ShieldMesh hidden in skeletal mode while driving DefendLoop
		TestEqual(TEXT("Defend submitted"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
		HeroActor->SetDefending(true);
		TestEqual(TEXT("hero plays DefendLoop"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::DefendLoop);
		TestFalse(TEXT("primitive ShieldMesh stays hidden in skeletal mode"), HeroActor->IsShieldMeshVisible());

		// Advance through enemy turn back to hero AwaitingCommand
		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.05;
			TestWorld.Tick(0.05f);
		}
		TestEqual(TEXT("returned to AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		// Start Chain Strike (beats at 0.8, 1.4, 2.0) and verify RunForward -> SlashA -> SlashB -> StrikeFinisher
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 200.0;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("entered Striking"), Director->GetFlowState(), EBattleFlowState::Striking);

		FakeNow = 200.10;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("dash-in plays RunForward"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::RunForward);

		FakeNow = 200.80;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("beat 0 plays SlashA"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::SlashA);
		TestNearlyEqual(TEXT("beat 0 reaches exact ImpactNormalizedTime"), HeroActor->GetCurrentAnimSample().ActiveNormalizedTime, 0.45f, 1e-3f);

		Director->StrikePressedAt(200.80);
		// Tick past 0.08s hit-stop (two ticks so Actor::Tick clears HitStop before Director::Tick syncs regardless of tick order)
		FakeNow = 200.90;
		TestWorld.Tick(0.10f);
		FakeNow = 200.92;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("beat 1 transitions to SlashB"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::SlashB);

		FakeNow = 201.40;
		TestWorld.Tick(0.016f);
		TestNearlyEqual(TEXT("beat 1 reaches exact ImpactNormalizedTime"), HeroActor->GetCurrentAnimSample().ActiveNormalizedTime, 0.45f, 1e-3f);
		Director->StrikePressedAt(201.40);

		FakeNow = 201.50;
		TestWorld.Tick(0.10f);
		FakeNow = 201.52;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("final beat transitions to StrikeFinisher"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::StrikeFinisher);

		FakeNow = 202.00;
		TestWorld.Tick(0.016f);
		TestNearlyEqual(TEXT("final beat reaches finisher impact"), HeroActor->GetCurrentAnimSample().ActiveNormalizedTime, 0.48f, 1e-3f);
		Director->StrikePressedAt(202.00);

		// Defeat in skeletal mode plays DefeatCollapse and keeps actor visible on floor
		EnemyActor->PlayDefeat();
		for (int32 Step = 0; Step < 30; ++Step)
		{
			FakeNow += 0.05;
			TestWorld.Tick(0.05f);
		}
		TestEqual(TEXT("defeated enemy stays on DefeatCollapse"), EnemyActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::DefeatCollapse);
		TestNearlyEqual(TEXT("defeated enemy clamped at end"), EnemyActor->GetCurrentAnimSample().ActiveNormalizedTime, 1.0f, 1e-3f);
		TestFalse(TEXT("defeated skeletal enemy remains visible"), EnemyActor->IsHidden());
	});

	It(TEXT("preserves primitive grey-box fallback when AnimSet is unset"), [this]()
	{
		FScopedAnimWorld TestWorld;
		if (!TestTrue(TEXT("created fallback world"), TestWorld.Create()))
		{
			return;
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = MakeTransientEncounter(1, 1, 7);
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		ABattleCombatantActor* HeroActor = Director->GetCombatantActor(0);
		if (!TestNotNull(TEXT("hero spawned"), HeroActor))
		{
			return;
		}

		TestFalse(TEXT("primitive hero does not use AnimSet"), HeroActor->IsUsingAnimSet());
		TestNull(TEXT("primitive hero has no UBattleAnimInstance"), HeroActor->GetBattleAnimInstance());
		HeroActor->SetDefending(true);
		TestTrue(TEXT("primitive ShieldMesh visible when defending"), HeroActor->IsShieldMeshVisible());
		HeroActor->PlayDefeat();
		for (int32 Step = 0; Step < 20; ++Step)
		{
			FakeNow += 0.05;
			TestWorld.Tick(0.05f);
		}
		TestTrue(TEXT("primitive defeated actor hides after tip-over"), HeroActor->IsHidden());
	});
}

#endif
