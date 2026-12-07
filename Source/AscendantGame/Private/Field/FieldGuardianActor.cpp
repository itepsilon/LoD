#include "Field/FieldGuardianActor.h"
#include "Animation/AnimSequence.h"
#include "Animation/BattleAnimInstance.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BattleDefinitions.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Field/FieldVisualHelpers.h"
#include "Game/FieldPlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UI/BattleText.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr double GuardianMaxChaseLeashCm = 900.0;
	constexpr float GuardianChaseSpeedMultiplier = 1.45f;
	constexpr float GuardianAnimCrossfadeDuration = 0.15f;

	FText MakeFallbackGuardianDisplayName(const FFieldGuardianSpec& InSpec)
	{
		FString Raw = !InSpec.GuardianId.IsNone()
			? InSpec.GuardianId.ToString()
			: (!InSpec.MatchingEncounterId.IsNone() ? InSpec.MatchingEncounterId.ToString() : FString(TEXT("SanctumGuardian")));
		Raw.RemoveFromStart(TEXT("Guardian_"));
		Raw.ReplaceInline(TEXT("_"), TEXT(" "));

		FString Spaced;
		Spaced.Reserve(Raw.Len() + 8);
		for (int32 Idx = 0; Idx < Raw.Len(); ++Idx)
		{
			const TCHAR Ch = Raw[Idx];
			if (Idx > 0 && FChar::IsUpper(Ch) && FChar::IsLower(Raw[Idx - 1]))
			{
				Spaced.AppendChar(TEXT(' '));
			}
			Spaced.AppendChar(Ch);
		}
		return FText::FromString(Spaced.IsEmpty() ? TEXT("Sanctum Guardian") : Spaced);
	}
}

AFieldGuardianActor::AFieldGuardianActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(SceneRoot);

	ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));
	ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	FallbackCubeMesh = CubeFinder.Object;
	FallbackCylinderMesh = CylinderFinder.Object;
	FallbackSphereMesh = SphereFinder.Object;
	FallbackConeMesh = ConeFinder.Object;
	FallbackMaterial = BasicMatFinder.Object;

	SkeletalComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalComp"));
	SkeletalComp->SetupAttachment(VisualRoot);
	SkeletalComp->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
	SkeletalComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkeletalComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	SkeletalComp->SetVisibility(false);

	WeaponMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMeshComp"));
	WeaponMeshComp->SetupAttachment(SkeletalComp);
	WeaponMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMeshComp->SetVisibility(false);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(VisualRoot);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(VisualRoot);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	AlertRingComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AlertRingComp"));
	AlertRingComp->SetupAttachment(SceneRoot);
	if (FallbackCylinderMesh)
	{
		AlertRingComp->SetStaticMesh(FallbackCylinderMesh);
	}
	AlertRingComp->SetRelativeLocation(FVector(0.0, 0.0, 1.0));
	AlertRingComp->SetRelativeScale3D(FVector(3.8, 3.8, 0.02));
	AlertRingComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AlertRingComp->SetCastShadow(false);

	DisplayName = NSLOCTEXT("AscendantField", "DefaultGuardianName", "Sanctum Guardian");
}

void AFieldGuardianActor::BeginPlay()
{
	Super::BeginPlay();
	if (!bVisualsBuilt)
	{
		BuildVisualGeometry();
		UpdateAlertRingVisual();
	}
}

void AFieldGuardianActor::InitializeGuardian(const FFieldGuardianSpec& InSpec, bool bInDefeated, bool bInUnlocked)
{
	Spec = InSpec;
	bUnlocked = bInUnlocked;
	bPatrolPaused = false;
	bChasing = false;
	bPatrollingToEnd = true;

	SetActorLocation(Spec.PatrolStart);
	const FVector PatrolDir2D(Spec.PatrolEnd.X - Spec.PatrolStart.X, Spec.PatrolEnd.Y - Spec.PatrolStart.Y, 0.0);
	if (!PatrolDir2D.IsNearlyZero())
	{
		SetActorRotation(PatrolDir2D.Rotation());
	}
	else
	{
		SetActorRotation(FRotator(0.0, Spec.IdleYawDegrees, 0.0));
	}

	BuildVisualGeometry();
	SetDefeatedState(bInDefeated);
	UpdateAlertRingVisual();
}

