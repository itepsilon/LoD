#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Data/CombatantAnimSet.h"
#include "Field/FieldInteractable.h"
#include "Field/FieldSanctumLayout.h"
#include "FieldGuardianActor.generated.h"

class UAnimSequence;
class UBattleAnimInstance;
class UCombatantAnimSet;
class UCombatantDefinition;
class UEnemyDefinition;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Visible Milestone Guardian patrolling a Sanctum terrace, with sight/engage aggro,
 * ground alert ring, skeletal/greybox visuals, and persistent defeat state.
 */
UCLASS()
class ASCENDANTGAME_API AFieldGuardianActor : public AActor, public IFieldInteractable
{
	GENERATED_BODY()

public:
	AFieldGuardianActor();

	void InitializeGuardian(const FFieldGuardianSpec& InSpec, bool bInDefeated, bool bInUnlocked);
	void SetDefeatedState(bool bInDefeated);
	bool IsDefeated() const { return bDefeated; }

	void SetUnlockedState(bool bInUnlocked);
	bool IsUnlocked() const { return bUnlocked; }

	void SetPatrolPaused(bool bInPaused);

	void UpdateAlertAndPatrol(float DeltaSeconds, const FVector& HeroLocation, bool bCanAggro, bool& OutTriggeredEngage);

	FName GetGuardianId() const { return Spec.GuardianId; }
	int32 GetEncounterIndex() const { return Spec.EncounterIndex; }
	FText GetDisplayName() const { return DisplayName; }
	bool IsUsingSkeletalAnim() const { return bUsingSkeletalAnim; }
	USkeletalMesh* GetResolvedSkeletalMesh() const { return LoadedSkeletalMesh.Get(); }

	virtual FText GetInteractPrompt() const override;
	virtual bool CanInteract() const override;
	virtual FVector GetInteractLocation() const override;
	virtual void ExecuteInteract(AFieldPlayerController* InController) override;

protected:
	virtual void BeginPlay() override;

private:
	void BuildVisualGeometry();
	void UpdateAlertRingVisual();
	void UpdateLocomotionAnimation(float DeltaSeconds, bool bIsMoving);

	UPROPERTY(VisibleAnywhere, Category="Field|Guardian")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Field|Guardian")
	TObjectPtr<USceneComponent> VisualRoot;

	UPROPERTY(VisibleAnywhere, Category="Field|Guardian")
	TObjectPtr<USkeletalMeshComponent> SkeletalComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Guardian")
	TObjectPtr<UStaticMeshComponent> WeaponMeshComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Guardian")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category="Field|Guardian")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, Category="Field|Guardian")
	TObjectPtr<UStaticMeshComponent> AlertRingComp;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCylinderMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackSphereMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackConeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UEnemyDefinition> LoadedEnemyDef;

	UPROPERTY(Transient)
	TObjectPtr<UCombatantDefinition> LoadedCombatantDef;

	UPROPERTY(Transient)
	TObjectPtr<UCombatantAnimSet> LoadedAnimSet;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> LoadedSkeletalMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedWeaponMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedAlertRingMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> PreloadedClips;

	UPROPERTY(Transient)
	TObjectPtr<UBattleAnimInstance> ActiveAnimInstance;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BodyMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> WeaponMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AlertRingMID;

	FFieldGuardianSpec Spec;
	FText DisplayName;

	bool bVisualsBuilt = false;
	bool bUsingSkeletalAnim = false;
	bool bDefeated = false;
	bool bUnlocked = true;
	bool bPatrolPaused = false;
	bool bChasing = false;
	bool bPatrollingToEnd = true;

	EBattleAnimCue ActiveAnimCue = EBattleAnimCue::Idle;
	EBattleAnimCue PreviousAnimCue = EBattleAnimCue::Idle;
	float ActiveAnimTimeSeconds = 0.0f;
	float PreviousAnimTimeSeconds = 0.0f;
	float AnimBlendAlpha = 1.0f;
};
