#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimSequence.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CombatantAnimSet.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Field/FieldGuardianActor.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/FieldInteractable.h"
#include "Field/FieldReliquaryActor.h"
#include "Field/FieldSanctumLayout.h"
#include "Field/FieldSanctumStage.h"
#include "Field/FieldShrineActor.h"
#include "Field/FieldThreatModel.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameRate.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedFieldActorsWorld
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
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			Ctx.SetCurrentWorld(World);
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

		~FScopedFieldActorsWorld()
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

	UAnimSequence* MakeTransientFieldClipWithDuration(const TCHAR* Name, USkeleton* InSkeleton, int32 FrameCount, int32 Fps = 30)
	{
		UAnimSequence* Clip = NewObject<UAnimSequence>(
			GetTransientPackage(),
			MakeUniqueObjectName(GetTransientPackage(), UAnimSequence::StaticClass(), Name));
		if (InSkeleton)
		{
			Clip->SetSkeleton(InSkeleton);
		}
#if WITH_EDITOR
		IAnimationDataController& Controller = Clip->GetController();
		Controller.OpenBracket(FText::FromString(TEXT("TestClipSetup")), false);
		Controller.InitializeModel();
		Controller.SetFrameRate(FFrameRate(Fps, 1), false);
		Controller.SetNumberOfFrames(FFrameNumber(FrameCount), false);
		Controller.NotifyPopulated();
		Controller.CloseBracket(false);
#endif
		return Clip;
	}
}

BEGIN_DEFINE_SPEC(FFieldActorsSpec, "Ascendant.Game.Field.Actors", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldActorsSpec)

