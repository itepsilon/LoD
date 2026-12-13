#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Field/SelesVillageLayout.h"
#include "SelesVillageStage.generated.h"

class UBoxComponent;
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

/**
 * 3D Seles Village Raid Aftermath field stage builder driven by FSelesVillagePlacement.
 * Preserves authored PBR materials on imported SM_Seles_* meshes and provides dusk lighting,
 * walkable timber gate archway colliders, flickering fire lights, and Niagara smoke/embers.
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
	const UStaticMeshComponent* GetWaterComp() const { return WaterComp.Get(); }
	const UStaticMeshComponent* GetManorComp() const { return ManorComp.Get(); }
	const UStaticMeshComponent* GetWellComp() const { return WellComp.Get(); }
	const UStaticMeshComponent* GetAncientTreeComp() const { return AncientTreeComp.Get(); }
	const UStaticMeshComponent* GetFootbridgeComp() const { return FootbridgeComp.Get(); }

	const UInstancedStaticMeshComponent* GetIntactCottagesHISM() const { return IntactCottagesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetBurnedCottagesHISM() const { return BurnedCottagesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetTimberGatesHISM() const { return TimberGatesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetPineTreesHISM() const { return PineTreesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetAutumnTreesHISM() const { return AutumnTreesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetSplitRailFencesHISM() const { return SplitRailFencesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetPalisadeFencesHISM() const { return PalisadeFencesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetStoneWallsHISM() const { return StoneWallsHISM.Get(); }
	const UInstancedStaticMeshComponent* GetGravestonesHISM() const { return GravestonesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetTrainingPropsHISM() const { return TrainingPropsHISM.Get(); }
	const UInstancedStaticMeshComponent* GetClutterHISM() const { return ClutterHISM.Get(); }

	const UDirectionalLightComponent* GetSunLight() const { return SunLight.Get(); }
	const USkyLightComponent* GetSkyLight() const { return SkyLight.Get(); }
	const USkyAtmosphereComponent* GetSkyAtmosphere() const { return SkyAtmosphere.Get(); }
	const UExponentialHeightFogComponent* GetHeightFog() const { return HeightFog.Get(); }
	const UPostProcessComponent* GetPostProcess() const { return PostProcess.Get(); }

	int32 GetIntactCottageCount() const;
	int32 GetBurnedCottageCount() const;
	int32 GetFireLightCount() const;
	int32 GetSmokeComponentCount() const;
	int32 GetEmberComponentCount() const;
	int32 GetGatePostColliderCount() const;

	const UBoxComponent* GetGatePostCollider(int32 Index) const;
	const UPointLightComponent* GetFireLight(int32 Index) const;
	const UNiagaraComponent* GetSmokePlumeComp(int32 Index) const;
	const UNiagaraComponent* GetEmberComp(int32 Index) const;

	bool IsUsingAuthoredMeshes() const { return bUsingAuthoredMeshes; }

private:
	void ClearStage();
	void PopulateGatePostColliders(const TArray<FSelesGatePostBoxSpec>& InGatePostBlockers);
	void PopulateBurnSites(const TArray<FSelesBurnSiteSpec>& InBurnSites);

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> TerrainComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> WaterComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> ManorComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> WellComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> AncientTreeComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> FootbridgeComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> IntactCottagesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> BurnedCottagesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> TimberGatesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UBoxComponent>> GatePostColliders;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> PineTreesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> AutumnTreesHISM;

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
	TObjectPtr<UInstancedStaticMeshComponent> ClutterHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UDirectionalLightComponent> SunLight;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;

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

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCylinderMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedStageAssets;

	TArray<FSelesBurnSiteSpec> CachedBurnSites;
	double StageClockSeconds = 0.0;
	bool bUsingAuthoredMeshes = false;
};
