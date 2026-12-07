#include "Field/FieldReliquaryActor.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Field/FieldVisualHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AFieldReliquaryActor::AFieldReliquaryActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	FallbackCubeMesh = CubeFinder.Object;
	FallbackMaterial = BasicMatFinder.Object;

	BodyMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMeshComp"));
	BodyMeshComp->SetupAttachment(SceneRoot);
	if (FallbackCubeMesh)
	{
		BodyMeshComp->SetStaticMesh(FallbackCubeMesh);
	}
	BodyMeshComp->SetRelativeLocation(FVector(0.0, 0.0, 36.0));
	BodyMeshComp->SetRelativeScale3D(FVector(0.95, 0.70, 0.72));
	BodyMeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BodyMeshComp->SetCollisionObjectType(ECC_WorldStatic);
	BodyMeshComp->SetCollisionResponseToAllChannels(ECR_Block);

	AccentMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AccentMeshComp"));
	AccentMeshComp->SetupAttachment(SceneRoot);
	if (FallbackCubeMesh)
	{
		AccentMeshComp->SetStaticMesh(FallbackCubeMesh);
	}
	AccentMeshComp->SetRelativeLocation(FVector(0.0, 0.0, 76.0));
	AccentMeshComp->SetRelativeScale3D(FVector(0.74, 0.44, 0.12));
	AccentMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AccentMeshComp->SetCastShadow(false);

	AccentLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AccentLight"));
	AccentLight->SetupAttachment(SceneRoot);
	AccentLight->SetRelativeLocation(FVector(0.0, 0.0, 110.0));
	AccentLight->SetMobility(EComponentMobility::Movable);
	AccentLight->SetCastShadows(false);
	AccentLight->SetAttenuationRadius(450.0f);
	AccentLight->SetLightColor(FLinearColor(1.0f, 0.82f, 0.30f));
	AccentLight->SetIntensity(1800.0f);
}

void AFieldReliquaryActor::BeginPlay()
{
	Super::BeginPlay();
	EnsureVisualsInitialized();
	RefreshOpenedVisual();
}

void AFieldReliquaryActor::EnsureVisualsInitialized()
{
	if (bVisualsInitialized)
	{
		return;
	}
	bVisualsInitialized = true;

	UMaterialInterface* GreyboxMat = FieldActorHelpers::ResolveGreyboxMaterial(FallbackMaterial);
	UMaterialInterface* TrimMat = FieldActorHelpers::ResolveAssetQuietly<UMaterialInterface>(
		TEXT("/Game/Environment/AstralSanctum/M_Arena_TrimGold.M_Arena_TrimGold"));
	UMaterialInterface* RuneMat = FieldActorHelpers::ResolveRuneEmissiveMaterial(FallbackMaterial);

	if (GreyboxMat)
	{
		LoadedAssets.AddUnique(GreyboxMat);
	}
	if (TrimMat)
	{
		LoadedAssets.AddUnique(TrimMat);
	}
	if (RuneMat)
	{
		LoadedAssets.AddUnique(RuneMat);
	}

	BodyMID = UMaterialInstanceDynamic::Create(TrimMat ? TrimMat : GreyboxMat, this);
	AccentMID = UMaterialInstanceDynamic::Create(RuneMat, this);

	FieldActorHelpers::SetDynamicMaterialParams(BodyMID, FLinearColor(0.36f, 0.30f, 0.22f), FLinearColor::Black, 0.0f);

	UStaticMesh* ReliquaryMesh = FieldActorHelpers::ResolveAssetQuietly<UStaticMesh>(
		TEXT("/Game/Environment/AstralSanctum/SM_Field_Reliquary.SM_Field_Reliquary"));
	if (BodyMeshComp)
	{
		if (ReliquaryMesh)
		{
			LoadedAssets.AddUnique(ReliquaryMesh);
			BodyMeshComp->SetStaticMesh(ReliquaryMesh);
			BodyMeshComp->SetRelativeLocation(FVector::ZeroVector);
			BodyMeshComp->SetRelativeScale3D(FVector::OneVector);
			BodyMeshComp->SetMaterial(0, BodyMID);
			if (ReliquaryMesh->GetStaticMaterials().Num() > 1)
			{
				BodyMeshComp->SetMaterial(1, AccentMID);
			}
			if (AccentMeshComp)
			{
				AccentMeshComp->SetVisibility(false);
			}
		}
		else
		{
			BodyMeshComp->SetMaterial(0, BodyMID);
			if (AccentMeshComp)
			{
				AccentMeshComp->SetMaterial(0, AccentMID);
				AccentMeshComp->SetVisibility(true);
			}
		}
	}
}

void AFieldReliquaryActor::InitializeReliquary(const FFieldReliquarySpec& InSpec, bool bInOpened)
{
	ReliquaryId = InSpec.ReliquaryId;
	Contents = InSpec.Contents;
	EnsureVisualsInitialized();
	SetOpenedState(bInOpened);
}

void AFieldReliquaryActor::SetOpenedState(bool bInOpened)
{
	bOpened = bInOpened;
	RefreshOpenedVisual();
}

void AFieldReliquaryActor::RefreshOpenedVisual()
{
	if (bOpened)
	{
		FieldActorHelpers::SetDynamicMaterialParams(AccentMID, FLinearColor(0.18f, 0.20f, 0.24f), FLinearColor::Black, 0.0f);
		if (AccentLight)
		{
			AccentLight->SetIntensity(0.0f);
			AccentLight->SetVisibility(false);
		}
	}
	else
	{
		const FLinearColor GoldColor(1.0f, 0.82f, 0.30f);
		FieldActorHelpers::SetDynamicMaterialParams(AccentMID, GoldColor, GoldColor, 3.2f);
		if (AccentLight)
		{
			AccentLight->SetLightColor(GoldColor);
			AccentLight->SetIntensity(1800.0f);
			AccentLight->SetVisibility(true);
		}
	}
}

FText AFieldReliquaryActor::GetInteractPrompt() const
{
	if (bOpened)
	{
		return FText::GetEmpty();
	}
	// Wired to BattleText::Get(TEXT("Field_Prompt_Reliquary")) in Task 4.
	return NSLOCTEXT("AscendantField", "PromptReliquary", "Open Supply Reliquary");
}

bool AFieldReliquaryActor::CanInteract() const
{
	return !bOpened;
}

FVector AFieldReliquaryActor::GetInteractLocation() const
{
	return GetActorLocation();
}

void AFieldReliquaryActor::ExecuteInteract(AFieldPlayerController* InController)
{
	// Connected to AFieldPlayerController::HandleReliquaryInteract(this) in Task 4.
	(void)InController;
}
