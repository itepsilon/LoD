#include "Data/BattleDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "Data/BattleSetupBuilder.h"
#include "NiagaraSystem.h"
#include "Sound/SoundWave.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "UObject/UObjectGlobals.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleContentSpec, "Ascendant.Game.Content", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleContentSpec)

void FBattleContentSpec::Define()
{
	It(TEXT("loads the prologue encounter with three heroes and three enemies"), [this]()
	{
		const UBattleEncounterDefinition* Encounter = LoadObject<UBattleEncounterDefinition>(
			nullptr,
			TEXT("/Game/Battle/Encounters/DA_Encounter_Prologue.DA_Encounter_Prologue"));
		if (!TestNotNull(TEXT("DA_Encounter_Prologue loaded"), Encounter))
		{
			return;
		}
		TestTrue(TEXT("encounter randomizes seed by default"), Encounter->bRandomizeSeed);
		TestEqual(TEXT("three party heroes"), Encounter->Party.Num(), 3);
		TestEqual(TEXT("three enemies"), Encounter->Enemies.Num(), 3);

		for (int32 HeroIndex = 0; HeroIndex < Encounter->Party.Num(); ++HeroIndex)
		{
			const UCombatantDefinition* Hero = Encounter->Party[HeroIndex];
			if (!TestNotNull(FString::Printf(TEXT("Hero %d valid"), HeroIndex), Hero))
			{
				continue;
			}
			TestFalse(FString::Printf(TEXT("Hero %d DisplayName non-empty"), HeroIndex), Hero->DisplayName.IsEmpty());
			TestTrue(
				FString::Printf(TEXT("Hero %d has two or three chain strikes"), HeroIndex),
				Hero->ChainStrikes.Num() >= 2 && Hero->ChainStrikes.Num() <= 3);
			TestNotNull(FString::Printf(TEXT("Hero %d equipped chain valid"), HeroIndex), Hero->GetEquippedChainStrike());

			for (int32 ChainIndex = 0; ChainIndex < Hero->ChainStrikes.Num(); ++ChainIndex)
			{
				const UChainStrikeDefinition* Chain = Hero->ChainStrikes[ChainIndex];
				if (!TestNotNull(FString::Printf(TEXT("Hero %d Chain %d valid"), HeroIndex, ChainIndex), Chain))
				{
					continue;
				}
				TestFalse(
					FString::Printf(TEXT("Hero %d Chain %d DisplayName non-empty"), HeroIndex, ChainIndex),
					Chain->DisplayName.IsEmpty());
			}
		}

		int32 CounterEnemyCount = 0;
		for (int32 EnemyIndex = 0; EnemyIndex < Encounter->Enemies.Num(); ++EnemyIndex)
		{
			const UEnemyDefinition* Enemy = Encounter->Enemies[EnemyIndex];
			if (!TestNotNull(FString::Printf(TEXT("Enemy %d valid"), EnemyIndex), Enemy))
			{
				continue;
			}
			TestFalse(FString::Printf(TEXT("Enemy %d DisplayName non-empty"), EnemyIndex), Enemy->DisplayName.IsEmpty());
			if (FMath::IsNearlyEqual(Enemy->CounterChance, 0.25f, 1e-4f))
			{
				++CounterEnemyCount;
			}
			else
			{
				TestTrue(
					FString::Printf(TEXT("Enemy %d non-counter has zero CounterChance"), EnemyIndex),
					FMath::IsNearlyEqual(Enemy->CounterChance, 0.0f, 1e-4f));
			}
		}
		TestEqual(TEXT("exactly one enemy has quarter CounterChance"), CounterEnemyCount, 1);
	});

	It(TEXT("builds valid setups under default settings and Timing Assist"), [this]()
	{
		const UBattleEncounterDefinition* Encounter = LoadObject<UBattleEncounterDefinition>(
			nullptr,
			TEXT("/Game/Battle/Encounters/DA_Encounter_Prologue.DA_Encounter_Prologue"));
		if (!TestNotNull(TEXT("DA_Encounter_Prologue loaded"), Encounter))
		{
			return;
		}

		FBattleSettings DefaultSettings;
		DefaultSettings.Seed = 7;
		DefaultSettings.bTimingAssist = false;

		FBattleSetup DefaultSetup;
		TArray<FString> Errors;
		TestTrue(TEXT("default build ok"), FBattleSetupBuilder::Build(*Encounter, DefaultSettings, DefaultSetup, Errors));
		TestEqual(TEXT("default build zero errors"), Errors.Num(), 0);

		FBattleSettings AssistSettings = DefaultSettings;
		AssistSettings.bTimingAssist = true;

		FBattleSetup AssistSetup;
		TestTrue(TEXT("timing assist build ok"), FBattleSetupBuilder::Build(*Encounter, AssistSettings, AssistSetup, Errors));
		TestEqual(TEXT("timing assist build zero errors"), Errors.Num(), 0);
	});

	It(TEXT("includes greybox material and battle arena map packages"), [this]()
	{
		TestTrue(TEXT("M_Greybox exists"), FPackageName::DoesPackageExist(TEXT("/Game/Greybox/M_Greybox")));
		TestTrue(TEXT("L_BattleArena exists"), FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_BattleArena")));
	});

	It(TEXT("loads DA_Juice_Default with all sound cues looping music stems and Niagara effects wired to Prologue"), [this]()
	{
		const UBattleEncounterDefinition* Encounter = LoadObject<UBattleEncounterDefinition>(
			nullptr,
			TEXT("/Game/Battle/Encounters/DA_Encounter_Prologue.DA_Encounter_Prologue"));
		const UBattleJuiceTheme* Theme = LoadObject<UBattleJuiceTheme>(
			nullptr,
			TEXT("/Game/Battle/Juice/DA_Juice_Default.DA_Juice_Default"));
		if (!TestNotNull(TEXT("DA_Encounter_Prologue loaded"), Encounter)
			|| !TestNotNull(TEXT("DA_Juice_Default loaded"), Theme))
		{
			return;
		}

		TestEqual(TEXT("Prologue encounter links DA_Juice_Default"), Encounter->ResolveJuiceTheme(), const_cast<UBattleJuiceTheme*>(Theme));

		const EBattleSoundCue AllSoundCues[] = {
			EBattleSoundCue::BattleStart,
			EBattleSoundCue::TurnReady,
			EBattleSoundCue::BeatAnticipation,
			EBattleSoundCue::CounterWarning,
			EBattleSoundCue::StrikePerfect,
			EBattleSoundCue::StrikeGood,
			EBattleSoundCue::StrikeMiss,
			EBattleSoundCue::CounterAttack,
			EBattleSoundCue::ChainComplete,
			EBattleSoundCue::DialZoneEnter,
			EBattleSoundCue::DialHit,
			EBattleSoundCue::DialMiss,
			EBattleSoundCue::EnemyAttack,
			EBattleSoundCue::EnemyHeavyAttack,
			EBattleSoundCue::EnemyBuff,
			EBattleSoundCue::DamageLight,
			EBattleSoundCue::DamageHeavy,
			EBattleSoundCue::Defend,
			EBattleSoundCue::Heal,
			EBattleSoundCue::AscendTransform,
			EBattleSoundCue::AscensionEnd,
			EBattleSoundCue::MasteryUp,
			EBattleSoundCue::CombatantDefeated,
			EBattleSoundCue::VictoryStinger,
			EBattleSoundCue::DefeatStinger,
			EBattleSoundCue::MenuNavigate,
			EBattleSoundCue::MenuConfirm,
			EBattleSoundCue::MenuBack,
			EBattleSoundCue::CalibrationPulse
		};
		for (EBattleSoundCue Cue : AllSoundCues)
		{
			TestNotNull(
				FString::Printf(TEXT("Sound cue %d resolved"), static_cast<int32>(Cue)),
				Theme->ResolveSound(Cue));
		}

		const USoundWave* BaseWave = Cast<USoundWave>(Theme->ResolveMusicBase());
		const USoundWave* StrikeWave = Cast<USoundWave>(Theme->ResolveMusicStrike());
		const USoundWave* AscendedWave = Cast<USoundWave>(Theme->ResolveMusicAscended());
		if (TestNotNull(TEXT("MusicBase USoundWave valid"), BaseWave)
			&& TestNotNull(TEXT("MusicStrike USoundWave valid"), StrikeWave)
			&& TestNotNull(TEXT("MusicAscended USoundWave valid"), AscendedWave))
		{
			TestTrue(TEXT("MusicBase bLooping"), BaseWave->bLooping != 0);
			TestTrue(TEXT("MusicStrike bLooping"), StrikeWave->bLooping != 0);
			TestTrue(TEXT("MusicAscended bLooping"), AscendedWave->bLooping != 0);
			TestTrue(TEXT("MusicBase PlayWhenSilent"), BaseWave->VirtualizationMode == EVirtualizationMode::PlayWhenSilent);
			TestTrue(TEXT("MusicStrike PlayWhenSilent"), StrikeWave->VirtualizationMode == EVirtualizationMode::PlayWhenSilent);
			TestTrue(TEXT("MusicAscended PlayWhenSilent"), AscendedWave->VirtualizationMode == EVirtualizationMode::PlayWhenSilent);
			TestNearlyEqual(TEXT("MusicBase 16s duration"), BaseWave->Duration, 16.0f, 0.05f);
			TestNearlyEqual(TEXT("MusicStrike 16s duration"), StrikeWave->Duration, 16.0f, 0.05f);
			TestNearlyEqual(TEXT("MusicAscended 16s duration"), AscendedWave->Duration, 16.0f, 0.05f);
		}

		const EBattleVfxCue AllVfxCues[] = {
			EBattleVfxCue::PerfectHit,
			EBattleVfxCue::GoodHit,
			EBattleVfxCue::CounterFlash,
			EBattleVfxCue::EnemyHit,
			EBattleVfxCue::HeavyHit,
			EBattleVfxCue::HealShimmer,
			EBattleVfxCue::AscendExplosion,
			EBattleVfxCue::DefeatBurst,
			EBattleVfxCue::AscensionAura,
			EBattleVfxCue::EnemyBuffAura,
			EBattleVfxCue::DefendAura
		};
		for (EBattleVfxCue Cue : AllVfxCues)
		{
			TestNotNull(
				FString::Printf(TEXT("VFX cue %d resolved"), static_cast<int32>(Cue)),
				Theme->ResolveEffect(Cue));
		}
	});
}

#endif
