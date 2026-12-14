#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Field/SelesVillageLayout.h"
#include "SelesVillageStage.generated.h"

class UBoxComponent;
class UCapsuleComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UNiagaraComponent;
class UPointLightComponent;
class UPostProcessComponent;
class USceneComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UVolumetricCloudComponent;

/**
 * 3D Seles Village Raid Aftermath field stage builder driven by FSelesVillagePlacement.
 * Preserves authored PBR materials on imported SM_Seles_* meshes and provides bright golden late-afternoon
 * lighting with Volumetric Clouds/Fog/Godrays, animated fire/smoke/embers, LoD landmarks, and dressing HISMs.
 */
UCLASS()
class ASCENDANTGAME_API ASelesVillageStage : public AActor
{
	GENERATED_BODY()

public:
	ASelesVillageStage();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	void BuildFromLayout(const FSelesVillagePlacement& InPlacement);

	const UStaticMeshComponent* GetTerrainComp() const { return TerrainComp.Get(); }
	const UStaticMeshComponent* GetVistaRingComp() const { return VistaRingComp.Get(); }
	const UStaticMeshComponent* GetWaterComp() const { return WaterComp.Get(); }
	const UStaticMeshComponent* GetWaterfallComp() const { return WaterfallComp.Get(); }
	const UStaticMeshComponent* GetManorComp() const { return ManorComp.Get(); }
	const UStaticMeshComponent* GetWellComp() const { return WellComp.Get(); }
	const UStaticMeshComponent* GetAncientTreeComp() const { return AncientTreeComp.Get(); }
	const UStaticMeshComponent* GetFootbridgeComp() const { return FootbridgeComp.Get(); }
	const UStaticMeshComponent* GetSavePointComp() const { return SavePointComp.Get(); }
	const UPointLightComponent* GetSavePointLight() const { return SavePointLight.Get(); }
	const UStaticMeshComponent* GetTreasureChestComp() const { return TreasureChestComp.Get(); }
	const UStaticMeshComponent* GetStardustGlintComp() const { return StardustGlintComp.Get(); }
	const UStaticMeshComponent* GetWeaponRackComp() const { return WeaponRackComp.Get(); }
	const UStaticMeshComponent* GetLogPileComp() const { return LogPileComp.Get(); }

