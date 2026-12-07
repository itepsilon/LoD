#include "Data/BattleJuiceTheme.h"

namespace
{
	template <typename TAsset>
	TAsset* ResolveSoftAssetQuietly(const TSoftObjectPtr<TAsset>& SoftPtr)
	{
		if (SoftPtr.IsNull())
		{
			return nullptr;
		}
		if (TAsset* Existing = SoftPtr.Get())
		{
			return Existing;
		}
		return SoftPtr.LoadSynchronous();
	}
}

USoundBase* FCombatantJuiceOverrides::ResolveAttackImpactSound() const
{
	return ResolveSoftAssetQuietly(AttackImpactSoundOverride);
}

UNiagaraSystem* FCombatantJuiceOverrides::ResolveHitVfx() const
{
	return ResolveSoftAssetQuietly(HitVfxOverride);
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

USoundBase* UBattleJuiceTheme::ResolveSound(EBattleSoundCue InCue) const
{
	const TSoftObjectPtr<USoundBase>* Found = Sounds.Find(InCue);
	return Found ? ResolveSoftAssetQuietly(*Found) : nullptr;
}

USoundBase* UBattleJuiceTheme::ResolveMusicBase() const
{
	return ResolveSoftAssetQuietly(MusicBase);
}

USoundBase* UBattleJuiceTheme::ResolveMusicStrike() const
{
	return ResolveSoftAssetQuietly(MusicStrike);
}

USoundBase* UBattleJuiceTheme::ResolveMusicAscended() const
{
	return ResolveSoftAssetQuietly(MusicAscended);
}

UNiagaraSystem* UBattleJuiceTheme::ResolveEffect(EBattleVfxCue InCue) const
{
	const TSoftObjectPtr<UNiagaraSystem>* Found = Effects.Find(InCue);
	return Found ? ResolveSoftAssetQuietly(*Found) : nullptr;
}

void UBattleJuiceTheme::PreloadAll() const
{
	for (const TPair<EBattleSoundCue, TSoftObjectPtr<USoundBase>>& Pair : Sounds)
	{
		(void)ResolveSoftAssetQuietly(Pair.Value);
	}
	(void)ResolveMusicBase();
	(void)ResolveMusicStrike();
	(void)ResolveMusicAscended();
	for (const TPair<EBattleVfxCue, TSoftObjectPtr<UNiagaraSystem>>& Pair : Effects)
	{
		(void)ResolveSoftAssetQuietly(Pair.Value);
	}
}
