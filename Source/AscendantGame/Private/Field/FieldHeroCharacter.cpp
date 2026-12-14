#include "Field/FieldHeroCharacter.h"
#include "Animation/AnimSequence.h"
#include "Animation/BattleAnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BattleDefinitions.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Field/FieldVisualHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float HeroAnimCrossfadeDuration = 0.15f;
	constexpr float ThreatSigilBaseZ = 128.0f;

	void EvaluateThreatSigilStyle(
		EFieldThreatTier InTier,
		float InNormalizedThreat,
		double InClockSeconds,
		FLinearColor& OutColor,
		float& OutEmissiveStrength,
		double& OutBobZ,
		double& OutYawDegrees,
		float& OutPulseScale)
	{
		const float ClampedThreat = FMath::Clamp(InNormalizedThreat, 0.0f, 1.0f);
		switch (InTier)
		{
		case EFieldThreatTier::Imminent:
		{
			const float PulseWave = 0.5f + 0.5f * static_cast<float>(FMath::Sin(InClockSeconds * 9.0));
			OutColor = FLinearColor(0.98f, 0.16f, 0.18f);
			OutEmissiveStrength = 4.0f + 3.5f * PulseWave;
			OutBobZ = FMath::Sin(InClockSeconds * 7.5) * 8.0;
			OutYawDegrees = FMath::Fmod(InClockSeconds * 220.0, 360.0);
			OutPulseScale = 1.0f + 0.18f * PulseWave;
			break;
		}
		case EFieldThreatTier::Rising:
			OutColor = FLinearColor(0.98f, 0.68f, 0.18f);
			OutEmissiveStrength = 2.6f + 1.4f * ClampedThreat;
			OutBobZ = FMath::Sin(InClockSeconds * 4.0) * 6.0;
			OutYawDegrees = FMath::Fmod(InClockSeconds * 110.0, 360.0);
			OutPulseScale = 1.0f;
			break;

		case EFieldThreatTier::Low:
			OutColor = FLinearColor(0.24f, 0.58f, 0.98f);
			OutEmissiveStrength = 1.4f + 0.8f * ClampedThreat;
			OutBobZ = FMath::Sin(InClockSeconds * 2.2) * 4.0;
			OutYawDegrees = FMath::Fmod(InClockSeconds * 45.0, 360.0);
			OutPulseScale = 1.0f;
			break;

		case EFieldThreatTier::Safe:
		default:
			OutColor = FLinearColor::Black;
			OutEmissiveStrength = 0.0f;
			OutBobZ = 0.0;
			OutYawDegrees = 0.0;
			OutPulseScale = 1.0f;
			break;
		}
	}
}

AFieldHeroCharacter::AFieldHeroCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 90.0f);

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = WalkSpeed;
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->RotationRate = FRotator(0.0, 540.0, 0.0);
		MoveComp->MaxStepHeight = 45.0f;
		MoveComp->SetWalkableFloorAngle(45.0f);
	}

	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		MeshComp->SetRelativeLocation(FVector(0.0, 0.0, -90.0));
		MeshComp->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		MeshComp->SetVisibility(false);
	}

	ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));
	ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	FallbackCylinderMesh = CylinderFinder.Object;
	FallbackSphereMesh = SphereFinder.Object;
	FallbackConeMesh = ConeFinder.Object;
	FallbackMaterial = BasicMatFinder.Object;

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(GetCapsuleComponent());
	SpringArm->TargetArmLength = DefaultArmLength;
	SpringArm->SocketOffset = FVector(0.0, 0.0, 75.0);
	SpringArm->bUsePawnControlRotation = true;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 10.0f;
	SpringArm->bDoCollisionTest = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->FieldOfView = DefaultFOV;

	WeaponMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMeshComp"));
	WeaponMeshComp->SetupAttachment(GetMesh() ? static_cast<USceneComponent*>(GetMesh()) : static_cast<USceneComponent*>(GetCapsuleComponent()));
	WeaponMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMeshComp->SetVisibility(false);

	ThreatSigilComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThreatSigilComp"));
	ThreatSigilComp->SetupAttachment(GetCapsuleComponent());
	if (FallbackConeMesh)
	{
		ThreatSigilComp->SetStaticMesh(FallbackConeMesh);
	}
	ThreatSigilComp->SetRelativeLocation(FVector(0.0, 0.0, ThreatSigilBaseZ));
	ThreatSigilComp->SetRelativeRotation(FRotator(180.0, 0.0, 0.0));
	ThreatSigilComp->SetRelativeScale3D(FVector(0.24, 0.24, 0.34));
	ThreatSigilComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThreatSigilComp->SetCastShadow(false);
	ThreatSigilComp->SetVisibility(false);

	FallbackBodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackBodyMesh"));
	FallbackBodyMesh->SetupAttachment(GetCapsuleComponent());
	if (FallbackCylinderMesh)
	{
		FallbackBodyMesh->SetStaticMesh(FallbackCylinderMesh);
	}
	FallbackBodyMesh->SetRelativeLocation(FVector(0.0, 0.0, -25.0));
	FallbackBodyMesh->SetRelativeScale3D(FVector(0.55, 0.55, 1.30));
	FallbackBodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FallbackHeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackHeadMesh"));
	FallbackHeadMesh->SetupAttachment(GetCapsuleComponent());
	if (FallbackSphereMesh)
	{
		FallbackHeadMesh->SetStaticMesh(FallbackSphereMesh);
	}
	FallbackHeadMesh->SetRelativeLocation(FVector(0.0, 0.0, 65.0));
	FallbackHeadMesh->SetRelativeScale3D(FVector(0.42, 0.42, 0.42));
	FallbackHeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AFieldHeroCharacter::BeginPlay()
{
	Super::BeginPlay();
	InitializeHeroVisuals();
}

