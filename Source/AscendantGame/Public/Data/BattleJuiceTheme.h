#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "LevelSequence.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "UObject/SoftObjectPtr.h"
#include "BattleJuiceTheme.generated.h"

UENUM(BlueprintType)
enum class EBattleSoundCue : uint8
{
	// Combat cues
	BattleStart,
	TurnReady,
	BeatAnticipation,
	CounterWarning,
	StrikePerfect,
	StrikeGood,
	StrikeMiss,
	CounterAttack,
	ChainComplete,
	DialZoneEnter,
	DialHit,
	DialMiss,
	EnemyAttack,
	EnemyHeavyAttack,
	EnemyBuff,
	DamageLight,
	DamageHeavy,
	Defend,
	Heal,
	AscendTransform,
	AscensionEnd,
	MasteryUp,
	CombatantDefeated,
	VictoryStinger,
	DefeatStinger,

	// UI & calibration cues
	MenuNavigate,
	MenuConfirm,
	MenuBack,
	CalibrationPulse
};

UENUM(BlueprintType)
enum class EBattleVfxCue : uint8
{
	// One-shot world-space bursts
	PerfectHit,
	GoodHit,
	CounterFlash,
	EnemyHit,
	HeavyHit,
	HealShimmer,
	AscendExplosion,
	DefeatBurst,

	// Persistent combatant aura loops
	AscensionAura,
	EnemyBuffAura,
	DefendAura
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FCombatantJuiceOverrides
{
	GENERATED_BODY()

	/** Optional impact sound played when this combatant lands an attack; falls back to UBattleJuiceTheme when unset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Juice")
	TSoftObjectPtr<USoundBase> AttackImpactSoundOverride;

	/** Optional hit burst spawned on this combatant when struck; falls back to UBattleJuiceTheme when unset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Juice")
	TSoftObjectPtr<UNiagaraSystem> HitVfxOverride;

	USoundBase* ResolveAttackImpactSound() const;
	UNiagaraSystem* ResolveHitVfx() const;
	void Preload() const;
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UBattleJuiceTheme : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Audio")
	TMap<EBattleSoundCue, TSoftObjectPtr<USoundBase>> Sounds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
	TSoftObjectPtr<USoundBase> MusicBase;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
	TSoftObjectPtr<USoundBase> MusicStrike;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
	TSoftObjectPtr<USoundBase> MusicAscended;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX")
	TMap<EBattleVfxCue, TSoftObjectPtr<UNiagaraSystem>> Effects;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cinematics")
	TSoftObjectPtr<ULevelSequence> DefaultAscendSequence;

	UFUNCTION(BlueprintCallable, Category="Juice")
	void SetSound(EBattleSoundCue InCue, USoundBase* InSound);

	UFUNCTION(BlueprintCallable, Category="Juice")
	void SetMusicStems(USoundBase* InBase, USoundBase* InStrike, USoundBase* InAscended);

	UFUNCTION(BlueprintCallable, Category="Juice")
	void SetEffect(EBattleVfxCue InCue, UNiagaraSystem* InEffect);

	UFUNCTION(BlueprintCallable, Category="Juice")
	void SetDefaultAscendSequence(ULevelSequence* InSequence);

	USoundBase* ResolveSound(EBattleSoundCue InCue) const;
	USoundBase* ResolveMusicBase() const;
	USoundBase* ResolveMusicStrike() const;
	USoundBase* ResolveMusicAscended() const;
	UNiagaraSystem* ResolveEffect(EBattleVfxCue InCue) const;
	ULevelSequence* ResolveDefaultAscendSequence() const;

	/** Warms all non-null soft references into memory at battle startup so strike cues never stall on I/O. */
	void PreloadAll() const;
};