void AFieldGuardianActor::BuildVisualGeometry()
{
	bVisualsBuilt = true;
	bUsingSkeletalAnim = false;

	LoadedEnemyDef = nullptr;
	LoadedCombatantDef = nullptr;
	LoadedAnimSet = nullptr;
	LoadedSkeletalMesh = nullptr;
	LoadedWeaponMesh = nullptr;
	PreloadedClips.Reset();
	ActiveAnimInstance = nullptr;
	BodyMaterials.Reset();
	WeaponMaterials.Reset();

	FCombatantVisualSpec Visual;
	Visual.Tint = FLinearColor(0.55f, 0.30f, 0.34f);
	Visual.Scale = 1.05f;
	DisplayName = MakeFallbackGuardianDisplayName(Spec);

	if (!Spec.EnemyAssetPath.IsEmpty())
	{
		if (UObject* LoadedDefObj = FieldActorHelpers::ResolveAssetQuietly<UObject>(Spec.EnemyAssetPath))
		{
			if (UEnemyDefinition* EnemyDef = Cast<UEnemyDefinition>(LoadedDefObj))
			{
				LoadedEnemyDef = EnemyDef;
				Visual = EnemyDef->Visual;
				if (!EnemyDef->DisplayName.IsEmpty())
				{
					DisplayName = EnemyDef->DisplayName;
				}
			}
			else if (UCombatantDefinition* CombatantDef = Cast<UCombatantDefinition>(LoadedDefObj))
			{
				LoadedCombatantDef = CombatantDef;
				Visual = CombatantDef->Visual;
				if (!CombatantDef->DisplayName.IsEmpty())
				{
					DisplayName = CombatantDef->DisplayName;
				}
			}
		}
	}

	const float SafeScale = FMath::Max(0.1f, Visual.Scale);
	if (VisualRoot)
	{
		VisualRoot->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		VisualRoot->SetRelativeScale3D(FVector(SafeScale));
	}

	UMaterialInterface* BaseMaterial = FieldActorHelpers::ResolveGreyboxMaterial(FallbackMaterial);

	LoadedAnimSet = Visual.ResolveAnimSet();
	LoadedSkeletalMesh = LoadedAnimSet ? LoadedAnimSet->ResolveSkeletalMesh() : nullptr;
	if (!LoadedSkeletalMesh)
	{
		LoadedSkeletalMesh = Visual.ResolveSkeletalMesh();
	}

	if (SkeletalComp && LoadedSkeletalMesh)
	{
		if (BodyMesh)
		{
			BodyMesh->SetVisibility(false);
		}
		if (HeadMesh)
		{
			HeadMesh->SetVisibility(false);
		}

		ActiveAnimInstance = FieldActorHelpers::SetupSkeletalLocomotionRig(
			SkeletalComp,
			LoadedSkeletalMesh,
			LoadedAnimSet,
			PreloadedClips);
		bUsingSkeletalAnim = (ActiveAnimInstance != nullptr);

		FieldActorHelpers::PopulateMeshMaterialSlots(this, SkeletalComp, BaseMaterial, Visual.Tint, BodyMaterials);

		if (bUsingSkeletalAnim)
		{
			FieldActorHelpers::PushLocomotionPose(
				ActiveAnimInstance,
				LoadedAnimSet,
				ActiveAnimCue,
				ActiveAnimTimeSeconds,
				PreviousAnimCue,
				PreviousAnimTimeSeconds,
				AnimBlendAlpha);
		}

		LoadedWeaponMesh = Visual.ResolveWeaponMesh();
		FieldActorHelpers::AttachWeaponMesh(
			this,
			SkeletalComp,
			VisualRoot,
			WeaponMeshComp,
			LoadedWeaponMesh,
			Visual.WeaponSocketName,
			Visual.WeaponRelativeTransform,
			BaseMaterial,
			Visual.WeaponTint,
			WeaponMaterials);
	}
	else
	{
		if (SkeletalComp)
		{
			SkeletalComp->SetVisibility(false);
		}
		if (WeaponMeshComp)
		{
			WeaponMeshComp->SetVisibility(false);
		}
		if (BodyMesh && HeadMesh)
		{
			BodyMesh->SetVisibility(true);
			HeadMesh->SetVisibility(true);
			HeadMesh->SetRelativeRotation(FRotator::ZeroRotator);

			switch (Visual.Shape)
			{
			case EGreyboxShape::Brute:
				if (FallbackCubeMesh)
				{
					BodyMesh->SetStaticMesh(FallbackCubeMesh);
				}
				BodyMesh->SetRelativeLocation(FVector(0.0, 0.0, 75.0));
				BodyMesh->SetRelativeScale3D(FVector(1.10, 1.25, 1.50));
				if (FallbackSphereMesh)
				{
					HeadMesh->SetStaticMesh(FallbackSphereMesh);
				}
				HeadMesh->SetRelativeLocation(FVector(15.0, 0.0, 168.0));
				HeadMesh->SetRelativeScale3D(FVector(0.36, 0.36, 0.36));
				break;

			case EGreyboxShape::Wisp:
				if (FallbackSphereMesh)
				{
					BodyMesh->SetStaticMesh(FallbackSphereMesh);
				}
				BodyMesh->SetRelativeLocation(FVector(0.0, 0.0, 125.0));
				BodyMesh->SetRelativeScale3D(FVector(0.65, 0.65, 0.65));
				if (FallbackConeMesh)
				{
					HeadMesh->SetStaticMesh(FallbackConeMesh);
				}
				HeadMesh->SetRelativeLocation(FVector(0.0, 0.0, 68.0));
				HeadMesh->SetRelativeRotation(FRotator(180.0, 0.0, 0.0));
				HeadMesh->SetRelativeScale3D(FVector(0.45, 0.45, 0.80));
				break;

			case EGreyboxShape::Humanoid:
			default:
				if (FallbackCylinderMesh)
				{
					BodyMesh->SetStaticMesh(FallbackCylinderMesh);
				}
				BodyMesh->SetRelativeLocation(FVector(0.0, 0.0, 65.0));
				BodyMesh->SetRelativeScale3D(FVector(0.55, 0.55, 1.30));
				if (FallbackSphereMesh)
				{
					HeadMesh->SetStaticMesh(FallbackSphereMesh);
				}
				HeadMesh->SetRelativeLocation(FVector(0.0, 0.0, 155.0));
				HeadMesh->SetRelativeScale3D(FVector(0.42, 0.42, 0.42));
				break;
			}

			FieldActorHelpers::PopulateMeshMaterialSlots(this, BodyMesh, BaseMaterial, Visual.Tint, BodyMaterials);
			FieldActorHelpers::PopulateMeshMaterialSlots(this, HeadMesh, BaseMaterial, Visual.Tint, BodyMaterials);
		}
	}

	LoadedAlertRingMesh = FieldActorHelpers::ResolveAssetQuietly<UStaticMesh>(
		TEXT("/Game/Environment/AstralSanctum/SM_Arena_RuneRing.SM_Arena_RuneRing"));
	if (AlertRingComp)
	{
		if (LoadedAlertRingMesh)
		{
			AlertRingComp->SetStaticMesh(LoadedAlertRingMesh);
			AlertRingComp->SetRelativeLocation(FVector(0.0, 0.0, 0.5));
			AlertRingComp->SetRelativeScale3D(FVector(0.22, 0.22, 0.22));
		}
		else if (FallbackCylinderMesh)
		{
			AlertRingComp->SetStaticMesh(FallbackCylinderMesh);
			AlertRingComp->SetRelativeLocation(FVector(0.0, 0.0, 1.0));
			AlertRingComp->SetRelativeScale3D(FVector(3.8, 3.8, 0.02));
		}

		UMaterialInterface* RingBaseMat = FieldActorHelpers::ResolveRuneEmissiveMaterial(FallbackMaterial);
		AlertRingMID = FieldActorHelpers::CreateAndAssignMid(this, AlertRingComp, 0, RingBaseMat);
	}
}

