#include "Field/SelesVillageStage.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Field/FieldVisualHelpers.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 InitialBurnSitePoolSize = 3;
	constexpr int32 InitialGatePostPoolSize = 4;
	constexpr float SelesFireAttenuationRadius = 1250.0f;

	void EnableStaticBlockingCollision(UPrimitiveComponent* Comp)
	{
		if (!Comp)
		{
			return;
		}
		Comp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Comp->SetCollisionObjectType(ECC_WorldStatic);
		Comp->SetCollisionResponseToAllChannels(ECR_Block);
	}

	void ConfigureInitialCollision(UPrimitiveComponent* Comp, bool bBlocking)
	{
		if (!Comp)
		{
			return;
		}
		if (bBlocking)
		{
			EnableStaticBlockingCollision(Comp);
		}
		else
		{
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	void ConfigureBoxSubobject(UBoxComponent* Box)
	{
		if (!Box)
		{
			return;
		}
		Box->SetBoxExtent(FVector(50.0, 50.0, 220.0), false);
		EnableStaticBlockingCollision(Box);
	}

	void ConfigureFireLightSubobject(UPointLightComponent* Light)
	{
		if (!Light)
		{
			return;
		}
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		Light->SetAttenuationRadius(SelesFireAttenuationRadius);
		Light->SetLightColor(FLinearColor(1.0f, 0.42f, 0.10f));
		Light->SetIntensity(0.0f);
		Light->SetVisibility(false);
	}

	void ConfigureNiagaraSubobject(UNiagaraComponent* Comp)
	{
		if (!Comp)
		{
			return;
		}
		if (!Comp->IsRegistered())
		{
			Comp->SetAutoActivate(false);
		}
		Comp->SetVisibility(false);
	}

	float EvaluateFireFlickerIntensity(double TimeSeconds, float PhaseOffset)
	{
		const double Phase = static_cast<double>(PhaseOffset);
		return 4600.0f
			+ 1200.0f * static_cast<float>(FMath::Sin(TimeSeconds * 7.3 + Phase))
			+ 650.0f * static_cast<float>(FMath::Sin(TimeSeconds * 17.1 + Phase * 1.9));
	}

	// Never overwrites authored PBR material slots when the real SM_Seles_* asset is loaded.
	void PopulateStageMesh(
		UStaticMeshComponent* Comp,
		UStaticMesh* PreferredMesh,
		UStaticMesh* FallbackMesh,
		const FTransform& TargetTransform,
		const FTransform& FallbackLocalOffset,
		UMaterialInterface* FallbackMaterial)
	{
		if (!Comp)
		{
			return;
		}
		UStaticMesh* ChosenMesh = PreferredMesh ? PreferredMesh : FallbackMesh;
		if (!ChosenMesh)
		{
			Comp->SetStaticMesh(nullptr);
			Comp->SetVisibility(false);
			return;
		}

		Comp->SetStaticMesh(ChosenMesh);
		Comp->EmptyOverrideMaterials();
		if (!PreferredMesh && FallbackMaterial)
		{
			Comp->SetMaterial(0, FallbackMaterial);
		}
		Comp->SetRelativeTransform(PreferredMesh ? TargetTransform : (FallbackLocalOffset * TargetTransform));
		Comp->SetVisibility(true);
	}

	void PopulateStageHISM(
		UInstancedStaticMeshComponent* Comp,
		UStaticMesh* PreferredMesh,
		UStaticMesh* FallbackMesh,
		const FTransform& FallbackLocalOffset,
		const TArray<FTransform>& Transforms,
		UMaterialInterface* FallbackMaterial)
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

		Comp->SetStaticMesh(ChosenMesh);
		Comp->EmptyOverrideMaterials();
		if (!PreferredMesh && FallbackMaterial)
		{
			Comp->SetMaterial(0, FallbackMaterial);
		}
		for (const FTransform& Xf : Transforms)
		{
			Comp->AddInstance(PreferredMesh ? Xf : (FallbackLocalOffset * Xf));
		}
		Comp->SetVisibility(true);
	}

	void ApplyNiagaraBurnSite(
		UNiagaraComponent* Comp,
		const FVector& RelativeLocation,
		UNiagaraSystem* System,
		bool bCanRender,
		bool bActive)
	{
		if (!Comp)
		{
			return;
		}
		if (!bActive)
		{
			Comp->DeactivateImmediate();
			if (!Comp->IsRegistered())
			{
				Comp->SetAutoActivate(false);
			}
			Comp->SetVisibility(false);
			return;
		}

		Comp->SetRelativeLocation(RelativeLocation);
		if (System)
		{
			if (Comp->GetAsset() != System)
			{
				Comp->SetAsset(System);
			}
			if (!Comp->IsRegistered())
			{
				Comp->SetAutoActivate(bCanRender);
			}
			Comp->SetVisibility(true);
			if (bCanRender && Comp->IsRegistered())
			{
				Comp->Activate(true);
			}
		}
		else
		{
			Comp->DeactivateImmediate();
			if (Comp->GetAsset() != nullptr)
			{
				Comp->SetAsset(nullptr);
			}
			if (!Comp->IsRegistered())
			{
				Comp->SetAutoActivate(false);
			}
			Comp->SetVisibility(true);
		}
	}

	template <typename TComp, typename TInitFn>
	void EnsureComponentPoolSize(
		AActor* Owner,
		USceneComponent* Root,
		TArray<TObjectPtr<TComp>>& Pool,
		int32 TargetCount,
		const TCHAR* NamePrefix,
		TInitFn InitFn)
	{
		UWorld* World = Owner ? Owner->GetWorld() : nullptr;
		if (!World || World->bIsTearingDown)
		{
			return;
		}
		while (Pool.Num() < TargetCount)
		{
			const FName CompName(*FString::Printf(TEXT("%s_%d"), NamePrefix, Pool.Num()));
			TComp* NewComp = NewObject<TComp>(Owner, CompName);
			NewComp->SetupAttachment(Root);
			InitFn(NewComp);
			NewComp->RegisterComponent();
			Pool.Add(NewComp);
		}
	}

	template <typename TComp>
	int32 CountVisibleComponents(const TArray<TObjectPtr<TComp>>& Pool)
	{
		int32 VisibleCount = 0;
		for (const TObjectPtr<TComp>& Comp : Pool)
		{
			if (Comp && Comp->IsVisible())
			{
				++VisibleCount;
			}
		}
		return VisibleCount;
	}
}

