#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/SoftObjectPtr.h"
#include "BattleArenaTheme.generated.h"

UCLASS(BlueprintType)
class ASCENDANTGAME_API UBattleArenaTheme : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> DaisMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> RuneRingMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> ColumnMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> BrokenArchMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> BalustradeMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> BrazierMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> MonolithMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> StoneMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> TrimMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> RuneEmissiveMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float SunIntensity = 5.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FLinearColor SunColor = FLinearColor(1.0f, 0.84f, 0.66f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FRotator SunRotation = FRotator(-28.0, -40.0, 0.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float SkyIntensity = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float BrazierLightIntensity = 4200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FLinearColor BrazierColor = FLinearColor(1.0f, 0.62f, 0.28f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FLinearColor BaseRuneColor = FLinearColor(0.28f, 0.56f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float BaseRuneEmissiveStrength = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float AscendedSkyDimMultiplier = 0.38f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float AscendedRuneEmissiveBoost = 4.2f;

	UFUNCTION(BlueprintCallable, Category="Arena")
	void SetMeshes(
		UStaticMesh* InDais,
		UStaticMesh* InRuneRing,
		UStaticMesh* InColumn,
		UStaticMesh* InBrokenArch,
		UStaticMesh* InBalustrade,
		UStaticMesh* InBrazier,
		UStaticMesh* InMonolith);

	UFUNCTION(BlueprintCallable, Category="Arena")
	void SetMaterials(
		UMaterialInterface* InStone,
		UMaterialInterface* InTrim,
		UMaterialInterface* InRuneEmissive);

	UStaticMesh* ResolveDaisMesh() const;
	UStaticMesh* ResolveRuneRingMesh() const;
	UStaticMesh* ResolveColumnMesh() const;
	UStaticMesh* ResolveBrokenArchMesh() const;
	UStaticMesh* ResolveBalustradeMesh() const;
	UStaticMesh* ResolveBrazierMesh() const;
	UStaticMesh* ResolveMonolithMesh() const;

	UMaterialInterface* ResolveStoneMaterial() const;
	UMaterialInterface* ResolveTrimMaterial() const;
	UMaterialInterface* ResolveRuneEmissiveMaterial() const;

	void CollectPreloadedAssets(TArray<TObjectPtr<UObject>>& OutAssets) const;
};
