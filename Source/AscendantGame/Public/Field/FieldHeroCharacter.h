#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Data/CombatantAnimSet.h"
#include "Field/FieldThreatModel.h"
#include "FieldHeroCharacter.generated.h"

class UAnimSequence;
class UBattleAnimInstance;
class UCameraComponent;
class UCombatantAnimSet;
class UCombatantDefinition;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USkeletalMesh;
class USpringArmComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * 3D exploration protagonist (Dart) with third-person spring-arm camera, sprint/freeze controls,
 * skeletal locomotion crossfade (Idle <-> RunForward), overhead Threat Sigil, and battle transition zoom.
 */
UCLASS()
class ASCENDANTGAME_API AFieldHeroCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFieldHeroCharacter();

	void SetSprinting(bool bInSprinting);
	void SetMovementFrozen(bool bInFrozen);
	bool IsMovementFrozen() const { return bMovementFrozen; }

	void SetThreatVisual(EFieldThreatTier InTier, float InNormalizedThreat);
	EFieldThreatTier GetThreatVisualTier() const { return ThreatVisualTier; }

	void SetWeaponTint(const FLinearColor& InTint);
	FLinearColor GetCurrentWeaponTint() const { return CurrentWeaponTint; }

	void SetBattleTransitionAlpha(float InAlpha);

	bool IsUsingSkeletalAnim() const { return bUsingSkeletalAnim; }
	bool IsUsingAuthoredMeshMaterials() const { return bUseAuthoredMeshMaterials; }
	int32 GetCharacterMaterialCount() const { return CharacterMaterials.Num(); }
	USkeletalMesh* GetResolvedSkeletalMesh() const { return LoadedSkeletalMesh.Get(); }
	EBattleAnimCue GetActiveAnimCue() const { return ActiveAnimCue; }
	FName GetAttachedWeaponSocketName() const;
	static constexpr float FieldIdleFidgetDelaySeconds = 5.5f;

	UAnimSequence* GetActiveFieldSequence() const { return ActiveFieldSequence.Get(); }
	bool IsPlayingFieldIdleFidget() const { return bPlayingFieldIdleFidget; }
#if WITH_DEV_AUTOMATION_TESTS
	void SetAnimSetForTesting(UCombatantAnimSet* InAnimSet);
#endif
	USpringArmComponent* GetSpringArm() const { return SpringArm.Get(); }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void InitializeHeroVisuals();
	void UpdateMovementSpeed();
	void UpdateThreatSigilVisual(float DeltaSeconds);
	void UpdateSkeletalLocomotion(float DeltaSeconds);
	void ResetFieldIdleFidgetState();
	UAnimSequence* ResolveStationaryFieldSequence(float InSafeDeltaSeconds);

	static constexpr float WalkSpeed = 420.0f;
	static constexpr float SprintSpeed = 660.0f;
	static constexpr float RunSpeedThreshold = 35.0f;
	static constexpr float WalkToRunSpeedThreshold = 260.0f;
	static constexpr float DefaultArmLength = 420.0f;
	static constexpr float TransitionArmLength = 230.0f;
	static constexpr float DefaultFOV = 90.0f;
	static constexpr float TransitionFOV = 72.0f;
	static constexpr float TransitionRollDegrees = 8.0f;

	UPROPERTY(VisibleAnywhere, Category="Field|Camera")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, Category="Field|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, Category="Field|Visual")
	TObjectPtr<UStaticMeshComponent> WeaponMeshComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Visual")
	TObjectPtr<UStaticMeshComponent> ThreatSigilComp;

	UPROPERTY(VisibleAnywhere, Category="Field|Visual")
	TObjectPtr<UStaticMeshComponent> FallbackBodyMesh;

	UPROPERTY(VisibleAnywhere, Category="Field|Visual")
	TObjectPtr<UStaticMeshComponent> FallbackHeadMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCylinderMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackSphereMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackConeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UCombatantDefinition> LoadedHeroDef;

	UPROPERTY(Transient)
	TObjectPtr<UCombatantAnimSet> LoadedAnimSet;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> LoadedSkeletalMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedWeaponMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedThreatSigilMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> PreloadedClips;

	UPROPERTY(Transient)
	TObjectPtr<UBattleAnimInstance> ActiveAnimInstance;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> CharacterMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> WeaponMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ThreatSigilMID;

	bool bVisualsInitialized = false;
	bool bUsingSkeletalAnim = false;
	bool bUseAuthoredMeshMaterials = false;
	bool bUsingFallbackSigil = true;
	bool bSprinting = false;
	bool bMovementFrozen = false;

	EFieldThreatTier ThreatVisualTier = EFieldThreatTier::Safe;
	float NormalizedThreat = 0.0f;
	float BattleTransitionAlpha = 0.0f;
	double SigilClockSeconds = 0.0;

	EBattleAnimCue ActiveAnimCue = EBattleAnimCue::Idle;
	EBattleAnimCue PreviousAnimCue = EBattleAnimCue::Idle;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> ActiveFieldSequence;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> PreviousFieldSequence;
	float ActiveAnimTimeSeconds = 0.0f;
	float PreviousAnimTimeSeconds = 0.0f;
	float AnimBlendAlpha = 1.0f;
	float FieldIdleWaitSeconds = 0.0f;
	bool bPlayingFieldIdleFidget = false;
	FLinearColor CurrentWeaponTint = FLinearColor(0.86f, 0.88f, 0.94f, 1.0f);
};
