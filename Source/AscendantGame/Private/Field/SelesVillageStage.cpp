#include "Field/SelesVillageStage.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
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
#include "Components/VolumetricCloudComponent.h"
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
	constexpr int32 InitialLanternLightPoolSize = 3;
	constexpr float SelesFireAttenuationRadius = 1400.0f;
	constexpr float SelesLanternIntensity = 1800.0f;
	constexpr float SelesLanternAttenuationRadius = 560.0f;
	constexpr float SelesSavePointAttenuationRadius = 680.0f;

	const FLinearColor SelesFireLightColor(1.0f, 0.42f, 0.10f);
	const FLinearColor SelesLanternLightColor(1.0f, 0.68f, 0.32f);
	const FLinearColor SelesSavePointLightColor(0.22f, 0.72f, 1.0f);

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

	void ConfigureCapsuleSubobject(UCapsuleComponent* Capsule)
	{
		if (!Capsule)
		{
			return;
		}
		Capsule->SetCapsuleSize(42.0f, 220.0f, false);
		EnableStaticBlockingCollision(Capsule);
	}

	void ConfigurePointLightSubobject(
		UPointLightComponent* Light,
		const FLinearColor& LightColor,
		float AttenuationRadius,
		bool bCastShadows)
	{
		if (!Light)
		{
			return;
		}
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(bCastShadows);
		Light->SetAttenuationRadius(AttenuationRadius);
		Light->SetLightColor(LightColor);
		Light->SetIntensity(0.0f);
		Light->SetVisibility(false);
	}

	void ConfigureFireLightSubobject(UPointLightComponent* Light)
	{
		ConfigurePointLightSubobject(Light, SelesFireLightColor, SelesFireAttenuationRadius, true);
	}

	void ConfigureLanternLightSubobject(UPointLightComponent* Light)
	{
		ConfigurePointLightSubobject(Light, SelesLanternLightColor, SelesLanternAttenuationRadius, false);
	}

	void ConfigureBurnVfxMeshSubobject(UStaticMeshComponent* Comp)
	{
		if (!Comp)
		{
			return;
		}
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetVisibility(false);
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
		return 6800.0f
			+ 1400.0f * static_cast<float>(FMath::Sin(TimeSeconds * 7.3 + Phase))
			+ 700.0f * static_cast<float>(FMath::Sin(TimeSeconds * 17.1 + Phase * 1.9));
	}

	float EvaluateSavePointLightIntensity(double TimeSeconds)
	{
		return 2600.0f + 700.0f * static_cast<float>(FMath::Sin(TimeSeconds * 2.4));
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
		bool bActive,
		bool bSuppressVisual)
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
			const bool bVisible = !bSuppressVisual;
			if (!Comp->IsRegistered())
			{
				Comp->SetAutoActivate(bCanRender && bVisible);
			}
			Comp->SetVisibility(bVisible);
			if (bVisible && bCanRender && Comp->IsRegistered())
			{
				Comp->Activate(true);
			}
			else if (!bVisible)
			{
				Comp->DeactivateImmediate();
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
			Comp->SetVisibility(!bSuppressVisual);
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

	template <typename TComp>
	int32 CountActiveColliderComponents(const TArray<TObjectPtr<TComp>>& Pool)
	{
		int32 ActiveCount = 0;
		for (const TObjectPtr<TComp>& Comp : Pool)
		{
			if (Comp && Comp->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
			{
				++ActiveCount;
			}
		}
		return ActiveCount;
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
	ConstructorHelpers::FObjectFinder<UMaterialInterface> CloudMatFinder(TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));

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
	TerrainComp->bAffectDistanceFieldLighting = false;
	VistaRingComp = InitMeshComp(TEXT("VistaRingComp"), false);
	VistaRingComp->SetCastShadow(false);
	VistaRingComp->bAffectDistanceFieldLighting = false;
	WaterComp = InitMeshComp(TEXT("WaterComp"), false);
	WaterfallComp = InitMeshComp(TEXT("WaterfallComp"), false);
	WaterfallComp->SetCastShadow(false);
	ManorComp = InitMeshComp(TEXT("ManorComp"), true);
	WellComp = InitMeshComp(TEXT("WellComp"), true);
	AncientTreeComp = InitMeshComp(TEXT("AncientTreeComp"), true);
	FootbridgeComp = InitMeshComp(TEXT("FootbridgeComp"), true);
	SavePointComp = InitMeshComp(TEXT("SavePointComp"), true);
	TreasureChestComp = InitMeshComp(TEXT("TreasureChestComp"), true);
	StardustGlintComp = InitMeshComp(TEXT("StardustGlintComp"), false);
	StardustGlintComp->SetCastShadow(false);
	WeaponRackComp = InitMeshComp(TEXT("WeaponRackComp"), true);
	LogPileComp = InitMeshComp(TEXT("LogPileComp"), true);

	SavePointLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("SavePointLight"));
	SavePointLight->SetupAttachment(SceneRoot);
	ConfigurePointLightSubobject(SavePointLight, SelesSavePointLightColor, SelesSavePointAttenuationRadius, false);

	IntactCottagesHISM = InitHISM(TEXT("IntactCottagesHISM"), true);
	ShingledCottagesHISM = InitHISM(TEXT("ShingledCottagesHISM"), true);
	BurnedCottagesHISM = InitHISM(TEXT("BurnedCottagesHISM"), true);
	TimberGatesHISM = InitHISM(TEXT("TimberGatesHISM"), false);
	PineTreesHISM = InitHISM(TEXT("PineTreesHISM"), false);
	PineTreesHISM->bAffectDistanceFieldLighting = false;
	SpruceTreesHISM = InitHISM(TEXT("SpruceTreesHISM"), false);
	SpruceTreesHISM->bAffectDistanceFieldLighting = false;
	AutumnTreesHISM = InitHISM(TEXT("AutumnTreesHISM"), false);
	AutumnTreesHISM->bAffectDistanceFieldLighting = false;
	CliffBouldersHISM = InitHISM(TEXT("CliffBouldersHISM"), true);
	GrassTuftsHISM = InitHISM(TEXT("GrassTuftsHISM"), false);
	GrassTuftsHISM->SetCullDistances(4500, 6200);
	GrassTuftsHISM->bAffectDistanceFieldLighting = false;
	FernBushesHISM = InitHISM(TEXT("FernBushesHISM"), false);
	FernBushesHISM->SetCullDistances(5000, 6800);
	FernBushesHISM->bAffectDistanceFieldLighting = false;
	WildflowerBushesHISM = InitHISM(TEXT("WildflowerBushesHISM"), false);
	WildflowerBushesHISM->SetCullDistances(5500, 7500);
	WildflowerBushesHISM->bAffectDistanceFieldLighting = false;
	CreekReedsHISM = InitHISM(TEXT("CreekReedsHISM"), false);
	CreekReedsHISM->SetCullDistances(5500, 7500);
	CreekReedsHISM->bAffectDistanceFieldLighting = false;
	SteppingStonesHISM = InitHISM(TEXT("SteppingStonesHISM"), false);
	FallenLeavesHISM = InitHISM(TEXT("FallenLeavesHISM"), false);
	FallenLeavesHISM->SetCullDistances(4500, 6200);
	FallenLeavesHISM->bAffectDistanceFieldLighting = false;
	CharredDebrisHISM = InitHISM(TEXT("CharredDebrisHISM"), true);
	SplitRailFencesHISM = InitHISM(TEXT("SplitRailFencesHISM"), true);
	PalisadeFencesHISM = InitHISM(TEXT("PalisadeFencesHISM"), true);
	StoneWallsHISM = InitHISM(TEXT("StoneWallsHISM"), true);
	GravestonesHISM = InitHISM(TEXT("GravestonesHISM"), true);
	TrainingPropsHISM = InitHISM(TEXT("TrainingPropsHISM"), true);
	ArcheryTargetsHISM = InitHISM(TEXT("ArcheryTargetsHISM"), true);
	ClutterHISM = InitHISM(TEXT("ClutterHISM"), true);
	PorchLanternsHISM = InitHISM(TEXT("PorchLanternsHISM"), false);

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
	SmokePlumeMeshComps.Reserve(InitialBurnSitePoolSize);
	FireFlameMeshComps.Reserve(InitialBurnSitePoolSize);
	EmberCloudMeshComps.Reserve(InitialBurnSitePoolSize);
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

		UStaticMeshComponent* SmokeMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(
			*FString::Printf(TEXT("SmokePlumeMesh_%d"), Idx));
		SmokeMeshComp->SetupAttachment(SceneRoot);
		ConfigureBurnVfxMeshSubobject(SmokeMeshComp);
		SmokePlumeMeshComps.Add(SmokeMeshComp);

		UStaticMeshComponent* FlameMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(
			*FString::Printf(TEXT("FireFlameMesh_%d"), Idx));
		FlameMeshComp->SetupAttachment(SceneRoot);
		ConfigureBurnVfxMeshSubobject(FlameMeshComp);
		FireFlameMeshComps.Add(FlameMeshComp);

		UStaticMeshComponent* EmberMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(
			*FString::Printf(TEXT("EmberCloudMesh_%d"), Idx));
		EmberMeshComp->SetupAttachment(SceneRoot);
		ConfigureBurnVfxMeshSubobject(EmberMeshComp);
		EmberCloudMeshComps.Add(EmberMeshComp);
	}

	LanternLights.Reserve(InitialLanternLightPoolSize);
	for (int32 Idx = 0; Idx < InitialLanternLightPoolSize; ++Idx)
	{
		UPointLightComponent* Lantern = CreateDefaultSubobject<UPointLightComponent>(
			*FString::Printf(TEXT("LanternLight_%d"), Idx));
		Lantern->SetupAttachment(SceneRoot);
		ConfigureLanternLightSubobject(Lantern);
		LanternLights.Add(Lantern);
	}

	SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SunLight"));
	SunLight->SetupAttachment(SceneRoot);
	SunLight->SetMobility(EComponentMobility::Movable);
	SunLight->SetRelativeRotation(FRotator(-35.0, -44.0, 0.0));
	SunLight->SetIntensity(12.8f);
	SunLight->SetLightColor(FLinearColor(1.0f, 0.89f, 0.73f));
	SunLight->SetIndirectLightingIntensity(1.6f);
	SunLight->SetAtmosphereSunLight(true);
	SunLight->SetEnableLightShaftOcclusion(true);
	SunLight->SetEnableLightShaftBloom(true);
	SunLight->SetBloomScale(0.14f);
	SunLight->SetBloomThreshold(1.25f);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(SceneRoot);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetRealTimeCapture(true);
	SkyLight->SetIntensity(2.0f);
	SkyLight->bLowerHemisphereIsBlack = true;
	SkyLight->SetLowerHemisphereColor(FLinearColor(0.28f, 0.27f, 0.22f));

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
	SkyAtmosphere->SetupAttachment(SceneRoot);

	VolumetricCloud = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("VolumetricCloud"));
	VolumetricCloud->SetupAttachment(SceneRoot);
	VolumetricCloud->SetLayerBottomAltitude(7.0f);
	VolumetricCloud->SetLayerHeight(4.0f);
	if (CloudMatFinder.Succeeded() && CloudMatFinder.Object)
	{
		VolumetricCloud->SetMaterial(CloudMatFinder.Object);
	}

	HeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("HeightFog"));
	HeightFog->SetupAttachment(SceneRoot);
	HeightFog->SetFogDensity(0.0028f);
	HeightFog->SetFogHeightFalloff(0.16f);
	HeightFog->SetFogInscatteringColor(FLinearColor(0.58f, 0.72f, 0.90f));
	HeightFog->SetStartDistance(2400.0f);
	HeightFog->SetVolumetricFog(true);
	HeightFog->SetVolumetricFogScatteringDistribution(0.55f);
	HeightFog->SetVolumetricFogExtinctionScale(0.22f);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(SceneRoot);
	PostProcess->bUnbound = true;
	PostProcess->Settings.bOverride_AutoExposureMethod = true;
	PostProcess->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
	PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
	PostProcess->Settings.AutoExposureMinBrightness = -1.5f;
	PostProcess->Settings.bOverride_AutoExposureMaxBrightness = true;
	PostProcess->Settings.AutoExposureMaxBrightness = 2.5f;
	PostProcess->Settings.bOverride_AutoExposureBias = true;
	PostProcess->Settings.AutoExposureBias = 0.55f;
	PostProcess->Settings.bOverride_FilmSlope = true;
	PostProcess->Settings.FilmSlope = 0.84f;
	PostProcess->Settings.bOverride_FilmToe = true;
	PostProcess->Settings.FilmToe = 0.34f;
	PostProcess->Settings.bOverride_ColorGain = true;
	PostProcess->Settings.ColorGain = FVector4(1.04, 1.02, 0.98, 1.0);
	PostProcess->Settings.bOverride_ColorGamma = true;
	PostProcess->Settings.ColorGamma = FVector4(1.03, 1.03, 1.02, 1.0);
	PostProcess->Settings.bOverride_VignetteIntensity = true;
	PostProcess->Settings.VignetteIntensity = 0.08f;
	PostProcess->Settings.bOverride_BloomIntensity = true;
	PostProcess->Settings.BloomIntensity = 0.45f;
	PostProcess->Settings.bOverride_BloomThreshold = true;
	PostProcess->Settings.BloomThreshold = 1.4f;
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
		VistaRingComp,
		WaterComp,
		WaterfallComp,
		ManorComp,
		WellComp,
		AncientTreeComp,
		FootbridgeComp,
		SavePointComp,
		TreasureChestComp,
		StardustGlintComp,
		WeaponRackComp,
		LogPileComp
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
		ShingledCottagesHISM,
		BurnedCottagesHISM,
		TimberGatesHISM,
		PineTreesHISM,
		SpruceTreesHISM,
		AutumnTreesHISM,
		CliffBouldersHISM,
		GrassTuftsHISM,
		FernBushesHISM,
		WildflowerBushesHISM,
		CreekReedsHISM,
		SteppingStonesHISM,
		FallenLeavesHISM,
		CharredDebrisHISM,
		SplitRailFencesHISM,
		PalisadeFencesHISM,
		StoneWallsHISM,
		GravestonesHISM,
		TrainingPropsHISM,
		ArcheryTargetsHISM,
		ClutterHISM,
		PorchLanternsHISM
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

	for (UCapsuleComponent* Capsule : TreeTrunkColliders)
	{
		if (Capsule)
		{
			Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	auto ResetLightPool = [](TArray<TObjectPtr<UPointLightComponent>>& Lights)
	{
		for (UPointLightComponent* Light : Lights)
		{
			if (Light)
			{
				Light->SetIntensity(0.0f);
				Light->SetVisibility(false);
			}
		}
	};
	ResetLightPool(FireLights);
	ResetLightPool(LanternLights);
	if (SavePointLight)
	{
		SavePointLight->SetIntensity(0.0f);
		SavePointLight->SetVisibility(false);
	}

	for (UNiagaraComponent* Comp : SmokePlumeComps)
	{
		ApplyNiagaraBurnSite(Comp, FVector::ZeroVector, nullptr, false, false, false);
	}
	for (UNiagaraComponent* Comp : EmberComps)
	{
		ApplyNiagaraBurnSite(Comp, FVector::ZeroVector, nullptr, false, false, false);
	}

	auto HideMeshPool = [](TArray<TObjectPtr<UStaticMeshComponent>>& Comps)
	{
		for (UStaticMeshComponent* Comp : Comps)
		{
			if (Comp)
			{
				Comp->SetVisibility(false);
			}
		}
	};
	HideMeshPool(SmokePlumeMeshComps);
	HideMeshPool(FireFlameMeshComps);
	HideMeshPool(EmberCloudMeshComps);

	CachedBurnSites.Reset();
	LoadedStageAssets.Reset();
	SavePointBaseTransform = FTransform::Identity;
	StardustBaseTransform = FTransform::Identity;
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
	UStaticMesh* VistaRingMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_VistaRing.SM_Seles_VistaRing"));
	UStaticMesh* CreekWaterMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CreekWater.SM_Seles_CreekWater"));
	UStaticMesh* WaterfallMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Waterfall.SM_Seles_Waterfall"));
	UStaticMesh* ManorMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_ManorHouse.SM_Seles_ManorHouse"));
	UStaticMesh* WellMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Well.SM_Seles_Well"));
	UStaticMesh* AncientTreeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_AncientTree.SM_Seles_AncientTree"));
	UStaticMesh* FootbridgeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Footbridge.SM_Seles_Footbridge"));
	UStaticMesh* SavePointMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_SavePoint.SM_Seles_SavePoint"));
	UStaticMesh* TreasureChestMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_TreasureChest.SM_Seles_TreasureChest"));
	UStaticMesh* StardustGlintMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_StardustGlint.SM_Seles_StardustGlint"));
	UStaticMesh* WeaponRackMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_WeaponRack.SM_Seles_WeaponRack"));
	UStaticMesh* LogPileMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_LogPile.SM_Seles_LogPile"));

	UStaticMesh* IntactCottageMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CottageIntact.SM_Seles_CottageIntact"));
	UStaticMesh* ShingledCottageMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CottageShingled.SM_Seles_CottageShingled"));
	UStaticMesh* BurnedCottageMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CottageBurned.SM_Seles_CottageBurned"));
	UStaticMesh* TimberGateMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_TimberGate.SM_Seles_TimberGate"));
	UStaticMesh* PineTreeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_PineTree.SM_Seles_PineTree"));
	UStaticMesh* SpruceTreeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_SpruceTree.SM_Seles_SpruceTree"));
	UStaticMesh* AutumnTreeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_AutumnTree.SM_Seles_AutumnTree"));
	UStaticMesh* CliffBoulderMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CliffBoulder.SM_Seles_CliffBoulder"));
	UStaticMesh* GrassTuftMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_GrassTuft.SM_Seles_GrassTuft"));
	UStaticMesh* FernBushMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_FernBush.SM_Seles_FernBush"));
	UStaticMesh* WildflowerBushMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_WildflowerBush.SM_Seles_WildflowerBush"));
	UStaticMesh* CreekReedsMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CreekReeds.SM_Seles_CreekReeds"));
	UStaticMesh* SteppingStoneMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_SteppingStone.SM_Seles_SteppingStone"));
	UStaticMesh* FallenLeavesMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_FallenLeaves.SM_Seles_FallenLeaves"));
	UStaticMesh* CharredDebrisMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_CharredDebris.SM_Seles_CharredDebris"));
	UStaticMesh* SplitRailMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_FenceSplitRail.SM_Seles_FenceSplitRail"));
	UStaticMesh* PalisadeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_FencePalisade.SM_Seles_FencePalisade"));
	UStaticMesh* StoneWallMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_StoneWall.SM_Seles_StoneWall"));
	UStaticMesh* GravestoneMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_Gravestone.SM_Seles_Gravestone"));
	UStaticMesh* TrainingDummyMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_TrainingDummy.SM_Seles_TrainingDummy"));
	UStaticMesh* ArcheryTargetMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_ArcheryTarget.SM_Seles_ArcheryTarget"));
	UStaticMesh* ClutterMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_VillageClutter.SM_Seles_VillageClutter"));
	UStaticMesh* PorchLanternMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_PorchLantern.SM_Seles_PorchLantern"));

	UStaticMesh* SmokePlumeMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_SmokePlume.SM_Seles_SmokePlume"));
	UStaticMesh* FireFlamesMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_FireFlames.SM_Seles_FireFlames"));
	UStaticMesh* EmberCloudMesh = LoadAndRootMesh(TEXT("/Game/Environment/Seles/Meshes/SM_Seles_EmberCloud.SM_Seles_EmberCloud"));

	bUsingAuthoredMeshes = TerrainMesh && ManorMesh && WellMesh && AncientTreeMesh
		&& FootbridgeMesh && IntactCottageMesh && ShingledCottageMesh && BurnedCottageMesh
		&& TimberGateMesh && CliffBoulderMesh && SavePointMesh && TreasureChestMesh;

	// Fallback transforms adapt 100x100x100 engine basic shapes when running prior to seeding.
	const FTransform FallbackTerrainLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, -10.0), FVector(100.0, 100.0, 0.2));
	const FTransform FallbackVistaRingLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, -50.0), FVector(120.0, 120.0, 0.2));
	const FTransform FallbackWaterLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, -45.0), FVector(40.0, 40.0, 0.1));
	const FTransform FallbackWaterfallLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 375.0), FVector(3.8, 5.0, 7.5));
	const FTransform FallbackManorLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 350.0), FVector(10.0, 8.0, 7.0));
	const FTransform FallbackWellLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 110.0), FVector(1.8, 1.8, 2.2));
	const FTransform FallbackAncientTreeLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 500.0), FVector(2.5, 2.5, 10.0));
	const FTransform FallbackFootbridgeLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 15.0), FVector(5.2, 2.4, 0.3));
	const FTransform FallbackSavePointLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 125.0), FVector(0.9, 0.9, 2.5));
	const FTransform FallbackTreasureChestLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 50.0), FVector(1.3, 0.9, 1.0));
	const FTransform FallbackStardustLocal(FRotator(45.0, 0.0, 45.0), FVector(0.0, 0.0, 28.0), FVector(0.35, 0.35, 0.35));
	const FTransform FallbackWeaponRackLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 72.5), FVector(1.9, 0.65, 1.45));
	const FTransform FallbackLogPileLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 55.0), FVector(2.5, 1.25, 1.1));

	PopulateStageMesh(TerrainComp, TerrainMesh, FallbackCubeMesh, InPlacement.TerrainTransform, FallbackTerrainLocal, GreyboxMat);
	PopulateStageMesh(VistaRingComp, VistaRingMesh, FallbackCubeMesh, InPlacement.VistaRingTransform, FallbackVistaRingLocal, GreyboxMat);
	PopulateStageMesh(WaterComp, CreekWaterMesh, FallbackCubeMesh, InPlacement.CreekWaterTransform, FallbackWaterLocal, GreyboxMat);
	PopulateStageMesh(WaterfallComp, WaterfallMesh, FallbackCubeMesh, InPlacement.WaterfallTransform, FallbackWaterfallLocal, GreyboxMat);
	PopulateStageMesh(ManorComp, ManorMesh, FallbackCubeMesh, InPlacement.ManorHouseTransform, FallbackManorLocal, GreyboxMat);
	PopulateStageMesh(WellComp, WellMesh, FallbackCylinderMesh, InPlacement.WellTransform, FallbackWellLocal, GreyboxMat);
	PopulateStageMesh(AncientTreeComp, AncientTreeMesh, FallbackCylinderMesh, InPlacement.AncientTreeTransform, FallbackAncientTreeLocal, GreyboxMat);
	PopulateStageMesh(FootbridgeComp, FootbridgeMesh, FallbackCubeMesh, InPlacement.FootbridgeTransform, FallbackFootbridgeLocal, GreyboxMat);
	PopulateStageMesh(SavePointComp, SavePointMesh, FallbackCylinderMesh, InPlacement.SavePointTransform, FallbackSavePointLocal, GreyboxMat);
	PopulateStageMesh(TreasureChestComp, TreasureChestMesh, FallbackCubeMesh, InPlacement.TreasureChestTransform, FallbackTreasureChestLocal, GreyboxMat);
	PopulateStageMesh(StardustGlintComp, StardustGlintMesh, FallbackCubeMesh, InPlacement.StardustTransform, FallbackStardustLocal, GreyboxMat);
	PopulateStageMesh(WeaponRackComp, WeaponRackMesh, FallbackCubeMesh, InPlacement.WeaponRackTransform, FallbackWeaponRackLocal, GreyboxMat);
	PopulateStageMesh(LogPileComp, LogPileMesh, FallbackCubeMesh, InPlacement.LogPileTransform, FallbackLogPileLocal, GreyboxMat);

	SavePointBaseTransform = SavePointComp ? SavePointComp->GetRelativeTransform() : FTransform::Identity;
	StardustBaseTransform = StardustGlintComp ? StardustGlintComp->GetRelativeTransform() : FTransform::Identity;

	if (SavePointLight)
	{
		SavePointLight->SetRelativeLocation(InPlacement.SavePointTransform.GetLocation() + FVector(0.0, 0.0, 165.0));
		SavePointLight->SetLightColor(SelesSavePointLightColor);
		SavePointLight->SetAttenuationRadius(SelesSavePointAttenuationRadius);
		SavePointLight->SetIntensity(EvaluateSavePointLightIntensity(StageClockSeconds));
		SavePointLight->SetVisibility(true);
	}

	const FTransform FallbackIntactCottageLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 225.0), FVector(6.0, 5.0, 4.5));
	const FTransform FallbackBurnedCottageLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 140.0), FVector(6.0, 5.0, 2.8));
	const FTransform FallbackGateLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 210.0), FVector(5.6, 0.8, 4.2));
	const FTransform FallbackPineLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 400.0), FVector(1.5, 1.5, 8.0));
	const FTransform FallbackSpruceLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 480.0), FVector(1.8, 1.8, 9.6));
	const FTransform FallbackAutumnLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 325.0), FVector(2.2, 2.2, 6.5));
	const FTransform FallbackBoulderLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 110.0), FVector(2.6, 2.2, 2.2));
	const FTransform FallbackGrassLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 25.0), FVector(0.9, 0.9, 0.5));
	const FTransform FallbackFernLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 40.0), FVector(1.2, 1.2, 0.8));
	const FTransform FallbackWildflowerLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 45.0), FVector(1.2, 1.2, 0.9));
	const FTransform FallbackCreekReedsLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 75.0), FVector(0.8, 0.8, 1.5));
	const FTransform FallbackSteppingStoneLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 2.0), FVector(1.0, 0.8, 0.08));
	const FTransform FallbackFallenLeavesLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 2.0), FVector(2.2, 2.2, 0.04));
	const FTransform FallbackDebrisLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 25.0), FVector(2.4, 1.8, 0.5));
	const FTransform FallbackSplitRailLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 50.0), FVector(3.1, 0.25, 1.0));
	const FTransform FallbackPalisadeLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 105.0), FVector(3.1, 0.4, 2.1));
	const FTransform FallbackStoneWallLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 50.0), FVector(3.0, 0.5, 1.0));
	const FTransform FallbackGravestoneLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 65.0), FVector(0.7, 0.3, 1.3));
	const FTransform FallbackTrainingLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 90.0), FVector(0.7, 0.7, 1.8));
	const FTransform FallbackTargetLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 85.0), FVector(1.1, 0.8, 1.7));
	const FTransform FallbackClutterLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 45.0), FVector(1.5, 1.2, 0.9));
	const FTransform FallbackLanternLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 35.0), FVector(0.32, 0.32, 0.7));

	PopulateStageHISM(IntactCottagesHISM, IntactCottageMesh, FallbackCubeMesh, FallbackIntactCottageLocal, InPlacement.IntactCottages, GreyboxMat);
	PopulateStageHISM(ShingledCottagesHISM, ShingledCottageMesh, FallbackCubeMesh, FallbackIntactCottageLocal, InPlacement.ShingledCottages, GreyboxMat);
	PopulateStageHISM(BurnedCottagesHISM, BurnedCottageMesh, FallbackCubeMesh, FallbackBurnedCottageLocal, InPlacement.BurnedCottages, GreyboxMat);
	PopulateStageHISM(TimberGatesHISM, TimberGateMesh, FallbackCubeMesh, FallbackGateLocal, InPlacement.TimberGates, GreyboxMat);
	PopulateStageHISM(PineTreesHISM, PineTreeMesh, FallbackCylinderMesh, FallbackPineLocal, InPlacement.PineTrees, GreyboxMat);
	PopulateStageHISM(SpruceTreesHISM, SpruceTreeMesh, FallbackCylinderMesh, FallbackSpruceLocal, InPlacement.SpruceTrees, GreyboxMat);
	PopulateStageHISM(AutumnTreesHISM, AutumnTreeMesh, FallbackCylinderMesh, FallbackAutumnLocal, InPlacement.AutumnTrees, GreyboxMat);
	PopulateStageHISM(CliffBouldersHISM, CliffBoulderMesh, FallbackCubeMesh, FallbackBoulderLocal, InPlacement.CliffBoulders, GreyboxMat);
	PopulateStageHISM(GrassTuftsHISM, GrassTuftMesh, FallbackCylinderMesh, FallbackGrassLocal, InPlacement.GrassTufts, GreyboxMat);
	PopulateStageHISM(FernBushesHISM, FernBushMesh, FallbackCylinderMesh, FallbackFernLocal, InPlacement.FernBushes, GreyboxMat);
	PopulateStageHISM(WildflowerBushesHISM, WildflowerBushMesh, FallbackCylinderMesh, FallbackWildflowerLocal, InPlacement.WildflowerBushes, GreyboxMat);
	PopulateStageHISM(CreekReedsHISM, CreekReedsMesh, FallbackCylinderMesh, FallbackCreekReedsLocal, InPlacement.CreekReeds, GreyboxMat);
	PopulateStageHISM(SteppingStonesHISM, SteppingStoneMesh, FallbackCubeMesh, FallbackSteppingStoneLocal, InPlacement.SteppingStones, GreyboxMat);
	PopulateStageHISM(FallenLeavesHISM, FallenLeavesMesh, FallbackCylinderMesh, FallbackFallenLeavesLocal, InPlacement.FallenLeaves, GreyboxMat);
	PopulateStageHISM(CharredDebrisHISM, CharredDebrisMesh, FallbackCubeMesh, FallbackDebrisLocal, InPlacement.CharredDebris, GreyboxMat);
	PopulateStageHISM(SplitRailFencesHISM, SplitRailMesh, FallbackCubeMesh, FallbackSplitRailLocal, InPlacement.SplitRailFences, GreyboxMat);
	PopulateStageHISM(PalisadeFencesHISM, PalisadeMesh, FallbackCubeMesh, FallbackPalisadeLocal, InPlacement.PalisadeFences, GreyboxMat);
	PopulateStageHISM(StoneWallsHISM, StoneWallMesh, FallbackCubeMesh, FallbackStoneWallLocal, InPlacement.StoneWalls, GreyboxMat);
	PopulateStageHISM(GravestonesHISM, GravestoneMesh, FallbackCubeMesh, FallbackGravestoneLocal, InPlacement.Gravestones, GreyboxMat);
	PopulateStageHISM(TrainingPropsHISM, TrainingDummyMesh, FallbackCylinderMesh, FallbackTrainingLocal, InPlacement.TrainingProps, GreyboxMat);
	PopulateStageHISM(ArcheryTargetsHISM, ArcheryTargetMesh, FallbackCylinderMesh, FallbackTargetLocal, InPlacement.ArcheryTargets, GreyboxMat);
	PopulateStageHISM(ClutterHISM, ClutterMesh, FallbackCubeMesh, FallbackClutterLocal, InPlacement.ClutterProps, GreyboxMat);
	PopulateStageHISM(PorchLanternsHISM, PorchLanternMesh, FallbackCylinderMesh, FallbackLanternLocal, InPlacement.PorchLanterns, GreyboxMat);

	PopulateGatePostColliders(InPlacement.GatePostBlockers);
	PopulateTreeTrunkColliders(InPlacement.TreeTrunkBlockers);
	PopulateLanternLights(InPlacement.LanternLightLocations);
	PopulateBurnSites(InPlacement.BurnSites, SmokePlumeMesh, FireFlamesMesh, EmberCloudMesh, GreyboxMat);
	UpdateAnimatedStageElements();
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