ASelesVillageStage::ASelesVillageStage()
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

	auto InitMeshComp = [this](const TCHAR* Name, bool bBlocking) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(SceneRoot);
		ConfigureInitialCollision(Comp, bBlocking);
		Comp->SetVisibility(false);
		return Comp;
	};

	auto InitHISM = [this](const TCHAR* Name, bool bBlocking) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* Comp = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Comp->SetupAttachment(SceneRoot);
		ConfigureInitialCollision(Comp, bBlocking);
		Comp->SetVisibility(false);
		return Comp;
	};

	TerrainComp = InitMeshComp(TEXT("TerrainComp"), true);
	WaterComp = InitMeshComp(TEXT("WaterComp"), false);
	ManorComp = InitMeshComp(TEXT("ManorComp"), true);
	WellComp = InitMeshComp(TEXT("WellComp"), true);
	AncientTreeComp = InitMeshComp(TEXT("AncientTreeComp"), true);
	FootbridgeComp = InitMeshComp(TEXT("FootbridgeComp"), true);

	IntactCottagesHISM = InitHISM(TEXT("IntactCottagesHISM"), true);
	BurnedCottagesHISM = InitHISM(TEXT("BurnedCottagesHISM"), true);
	TimberGatesHISM = InitHISM(TEXT("TimberGatesHISM"), false);
	PineTreesHISM = InitHISM(TEXT("PineTreesHISM"), false);
	AutumnTreesHISM = InitHISM(TEXT("AutumnTreesHISM"), false);
	SplitRailFencesHISM = InitHISM(TEXT("SplitRailFencesHISM"), true);
	PalisadeFencesHISM = InitHISM(TEXT("PalisadeFencesHISM"), true);
	StoneWallsHISM = InitHISM(TEXT("StoneWallsHISM"), true);
	GravestonesHISM = InitHISM(TEXT("GravestonesHISM"), true);
	TrainingPropsHISM = InitHISM(TEXT("TrainingPropsHISM"), true);
	ClutterHISM = InitHISM(TEXT("ClutterHISM"), true);

	GatePostColliders.Reserve(InitialGatePostPoolSize);
	for (int32 Idx = 0; Idx < InitialGatePostPoolSize; ++Idx)
	{
		const FName BoxName(*FString::Printf(TEXT("GatePostBox_%d"), Idx));
		UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(BoxName);
		Box->SetupAttachment(SceneRoot);
		ConfigureBoxSubobject(Box);
		GatePostColliders.Add(Box);
	}

	FireLights.Reserve(InitialBurnSitePoolSize);
	SmokePlumeComps.Reserve(InitialBurnSitePoolSize);
	EmberComps.Reserve(InitialBurnSitePoolSize);
	for (int32 Idx = 0; Idx < InitialBurnSitePoolSize; ++Idx)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(
			*FString::Printf(TEXT("FireLight_%d"), Idx));
		Light->SetupAttachment(SceneRoot);
		ConfigureFireLightSubobject(Light);
		FireLights.Add(Light);

		UNiagaraComponent* SmokeComp = CreateDefaultSubobject<UNiagaraComponent>(
			*FString::Printf(TEXT("SmokePlume_%d"), Idx));
		SmokeComp->SetupAttachment(SceneRoot);
		ConfigureNiagaraSubobject(SmokeComp);
		SmokePlumeComps.Add(SmokeComp);

		UNiagaraComponent* EmberComp = CreateDefaultSubobject<UNiagaraComponent>(
			*FString::Printf(TEXT("Ember_%d"), Idx));
		EmberComp->SetupAttachment(SceneRoot);
		ConfigureNiagaraSubobject(EmberComp);
		EmberComps.Add(EmberComp);
	}

	SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SunLight"));
	SunLight->SetupAttachment(SceneRoot);
	SunLight->SetMobility(EComponentMobility::Movable);
	SunLight->SetRelativeRotation(FRotator(-18.0, -55.0, 0.0));
	SunLight->SetIntensity(6.5f);
	SunLight->SetLightColor(FLinearColor(1.0f, 0.58f, 0.30f));
	SunLight->SetAtmosphereSunLight(true);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(SceneRoot);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetRealTimeCapture(true);
	SkyLight->SetIntensity(1.05f);

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
	SkyAtmosphere->SetupAttachment(SceneRoot);

	HeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("HeightFog"));
	HeightFog->SetupAttachment(SceneRoot);
	HeightFog->SetFogDensity(0.012f);
	HeightFog->SetFogHeightFalloff(0.2f);
	HeightFog->SetFogInscatteringColor(FLinearColor(0.52f, 0.34f, 0.22f));
	HeightFog->SetStartDistance(900.0f);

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
	PostProcess->Settings.AutoExposureBias = 0.45f;
	PostProcess->Settings.bOverride_BloomIntensity = true;
	PostProcess->Settings.BloomIntensity = 0.75f;
	PostProcess->Settings.bOverride_BloomThreshold = true;
	PostProcess->Settings.BloomThreshold = 0.85f;
	PostProcess->Settings.bOverride_Bloom1Tint = true;
	PostProcess->Settings.Bloom1Tint = FLinearColor(1.0f, 0.68f, 0.42f, 1.0f);
}