void AFieldHeroCharacter::InitializeHeroVisuals()
{
	if (bVisualsInitialized)
	{
		return;
	}
	bVisualsInitialized = true;

	UMaterialInterface* BaseMat = FieldActorHelpers::ResolveGreyboxMaterial(FallbackMaterial);
	FLinearColor BodyTint(0.82f, 0.25f, 0.20f);
	FLinearColor WeaponTint(0.86f, 0.88f, 0.94f);
	FName WeaponSocket(TEXT("weapon_r"));
	FTransform WeaponRelXf = FTransform::Identity;

	LoadedHeroDef = FieldActorHelpers::ResolveAssetQuietly<UCombatantDefinition>(TEXT("/Game/Battle/Heroes/DA_Hero_Dart.DA_Hero_Dart"));
	if (LoadedHeroDef)
	{
		BodyTint = LoadedHeroDef->Visual.Tint;
		WeaponTint = LoadedHeroDef->Visual.WeaponTint;
		WeaponSocket = LoadedHeroDef->Visual.WeaponSocketName;
		WeaponRelXf = LoadedHeroDef->Visual.WeaponRelativeTransform;
		LoadedAnimSet = LoadedHeroDef->Visual.ResolveAnimSet();
		LoadedWeaponMesh = LoadedHeroDef->Visual.ResolveWeaponMesh();
	}
	CurrentWeaponTint = WeaponTint;

	if (!LoadedAnimSet)
	{
		LoadedAnimSet = FieldActorHelpers::ResolveAssetQuietly<UCombatantAnimSet>(TEXT("/Game/Battle/AnimSets/DA_AnimSet_Humanoid.DA_AnimSet_Humanoid"));
	}
	if (!LoadedWeaponMesh)
	{
		LoadedWeaponMesh = FieldActorHelpers::ResolveAssetQuietly<UStaticMesh>(TEXT("/Game/Weapons/SM_Weapon_Broadblade.SM_Weapon_Broadblade"));
	}

	LoadedSkeletalMesh = LoadedAnimSet ? LoadedAnimSet->ResolveSkeletalMesh() : nullptr;
	if (!LoadedSkeletalMesh && LoadedHeroDef)
	{
		LoadedSkeletalMesh = LoadedHeroDef->Visual.ResolveSkeletalMesh();
	}

	USkeletalMeshComponent* MeshComp = GetMesh();
	CharacterMaterials.Reset();
	PreloadedClips.Reset();

	if (MeshComp && LoadedSkeletalMesh)
	{
		if (FallbackBodyMesh)
		{
			FallbackBodyMesh->SetVisibility(false);
		}
		if (FallbackHeadMesh)
		{
			FallbackHeadMesh->SetVisibility(false);
		}

		ActiveAnimInstance = FieldActorHelpers::SetupSkeletalLocomotionRig(
			MeshComp,
			LoadedSkeletalMesh,
			LoadedAnimSet,
			PreloadedClips);
		bUsingSkeletalAnim = (ActiveAnimInstance != nullptr);

		bUseAuthoredMeshMaterials = (LoadedHeroDef != nullptr && LoadedHeroDef->Visual.bUseAuthoredMeshMaterials);
		if (bUseAuthoredMeshMaterials)
		{
			FieldActorHelpers::PopulateAuthoredMeshMaterialSlots(this, MeshComp, BaseMat, CharacterMaterials);
		}
		else
		{
			FieldActorHelpers::PopulateMeshMaterialSlots(this, MeshComp, BaseMat, BodyTint, CharacterMaterials);
		}

		if (bUsingSkeletalAnim)
		{
			ActiveFieldSequence = LoadedAnimSet ? LoadedAnimSet->ResolveFieldIdleClip() : nullptr;
			PreviousFieldSequence = ActiveFieldSequence;
			FieldActorHelpers::PushLocomotionSequencePose(
				ActiveAnimInstance,
				ActiveFieldSequence.Get(),
				ActiveAnimTimeSeconds,
				PreviousFieldSequence.Get(),
				PreviousAnimTimeSeconds,
				AnimBlendAlpha);
		}

		// On the Field, sheath Dart's weapon diagonally across his back when `weapon_back` is authored on the rig.
		FName FieldWeaponSocket = WeaponSocket;
		FTransform FieldWeaponRelXf = WeaponRelXf;
		if (MeshComp->DoesSocketExist(FName(TEXT("weapon_back"))))
		{
			FieldWeaponSocket = FName(TEXT("weapon_back"));
			FieldWeaponRelXf = FTransform::Identity;
		}

		FieldActorHelpers::AttachWeaponMesh(
			this,
			MeshComp,
			MeshComp,
			WeaponMeshComp,
			LoadedWeaponMesh,
			FieldWeaponSocket,
			FieldWeaponRelXf,
			BaseMat,
			WeaponTint,
			WeaponMaterials);
	}
	else
	{
		bUsingSkeletalAnim = false;
		bUseAuthoredMeshMaterials = false;
		if (MeshComp)
		{
			MeshComp->SetVisibility(false);
		}
		if (FallbackBodyMesh)
		{
			FallbackBodyMesh->SetVisibility(true);
			FieldActorHelpers::PopulateMeshMaterialSlots(this, FallbackBodyMesh, BaseMat, BodyTint, CharacterMaterials);
		}
		if (FallbackHeadMesh)
		{
			FallbackHeadMesh->SetVisibility(true);
			FieldActorHelpers::PopulateMeshMaterialSlots(this, FallbackHeadMesh, BaseMat, BodyTint, CharacterMaterials);
		}
		if (WeaponMeshComp)
		{
			WeaponMeshComp->SetVisibility(false);
		}
	}

	LoadedThreatSigilMesh = FieldActorHelpers::ResolveAssetQuietly<UStaticMesh>(
		TEXT("/Game/Environment/AstralSanctum/SM_Field_ThreatSigil.SM_Field_ThreatSigil"));
	if (ThreatSigilComp)
	{
		if (LoadedThreatSigilMesh)
		{
			bUsingFallbackSigil = false;
			ThreatSigilComp->SetStaticMesh(LoadedThreatSigilMesh);
			ThreatSigilComp->SetRelativeRotation(FRotator::ZeroRotator);
			ThreatSigilComp->SetRelativeScale3D(FVector::OneVector);
		}
		else
		{
			bUsingFallbackSigil = true;
			if (FallbackConeMesh)
			{
				ThreatSigilComp->SetStaticMesh(FallbackConeMesh);
			}
			ThreatSigilComp->SetRelativeRotation(FRotator(180.0, 0.0, 0.0));
			ThreatSigilComp->SetRelativeScale3D(FVector(0.24, 0.24, 0.34));
		}

		UMaterialInterface* SigilBaseMat = FieldActorHelpers::ResolveRuneEmissiveMaterial(FallbackMaterial);
		ThreatSigilMID = FieldActorHelpers::CreateAndAssignMid(this, ThreatSigilComp, 0, SigilBaseMat);
	}

	UpdateThreatSigilVisual(0.0f);
}

