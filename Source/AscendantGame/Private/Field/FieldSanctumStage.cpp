#include "Field/FieldSanctumStage.h"
#include "Arena/BattleArenaLayout.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Field/FieldVisualHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 InitialBrazierLightPoolSize = 16;
	constexpr float FieldBrazierAttenuationRadius = 920.0f;

	void EnableStaticBlockingCollision(UMeshComponent* MeshComp)
	{
		if (!MeshComp)
		{
			return;
		}
		MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		MeshComp->SetCollisionObjectType(ECC_WorldStatic);
		MeshComp->SetCollisionResponseToAllChannels(ECR_Block);
	}

	void AssignStageSlotMaterials(
		UMeshComponent* MeshComp,
		UStaticMesh* Mesh,
		UMaterialInterface* Slot0Mat,
		UMaterialInterface* Slot1Mat)
	{
		if (!MeshComp || !Mesh)
		{
			return;
		}
		if (Slot0Mat)
		{
			MeshComp->SetMaterial(0, Slot0Mat);
		}
		if (Slot1Mat && Mesh->GetStaticMaterials().Num() > 1)
		{
			MeshComp->SetMaterial(1, Slot1Mat);
		}
	}

	void PopulateStageInstances(
		UInstancedStaticMeshComponent* Comp,
		UStaticMesh* PreferredMesh,
		UStaticMesh* FallbackMesh,
		const FTransform& FallbackLocalOffset,
		const TArray<FTransform>& Transforms,
		UMaterialInterface* Slot0Mat,
		UMaterialInterface* Slot1Mat)
	{
		if (!Comp)
		{
			return;
		}
		Comp->ClearInstances();
		UStaticMesh* ChosenMesh = PreferredMesh ? PreferredMesh : FallbackMesh;
		if (!ChosenMesh || Transforms.IsEmpty())
		{
			Comp->SetVisibility(false);
			return;
		}

		const bool bUsingFallback = (PreferredMesh == nullptr);
		Comp->SetStaticMesh(ChosenMesh);
		AssignStageSlotMaterials(Comp, ChosenMesh, Slot0Mat, Slot1Mat);
		for (const FTransform& Xf : Transforms)
		{
			const FTransform InstanceXf = bUsingFallback ? (FallbackLocalOffset * Xf) : Xf;
			Comp->AddInstance(InstanceXf);
		}
		Comp->SetVisibility(true);
	}
}

AFieldSanctumStage::AFieldSanctumStage()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	FallbackCubeMesh = CubeFinder.Object;
	FallbackCylinderMesh = CylinderFinder.Object;
	FallbackMaterial = BasicMatFinder.Object;

	auto InitHISM = [this](const TCHAR* Name, bool bCollision) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* Comp = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Comp->SetupAttachment(SceneRoot);
		if (bCollision)
		{
			EnableStaticBlockingCollision(Comp);
		}
		else
		{
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Comp->SetVisibility(false);
		return Comp;
	};

	WalkwaysHISM = InitHISM(TEXT("WalkwaysHISM"), true);
	StaircasesHISM = InitHISM(TEXT("StaircasesHISM"), true);
	ColumnsHISM = InitHISM(TEXT("ColumnsHISM"), false);
	BrokenArchesHISM = InitHISM(TEXT("BrokenArchesHISM"), false);
	BalustradesHISM = InitHISM(TEXT("BalustradesHISM"), true);
	BraziersHISM = InitHISM(TEXT("BraziersHISM"), false);
	MonolithsHISM = InitHISM(TEXT("MonolithsHISM"), false);

	InnerDaisComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("InnerDaisComp"));
	InnerDaisComp->SetupAttachment(SceneRoot);
	EnableStaticBlockingCollision(InnerDaisComp);
	InnerDaisComp->SetVisibility(false);

	InnerRuneRingComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("InnerRuneRingComp"));
	InnerRuneRingComp->SetupAttachment(SceneRoot);
	InnerRuneRingComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InnerRuneRingComp->SetVisibility(false);

	BrazierLights.Reserve(InitialBrazierLightPoolSize);
	for (int32 Idx = 0; Idx < InitialBrazierLightPoolSize; ++Idx)
	{
		const FName LightName(*FString::Printf(TEXT("BrazierLight_%d"), Idx));
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(LightName);
		Light->SetupAttachment(SceneRoot);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		Light->SetAttenuationRadius(FieldBrazierAttenuationRadius);
		Light->SetIntensity(0.0f);
		Light->SetVisibility(false);
		BrazierLights.Add(Light);
	}

	SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SunLight"));
	SunLight->SetupAttachment(SceneRoot);
	SunLight->SetMobility(EComponentMobility::Movable);
	SunLight->SetRelativeRotation(FRotator(-28.0, -40.0, 0.0));
	SunLight->SetIntensity(5.2f);
	SunLight->SetLightColor(FLinearColor(1.0f, 0.84f, 0.66f));
	SunLight->SetAtmosphereSunLight(true);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(SceneRoot);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetRealTimeCapture(true);
	SkyLight->SetIntensity(1.15f);

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
	SkyAtmosphere->SetupAttachment(SceneRoot);

	HeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("HeightFog"));
	HeightFog->SetupAttachment(SceneRoot);
	HeightFog->SetFogDensity(0.008f);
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