void ASelesVillageStage::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		BuildFromLayout(FSelesVillageLayout::BuildSelesAftermath());
	}
}

void ASelesVillageStage::ClearStage()
{
	UStaticMeshComponent* StaticComps[] = {
		TerrainComp,
		WaterComp,
		ManorComp,
		WellComp,
		AncientTreeComp,
		FootbridgeComp
	};
	for (UStaticMeshComponent* Comp : StaticComps)
	{
		if (Comp)
		{
			Comp->SetVisibility(false);
		}
	}

	UInstancedStaticMeshComponent* InstancedComps[] = {
		IntactCottagesHISM,
		BurnedCottagesHISM,
		TimberGatesHISM,
		PineTreesHISM,
		AutumnTreesHISM,
		SplitRailFencesHISM,
		PalisadeFencesHISM,
		StoneWallsHISM,
		GravestonesHISM,
		TrainingPropsHISM,
		ClutterHISM
	};
	for (UInstancedStaticMeshComponent* Comp : InstancedComps)
	{
		if (Comp)
		{
			Comp->ClearInstances();
			Comp->SetVisibility(false);
		}
	}

	for (UBoxComponent* Box : GatePostColliders)
	{
		if (Box)
		{
			Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Box->SetBoxExtent(FVector::ZeroVector, false);
		}
	}

	for (UPointLightComponent* Light : FireLights)
	{
		if (Light)
		{
			Light->SetIntensity(0.0f);
			Light->SetVisibility(false);
		}
	}

	for (UNiagaraComponent* Comp : SmokePlumeComps)
	{
		ApplyNiagaraBurnSite(Comp, FVector::ZeroVector, nullptr, false, false);
	}
	for (UNiagaraComponent* Comp : EmberComps)
	{
		ApplyNiagaraBurnSite(Comp, FVector::ZeroVector, nullptr, false, false);
	}

	CachedBurnSites.Reset();
	LoadedStageAssets.Reset();
	bUsingAuthoredMeshes = false;
}