	const UInstancedStaticMeshComponent* GetIntactCottagesHISM() const { return IntactCottagesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetShingledCottagesHISM() const { return ShingledCottagesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetBurnedCottagesHISM() const { return BurnedCottagesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetTimberGatesHISM() const { return TimberGatesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetPineTreesHISM() const { return PineTreesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetSpruceTreesHISM() const { return SpruceTreesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetAutumnTreesHISM() const { return AutumnTreesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetCliffBouldersHISM() const { return CliffBouldersHISM.Get(); }
	const UInstancedStaticMeshComponent* GetGrassTuftsHISM() const { return GrassTuftsHISM.Get(); }
	const UInstancedStaticMeshComponent* GetFernBushesHISM() const { return FernBushesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetWildflowerBushesHISM() const { return WildflowerBushesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetCreekReedsHISM() const { return CreekReedsHISM.Get(); }
	const UInstancedStaticMeshComponent* GetSteppingStonesHISM() const { return SteppingStonesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetFallenLeavesHISM() const { return FallenLeavesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetCharredDebrisHISM() const { return CharredDebrisHISM.Get(); }
	const UInstancedStaticMeshComponent* GetSplitRailFencesHISM() const { return SplitRailFencesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetPalisadeFencesHISM() const { return PalisadeFencesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetStoneWallsHISM() const { return StoneWallsHISM.Get(); }
	const UInstancedStaticMeshComponent* GetGravestonesHISM() const { return GravestonesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetTrainingPropsHISM() const { return TrainingPropsHISM.Get(); }
	const UInstancedStaticMeshComponent* GetArcheryTargetsHISM() const { return ArcheryTargetsHISM.Get(); }
	const UInstancedStaticMeshComponent* GetClutterHISM() const { return ClutterHISM.Get(); }
	const UInstancedStaticMeshComponent* GetPorchLanternsHISM() const { return PorchLanternsHISM.Get(); }

	const UDirectionalLightComponent* GetSunLight() const { return SunLight.Get(); }
	const USkyLightComponent* GetSkyLight() const { return SkyLight.Get(); }
	const USkyAtmosphereComponent* GetSkyAtmosphere() const { return SkyAtmosphere.Get(); }
	const UVolumetricCloudComponent* GetVolumetricCloud() const { return VolumetricCloud.Get(); }
	const UExponentialHeightFogComponent* GetHeightFog() const { return HeightFog.Get(); }
	const UPostProcessComponent* GetPostProcess() const { return PostProcess.Get(); }

	int32 GetIntactCottageCount() const;
	int32 GetBurnedCottageCount() const;
	int32 GetFireLightCount() const;
	int32 GetSmokeComponentCount() const;
	int32 GetEmberComponentCount() const;
	int32 GetSmokePlumeMeshCount() const;
	int32 GetFireFlameMeshCount() const;
	int32 GetEmberCloudMeshCount() const;
	int32 GetLanternLightCount() const;
	int32 GetGatePostColliderCount() const;
	int32 GetTreeTrunkColliderCount() const;

	const UBoxComponent* GetGatePostCollider(int32 Index) const;
	const UCapsuleComponent* GetTreeTrunkCollider(int32 Index) const;
	const UPointLightComponent* GetFireLight(int32 Index) const;
	const UNiagaraComponent* GetSmokePlumeComp(int32 Index) const;
	const UNiagaraComponent* GetEmberComp(int32 Index) const;
	const UStaticMeshComponent* GetSmokePlumeMeshComp(int32 Index) const;
	const UStaticMeshComponent* GetFireFlameMeshComp(int32 Index) const;
	const UStaticMeshComponent* GetEmberCloudMeshComp(int32 Index) const;
	const UPointLightComponent* GetLanternLight(int32 Index) const;

	bool IsUsingAuthoredMeshes() const { return bUsingAuthoredMeshes; }

private:
	void ClearStage();
	void PopulateGatePostColliders(const TArray<FSelesGatePostBoxSpec>& InGatePostBlockers);
	void PopulateTreeTrunkColliders(const TArray<FSelesTrunkColliderSpec>& InTrunkBlockers);
	void PopulateLanternLights(const TArray<FVector>& InLanternLightLocations);
	void PopulateBurnSites(
		const TArray<FSelesBurnSiteSpec>& InBurnSites,
		UStaticMesh* InSmokePlumeMesh,
		UStaticMesh* InFireFlamesMesh,
		UStaticMesh* InEmberCloudMesh,
		UMaterialInterface* InFallbackMaterial);
	void UpdateAnimatedStageElements();

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> TerrainComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> VistaRingComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> WaterComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> WaterfallComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> ManorComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> WellComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> AncientTreeComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> FootbridgeComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> SavePointComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UPointLightComponent> SavePointLight;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> TreasureChestComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> StardustGlintComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> WeaponRackComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> LogPileComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> IntactCottagesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> ShingledCottagesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> BurnedCottagesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> TimberGatesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UBoxComponent>> GatePostColliders;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UCapsuleComponent>> TreeTrunkColliders;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> PineTreesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> SpruceTreesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> AutumnTreesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> CliffBouldersHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> GrassTuftsHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> FernBushesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> WildflowerBushesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> CreekReedsHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> SteppingStonesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> FallenLeavesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> CharredDebrisHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> SplitRailFencesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> PalisadeFencesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> StoneWallsHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> GravestonesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> TrainingPropsHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> ArcheryTargetsHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> ClutterHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> PorchLanternsHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UDirectionalLightComponent> SunLight;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UVolumetricCloudComponent> VolumetricCloud;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UExponentialHeightFogComponent> HeightFog;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UPostProcessComponent> PostProcess;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UPointLightComponent>> FireLights;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UNiagaraComponent>> SmokePlumeComps;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UNiagaraComponent>> EmberComps;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UStaticMeshComponent>> SmokePlumeMeshComps;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UStaticMeshComponent>> FireFlameMeshComps;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UStaticMeshComponent>> EmberCloudMeshComps;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UPointLightComponent>> LanternLights;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCylinderMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedStageAssets;

	TArray<FSelesBurnSiteSpec> CachedBurnSites;
	FTransform SavePointBaseTransform = FTransform::Identity;
	FTransform StardustBaseTransform = FTransform::Identity;
	double StageClockSeconds = 0.0;
	bool bUsingAuthoredMeshes = false;
};