void AFieldHeroCharacter::SetSprinting(bool bInSprinting)
{
	bSprinting = bInSprinting;
	if (bSprinting)
	{
		ResetFieldIdleFidgetState();
	}
	UpdateMovementSpeed();
}

void AFieldHeroCharacter::SetMovementFrozen(bool bInFrozen)
{
	bMovementFrozen = bInFrozen;
	if (bMovementFrozen)
	{
		ResetFieldIdleFidgetState();
		if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
		}
	}
	UpdateMovementSpeed();
}

void AFieldHeroCharacter::UpdateMovementSpeed()
{
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = bMovementFrozen ? 0.0f : (bSprinting ? SprintSpeed : WalkSpeed);
	}
}

void AFieldHeroCharacter::SetThreatVisual(EFieldThreatTier InTier, float InNormalizedThreat)
{
	ThreatVisualTier = InTier;
	NormalizedThreat = FMath::Clamp(InNormalizedThreat, 0.0f, 1.0f);
	UpdateThreatSigilVisual(0.0f);
}

void AFieldHeroCharacter::SetWeaponTint(const FLinearColor& InTint)
{
	InitializeHeroVisuals();
	CurrentWeaponTint = InTint;
	for (UMaterialInstanceDynamic* Mid : WeaponMaterials)
	{
		if (Mid)
		{
			FieldActorHelpers::SetDynamicMaterialParams(Mid, CurrentWeaponTint, FLinearColor::Black, 0.0f);
		}
	}
}