void ASelesVillageStage::PopulateTreeTrunkColliders(const TArray<FSelesTrunkColliderSpec>& InTrunkBlockers)
{
	EnsureComponentPoolSize<UCapsuleComponent>(
		this,
		SceneRoot,
		TreeTrunkColliders,
		InTrunkBlockers.Num(),
		TEXT("TreeTrunkCapsule"),
		ConfigureCapsuleSubobject);

	for (int32 Idx = 0; Idx < TreeTrunkColliders.Num(); ++Idx)
	{
		UCapsuleComponent* Capsule = TreeTrunkColliders[Idx];
		if (!Capsule)
		{
			continue;
		}
		if (InTrunkBlockers.IsValidIndex(Idx))
		{
			const FSelesTrunkColliderSpec& Spec = InTrunkBlockers[Idx];
			Capsule->SetRelativeLocation(Spec.Location);
			Capsule->SetCapsuleSize(Spec.Radius, Spec.HalfHeight);
			EnableStaticBlockingCollision(Capsule);
		}
		else
		{
			Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

void ASelesVillageStage::PopulateLanternLights(const TArray<FVector>& InLanternLightLocations)
{
	EnsureComponentPoolSize<UPointLightComponent>(
		this,
		SceneRoot,
		LanternLights,
		InLanternLightLocations.Num(),
		TEXT("LanternLight"),
		ConfigureLanternLightSubobject);

	for (int32 Idx = 0; Idx < LanternLights.Num(); ++Idx)
	{
		UPointLightComponent* Lantern = LanternLights[Idx];
		if (!Lantern)
		{
			continue;
		}
		if (InLanternLightLocations.IsValidIndex(Idx))
		{
			Lantern->SetRelativeLocation(InLanternLightLocations[Idx]);
			Lantern->SetLightColor(SelesLanternLightColor);
			Lantern->SetIntensity(SelesLanternIntensity);
			Lantern->SetAttenuationRadius(SelesLanternAttenuationRadius);
			Lantern->SetCastShadows(false);
			Lantern->SetVisibility(true);
		}
		else
		{
			Lantern->SetIntensity(0.0f);
			Lantern->SetVisibility(false);
		}
	}
}

void ASelesVillageStage::PopulateBurnSites(
	const TArray<FSelesBurnSiteSpec>& InBurnSites,
	UStaticMesh* InSmokePlumeMesh,
	UStaticMesh* InFireFlamesMesh,
	UStaticMesh* InEmberCloudMesh,
	UMaterialInterface* InFallbackMaterial)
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
	const bool bSuppressSmokeNiagara = (InSmokePlumeMesh != nullptr);
	const bool bSuppressEmberNiagara = (InEmberCloudMesh != nullptr);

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
			Light->SetCastShadows(true);
			Light->SetLightColor(SelesFireLightColor);
			Light->SetAttenuationRadius(SelesFireAttenuationRadius);
			Light->SetIntensity(EvaluateFireFlickerIntensity(StageClockSeconds, Site.FlickerPhaseOffset));
			Light->SetVisibility(true);
		}
		else
		{
			Light->SetIntensity(0.0f);
			Light->SetVisibility(false);
		}
	}

	auto PopulateBurnVfxMeshPool = [&](
		TArray<TObjectPtr<UStaticMeshComponent>>& Pool,
		const TCHAR* NamePrefix,
		UStaticMesh* PreferredMesh,
		const FTransform& FallbackLocal,
		bool bUseSmokeOrigin,
		const FVector& OriginOffset,
		double YawStepDeg)
	{
		EnsureComponentPoolSize<UStaticMeshComponent>(
			this,
			SceneRoot,
			Pool,
			InBurnSites.Num(),
			NamePrefix,
			ConfigureBurnVfxMeshSubobject);

		for (int32 Idx = 0; Idx < Pool.Num(); ++Idx)
		{
			if (InBurnSites.IsValidIndex(Idx))
			{
				const FVector BaseLoc = bUseSmokeOrigin ? InBurnSites[Idx].SmokeLocation : InBurnSites[Idx].FireLightLocation;
				const FTransform MeshXf(
					FRotator(0.0, static_cast<double>(Idx) * YawStepDeg, 0.0),
					BaseLoc + OriginOffset,
					FVector::OneVector);
				PopulateStageMesh(Pool[Idx], PreferredMesh, FallbackCylinderMesh, MeshXf, FallbackLocal, InFallbackMaterial);
			}
			else if (Pool[Idx])
			{
				Pool[Idx]->SetVisibility(false);
			}
		}
	};

	const FTransform FallbackSmokeLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 350.0), FVector(1.6, 1.6, 7.0));
	const FTransform FallbackFlameLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 110.0), FVector(1.6, 1.6, 2.2));
	const FTransform FallbackEmberLocal(FRotator::ZeroRotator, FVector(0.0, 0.0, 250.0), FVector(2.0, 2.0, 5.0));

	PopulateBurnVfxMeshPool(SmokePlumeMeshComps, TEXT("SmokePlumeMesh"), InSmokePlumeMesh, FallbackSmokeLocal, true, FVector(0.0, 0.0, -80.0), 70.0);
	PopulateBurnVfxMeshPool(FireFlameMeshComps, TEXT("FireFlameMesh"), InFireFlamesMesh, FallbackFlameLocal, false, FVector(0.0, 0.0, -80.0), 55.0);
	PopulateBurnVfxMeshPool(EmberCloudMeshComps, TEXT("EmberCloudMesh"), InEmberCloudMesh, FallbackEmberLocal, false, FVector(0.0, 0.0, 40.0), 90.0);

	for (int32 Idx = 0; Idx < SmokePlumeComps.Num(); ++Idx)
	{
		const bool bActive = InBurnSites.IsValidIndex(Idx);
		const FVector Loc = bActive ? InBurnSites[Idx].SmokeLocation : FVector::ZeroVector;
		ApplyNiagaraBurnSite(SmokePlumeComps[Idx], Loc, SmokeSystem, bCanRender, bActive, bSuppressSmokeNiagara);
	}

	for (int32 Idx = 0; Idx < EmberComps.Num(); ++Idx)
	{
		const bool bActive = InBurnSites.IsValidIndex(Idx);
		const FVector Loc = bActive ? InBurnSites[Idx].FireLightLocation : FVector::ZeroVector;
		ApplyNiagaraBurnSite(EmberComps[Idx], Loc, EmberSystem, bCanRender, bActive, bSuppressEmberNiagara);
	}
}

