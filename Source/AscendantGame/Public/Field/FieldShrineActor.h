#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Field/FieldInteractable.h"
#include "FieldShrineActor.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraSystem;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Sanctuary Shrine interactable: opens Party/Camp management and restores party vitals on rest.
 */
UCLASS()
class ASCENDANTGAME_API AFieldShrineActor : public AActor, public IFieldInteractable
{
	GENERATED_BODY()

public:
	AFieldShrineActor();

	void PlayRestShimmer();

	virtual FText GetInteractPrompt() const override;
	virtual bool CanInteract() const override;
	virtual FVector GetInteractLocation() const override;
	virtual void ExecuteInteract(AFieldPlayerController* InController) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void InitializeShrineVisuals();
	void RefreshVisualIntensity();

	UPROPERTY(VisibleAnywhere, Category="Field|Shrine")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Field|Shrine")
	TObjectPtr<UStaticMeshComponent> BrazierMeshComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Shrine")
	TObjectPtr<UStaticMeshComponent> RuneRingComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Shrine")
	TObjectPtr<UPointLightComponent> ShrineLight;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCylinderMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedAssets;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StoneMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> EmberMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RuneRingMID;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> ShimmerVfx;

	bool bVisualsInitialized = false;
	double ShrineClockSeconds = 0.0;
	float ShimmerRemainingSeconds = 0.0f;
};