void AFieldHeroCharacter::SetBattleTransitionAlpha(float InAlpha)
{
	BattleTransitionAlpha = FMath::Clamp(InAlpha, 0.0f, 1.0f);
	if (SpringArm)
	{
		SpringArm->TargetArmLength = FMath::Lerp(DefaultArmLength, TransitionArmLength, BattleTransitionAlpha);
	}
	if (FollowCamera)
	{
		FollowCamera->FieldOfView = FMath::Lerp(DefaultFOV, TransitionFOV, BattleTransitionAlpha);
		FollowCamera->SetRelativeRotation(FRotator(0.0, 0.0, FMath::Lerp(0.0f, TransitionRollDegrees, BattleTransitionAlpha)));
	}
}

void AFieldHeroCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateThreatSigilVisual(DeltaSeconds);
	UpdateSkeletalLocomotion(DeltaSeconds);
}

void AFieldHeroCharacter::UpdateThreatSigilVisual(float DeltaSeconds)
{
	SigilClockSeconds += static_cast<double>(FMath::Max(0.0f, DeltaSeconds));

	if (!ThreatSigilComp)
	{
		return;
	}

	if (ThreatVisualTier == EFieldThreatTier::Safe)
	{
		ThreatSigilComp->SetVisibility(false);
		return;
	}

	FLinearColor SigilColor = FLinearColor::Black;
	float EmissiveStrength = 0.0f;
	double BobZ = 0.0;
	double YawDegrees = 0.0;
	float PulseScale = 1.0f;
	EvaluateThreatSigilStyle(ThreatVisualTier, NormalizedThreat, SigilClockSeconds, SigilColor, EmissiveStrength, BobZ, YawDegrees, PulseScale);

	ThreatSigilComp->SetVisibility(true);
	ThreatSigilComp->SetRelativeLocation(FVector(0.0, 0.0, ThreatSigilBaseZ + BobZ));
	const double BasePitch = bUsingFallbackSigil ? 180.0 : 0.0;
	ThreatSigilComp->SetRelativeRotation(FRotator(BasePitch, YawDegrees, 0.0));
	const FVector BaseScale = bUsingFallbackSigil ? FVector(0.24, 0.24, 0.34) : FVector::OneVector;
	ThreatSigilComp->SetRelativeScale3D(BaseScale * static_cast<double>(PulseScale));

	FieldActorHelpers::SetDynamicMaterialParams(ThreatSigilMID, SigilColor, SigilColor, EmissiveStrength);
}

FName AFieldHeroCharacter::GetAttachedWeaponSocketName() const
{
	return WeaponMeshComp ? WeaponMeshComp->GetAttachSocketName() : NAME_None;
}

void AFieldHeroCharacter::ResetFieldIdleFidgetState()
{
	bPlayingFieldIdleFidget = false;
	FieldIdleWaitSeconds = 0.0f;
}

UAnimSequence* AFieldHeroCharacter::ResolveStationaryFieldSequence(float InSafeDeltaSeconds)
{
	if (!LoadedAnimSet)
	{
		ResetFieldIdleFidgetState();
		return nullptr;
	}

	UAnimSequence* FidgetClip = LoadedAnimSet->ResolveFieldIdleFidgetClip();
	if (!FidgetClip)
	{
		ResetFieldIdleFidgetState();
		return LoadedAnimSet->ResolveFieldIdleClip();
	}

	const float FidgetDuration = FidgetClip->GetPlayLength();
	if (FidgetDuration <= 0.1f)
	{
		ResetFieldIdleFidgetState();
		return LoadedAnimSet->ResolveFieldIdleClip();
	}

	if (bPlayingFieldIdleFidget)
	{
		if (ActiveAnimTimeSeconds >= (FidgetDuration - 0.05f))
		{
			ResetFieldIdleFidgetState();
			return LoadedAnimSet->ResolveFieldIdleClip();
		}
		return FidgetClip;
	}

	FieldIdleWaitSeconds += InSafeDeltaSeconds;
	if (FieldIdleWaitSeconds >= FieldIdleFidgetDelaySeconds)
	{
		bPlayingFieldIdleFidget = true;
		return FidgetClip;
	}
	return LoadedAnimSet->ResolveFieldIdleClip();
}