void AFieldSanctumStage::ClearStage()
{
	UInstancedStaticMeshComponent* InstancedComps[] = {
		WalkwaysHISM,
		StaircasesHISM,
		ColumnsHISM,
		BrokenArchesHISM,
		BalustradesHISM,
		BraziersHISM,
		MonolithsHISM
	};
	for (UInstancedStaticMeshComponent* Comp : InstancedComps)
	{
		if (Comp)
		{
			Comp->ClearInstances();
			Comp->SetVisibility(false);
		}
	}

	if (InnerDaisComp)
	{
		InnerDaisComp->SetVisibility(false);
	}
	if (InnerRuneRingComp)
	{
		InnerRuneRingComp->SetVisibility(false);
	}

	for (UPointLightComponent* Light : BrazierLights)
	{
		if (Light)
		{
			Light->SetIntensity(0.0f);
			Light->SetVisibility(false);
		}
	}

	CachedMonolithTransforms.Reset();
	LoadedStageAssets.Reset();
	StoneMID = nullptr;
	TrimMID = nullptr;
	RuneMID = nullptr;
	BrazierEmberMID = nullptr;
	MonolithRuneMID = nullptr;
}

void AFieldSanctumStage::BuildFromLayout(const FFieldSanctumPlacement& InPlacement)
{
	ClearStage();

	auto LoadAndRootMesh = [this](const TCHAR* AssetPath) -> UStaticMesh*
	{
		if (UStaticMesh* Mesh = FieldActorHelpers::ResolveAssetQuietly<UStaticMesh>(AssetPath))
		{
			LoadedStageAssets.AddUnique(Mesh);
			return Mesh;
		}
		return nullptr;
	};

	auto LoadAndRootMaterial = [this](const TCHAR* AssetPath, UMaterialInterface* DefaultFallback) -> UMaterialInterface*
	{
		if (UMaterialInterface* Mat = FieldActorHelpers::ResolveAssetQuietly<UMaterialInterface>(AssetPath))
		{
			LoadedStageAssets.AddUnique(Mat);
			return Mat;
		}
		return DefaultFallback;
	};

	UMaterialInterface* GreyboxMat = FieldActorHelpers::ResolveGreyboxMaterial(FallbackMaterial);
	if (GreyboxMat)
	{
		LoadedStageAssets.AddUnique(GreyboxMat);
	}

	UMaterialInterface* StoneMat = LoadAndRootMaterial(TEXT("/Game/Environment/AstralSanctum/M_Arena_Stone.M_Arena_Stone"), GreyboxMat);
	UMaterialInterface* TrimMat = LoadAndRootMaterial(TEXT("/Game/Environment/AstralSanctum/M_Arena_TrimGold.M_Arena_TrimGold"), StoneMat);
	UMaterialInterface* RuneMat = LoadAndRootMaterial(TEXT("/Game/Environment/AstralSanctum/M_Arena_RuneEmissive.M_Arena_RuneEmissive"), TrimMat);

	StoneMID = StoneMat ? UMaterialInstanceDynamic::Create(StoneMat, this) : nullptr;
	TrimMID = TrimMat ? UMaterialInstanceDynamic::Create(TrimMat, this) : nullptr;
	RuneMID = RuneMat ? UMaterialInstanceDynamic::Create(RuneMat, this) : nullptr;
	BrazierEmberMID = RuneMat ? UMaterialInstanceDynamic::Create(RuneMat, this) : nullptr;
	MonolithRuneMID = RuneMat ? UMaterialInstanceDynamic::Create(RuneMat, this) : nullptr;

	const FLinearColor BaseStoneColor(0.20f, 0.22f, 0.28f);
	const FLinearColor BaseTrimColor(0.58f, 0.45f, 0.24f);
	const FLinearColor BaseRuneColor(0.28f, 0.56f, 0.95f);
	const FLinearColor BrazierColor(1.0f, 0.62f, 0.28f);

	FieldActorHelpers::SetDynamicMaterialParams(StoneMID, BaseStoneColor, FLinearColor::Black, 0.0f);
	FieldActorHelpers::SetDynamicMaterialParams(TrimMID, BaseTrimColor, FLinearColor::Black, 0.0f);
	FieldActorHelpers::SetDynamicMaterialParams(RuneMID, BaseRuneColor, BaseRuneColor, 1.4f);
	FieldActorHelpers::SetDynamicMaterialParams(BrazierEmberMID, BrazierColor, BrazierColor, 6.0f);
	FieldActorHelpers::SetDynamicMaterialParams(MonolithRuneMID, BaseRuneColor, BaseRuneColor, 1.4f);

	UStaticMesh* WalkwayMesh = LoadAndRootMesh(TEXT("/Game/Environment/AstralSanctum/SM_Field_Walkway.SM_Field_Walkway"));
	UStaticMesh* StaircaseMesh = LoadAndRootMesh(TEXT("/Game/Environment/AstralSanctum/SM_Field_Staircase.SM_Field_Staircase"));
	UStaticMesh* DaisMesh = LoadAndRootMesh(TEXT("/Game/Environment/AstralSanctum/SM_Arena_Dais.SM_Arena_Dais"));
	UStaticMesh* RuneRingMesh = LoadAndRootMesh(TEXT("/Game/Environment/AstralSanctum/SM_Arena_RuneRing.SM_Arena_RuneRing"));
	UStaticMesh* ColumnMesh = LoadAndRootMesh(TEXT("/Game/Environment/AstralSanctum/SM_Arena_Column.SM_Arena_Column"));
	UStaticMesh* BrokenArchMesh = LoadAndRootMesh(TEXT("/Game/Environment/AstralSanctum/SM_Arena_BrokenArch.SM_Arena_BrokenArch"));
	UStaticMesh* BalustradeMesh = LoadAndRootMesh(TEXT("/Game/Environment/AstralSanctum/SM_Arena_Balustrade.SM_Arena_Balustrade"));
	UStaticMesh* BrazierMesh = LoadAndRootMesh(TEXT("/Game/Environment/AstralSanctum/SM_Arena_Brazier.SM_Arena_Brazier"));
	UStaticMesh* MonolithMesh = LoadAndRootMesh(TEXT("/Game/Environment/AstralSanctum/SM_Arena_Monolith.SM_Arena_Monolith"));

	// Fallback local offsets adapt 100x100x100 Engine basic shapes to the Sanctum layout's unit scales.
	const FTransform FallbackWalkwayLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, -40.0), FVector(12.0, 12.0, 0.8));
	const FTransform FallbackStairLocal(FRotator(14.036, 0.0, 0.0), FVector(480.0, 0.0, 100.0), FVector(9.89, 12.0, 0.4));
	const FTransform FallbackColumnLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 240.0), FVector(1.0, 1.0, 4.8));
	const FTransform FallbackArchLocal(FRotator::ZeroRotator, FVector::ZeroVector, FVector(5.5, 0.8, 0.9));
	const FTransform FallbackBalustradeLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 39.0), FVector(3.4, 0.4, 0.78));
	const FTransform FallbackBrazierLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 66.0), FVector(0.8, 0.8, 1.32));
	const FTransform FallbackMonolithLocal(FRotator::ZeroRotator, FVector::ZeroVector, FVector(0.9, 0.9, 3.4));

	PopulateStageInstances(WalkwaysHISM, WalkwayMesh, FallbackCubeMesh, FallbackWalkwayLocal, InPlacement.Walkways, StoneMID, TrimMID);
	PopulateStageInstances(StaircasesHISM, StaircaseMesh, FallbackCubeMesh, FallbackStairLocal, InPlacement.Staircases, StoneMID, TrimMID);
	PopulateStageInstances(ColumnsHISM, ColumnMesh, FallbackCylinderMesh, FallbackColumnLocal, InPlacement.Columns, StoneMID, TrimMID);
	PopulateStageInstances(BrokenArchesHISM, BrokenArchMesh, FallbackCubeMesh, FallbackArchLocal, InPlacement.BrokenArches, TrimMID, StoneMID);
	PopulateStageInstances(BalustradesHISM, BalustradeMesh, FallbackCubeMesh, FallbackBalustradeLocal, InPlacement.Balustrades, StoneMID, TrimMID);
	PopulateStageInstances(BraziersHISM, BrazierMesh, FallbackCylinderMesh, FallbackBrazierLocal, InPlacement.Braziers, StoneMID, BrazierEmberMID);
	PopulateStageInstances(MonolithsHISM, MonolithMesh, FallbackCubeMesh, FallbackMonolithLocal, InPlacement.Monoliths, StoneMID, MonolithRuneMID);
	CachedMonolithTransforms.Reserve(InPlacement.Monoliths.Num());
	for (const FTransform& MonoXf : InPlacement.Monoliths)
	{
		CachedMonolithTransforms.Add(MonolithMesh ? MonoXf : (FallbackMonolithLocal * MonoXf));
	}

	if (InnerDaisComp)
	{
		UStaticMesh* ChosenDaisMesh = DaisMesh ? DaisMesh : FallbackCylinderMesh.Get();
		if (ChosenDaisMesh)
		{
			const FTransform DaisLocal = DaisMesh
				? FTransform::Identity
				: FTransform(FRotator::ZeroRotator, FVector(0.0, 0.0, -10.0), FVector(28.0, 28.0, 0.2));
			InnerDaisComp->SetStaticMesh(ChosenDaisMesh);
			InnerDaisComp->SetRelativeTransform(DaisLocal * InPlacement.InnerDaisTransform);
			AssignStageSlotMaterials(InnerDaisComp, ChosenDaisMesh, StoneMID, TrimMID);
			InnerDaisComp->SetVisibility(true);
		}
	}

	if (InnerRuneRingComp)
	{
		if (RuneRingMesh)
		{
			InnerRuneRingComp->SetStaticMesh(RuneRingMesh);
			InnerRuneRingComp->SetRelativeTransform(InPlacement.InnerRuneRingTransform);
			AssignStageSlotMaterials(InnerRuneRingComp, RuneRingMesh, RuneMID, nullptr);
			InnerRuneRingComp->SetVisibility(true);
		}
		else if (FallbackCylinderMesh)
		{
			const FTransform FallbackRingLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 1.0), FVector(16.0, 16.0, 0.02));
			InnerRuneRingComp->SetStaticMesh(FallbackCylinderMesh);
			InnerRuneRingComp->SetRelativeTransform(FallbackRingLocal * InPlacement.InnerRuneRingTransform);
			AssignStageSlotMaterials(InnerRuneRingComp, FallbackCylinderMesh, RuneMID, nullptr);
			InnerRuneRingComp->SetVisibility(true);
		}
	}

	while (BrazierLights.Num() < InPlacement.Braziers.Num() && GetWorld() && !GetWorld()->bIsTearingDown)
	{
		const FName LightName(*FString::Printf(TEXT("BrazierLight_%d"), BrazierLights.Num()));
		UPointLightComponent* ExtraLight = NewObject<UPointLightComponent>(this, LightName);
		ExtraLight->SetupAttachment(SceneRoot);
		ExtraLight->SetMobility(EComponentMobility::Movable);
		ExtraLight->SetCastShadows(false);
		ExtraLight->SetAttenuationRadius(FieldBrazierAttenuationRadius);
		ExtraLight->RegisterComponent();
		BrazierLights.Add(ExtraLight);
	}

	const int32 ActiveLights = FMath::Min(BrazierLights.Num(), InPlacement.Braziers.Num());
	for (int32 Idx = 0; Idx < BrazierLights.Num(); ++Idx)
	{
		UPointLightComponent* Light = BrazierLights[Idx];
		if (!Light)
		{
			continue;
		}
		if (Idx < ActiveLights)
		{
			Light->SetRelativeLocation(InPlacement.Braziers[Idx].GetLocation() + FVector(0.0, 0.0, 162.0));
			Light->SetLightColor(BrazierColor);
			Light->SetIntensity(BaseBrazierIntensity);
			Light->SetVisibility(true);
		}
		else
		{
			Light->SetIntensity(0.0f);
			Light->SetVisibility(false);
		}
	}
}

void AFieldSanctumStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	StageClockSeconds += static_cast<double>(FMath::Max(0.0f, DeltaSeconds));

	if (MonolithsHISM && MonolithsHISM->IsVisible())
	{
		const int32 AnimCount = FMath::Min(MonolithsHISM->GetInstanceCount(), CachedMonolithTransforms.Num());
		for (int32 Idx = 0; Idx < AnimCount; ++Idx)
		{
			FTransform BobXf = CachedMonolithTransforms[Idx];
			const double ZOffset = static_cast<double>(
				FBattleArenaLayout::EvaluateMonolithZOffset(StageClockSeconds, static_cast<float>(Idx) * 0.95f));
			BobXf.AddToTranslation(FVector(0.0, 0.0, ZOffset));
			MonolithsHISM->UpdateInstanceTransform(Idx, BobXf, false, (Idx + 1) == AnimCount);
		}
	}

	for (int32 Idx = 0; Idx < BrazierLights.Num(); ++Idx)
	{
		UPointLightComponent* Light = BrazierLights[Idx];
		if (Light && Light->IsVisible())
		{
			const float Flicker = FBattleArenaLayout::EvaluateBrazierFlickerMultiplier(StageClockSeconds, Idx);
			Light->SetIntensity(BaseBrazierIntensity * Flicker);
		}
	}
}

int32 AFieldSanctumStage::GetWalkwayInstanceCount() const
{
	return WalkwaysHISM ? WalkwaysHISM->GetInstanceCount() : 0;
}

int32 AFieldSanctumStage::GetStaircaseInstanceCount() const
{
	return StaircasesHISM ? StaircasesHISM->GetInstanceCount() : 0;
}

int32 AFieldSanctumStage::GetBrazierLightCount() const
{
	int32 VisibleCount = 0;
	for (const TObjectPtr<UPointLightComponent>& Light : BrazierLights)
	{
		if (Light && Light->IsVisible())
		{
			++VisibleCount;
		}
	}
	return VisibleCount;
}