void ASelesVillageStage::BuildFromLayout(const FSelesVillagePlacement& InPlacement)
{
	ClearStage();

	auto LoadAndRootMesh = [this](const TCHAR* AssetPath) -> UStaticMesh*
	{
		if (UStaticMesh* Loaded = FieldActorHelpers::ResolveAssetQuietly<UStaticMesh>(AssetPath))
		{
			LoadedStageAssets.AddUnique(Loaded);
			return Loaded;
		}
		return nullptr;
	};

	UMaterialInterface* GreyboxMat = FieldActorHelpers::ResolveGreyboxMaterial(FallbackMaterial);
	if (GreyboxMat)
	{
		LoadedStageAssets.AddUnique(GreyboxMat);
	}

	UStaticMesh* TerrainMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Terrain.SM_Seles_Terrain"));
	UStaticMesh* CreekWaterMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CreekWater.SM_Seles_CreekWater"));
	UStaticMesh* ManorMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_ManorHouse.SM_Seles_ManorHouse"));
	UStaticMesh* WellMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Well.SM_Seles_Well"));
	UStaticMesh* AncientTreeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_AncientTree.SM_Seles_AncientTree"));
	UStaticMesh* FootbridgeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Footbridge.SM_Seles_Footbridge"));
	UStaticMesh* IntactCottageMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CottageIntact.SM_Seles_CottageIntact"));
	UStaticMesh* BurnedCottageMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CottageBurned.SM_Seles_CottageBurned"));
	UStaticMesh* TimberGateMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_TimberGate.SM_Seles_TimberGate"));
	UStaticMesh* PineTreeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_PineTree.SM_Seles_PineTree"));
	UStaticMesh* AutumnTreeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_AutumnTree.SM_Seles_AutumnTree"));
	UStaticMesh* SplitRailMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_FenceSplitRail.SM_Seles_FenceSplitRail"));
	UStaticMesh* PalisadeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_FencePalisade.SM_Seles_FencePalisade"));
	UStaticMesh* StoneWallMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_StoneWall.SM_Seles_StoneWall"));
	UStaticMesh* GravestoneMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Gravestone.SM_Seles_Gravestone"));
	UStaticMesh* TrainingDummyMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_TrainingDummy.SM_Seles_TrainingDummy"));
	UStaticMesh* ClutterMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_VillageClutter.SM_Seles_VillageClutter"));

	bUsingAuthoredMeshes = TerrainMesh && ManorMesh && WellMesh && AncientTreeMesh
		&& FootbridgeMesh && IntactCottageMesh && BurnedCottageMesh && TimberGateMesh;

	// Fallback transforms adapt 100x100x100 engine basic shapes when running prior to Task 6 seeding.
	const FTransform FallbackTerrainLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, -10.0), FVector(100.0, 100.0, 0.2));
	const FTransform FallbackWaterLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, -45.0), FVector(40.0, 40.0, 0.1));
	const FTransform FallbackManorLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 350.0), FVector(10.0, 8.0, 7.0));
	const FTransform FallbackWellLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 110.0), FVector(1.8, 1.8, 2.2));
	const FTransform FallbackAncientTreeLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 500.0), FVector(2.5, 2.5, 10.0));
	const FTransform FallbackFootbridgeLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 15.0), FVector(5.2, 2.4, 0.3));

	PopulateStageMesh(TerrainComp, TerrainMesh, FallbackCubeMesh, InPlacement.TerrainTransform, FallbackTerrainLocal, GreyboxMat);
	PopulateStageMesh(WaterComp, CreekWaterMesh, FallbackCubeMesh, InPlacement.CreekWaterTransform, FallbackWaterLocal, GreyboxMat);
	PopulateStageMesh(ManorComp, ManorMesh, FallbackCubeMesh, InPlacement.ManorHouseTransform, FallbackManorLocal, GreyboxMat);
	PopulateStageMesh(WellComp, WellMesh, FallbackCylinderMesh, InPlacement.WellTransform, FallbackWellLocal, GreyboxMat);
	PopulateStageMesh(AncientTreeComp, AncientTreeMesh, FallbackCylinderMesh, InPlacement.AncientTreeTransform, FallbackAncientTreeLocal, GreyboxMat);
	PopulateStageMesh(FootbridgeComp, FootbridgeMesh, FallbackCubeMesh, InPlacement.FootbridgeTransform, FallbackFootbridgeLocal, GreyboxMat);

	const FTransform FallbackIntactCottageLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 225.0), FVector(6.0, 5.0, 4.5));
	const FTransform FallbackBurnedCottageLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 140.0), FVector(6.0, 5.0, 2.8));
	const FTransform FallbackGateLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 210.0), FVector(5.6, 0.8, 4.2));
	const FTransform FallbackPineLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 400.0), FVector(1.5, 1.5, 8.0));
	const FTransform FallbackAutumnLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 325.0), FVector(2.2, 2.2, 6.5));
	const FTransform FallbackSplitRailLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 50.0), FVector(3.1, 0.25, 1.0));
	const FTransform FallbackPalisadeLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 105.0), FVector(3.1, 0.4, 2.1));
	const FTransform FallbackStoneWallLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 50.0), FVector(3.0, 0.5, 1.0));
	const FTransform FallbackGravestoneLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 65.0), FVector(0.7, 0.3, 1.3));
	const FTransform FallbackTrainingLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 90.0), FVector(0.7, 0.7, 1.8));
	const FTransform FallbackClutterLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 45.0), FVector(1.5, 1.2, 0.9));

	PopulateStageHISM(IntactCottagesHISM, IntactCottageMesh, FallbackCubeMesh, FallbackIntactCottageLocal, InPlacement.IntactCottages, GreyboxMat);
	PopulateStageHISM(BurnedCottagesHISM, BurnedCottageMesh, FallbackCubeMesh, FallbackBurnedCottageLocal, InPlacement.BurnedCottages, GreyboxMat);
	PopulateStageHISM(TimberGatesHISM, TimberGateMesh, FallbackCubeMesh, FallbackGateLocal, InPlacement.TimberGates, GreyboxMat);
	PopulateStageHISM(PineTreesHISM, PineTreeMesh, FallbackCylinderMesh, FallbackPineLocal, InPlacement.PineTrees, GreyboxMat);
	PopulateStageHISM(AutumnTreesHISM, AutumnTreeMesh, FallbackCylinderMesh, FallbackAutumnLocal, InPlacement.AutumnTrees, GreyboxMat);
	PopulateStageHISM(SplitRailFencesHISM, SplitRailMesh, FallbackCubeMesh, FallbackSplitRailLocal, InPlacement.SplitRailFences, GreyboxMat);
	PopulateStageHISM(PalisadeFencesHISM, PalisadeMesh, FallbackCubeMesh, FallbackPalisadeLocal, InPlacement.PalisadeFences, GreyboxMat);
	PopulateStageHISM(StoneWallsHISM, StoneWallMesh, FallbackCubeMesh, FallbackStoneWallLocal, InPlacement.StoneWalls, GreyboxMat);
	PopulateStageHISM(GravestonesHISM, GravestoneMesh, FallbackCubeMesh, FallbackGravestoneLocal, InPlacement.Gravestones, GreyboxMat);
	PopulateStageHISM(TrainingPropsHISM, TrainingDummyMesh, FallbackCylinderMesh, FallbackTrainingLocal, InPlacement.TrainingProps, GreyboxMat);
	PopulateStageHISM(ClutterHISM, ClutterMesh, FallbackCubeMesh, FallbackClutterLocal, InPlacement.ClutterProps, GreyboxMat);

	PopulateGatePostColliders(InPlacement.GatePostBlockers);
	PopulateBurnSites(InPlacement.BurnSites);
}

