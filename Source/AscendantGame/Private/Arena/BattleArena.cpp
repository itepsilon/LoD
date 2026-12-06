#include "Arena/BattleArena.h"
#include "Arena/BattleFormation.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UMaterialInterface* ResolveArenaGreyboxMaterial(UMaterialInterface* Fallback)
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

	void ApplyTintedMaterial(UMeshComponent* MeshComp, UMaterialInterface* BaseMaterial, const FLinearColor& Color)
	{
		if (!MeshComp || !BaseMaterial)
		{
			return;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, MeshComp);
		if (!Mid)
		{
			return;
		}
		Mid->SetVectorParameterValue(TEXT("BaseColor"), Color);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor::Black);
		Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.0f);
		MeshComp->SetMaterial(0, Mid);
	}
}

ABattleArena::ABattleArena()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	FallbackMaterial = BasicMatFinder.Object;

	FloorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FloorMesh"));
	FloorMesh->SetupAttachment(SceneRoot);
	if (CylinderFinder.Succeeded())
	{
		FloorMesh->SetStaticMesh(CylinderFinder.Object);
	}
	// Cylinder bounds are [-50, 50] along Z; scale Z=0.2 gives thickness 20 cm, so Z=-10 puts top surface at Z=0.
	FloorMesh->SetRelativeLocation(FVector(0.0, 0.0, -10.0));
	FloorMesh->SetRelativeScale3D(FVector(28.0, 28.0, 0.2));
	FloorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PillarRing = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PillarRing"));
	PillarRing->SetupAttachment(SceneRoot);
	if (CubeFinder.Succeeded())
	{
		PillarRing->SetStaticMesh(CubeFinder.Object);
	}
	PillarRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	constexpr int32 NumPillars = 12;
	constexpr double PillarRadius = 1250.0;
	for (int32 Index = 0; Index < NumPillars; ++Index)
	{
		const double AngleRad = (UE_TWO_PI * static_cast<double>(Index)) / static_cast<double>(NumPillars);
		const FVector PillarLocation(FMath::Cos(AngleRad) * PillarRadius, FMath::Sin(AngleRad) * PillarRadius, 225.0);
		const FRotator PillarRotation(0.0, FMath::RadiansToDegrees(AngleRad), 0.0);
		PillarRing->AddInstance(FTransform(PillarRotation, PillarLocation, FVector(0.9, 0.9, 4.5)));
	}

	SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SunLight"));
	SunLight->SetupAttachment(SceneRoot);
	SunLight->SetMobility(EComponentMobility::Movable);
	SunLight->SetRelativeRotation(FRotator(-42.0, -35.0, 0.0));
	SunLight->SetIntensity(6.0f);
	SunLight->SetLightColor(FLinearColor(1.0f, 0.96f, 0.90f));
	SunLight->SetAtmosphereSunLight(true);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(SceneRoot);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetRealTimeCapture(true);
	SkyLight->SetIntensity(1.0f);

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
	SkyAtmosphere->SetupAttachment(SceneRoot);

	HeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("HeightFog"));
	HeightFog->SetupAttachment(SceneRoot);
	HeightFog->SetFogDensity(0.01f);
	HeightFog->SetFogHeightFalloff(0.2f);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(SceneRoot);
	PostProcess->bUnbound = true;
	PostProcess->Settings.bOverride_AutoExposureMethod = true;
	PostProcess->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
	PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
	PostProcess->Settings.AutoExposureMinBrightness = 0.5f;
	PostProcess->Settings.bOverride_AutoExposureMaxBrightness = true;
	PostProcess->Settings.AutoExposureMaxBrightness = 1.5f;
	PostProcess->Settings.bOverride_AutoExposureBias = true;
	PostProcess->Settings.AutoExposureBias = 0.5f;
}

void ABattleArena::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArenaMaterials();
}

void ABattleArena::BeginPlay()
{
	Super::BeginPlay();
	ApplyArenaMaterials();
}

void ABattleArena::ApplyArenaMaterials()
{
	UMaterialInterface* BaseMaterial = ResolveArenaGreyboxMaterial(FallbackMaterial);
	ApplyTintedMaterial(FloorMesh, BaseMaterial, FLinearColor(0.14f, 0.15f, 0.18f));
	ApplyTintedMaterial(PillarRing, BaseMaterial, FLinearColor(0.22f, 0.23f, 0.27f));
}

FTransform ABattleArena::GetSlotTransform(EBattleSide Side, int32 SlotIndex, int32 SlotCount) const
{
	return FBattleFormation::SlotTransform(Side, SlotIndex, SlotCount, GetActorTransform());
}

FVector ABattleArena::GetCenter() const
{
	return GetActorLocation();
}
