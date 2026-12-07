#include "Data/BattleJuiceTheme.h"
#include "Data/BattleDefinitions.h"
#include "NiagaraSystem.h"
#include "Sound/SoundWave.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleJuiceThemeSpec, "Ascendant.Game.Data.JuiceTheme", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleJuiceThemeSpec)

void FBattleJuiceThemeSpec::Define()
{
	It(TEXT("returns nullptr without warnings when theme or override soft pointers are unset"), [this]()
	{
		UBattleJuiceTheme* Theme = NewObject<UBattleJuiceTheme>(GetTransientPackage());
		TestNotNull(TEXT("Theme created"), Theme);
		TestNull(TEXT("Unset sound resolves nullptr"), Theme->ResolveSound(EBattleSoundCue::StrikePerfect));
		TestNull(TEXT("Unset music base resolves nullptr"), Theme->ResolveMusicBase());
		TestNull(TEXT("Unset music strike resolves nullptr"), Theme->ResolveMusicStrike());
		TestNull(TEXT("Unset music ascended resolves nullptr"), Theme->ResolveMusicAscended());
		TestNull(TEXT("Unset effect resolves nullptr"), Theme->ResolveEffect(EBattleVfxCue::PerfectHit));
		Theme->PreloadAll();

		FCombatantJuiceOverrides Overrides;
		TestNull(TEXT("Unset attack sound override resolves nullptr"), Overrides.ResolveAttackImpactSound());
		TestNull(TEXT("Unset hit vfx override resolves nullptr"), Overrides.ResolveHitVfx());
	});

	It(TEXT("stores and resolves sound cues music stems vfx cues and encounter theme links"), [this]()
	{
		UBattleJuiceTheme* Theme = NewObject<UBattleJuiceTheme>(GetTransientPackage());
		USoundWave* PerfectWave = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_TestPerfect"));
		USoundWave* BaseStem = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_TestBase"));
		USoundWave* StrikeStem = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_TestStrike"));
		USoundWave* AscendedStem = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_TestAscended"));
		UNiagaraSystem* HitSystem = NewObject<UNiagaraSystem>(GetTransientPackage(), TEXT("NS_TestPerfectHit"));

		Theme->SetSound(EBattleSoundCue::StrikePerfect, PerfectWave);
		Theme->SetMusicStems(BaseStem, StrikeStem, AscendedStem);
		Theme->SetEffect(EBattleVfxCue::PerfectHit, HitSystem);

		TestEqual(TEXT("Perfect cue resolves"), Theme->ResolveSound(EBattleSoundCue::StrikePerfect), static_cast<USoundBase*>(PerfectWave));
		TestNull(TEXT("Other cue stays nullptr"), Theme->ResolveSound(EBattleSoundCue::StrikeMiss));
		TestEqual(TEXT("MusicBase resolves"), Theme->ResolveMusicBase(), static_cast<USoundBase*>(BaseStem));
		TestEqual(TEXT("MusicStrike resolves"), Theme->ResolveMusicStrike(), static_cast<USoundBase*>(StrikeStem));
		TestEqual(TEXT("MusicAscended resolves"), Theme->ResolveMusicAscended(), static_cast<USoundBase*>(AscendedStem));
		TestEqual(TEXT("PerfectHit VFX resolves"), Theme->ResolveEffect(EBattleVfxCue::PerfectHit), HitSystem);

		// Clearing a slot with nullptr removes it cleanly
		Theme->SetSound(EBattleSoundCue::StrikePerfect, nullptr);
		TestNull(TEXT("Cleared cue resolves nullptr"), Theme->ResolveSound(EBattleSoundCue::StrikePerfect));

		// Encounter and combatant override wiring
		UBattleEncounterDefinition* Encounter = AscendantTestFixtures::MakeTransientEncounter(1, 1, 7);
		TestNull(TEXT("Default encounter JuiceTheme is nullptr"), Encounter->ResolveJuiceTheme());
		Encounter->SetJuiceTheme(Theme);
		TestEqual(TEXT("Encounter resolves assigned JuiceTheme"), Encounter->ResolveJuiceTheme(), Theme);

		USoundWave* HeroOverrideWave = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_HeroImpact"));
		UNiagaraSystem* EnemyOverrideVfx = NewObject<UNiagaraSystem>(GetTransientPackage(), TEXT("NS_EnemySparks"));
		Encounter->Party[0]->JuiceOverrides.AttackImpactSoundOverride = HeroOverrideWave;
		Encounter->Enemies[0]->JuiceOverrides.HitVfxOverride = EnemyOverrideVfx;

		TestEqual(
			TEXT("Hero attack sound override resolves"),
			Encounter->Party[0]->JuiceOverrides.ResolveAttackImpactSound(),
			static_cast<USoundBase*>(HeroOverrideWave));
		TestEqual(
			TEXT("Enemy hit VFX override resolves"),
			Encounter->Enemies[0]->JuiceOverrides.ResolveHitVfx(),
			EnemyOverrideVfx);
	});
}

#endif
