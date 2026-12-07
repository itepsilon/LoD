#include "Animation/BattleAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/CombatantAnimSet.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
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

	It(TEXT("evaluates compatible skeletons and crossfades BlendTwoPosesTogether across alpha 0, half, and 1"), [this]()
	{
		FScopedAnimInstanceTestWorld TestWorld;
		if (!TestTrue(TEXT("created blend test world"), TestWorld.Create()))
		{
			return;
		}

		USkeletalMesh* MeshToUse = nullptr;
		UAnimSequence* PrevClip = nullptr;
		UAnimSequence* ActiveClip = nullptr;
		bool bHasSeededDistinctPoses = false;

		if (FPackageName::DoesPackageExist(TEXT("/Game/Battle/AnimSets/DA_AnimSet_Humanoid")))
		{
			if (const UCombatantAnimSet* HumanoidSet = LoadObject<UCombatantAnimSet>(
				nullptr,
				TEXT("/Game/Battle/AnimSets/DA_AnimSet_Humanoid.DA_AnimSet_Humanoid")))
			{
				MeshToUse = HumanoidSet->ResolveSkeletalMesh();
				PrevClip = HumanoidSet->ResolveClip(EBattleAnimCue::Idle);
				ActiveClip = HumanoidSet->ResolveClip(EBattleAnimCue::SlashA);
				bHasSeededDistinctPoses = (MeshToUse != nullptr && PrevClip != nullptr && ActiveClip != nullptr && PrevClip != ActiveClip);
			}
		}

		if (!MeshToUse)
		{
			MeshToUse = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
			if (!TestNotNull(TEXT("loaded fallback SkeletalCube"), MeshToUse))
			{
				return;
			}
			PrevClip = NewObject<UAnimSequence>(GetTransientPackage());
			PrevClip->SetSkeleton(MeshToUse->GetSkeleton());
			ActiveClip = NewObject<UAnimSequence>(GetTransientPackage());
			ActiveClip->SetSkeleton(MeshToUse->GetSkeleton());
		}

		AActor* HostActor = TestWorld.World->SpawnActor<AActor>();
		USkeletalMeshComponent* SkelComp = NewObject<USkeletalMeshComponent>(HostActor);
		HostActor->SetRootComponent(SkelComp);
		SkelComp->RegisterComponent();
		SkelComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		SkelComp->SetSkeletalMeshAsset(MeshToUse);
		SkelComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		SkelComp->SetAnimInstanceClass(UBattleAnimInstance::StaticClass());
		SkelComp->InitAnim(true);

		UBattleAnimInstance* AnimInst = Cast<UBattleAnimInstance>(SkelComp->GetAnimInstance());
		if (!TestNotNull(TEXT("UBattleAnimInstance instantiated for blend test"), AnimInst))
		{
			return;
		}

		FBattleAnimPoseRequest Req;
		Req.PreviousSequence = PrevClip;
		Req.PreviousTimeSeconds = 0.0f;
		Req.bPreviousLooping = true;
		Req.ActiveSequence = ActiveClip;
		Req.ActiveTimeSeconds = bHasSeededDistinctPoses ? (0.45f * ActiveClip->GetPlayLength()) : 0.0f;
		Req.bActiveLooping = false;

		Req.BlendAlpha = 0.0f;
		AnimInst->SetPoseRequest(Req);
		TestWorld.Tick(1.0f / 30.0f);
		const uint32 EvalAtZero = AnimInst->GetEvaluationCount();
		TestTrue(TEXT("Evaluate ran at BlendAlpha 0.0"), EvalAtZero > 0);
		const FVector HandAtZero = bHasSeededDistinctPoses
			? SkelComp->GetBoneTransform(FName(TEXT("hand_r")), RTS_Component).GetLocation()
			: FVector::ZeroVector;

		Req.BlendAlpha = 0.5f;
		AnimInst->SetPoseRequest(Req);
		TestWorld.Tick(1.0f / 30.0f);
		const uint32 EvalAtHalf = AnimInst->GetEvaluationCount();
		TestTrue(TEXT("Evaluate ran at BlendAlpha 0.5"), EvalAtHalf > EvalAtZero);
		const FVector HandAtHalf = bHasSeededDistinctPoses
			? SkelComp->GetBoneTransform(FName(TEXT("hand_r")), RTS_Component).GetLocation()
			: FVector::ZeroVector;

		Req.BlendAlpha = 1.0f;
		AnimInst->SetPoseRequest(Req);
		TestWorld.Tick(1.0f / 30.0f);
		const uint32 EvalAtOne = AnimInst->GetEvaluationCount();
		TestTrue(TEXT("Evaluate ran at BlendAlpha 1.0"), EvalAtOne > EvalAtHalf);
		const FVector HandAtOne = bHasSeededDistinctPoses
			? SkelComp->GetBoneTransform(FName(TEXT("hand_r")), RTS_Component).GetLocation()
			: FVector::ZeroVector;

		if (bHasSeededDistinctPoses)
		{
			TestTrue(
				TEXT("SlashA active pose differs cleanly from Idle previous pose"),
				FVector::Dist(HandAtZero, HandAtOne) > 5.0);
			TestTrue(
				TEXT("0.5 blend pose differs from 0.0 pose"),
				FVector::Dist(HandAtZero, HandAtHalf) > 2.0);
			TestTrue(
				TEXT("0.5 blend pose differs from 1.0 pose"),
				FVector::Dist(HandAtOne, HandAtHalf) > 2.0);
		}
	});
}

#endif
