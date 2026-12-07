#include "Animation/BattleAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedAnimInstanceTestWorld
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

		~FScopedAnimInstanceTestWorld()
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

BEGIN_DEFINE_SPEC(FBattleAnimInstanceSpec, "Ascendant.Game.Anim.Instance", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAnimInstanceSpec)

void FBattleAnimInstanceSpec::Define()
{
	It(TEXT("evaluates ref pose safely on null and mismatched-skeleton sequences without warnings"), [this]()
	{
		FScopedAnimInstanceTestWorld TestWorld;
		if (!TestTrue(TEXT("created test world"), TestWorld.Create()))
		{
			return;
		}

		USkeletalMesh* TestMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
		if (!TestNotNull(TEXT("loaded Engine SkeletalCube"), TestMesh))
		{
			return;
		}

		AActor* HostActor = TestWorld.World->SpawnActor<AActor>();
		USkeletalMeshComponent* SkelComp = NewObject<USkeletalMeshComponent>(HostActor);
		HostActor->SetRootComponent(SkelComp);
		SkelComp->RegisterComponent();
		SkelComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		SkelComp->SetSkeletalMeshAsset(TestMesh);
		SkelComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		SkelComp->SetAnimInstanceClass(UBattleAnimInstance::StaticClass());
		SkelComp->InitAnim(true);

		UBattleAnimInstance* AnimInst = Cast<UBattleAnimInstance>(SkelComp->GetAnimInstance());
		if (!TestNotNull(TEXT("UBattleAnimInstance instantiated"), AnimInst))
		{
			return;
		}

		// Null sequence falls back cleanly to ref pose and increments EvaluationCount.
		FBattleAnimPoseRequest NullReq;
		NullReq.ActiveSequence = nullptr;
		NullReq.BlendAlpha = 1.5f;
		AnimInst->SetPoseRequest(NullReq);
		TestNearlyEqual(TEXT("BlendAlpha clamped to 1"), AnimInst->GetPoseRequest().BlendAlpha, 1.0f, 1e-4f);

		TestWorld.Tick(1.0f / 30.0f);
		const uint32 EvalAfterNull = AnimInst->GetEvaluationCount();
		TestTrue(TEXT("Evaluate executed on null request"), EvalAfterNull > 0);

		// Mismatched skeleton sequence is filtered safely on the game thread in PreUpdate.
		USkeleton* UnrelatedSkeleton = NewObject<USkeleton>(GetTransientPackage());
		UAnimSequence* MismatchedSeq = NewObject<UAnimSequence>(GetTransientPackage());
		MismatchedSeq->SetSkeleton(UnrelatedSkeleton);

		FBattleAnimPoseRequest MismatchReq;
		MismatchReq.ActiveSequence = MismatchedSeq;
		MismatchReq.ActiveTimeSeconds = 0.2f;
		MismatchReq.PreviousSequence = MismatchedSeq;
		MismatchReq.PreviousTimeSeconds = 0.1f;
		MismatchReq.BlendAlpha = 0.5f;
		AnimInst->SetPoseRequest(MismatchReq);

		TestWorld.Tick(1.0f / 30.0f);
		TestTrue(TEXT("Evaluate executed cleanly with mismatched skeleton"), AnimInst->GetEvaluationCount() > EvalAfterNull);
	});
}

#endif
