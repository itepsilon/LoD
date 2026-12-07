#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Field/FieldSanctumLayout.h"
#include "FieldSanctumStage.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UPostProcessComponent;
class USceneComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * 3D Astral Sanctum field stage builder driven by FFieldSanctumPlacement.
 * Mirrors ABattleArena lighting and material conventions while supporting multi-terrace walkways and staircases.
 */
UCLASS()
class ASCENDANTGAME_API AFieldSanctumStage : public AActor
{
	GENERATED_BODY()

public:
	AFieldSanctumStage();

	void BuildFromLayout(const FFieldSanctumPlacement& InPlacement);

	int32 GetWalkwayInstanceCount() const;
	int32 GetStaircaseInstanceCount() const;
	int32 GetBrazierLightCount() const;

	const UInstancedStaticMeshComponent* GetWalkwaysHISM() const { return WalkwaysHISM.Get(); }
	const UInstancedStaticMeshComponent* GetStaircasesHISM() const { return StaircasesHISM.Get(); }
	const UInstancedStaticMeshComponent* GetBalustradesHISM() const { return BalustradesHISM.Get(); }
	const UStaticMeshComponent* GetInnerDaisComp() const { return InnerDaisComp.Get(); }

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	void ClearStage();

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> WalkwaysHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> StaircasesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> ColumnsHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> BrokenArchesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> BalustradesHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> BraziersHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> MonolithsHISM;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> InnerDaisComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TObjectPtr<UStaticMeshComponent> InnerRuneRingComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Stage")
	TArray<TObjectPtr<UPointLightComponent>> BrazierLights;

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

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCylinderMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedStageAssets;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StoneMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TrimMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RuneMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BrazierEmberMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MonolithRuneMID;

	TArray<FTransform> CachedMonolithTransforms;
	double StageClockSeconds = 0.0;
	float BaseBrazierIntensity = 4200.0f;
};