#if WITH_DEV_AUTOMATION_TESTS
void AFieldHeroCharacter::SetAnimSetForTesting(UCombatantAnimSet* InAnimSet)
{
	LoadedAnimSet = InAnimSet;
	PreloadedClips.Reset();
	ResetFieldIdleFidgetState();
	ActiveAnimTimeSeconds = 0.0f;
	PreviousAnimTimeSeconds = 0.0f;
	AnimBlendAlpha = 1.0f;
	ActiveAnimCue = EBattleAnimCue::Idle;
	PreviousAnimCue = EBattleAnimCue::Idle;
	if (LoadedAnimSet)
	{
		LoadedAnimSet->CollectPreloadedClips(PreloadedClips);
		ActiveFieldSequence = LoadedAnimSet->ResolveFieldIdleClip();
	}
	else
	{
		ActiveFieldSequence = nullptr;
	}
	PreviousFieldSequence = ActiveFieldSequence;
	if (bUsingSkeletalAnim && ActiveAnimInstance && LoadedAnimSet)
	{
		FieldActorHelpers::PushLocomotionSequencePose(
			ActiveAnimInstance,
			ActiveFieldSequence.Get(),
			ActiveAnimTimeSeconds,
			PreviousFieldSequence.Get(),
			PreviousAnimTimeSeconds,
			AnimBlendAlpha);
	}
}
#endif

void AFieldHeroCharacter::UpdateSkeletalLocomotion(float DeltaSeconds)
{
	const float Speed2D = GetVelocity().Size2D();
	const bool bIsMoving = (!bMovementFrozen && Speed2D > RunSpeedThreshold);
	const EBattleAnimCue DesiredCue = bIsMoving
		? EBattleAnimCue::RunForward
		: EBattleAnimCue::Idle;
	const float SafeDt = FMath::Max(0.0f, DeltaSeconds);

	UAnimSequence* DesiredSeq = nullptr;
	float PlayRate = 1.0f;
	if (!LoadedAnimSet)
	{
		ResetFieldIdleFidgetState();
	}
	else if (bIsMoving)
	{
		ResetFieldIdleFidgetState();
		if (Speed2D < WalkToRunSpeedThreshold)
		{
			DesiredSeq = LoadedAnimSet->ResolveFieldWalkClip();
			PlayRate = FMath::Clamp(Speed2D / 180.0f, 0.70f, 1.35f);
		}
		else
		{
			DesiredSeq = LoadedAnimSet->ResolveFieldRunClip();
			PlayRate = FMath::Clamp(Speed2D / 480.0f, 0.78f, 1.32f);
		}
	}
	else if (bMovementFrozen)
	{
		ResetFieldIdleFidgetState();
		DesiredSeq = LoadedAnimSet->ResolveFieldIdleClip();
	}
	else
	{
		DesiredSeq = ResolveStationaryFieldSequence(SafeDt);
	}

	if (DesiredCue != ActiveAnimCue)
	{
		PreviousAnimCue = ActiveAnimCue;
		ActiveAnimCue = DesiredCue;
	}

	if (DesiredSeq != ActiveFieldSequence.Get())
	{
		PreviousFieldSequence = ActiveFieldSequence;
		PreviousAnimTimeSeconds = ActiveAnimTimeSeconds;
		ActiveFieldSequence = DesiredSeq;
		ActiveAnimTimeSeconds = 0.0f;
		AnimBlendAlpha = 0.0f;
	}

	ActiveAnimTimeSeconds += SafeDt * PlayRate;
	PreviousAnimTimeSeconds += SafeDt;
	if (AnimBlendAlpha < 1.0f)
	{
		AnimBlendAlpha = FMath::Min(1.0f, AnimBlendAlpha + (SafeDt / HeroAnimCrossfadeDuration));
	}

	if (bUsingSkeletalAnim && ActiveAnimInstance && LoadedAnimSet)
	{
		FieldActorHelpers::PushLocomotionSequencePose(
			ActiveAnimInstance,
			ActiveFieldSequence.Get(),
			ActiveAnimTimeSeconds,
			PreviousFieldSequence.Get(),
			PreviousAnimTimeSeconds,
			AnimBlendAlpha);
	}
}
