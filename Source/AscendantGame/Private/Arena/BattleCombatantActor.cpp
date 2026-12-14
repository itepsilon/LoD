#include "Arena/BattleCombatantActor.h"
#include "Arena/BattleFormation.h"
#include "Animation/AnimSequence.h"
#include "Animation/BattleAnimInstance.h"
#include "Battle/BattleFlow.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"
#include "VFX/BattleVfxPlayer.h"

namespace
{
	UMaterialInterface* ResolveCombatantGreyboxMaterial(UMaterialInterface* Fallback)
	{
		static const FString GreyboxPackage(TEXT("/Game/Greybox/M_Greybox"));
		if (FPackageName::DoesPackageExist(GreyboxPackage))
		{
			if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/M_Greybox.M_Greybox")))
			{
				return Loaded;
			}
		}
		return Fallback;
	}
}

ABattleCombatantActor::ABattleCombatantActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(SceneRoot);

	ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));
	ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	CubeMesh = CubeFinder.Object;
	CylinderMesh = CylinderFinder.Object;
	SphereMesh = SphereFinder.Object;
	ConeMesh = ConeFinder.Object;
	FallbackMaterial = BasicMatFinder.Object;

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(VisualRoot);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(VisualRoot);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ShieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShieldMesh"));
	ShieldMesh->SetupAttachment(VisualRoot);
	if (CubeMesh)
	{
		ShieldMesh->SetStaticMesh(CubeMesh);
	}
	ShieldMesh->SetRelativeLocation(FVector(42.0, 0.0, 80.0));
	ShieldMesh->SetRelativeScale3D(FVector(0.10, 0.75, 0.95));
	ShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShieldMesh->SetVisibility(false);

	BurstMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BurstMesh"));
	BurstMesh->SetupAttachment(SceneRoot);
	if (SphereMesh)
	{
		BurstMesh->SetStaticMesh(SphereMesh);
	}
	BurstMesh->SetRelativeLocation(FVector(0.0, 0.0, 95.0));
	BurstMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BurstMesh->SetCastShadow(false);
	BurstMesh->SetVisibility(false);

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
}

void ABattleCombatantActor::InitializeCombatant(int32 InCombatantIndex, EBattleSide InSide, const FCombatantVisualSpec& Visual, const FTransform& InHome)
{
	CombatantIndex = InCombatantIndex;
	Side = InSide;
	HomeTransform = InHome;
	BaseTint = Visual.Tint;
	BaseScale = FMath::Max(0.1f, Visual.Scale);

	SetActorTransform(HomeTransform);
	SetActorHiddenInGame(false);
	CustomTimeDilation = 1.0f;

	bMoving = false;
	bLunging = false;
	bJabbing = false;
	bFlinching = false;
	bIsDefending = false;
	bIsAscended = false;
	bDefeated = false;
	bCelebrating = false;
	bBurstActive = false;
	HitFlashRemaining = 0.0f;
	HitStopRemaining = 0.0f;

	ClearAllAuraEffects();
	BuildVisualGeometry(Visual);
	RefreshMaterialParameters();
}

void ABattleCombatantActor::ClearLoadedVisualAssets()
{
	LoadedAnimSet = nullptr;
	LoadedSkeletalMesh = nullptr;
	LoadedWeaponMesh = nullptr;
	PreloadedClips.Reset();
	WeaponMaterials.Reset();
	ActiveAnimInstance = nullptr;
	bUsingAnimSet = false;
	bUseAuthoredMeshMaterials = false;
	AnimPlanner.Reset();
}