void ASelesVillageStage::UpdateAnimatedStageElements()
{
	const int32 ActiveCount = FMath::Min(FireLights.Num(), CachedBurnSites.Num());
	for (int32 Idx = 0; Idx < ActiveCount; ++Idx)
	{
		UPointLightComponent* Light = FireLights[Idx];
		if (Light && Light->IsVisible())
		{
			Light->SetIntensity(EvaluateFireFlickerIntensity(StageClockSeconds, CachedBurnSites[Idx].FlickerPhaseOffset));
		}
	}

	if (SavePointComp && SavePointComp->IsVisible())
	{
		const double BobOffsetCm = 6.0 * FMath::Sin(StageClockSeconds * 2.1);
		SavePointComp->SetRelativeLocation(SavePointBaseTransform.GetLocation() + FVector(0.0, 0.0, BobOffsetCm));

		FRotator SaveRot = SavePointBaseTransform.Rotator();
		SaveRot.Yaw = FRotator::NormalizeAxis(SaveRot.Yaw + static_cast<float>(StageClockSeconds * 28.0));
		SavePointComp->SetRelativeRotation(SaveRot);
	}

	if (SavePointLight && SavePointLight->IsVisible())
	{
		SavePointLight->SetIntensity(EvaluateSavePointLightIntensity(StageClockSeconds));
	}

	if (StardustGlintComp && StardustGlintComp->IsVisible())
	{
		const float ScalePulse = 1.0f + 0.18f * static_cast<float>(FMath::Sin(StageClockSeconds * 3.2));
		FRotator StarRot = StardustBaseTransform.Rotator();
		StarRot.Yaw = FRotator::NormalizeAxis(StarRot.Yaw + static_cast<float>(StageClockSeconds * 45.0));
		StardustGlintComp->SetRelativeRotation(StarRot);
		StardustGlintComp->SetRelativeScale3D(StardustBaseTransform.GetScale3D() * ScalePulse);
	}
}

void ASelesVillageStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	StageClockSeconds += static_cast<double>(FMath::Max(0.0f, DeltaSeconds));
	UpdateAnimatedStageElements();
}

int32 ASelesVillageStage::GetIntactCottageCount() const
{
	const int32 ThatchedCount = IntactCottagesHISM ? IntactCottagesHISM->GetInstanceCount() : 0;
	const int32 ShingledCount = ShingledCottagesHISM ? ShingledCottagesHISM->GetInstanceCount() : 0;
	return ThatchedCount + ShingledCount;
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

int32 ASelesVillageStage::GetSmokePlumeMeshCount() const
{
	return CountVisibleComponents(SmokePlumeMeshComps);
}

int32 ASelesVillageStage::GetFireFlameMeshCount() const
{
	return CountVisibleComponents(FireFlameMeshComps);
}

int32 ASelesVillageStage::GetEmberCloudMeshCount() const
{
	return CountVisibleComponents(EmberCloudMeshComps);
}

int32 ASelesVillageStage::GetLanternLightCount() const
{
	return CountVisibleComponents(LanternLights);
}

int32 ASelesVillageStage::GetGatePostColliderCount() const
{
	return CountActiveColliderComponents(GatePostColliders);
}

int32 ASelesVillageStage::GetTreeTrunkColliderCount() const
{
	return CountActiveColliderComponents(TreeTrunkColliders);
}

const UBoxComponent* ASelesVillageStage::GetGatePostCollider(int32 Index) const
{
	return GatePostColliders.IsValidIndex(Index) ? GatePostColliders[Index].Get() : nullptr;
}

const UCapsuleComponent* ASelesVillageStage::GetTreeTrunkCollider(int32 Index) const
{
	return TreeTrunkColliders.IsValidIndex(Index) ? TreeTrunkColliders[Index].Get() : nullptr;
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

const UStaticMeshComponent* ASelesVillageStage::GetSmokePlumeMeshComp(int32 Index) const
{
	return SmokePlumeMeshComps.IsValidIndex(Index) ? SmokePlumeMeshComps[Index].Get() : nullptr;
}

const UStaticMeshComponent* ASelesVillageStage::GetFireFlameMeshComp(int32 Index) const
{
	return FireFlameMeshComps.IsValidIndex(Index) ? FireFlameMeshComps[Index].Get() : nullptr;
}

const UStaticMeshComponent* ASelesVillageStage::GetEmberCloudMeshComp(int32 Index) const
{
	return EmberCloudMeshComps.IsValidIndex(Index) ? EmberCloudMeshComps[Index].Get() : nullptr;
}

const UPointLightComponent* ASelesVillageStage::GetLanternLight(int32 Index) const
{
	return LanternLights.IsValidIndex(Index) ? LanternLights[Index].Get() : nullptr;
}