void AFieldGuardianActor::SetDefeatedState(bool bInDefeated)
{
	bDefeated = bInDefeated;
	if (bDefeated)
	{
		bChasing = false;
	}
	SetActorHiddenInGame(bDefeated);
	SetActorEnableCollision(!bDefeated);
	UpdateAlertRingVisual();
}

void AFieldGuardianActor::SetUnlockedState(bool bInUnlocked)
{
	bUnlocked = bInUnlocked;
	if (!bUnlocked)
	{
		bChasing = false;
	}
	UpdateAlertRingVisual();
}

void AFieldGuardianActor::SetPatrolPaused(bool bInPaused)
{
	bPatrolPaused = bInPaused;
	if (bPatrolPaused)
	{
		UpdateLocomotionAnimation(0.0f, false);
	}
}

void AFieldGuardianActor::UpdateAlertAndPatrol(
	float DeltaSeconds,
	const FVector& HeroLocation,
	bool bCanAggro,
	bool& OutTriggeredEngage)
{
	OutTriggeredEngage = false;
	if (bDefeated || bPatrolPaused)
	{
		return;
	}

	const float SafeDt = FMath::Max(0.0f, DeltaSeconds);
	const FVector CurrentLoc = GetActorLocation();
	const double DistToHero2D = FVector::Dist2D(CurrentLoc, HeroLocation);

	if (bUnlocked && bCanAggro && Spec.EngageRadius > 0.0f && DistToHero2D <= static_cast<double>(Spec.EngageRadius))
	{
		bChasing = true;
		OutTriggeredEngage = true;
		UpdateAlertRingVisual();
		UpdateLocomotionAnimation(SafeDt, false);
		return;
	}

	const FVector PatrolMidpoint = (Spec.PatrolStart + Spec.PatrolEnd) * 0.5;
	const double HalfPatrolSpan = 0.5 * FVector::Dist2D(Spec.PatrolStart, Spec.PatrolEnd);
	const double EffectiveLeash = FMath::Max(GuardianMaxChaseLeashCm, HalfPatrolSpan + 200.0);
	const double GuardianFromMid2D = FVector::Dist2D(CurrentLoc, PatrolMidpoint);
	const double HeroFromMid2D = FVector::Dist2D(HeroLocation, PatrolMidpoint);

	const bool bShouldChase = bUnlocked
		&& bCanAggro
		&& Spec.SightRadius > 0.0f
		&& DistToHero2D <= static_cast<double>(Spec.SightRadius)
		&& GuardianFromMid2D <= EffectiveLeash
		&& HeroFromMid2D <= EffectiveLeash;

	bool bMoved = false;
	if (bShouldChase)
	{
		bChasing = true;
		const FVector Delta2D(HeroLocation.X - CurrentLoc.X, HeroLocation.Y - CurrentLoc.Y, 0.0);
		const double RemainingDist = Delta2D.Size();
		if (RemainingDist > 1.0 && Spec.PatrolSpeed > 0.0f && SafeDt > 0.0f)
		{
			const double Step = FMath::Min(RemainingDist, static_cast<double>(Spec.PatrolSpeed * GuardianChaseSpeedMultiplier * SafeDt));
			const FVector Dir2D = Delta2D / RemainingDist;
			FVector NextLoc = CurrentLoc + Dir2D * Step;
			// Keep Guardian tethered inside EffectiveLeash around PatrolMidpoint.
			const FVector MidOffset2D(NextLoc.X - PatrolMidpoint.X, NextLoc.Y - PatrolMidpoint.Y, 0.0);
			if (MidOffset2D.Size() > EffectiveLeash)
			{
				const FVector ClampedOffset = MidOffset2D.GetSafeNormal() * EffectiveLeash;
				NextLoc.X = PatrolMidpoint.X + ClampedOffset.X;
				NextLoc.Y = PatrolMidpoint.Y + ClampedOffset.Y;
			}
			SetActorLocation(NextLoc);
			SetActorRotation(Dir2D.Rotation());
			bMoved = true;

			if (Spec.EngageRadius > 0.0f && FVector::Dist2D(NextLoc, HeroLocation) <= static_cast<double>(Spec.EngageRadius))
			{
				OutTriggeredEngage = true;
			}
		}
	}
	else
	{
		bChasing = false;
		if (Spec.PatrolSpeed <= 0.0f || Spec.PatrolStart.Equals(Spec.PatrolEnd, 1.0))
		{
			SetActorRotation(FRotator(0.0, Spec.IdleYawDegrees, 0.0));
		}
		else
		{
			const FVector Target = bPatrollingToEnd ? Spec.PatrolEnd : Spec.PatrolStart;
			const FVector Delta2D(Target.X - CurrentLoc.X, Target.Y - CurrentLoc.Y, 0.0);
			const double RemainingDist = Delta2D.Size();
			if (RemainingDist <= 2.0)
			{
				SetActorLocation(Target);
				bPatrollingToEnd = !bPatrollingToEnd;
			}
			else if (SafeDt > 0.0f)
			{
				const double Step = static_cast<double>(Spec.PatrolSpeed * SafeDt);
				if (RemainingDist <= Step)
				{
					SetActorLocation(Target);
					bPatrollingToEnd = !bPatrollingToEnd;
				}
				else
				{
					const FVector Dir2D = Delta2D / RemainingDist;
					const double Alpha = Step / RemainingDist;
					FVector NextLoc = CurrentLoc + Dir2D * Step;
					NextLoc.Z = FMath::Lerp(CurrentLoc.Z, Target.Z, Alpha);
					SetActorLocation(NextLoc);
					SetActorRotation(Dir2D.Rotation());
				}
				bMoved = true;
			}
		}
	}

	UpdateAlertRingVisual();
	UpdateLocomotionAnimation(SafeDt, bMoved);
}