void ABattleCombatantActor::BuildVisualGeometry(const FCombatantVisualSpec& Visual)
{
	ClearLoadedVisualAssets();
	DynamicMaterials.Reset();
	bUseAuthoredMeshMaterials = Visual.bUseAuthoredMeshMaterials;
	VisualRoot->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	VisualRoot->SetRelativeScale3D(FVector(BaseScale));
	ShieldMesh->SetVisibility(false);
	BurstMesh->SetVisibility(false);
	WeaponTint = Visual.WeaponTint;
	WeaponMeshComp->SetVisibility(false);
	WeaponMeshComp->SetStaticMesh(nullptr);

	UMaterialInterface* BaseMaterial = ResolveCombatantGreyboxMaterial(FallbackMaterial);

	auto MakeMid = [this, BaseMaterial](UMeshComponent* TargetComp) -> UMaterialInstanceDynamic*
	{
		if (!TargetComp || !BaseMaterial)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		if (Mid)
		{
			TargetComp->SetMaterial(0, Mid);
		}
		return Mid;
	};

	if (UMaterialInstanceDynamic* ShieldMid = MakeMid(ShieldMesh))
	{
		const FLinearColor ShieldColor(0.35f, 0.65f, 0.95f);
		ShieldMid->SetVectorParameterValue(TEXT("BaseColor"), ShieldColor);
		ShieldMid->SetVectorParameterValue(TEXT("Color"), ShieldColor);
		ShieldMid->SetVectorParameterValue(TEXT("EmissiveColor"), ShieldColor);
		ShieldMid->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.8f);
	}

	BurstMaterial = MakeMid(BurstMesh);
	if (BurstMaterial)
	{
		const FLinearColor BurstColor(1.0f, 0.85f, 0.35f);
		BurstMaterial->SetVectorParameterValue(TEXT("BaseColor"), BurstColor);
		BurstMaterial->SetVectorParameterValue(TEXT("Color"), BurstColor);
		BurstMaterial->SetVectorParameterValue(TEXT("EmissiveColor"), BurstColor);
		BurstMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), 4.0f);
	}

	LoadedAnimSet = Visual.ResolveAnimSet();
	USkeletalMesh* ResolvedSkel = (LoadedAnimSet != nullptr) ? LoadedAnimSet->ResolveSkeletalMesh() : nullptr;
	if (!ResolvedSkel)
	{
		ResolvedSkel = Visual.ResolveSkeletalMesh();
	}

	if (ResolvedSkel != nullptr)
	{
		LoadedSkeletalMesh = ResolvedSkel;
		BodyMesh->SetVisibility(false);
		HeadMesh->SetVisibility(false);
		SkeletalComp->EmptyOverrideMaterials();
		SkeletalComp->SetSkeletalMeshAsset(LoadedSkeletalMesh);
		SkeletalComp->SetVisibility(true);

		const int32 NumSkelSlots = FMath::Max(1, SkeletalComp->GetNumMaterials());
		for (int32 SlotIdx = 0; SlotIdx < NumSkelSlots; ++SlotIdx)
		{
			UMaterialInterface* SourceMat = bUseAuthoredMeshMaterials
				? SkeletalComp->GetMaterial(SlotIdx)
				: BaseMaterial;
			if (!SourceMat)
			{
				SourceMat = BaseMaterial;
			}
			if (SourceMat)
			{
				if (UMaterialInstanceDynamic* SkelMid = UMaterialInstanceDynamic::Create(SourceMat, this))
				{
					SkeletalComp->SetMaterial(SlotIdx, SkelMid);
					DynamicMaterials.Add(SkelMid);
				}
			}
		}

		if (LoadedAnimSet != nullptr)
		{
			bUsingAnimSet = true;
			LoadedAnimSet->CollectPreloadedClips(PreloadedClips);
			SkeletalComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			SkeletalComp->SetAnimInstanceClass(UBattleAnimInstance::StaticClass());
			SkeletalComp->InitAnim(true);
			ActiveAnimInstance = Cast<UBattleAnimInstance>(SkeletalComp->GetAnimInstance());

			UCombatantAnimSet* CapturedSet = LoadedAnimSet.Get();
			AnimPlanner.Reset([CapturedSet](EBattleAnimCue InCue) -> FBattleAnimClipMetrics
			{
				FBattleAnimClipMetrics Metrics;
				if (CapturedSet)
				{
					float ResolvedImpact = 0.45f;
					if (UAnimSequence* Seq = CapturedSet->ResolveClip(InCue, &ResolvedImpact))
					{
						Metrics.DurationSeconds = FMath::Max(0.10f, Seq->GetPlayLength());
						Metrics.ImpactNormalizedTime = ResolvedImpact;
					}
				}
				return Metrics;
			});
			PushCurrentAnimPose();
		}
		else
		{
			SkeletalComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			if (UAnimSequence* LoadedIdle = Visual.ResolveIdleAnimation())
			{
				PreloadedClips.AddUnique(LoadedIdle);
				SkeletalComp->PlayAnimation(LoadedIdle, true);
			}
		}

		LoadedWeaponMesh = Visual.ResolveWeaponMesh();
		if (LoadedWeaponMesh)
		{
			WeaponMeshComp->SetStaticMesh(LoadedWeaponMesh);
			const bool bHasSocket = !Visual.WeaponSocketName.IsNone() && SkeletalComp->DoesSocketExist(Visual.WeaponSocketName);
			if (bHasSocket)
			{
				WeaponMeshComp->AttachToComponent(
					SkeletalComp,
					FAttachmentTransformRules::SnapToTargetNotIncludingScale,
					Visual.WeaponSocketName);
			}
			else
			{
				WeaponMeshComp->AttachToComponent(
					VisualRoot,
					FAttachmentTransformRules::SnapToTargetNotIncludingScale,
					NAME_None);
			}
			WeaponMeshComp->SetRelativeTransform(Visual.WeaponRelativeTransform);
			WeaponMeshComp->EmptyOverrideMaterials();
			const int32 NumWeaponSlots = FMath::Max(1, WeaponMeshComp->GetNumMaterials());
			for (int32 SlotIdx = 0; SlotIdx < NumWeaponSlots; ++SlotIdx)
			{
				UMaterialInterface* SourceWeaponMat = WeaponMeshComp->GetMaterial(SlotIdx);
				UMaterialInterface* MatToUse = SourceWeaponMat ? SourceWeaponMat : BaseMaterial;
				if (MatToUse)
				{
					if (UMaterialInstanceDynamic* WeaponMid = UMaterialInstanceDynamic::Create(MatToUse, this))
					{
						WeaponMeshComp->SetMaterial(SlotIdx, WeaponMid);
						WeaponMaterials.Add(WeaponMid);
					}
				}
			}
			WeaponMeshComp->SetVisibility(true);
		}

		FocusHeight = 140.0f * BaseScale;
		return;
	}

	bUseAuthoredMeshMaterials = false;
	SkeletalComp->SetVisibility(false);
	BodyMesh->SetVisibility(true);
	HeadMesh->SetVisibility(true);
	HeadMesh->SetRelativeRotation(FRotator::ZeroRotator);

	switch (Visual.Shape)
	{
	case EGreyboxShape::Brute:
		if (CubeMesh)
		{
			BodyMesh->SetStaticMesh(CubeMesh);
		}
		BodyMesh->SetRelativeLocation(FVector(0.0, 0.0, 75.0));
		BodyMesh->SetRelativeScale3D(FVector(1.10, 1.25, 1.50));

		if (SphereMesh)
		{
			HeadMesh->SetStaticMesh(SphereMesh);
		}
		HeadMesh->SetRelativeLocation(FVector(15.0, 0.0, 168.0));
		HeadMesh->SetRelativeScale3D(FVector(0.36, 0.36, 0.36));
		FocusHeight = 145.0f * BaseScale;
		break;

	case EGreyboxShape::Wisp:
		if (SphereMesh)
		{
			BodyMesh->SetStaticMesh(SphereMesh);
		}
		BodyMesh->SetRelativeLocation(FVector(0.0, 0.0, 125.0));
		BodyMesh->SetRelativeScale3D(FVector(0.65, 0.65, 0.65));

		if (ConeMesh)
		{
			HeadMesh->SetStaticMesh(ConeMesh);
		}
		HeadMesh->SetRelativeLocation(FVector(0.0, 0.0, 68.0));
		HeadMesh->SetRelativeRotation(FRotator(180.0, 0.0, 0.0));
		HeadMesh->SetRelativeScale3D(FVector(0.45, 0.45, 0.80));
		FocusHeight = 125.0f * BaseScale;
		break;

	case EGreyboxShape::Humanoid:
	default:
		if (CylinderMesh)
		{
			BodyMesh->SetStaticMesh(CylinderMesh);
		}
		BodyMesh->SetRelativeLocation(FVector(0.0, 0.0, 65.0));
		BodyMesh->SetRelativeScale3D(FVector(0.55, 0.55, 1.30));

		if (SphereMesh)
		{
			HeadMesh->SetStaticMesh(SphereMesh);
		}
		HeadMesh->SetRelativeLocation(FVector(0.0, 0.0, 155.0));
		HeadMesh->SetRelativeScale3D(FVector(0.42, 0.42, 0.42));
		FocusHeight = 135.0f * BaseScale;
		break;
	}

	if (UMaterialInstanceDynamic* BodyMid = MakeMid(BodyMesh))
	{
		DynamicMaterials.Add(BodyMid);
	}
	if (UMaterialInstanceDynamic* HeadMid = MakeMid(HeadMesh))
	{
		DynamicMaterials.Add(HeadMid);
	}
}

