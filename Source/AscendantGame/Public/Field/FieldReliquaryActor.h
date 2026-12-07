#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleTypes.h"
#include "Field/FieldInteractable.h"
#include "Field/FieldSanctumLayout.h"
#include "FieldReliquaryActor.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Field treasure reliquary interactable granting field supply items once and persisting opened state.
 */
UCLASS()
class ASCENDANTGAME_API AFieldReliquaryActor : public AActor, public IFieldInteractable
{
	GENERATED_BODY()

public:
	AFieldReliquaryActor();

	void InitializeReliquary(const FFieldReliquarySpec& InSpec, bool bInOpened);
	void SetOpenedState(bool bInOpened);
	bool IsOpened() const { return bOpened; }

	FName GetReliquaryId() const { return ReliquaryId; }
	const TArray<FBattleInventorySlot>& GetContents() const { return Contents; }
	const TArray<FName>& GetGearItems() const { return GearItems; }

	virtual FText GetInteractPrompt() const override;
	virtual bool CanInteract() const override;
	virtual FVector GetInteractLocation() const override;
	virtual void ExecuteInteract(AFieldPlayerController* InController) override;

protected:
	virtual void BeginPlay() override;

private:
	void EnsureVisualsInitialized();
	void RefreshOpenedVisual();

	UPROPERTY(VisibleAnywhere, Category="Field|Reliquary")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Field|Reliquary")
	TObjectPtr<UStaticMeshComponent> BodyMeshComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Reliquary")
	TObjectPtr<UStaticMeshComponent> AccentMeshComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Reliquary")
	TObjectPtr<UPointLightComponent> AccentLight;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCubeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedAssets;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AccentMID;

	FName ReliquaryId;
	TArray<FBattleInventorySlot> Contents;
	TArray<FName> GearItems;
	bool bOpened = false;
	bool bVisualsInitialized = false;
};
