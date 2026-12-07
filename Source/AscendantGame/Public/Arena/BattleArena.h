#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Arena/BattleArenaLayout.h"
#include "BattleTypes.h"
#include "BattleArena.generated.h"

class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UDirectionalLightComponent;
class UPointLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UBattleArenaTheme;

UCLASS()
class ASCENDANTGAME_API ABattleArena : public AActor
{
	GENERATED_BODY()

public:
	ABattleArena();

	FTransform GetSlotTransform(EBattleSide Side, int32 SlotIndex, int32 SlotCount) const;
	FVector GetCenter() const;

	void SetArenaTheme(UBattleArenaTheme* InTheme);
	void SetAscensionMood(bool bInAscended, const FLinearColor& InAccentColor, bool bInSnap = false);

	bool IsUsingArenaTheme() const { return bUsingArenaTheme; }
	float GetAscensionMoodAlpha() const { return AscensionMoodAlpha; }
	const FLinearColor& GetAscensionAccentColor() const { return AscensionAccentColor; }
	int32 GetColumnInstanceCount() const;
	int32 GetBrazierLightCount() const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void ApplyArenaMaterials();
	void SetGreyboxVisible(bool bVisible);
	void ClearThemedAssembly();
	void ApplyMoodVisuals();

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UStaticMeshComponent> FloorMesh;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UInstancedStaticMeshComponent> PillarRing;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UStaticMeshComponent> DaisComp;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UStaticMeshComponent> RuneRingComp;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UInstancedStaticMeshComponent> ColumnsHISM;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UInstancedStaticMeshComponent> BrokenArchesHISM;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UInstancedStaticMeshComponent> BalustradesHISM;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UInstancedStaticMeshComponent> BraziersHISM;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TObjectPtr<UInstancedStaticMeshComponent> MonolithsHISM;

	UPROPERTY(VisibleAnywhere, Category="Arena")
	TArray<TObjectPtr<UPointLightComponent>> BrazierLights;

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

	UPROPERTY(Transient)
	TObjectPtr<UBattleArenaTheme> LoadedArenaTheme;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> PreloadedThemeAssets;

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

	FBattleArenaPlacement CachedPlacement;
	bool bUsingArenaTheme = false;
	bool bAscensionMoodActive = false;
	float AscensionMoodAlpha = 0.0f;
	FLinearColor AscensionAccentColor = FLinearColor(0.35f, 0.72f, 1.0f, 1.0f);
	double MoodClockSeconds = 0.0;

	float BaseSunIntensity = 6.0f;
	float BaseSkyIntensity = 1.0f;
	float BaseBrazierIntensity = 4200.0f;
	FLinearColor BaseRuneColor = FLinearColor(0.28f, 0.56f, 0.95f, 1.0f);
	float BaseRuneEmissiveStrength = 1.4f;
	float AscendedSkyDimMultiplier = 0.38f;
	float AscendedRuneEmissiveBoost = 4.2f;
};