void ABattleCombatantActor::RefreshMaterialParameters()
{
	const bool bFlashing = HitFlashRemaining > 0.0f;
	const FLinearColor DisplayColor = bFlashing ? FLinearColor::White : BaseTint;

	FLinearColor EmissiveColor = FLinearColor::Black;
	float EmissiveStrength = 0.0f;
	if (bFlashing)
	{
		EmissiveColor = FLinearColor(1.0f, 0.55f, 0.45f);
		EmissiveStrength = 3.0f;
	}
	else if (bIsAscended)
	{
		EmissiveColor = FLinearColor::LerpUsingHSV(BaseTint, FLinearColor(1.0f, 0.85f, 0.35f), 0.6f);
		EmissiveStrength = 2.6f;
	}

	for (UMaterialInstanceDynamic* Mid : DynamicMaterials)
	{
		if (Mid)
		{
			if (bUseAuthoredMeshMaterials)
			{
				Mid->SetScalarParameterValue(TEXT("HitFlashAlpha"), bFlashing ? 1.0f : 0.0f);
			}
			else
			{
				Mid->SetVectorParameterValue(TEXT("BaseColor"), DisplayColor);
				Mid->SetVectorParameterValue(TEXT("Color"), DisplayColor);
			}
			Mid->SetVectorParameterValue(TEXT("EmissiveColor"), EmissiveColor);
			Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), EmissiveStrength);
		}
	}

	const FLinearColor WeaponDisplayColor = bFlashing ? FLinearColor::White : WeaponTint;
	for (UMaterialInstanceDynamic* WeaponMid : WeaponMaterials)
	{
		if (WeaponMid)
		{
			WeaponMid->SetVectorParameterValue(TEXT("BaseColor"), WeaponDisplayColor);
			WeaponMid->SetVectorParameterValue(TEXT("Color"), WeaponDisplayColor);
			WeaponMid->SetVectorParameterValue(TEXT("EmissiveColor"), EmissiveColor);
			WeaponMid->SetScalarParameterValue(TEXT("EmissiveStrength"), EmissiveStrength);
		}
	}
}

