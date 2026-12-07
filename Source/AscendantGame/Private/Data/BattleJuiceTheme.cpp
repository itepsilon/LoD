#include "Data/BattleJuiceTheme.h"
#include "Data/CombatantAnimSet.h"

USoundBase* FCombatantJuiceOverrides::ResolveAttackImpactSound() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(AttackImpactSoundOverride);
}

UNiagaraSystem* FCombatantJuiceOverrides::ResolveHitVfx() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(HitVfxOverride);
}

void FCombatantJuiceOverrides::Preload() const
{
	(void)ResolveAttackImpactSound();
	(void)ResolveHitVfx();
}

void UBattleJuiceTheme::SetSound(EBattleSoundCue InCue, USoundBase* InSound)
{
	if (InSound)
	{
		Sounds.Add(InCue, TSoftObjectPtr<USoundBase>(InSound));
	}
	else
	{
		Sounds.Remove(InCue);
	}
}

void UBattleJuiceTheme::SetMusicStems(USoundBase* InBase, USoundBase* InStrike, USoundBase* InAscended)
{
	MusicBase = TSoftObjectPtr<USoundBase>(InBase);
	MusicStrike = TSoftObjectPtr<USoundBase>(InStrike);
	MusicAscended = TSoftObjectPtr<USoundBase>(InAscended);
}

void UBattleJuiceTheme::SetEffect(EBattleVfxCue InCue, UNiagaraSystem* InEffect)
{
	if (InEffect)
	{
		Effects.Add(InCue, TSoftObjectPtr<UNiagaraSystem>(InEffect));
	}
	else
	{
		Effects.Remove(InCue);
	}
}

void UBattleJuiceTheme::SetDefaultAscendSequence(ULevelSequence* InSequence)
{
	DefaultAscendSequence = TSoftObjectPtr<ULevelSequence>(InSequence);
}

USoundBase* UBattleJuiceTheme::ResolveSound(EBattleSoundCue InCue) const
{
	const TSoftObjectPtr<USoundBase>* Found = Sounds.Find(InCue);
	return Found ? AscendantAnimData::ResolveSoftAssetQuietly(*Found) : nullptr;
}

USoundBase* UBattleJuiceTheme::ResolveMusicBase() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(MusicBase);
}

USoundBase* UBattleJuiceTheme::ResolveMusicStrike() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(MusicStrike);
}

USoundBase* UBattleJuiceTheme::ResolveMusicAscended() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(MusicAscended);
}

UNiagaraSystem* UBattleJuiceTheme::ResolveEffect(EBattleVfxCue InCue) const
{
	const TSoftObjectPtr<UNiagaraSystem>* Found = Effects.Find(InCue);
	return Found ? AscendantAnimData::ResolveSoftAssetQuietly(*Found) : nullptr;
}

ULevelSequence* UBattleJuiceTheme::ResolveDefaultAscendSequence() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(DefaultAscendSequence);
}

void UBattleJuiceTheme::PreloadAll() const
{
	for (const TPair<EBattleSoundCue, TSoftObjectPtr<USoundBase>>& Pair : Sounds)
	{
		(void)AscendantAnimData::ResolveSoftAssetQuietly(Pair.Value);
	}
	(void)ResolveMusicBase();
	(void)ResolveMusicStrike();
	(void)ResolveMusicAscended();
	for (const TPair<EBattleVfxCue, TSoftObjectPtr<UNiagaraSystem>>& Pair : Effects)
	{
		(void)AscendantAnimData::ResolveSoftAssetQuietly(Pair.Value);
	}
	(void)ResolveDefaultAscendSequence();
}
