#include "Data/BattleDefinitions.h"
#include "Data/BattleArenaTheme.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "Data/BattleSetupBuilder.h"
#include "Data/CombatantAnimSet.h"
#include "BattleProgression.h"
#include "Cinematics/BattleSequenceSeedLibrary.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/AscendantBattleGameMode.h"
#include "Game/AscendantFieldGameMode.h"
#include "GameFramework/WorldSettings.h"
#include "PhysicsEngine/BodySetup.h"
#include "LevelSequence.h"
#include "Materials/MaterialInterface.h"
#include "MovieScene.h"
#include "NiagaraSystem.h"
#include "Sound/SoundWave.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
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

	It(TEXT("loads skeletal rigs animation sets and signature weapons wired to Prologue combatants"), [this]()
	{
		const UBattleEncounterDefinition* Encounter = LoadObject<UBattleEncounterDefinition>(
			nullptr,
			TEXT("/Game/Battle/Encounters/DA_Encounter_Prologue.DA_Encounter_Prologue"));
		const UCombatantAnimSet* HumanoidSet = LoadObject<UCombatantAnimSet>(
			nullptr,
			TEXT("/Game/Battle/AnimSets/DA_AnimSet_Humanoid.DA_AnimSet_Humanoid"));
		const UCombatantAnimSet* BruteSet = LoadObject<UCombatantAnimSet>(
			nullptr,
			TEXT("/Game/Battle/AnimSets/DA_AnimSet_Brute.DA_AnimSet_Brute"));
		const UCombatantAnimSet* WispSet = LoadObject<UCombatantAnimSet>(
			nullptr,
			TEXT("/Game/Battle/AnimSets/DA_AnimSet_Wisp.DA_AnimSet_Wisp"));

		if (!TestNotNull(TEXT("DA_Encounter_Prologue loaded"), Encounter)
			|| !TestNotNull(TEXT("DA_AnimSet_Humanoid loaded"), HumanoidSet)
			|| !TestNotNull(TEXT("DA_AnimSet_Brute loaded"), BruteSet)
			|| !TestNotNull(TEXT("DA_AnimSet_Wisp loaded"), WispSet))
		{
			return;
		}

		USkeletalMesh* HumanoidMesh = HumanoidSet->ResolveSkeletalMesh();
		USkeletalMesh* BruteMesh = BruteSet->ResolveSkeletalMesh();
		USkeletalMesh* WispMesh = WispSet->ResolveSkeletalMesh();
		if (TestNotNull(TEXT("SKM_Humanoid resolved"), HumanoidMesh)
			&& TestNotNull(TEXT("SKM_Brute resolved"), BruteMesh)
			&& TestNotNull(TEXT("SKM_Wisp resolved"), WispMesh))
		{
			TestTrue(TEXT("SKM_Humanoid has at least 21 bones"), HumanoidMesh->GetRefSkeleton().GetNum() >= 21);
			TestTrue(TEXT("SKM_Humanoid contains weapon_r bone"), HumanoidMesh->GetRefSkeleton().FindBoneIndex(TEXT("weapon_r")) != INDEX_NONE);
			TestTrue(TEXT("SKM_Brute has at least 21 bones"), BruteMesh->GetRefSkeleton().GetNum() >= 21);
			TestTrue(TEXT("SKM_Wisp has at least 21 bones"), WispMesh->GetRefSkeleton().GetNum() >= 21);
		}

		const EBattleAnimCue AllHumanoidCues[] = {
			EBattleAnimCue::Idle,
			EBattleAnimCue::AscendedIdle,
			EBattleAnimCue::RunForward,
			EBattleAnimCue::ReturnHome,
			EBattleAnimCue::SlashA,
			EBattleAnimCue::SlashB,
			EBattleAnimCue::StrikeFinisher,
			EBattleAnimCue::DialSlash,
			EBattleAnimCue::WhiffRecoil,
			EBattleAnimCue::EnemyAttack,
			EBattleAnimCue::EnemyHeavyAttack,
			EBattleAnimCue::CounterAttack,
			EBattleAnimCue::EnemyBuff,
			EBattleAnimCue::HitLight,
			EBattleAnimCue::HitHeavy,
			EBattleAnimCue::DefendLoop,
			EBattleAnimCue::AscendTransform,
			EBattleAnimCue::VictoryLoop,
			EBattleAnimCue::DefeatCollapse
		};
		for (EBattleAnimCue Cue : AllHumanoidCues)
		{
			UAnimSequence* Clip = HumanoidSet->ResolveClip(Cue);
			if (TestNotNull(FString::Printf(TEXT("Humanoid cue %d resolved"), static_cast<int32>(Cue)), Clip))
			{
				TestTrue(FString::Printf(TEXT("Humanoid cue %d duration positive"), static_cast<int32>(Cue)), Clip->GetPlayLength() > 0.1f);
				if (HumanoidMesh && Clip->GetSkeleton())
				{
					TestTrue(
						FString::Printf(TEXT("Humanoid cue %d compatible with SKM_Humanoid"), static_cast<int32>(Cue)),
						Clip->GetSkeleton()->IsCompatibleMesh(HumanoidMesh));
				}
			}
		}

		const EBattleAnimCue BruteCues[] = {
			EBattleAnimCue::Idle,
			EBattleAnimCue::RunForward,
			EBattleAnimCue::ReturnHome,
			EBattleAnimCue::EnemyAttack,
			EBattleAnimCue::EnemyHeavyAttack,
			EBattleAnimCue::CounterAttack,
			EBattleAnimCue::EnemyBuff,
			EBattleAnimCue::HitLight,
			EBattleAnimCue::HitHeavy,
			EBattleAnimCue::DefeatCollapse,
			EBattleAnimCue::VictoryLoop
		};
		TestEqual(TEXT("DA_AnimSet_Brute has all 11 authored clips"), BruteSet->Clips.Num(), static_cast<int32>(UE_ARRAY_COUNT(BruteCues)));
		for (EBattleAnimCue Cue : BruteCues)
		{
			TestTrue(FString::Printf(TEXT("Brute Clips contains cue %d"), static_cast<int32>(Cue)), BruteSet->Clips.Contains(Cue));
			UAnimSequence* Clip = BruteSet->ResolveClip(Cue);
			if (TestNotNull(FString::Printf(TEXT("Brute cue %d resolved"), static_cast<int32>(Cue)), Clip))
			{
				TestTrue(FString::Printf(TEXT("Brute cue %d duration positive"), static_cast<int32>(Cue)), Clip->GetPlayLength() > 0.1f);
				if (BruteMesh && Clip->GetSkeleton())
				{
					TestTrue(
						FString::Printf(TEXT("Brute cue %d compatible with SKM_Brute"), static_cast<int32>(Cue)),
						Clip->GetSkeleton()->IsCompatibleMesh(BruteMesh));
				}
			}
		}

		const EBattleAnimCue WispCues[] = {
			EBattleAnimCue::Idle,
			EBattleAnimCue::RunForward,
			EBattleAnimCue::ReturnHome,
			EBattleAnimCue::EnemyAttack,
			EBattleAnimCue::CounterAttack,
			EBattleAnimCue::EnemyBuff,
			EBattleAnimCue::HitLight,
			EBattleAnimCue::HitHeavy,
			EBattleAnimCue::DefeatCollapse,
			EBattleAnimCue::VictoryLoop
		};
		TestEqual(TEXT("DA_AnimSet_Wisp has all 10 authored clips"), WispSet->Clips.Num(), static_cast<int32>(UE_ARRAY_COUNT(WispCues)));
		for (EBattleAnimCue Cue : WispCues)
		{
			TestTrue(FString::Printf(TEXT("Wisp Clips contains cue %d"), static_cast<int32>(Cue)), WispSet->Clips.Contains(Cue));
			UAnimSequence* Clip = WispSet->ResolveClip(Cue);
			if (TestNotNull(FString::Printf(TEXT("Wisp cue %d resolved"), static_cast<int32>(Cue)), Clip))
			{
				TestTrue(FString::Printf(TEXT("Wisp cue %d duration positive"), static_cast<int32>(Cue)), Clip->GetPlayLength() > 0.1f);
				if (WispMesh && Clip->GetSkeleton())
				{
					TestTrue(
						FString::Printf(TEXT("Wisp cue %d compatible with SKM_Wisp"), static_cast<int32>(Cue)),
						Clip->GetSkeleton()->IsCompatibleMesh(WispMesh));
				}
			}
		}

		const UStaticMesh* Broadblade = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Weapons/SM_Weapon_Broadblade.SM_Weapon_Broadblade"));
		const UStaticMesh* RapierLance = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Weapons/SM_Weapon_RapierLance.SM_Weapon_RapierLance"));
		const UStaticMesh* Warhammer = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Weapons/SM_Weapon_Warhammer.SM_Weapon_Warhammer"));
		TestNotNull(TEXT("SM_Weapon_Broadblade loaded"), Broadblade);
		TestNotNull(TEXT("SM_Weapon_RapierLance loaded"), RapierLance);
		TestNotNull(TEXT("SM_Weapon_Warhammer loaded"), Warhammer);

		for (int32 HeroIdx = 0; HeroIdx < Encounter->Party.Num(); ++HeroIdx)
		{
			const UCombatantDefinition* Hero = Encounter->Party[HeroIdx];
			if (!Hero)
			{
				continue;
			}
			TestEqual(FString::Printf(TEXT("Hero %d wired to DA_AnimSet_Humanoid"), HeroIdx), Hero->Visual.ResolveAnimSet(), const_cast<UCombatantAnimSet*>(HumanoidSet));
			TestNotNull(FString::Printf(TEXT("Hero %d resolves signature weapon"), HeroIdx), Hero->Visual.ResolveWeaponMesh());
			TestEqual(FString::Printf(TEXT("Hero %d uses weapon_r socket"), HeroIdx), Hero->Visual.WeaponSocketName, FName(TEXT("weapon_r")));
		}

		if (TestEqual(TEXT("Prologue has 3 party members"), Encounter->Party.Num(), 3)
			&& Encounter->Party[0] && Encounter->Party[1] && Encounter->Party[2])
		{
			TestEqual(TEXT("Party[0] is Rhen"), Encounter->Party[0]->CombatantId, FName(TEXT("Rhen")));
			TestEqual(TEXT("Rhen equips Broadblade"), Encounter->Party[0]->Visual.ResolveWeaponMesh(), const_cast<UStaticMesh*>(Broadblade));
			TestEqual(TEXT("Party[1] is Iselle"), Encounter->Party[1]->CombatantId, FName(TEXT("Iselle")));
			TestEqual(TEXT("Iselle equips RapierLance"), Encounter->Party[1]->Visual.ResolveWeaponMesh(), const_cast<UStaticMesh*>(RapierLance));
			TestEqual(TEXT("Party[2] is Brannoc"), Encounter->Party[2]->CombatantId, FName(TEXT("Brannoc")));
			TestEqual(TEXT("Brannoc equips Warhammer"), Encounter->Party[2]->Visual.ResolveWeaponMesh(), const_cast<UStaticMesh*>(Warhammer));
		}

		if (TestEqual(TEXT("Prologue has 3 enemies"), Encounter->Enemies.Num(), 3)
			&& Encounter->Enemies[0] && Encounter->Enemies[1] && Encounter->Enemies[2])
		{
			TestEqual(TEXT("Husk Sentry uses Humanoid anim set"), Encounter->Enemies[0]->Visual.ResolveAnimSet(), const_cast<UCombatantAnimSet*>(HumanoidSet));
			TestEqual(TEXT("Ironhide Brute uses Brute anim set"), Encounter->Enemies[1]->Visual.ResolveAnimSet(), const_cast<UCombatantAnimSet*>(BruteSet));
			TestEqual(TEXT("Mirror Wisp uses Wisp anim set"), Encounter->Enemies[2]->Visual.ResolveAnimSet(), const_cast<UCombatantAnimSet*>(WispSet));
		}
	});

	It(TEXT("loads Nanite Astral Sanctum arena kit Lumen materials and per-hero Sequencer Ascension cinematics"), [this]()
	{
		const UBattleEncounterDefinition* Encounter = LoadObject<UBattleEncounterDefinition>(
			nullptr,
			TEXT("/Game/Battle/Encounters/DA_Encounter_Prologue.DA_Encounter_Prologue"));
		const UBattleArenaTheme* ArenaTheme = LoadObject<UBattleArenaTheme>(
			nullptr,
			TEXT("/Game/Battle/Environment/DA_Arena_AstralSanctum.DA_Arena_AstralSanctum"));
		const UBattleJuiceTheme* JuiceTheme = LoadObject<UBattleJuiceTheme>(
			nullptr,
			TEXT("/Game/Battle/Juice/DA_Juice_Default.DA_Juice_Default"));
		if (!TestNotNull(TEXT("DA_Encounter_Prologue loaded"), Encounter)
			|| !TestNotNull(TEXT("DA_Arena_AstralSanctum loaded"), ArenaTheme)
			|| !TestNotNull(TEXT("DA_Juice_Default loaded"), JuiceTheme))
		{
			return;
		}

		TestEqual(TEXT("Prologue encounter links DA_Arena_AstralSanctum"), Encounter->ResolveArenaTheme(), const_cast<UBattleArenaTheme*>(ArenaTheme));

		UStaticMesh* ArenaMeshes[] = {
			ArenaTheme->ResolveDaisMesh(),
			ArenaTheme->ResolveRuneRingMesh(),
			ArenaTheme->ResolveColumnMesh(),
			ArenaTheme->ResolveBrokenArchMesh(),
			ArenaTheme->ResolveBalustradeMesh(),
			ArenaTheme->ResolveBrazierMesh(),
			ArenaTheme->ResolveMonolithMesh()
		};
		for (int32 MeshIdx = 0; MeshIdx < static_cast<int32>(UE_ARRAY_COUNT(ArenaMeshes)); ++MeshIdx)
		{
			UStaticMesh* Mesh = ArenaMeshes[MeshIdx];
			if (TestNotNull(FString::Printf(TEXT("Arena mesh %d resolved"), MeshIdx), Mesh))
			{
				TestTrue(
					FString::Printf(TEXT("Arena mesh %s has Nanite enabled"), *Mesh->GetName()),
					Mesh->GetNaniteSettings().bEnabled);
			}
		}

		if (ArenaTheme->ResolveBrazierMesh() && ArenaTheme->ResolveMonolithMesh())
		{
			TestTrue(TEXT("SM_Arena_Brazier has 2 material slots"), ArenaTheme->ResolveBrazierMesh()->GetStaticMaterials().Num() >= 2);
			TestTrue(TEXT("SM_Arena_Monolith has 2 material slots"), ArenaTheme->ResolveMonolithMesh()->GetStaticMaterials().Num() >= 2);
		}

		TestNotNull(TEXT("M_Arena_Stone resolved"), ArenaTheme->ResolveStoneMaterial());
		TestNotNull(TEXT("M_Arena_TrimGold resolved"), ArenaTheme->ResolveTrimMaterial());
		TestNotNull(TEXT("M_Arena_RuneEmissive resolved"), ArenaTheme->ResolveRuneEmissiveMaterial());

		const TCHAR* SequencePaths[4] = {
			TEXT("/Game/Cinematics/LS_Ascend_Default.LS_Ascend_Default"),
			TEXT("/Game/Cinematics/LS_Ascend_Rhen.LS_Ascend_Rhen"),
			TEXT("/Game/Cinematics/LS_Ascend_Iselle.LS_Ascend_Iselle"),
			TEXT("/Game/Cinematics/LS_Ascend_Brannoc.LS_Ascend_Brannoc")
		};
		ULevelSequence* LoadedSeqs[4] = { nullptr, nullptr, nullptr, nullptr };
		const FVector HeroAimRegion(30.0, 0.0, 128.0);
		for (int32 SeqIdx = 0; SeqIdx < 4; ++SeqIdx)
		{
			LoadedSeqs[SeqIdx] = LoadObject<ULevelSequence>(nullptr, SequencePaths[SeqIdx]);
			if (!TestNotNull(FString::Printf(TEXT("Sequence %d loaded"), SeqIdx), LoadedSeqs[SeqIdx]))
			{
				continue;
			}
			const UMovieScene* MS = LoadedSeqs[SeqIdx]->GetMovieScene();
			if (TestNotNull(FString::Printf(TEXT("Sequence %d MovieScene valid"), SeqIdx), MS))
			{
				TestEqual(
					FString::Printf(TEXT("Sequence %d has 3 camera cuts"), SeqIdx),
					MS->GetCameraCutTrack() ? MS->GetCameraCutTrack()->GetAllSections().Num() : 0,
					3);
			}
			FTransform MidShotXf = FTransform::Identity;
			if (TestTrue(
				FString::Printf(TEXT("Sequence %d evaluates Shot 2 camera"), SeqIdx),
				UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(LoadedSeqs[SeqIdx], 1.35, MidShotXf)))
			{
				const FVector ToHero = (HeroAimRegion - MidShotXf.GetLocation()).GetSafeNormal();
				TestTrue(
					FString::Printf(TEXT("Sequence %d Shot 2 aims at hero"), SeqIdx),
					FVector::DotProduct(MidShotXf.GetRotation().GetForwardVector(), ToHero) > 0.88);
			}
		}

		TestEqual(TEXT("JuiceTheme links LS_Ascend_Default"), JuiceTheme->ResolveDefaultAscendSequence(), LoadedSeqs[0]);
		if (TestEqual(TEXT("Prologue has 3 party members for Ascend sequences"), Encounter->Party.Num(), 3)
			&& Encounter->Party[0] && Encounter->Party[1] && Encounter->Party[2])
		{
			TestEqual(TEXT("Rhen links LS_Ascend_Rhen"), Encounter->Party[0]->ResolveAscendSequence(), LoadedSeqs[1]);
			TestEqual(TEXT("Iselle links LS_Ascend_Iselle"), Encounter->Party[1]->ResolveAscendSequence(), LoadedSeqs[2]);
			TestEqual(TEXT("Brannoc links LS_Ascend_Brannoc"), Encounter->Party[2]->ResolveAscendSequence(), LoadedSeqs[3]);
		}
	});

	It(TEXT("loads DA_Campaign_Sanctum six consumables six spells nine Chain Strikes elemental affinities and three escalating encounters valid through Lv 10"), [this]()
	{
		const UCampaignDefinition* Campaign = LoadObject<UCampaignDefinition>(
			nullptr,
			TEXT("/Game/Battle/Campaign/DA_Campaign_Sanctum.DA_Campaign_Sanctum"));
		if (!TestNotNull(TEXT("DA_Campaign_Sanctum loaded"), Campaign))
		{
			return;
		}

		TestEqual(TEXT("Campaign has 3 heroes"), Campaign->Heroes.Num(), 3);
		TestEqual(TEXT("Campaign has 6 consumable items"), Campaign->Items.Num(), 6);
		TestEqual(TEXT("Campaign has 3 escalating encounters"), Campaign->Encounters.Num(), 3);

		const UBattleItemDefinition* MoondewPhial = LoadObject<UBattleItemDefinition>(
			nullptr,
			TEXT("/Game/Battle/Items/DA_Item_MoondewPhial.DA_Item_MoondewPhial"));
		if (TestNotNull(TEXT("DA_Item_MoondewPhial loaded"), MoondewPhial))
		{
			TestEqual(TEXT("MoondewPhial ItemId"), MoondewPhial->EffectiveId(), FName(TEXT("MoondewPhial")));
			TestEqual(TEXT("MoondewPhial Effect is RestoreMP"), MoondewPhial->Effect, EBattleConsumableEffect::RestoreMP);
			TestEqual(TEXT("MoondewPhial Potency is 40"), MoondewPhial->Potency, 40);
			TestEqual(TEXT("Campaign catalog resolves MoondewPhial"), Campaign->FindItemDefinition(TEXT("MoondewPhial")), MoondewPhial);
		}

		struct FExpectedSpellRow
		{
			const TCHAR* AssetPath;
			const TCHAR* SpellId;
			EBattleElementType Element;
			EBattleSpellTargetType Target;
			int32 MPCost;
			float DamageMultiplier;
			int32 HealAmount;
			EBattleStatusType InflictStatus;
			int32 StatusTurns;
		};
		const FExpectedSpellRow ExpectedSpells[] = {
			{ TEXT("/Game/Battle/Spells/DA_Spell_CinderFlare.DA_Spell_CinderFlare"), TEXT("CinderFlare"), EBattleElementType::Ember, EBattleSpellTargetType::SingleEnemy, 20, 1.85f, 0, EBattleStatusType::Burn, 2 },
			{ TEXT("/Game/Battle/Spells/DA_Spell_SolarTempest.DA_Spell_SolarTempest"), TEXT("SolarTempest"), EBattleElementType::Ember, EBattleSpellTargetType::AllEnemies, 35, 1.55f, 0, EBattleStatusType::None, 2 },
			{ TEXT("/Game/Battle/Spells/DA_Spell_ZephyrMend.DA_Spell_ZephyrMend"), TEXT("ZephyrMend"), EBattleElementType::Gale, EBattleSpellTargetType::AllAllies, 20, 0.0f, 170, EBattleStatusType::Haste, 2 },
			{ TEXT("/Game/Battle/Spells/DA_Spell_TempestLance.DA_Spell_TempestLance"), TEXT("TempestLance"), EBattleElementType::Gale, EBattleSpellTargetType::SingleEnemy, 35, 2.00f, 0, EBattleStatusType::Sunder, 2 },
			{ TEXT("/Game/Battle/Spells/DA_Spell_EarthenAegis.DA_Spell_EarthenAegis"), TEXT("EarthenAegis"), EBattleElementType::Stone, EBattleSpellTargetType::AllAllies, 20, 0.0f, 90, EBattleStatusType::Barrier, 2 },
			{ TEXT("/Game/Battle/Spells/DA_Spell_TectonicShatter.DA_Spell_TectonicShatter"), TEXT("TectonicShatter"), EBattleElementType::Stone, EBattleSpellTargetType::AllEnemies, 35, 1.65f, 0, EBattleStatusType::Sunder, 2 }
		};
		TArray<const UBattleSpellDefinition*> LoadedSpells;
		LoadedSpells.Reserve(UE_ARRAY_COUNT(ExpectedSpells));
		for (const FExpectedSpellRow& Row : ExpectedSpells)
		{
			const UBattleSpellDefinition* Spell = LoadObject<UBattleSpellDefinition>(nullptr, Row.AssetPath);
			LoadedSpells.Add(Spell);
			if (!TestNotNull(FString::Printf(TEXT("Spell loaded: %s"), Row.SpellId), Spell))
			{
				continue;
			}
			TestEqual(FString::Printf(TEXT("Spell %s SpellId"), Row.SpellId), Spell->EffectiveId(), FName(Row.SpellId));
			TestFalse(FString::Printf(TEXT("Spell %s DisplayName non-empty"), Row.SpellId), Spell->DisplayName.IsEmpty());
			TestFalse(FString::Printf(TEXT("Spell %s Description non-empty"), Row.SpellId), Spell->Description.IsEmpty());
			TestEqual(FString::Printf(TEXT("Spell %s Element"), Row.SpellId), Spell->Element, Row.Element);
			TestEqual(FString::Printf(TEXT("Spell %s Target"), Row.SpellId), Spell->Target, Row.Target);
			TestEqual(FString::Printf(TEXT("Spell %s MPCost"), Row.SpellId), Spell->MPCost, Row.MPCost);
			TestNearlyEqual(FString::Printf(TEXT("Spell %s DamageMultiplier"), Row.SpellId), Spell->DamageMultiplier, Row.DamageMultiplier, 1e-4f);
			TestEqual(FString::Printf(TEXT("Spell %s HealAmount"), Row.SpellId), Spell->HealAmount, Row.HealAmount);
			TestEqual(FString::Printf(TEXT("Spell %s InflictStatus"), Row.SpellId), Spell->InflictStatus, Row.InflictStatus);
			TestEqual(FString::Printf(TEXT("Spell %s StatusTurns"), Row.SpellId), Spell->StatusTurns, Row.StatusTurns);
		}

		struct FExpectedHeroMagicRow
		{
			const TCHAR* HeroId;
			int32 MaxMP;
			EBattleElementType Element;
			int32 Lv1SpellIdx;
			int32 Lv3SpellIdx;
		};
		const FExpectedHeroMagicRow ExpectedHeroes[3] = {
			{ TEXT("Rhen"), 60, EBattleElementType::Ember, 0, 1 },
			{ TEXT("Iselle"), 80, EBattleElementType::Gale, 2, 3 },
			{ TEXT("Brannoc"), 55, EBattleElementType::Stone, 4, 5 }
		};

		for (int32 HeroIdx = 0; HeroIdx < Campaign->Heroes.Num(); ++HeroIdx)
		{
			const FHeroCampaignEntry& Entry = Campaign->Heroes[HeroIdx];
			if (TestNotNull(FString::Printf(TEXT("Campaign hero %d valid"), HeroIdx), Entry.Hero.Get()) && HeroIdx < 3)
			{
				const FExpectedHeroMagicRow& Exp = ExpectedHeroes[HeroIdx];
				TestEqual(FString::Printf(TEXT("Hero %d CombatantId"), HeroIdx), Entry.Hero->CombatantId, FName(Exp.HeroId));
				TestEqual(FString::Printf(TEXT("Hero %s MaxMP"), Exp.HeroId), Entry.Hero->MaxMP, Exp.MaxMP);
				TestEqual(FString::Printf(TEXT("Hero %s Element"), Exp.HeroId), Entry.Hero->Element, Exp.Element);
				TestEqual(FString::Printf(TEXT("Hero %s Spells count"), Exp.HeroId), Entry.Hero->Spells.Num(), 2);
				if (Entry.Hero->Spells.Num() == 2)
				{
					TestEqual(FString::Printf(TEXT("Hero %s Spell 0"), Exp.HeroId), Entry.Hero->Spells[0].Get(), const_cast<UBattleSpellDefinition*>(LoadedSpells[Exp.Lv1SpellIdx]));
					TestEqual(FString::Printf(TEXT("Hero %s Spell 1"), Exp.HeroId), Entry.Hero->Spells[1].Get(), const_cast<UBattleSpellDefinition*>(LoadedSpells[Exp.Lv3SpellIdx]));
				}
			}
			TestEqual(FString::Printf(TEXT("Campaign hero %d has 3 Chain Strike unlocks"), HeroIdx), Entry.ChainUnlocks.Num(), 3);
			if (Entry.ChainUnlocks.Num() == 3)
			{
				TestEqual(TEXT("Chain 0 unlocks at Lv 1"), Entry.ChainUnlocks[0].UnlockLevel, 1);
				TestEqual(TEXT("Chain 1 unlocks at Lv 2"), Entry.ChainUnlocks[1].UnlockLevel, 2);
				TestEqual(TEXT("Chain 2 unlocks at Lv 4"), Entry.ChainUnlocks[2].UnlockLevel, 4);
			}
			TestEqual(FString::Printf(TEXT("Campaign hero %d has 2 Spell unlocks"), HeroIdx), Entry.SpellUnlocks.Num(), 2);
			if (Entry.SpellUnlocks.Num() == 2 && HeroIdx < 3)
			{
				const FExpectedHeroMagicRow& Exp = ExpectedHeroes[HeroIdx];
				TestEqual(FString::Printf(TEXT("Hero %s SpellUnlock 0 at Lv 1"), Exp.HeroId), Entry.SpellUnlocks[0].UnlockLevel, 1);
				TestEqual(FString::Printf(TEXT("Hero %s SpellUnlock 0 asset"), Exp.HeroId), Entry.SpellUnlocks[0].Spell.Get(), const_cast<UBattleSpellDefinition*>(LoadedSpells[Exp.Lv1SpellIdx]));
				TestEqual(FString::Printf(TEXT("Hero %s SpellUnlock 1 at Lv 3"), Exp.HeroId), Entry.SpellUnlocks[1].UnlockLevel, 3);
				TestEqual(FString::Printf(TEXT("Hero %s SpellUnlock 1 asset"), Exp.HeroId), Entry.SpellUnlocks[1].Spell.Get(), const_cast<UBattleSpellDefinition*>(LoadedSpells[Exp.Lv3SpellIdx]));
			}
		}

		struct FExpectedEnemyAffinityRow
		{
			const TCHAR* AssetPath;
			const TCHAR* EnemyId;
			EBattleElementType Element;
			EBattleStatusType StrongAttackStatus;
		};
		const FExpectedEnemyAffinityRow ExpectedEnemies[] = {
			{ TEXT("/Game/Battle/Enemies/DA_Enemy_HuskSentry.DA_Enemy_HuskSentry"), TEXT("HuskSentry"), EBattleElementType::Gale, EBattleStatusType::None },
			{ TEXT("/Game/Battle/Enemies/DA_Enemy_IronhideBrute.DA_Enemy_IronhideBrute"), TEXT("IronhideBrute"), EBattleElementType::Stone, EBattleStatusType::None },
			{ TEXT("/Game/Battle/Enemies/DA_Enemy_MirrorWisp.DA_Enemy_MirrorWisp"), TEXT("MirrorWisp"), EBattleElementType::Astral, EBattleStatusType::None },
			{ TEXT("/Game/Battle/Enemies/DA_Enemy_AshenHalberdier.DA_Enemy_AshenHalberdier"), TEXT("AshenHalberdier"), EBattleElementType::Ember, EBattleStatusType::Burn },
			{ TEXT("/Game/Battle/Enemies/DA_Enemy_ObsidianJuggernaut.DA_Enemy_ObsidianJuggernaut"), TEXT("ObsidianJuggernaut"), EBattleElementType::Stone, EBattleStatusType::Sunder },
			{ TEXT("/Game/Battle/Enemies/DA_Enemy_AstralArchon.DA_Enemy_AstralArchon"), TEXT("AstralArchon"), EBattleElementType::Astral, EBattleStatusType::Sunder },
			{ TEXT("/Game/Battle/Enemies/DA_Enemy_EclipseWisp.DA_Enemy_EclipseWisp"), TEXT("EclipseWisp"), EBattleElementType::Eclipse, EBattleStatusType::Burn }
		};
		for (const FExpectedEnemyAffinityRow& Row : ExpectedEnemies)
		{
			const UEnemyDefinition* Enemy = LoadObject<UEnemyDefinition>(nullptr, Row.AssetPath);
			if (!TestNotNull(FString::Printf(TEXT("Enemy loaded: %s"), Row.EnemyId), Enemy))
			{
				continue;
			}
			TestEqual(FString::Printf(TEXT("Enemy %s Element"), Row.EnemyId), Enemy->Element, Row.Element);
			TestEqual(FString::Printf(TEXT("Enemy %s StrongAttackStatus"), Row.EnemyId), Enemy->StrongAttackStatus, Row.StrongAttackStatus);
		}

		TArray<FHeroCampaignSpec> HeroSpecs;
		TArray<FBattleItemSpec> Catalog;
		TArray<FBattleInventorySlot> StartInv;
		TArray<FEncounterCampaignSpec> EncSpecs;
		Campaign->BuildCoreSpecs(HeroSpecs, Catalog, StartInv, EncSpecs);
		TestEqual(TEXT("Starting pouch has 11 total items"), FBattleProgression::TotalPouchCount(StartInv), 11);

		if (EncSpecs.Num() >= 2)
		{
			const bool bWardensDropMoondew = EncSpecs[1].GuaranteedDrops.ContainsByPredicate(
				[](const FEncounterDropSpec& Drop) { return Drop.ItemId == TEXT("MoondewPhial") && Drop.Quantity == 1; });
			TestTrue(TEXT("ColonnadeWardens drops 1x MoondewPhial"), bWardensDropMoondew);
		}

		// Validate all 3 encounters at Lv 1, Lv 2, Lv 3, Lv 4, and Lv 10 with Timing Assist on and off
		const int32 TestLevels[] = { 1, 2, 3, 4, 10 };
		for (int32 EncIdx = 0; EncIdx < Campaign->Encounters.Num(); ++EncIdx)
		{
			const UBattleEncounterDefinition* Enc = Campaign->Encounters[EncIdx].Encounter;
			if (!TestNotNull(FString::Printf(TEXT("Campaign encounter %d valid"), EncIdx), Enc))
			{
				continue;
			}
			for (int32 TestLv : TestLevels)
			{
				FCampaignState State = FBattleProgression::MakeInitialState(HeroSpecs, StartInv);
				for (int32 H = 0; H < State.Party.Num(); ++H)
				{
					TestEqual(
						FString::Printf(TEXT("Initial State hero %d CurrentMP equals base MaxMP"), H),
						State.Party[H].CurrentMP,
						HeroSpecs[H].BaseStats.MaxMP);
					const FCombatantStats Scaled = FBattleProgression::ComputeScaledStats(HeroSpecs[H].BaseStats, TestLv);
					State.Party[H].Level = TestLv;
					State.Party[H].XP = FBattleProgression::XPForLevel(TestLv);
					State.Party[H].CurrentHP = Scaled.MaxHP;
					State.Party[H].CurrentMP = Scaled.MaxMP;
					// Equip highest unlocked chain for this level
					for (const FChainUnlockEntry& CE : HeroSpecs[H].Chains)
					{
						if (TestLv >= CE.UnlockLevel)
						{
							State.Party[H].EquippedChainId = CE.ChainId;
						}
					}
				}

				for (bool bAssist : { false, true })
				{
					FBattleSettings Settings;
					Settings.Seed = 11 + EncIdx;
					Settings.bTimingAssist = bAssist;
					FBattleSetup Setup;
					TArray<FString> Errors;
					TestTrue(
						FString::Printf(TEXT("Enc %d valid at Lv %d (Assist=%d)"), EncIdx, TestLv, bAssist ? 1 : 0),
						FBattleSetupBuilder::BuildForCampaign(*Enc, *Campaign, State, Settings, Setup, Errors));
					TestEqual(FString::Printf(TEXT("Enc %d Lv %d (Assist=%d) zero errors"), EncIdx, TestLv, bAssist ? 1 : 0), Errors.Num(), 0);
					const int32 ExpectedUnlockedSpells = (TestLv >= 3) ? 2 : 1;
					int32 PartyIdx = 0;
					for (const FCombatantSetup& C : Setup.Combatants)
					{
						if (C.Side != EBattleSide::Party)
						{
							continue;
						}
						if (HeroSpecs.IsValidIndex(PartyIdx))
						{
							const FCombatantStats Scaled = FBattleProgression::ComputeScaledStats(HeroSpecs[PartyIdx].BaseStats, TestLv);
							TestTrue(FString::Printf(TEXT("Enc %d Lv %d hero %d MaxMP positive"), EncIdx, TestLv, PartyIdx), C.Stats.MaxMP > 0);
							TestEqual(FString::Printf(TEXT("Enc %d Lv %d hero %d InitialMP matches scaled MaxMP"), EncIdx, TestLv, PartyIdx), C.InitialMP, Scaled.MaxMP);
							TestEqual(FString::Printf(TEXT("Enc %d Lv %d hero %d unlocked spell count"), EncIdx, TestLv, PartyIdx), C.Spells.Num(), ExpectedUnlockedSpells);
						}
						++PartyIdx;
					}
				}
			}
		}
	});

	It(TEXT("loads L_SanctumApproach map L_BattleArena map and all walkable blocking Nanite meshes"), [this]()
	{
		TestTrue(TEXT("L_SanctumApproach package exists"), FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_SanctumApproach")));
		TestTrue(TEXT("L_BattleArena package exists"), FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_BattleArena")));

		const UWorld* SanctumWorld = LoadObject<UWorld>(nullptr, TEXT("/Game/Maps/L_SanctumApproach.L_SanctumApproach"));
		if (TestNotNull(TEXT("L_SanctumApproach UWorld loaded"), SanctumWorld)
			&& TestNotNull(TEXT("L_SanctumApproach WorldSettings valid"), SanctumWorld->GetWorldSettings()))
		{
			TestEqual<UClass*>(
				TEXT("L_SanctumApproach DefaultGameMode is AAscendantFieldGameMode"),
				SanctumWorld->GetWorldSettings()->DefaultGameMode.Get(),
				AAscendantFieldGameMode::StaticClass());
		}

		const UWorld* ArenaWorld = LoadObject<UWorld>(nullptr, TEXT("/Game/Maps/L_BattleArena.L_BattleArena"));
		if (TestNotNull(TEXT("L_BattleArena UWorld loaded"), ArenaWorld)
			&& TestNotNull(TEXT("L_BattleArena WorldSettings valid"), ArenaWorld->GetWorldSettings()))
		{
			TestEqual<UClass*>(
				TEXT("L_BattleArena DefaultGameMode is AAscendantBattleGameMode"),
				ArenaWorld->GetWorldSettings()->DefaultGameMode.Get(),
				AAscendantBattleGameMode::StaticClass());
		}

		const TCHAR* FieldMeshPaths[] = {
			TEXT("/Game/Environment/AstralSanctum/SM_Field_Walkway.SM_Field_Walkway"),
			TEXT("/Game/Environment/AstralSanctum/SM_Field_Staircase.SM_Field_Staircase"),
			TEXT("/Game/Environment/AstralSanctum/SM_Field_Reliquary.SM_Field_Reliquary"),
			TEXT("/Game/Environment/AstralSanctum/SM_Field_ThreatSigil.SM_Field_ThreatSigil")
		};
		for (const TCHAR* MeshPath : FieldMeshPaths)
		{
			const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
			if (TestNotNull(FString::Printf(TEXT("Field mesh loaded: %s"), MeshPath), Mesh))
			{
				TestTrue(FString::Printf(TEXT("Field mesh has valid render data: %s"), MeshPath), Mesh->GetRenderData() != nullptr);
				TestTrue(FString::Printf(TEXT("Field mesh has Nanite enabled: %s"), MeshPath), Mesh->GetNaniteSettings().bEnabled);
			}
		}

		const TCHAR* ComplexCollisionMeshPaths[] = {
			TEXT("/Game/Environment/AstralSanctum/SM_Field_Walkway.SM_Field_Walkway"),
			TEXT("/Game/Environment/AstralSanctum/SM_Field_Staircase.SM_Field_Staircase"),
			TEXT("/Game/Environment/AstralSanctum/SM_Field_Reliquary.SM_Field_Reliquary"),
			TEXT("/Game/Environment/AstralSanctum/SM_Arena_Dais.SM_Arena_Dais"),
			TEXT("/Game/Environment/AstralSanctum/SM_Arena_Balustrade.SM_Arena_Balustrade")
		};
		for (const TCHAR* MeshPath : ComplexCollisionMeshPaths)
		{
			const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
			if (TestNotNull(FString::Printf(TEXT("Collision mesh loaded: %s"), MeshPath), Mesh))
			{
				const UBodySetup* BodySetup = Mesh->GetBodySetup();
				if (TestNotNull(FString::Printf(TEXT("Collision mesh has BodySetup: %s"), MeshPath), BodySetup))
				{
					TestEqual(
						FString::Printf(TEXT("Mesh uses complex collision as simple: %s"), MeshPath),
						BodySetup->CollisionTraceFlag,
						ECollisionTraceFlag::CTF_UseComplexAsSimple);
				}
			}
		}
	});
}

#endif