void ABattleCombatantActor::TriggerCue(EBattleVisualCue Cue)
{
	if (!HasAnyFlags(RF_ClassDefaultObject) && GetWorld() && GetWorld()->HasBegunPlay())
	{
		BP_OnVisualCue(Cue);
	}
}

int32 ABattleCombatantActor::GetCombatantIndex() const
{
	return CombatantIndex;
}

EBattleSide ABattleCombatantActor::GetSide() const
{
	return Side;
}

FVector ABattleCombatantActor::GetFocusLocation() const
{
	return GetActorLocation() + FVector(0.0, 0.0, FocusHeight);
}

FVector ABattleCombatantActor::GetHomeLocation() const
{
	return HomeTransform.GetLocation();
}

void ABattleCombatantActor::MoveTo(const FVector& Location, float Duration)
{
	if (Duration <= 0.0f)
	{
		bMoving = false;
		SetActorLocation(Location);
		return;
	}
	MoveStart = GetActorLocation();
	MoveTarget = Location;
	MoveDuration = Duration;
	MoveElapsed = 0.0f;
	bMoving = true;
}

void ABattleCombatantActor::ReturnHome(float Duration)
{
	MoveTo(HomeTransform.GetLocation(), Duration);
	if (bUsingAnimSet)
	{
		AnimPlanner.EndStrike(Duration);
		PushCurrentAnimPose();
	}
}