void ASelesVillageStage::PopulateGatePostColliders(const TArray<FSelesGatePostBoxSpec>& InGatePostBlockers)
{
	EnsureComponentPoolSize<UBoxComponent>(
		this,
		SceneRoot,
		GatePostColliders,
		InGatePostBlockers.Num(),
		TEXT("GatePostBox"),
		ConfigureBoxSubobject);

	for (int32 Idx = 0; Idx < GatePostColliders.Num(); ++Idx)
	{
		UBoxComponent* Box = GatePostColliders[Idx];
		if (!Box)
		{
			continue;
		}
		if (InGatePostBlockers.IsValidIndex(Idx))
		{
			const FSelesGatePostBoxSpec& Spec = InGatePostBlockers[Idx];
			Box->SetRelativeTransform(Spec.BoxTransform);
			Box->SetBoxExtent(Spec.BoxExtent);
			EnableStaticBlockingCollision(Box);
		}
		else
		{
			Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Box->SetBoxExtent(FVector::ZeroVector, false);
		}
	}
}

void ASelesVillageStage::PopulateBurnSites(const TArray<FSelesBurnSiteSpec>& InBurnSites)
{
	CachedBurnSites = InBurnSites;

	UNiagaraSystem* SmokeSystem = FieldActorHelpers::ResolveAssetQuietly<UNiagaraSystem>(
		TEXT("/Game/Environment/Seles/VFX/NS_Seles_SmokePlume.NS_Seles_SmokePlume"));
	UNiagaraSystem* EmberSystem = FieldActorHelpers::ResolveAssetQuietly<UNiagaraSystem>(
		TEXT("/Game/Environment/Seles/VFX/NS_Seles_Embers.NS_Seles_Embers"));
	if (SmokeSystem)
	{
		LoadedStageAssets.AddUnique(SmokeSystem);
	}
	if (EmberSystem)
	{
		LoadedStageAssets.AddUnique(EmberSystem);
	}

	EnsureComponentPoolSize<UPointLightComponent>(
		this,
		SceneRoot,
		FireLights,
		InBurnSites.Num(),
		TEXT("FireLight"),
		ConfigureFireLightSubobject);
	EnsureComponentPoolSize<UNiagaraComponent>(
		this,
		SceneRoot,
		SmokePlumeComps,
		InBurnSites.Num(),
		TEXT("SmokePlume"),
		ConfigureNiagaraSubobject);
	EnsureComponentPoolSize<UNiagaraComponent>(
		this,
		SceneRoot,
		EmberComps,
		InBurnSites.Num(),
		TEXT("Ember"),
		ConfigureNiagaraSubobject);

	const bool bCanRender = FApp::CanEverRender() && GetWorld() && !GetWorld()->bIsTearingDown;
	const FLinearColor FireColor(1.0f, 0.42f, 0.10f);

	for (int32 Idx = 0; Idx < FireLights.Num(); ++Idx)
	{
		UPointLightComponent* Light = FireLights[Idx];
		if (!Light)
		{
			continue;
		}
		if (InBurnSites.IsValidIndex(Idx))
		{
			const FSelesBurnSiteSpec& Site = InBurnSites[Idx];
			Light->SetRelativeLocation(Site.FireLightLocation);
			Light->SetLightColor(FireColor);
			Light->SetIntensity(EvaluateFireFlickerIntensity(StageClockSeconds, Site.FlickerPhaseOffset));
			Light->SetVisibility(true);
		}
		else
		{
			Light->SetIntensity(0.0f);
			Light->SetVisibility(false);
		}
	}

	for (int32 Idx = 0; Idx < SmokePlumeComps.Num(); ++Idx)
	{
		const bool bActive = InBurnSites.IsValidIndex(Idx);
		const FVector Loc = bActive ? InBurnSites[Idx].SmokeLocation : FVector::ZeroVector;
		ApplyNiagaraBurnSite(SmokePlumeComps[Idx], Loc, SmokeSystem, bCanRender, bActive);
	}

	for (int32 Idx = 0; Idx < EmberComps.Num(); ++Idx)
	{
		const bool bActive = InBurnSites.IsValidIndex(Idx);
		const FVector Loc = bActive ? InBurnSites[Idx].FireLightLocation : FVector::ZeroVector;
		ApplyNiagaraBurnSite(EmberComps[Idx], Loc, EmberSystem, bCanRender, bActive);
	}
}

void ASelesVillageStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	StageClockSeconds += static_cast<double>(FMath::Max(0.0f, DeltaSeconds));

	const int32 ActiveCount = FMath::Min(FireLights.Num(), CachedBurnSites.Num());
	for (int32 Idx = 0; Idx < ActiveCount; ++Idx)
	{
		UPointLightComponent* Light = FireLights[Idx];
		if (Light && Light->IsVisible())
		{
			Light->SetIntensity(EvaluateFireFlickerIntensity(StageClockSeconds, CachedBurnSites[Idx].FlickerPhaseOffset));
		}
	}
}

int32 ASelesVillageStage::GetIntactCottageCount() const
{
	return IntactCottagesHISM ? IntactCottagesHISM->GetInstanceCount() : 0;
}

int32 ASelesVillageStage::GetBurnedCottageCount() const
{
	return BurnedCottagesHISM ? BurnedCottagesHISM->GetInstanceCount() : 0;
}

int32 ASelesVillageStage::GetFireLightCount() const
{
	return CountVisibleComponents(FireLights);
}

int32 ASelesVillageStage::GetSmokeComponentCount() const
{
	return CountVisibleComponents(SmokePlumeComps);
}

int32 ASelesVillageStage::GetEmberComponentCount() const
{
	return CountVisibleComponents(EmberComps);
}

int32 ASelesVillageStage::GetGatePostColliderCount() const
{
	int32 ActiveCount = 0;
	for (const TObjectPtr<UBoxComponent>& Box : GatePostColliders)
	{
		if (Box && Box->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
		{
			++ActiveCount;
		}
	}
	return ActiveCount;
}

const UBoxComponent* ASelesVillageStage::GetGatePostCollider(int32 Index) const
{
	return GatePostColliders.IsValidIndex(Index) ? GatePostColliders[Index].Get() : nullptr;
}

const UPointLightComponent* ASelesVillageStage::GetFireLight(int32 Index) const
{
	return FireLights.IsValidIndex(Index) ? FireLights[Index].Get() : nullptr;
}

const UNiagaraComponent* ASelesVillageStage::GetSmokePlumeComp(int32 Index) const
{
	return SmokePlumeComps.IsValidIndex(Index) ? SmokePlumeComps[Index].Get() : nullptr;
}

const UNiagaraComponent* ASelesVillageStage::GetEmberComp(int32 Index) const
{
	return EmberComps.IsValidIndex(Index) ? EmberComps[Index].Get() : nullptr;
}
