#include "Arena/BattleArena.h"
#include "Arena/BattleFormation.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BattleArenaTheme.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 NumSanctumBraziers = 6;
	constexpr float BrazierAttenuationRadius = 880.0f;
	constexpr float MoodHalfLifeSeconds = 0.22f;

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

	void SetEmissiveMidParams(UMaterialInstanceDynamic* Mid, const FLinearColor& Color, float EmissiveStrength)
	{
		if (!Mid)
		{
			return;
		}
		Mid->SetVectorParameterValue(TEXT("BaseColor"), Color);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetVectorParameterValue(TEXT("EmissiveColor"), Color);
		Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), EmissiveStrength);
	}

	void AssignSlotMaterials(UMeshComponent* MeshComp, UStaticMesh* Mesh, UMaterialInterface* Slot0Mat, UMaterialInterface* Slot1Mat)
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

	void PopulateThemedInstances(
		UInstancedStaticMeshComponent* Comp,
		UStaticMesh* Mesh,
		const TArray<FTransform>& Transforms,
		UMaterialInterface* Slot0Mat,
		UMaterialInterface* Slot1Mat)
	{
		if (!Comp)
		{
			return;
		}
		Comp->ClearInstances();
		if (!Mesh || Transforms.IsEmpty())
		{
			Comp->SetVisibility(false);
			return;
		}
		Comp->SetStaticMesh(Mesh);
		AssignSlotMaterials(Comp, Mesh, Slot0Mat, Slot1Mat);
		for (const FTransform& Xf : Transforms)
		{
			Comp->AddInstance(Xf);
		}
		Comp->SetVisibility(true);
	}
}

ABattleArena::ABattleArena()
{
	PrimaryActorTick.bCanEverTick = true;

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

	auto InitStaticMeshComp = [this](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(SceneRoot);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetVisibility(false);
		return Comp;
	};

	auto InitInstancedComp = [this](const TCHAR* Name) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* Comp = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Comp->SetupAttachment(SceneRoot);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetVisibility(false);
		return Comp;
	};

	DaisComp = InitStaticMeshComp(TEXT("DaisComp"));
	RuneRingComp = InitStaticMeshComp(TEXT("RuneRingComp"));
	ColumnsHISM = InitInstancedComp(TEXT("ColumnsHISM"));
	BrokenArchesHISM = InitInstancedComp(TEXT("BrokenArchesHISM"));
	BalustradesHISM = InitInstancedComp(TEXT("BalustradesHISM"));
	BraziersHISM = InitInstancedComp(TEXT("BraziersHISM"));
	MonolithsHISM = InitInstancedComp(TEXT("MonolithsHISM"));

	BrazierLights.Reserve(NumSanctumBraziers);
	for (int32 Idx = 0; Idx < NumSanctumBraziers; ++Idx)
	{
		const FName LightName(*FString::Printf(TEXT("BrazierLight_%d"), Idx));
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(LightName);
		Light->SetupAttachment(SceneRoot);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		Light->SetAttenuationRadius(BrazierAttenuationRadius);
		Light->SetIntensity(0.0f);
		Light->SetVisibility(false);
		BrazierLights.Add(Light);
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

void ABattleArena::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	MoodClockSeconds += static_cast<double>(DeltaSeconds);
	const float PrevAlpha = AscensionMoodAlpha;
	const float TargetAlpha = bAscensionMoodActive ? 1.0f : 0.0f;
	if (DeltaSeconds > 0.0f && !FMath::IsNearlyEqual(AscensionMoodAlpha, TargetAlpha, KINDA_SMALL_NUMBER))
	{
		const float Decay = FMath::Pow(0.5f, DeltaSeconds / MoodHalfLifeSeconds);
		AscensionMoodAlpha = FMath::Lerp(TargetAlpha, AscensionMoodAlpha, Decay);
		if (FMath::IsNearlyEqual(AscensionMoodAlpha, TargetAlpha, 0.001f))
		{
			AscensionMoodAlpha = TargetAlpha;
		}
	}
	else if (FMath::IsNearlyEqual(AscensionMoodAlpha, TargetAlpha, KINDA_SMALL_NUMBER))
	{
		AscensionMoodAlpha = TargetAlpha;
	}

	if (!FMath::IsNearlyEqual(PrevAlpha, AscensionMoodAlpha, 1e-5f))
	{
		ApplyMoodVisuals();
	}

	if (!bUsingArenaTheme)
	{
		return;
	}

	if (MonolithsHISM)
	{
		const int32 InstanceCount = MonolithsHISM->GetInstanceCount();
		const int32 AnimCount = FMath::Min3(
			InstanceCount,
			CachedPlacement.MonolithTransforms.Num(),
			CachedPlacement.MonolithBobPhases.Num());
		for (int32 Idx = 0; Idx < AnimCount; ++Idx)
		{
			FTransform BobXf = CachedPlacement.MonolithTransforms[Idx];
			const double ZOffset = static_cast<double>(
				FBattleArenaLayout::EvaluateMonolithZOffset(MoodClockSeconds, CachedPlacement.MonolithBobPhases[Idx]));
			BobXf.AddToTranslation(FVector(0.0, 0.0, ZOffset));
			MonolithsHISM->UpdateInstanceTransform(Idx, BobXf, false, (Idx + 1) == AnimCount);
		}
	}

	const float AscendPulse = FMath::Lerp(1.0f, 1.25f, AscensionMoodAlpha);
	for (int32 Idx = 0; Idx < BrazierLights.Num(); ++Idx)
	{
		UPointLightComponent* Light = BrazierLights[Idx];
		if (Light && Light->IsVisible())
		{
			const float Flicker = FBattleArenaLayout::EvaluateBrazierFlickerMultiplier(MoodClockSeconds, Idx);
			Light->SetIntensity(BaseBrazierIntensity * Flicker * AscendPulse);
		}
	}
}