void ABattleCombatantActor::PlayLunge(const FVector& TowardLocation, float Duration)
{
	const FVector Delta = TowardLocation - GetActorLocation();
	LungeOffsetWorld = Delta.GetSafeNormal() * FMath::Min(220.0, Delta.Size() * 0.45);
	LungeDuration = FMath::Max(0.05f, Duration);
	LungeElapsed = 0.0f;
	bLunging = true;
	TriggerCue(EBattleVisualCue::Attack);
}

void ABattleCombatantActor::PlayStrikeJab()
{
	JabElapsed = 0.0f;
	bJabbing = true;
	TriggerCue(EBattleVisualCue::Attack);
}

void ABattleCombatantActor::PlayHitReaction(bool bHeavy)
{
	bFlinching = true;
	FlinchElapsed = 0.0f;
	FlinchDuration = bHeavy ? 0.34f : 0.22f;
	FlinchMagnitude = bHeavy ? 30.0f : 16.0f;
	HitFlashRemaining = 0.12f;
	RefreshMaterialParameters();
	if (bUsingAnimSet)
	{
		AnimPlanner.NotifyHitReaction(bHeavy);
		PushCurrentAnimPose();
	}
	TriggerCue(EBattleVisualCue::Hit);
}

void ABattleCombatantActor::SetDefending(bool bDefending)
{
	bIsDefending = bDefending;
	ShieldMesh->SetVisibility(bDefending && !bUsingAnimSet);
	if (bUsingAnimSet)
	{
		AnimPlanner.SetDefending(bDefending);
		PushCurrentAnimPose();
	}
	if (bDefending)
	{
		TriggerCue(EBattleVisualCue::Defend);
	}
}

void ABattleCombatantActor::SetAscended(bool bAscended)
{
	const bool bWasAscended = bIsAscended;
	bIsAscended = bAscended;
	RefreshMaterialParameters();
	if (bUsingAnimSet)
	{
		AnimPlanner.SetAscended(bAscended);
		PushCurrentAnimPose();
	}

	if (bAscended && !bWasAscended)
	{
		bBurstActive = true;
		BurstElapsed = 0.0f;
		BurstMesh->SetRelativeScale3D(FVector(0.4));
		BurstMesh->SetVisibility(true);
		TriggerCue(EBattleVisualCue::Ascend);
	}
	else if (!bAscended && bWasAscended)
	{
		bBurstActive = false;
		BurstMesh->SetVisibility(false);
		TriggerCue(EBattleVisualCue::AscensionEnd);
	}
}

void ABattleCombatantActor::PlayDefeat()
{
	bDefeated = true;
	DefeatElapsed = 0.0f;
	bIsDefending = false;
	ShieldMesh->SetVisibility(false);
	if (bUsingAnimSet)
	{
		AnimPlanner.NotifyDefeat();
		PushCurrentAnimPose();
	}
	TriggerCue(EBattleVisualCue::Defeat);
}

void ABattleCombatantActor::PlayRevive()
{
	bDefeated = false;
	DefeatElapsed = 0.0f;
	bIsDefending = false;
	bCelebrating = false;
	SetActorHiddenInGame(false);
	VisualRoot->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	VisualRoot->SetRelativeScale3D(FVector(BaseScale * (bIsAscended ? 1.15f : 1.0f)));
	RefreshMaterialParameters();
	if (bUsingAnimSet)
	{
		AnimPlanner.NotifyRevive();
		PushCurrentAnimPose();
	}
}

void ABattleCombatantActor::PlayVictory()
{
	if (!bDefeated)
	{
		bCelebrating = true;
		VictoryElapsed = 0.0f;
		if (bUsingAnimSet)
		{
			AnimPlanner.NotifyVictory();
			PushCurrentAnimPose();
		}
		TriggerCue(EBattleVisualCue::Victory);
	}
}

