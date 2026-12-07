#include "Field/FieldShrineActor.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Field/FieldVisualHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float BaseShrineLightIntensity = 4800.0f;
	constexpr float ShrineShimmerDuration = 1.15f;
}

AFieldShrineActor::AFieldShrineActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	FallbackCylinderMesh = CylinderFinder.Object;
	FallbackMaterial = BasicMatFinder.Object;

	BrazierMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BrazierMeshComp"));
	BrazierMeshComp->SetupAttachment(SceneRoot);
	if (FallbackCylinderMesh)
	{
		BrazierMeshComp->SetStaticMesh(FallbackCylinderMesh);
	}
	BrazierMeshComp->SetRelativeLocation(FVector(0.0, 0.0, 66.0));
	BrazierMeshComp->SetRelativeScale3D(FVector(0.85, 0.85, 1.32));
	BrazierMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	RuneRingComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RuneRingComp"));
	RuneRingComp->SetupAttachment(SceneRoot);
	if (FallbackCylinderMesh)
	{
		RuneRingComp->SetStaticMesh(FallbackCylinderMesh);
	}
	RuneRingComp->SetRelativeLocation(FVector(0.0, 0.0, 1.0));
	RuneRingComp->SetRelativeScale3D(FVector(3.2, 3.2, 0.02));
	RuneRingComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RuneRingComp->SetCastShadow(false);

	ShrineLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ShrineLight"));
	ShrineLight->SetupAttachment(SceneRoot);
	ShrineLight->SetRelativeLocation(FVector(0.0, 0.0, 175.0));
	ShrineLight->SetMobility(EComponentMobility::Movable);
	ShrineLight->SetCastShadows(false);
	ShrineLight->SetAttenuationRadius(950.0f);
	ShrineLight->SetLightColor(FLinearColor(0.28f, 0.65f, 1.0f));
	ShrineLight->SetIntensity(BaseShrineLightIntensity);
}

void AFieldShrineActor::BeginPlay()
{
	Super::BeginPlay();
	InitializeShrineVisuals();
}

void AFieldShrineActor::InitializeShrineVisuals()
{
	if (bVisualsInitialized)
	{
		return;
	}
	bVisualsInitialized = true;

	UMaterialInterface* GreyboxMat = FieldActorHelpers::ResolveGreyboxMaterial(FallbackMaterial);
	UMaterialInterface* StoneMat = FieldActorHelpers::ResolveAssetQuietly<UMaterialInterface>(
		TEXT("/Game/Environment/AstralSanctum/M_Arena_Stone.M_Arena_Stone"));
	UMaterialInterface* RuneMat = FieldActorHelpers::ResolveRuneEmissiveMaterial(FallbackMaterial);

	if (GreyboxMat)
	{
		LoadedAssets.AddUnique(GreyboxMat);
	}
	if (StoneMat)
	{
		LoadedAssets.AddUnique(StoneMat);
	}
	if (RuneMat)
	{
		LoadedAssets.AddUnique(RuneMat);
	}

	StoneMID = UMaterialInstanceDynamic::Create(StoneMat ? StoneMat : GreyboxMat, this);
	EmberMID = UMaterialInstanceDynamic::Create(RuneMat, this);
	RuneRingMID = UMaterialInstanceDynamic::Create(RuneMat, this);

	FieldActorHelpers::SetDynamicMaterialParams(StoneMID, FLinearColor(0.22f, 0.24f, 0.30f), FLinearColor::Black, 0.0f);

	UStaticMesh* BrazierMesh = FieldActorHelpers::ResolveAssetQuietly<UStaticMesh>(
		TEXT("/Game/Environment/AstralSanctum/SM_Arena_Brazier.SM_Arena_Brazier"));
	if (BrazierMeshComp)
	{
		if (BrazierMesh)
		{
			LoadedAssets.AddUnique(BrazierMesh);
			BrazierMeshComp->SetStaticMesh(BrazierMesh);
			BrazierMeshComp->SetRelativeLocation(FVector::ZeroVector);
			BrazierMeshComp->SetRelativeScale3D(FVector::OneVector);
			BrazierMeshComp->SetMaterial(0, StoneMID);
			if (BrazierMesh->GetStaticMaterials().Num() > 1)
			{
				BrazierMeshComp->SetMaterial(1, EmberMID);
			}
		}
		else
		{
			BrazierMeshComp->SetMaterial(0, EmberMID);
		}
	}

	UStaticMesh* RuneRingMesh = FieldActorHelpers::ResolveAssetQuietly<UStaticMesh>(
		TEXT("/Game/Environment/AstralSanctum/SM_Arena_RuneRing.SM_Arena_RuneRing"));
	if (RuneRingComp)
	{
		if (RuneRingMesh)
		{
			LoadedAssets.AddUnique(RuneRingMesh);
			RuneRingComp->SetStaticMesh(RuneRingMesh);
			RuneRingComp->SetRelativeLocation(FVector(0.0, 0.0, 0.5));
			RuneRingComp->SetRelativeScale3D(FVector(0.18, 0.18, 0.18));
		}
		RuneRingComp->SetMaterial(0, RuneRingMID);
	}

	ShimmerVfx = FieldActorHelpers::ResolveAssetQuietly<UNiagaraSystem>(TEXT("/Game/VFX/NS_HealShimmer.NS_HealShimmer"));
	if (ShimmerVfx)
	{
		LoadedAssets.AddUnique(ShimmerVfx);
	}

	RefreshVisualIntensity();
}

