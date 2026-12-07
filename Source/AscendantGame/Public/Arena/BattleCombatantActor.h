#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Animation/BattleAnimPlanner.h"
#include "BattleTypes.h"
#include "Data/BattleDefinitions.h"
#include "BattleCombatantActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class USkeletalMesh;
class UAnimSequence;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;
class UBattleAnimInstance;
class UCombatantAnimSet;
class FBattleFlow;

UENUM()
enum class EBattleVisualCue : uint8
{
	Attack,
	Hit,
	Defend,
	Ascend,
	AscensionEnd,
	Defeat,
	Victory
};

UCLASS()
class ASCENDANTGAME_API ABattleCombatantActor : public AActor
{
	GENERATED_BODY()

public:
	ABattleCombatantActor();

	void InitializeCombatant(int32 InCombatantIndex, EBattleSide InSide, const FCombatantVisualSpec& Visual, const FTransform& InHome);
	int32 GetCombatantIndex() const;
	EBattleSide GetSide() const;

	FVector GetFocusLocation() const;
	FVector GetHomeLocation() const;

	void MoveTo(const FVector& Location, float Duration);
	void ReturnHome(float Duration);
	void PlayLunge(const FVector& TowardLocation, float Duration = 0.35f);
	void PlayStrikeJab();
	void PlayHitReaction(bool bHeavy);
	void SetDefending(bool bDefending);
	void SetAscended(bool bAscended);
	void PlayDefeat();
	void PlayRevive();
	void PlayVictory();
	bool IsDefeatedVisual() const { return bDefeated; }
	void ApplyHitStop(float RealSeconds);
	void NotifyChainStrikeBegan(const FChainStrikeDefinition& InChainDef);
	void NotifyAscendedStrikeBegan(int32 InMaxPresses);
	void SyncStrikeAnimation(const FBattleFlow& InFlow, double InNowSeconds);
	void NotifyBeatJudged(int32 InBeatIndex, EBeatResult InResult, double InDisplayTime);
	void NotifyDialJudged(int32 InPressIndex, bool bInHit);
	void NotifyEnemyAttack(bool bInHeavy, const FVector& InTowardLocation, float InDuration = 0.35f);
	void NotifyCounterRetaliation(const FVector& InTowardLocation, float InDuration = 0.35f);
	void NotifyEnemyBuff();

	bool IsUsingAnimSet() const { return bUsingAnimSet; }
	bool IsUsingAuthoredMeshMaterials() const { return bUseAuthoredMeshMaterials; }
	int32 GetBodyMaterialSlotCount() const { return DynamicMaterials.Num(); }
	UBattleAnimInstance* GetBattleAnimInstance() const { return ActiveAnimInstance.Get(); }
	UStaticMeshComponent* GetWeaponMeshComponent() const { return WeaponMeshComp.Get(); }
	const FBattleAnimPoseSample& GetCurrentAnimSample() const { return AnimPlanner.GetCurrentSample(); }
	int32 GetPreloadedClipCount() const { return PreloadedClips.Num(); }
	bool IsShieldMeshVisible() const;

	FLinearColor GetBaseTint() const { return BaseTint; }
	FLinearColor GetWeaponTint() const { return WeaponTint; }
	void SetPhaseTintOverride(const FLinearColor& InBodyTint, const FLinearColor& InWeaponTint);
	void SetAuraEffect(EBattleVfxCue InAuraCue, UNiagaraSystem* InSystem, const FLinearColor& InTint);
	void ClearAuraEffect(EBattleVfxCue InAuraCue);
	void ClearAllAuraEffects();
	bool HasLogicalAura(EBattleVfxCue InAuraCue) const;

	UFUNCTION(BlueprintImplementableEvent, Category="Battle")
	void BP_OnVisualCue(EBattleVisualCue Cue);

protected:
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BuildVisualGeometry(const FCombatantVisualSpec& Visual);
	void RefreshMaterialParameters();
	void TriggerCue(EBattleVisualCue Cue);
	void PushCurrentAnimPose();
	void ClearLoadedVisualAssets();

	UPROPERTY(VisibleAnywhere, Category="Visual")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Visual")
	TObjectPtr<USceneComponent> VisualRoot;

	UPROPERTY(VisibleAnywhere, Category="Visual")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category="Visual")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, Category="Visual")
	TObjectPtr<UStaticMeshComponent> ShieldMesh;

	UPROPERTY(VisibleAnywhere, Category="Visual")
	TObjectPtr<UStaticMeshComponent> BurstMesh;

	UPROPERTY(VisibleAnywhere, Category="Visual")
	TObjectPtr<USkeletalMeshComponent> SkeletalComp;

	UPROPERTY(VisibleAnywhere, Category="Visual")
	TObjectPtr<UStaticMeshComponent> WeaponMeshComp;

	UPROPERTY(Transient)
	TObjectPtr<UCombatantAnimSet> LoadedAnimSet;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> LoadedSkeletalMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedWeaponMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> PreloadedClips;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> WeaponMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UBattleAnimInstance> ActiveAnimInstance;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> ConeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BurstMaterial;

	int32 CombatantIndex = INDEX_NONE;
	EBattleSide Side = EBattleSide::Party;
	FTransform HomeTransform = FTransform::Identity;
	FLinearColor BaseTint = FLinearColor(0.55f, 0.55f, 0.6f);
	float BaseScale = 1.0f;
	float FocusHeight = 135.0f;

	// Slide motion (MoveTo / ReturnHome)
	bool bMoving = false;
	FVector MoveStart = FVector::ZeroVector;
	FVector MoveTarget = FVector::ZeroVector;
	float MoveElapsed = 0.0f;
	float MoveDuration = 0.0f;

	// Lunge motion (enemy attacks)
	bool bLunging = false;
	FVector LungeOffsetWorld = FVector::ZeroVector;
	float LungeElapsed = 0.0f;
	float LungeDuration = 0.35f;

	// Strike jab (per beat/dial hit)
	bool bJabbing = false;
	float JabElapsed = 0.0f;
	static constexpr float JabDuration = 0.14f;

	// Hit flinch + flash
	bool bFlinching = false;
	float FlinchElapsed = 0.0f;
	float FlinchDuration = 0.25f;
	float FlinchMagnitude = 18.0f;
	float HitFlashRemaining = 0.0f;

	// Persistent/state poses
	bool bIsDefending = false;
	bool bIsAscended = false;
	bool bDefeated = false;
	float DefeatElapsed = 0.0f;
	static constexpr float DefeatDuration = 0.65f;
	bool bCelebrating = false;
	float VictoryElapsed = 0.0f;

	// Ascension one-shot burst sphere
	bool bBurstActive = false;
	float BurstElapsed = 0.0f;
	static constexpr float BurstDuration = 0.45f;

	// Undilated hit-stop timer
	float HitStopRemaining = 0.0f;

	UPROPERTY(Transient)
	TMap<EBattleVfxCue, TObjectPtr<UNiagaraComponent>> ActiveAuraComponents;

	TSet<EBattleVfxCue> LogicalActiveAuras;
	FBattleAnimPlanner AnimPlanner;
	FLinearColor WeaponTint = FLinearColor(0.78f, 0.80f, 0.85f);
	bool bUsingAnimSet = false;
	bool bUseAuthoredMeshMaterials = false;
};