void AFieldGuardianActor::UpdateAlertRingVisual()
{
	if (!AlertRingComp)
	{
		return;
	}

	if (!bUnlocked)
	{
		FieldActorHelpers::SetDynamicMaterialParams(
			AlertRingMID,
			FLinearColor(0.32f, 0.34f, 0.40f),
			FLinearColor(0.28f, 0.30f, 0.38f),
			0.45f);
	}
	else if (bChasing)
	{
		const FLinearColor CrimsonColor(0.98f, 0.16f, 0.16f);
		FieldActorHelpers::SetDynamicMaterialParams(AlertRingMID, CrimsonColor, CrimsonColor, 3.8f);
	}
	else
	{
		const FLinearColor SentinelColor(0.95f, 0.72f, 0.25f);
		FieldActorHelpers::SetDynamicMaterialParams(AlertRingMID, SentinelColor, SentinelColor, 1.6f);
	}
}

void AFieldGuardianActor::UpdateLocomotionAnimation(float DeltaSeconds, bool bIsMoving)
{
	const EBattleAnimCue DesiredCue = bIsMoving ? EBattleAnimCue::RunForward : EBattleAnimCue::Idle;
	if (DesiredCue != ActiveAnimCue)
	{
		PreviousAnimCue = ActiveAnimCue;
		PreviousAnimTimeSeconds = ActiveAnimTimeSeconds;
		ActiveAnimCue = DesiredCue;
		ActiveAnimTimeSeconds = 0.0f;
		AnimBlendAlpha = 0.0f;
	}

	const float SafeDt = FMath::Max(0.0f, DeltaSeconds);
	ActiveAnimTimeSeconds += SafeDt;
	PreviousAnimTimeSeconds += SafeDt;
	if (AnimBlendAlpha < 1.0f)
	{
		AnimBlendAlpha = FMath::Min(1.0f, AnimBlendAlpha + (SafeDt / GuardianAnimCrossfadeDuration));
	}

	if (bUsingSkeletalAnim && ActiveAnimInstance && LoadedAnimSet)
	{
		FieldActorHelpers::PushLocomotionPose(
			ActiveAnimInstance,
			LoadedAnimSet,
			ActiveAnimCue,
			ActiveAnimTimeSeconds,
			PreviousAnimCue,
			PreviousAnimTimeSeconds,
			AnimBlendAlpha);
	}
}

FText AFieldGuardianActor::GetInteractPrompt() const
{
	if (bDefeated)
	{
		return FText::GetEmpty();
	}
	if (bUnlocked)
	{
		return BattleText::Format(TEXT("Field_Prompt_Guardian"), { DisplayName });
	}
	return BattleText::Get(TEXT("Field_Prompt_GuardianLocked"));
}

bool AFieldGuardianActor::CanInteract() const
{
	return !bDefeated;
}

FVector AFieldGuardianActor::GetInteractLocation() const
{
	return GetActorLocation();
}

void AFieldGuardianActor::ExecuteInteract(AFieldPlayerController* InController)
{
	if (InController)
	{
		InController->HandleGuardianInteract(this);
	}
}