void ABattleCombatantActor::PushCurrentAnimPose()
{
	if (!bUsingAnimSet || !LoadedAnimSet || !ActiveAnimInstance)
	{
		return;
	}

	const FBattleAnimPoseSample& Sample = AnimPlanner.GetCurrentSample();
	UAnimSequence* ActiveSeq = LoadedAnimSet->ResolveClip(Sample.ActiveCue);
	UAnimSequence* PrevSeq = (Sample.BlendAlpha < 0.999f) ? LoadedAnimSet->ResolveClip(Sample.PreviousCue) : nullptr;

	FBattleAnimPoseRequest Req;
	Req.ActiveSequence = ActiveSeq;
	Req.ActiveTimeSeconds = ActiveSeq ? (Sample.ActiveNormalizedTime * FMath::Max(0.01f, ActiveSeq->GetPlayLength())) : 0.0f;
	Req.bActiveLooping = Sample.bActiveLooping;
	Req.PreviousSequence = PrevSeq;
	Req.PreviousTimeSeconds = PrevSeq ? (Sample.PreviousNormalizedTime * FMath::Max(0.01f, PrevSeq->GetPlayLength())) : 0.0f;
	Req.bPreviousLooping = Sample.bPreviousLooping;
	Req.BlendAlpha = Sample.BlendAlpha;
	ActiveAnimInstance->SetPoseRequest(Req);
}

void ABattleCombatantActor::NotifyChainStrikeBegan(const FChainStrikeDefinition& InChainDef)
{
	if (!bUsingAnimSet)
	{
		return;
	}
	TArray<double> BeatTargets;
	TArray<EBattleAnimCue> BeatCues;
	BeatTargets.Reserve(InChainDef.Beats.Num());
	BeatCues.Reserve(InChainDef.Beats.Num());
	for (const FBeatDefinition& Beat : InChainDef.Beats)
	{
		BeatTargets.Add(Beat.TargetTime);
		BeatCues.Add(BattleAnimCueFromTag(Beat.AnimCueTag));
	}
	AnimPlanner.BeginChainStrike(BeatTargets, BeatCues);
	PushCurrentAnimPose();
}

void ABattleCombatantActor::NotifyAscendedStrikeBegan(int32 InMaxPresses)
{
	if (!bUsingAnimSet)
	{
		return;
	}
	AnimPlanner.BeginAscendedStrike(InMaxPresses);
	PushCurrentAnimPose();
}

void ABattleCombatantActor::SyncStrikeAnimation(const FBattleFlow& InFlow, double InNowSeconds)
{
	if (!bUsingAnimSet || InFlow.GetState() != EBattleFlowState::Striking)
	{
		return;
	}
	if (InFlow.GetSimulation().GetActiveChainRun() != nullptr)
	{
		AnimPlanner.SyncChainStrike(InFlow.GetStrikeElapsed(InNowSeconds), HitStopRemaining > 0.0f);
		PushCurrentAnimPose();
	}
}

void ABattleCombatantActor::NotifyBeatJudged(int32 InBeatIndex, EBeatResult InResult, double InDisplayTime)
{
	if (!bUsingAnimSet)
	{
		return;
	}
	AnimPlanner.NotifyBeatJudged(InBeatIndex, InResult, InDisplayTime);
	PushCurrentAnimPose();
}

void ABattleCombatantActor::NotifyDialJudged(int32 InPressIndex, bool bInHit)
{
	if (!bUsingAnimSet)
	{
		return;
	}
	AnimPlanner.NotifyDialJudged(InPressIndex, bInHit);
	PushCurrentAnimPose();
}

void ABattleCombatantActor::NotifyEnemyAttack(bool bInHeavy, const FVector& InTowardLocation, float InDuration)
{
	PlayLunge(InTowardLocation, InDuration);
	if (bUsingAnimSet)
	{
		AnimPlanner.NotifyEnemyAttack(bInHeavy, FMath::Max(0.35f, InDuration));
		PushCurrentAnimPose();
	}
}