void ABattleArena::ApplyArenaMaterials()
{
	UMaterialInterface* BaseMaterial = ResolveArenaGreyboxMaterial(FallbackMaterial);
	ApplyTintedMaterial(FloorMesh, BaseMaterial, FLinearColor(0.14f, 0.15f, 0.18f));
	ApplyTintedMaterial(PillarRing, BaseMaterial, FLinearColor(0.22f, 0.23f, 0.27f));
}

void ABattleArena::SetGreyboxVisible(bool bVisible)
{
	if (FloorMesh)
	{
		FloorMesh->SetVisibility(bVisible);
	}
	if (PillarRing)
	{
		PillarRing->SetVisibility(bVisible);
	}
}

void ABattleArena::ClearThemedAssembly()
{
	if (DaisComp)
	{
		DaisComp->SetVisibility(false);
	}
	if (RuneRingComp)
	{
		RuneRingComp->SetVisibility(false);
	}

	UInstancedStaticMeshComponent* InstancedComps[] = {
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

	for (UPointLightComponent* Light : BrazierLights)
	{
		if (Light)
		{
			Light->SetIntensity(0.0f);
			Light->SetVisibility(false);
		}
	}

	PreloadedThemeAssets.Reset();
	LoadedArenaTheme = nullptr;
	StoneMID = nullptr;
	TrimMID = nullptr;
	RuneMID = nullptr;
	BrazierEmberMID = nullptr;
	MonolithRuneMID = nullptr;
}

void ABattleArena::ApplyMoodVisuals()
{
	const float SkyScale = FMath::Lerp(1.0f, AscendedSkyDimMultiplier, AscensionMoodAlpha);
	if (SunLight)
	{
		SunLight->SetIntensity(BaseSunIntensity * SkyScale);
	}
	if (SkyLight)
	{
		SkyLight->SetIntensity(BaseSkyIntensity * SkyScale);
	}

	if (bUsingArenaTheme)
	{
		const FLinearColor ActiveRuneColor = FMath::Lerp(BaseRuneColor, AscensionAccentColor, AscensionMoodAlpha);
		const float ActiveRuneStrength = FMath::Lerp(
			BaseRuneEmissiveStrength,
			BaseRuneEmissiveStrength * AscendedRuneEmissiveBoost,
			AscensionMoodAlpha);
		SetEmissiveMidParams(RuneMID, ActiveRuneColor, ActiveRuneStrength);
		SetEmissiveMidParams(MonolithRuneMID, ActiveRuneColor, ActiveRuneStrength);
	}
}

void ABattleArena::SetArenaTheme(UBattleArenaTheme* InTheme)
{
	UStaticMesh* DaisMesh = InTheme ? InTheme->ResolveDaisMesh() : nullptr;
	if (!InTheme || !DaisMesh)
	{
		bUsingArenaTheme = false;
		ClearThemedAssembly();
		SetGreyboxVisible(true);
		BaseSunIntensity = 6.0f;
		BaseSkyIntensity = 1.0f;
		BaseBrazierIntensity = 4200.0f;
		BaseRuneColor = FLinearColor(0.28f, 0.56f, 0.95f, 1.0f);
		BaseRuneEmissiveStrength = 1.4f;
		AscendedSkyDimMultiplier = 0.38f;
		AscendedRuneEmissiveBoost = 4.2f;
		if (SunLight)
		{
			SunLight->SetRelativeRotation(FRotator(-42.0, -35.0, 0.0));
			SunLight->SetLightColor(FLinearColor(1.0f, 0.96f, 0.90f));
		}
		ApplyMoodVisuals();
		return;
	}

	ClearThemedAssembly();
	bUsingArenaTheme = true;
	LoadedArenaTheme = InTheme;
	SetGreyboxVisible(false);

	InTheme->CollectPreloadedAssets(PreloadedThemeAssets);
	CachedPlacement = FBattleArenaLayout::Build(FVector::ZeroVector);

	UMaterialInterface* GreyboxFallbackMat = ResolveArenaGreyboxMaterial(FallbackMaterial);
	UMaterialInterface* StoneMat = InTheme->ResolveStoneMaterial() ? InTheme->ResolveStoneMaterial() : GreyboxFallbackMat;
	UMaterialInterface* TrimMat = InTheme->ResolveTrimMaterial() ? InTheme->ResolveTrimMaterial() : StoneMat;
	UMaterialInterface* RuneMat = InTheme->ResolveRuneEmissiveMaterial() ? InTheme->ResolveRuneEmissiveMaterial() : TrimMat;

	StoneMID = StoneMat ? UMaterialInstanceDynamic::Create(StoneMat, this) : nullptr;
	TrimMID = TrimMat ? UMaterialInstanceDynamic::Create(TrimMat, this) : nullptr;
	RuneMID = RuneMat ? UMaterialInstanceDynamic::Create(RuneMat, this) : nullptr;
	BrazierEmberMID = RuneMat ? UMaterialInstanceDynamic::Create(RuneMat, this) : nullptr;
	MonolithRuneMID = RuneMat ? UMaterialInstanceDynamic::Create(RuneMat, this) : nullptr;

	BaseSunIntensity = InTheme->SunIntensity;
	BaseSkyIntensity = InTheme->SkyIntensity;
	BaseBrazierIntensity = InTheme->BrazierLightIntensity;
	BaseRuneColor = InTheme->BaseRuneColor;
	BaseRuneEmissiveStrength = InTheme->BaseRuneEmissiveStrength;
	AscendedSkyDimMultiplier = InTheme->AscendedSkyDimMultiplier;
	AscendedRuneEmissiveBoost = InTheme->AscendedRuneEmissiveBoost;

	SetEmissiveMidParams(BrazierEmberMID, InTheme->BrazierColor, 6.0f);
	SetEmissiveMidParams(RuneMID, BaseRuneColor, BaseRuneEmissiveStrength);
	SetEmissiveMidParams(MonolithRuneMID, BaseRuneColor, BaseRuneEmissiveStrength);

	if (DaisComp)
	{
		DaisComp->SetStaticMesh(DaisMesh);
		DaisComp->SetRelativeTransform(CachedPlacement.DaisTransform);
		AssignSlotMaterials(DaisComp, DaisMesh, StoneMID, TrimMID);
		DaisComp->SetVisibility(true);
	}

	if (RuneRingComp)
	{
		if (UStaticMesh* RuneRingMesh = InTheme->ResolveRuneRingMesh())
		{
			RuneRingComp->SetStaticMesh(RuneRingMesh);
			RuneRingComp->SetRelativeTransform(CachedPlacement.RuneRingTransform);
			AssignSlotMaterials(RuneRingComp, RuneRingMesh, RuneMID, nullptr);
			RuneRingComp->SetVisibility(true);
		}
		else
		{
			RuneRingComp->SetVisibility(false);
		}
	}

	PopulateThemedInstances(ColumnsHISM, InTheme->ResolveColumnMesh(), CachedPlacement.ColumnTransforms, StoneMID, TrimMID);
	PopulateThemedInstances(BrokenArchesHISM, InTheme->ResolveBrokenArchMesh(), CachedPlacement.BrokenArchTransforms, TrimMID, StoneMID);
	PopulateThemedInstances(BalustradesHISM, InTheme->ResolveBalustradeMesh(), CachedPlacement.BalustradeTransforms, StoneMID, TrimMID);
	PopulateThemedInstances(BraziersHISM, InTheme->ResolveBrazierMesh(), CachedPlacement.BrazierTransforms, StoneMID, BrazierEmberMID);
	PopulateThemedInstances(MonolithsHISM, InTheme->ResolveMonolithMesh(), CachedPlacement.MonolithTransforms, StoneMID, MonolithRuneMID);

	const int32 ActiveLights = FMath::Min(BrazierLights.Num(), CachedPlacement.BrazierLightLocations.Num());
	for (int32 Idx = 0; Idx < BrazierLights.Num(); ++Idx)
	{
		UPointLightComponent* Light = BrazierLights[Idx];
		if (!Light)
		{
			continue;
		}
		if (Idx < ActiveLights)
		{
			Light->SetRelativeLocation(CachedPlacement.BrazierLightLocations[Idx]);
			Light->SetLightColor(InTheme->BrazierColor);
			Light->SetIntensity(BaseBrazierIntensity);
			Light->SetVisibility(true);
		}
		else
		{
			Light->SetIntensity(0.0f);
			Light->SetVisibility(false);
		}
	}

	if (SunLight)
	{
		SunLight->SetRelativeRotation(InTheme->SunRotation);
		SunLight->SetLightColor(InTheme->SunColor);
	}

	ApplyMoodVisuals();
}

void ABattleArena::SetAscensionMood(bool bInAscended, const FLinearColor& InAccentColor, bool bInSnap)
{
	const bool bPrevActive = bAscensionMoodActive;
	const float PrevAlpha = AscensionMoodAlpha;
	const FLinearColor PrevAccent = AscensionAccentColor;

	bAscensionMoodActive = bInAscended;
	if (bInAscended)
	{
		AscensionAccentColor = InAccentColor;
	}
	if (bInSnap)
	{
		AscensionMoodAlpha = bInAscended ? 1.0f : 0.0f;
	}

	const bool bAccentChanged = bInAscended && !PrevAccent.Equals(AscensionAccentColor, 1e-4f);
	if (bInSnap || bPrevActive != bAscensionMoodActive || !FMath::IsNearlyEqual(PrevAlpha, AscensionMoodAlpha, 1e-5f) || bAccentChanged)
	{
		ApplyMoodVisuals();
	}
}

int32 ABattleArena::GetColumnInstanceCount() const
{
	return ColumnsHISM ? ColumnsHISM->GetInstanceCount() : 0;
}

int32 ABattleArena::GetBrazierLightCount() const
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

FTransform ABattleArena::GetSlotTransform(EBattleSide Side, int32 SlotIndex, int32 SlotCount) const
{
	return FBattleFormation::SlotTransform(Side, SlotIndex, SlotCount, GetActorTransform());
}

FVector ABattleArena::GetCenter() const
{
	return GetActorLocation();
}
