#include "Animation/BattleAnimInstance.h"
#include "Arena/BattleCameraRig.h"
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Data/CombatantAnimSet.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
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

	It(TEXT("defers ReturnHome and Overview reset on non-zero StrikeEnded pacing so finisher follow-through completes"), [this]()
	{
		FScopedAnimWorld TestWorld;
		if (!TestTrue(TEXT("created paced anim world"), TestWorld.Create()))
		{
			return;
		}

		USkeletalMesh* TestMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
		if (!TestNotNull(TEXT("SkeletalCube loaded"), TestMesh))
		{
			return;
		}

		UCombatantAnimSet* HeroAnimSet = MakeTransientTestAnimSet(TestMesh);
		UCombatantAnimSet* EnemyAnimSet = MakeTransientTestAnimSet(TestMesh);

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 42);
		Encounter->Party[0]->SetVisualAnimSet(HeroAnimSet);
		Encounter->Enemies[0]->MaxHP = 800;
		Encounter->Enemies[0]->SetVisualAnimSet(EnemyAnimSet);

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 100.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->Pacing.StrikeEnded = 0.7f;
		Director->bAutoPlay = false;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		ABattleCombatantActor* HeroActor = Director->GetCombatantActor(0);
		if (!TestNotNull(TEXT("hero spawned"), HeroActor))
		{
			return;
		}

		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("AwaitingCommand reached"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 200.0;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("entered Striking"), Director->GetFlowState(), EBattleFlowState::Striking);

		// Beat 0 -> Beat 1 -> Beat 2
		FakeNow = 200.80;
		TestWorld.Tick(0.016f);
		Director->StrikePressedAt(200.80);

		FakeNow = 200.90;
		TestWorld.Tick(0.10f);
		FakeNow = 200.92;
		TestWorld.Tick(0.016f);

		FakeNow = 201.40;
		TestWorld.Tick(0.016f);
		Director->StrikePressedAt(201.40);

		FakeNow = 201.50;
		TestWorld.Tick(0.10f);
		FakeNow = 201.52;
		TestWorld.Tick(0.016f);

		FakeNow = 202.00;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("final beat on StrikeFinisher"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		Director->StrikePressedAt(202.00);

		// 0.04s after press (inside 0.08s hit-stop): ChainStrikeEnded is queued/paced, but StrikeFinisher holds contact on StrikeCloseUp.
		for (int32 Step = 0; Step < 2; ++Step)
		{
			FakeNow += 0.02;
			TestWorld.Tick(0.02f);
		}
		TestEqual(TEXT("stays on StrikeFinisher during hit-stop"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		TestNearlyEqual(TEXT("contact pose frozen during hit-stop"), HeroActor->GetCurrentAnimSample().ActiveNormalizedTime, 0.48f, 1e-3f);
		TestEqual(TEXT("camera stays on StrikeCloseUp during follow-through"), Director->GetCameraRig()->GetShot(), EBattleShot::StrikeCloseUp);

		// 0.26s after press (hit-stop released, before ~0.364s deferred ReturnHome): follow-through advances past 0.70.
		for (int32 Step = 0; Step < 11; ++Step)
		{
			FakeNow += 0.02;
			TestWorld.Tick(0.02f);
		}
		TestEqual(TEXT("remains on StrikeFinisher through follow-through"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		TestTrue(TEXT("finisher follow-through advanced > 0.70"), HeroActor->GetCurrentAnimSample().ActiveNormalizedTime > 0.70f);
		TestEqual(TEXT("camera remains on StrikeCloseUp before ReturnHome"), Director->GetCameraRig()->GetShot(), EBattleShot::StrikeCloseUp);

		// 0.42s after press (past ~0.364s deferred delay, inside 0.30s ReturnHome): transitions cleanly to ReturnHome and Overview.
		for (int32 Step = 0; Step < 8; ++Step)
		{
			FakeNow += 0.02;
			TestWorld.Tick(0.02f);
		}
		TestEqual(TEXT("deferred ReturnHome triggered"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::ReturnHome);
		TestEqual(TEXT("camera reset to Overview on ReturnHome"), Director->GetCameraRig()->GetShot(), EBattleShot::Overview);

		// Finish ReturnHome -> settles into Idle.
		for (int32 Step = 0; Step < 18; ++Step)
		{
			FakeNow += 0.02;
			TestWorld.Tick(0.02f);
		}
		TestEqual(TEXT("ReturnHome settled to Idle"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::Idle);
	});

	It(TEXT("attaches seeded signature weapon directly to SkeletalComp weapon_r socket"), [this]()
	{
		if (!FPackageName::DoesPackageExist(TEXT("/Game/Battle/AnimSets/DA_AnimSet_Humanoid"))
			|| !FPackageName::DoesPackageExist(TEXT("/Game/Weapons/SM_Weapon_Broadblade")))
		{
			return;
		}

		UCombatantAnimSet* HumanoidSet = LoadObject<UCombatantAnimSet>(
			nullptr,
			TEXT("/Game/Battle/AnimSets/DA_AnimSet_Humanoid.DA_AnimSet_Humanoid"));
		UStaticMesh* Broadblade = LoadObject<UStaticMesh>(
			nullptr,
			TEXT("/Game/Weapons/SM_Weapon_Broadblade.SM_Weapon_Broadblade"));
		if (!TestNotNull(TEXT("DA_AnimSet_Humanoid loaded"), HumanoidSet)
			|| !TestNotNull(TEXT("SM_Weapon_Broadblade loaded"), Broadblade))
		{
			return;
		}

		FScopedAnimWorld TestWorld;
		if (!TestTrue(TEXT("created socket test world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 7);
		Encounter->Party[0]->SetVisualAnimSet(HumanoidSet);
		Encounter->Party[0]->SetVisualWeapon(Broadblade, FName(TEXT("weapon_r")), FTransform::Identity, FLinearColor::White);
		Encounter->Enemies[0]->SetVisualAnimSet(HumanoidSet);

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		ABattleCombatantActor* HeroActor = Director->GetCombatantActor(0);
		if (!TestNotNull(TEXT("hero spawned"), HeroActor))
		{
			return;
		}
		USkeletalMeshComponent* SkelComp = HeroActor->FindComponentByClass<USkeletalMeshComponent>();
		UStaticMeshComponent* WeaponComp = HeroActor->GetWeaponMeshComponent();
		if (TestNotNull(TEXT("SkeletalComp found"), SkelComp) && TestNotNull(TEXT("WeaponMeshComp found"), WeaponComp))
		{
			TestEqual(TEXT("weapon attaches directly to SkeletalComp"), WeaponComp->GetAttachParent(), static_cast<USceneComponent*>(SkelComp));
			TestEqual(TEXT("weapon attaches to weapon_r socket"), WeaponComp->GetAttachSocketName(), FName(TEXT("weapon_r")));
		}
	});
}

#endif
