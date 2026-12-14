#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "Engine/DataAsset.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "UObject/SoftObjectPtr.h"
#include "Data/BattleArenaTheme.h"
#include "Data/BattleJuiceTheme.h"
#include "Data/CombatantAnimSet.h"
#include "LevelSequence.h"
#include "BattleTypes.h"
#include "BattleDefinitions.generated.h"

#if WITH_EDITOR
class FDataValidationContext;
#endif

UENUM(BlueprintType)
enum class EGreyboxShape : uint8
{
	Humanoid,
	Brute,
	Wisp
};

UENUM(BlueprintType)
enum class EBattleElementType : uint8
{
	None,
	Ember,
	Gale,
	Stone,
	Astral,
	Eclipse
};

UENUM(BlueprintType)
enum class EBattleSpellTargetType : uint8
{
	SingleEnemy,
	AllEnemies,
	SingleAlly,
	AllAllies
};

UENUM(BlueprintType)
enum class EBattleStatusType : uint8
{
	None,
	Burn,
	Barrier,
	Sunder,
	Haste
};

ASCENDANTGAME_API EBattleElement BattleElementToCore(EBattleElementType InElement);
ASCENDANTGAME_API EBattleSpellTarget BattleSpellTargetToCore(EBattleSpellTargetType InTarget);
ASCENDANTGAME_API EBattleStatus BattleStatusToCore(EBattleStatusType InStatus);

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FBeatSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beat")
	double TargetTime = 0.8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beat")
	double PerfectWindow = 0.05;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beat")
	double GoodWindow = 0.12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beat")
	float DamageMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beat")
	int32 SpiritGain = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beat")
	EBattleAnimCue AnimCue = EBattleAnimCue::Idle;

	FBeatDefinition ToCore() const;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FDialZoneSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dial")
	float Start = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dial")
	float End = 0.3f;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FAscendedStrikeSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dial")
	double SweepPeriod = 1.2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dial")
	TArray<FDialZoneSpec> Zones;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dial")
	int32 MaxPresses = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dial")
	float MoveMultiplier = 0.8f;

	FAscendedStrikeDefinition ToCore() const;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FCombatantVisualSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	EGreyboxShape Shape = EGreyboxShape::Humanoid;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	FLinearColor Tint = FLinearColor(0.55f, 0.55f, 0.6f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	float Scale = 1.0f;

	/** Optional: data-driven skeletal rig and animation set. Takes precedence over legacy SkeletalMesh/IdleAnimation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	TSoftObjectPtr<UCombatantAnimSet> AnimSet;

	/** Optional: standalone skeletal mesh when AnimSet is unset. When both are unset, a primitive grey-box figure is built. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	TSoftObjectPtr<UAnimSequence> IdleAnimation;

	/** Optional: signature weapon mesh attached to WeaponSocketName on the skeletal mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	TSoftObjectPtr<UStaticMesh> WeaponMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	FName WeaponSocketName = TEXT("weapon_r");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	FTransform WeaponRelativeTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	FLinearColor WeaponTint = FLinearColor(0.78f, 0.80f, 0.85f);

	/** When true, runtime actors create per-slot MIDs from each skeletal mesh slot's authored material instead of tinting with M_Greybox. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	bool bUseAuthoredMeshMaterials = false;

	UCombatantAnimSet* ResolveAnimSet() const;
	USkeletalMesh* ResolveSkeletalMesh() const;
	UAnimSequence* ResolveIdleAnimation() const;
	UStaticMesh* ResolveWeaponMesh() const;
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UChainStrikeDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chain Strike")
	FName ChainId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chain Strike")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chain Strike")
	TArray<FBeatSpec> Beats;

	/** Id falls back to the asset name when ChainId is None. */
	FChainStrikeDefinition ToCore() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UBattleSpellDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell")
	FName SpellId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell")
	EBattleElementType Element = EBattleElementType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell")
	EBattleSpellTargetType Target = EBattleSpellTargetType::SingleEnemy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="0"))
	int32 MPCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="0"))
	float DamageMultiplier = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="0"))
	int32 HealAmount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell")
	EBattleStatusType InflictStatus = EBattleStatusType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="1"))
	int32 StatusTurns = 2;

	FName EffectiveId() const { return SpellId.IsNone() ? GetFName() : SpellId; }
	FBattleSpellSpec ToCore() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UCombatantDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity")
	FName CombatantId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats")
	int32 MaxHP = 300;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats")
	int32 Attack = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats")
	int32 Defense = 15;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats")
	int32 Speed = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats", meta=(ClampMin="0"))
	int32 MaxMP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Element")
	EBattleElementType Element = EBattleElementType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chain Strikes")
	TArray<TObjectPtr<UChainStrikeDefinition>> ChainStrikes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chain Strikes")
	int32 EquippedChainStrike = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ascension")
	FAscendedStrikeSpec AscendedStrike;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ascension")
	TArray<TObjectPtr<UBattleSpellDefinition>> Spells;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ascension")
	TSoftObjectPtr<ULevelSequence> AscendSequenceOverride;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	FCombatantVisualSpec Visual;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Juice")
	FCombatantJuiceOverrides JuiceOverrides;

	const UChainStrikeDefinition* GetEquippedChainStrike() const;

	UFUNCTION(BlueprintCallable, Category="Ascension")
	void SetAscendSequenceOverride(ULevelSequence* InSequence);

	ULevelSequence* ResolveAscendSequence() const;

	UFUNCTION(BlueprintCallable, Category="Visual")
	void SetVisualAnimSet(UCombatantAnimSet* InAnimSet);

	UFUNCTION(BlueprintCallable, Category="Visual")
	void SetVisualWeapon(
		UStaticMesh* InWeaponMesh,
		FName InSocketName,
		const FTransform& InRelativeTransform,
		const FLinearColor& InWeaponTint);

	UFUNCTION(BlueprintCallable, Category="Visual")
	void SetVisualUseAuthoredMeshMaterials(bool bInUseAuthored);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FBossPhaseSpecDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0.01", ClampMax="1.0"))
	float MaxHPPercentThreshold = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss")
	EBattleElementType Element = EBattleElementType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0"))
	float BasicWeight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0"))
	float StrongWeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0"))
	float BuffWeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0"))
	float JudgmentWeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0", ClampMax="1"))
	float CounterChance = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss")
	EBattleStatusType StrongAttackStatus = EBattleStatusType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0"))
	int32 BonusAttack = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0"))
	int32 BonusSpeed = 0;

	FBossPhaseSpec ToCore() const;
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UEnemyDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity")
	FName EnemyId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats")
	int32 MaxHP = 200;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats")
	int32 Attack = 30;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats")
	int32 Defense = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats")
	int32 Speed = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Element")
	EBattleElementType Element = EBattleElementType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI", meta=(ClampMin="0"))
	float BasicWeight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI", meta=(ClampMin="0"))
	float StrongWeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI", meta=(ClampMin="0"))
	float BuffWeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI", meta=(ClampMin="0", ClampMax="1"))
	float CounterChance = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI")
	EBattleStatusType StrongAttackStatus = EBattleStatusType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss")
	TArray<FBossPhaseSpecDef> BossPhases;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0.1"))
	float JudgmentDamageMultiplier = 1.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss", meta=(ClampMin="0"))
	int32 JudgmentCooldownTurns = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rewards")
	int32 XPReward = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	FCombatantVisualSpec Visual;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Juice")
	FCombatantJuiceOverrides JuiceOverrides;

	UFUNCTION(BlueprintCallable, Category="Boss")
	void ClearBossPhases();

	UFUNCTION(BlueprintCallable, Category="Boss")
	void AddBossPhase(
		float InMaxHPPercentThreshold,
		EBattleElementType InElement,
		float InBasicWeight,
		float InStrongWeight,
		float InBuffWeight,
		float InJudgmentWeight,
		float InCounterChance,
		EBattleStatusType InStrongAttackStatus,
		int32 InBonusAttack,
		int32 InBonusSpeed);

	UFUNCTION(BlueprintCallable, Category="Boss")
	void SetBossJudgment(float InDamageMultiplier, int32 InCooldownTurns);

	UFUNCTION(BlueprintCallable, Category="Visual")
	void SetVisualAnimSet(UCombatantAnimSet* InAnimSet);

	UFUNCTION(BlueprintCallable, Category="Visual")
	void SetVisualWeapon(
		UStaticMesh* InWeaponMesh,
		FName InSocketName,
		const FTransform& InRelativeTransform,
		const FLinearColor& InWeaponTint);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UBattleEncounterDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
	TArray<TObjectPtr<UCombatantDefinition>> Party;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
	TArray<TObjectPtr<UEnemyDefinition>> Enemies;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
	bool bRandomizeSeed = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter", meta=(EditCondition="!bRandomizeSeed"))
	int32 Seed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation")
	TSoftObjectPtr<UBattleJuiceTheme> JuiceTheme;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation")
	TSoftObjectPtr<UBattleArenaTheme> ArenaTheme;

	UFUNCTION(BlueprintCallable, Category="Presentation")
	void SetJuiceTheme(UBattleJuiceTheme* InTheme);

	UBattleJuiceTheme* ResolveJuiceTheme() const;

	UFUNCTION(BlueprintCallable, Category="Presentation")
	void SetArenaTheme(UBattleArenaTheme* InArenaTheme);

	UBattleArenaTheme* ResolveArenaTheme() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