void AFieldShrineActor::PlayRestShimmer()
{
	InitializeShrineVisuals();
	ShimmerRemainingSeconds = ShrineShimmerDuration;
	RefreshVisualIntensity();

	if (ShimmerVfx && FApp::CanEverRender() && GetWorld())
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			ShimmerVfx,
			GetActorLocation() + FVector(0.0, 0.0, 90.0),
			FRotator::ZeroRotator,
			FVector(1.0),
			true,
			true,
			ENCPoolMethod::AutoRelease,
			true);
	}
}

void AFieldShrineActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float SafeDt = FMath::Max(0.0f, DeltaSeconds);
	ShrineClockSeconds += static_cast<double>(SafeDt);
	if (ShimmerRemainingSeconds > 0.0f)
	{
		ShimmerRemainingSeconds = FMath::Max(0.0f, ShimmerRemainingSeconds - SafeDt);
	}
	RefreshVisualIntensity();
}

void AFieldShrineActor::RefreshVisualIntensity()
{
	const float Pulse = 0.5f + 0.5f * static_cast<float>(FMath::Sin(ShrineClockSeconds * 2.4));
	const float ShimmerAlpha = FMath::Clamp(ShimmerRemainingSeconds / ShrineShimmerDuration, 0.0f, 1.0f);
	const FLinearColor SapphireColor = FMath::Lerp(
		FLinearColor(0.24f, 0.58f, 1.0f),
		FLinearColor(0.65f, 0.90f, 1.0f),
		ShimmerAlpha);

	const float EmberStrength = FMath::Lerp(2.4f, 3.4f, Pulse) + ShimmerAlpha * 6.0f;
	const float RingStrength = FMath::Lerp(1.3f, 2.0f, Pulse) + ShimmerAlpha * 4.5f;

	FieldActorHelpers::SetDynamicMaterialParams(EmberMID, SapphireColor, SapphireColor, EmberStrength);
	FieldActorHelpers::SetDynamicMaterialParams(RuneRingMID, SapphireColor, SapphireColor, RingStrength);

	if (ShrineLight)
	{
		ShrineLight->SetLightColor(SapphireColor);
		ShrineLight->SetIntensity(BaseShrineLightIntensity * (0.92f + 0.16f * Pulse) + ShimmerAlpha * 6400.0f);
	}
}

FText AFieldShrineActor::GetInteractPrompt() const
{
	// Wired to BattleText::Get(TEXT("Field_Prompt_Shrine")) in Task 4.
	return NSLOCTEXT("AscendantField", "PromptShrine", "Rest & Manage Party at Sanctuary Shrine");
}

bool AFieldShrineActor::CanInteract() const
{
	return true;
}

FVector AFieldShrineActor::GetInteractLocation() const
{
	return GetActorLocation();
}

void AFieldShrineActor::ExecuteInteract(AFieldPlayerController* InController)
{
	// Connected to AFieldPlayerController::HandleShrineInteract(this) in Task 4.
	(void)InController;
}
