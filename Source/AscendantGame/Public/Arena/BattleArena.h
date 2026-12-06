#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleTypes.h"
#include "BattleArena.generated.h"

class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UMaterialInterface;

UCLASS()
class ASCENDANTGAME_API ABattleArena : public AActor
{
	GENERATED_BODY()

public:
	ABattleArena();

	FTransform GetSlotTransform(EBattleSide Side, int32 SlotIndex, int32 SlotCount) const;
	FVector GetCenter() const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	void ApplyArenaMaterials();

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UStaticMeshComponent> FloorMesh;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UInstancedStaticMeshComponent> PillarRing;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UDirectionalLightComponent> SunLight;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UExponentialHeightFogComponent> HeightFog;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UPostProcessComponent> PostProcess;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FallbackMaterial;
};