void FFieldActorsSpec::Define()
{
	It(TEXT("spawns SanctumStage Hero Shrine Reliquary and Guardian with Threat Sigil sprint patrol and defeat state"), [this]()
	{
		FScopedFieldActorsWorld TestWorld;
		if (!TestTrue(TEXT("Created field actors test world"), TestWorld.Create()))
		{
			return;
		}

		const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();

		AFieldSanctumStage* Stage = TestWorld.World->SpawnActor<AFieldSanctumStage>();
		if (!TestNotNull(TEXT("Stage spawned"), Stage))
		{
			return;
		}
		Stage->BuildFromLayout(Placement);
		TestEqual(TEXT("Stage walkway instances match layout"), Stage->GetWalkwayInstanceCount(), Placement.Walkways.Num());
		TestEqual(TEXT("Stage staircase instances match layout"), Stage->GetStaircaseInstanceCount(), Placement.Staircases.Num());
		TestTrue(TEXT("Stage created brazier lights"), Stage->GetBrazierLightCount() > 0);

		auto VerifyBlockingCollision = [this](const TCHAR* Label, const UPrimitiveComponent* Comp)
		{
			if (TestNotNull(Label, Comp))
			{
				TestEqual(FString::Printf(TEXT("%s has QueryAndPhysics collision"), Label), Comp->GetCollisionEnabled(), ECollisionEnabled::QueryAndPhysics);
				TestEqual(FString::Printf(TEXT("%s uses WorldStatic object type"), Label), Comp->GetCollisionObjectType(), ECC_WorldStatic);
				TestEqual(FString::Printf(TEXT("%s blocks Pawn channel"), Label), Comp->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
			}
		};
		VerifyBlockingCollision(TEXT("WalkwaysHISM"), Stage->GetWalkwaysHISM());
		VerifyBlockingCollision(TEXT("StaircasesHISM"), Stage->GetStaircasesHISM());
		VerifyBlockingCollision(TEXT("BalustradesHISM"), Stage->GetBalustradesHISM());
		VerifyBlockingCollision(TEXT("InnerDaisComp"), Stage->GetInnerDaisComp());

		AFieldHeroCharacter* Hero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineSpawnLocation(),
			FRotator(0.0, FFieldSanctumLayout::GetShrineSpawnYaw(), 0.0));
		if (!TestNotNull(TEXT("Hero spawned"), Hero))
		{
			return;
		}
		TestTrue(TEXT("Hero uses skeletal animation rig"), Hero->IsUsingSkeletalAnim());
		if (TestNotNull(TEXT("Hero resolved skeletal mesh"), Hero->GetResolvedSkeletalMesh()))
		{
			TestEqual(TEXT("Hero resolves SKM_Dart"), Hero->GetResolvedSkeletalMesh()->GetName(), FString(TEXT("SKM_Dart")));
		}
		TestTrue(TEXT("Hero uses authored mesh materials"), Hero->IsUsingAuthoredMeshMaterials());
		TestEqual(TEXT("Hero preserves 6 authored PBR material slots"), Hero->GetCharacterMaterialCount(), 6);
		TestEqual(TEXT("Field Hero sheaths sword on weapon_back"), Hero->GetAttachedWeaponSocketName(), FName(TEXT("weapon_back")));

		const TCHAR* ExpectedDartMaterialNames[6] = {
			TEXT("M_Dart_CrimsonArmor"),
			TEXT("M_Dart_HairBlonde"),
			TEXT("M_Dart_HeadbandRed"),
			TEXT("M_Dart_Skin"),
			TEXT("M_Dart_DarkCloth"),
			TEXT("M_Dart_BrownLeather")
		};
		if (USkeletalMeshComponent* HeroMesh = Hero->GetMesh())
		{
			if (TestEqual(TEXT("Hero mesh exposes 6 material slots"), HeroMesh->GetNumMaterials(), 6))
			{
				TSet<FName> DistinctParentNames;
				for (int32 SlotIdx = 0; SlotIdx < 6; ++SlotIdx)
				{
					UMaterialInstanceDynamic* SlotMid = Cast<UMaterialInstanceDynamic>(HeroMesh->GetMaterial(SlotIdx));
					if (TestNotNull(FString::Printf(TEXT("Hero mesh slot %d has MID"), SlotIdx), SlotMid)
						&& TestNotNull(FString::Printf(TEXT("Hero mesh slot %d MID has parent"), SlotIdx), SlotMid->Parent.Get()))
					{
						TestEqual(
							FString::Printf(TEXT("Hero mesh slot %d inherits %s"), SlotIdx, ExpectedDartMaterialNames[SlotIdx]),
							SlotMid->Parent->GetName(),
							FString(ExpectedDartMaterialNames[SlotIdx]));
						DistinctParentNames.Add(SlotMid->Parent->GetFName());
					}
				}
				TestEqual(TEXT("Hero mesh uses 6 distinct M_Dart_* parent materials"), DistinctParentNames.Num(), 6);
			}
		}

		TestNearlyEqual(TEXT("Default walk speed is 420"), Hero->GetCharacterMovement()->MaxWalkSpeed, 420.0f, 0.1f);
		Hero->SetSprinting(true);
		TestNearlyEqual(TEXT("Sprint speed is 660"), Hero->GetCharacterMovement()->MaxWalkSpeed, 660.0f, 0.1f);
		Hero->SetSprinting(false);

		Hero->SetThreatVisual(EFieldThreatTier::Imminent, 0.90f);
		TestEqual(TEXT("Threat visual updated to Imminent"), Hero->GetThreatVisualTier(), EFieldThreatTier::Imminent);
		Hero->SetBattleTransitionAlpha(0.5f);
		TestTrue(TEXT("Spring arm zooms in during transition"), Hero->GetSpringArm() && Hero->GetSpringArm()->TargetArmLength < 420.0f);
		Hero->SetBattleTransitionAlpha(0.0f);

		AFieldShrineActor* Shrine = TestWorld.World->SpawnActor<AFieldShrineActor>(FFieldSanctumLayout::GetShrineLocation(), FRotator::ZeroRotator);
		TestNotNull(TEXT("Shrine spawned"), Shrine);
		TestTrue(TEXT("Shrine is interactable"), Shrine && Shrine->CanInteract());

		AFieldReliquaryActor* Reliquary = TestWorld.World->SpawnActor<AFieldReliquaryActor>(
			Placement.Reliquaries[0].Location,
			FRotator(0.0, Placement.Reliquaries[0].YawDegrees, 0.0));
		if (!TestNotNull(TEXT("Reliquary spawned"), Reliquary))
		{
			return;
		}
		Reliquary->InitializeReliquary(Placement.Reliquaries[0], false);
		TestTrue(TEXT("Unopened reliquary can interact"), Reliquary->CanInteract());
		Reliquary->SetOpenedState(true);
		TestFalse(TEXT("Opened reliquary cannot interact"), Reliquary->CanInteract());

		AFieldGuardianActor* Guardian = TestWorld.World->SpawnActor<AFieldGuardianActor>(
			Placement.Guardians[0].PatrolStart,
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("Guardian spawned"), Guardian))
		{
			return;
		}
		Guardian->InitializeGuardian(Placement.Guardians[0], false, true);
		const FVector InitialPos = Guardian->GetActorLocation();
		bool bTriggered = false;
		Guardian->UpdateAlertAndPatrol(0.5f, FVector::ZeroVector, true, bTriggered);
		TestFalse(TEXT("Distant hero does not trigger engage"), bTriggered);
		TestTrue(TEXT("Guardian moved along patrol path"), FVector::DistSquared2D(InitialPos, Guardian->GetActorLocation()) > 10.0);

		// Hero stepping into engage radius triggers combat
		Guardian->UpdateAlertAndPatrol(0.1f, Guardian->GetActorLocation() + FVector(50.0, 0.0, 0.0), true, bTriggered);
		TestTrue(TEXT("Hero within engage radius triggers combat"), bTriggered);

		// Defeated state hides guardian and suppresses triggers
		Guardian->SetDefeatedState(true);
		TestTrue(TEXT("Defeated guardian marked defeated"), Guardian->IsDefeated());
		TestTrue(TEXT("Defeated guardian hidden in game"), Guardian->IsHidden());
		bTriggered = false;
		Guardian->UpdateAlertAndPatrol(0.1f, Guardian->GetActorLocation(), true, bTriggered);
		TestFalse(TEXT("Defeated guardian never triggers engage"), bTriggered);

		TestEqual(TEXT("Sanctum layout defines 4 milestone guardians"), Placement.Guardians.Num(), 4);
		const TCHAR* ExpectedGuardianNames[4] = {
			TEXT("Husk Sentry"),
			TEXT("Obsidian Juggernaut"),
			TEXT("Astral Archon"),
			TEXT("Sanctum Sovereign")
		};
		for (int32 Idx = 0; Idx < Placement.Guardians.Num(); ++Idx)
		{
			const FFieldGuardianSpec& Spec = Placement.Guardians[Idx];
			AFieldGuardianActor* CheckedGuardian = TestWorld.World->SpawnActor<AFieldGuardianActor>(Spec.PatrolStart, FRotator::ZeroRotator);
			if (!TestNotNull(FString::Printf(TEXT("Guardian %d spawned"), Idx), CheckedGuardian))
			{
				continue;
			}
			CheckedGuardian->InitializeGuardian(Spec, false, true);
			TestNotNull(FString::Printf(TEXT("Guardian %d resolved skeletal rig"), Idx), CheckedGuardian->GetResolvedSkeletalMesh());
			TestTrue(FString::Printf(TEXT("Guardian %d uses skeletal anim"), Idx), CheckedGuardian->IsUsingSkeletalAnim());
			TestFalse(FString::Printf(TEXT("Guardian %d DisplayName non-empty"), Idx), CheckedGuardian->GetDisplayName().IsEmpty());
			TestNotEqual(
				FString::Printf(TEXT("Guardian %d DisplayName did not fall back to Outer Steps"), Idx),
				CheckedGuardian->GetDisplayName().ToString(),
				FString(TEXT("Outer Steps")));
			if (Idx < static_cast<int32>(UE_ARRAY_COUNT(ExpectedGuardianNames)))
			{
				TestEqual(
					FString::Printf(TEXT("Guardian %d DisplayName matches enemy asset"), Idx),
					CheckedGuardian->GetDisplayName().ToString(),
					FString(ExpectedGuardianNames[Idx]));
			}
			if (Spec.GuardianId == TEXT("Guardian_SanctumSovereign"))
			{
				if (const USkeletalMesh* SovereignMesh = CheckedGuardian->GetResolvedSkeletalMesh())
				{
					TestEqual(
						TEXT("Sovereign guardian resolves Humanoid skeletal mesh"),
						SovereignMesh->GetFName(),
						FName(TEXT("SKM_Humanoid")));
				}
				bool bSovereignAggro = false;
				const FVector SovereignStartPos = CheckedGuardian->GetActorLocation();
				CheckedGuardian->UpdateAlertAndPatrol(0.25f, SovereignStartPos, true, bSovereignAggro);
				TestFalse(TEXT("Guardian_SanctumSovereign never triggers proximity aggro"), bSovereignAggro);
				TestTrue(TEXT("Guardian_SanctumSovereign stays stationary"), CheckedGuardian->GetActorLocation().Equals(SovereignStartPos, 0.1));
			}
			CheckedGuardian->Destroy();
		}

		TestWorld.Tick(0.033f);
	});

	It(TEXT("handles Hero movement freeze anim cues Shrine shimmer Reliquary metadata and Guardian lock chase pause and idempotent Stage rebuild"), [this]()
	{
		FScopedFieldActorsWorld TestWorld;
		if (!TestTrue(TEXT("Created field actors edge case test world"), TestWorld.Create()))
		{
			return;
		}

		const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();

		// Idempotent stage rebuild
		AFieldSanctumStage* Stage = TestWorld.World->SpawnActor<AFieldSanctumStage>();
		if (!TestNotNull(TEXT("Stage spawned"), Stage))
		{
			return;
		}
		Stage->BuildFromLayout(Placement);
		Stage->BuildFromLayout(Placement);
		TestEqual(TEXT("Idempotent walkway count"), Stage->GetWalkwayInstanceCount(), Placement.Walkways.Num());
		TestEqual(TEXT("Idempotent staircase count"), Stage->GetStaircaseInstanceCount(), Placement.Staircases.Num());
		TestEqual(TEXT("Idempotent brazier light count"), Stage->GetBrazierLightCount(), Placement.Braziers.Num());

		// Hero movement freeze, sprint restore, threat sigil Safe/Low/Rising, and anim cues
		AFieldHeroCharacter* Hero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineSpawnLocation(),
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("Hero spawned"), Hero))
		{
			return;
		}
		TestEqual(TEXT("Initial anim cue is Idle"), Hero->GetActiveAnimCue(), EBattleAnimCue::Idle);
		if (TestNotNull(TEXT("Field Hero starts on FieldIdle sequence"), Hero->GetActiveFieldSequence()))
		{
			TestTrue(TEXT("Initial field clip is FieldIdle"), Hero->GetActiveFieldSequence()->GetName().Contains(TEXT("FieldIdle")));
		}
		Hero->SetSprinting(true);
		Hero->SetMovementFrozen(true);
		TestTrue(TEXT("Hero reports frozen"), Hero->IsMovementFrozen());
		TestNearlyEqual(TEXT("Frozen hero MaxWalkSpeed is zero"), Hero->GetCharacterMovement()->MaxWalkSpeed, 0.0f, 0.1f);
		Hero->SetMovementFrozen(false);
		TestFalse(TEXT("Hero unfrozen"), Hero->IsMovementFrozen());
		TestNearlyEqual(TEXT("Unfreezing restores sprint speed"), Hero->GetCharacterMovement()->MaxWalkSpeed, 660.0f, 0.1f);

		Hero->GetCharacterMovement()->Velocity = FVector(180.0, 0.0, 0.0);
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("Slow walking hero reports RunForward cue"), Hero->GetActiveAnimCue(), EBattleAnimCue::RunForward);
		if (TestNotNull(TEXT("Slow walking hero plays FieldWalk sequence"), Hero->GetActiveFieldSequence()))
		{
			TestTrue(TEXT("Slow walking clip is FieldWalk"), Hero->GetActiveFieldSequence()->GetName().Contains(TEXT("FieldWalk")));
		}

		Hero->GetCharacterMovement()->Velocity = FVector(420.0, 0.0, 0.0);
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("Moving hero transitions to RunForward"), Hero->GetActiveAnimCue(), EBattleAnimCue::RunForward);
		if (TestNotNull(TEXT("Running hero plays FieldRun sequence"), Hero->GetActiveFieldSequence()))
		{
			TestTrue(TEXT("Running clip is FieldRun"), Hero->GetActiveFieldSequence()->GetName().Contains(TEXT("FieldRun")));
		}
		Hero->SetMovementFrozen(true);
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("Frozen hero transitions back to Idle"), Hero->GetActiveAnimCue(), EBattleAnimCue::Idle);

		Hero->SetThreatVisual(EFieldThreatTier::Low, 0.2f);
		TestEqual(TEXT("Threat tier Low"), Hero->GetThreatVisualTier(), EFieldThreatTier::Low);
		Hero->SetThreatVisual(EFieldThreatTier::Rising, 0.6f);
		TestEqual(TEXT("Threat tier Rising"), Hero->GetThreatVisualTier(), EFieldThreatTier::Rising);
		Hero->SetThreatVisual(EFieldThreatTier::Safe, 0.0f);
		TestEqual(TEXT("Threat tier Safe"), Hero->GetThreatVisualTier(), EFieldThreatTier::Safe);

		// Shrine interactable & shimmer
		AFieldShrineActor* Shrine = TestWorld.World->SpawnActor<AFieldShrineActor>(FFieldSanctumLayout::GetShrineLocation(), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("Shrine spawned"), Shrine))
		{
			return;
		}
		IFieldInteractable* ShrineInteract = Cast<IFieldInteractable>(Shrine);
		TestNotNull(TEXT("Shrine implements IFieldInteractable"), ShrineInteract);
		TestFalse(TEXT("Shrine prompt is non-empty"), Shrine->GetInteractPrompt().IsEmpty());
		TestTrue(TEXT("Shrine interact location matches spawn"), Shrine->GetInteractLocation().Equals(FFieldSanctumLayout::GetShrineLocation(), 1.0));
		Shrine->PlayRestShimmer();
		Shrine->ExecuteInteract(nullptr);

		// Reliquary metadata & interface
		AFieldReliquaryActor* Reliquary = TestWorld.World->SpawnActor<AFieldReliquaryActor>(
			Placement.Reliquaries[2].Location,
			FRotator(0.0, Placement.Reliquaries[2].YawDegrees, 0.0));
		if (!TestNotNull(TEXT("Reliquary spawned"), Reliquary))
		{
			return;
		}
		Reliquary->InitializeReliquary(Placement.Reliquaries[2], false);
		TestEqual(TEXT("Reliquary Id matches spec"), Reliquary->GetReliquaryId(), Placement.Reliquaries[2].ReliquaryId);
		TestEqual(TEXT("Reliquary contents count matches spec"), Reliquary->GetContents().Num(), Placement.Reliquaries[2].Contents.Num());
		TestFalse(TEXT("Unopened reliquary has prompt"), Reliquary->GetInteractPrompt().IsEmpty());
		Reliquary->ExecuteInteract(nullptr);

		// Guardian 1 (DA_Enemy_ObsidianJuggernaut exists on disk): locked suppression, pause, chase, and bCanAggro=false
		const FFieldGuardianSpec& JuggSpec = Placement.Guardians[1];
		AFieldGuardianActor* Guardian = TestWorld.World->SpawnActor<AFieldGuardianActor>(JuggSpec.PatrolStart, FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("Guardian 1 spawned"), Guardian))
		{
			return;
		}
		Guardian->InitializeGuardian(JuggSpec, false, false);
		TestEqual(TEXT("Guardian Id matches spec"), Guardian->GetGuardianId(), JuggSpec.GuardianId);
		TestEqual(TEXT("Guardian EncounterIndex matches spec"), Guardian->GetEncounterIndex(), JuggSpec.EncounterIndex);
		TestFalse(TEXT("Guardian DisplayName non-empty"), Guardian->GetDisplayName().IsEmpty());
		TestFalse(TEXT("Guardian unlocked state starts false"), Guardian->IsUnlocked());
		const FString LockedPrompt = Guardian->GetInteractPrompt().ToString();

		bool bTriggered = false;
		// Even inside engage radius, locked guardian never triggers automatic combat
		Guardian->UpdateAlertAndPatrol(0.1f, Guardian->GetActorLocation() + FVector(40.0, 0.0, 0.0), true, bTriggered);
		TestFalse(TEXT("Locked guardian never triggers aggro engage"), bTriggered);

		// Unlock and verify prompt changes and bCanAggro=false suppresses engage
		Guardian->SetUnlockedState(true);
		TestTrue(TEXT("Guardian unlocked state true"), Guardian->IsUnlocked());
		TestNotEqual(TEXT("Unlocked prompt differs from locked prompt"), Guardian->GetInteractPrompt().ToString(), LockedPrompt);

		Guardian->UpdateAlertAndPatrol(0.1f, Guardian->GetActorLocation() + FVector(40.0, 0.0, 0.0), false, bTriggered);
		TestFalse(TEXT("bCanAggro=false suppresses engage"), bTriggered);

		// Chase moves guardian toward hero within SightRadius
		const FVector PreChaseLoc = Guardian->GetActorLocation();
		const FVector ChaseTarget = PreChaseLoc + FVector(500.0, 0.0, 0.0);
		Guardian->UpdateAlertAndPatrol(0.4f, ChaseTarget, true, bTriggered);
		TestFalse(TEXT("Hero at 500 cm is outside EngageRadius"), bTriggered);
		TestTrue(TEXT("Chasing guardian moved in +X toward Hero"), Guardian->GetActorLocation().X > PreChaseLoc.X + 20.0);

		// Pause freezes patrol & aggro
		const FVector PausedLoc = Guardian->GetActorLocation();
		Guardian->SetPatrolPaused(true);
		Guardian->UpdateAlertAndPatrol(0.5f, PausedLoc + FVector(10.0, 0.0, 0.0), true, bTriggered);
		TestFalse(TEXT("Paused guardian does not trigger engage"), bTriggered);
		TestTrue(TEXT("Paused guardian does not move"), Guardian->GetActorLocation().Equals(PausedLoc, 0.1));
		Guardian->ExecuteInteract(nullptr);

		TestWorld.Tick(0.033f);
	});

	It(TEXT("transitions Dart into FieldIdleFidget after 5.5s idle, returns to FieldIdle after clip ends, and interrupts immediately on movement"), [this]()
	{
		FScopedFieldActorsWorld TestWorld;
		if (!TestTrue(TEXT("Created fidget test world"), TestWorld.Create()))
		{
			return;
		}

		AFieldHeroCharacter* Hero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineSpawnLocation(),
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("Hero spawned"), Hero))
		{
			return;
		}

		USkeleton* ClipSkeleton = Hero->GetResolvedSkeletalMesh() ? Hero->GetResolvedSkeletalMesh()->GetSkeleton() : nullptr;
		if (!ClipSkeleton)
		{
			if (USkeletalMesh* FallbackSkel = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube")))
			{
				ClipSkeleton = FallbackSkel->GetSkeleton();
			}
		}
		if (!TestNotNull(TEXT("Resolved test skeleton for transient clips"), ClipSkeleton))
		{
			return;
		}

		UCombatantAnimSet* AnimSet = NewObject<UCombatantAnimSet>(GetTransientPackage());
		UAnimSequence* FieldIdleClip = MakeTransientFieldClipWithDuration(TEXT("TransientFieldIdle"), ClipSkeleton, 30);
		UAnimSequence* FieldWalkClip = MakeTransientFieldClipWithDuration(TEXT("TransientFieldWalk"), ClipSkeleton, 30);
		UAnimSequence* FieldRunClip = MakeTransientFieldClipWithDuration(TEXT("TransientFieldRun"), ClipSkeleton, 30);
		UAnimSequence* FieldFidgetClip = MakeTransientFieldClipWithDuration(TEXT("TransientFieldIdleFidget"), ClipSkeleton, 60);
		if (!TestTrue(TEXT("FieldIdleFidget clip duration > 1.5s"), FieldFidgetClip->GetPlayLength() > 1.5f))
		{
			return;
		}

		AnimSet->SetFieldClips(FieldIdleClip, FieldWalkClip, FieldRunClip, FieldFidgetClip);
		Hero->SetAnimSetForTesting(AnimSet);

		TestFalse(TEXT("Hero starts on FieldIdle rather than fidget"), Hero->IsPlayingFieldIdleFidget());
		TestEqual(TEXT("Active sequence starts as FieldIdleClip"), Hero->GetActiveFieldSequence(), FieldIdleClip);

		for (int32 Step = 0; Step < 54; ++Step)
		{
			TestWorld.Tick(0.1f);
		}
		TestFalse(TEXT("At 5.4s Hero has not entered FieldIdleFidget"), Hero->IsPlayingFieldIdleFidget());
		TestEqual(TEXT("At 5.4s sequence is still FieldIdleClip"), Hero->GetActiveFieldSequence(), FieldIdleClip);

		for (int32 Step = 0; Step < 2; ++Step)
		{
			TestWorld.Tick(0.1f);
		}
		TestTrue(TEXT("After 5.5s Hero enters FieldIdleFidget"), Hero->IsPlayingFieldIdleFidget());
		TestEqual(TEXT("Active sequence switches to FieldIdleFidgetClip"), Hero->GetActiveFieldSequence(), FieldFidgetClip);

		for (int32 Step = 0; Step < 22; ++Step)
		{
			TestWorld.Tick(0.1f);
		}
		TestFalse(TEXT("After fidget clip completes Hero exits FieldIdleFidget"), Hero->IsPlayingFieldIdleFidget());
		TestEqual(TEXT("Active sequence returns to FieldIdleClip"), Hero->GetActiveFieldSequence(), FieldIdleClip);

		for (int32 Step = 0; Step < 56; ++Step)
		{
			TestWorld.Tick(0.1f);
		}
		TestTrue(TEXT("Second idle wait triggers FieldIdleFidget"), Hero->IsPlayingFieldIdleFidget());
		TestEqual(TEXT("Active sequence is FieldIdleFidgetClip before movement"), Hero->GetActiveFieldSequence(), FieldFidgetClip);

		Hero->GetCharacterMovement()->Velocity = FVector(180.0, 0.0, 0.0);
		TestWorld.Tick(0.05f);
		TestFalse(TEXT("Movement immediately interrupts FieldIdleFidget"), Hero->IsPlayingFieldIdleFidget());
		TestEqual(TEXT("Movement switches cue to RunForward"), Hero->GetActiveAnimCue(), EBattleAnimCue::RunForward);
		TestEqual(TEXT("Movement switches sequence to FieldWalkClip"), Hero->GetActiveFieldSequence(), FieldWalkClip);

		Hero->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		TestWorld.Tick(0.05f);
		for (int32 Step = 0; Step < 56; ++Step)
		{
			TestWorld.Tick(0.1f);
		}
		TestTrue(TEXT("Third idle wait triggers FieldIdleFidget"), Hero->IsPlayingFieldIdleFidget());
		Hero->SetMovementFrozen(true);
		TestFalse(TEXT("SetMovementFrozen(true) immediately clears FieldIdleFidget"), Hero->IsPlayingFieldIdleFidget());
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("Frozen hero returns to FieldIdleClip"), Hero->GetActiveFieldSequence(), FieldIdleClip);

		Hero->SetMovementFrozen(false);
		for (int32 Step = 0; Step < 56; ++Step)
		{
			TestWorld.Tick(0.1f);
		}
		TestTrue(TEXT("Fourth idle wait triggers FieldIdleFidget"), Hero->IsPlayingFieldIdleFidget());
		Hero->SetSprinting(true);
		TestFalse(TEXT("SetSprinting(true) immediately clears FieldIdleFidget"), Hero->IsPlayingFieldIdleFidget());
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("Sprinting hero returns to FieldIdleClip while stationary"), Hero->GetActiveFieldSequence(), FieldIdleClip);
	});
}

#endif