void ABattleCombatantActor::NotifyCounterRetaliation(const FVector& InTowardLocation, float InDuration)
{
	PlayLunge(InTowardLocation, InDuration);
	if (bUsingAnimSet)
	{
		AnimPlanner.NotifyCounterAttack(FMath::Max(0.35f, InDuration));
		PushCurrentAnimPose();
	}
}

void ABattleCombatantActor::NotifyEnemyBuff()
{
	if (bUsingAnimSet)
	{
		AnimPlanner.NotifyEnemyBuff(0.55f);
		PushCurrentAnimPose();
	}
}

bool ABattleCombatantActor::IsShieldMeshVisible() const
{
	return ShieldMesh != nullptr && ShieldMesh->IsVisible();
}

void ABattleCombatantActor::ApplyHitStop(float RealSeconds)
{
	if (RealSeconds <= 0.0f)
	{
		return;
	}
	HitStopRemaining = FMath::Max(HitStopRemaining, RealSeconds);
	CustomTimeDilation = 0.05f;
}

void ABattleCombatantActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float UndilatedDelta = (GetWorld() != nullptr) ? GetWorld()->GetDeltaSeconds() : DeltaSeconds;
	if (HitStopRemaining > 0.0f)
	{
		HitStopRemaining = FMath::Max(0.0f, HitStopRemaining - UndilatedDelta);
		if (HitStopRemaining <= 0.0f)
		{
			CustomTimeDilation = 1.0f;
		}
	}

	if (bMoving)
	{
		MoveElapsed += DeltaSeconds;
		const float Alpha = BattleMotion::EaseInOut(MoveElapsed / MoveDuration);
		SetActorLocation(FMath::Lerp(MoveStart, MoveTarget, Alpha));
		if (MoveElapsed >= MoveDuration)
		{
			SetActorLocation(MoveTarget);
			bMoving = false;
		}
	}

	if (HitFlashRemaining > 0.0f)
	{
		HitFlashRemaining = FMath::Max(0.0f, HitFlashRemaining - DeltaSeconds);
		if (HitFlashRemaining <= 0.0f)
		{
			RefreshMaterialParameters();
		}
	}

	if (bBurstActive)
	{
		BurstElapsed += DeltaSeconds;
		const float BurstAlpha = FMath::Clamp(BurstElapsed / BurstDuration, 0.0f, 1.0f);
		BurstMesh->SetRelativeScale3D(FVector(FMath::Lerp(0.4f, 3.2f, BurstAlpha)));
		if (BurstMaterial)
		{
			BurstMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), FMath::Lerp(4.5f, 0.0f, BurstAlpha));
		}
		if (BurstElapsed >= BurstDuration)
		{
			bBurstActive = false;
			BurstMesh->SetVisibility(false);
		}
	}

	FVector LocalOffset = FVector::ZeroVector;
	FRotator LocalRotation = FRotator::ZeroRotator;
	const float AscendMultiplier = bIsAscended ? 1.15f : 1.0f;
	FVector LocalScale(BaseScale * AscendMultiplier);

	if (bIsDefending && !bUsingAnimSet)
	{
		LocalOffset.Z -= 16.0f;
		LocalScale.Z *= 0.88f;
	}

	if (bLunging)
	{
		LungeElapsed += DeltaSeconds;
		const float Alpha = BattleMotion::LungeAlpha(LungeElapsed, LungeDuration);
		LocalOffset += GetActorTransform().InverseTransformVectorNoScale(LungeOffsetWorld) * Alpha;
		if (LungeElapsed >= LungeDuration)
		{
			bLunging = false;
		}
	}

	if (bJabbing)
	{
		JabElapsed += DeltaSeconds;
		const float Alpha = BattleMotion::LungeAlpha(JabElapsed, JabDuration);
		const float JabDistance = bUsingAnimSet ? 12.0f : 42.0f;
		LocalOffset.X += JabDistance * Alpha;
		if (JabElapsed >= JabDuration)
		{
			bJabbing = false;
		}
	}

	if (bFlinching)
	{
		FlinchElapsed += DeltaSeconds;
		const float Shake = BattleMotion::FlinchOffset(FlinchElapsed, FlinchDuration);
		LocalOffset.X -= FMath::Abs(Shake) * FlinchMagnitude * 0.6f;
		LocalOffset.Y += Shake * FlinchMagnitude;
		if (FlinchElapsed >= FlinchDuration)
		{
			bFlinching = false;
		}
	}

	if (bCelebrating)
	{
		VictoryElapsed += DeltaSeconds;
		if (!bUsingAnimSet)
		{
			LocalOffset.Z += FMath::Abs(FMath::Sin(VictoryElapsed * 5.0f)) * 22.0f;
		}
	}

	if (bDefeated)
	{
		DefeatElapsed += DeltaSeconds;
		if (!bUsingAnimSet)
		{
			const float Alpha = BattleMotion::EaseInOut(DefeatElapsed / DefeatDuration);
			LocalRotation.Pitch = -85.0f * Alpha;
			LocalOffset.Z -= 45.0f * Alpha;
			if (DefeatElapsed >= DefeatDuration)
			{
				SetActorHiddenInGame(true);
			}
		}
	}

	VisualRoot->SetRelativeLocationAndRotation(LocalOffset, LocalRotation);
	VisualRoot->SetRelativeScale3D(LocalScale);

	if (bUsingAnimSet)
	{
		AnimPlanner.Tick(UndilatedDelta, HitStopRemaining > 0.0f);
		PushCurrentAnimPose();
	}
}

void ABattleCombatantActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearAllAuraEffects();
	ClearLoadedVisualAssets();
	Super::EndPlay(EndPlayReason);
}

void ABattleCombatantActor::SetPhaseTintOverride(const FLinearColor& InBodyTint, const FLinearColor& InWeaponTint)
{
	bUseAuthoredMeshMaterials = false;
	for (UMaterialInstanceDynamic* Mid : DynamicMaterials)
	{
		if (Mid)
		{
			Mid->SetScalarParameterValue(TEXT("HitFlashAlpha"), 0.0f);
		}
	}
	BaseTint = InBodyTint;
	WeaponTint = InWeaponTint;
	RefreshMaterialParameters();
}

void ABattleCombatantActor::SetAuraEffect(EBattleVfxCue InAuraCue, UNiagaraSystem* InSystem, const FLinearColor& InTint)
{
	ClearAuraEffect(InAuraCue);
	LogicalActiveAuras.Add(InAuraCue);

	if (!FApp::CanEverRender() || !InSystem || !VisualRoot || !GetWorld())
	{
		return;
	}

	UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(
		InSystem,
		VisualRoot,
		NAME_None,
		FVector(0.0, 0.0, 20.0),
		FRotator::ZeroRotator,
		EAttachLocation::KeepRelativeOffset,
		/*bAutoDestroy=*/false,
		/*bAutoActivate=*/true,
		ENCPoolMethod::None,
		/*bPreCullCheck=*/true);
	if (Comp)
	{
		UBattleVfxPlayer::ApplyTintIfSupported(Comp, InTint);
		ActiveAuraComponents.Add(InAuraCue, Comp);
	}
}

void ABattleCombatantActor::ClearAuraEffect(EBattleVfxCue InAuraCue)
{
	LogicalActiveAuras.Remove(InAuraCue);
	if (TObjectPtr<UNiagaraComponent>* Found = ActiveAuraComponents.Find(InAuraCue))
	{
		if (IsValid(*Found))
		{
			(*Found)->Deactivate();
			(*Found)->DestroyComponent();
		}
		ActiveAuraComponents.Remove(InAuraCue);
	}
}

void ABattleCombatantActor::ClearAllAuraEffects()
{
	LogicalActiveAuras.Reset();
	for (TPair<EBattleVfxCue, TObjectPtr<UNiagaraComponent>>& Pair : ActiveAuraComponents)
	{
		if (IsValid(Pair.Value))
		{
			Pair.Value->DeactivateImmediate();
			Pair.Value->DestroyComponent();
		}
	}
	ActiveAuraComponents.Reset();
}

bool ABattleCombatantActor::HasLogicalAura(EBattleVfxCue InAuraCue) const
{
	return LogicalActiveAuras.Contains(InAuraCue);
}
