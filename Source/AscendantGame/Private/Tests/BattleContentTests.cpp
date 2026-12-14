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
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include "MovieScene.h"
#include "NiagaraSystem.h"
#include "Sound/SoundWave.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Misc/AutomationTest.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif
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
				FString::Printf(TEXT("Hero %d has between 2 and 7 chain strikes"), HeroIndex),
				Hero->ChainStrikes.Num() >= 2 && Hero->ChainStrikes.Num() <= 7);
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

		const UCombatantDefinition* DartHero = Encounter->Party[0];
		if (TestNotNull(TEXT("Prologue Party[0] Dart valid"), DartHero))
		{
			struct FExpectedAdditionRow
			{
				const TCHAR* AssetPath;
				const TCHAR* ChainId;
				const TCHAR* DisplayName;
				int32 HitCount;
				int32 TotalSP;
				float SumMultiplier;
				TArray<EBattleAnimCue> Cues;
			};
			const FExpectedAdditionRow ExpectedAdditions[] = {
				{
					TEXT("/Game/Battle/ChainStrikes/DA_Chain_DoubleSlash.DA_Chain_DoubleSlash"),
					TEXT("DoubleSlash"), TEXT("Double Slash"), 2, 35, 2.02f,
					{ EBattleAnimCue::SlashA, EBattleAnimCue::StrikeFinisher }
				},
				{
					TEXT("/Game/Battle/ChainStrikes/DA_Chain_Volcano.DA_Chain_Volcano"),
					TEXT("Volcano"), TEXT("Volcano"), 4, 36, 2.50f,
					{ EBattleAnimCue::SlashA, EBattleAnimCue::SlashUppercut, EBattleAnimCue::SlashSpin, EBattleAnimCue::SlashLeapSlam }
				},
				{
					TEXT("/Game/Battle/ChainStrikes/DA_Chain_BurningRush.DA_Chain_BurningRush"),
					TEXT("BurningRush"), TEXT("Burning Rush"), 3, 48, 2.40f,
					{ EBattleAnimCue::SlashThrust, EBattleAnimCue::SlashB, EBattleAnimCue::SlashThrust }
				},
				{
					TEXT("/Game/Battle/ChainStrikes/DA_Chain_CrushDance.DA_Chain_CrushDance"),
					TEXT("CrushDance"), TEXT("Crush Dance"), 5, 85, 2.65f,
					{ EBattleAnimCue::SlashA, EBattleAnimCue::SlashKick, EBattleAnimCue::SlashSpin, EBattleAnimCue::SlashB, EBattleAnimCue::SlashLeapSlam }
				},
				{
					TEXT("/Game/Battle/ChainStrikes/DA_Chain_MadnessHero.DA_Chain_MadnessHero"),
					TEXT("MadnessHero"), TEXT("Madness Hero"), 6, 140, 1.90f,
					{ EBattleAnimCue::SlashThrust, EBattleAnimCue::SlashA, EBattleAnimCue::SlashB, EBattleAnimCue::SlashThrust, EBattleAnimCue::SlashUppercut, EBattleAnimCue::StrikeFinisher }
				},
				{
					TEXT("/Game/Battle/ChainStrikes/DA_Chain_MoonStrike.DA_Chain_MoonStrike"),
					TEXT("MoonStrike"), TEXT("Moon Strike"), 7, 35, 3.50f,
					{ EBattleAnimCue::SlashA, EBattleAnimCue::SlashB, EBattleAnimCue::SlashUppercut, EBattleAnimCue::SlashSpin, EBattleAnimCue::SlashLeapSlam, EBattleAnimCue::SlashKick, EBattleAnimCue::StrikeFinisher }
				},
				{
					TEXT("/Game/Battle/ChainStrikes/DA_Chain_BlazingDynamo.DA_Chain_BlazingDynamo"),
					TEXT("BlazingDynamo"), TEXT("Blazing Dynamo"), 8, 120, 4.50f,
					{ EBattleAnimCue::SlashA, EBattleAnimCue::SlashThrust, EBattleAnimCue::SlashB, EBattleAnimCue::SlashUppercut, EBattleAnimCue::SlashSpin, EBattleAnimCue::SlashKick, EBattleAnimCue::SlashSpin, EBattleAnimCue::SlashLeapSlam }
				}
			};
			if (TestEqual(TEXT("Dart has all 7 canonical Legend of Dragoon Additions"), DartHero->ChainStrikes.Num(), 7))
			{
				TestEqual(TEXT("Dart starts equipped with DoubleSlash"), DartHero->EquippedChainStrike, 0);
				for (int32 AddIdx = 0; AddIdx < 7; ++AddIdx)
				{
					const FExpectedAdditionRow& Row = ExpectedAdditions[AddIdx];
					const UChainStrikeDefinition* AssetChain = LoadObject<UChainStrikeDefinition>(nullptr, Row.AssetPath);
					const UChainStrikeDefinition* HeroChain = DartHero->ChainStrikes[AddIdx];
					if (!TestNotNull(FString::Printf(TEXT("Loaded Addition %s"), Row.ChainId), AssetChain)
						|| !TestNotNull(FString::Printf(TEXT("Dart ChainStrikes[%d] valid"), AddIdx), HeroChain))
					{
						continue;
					}
					TestEqual(FString::Printf(TEXT("Dart ChainStrikes[%d] matches %s"), AddIdx, Row.ChainId), HeroChain, AssetChain);
					TestEqual(FString::Printf(TEXT("Addition %s ChainId"), Row.ChainId), HeroChain->ChainId, FName(Row.ChainId));
					TestEqual(FString::Printf(TEXT("Addition %s DisplayName"), Row.ChainId), HeroChain->DisplayName.ToString(), FString(Row.DisplayName));
					if (TestEqual(FString::Printf(TEXT("Addition %s HitCount"), Row.ChainId), HeroChain->Beats.Num(), Row.HitCount))
					{
						int32 TotalSP = 0;
						float SumMult = 0.0f;
						const FChainStrikeDefinition CoreChain = HeroChain->ToCore();
						for (int32 BeatIdx = 0; BeatIdx < Row.HitCount; ++BeatIdx)
						{
							const FBeatSpec& Beat = HeroChain->Beats[BeatIdx];
							TotalSP += Beat.SpiritGain;
							SumMult += Beat.DamageMultiplier;
							TestTrue(
								FString::Printf(TEXT("Addition %s Beat %d has non-default AnimCue"), Row.ChainId, BeatIdx),
								Beat.AnimCue != EBattleAnimCue::Idle);
							TestEqual(
								FString::Printf(TEXT("Addition %s Beat %d AnimCue"), Row.ChainId, BeatIdx),
								Beat.AnimCue,
								Row.Cues[BeatIdx]);
							TestEqual(
								FString::Printf(TEXT("Addition %s Beat %d Core AnimCueTag"), Row.ChainId, BeatIdx),
								CoreChain.Beats[BeatIdx].AnimCueTag,
								BattleAnimCueToTag(Row.Cues[BeatIdx]));
						}
						TestEqual(FString::Printf(TEXT("Addition %s TotalSP"), Row.ChainId), TotalSP, Row.TotalSP);
						TestNearlyEqual(FString::Printf(TEXT("Addition %s SumMultiplier"), Row.ChainId), SumMult, Row.SumMultiplier, 1e-3f);
					}
				}
			}

			const TCHAR* RetiredChainPackages[] = {
				TEXT("/Game/Battle/ChainStrikes/DA_Chain_EmberRush"),
				TEXT("/Game/Battle/ChainStrikes/DA_Chain_TwinFang"),
				TEXT("/Game/Battle/ChainStrikes/DA_Chain_SkyfallEdge")
			};
			for (const TCHAR* RetiredPkg : RetiredChainPackages)
			{
				TestFalse(
					FString::Printf(TEXT("Retired Chain Strike package removed: %s"), RetiredPkg),
					FPackageName::DoesPackageExist(RetiredPkg));
			}
		}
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
		const UCombatantAnimSet* DartSet = LoadObject<UCombatantAnimSet>(
			nullptr,
			TEXT("/Game/Battle/AnimSets/DA_AnimSet_Dart.DA_AnimSet_Dart"));
		const UCombatantAnimSet* BruteSet = LoadObject<UCombatantAnimSet>(
			nullptr,
			TEXT("/Game/Battle/AnimSets/DA_AnimSet_Brute.DA_AnimSet_Brute"));
		const UCombatantAnimSet* WispSet = LoadObject<UCombatantAnimSet>(
			nullptr,
			TEXT("/Game/Battle/AnimSets/DA_AnimSet_Wisp.DA_AnimSet_Wisp"));

		if (!TestNotNull(TEXT("DA_Encounter_Prologue loaded"), Encounter)
			|| !TestNotNull(TEXT("DA_AnimSet_Humanoid loaded"), HumanoidSet)
			|| !TestNotNull(TEXT("DA_AnimSet_Dart loaded"), DartSet)
			|| !TestNotNull(TEXT("DA_AnimSet_Brute loaded"), BruteSet)
			|| !TestNotNull(TEXT("DA_AnimSet_Wisp loaded"), WispSet))
		{
			return;
		}

		USkeletalMesh* HumanoidMesh = HumanoidSet->ResolveSkeletalMesh();
		USkeletalMesh* DartMesh = DartSet->ResolveSkeletalMesh();
		USkeletalMesh* BruteMesh = BruteSet->ResolveSkeletalMesh();
		USkeletalMesh* WispMesh = WispSet->ResolveSkeletalMesh();
		if (TestNotNull(TEXT("SKM_Humanoid resolved"), HumanoidMesh)
			&& TestNotNull(TEXT("SKM_Dart resolved"), DartMesh)
			&& TestNotNull(TEXT("SKM_Brute resolved"), BruteMesh)
			&& TestNotNull(TEXT("SKM_Wisp resolved"), WispMesh))
		{
			TestTrue(TEXT("SKM_Humanoid has at least 21 bones"), HumanoidMesh->GetRefSkeleton().GetNum() >= 21);
			TestTrue(TEXT("SKM_Humanoid contains weapon_r bone"), HumanoidMesh->GetRefSkeleton().FindBoneIndex(TEXT("weapon_r")) != INDEX_NONE);
			TestEqual(TEXT("SKM_Dart asset name"), DartMesh->GetName(), FString(TEXT("SKM_Dart")));
			TestTrue(TEXT("SKM_Dart has at least 21 bones"), DartMesh->GetRefSkeleton().GetNum() >= 21);
			TestTrue(TEXT("SKM_Dart contains weapon_r bone"), DartMesh->GetRefSkeleton().FindBoneIndex(TEXT("weapon_r")) != INDEX_NONE);
			const TArray<FSkeletalMaterial>& DartMaterials = DartMesh->GetMaterials();
			const TCHAR* ExpectedDartMaterialNames[6] = {
				TEXT("M_Dart_CrimsonArmor"),
				TEXT("M_Dart_HairBlonde"),
				TEXT("M_Dart_HeadbandRed"),
				TEXT("M_Dart_Skin"),
				TEXT("M_Dart_DarkCloth"),
				TEXT("M_Dart_BrownLeather")
			};
			const EMaterialShadingModel ExpectedDartShadingModels[6] = {
				EMaterialShadingModel::MSM_ClearCoat,
				EMaterialShadingModel::MSM_Subsurface,
				EMaterialShadingModel::MSM_DefaultLit,
				EMaterialShadingModel::MSM_Subsurface,
				EMaterialShadingModel::MSM_DefaultLit,
				EMaterialShadingModel::MSM_DefaultLit
			};
			if (TestEqual(TEXT("SKM_Dart has 6 authored PBR material slots"), DartMaterials.Num(), 6))
			{
				TSet<FName> DistinctMaterialNames;
				for (int32 SlotIdx = 0; SlotIdx < 6; ++SlotIdx)
				{
					const UMaterialInterface* SlotMat = DartMaterials[SlotIdx].MaterialInterface;
					if (TestNotNull(FString::Printf(TEXT("SKM_Dart material slot %d valid"), SlotIdx), SlotMat))
					{
						TestEqual(
							FString::Printf(TEXT("SKM_Dart material slot %d matches %s"), SlotIdx, ExpectedDartMaterialNames[SlotIdx]),
							SlotMat->GetName(),
							FString(ExpectedDartMaterialNames[SlotIdx]));
						DistinctMaterialNames.Add(SlotMat->GetFName());

						TestTrue(
							FString::Printf(TEXT("%s uses expected shading model"), ExpectedDartMaterialNames[SlotIdx]),
							SlotMat->GetShadingModels().HasShadingModel(ExpectedDartShadingModels[SlotIdx]));

						FLinearColor TintColor = FLinearColor::Black;
						TestTrue(
							FString::Printf(TEXT("%s exposes BaseColorTint"), ExpectedDartMaterialNames[SlotIdx]),
							SlotMat->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColorTint")), TintColor));
						FLinearColor EmissiveColor = FLinearColor::Black;
						TestTrue(
							FString::Printf(TEXT("%s exposes EmissiveColor"), ExpectedDartMaterialNames[SlotIdx]),
							SlotMat->GetVectorParameterValue(FMaterialParameterInfo(TEXT("EmissiveColor")), EmissiveColor));
						float EmissiveStrength = -1.0f;
						TestTrue(
							FString::Printf(TEXT("%s exposes EmissiveStrength"), ExpectedDartMaterialNames[SlotIdx]),
							SlotMat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("EmissiveStrength")), EmissiveStrength));

						// Shared 4K PBR atlas (albedo, normal, occlusion-roughness-metallic) is bound per slot
						const TCHAR* TextureParams[3] = { TEXT("BaseColorTex"), TEXT("NormalTex"), TEXT("ORMTex") };
						const TCHAR* TextureKinds[3] = { TEXT("BC"), TEXT("N"), TEXT("ORM") };
						for (int32 TexIdx = 0; TexIdx < 3; ++TexIdx)
						{
							UTexture* BoundTexture = nullptr;
							const bool bHasParam = SlotMat->GetTextureParameterValue(FMaterialParameterInfo(TextureParams[TexIdx]), BoundTexture);
							if (TestTrue(FString::Printf(TEXT("%s exposes %s"), ExpectedDartMaterialNames[SlotIdx], TextureParams[TexIdx]), bHasParam)
								&& TestNotNull(FString::Printf(TEXT("%s binds a %s texture"), ExpectedDartMaterialNames[SlotIdx], TextureKinds[TexIdx]), BoundTexture))
							{
								TestEqual(
									FString::Printf(TEXT("%s %s texture name"), ExpectedDartMaterialNames[SlotIdx], TextureKinds[TexIdx]),
									BoundTexture->GetName(),
									FString::Printf(TEXT("T_Dart_Atlas_%s"), TextureKinds[TexIdx]));
							}
						}
					}
				}
				TestEqual(TEXT("SKM_Dart has 6 distinct M_Dart_* materials"), DistinctMaterialNames.Num(), 6);
			}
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
		TestEqual(TEXT("DA_AnimSet_Humanoid keeps 19 authored clips"), HumanoidSet->Clips.Num(), static_cast<int32>(UE_ARRAY_COUNT(AllHumanoidCues)));
		TestNull(TEXT("DA_AnimSet_Humanoid FieldIdleFidgetClip remains unset"), HumanoidSet->ResolveFieldIdleFidgetClip());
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

		const EBattleAnimCue AllDartBattleCues[] = {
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
			EBattleAnimCue::DefeatCollapse,
			EBattleAnimCue::SlashSpin,
			EBattleAnimCue::SlashThrust,
			EBattleAnimCue::SlashUppercut,
			EBattleAnimCue::SlashLeapSlam,
			EBattleAnimCue::SlashKick
		};
		TestEqual(TEXT("DA_AnimSet_Dart has all 24 authored battle clips"), DartSet->Clips.Num(), static_cast<int32>(UE_ARRAY_COUNT(AllDartBattleCues)));
		for (EBattleAnimCue Cue : AllDartBattleCues)
		{
			TestTrue(FString::Printf(TEXT("Dart Clips contains cue %d"), static_cast<int32>(Cue)), DartSet->Clips.Contains(Cue));
			UAnimSequence* Clip = DartSet->ResolveClip(Cue);
			if (TestNotNull(FString::Printf(TEXT("Dart cue %d resolved"), static_cast<int32>(Cue)), Clip))
			{
				TestTrue(FString::Printf(TEXT("Dart cue %d duration positive"), static_cast<int32>(Cue)), Clip->GetPlayLength() > 0.1f);
				if (DartMesh && Clip->GetSkeleton())
				{
					TestTrue(
						FString::Printf(TEXT("Dart cue %d compatible with SKM_Dart"), static_cast<int32>(Cue)),
						Clip->GetSkeleton()->IsCompatibleMesh(DartMesh));
				}
			}
		}

		struct FExpectedDartFieldClip
		{
			const TCHAR* Label;
			const TCHAR* ExpectedSuffix;
			UAnimSequence* Clip;
		};
		const FExpectedDartFieldClip DartFieldClips[] = {
			{ TEXT("FieldIdle"), TEXT("Anim_FieldIdle"), DartSet->ResolveFieldIdleClip() },
			{ TEXT("FieldIdleFidget"), TEXT("Anim_FieldIdleFidget"), DartSet->ResolveFieldIdleFidgetClip() },
			{ TEXT("FieldWalk"), TEXT("Anim_FieldWalk"), DartSet->ResolveFieldWalkClip() },
			{ TEXT("FieldRun"), TEXT("Anim_FieldRun"), DartSet->ResolveFieldRunClip() }
		};
		for (const FExpectedDartFieldClip& FieldRow : DartFieldClips)
		{
			if (TestNotNull(FString::Printf(TEXT("DA_AnimSet_Dart resolves %s"), FieldRow.Label), FieldRow.Clip))
			{
				TestTrue(
					FString::Printf(TEXT("DA_AnimSet_Dart %s clip name ends with %s"), FieldRow.Label, FieldRow.ExpectedSuffix),
					FieldRow.Clip->GetName().EndsWith(FieldRow.ExpectedSuffix));
				TestTrue(
					FString::Printf(TEXT("DA_AnimSet_Dart %s duration positive"), FieldRow.Label),
					FieldRow.Clip->GetPlayLength() > 0.1f);
				if (DartMesh && FieldRow.Clip->GetSkeleton())
				{
					TestTrue(
						FString::Printf(TEXT("DA_AnimSet_Dart %s compatible with SKM_Dart"), FieldRow.Label),
						FieldRow.Clip->GetSkeleton()->IsCompatibleMesh(DartMesh));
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

		const UCombatantDefinition* DartHero = LoadObject<UCombatantDefinition>(
			nullptr,
			TEXT("/Game/Battle/Heroes/DA_Hero_Dart.DA_Hero_Dart"));
		if (TestNotNull(TEXT("DA_Hero_Dart loaded"), DartHero))
		{
			TestEqual(TEXT("DA_Hero_Dart CombatantId"), DartHero->CombatantId, FName(TEXT("Dart")));
			TestEqual(TEXT("DA_Hero_Dart DisplayName"), DartHero->DisplayName.ToString(), FString(TEXT("Dart")));
			TestTrue(TEXT("DA_Hero_Dart uses authored mesh materials"), DartHero->Visual.bUseAuthoredMeshMaterials);
			TestEqual(TEXT("DA_Hero_Dart wired to DA_AnimSet_Dart"), DartHero->Visual.ResolveAnimSet(), const_cast<UCombatantAnimSet*>(DartSet));
		}

		const UCombatantDefinition* RetiredHero = AscendantAnimData::ResolveSoftAssetQuietly(
			TSoftObjectPtr<UCombatantDefinition>(FSoftObjectPath(TEXT("/Game/Battle/Heroes/DA_Hero_Rhen.DA_Hero_Rhen"))));
		TestNull(TEXT("Retired DA_Hero_Rhen returns nullptr"), RetiredHero);
		TestFalse(TEXT("Retired DA_Hero_Rhen package removed"), FPackageName::DoesPackageExist(TEXT("/Game/Battle/Heroes/DA_Hero_Rhen")));

		for (int32 HeroIdx = 0; HeroIdx < Encounter->Party.Num(); ++HeroIdx)
		{
			const UCombatantDefinition* Hero = Encounter->Party[HeroIdx];
			if (!Hero)
			{
				continue;
			}
			const UCombatantAnimSet* ExpectedAnimSet = (HeroIdx == 0) ? DartSet : HumanoidSet;
			TestEqual(FString::Printf(TEXT("Hero %d wired to expected anim set"), HeroIdx), Hero->Visual.ResolveAnimSet(), const_cast<UCombatantAnimSet*>(ExpectedAnimSet));
			TestEqual(FString::Printf(TEXT("Hero %d bUseAuthoredMeshMaterials"), HeroIdx), Hero->Visual.bUseAuthoredMeshMaterials, HeroIdx == 0);
			TestNotNull(FString::Printf(TEXT("Hero %d resolves signature weapon"), HeroIdx), Hero->Visual.ResolveWeaponMesh());
			TestEqual(FString::Printf(TEXT("Hero %d uses weapon_r socket"), HeroIdx), Hero->Visual.WeaponSocketName, FName(TEXT("weapon_r")));
		}

		if (TestEqual(TEXT("Prologue has 3 party members"), Encounter->Party.Num(), 3)
			&& Encounter->Party[0] && Encounter->Party[1] && Encounter->Party[2])
		{
			TestEqual(TEXT("Party[0] is Dart"), Encounter->Party[0]->CombatantId, FName(TEXT("Dart")));
			TestEqual(TEXT("Party[0] DisplayName is Dart"), Encounter->Party[0]->DisplayName.ToString(), FString(TEXT("Dart")));
			TestEqual(TEXT("Dart equips Broadblade"), Encounter->Party[0]->Visual.ResolveWeaponMesh(), const_cast<UStaticMesh*>(Broadblade));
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
			TEXT("/Game/Cinematics/LS_Ascend_Dart.LS_Ascend_Dart"),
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

		const ULevelSequence* RetiredSeq = AscendantAnimData::ResolveSoftAssetQuietly(
			TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Cinematics/LS_Ascend_Rhen.LS_Ascend_Rhen"))));
		TestNull(TEXT("Retired LS_Ascend_Rhen returns nullptr"), RetiredSeq);
		TestFalse(TEXT("Retired LS_Ascend_Rhen package removed"), FPackageName::DoesPackageExist(TEXT("/Game/Cinematics/LS_Ascend_Rhen")));

		TestEqual(TEXT("JuiceTheme links LS_Ascend_Default"), JuiceTheme->ResolveDefaultAscendSequence(), LoadedSeqs[0]);
		if (TestEqual(TEXT("Prologue has 3 party members for Ascend sequences"), Encounter->Party.Num(), 3)
			&& Encounter->Party[0] && Encounter->Party[1] && Encounter->Party[2])
		{
			TestEqual(TEXT("Dart links LS_Ascend_Dart"), Encounter->Party[0]->ResolveAscendSequence(), LoadedSeqs[1]);
			TestEqual(TEXT("Iselle links LS_Ascend_Iselle"), Encounter->Party[1]->ResolveAscendSequence(), LoadedSeqs[2]);
			TestEqual(TEXT("Brannoc links LS_Ascend_Brannoc"), Encounter->Party[2]->ResolveAscendSequence(), LoadedSeqs[3]);
		}
	});

	It(TEXT("loads DA_Campaign_Sanctum six consumables six spells thirteen Chain Strikes elemental affinities and four escalating encounters valid through Lv 10"), [this]()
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
		TestEqual(TEXT("Campaign has 4 escalating encounters"), Campaign->Encounters.Num(), 4);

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
			{ TEXT("Dart"), 60, EBattleElementType::Ember, 0, 1 },
			{ TEXT("Iselle"), 80, EBattleElementType::Gale, 2, 3 },
			{ TEXT("Brannoc"), 55, EBattleElementType::Stone, 4, 5 }
		};

		int32 TotalCampaignChains = 0;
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
			TotalCampaignChains += Entry.ChainUnlocks.Num();
			if (HeroIdx == 0)
			{
				TestEqual(TEXT("Campaign hero 0 (Dart) has 7 Chain Strike unlocks"), Entry.ChainUnlocks.Num(), 7);
				if (Entry.ChainUnlocks.Num() == 7)
				{
					const int32 ExpectedDartUnlockLevels[7] = { 1, 2, 4, 6, 8, 9, 10 };
					const TCHAR* ExpectedDartChainIds[7] = {
						TEXT("DoubleSlash"),
						TEXT("Volcano"),
						TEXT("BurningRush"),
						TEXT("CrushDance"),
						TEXT("MadnessHero"),
						TEXT("MoonStrike"),
						TEXT("BlazingDynamo")
					};
					for (int32 UnlockIdx = 0; UnlockIdx < 7; ++UnlockIdx)
					{
						TestEqual(
							FString::Printf(TEXT("Dart Chain %d unlocks at Lv %d"), UnlockIdx, ExpectedDartUnlockLevels[UnlockIdx]),
							Entry.ChainUnlocks[UnlockIdx].UnlockLevel,
							ExpectedDartUnlockLevels[UnlockIdx]);
						if (TestNotNull(FString::Printf(TEXT("Dart Chain %d asset valid"), UnlockIdx), Entry.ChainUnlocks[UnlockIdx].ChainStrike.Get()))
						{
							TestEqual(
								FString::Printf(TEXT("Dart Chain %d ChainId"), UnlockIdx),
								Entry.ChainUnlocks[UnlockIdx].ChainStrike->ChainId,
								FName(ExpectedDartChainIds[UnlockIdx]));
						}
					}
				}
			}
			else
			{
				TestEqual(FString::Printf(TEXT("Campaign hero %d has 3 Chain Strike unlocks"), HeroIdx), Entry.ChainUnlocks.Num(), 3);
				if (Entry.ChainUnlocks.Num() == 3)
				{
					TestEqual(TEXT("Chain 0 unlocks at Lv 1"), Entry.ChainUnlocks[0].UnlockLevel, 1);
					TestEqual(TEXT("Chain 1 unlocks at Lv 2"), Entry.ChainUnlocks[1].UnlockLevel, 2);
					TestEqual(TEXT("Chain 2 unlocks at Lv 4"), Entry.ChainUnlocks[2].UnlockLevel, 4);
				}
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
		TestEqual(TEXT("Campaign defines 13 total Chain Strikes across 3 heroes"), TotalCampaignChains, 13);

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

		// Validate all encounters across Dart's unlock levels through Lv 10 with Timing Assist on and off
		const int32 TestLevels[] = { 1, 2, 3, 4, 6, 8, 9, 10 };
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

	It(TEXT("loads all 14 Sanctum gear assets and validates geared Lv 1 to Lv 10 setups"), [this]()
	{
		const UCampaignDefinition* Campaign = LoadObject<UCampaignDefinition>(
			nullptr,
			TEXT("/Game/Battle/Campaign/DA_Campaign_Sanctum.DA_Campaign_Sanctum"));
		if (!TestNotNull(TEXT("DA_Campaign_Sanctum loaded"), Campaign))
		{
			return;
		}

#if WITH_EDITOR
		{
			FDataValidationContext CampaignValidation;
			TestEqual(
				TEXT("DA_Campaign_Sanctum passes IsDataValid"),
				Campaign->IsDataValid(CampaignValidation),
				EDataValidationResult::Valid);
		}
#endif

		struct FExpectedGearRow
		{
			const TCHAR* AssetPath;
			const TCHAR* GearId;
			EBattleGearSlotType Slot;
			const TCHAR* RestrictedHeroId;
			int32 BonusMaxHP;
			int32 BonusAttack;
			int32 BonusDefense;
			int32 BonusSpeed;
			int32 BonusMaxMP;
			EBattleElementType WardElement;
			EBattleStatusType ImmuneStatus;
			float SpiritGainBonus;
			float SpellPowerBonus;
			bool bOverrideWeaponTint;
			FLinearColor WeaponTint;
		};

		const FExpectedGearRow ExpectedGear[] = {
			{ TEXT("/Game/Battle/Gear/DA_Gear_IronBroadblade.DA_Gear_IronBroadblade"), TEXT("IronBroadblade"), EBattleGearSlotType::Weapon, TEXT("Dart"), 0, 0, 0, 0, 0, EBattleElementType::None, EBattleStatusType::None, 0.0f, 0.0f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_ZephyrFoil.DA_Gear_ZephyrFoil"), TEXT("ZephyrFoil"), EBattleGearSlotType::Weapon, TEXT("Iselle"), 0, 0, 0, 0, 0, EBattleElementType::None, EBattleStatusType::None, 0.0f, 0.0f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_QuarryMaul.DA_Gear_QuarryMaul"), TEXT("QuarryMaul"), EBattleGearSlotType::Weapon, TEXT("Brannoc"), 0, 0, 0, 0, 0, EBattleElementType::None, EBattleStatusType::None, 0.0f, 0.0f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_WayfarerBrigandine.DA_Gear_WayfarerBrigandine"), TEXT("WayfarerBrigandine"), EBattleGearSlotType::Armor, nullptr, 0, 0, 0, 0, 0, EBattleElementType::None, EBattleStatusType::None, 0.0f, 0.0f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_VanguardCrest.DA_Gear_VanguardCrest"), TEXT("VanguardCrest"), EBattleGearSlotType::Relic, nullptr, 0, 0, 0, 2, 0, EBattleElementType::None, EBattleStatusType::None, 0.25f, 0.0f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_CinderwardTalisman.DA_Gear_CinderwardTalisman"), TEXT("CinderwardTalisman"), EBattleGearSlotType::Relic, nullptr, 0, 0, 4, 0, 0, EBattleElementType::Ember, EBattleStatusType::Burn, 0.0f, 0.0f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_IronwillAnklet.DA_Gear_IronwillAnklet"), TEXT("IronwillAnklet"), EBattleGearSlotType::Relic, nullptr, 40, 0, 6, 0, 0, EBattleElementType::None, EBattleStatusType::Sunder, 0.0f, 0.0f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_StonewardHauberk.DA_Gear_StonewardHauberk"), TEXT("StonewardHauberk"), EBattleGearSlotType::Armor, nullptr, 50, 0, 8, 0, 0, EBattleElementType::Stone, EBattleStatusType::None, 0.0f, 0.0f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_SunforgedBroadblade.DA_Gear_SunforgedBroadblade"), TEXT("SunforgedBroadblade"), EBattleGearSlotType::Weapon, TEXT("Dart"), 40, 14, 0, 0, 0, EBattleElementType::None, EBattleStatusType::None, 0.10f, 0.0f, true, FLinearColor(1.00f, 0.72f, 0.22f, 1.0f) },
			{ TEXT("/Game/Battle/Gear/DA_Gear_AethergraceLance.DA_Gear_AethergraceLance"), TEXT("AethergraceLance"), EBattleGearSlotType::Weapon, TEXT("Iselle"), 0, 11, 0, 3, 20, EBattleElementType::None, EBattleStatusType::None, 0.0f, 0.0f, true, FLinearColor(0.26f, 0.96f, 0.84f, 1.0f) },
			{ TEXT("/Game/Battle/Gear/DA_Gear_StarweaverCharm.DA_Gear_StarweaverCharm"), TEXT("StarweaverCharm"), EBattleGearSlotType::Relic, nullptr, 0, 0, 0, 0, 25, EBattleElementType::None, EBattleStatusType::None, 0.0f, 0.25f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_MonolithWarhammer.DA_Gear_MonolithWarhammer"), TEXT("MonolithWarhammer"), EBattleGearSlotType::Weapon, TEXT("Brannoc"), 60, 18, 6, 0, 0, EBattleElementType::None, EBattleStatusType::None, 0.0f, 0.0f, true, FLinearColor(0.96f, 0.58f, 0.18f, 1.0f) },
			{ TEXT("/Game/Battle/Gear/DA_Gear_AstralAegisPlate.DA_Gear_AstralAegisPlate"), TEXT("AstralAegisPlate"), EBattleGearSlotType::Armor, nullptr, 80, 0, 12, 0, 15, EBattleElementType::Astral, EBattleStatusType::None, 0.0f, 0.0f, false, FLinearColor::White },
			{ TEXT("/Game/Battle/Gear/DA_Gear_AstralCrown.DA_Gear_AstralCrown"), TEXT("AstralCrown"), EBattleGearSlotType::Relic, nullptr, 50, 6, 6, 2, 20, EBattleElementType::None, EBattleStatusType::None, 0.25f, 0.25f, false, FLinearColor::White }
		};

		TestEqual(TEXT("Campaign GearCatalog has 14 assets"), Campaign->GearCatalog.Num(), 14);

		TMap<FName, const UBattleGearDefinition*> LoadedGearMap;
		for (const FExpectedGearRow& Row : ExpectedGear)
		{
			const UBattleGearDefinition* Gear = LoadObject<UBattleGearDefinition>(nullptr, Row.AssetPath);
			if (!TestNotNull(FString::Printf(TEXT("Gear loaded: %s"), Row.GearId), Gear))
			{
				continue;
			}
			LoadedGearMap.Add(FName(Row.GearId), Gear);

#if WITH_EDITOR
			FDataValidationContext GearValidation;
			TestEqual(
				FString::Printf(TEXT("Gear %s passes IsDataValid"), Row.GearId),
				Gear->IsDataValid(GearValidation),
				EDataValidationResult::Valid);
#endif

			TestEqual(FString::Printf(TEXT("Gear %s GearId"), Row.GearId), Gear->EffectiveId(), FName(Row.GearId));
			TestFalse(FString::Printf(TEXT("Gear %s DisplayName non-empty"), Row.GearId), Gear->DisplayName.IsEmpty());
			TestFalse(FString::Printf(TEXT("Gear %s Description non-empty"), Row.GearId), Gear->Description.IsEmpty());
			TestEqual(FString::Printf(TEXT("Gear %s Slot"), Row.GearId), Gear->Slot, Row.Slot);
			const FName ExpectedRestrictedHero = Row.RestrictedHeroId ? FName(Row.RestrictedHeroId) : NAME_None;
			TestEqual(FString::Printf(TEXT("Gear %s RestrictedHeroId"), Row.GearId), Gear->RestrictedHeroId, ExpectedRestrictedHero);
			TestEqual(FString::Printf(TEXT("Gear %s BonusMaxHP"), Row.GearId), Gear->BonusMaxHP, Row.BonusMaxHP);
			TestEqual(FString::Printf(TEXT("Gear %s BonusAttack"), Row.GearId), Gear->BonusAttack, Row.BonusAttack);
			TestEqual(FString::Printf(TEXT("Gear %s BonusDefense"), Row.GearId), Gear->BonusDefense, Row.BonusDefense);
			TestEqual(FString::Printf(TEXT("Gear %s BonusSpeed"), Row.GearId), Gear->BonusSpeed, Row.BonusSpeed);
			TestEqual(FString::Printf(TEXT("Gear %s BonusMaxMP"), Row.GearId), Gear->BonusMaxMP, Row.BonusMaxMP);
			TestEqual(FString::Printf(TEXT("Gear %s WardElement"), Row.GearId), Gear->WardElement, Row.WardElement);
			TestEqual(FString::Printf(TEXT("Gear %s ImmuneStatus"), Row.GearId), Gear->ImmuneStatus, Row.ImmuneStatus);
			TestNearlyEqual(FString::Printf(TEXT("Gear %s SpiritGainBonus"), Row.GearId), Gear->SpiritGainBonus, Row.SpiritGainBonus, 1e-4f);
			TestNearlyEqual(FString::Printf(TEXT("Gear %s SpellPowerBonus"), Row.GearId), Gear->SpellPowerBonus, Row.SpellPowerBonus, 1e-4f);
			TestEqual(FString::Printf(TEXT("Gear %s bOverrideWeaponTint"), Row.GearId), Gear->bOverrideWeaponTint, Row.bOverrideWeaponTint);
			if (Row.bOverrideWeaponTint)
			{
				TestNearlyEqual(FString::Printf(TEXT("Gear %s WeaponTint R"), Row.GearId), Gear->WeaponTint.R, Row.WeaponTint.R, 1e-3f);
				TestNearlyEqual(FString::Printf(TEXT("Gear %s WeaponTint G"), Row.GearId), Gear->WeaponTint.G, Row.WeaponTint.G, 1e-3f);
				TestNearlyEqual(FString::Printf(TEXT("Gear %s WeaponTint B"), Row.GearId), Gear->WeaponTint.B, Row.WeaponTint.B, 1e-3f);
			}
			TestEqual(
				FString::Printf(TEXT("Campaign resolves gear %s"), Row.GearId),
				Campaign->FindGearDefinition(FName(Row.GearId)),
				Gear);
		}

		// StartingArmory contains 1x VanguardCrest
		if (TestEqual(TEXT("StartingArmory has 1 entry"), Campaign->StartingArmory.Num(), 1))
		{
			TestEqual(
				TEXT("StartingArmory[0] is VanguardCrest"),
				static_cast<const UBattleGearDefinition*>(Campaign->StartingArmory[0].Gear.Get()),
				LoadedGearMap.FindRef(TEXT("VanguardCrest")));
			TestEqual(TEXT("StartingArmory[0] quantity is 1"), Campaign->StartingArmory[0].Quantity, 1);
		}

		// Heroes 0/1/2 starter gear
		if (TestEqual(TEXT("Campaign has 3 heroes for starter gear"), Campaign->Heroes.Num(), 3))
		{
			const UBattleGearDefinition* Wayfarer = LoadedGearMap.FindRef(TEXT("WayfarerBrigandine"));
			TestEqual(TEXT("Dart StarterWeapon is IronBroadblade"), static_cast<const UBattleGearDefinition*>(Campaign->Heroes[0].StarterWeapon.Get()), LoadedGearMap.FindRef(TEXT("IronBroadblade")));
			TestEqual(TEXT("Dart StarterArmor is WayfarerBrigandine"), static_cast<const UBattleGearDefinition*>(Campaign->Heroes[0].StarterArmor.Get()), Wayfarer);
			TestNull(TEXT("Dart StarterRelic is null"), Campaign->Heroes[0].StarterRelic.Get());

			TestEqual(TEXT("Iselle StarterWeapon is ZephyrFoil"), static_cast<const UBattleGearDefinition*>(Campaign->Heroes[1].StarterWeapon.Get()), LoadedGearMap.FindRef(TEXT("ZephyrFoil")));
			TestEqual(TEXT("Iselle StarterArmor is WayfarerBrigandine"), static_cast<const UBattleGearDefinition*>(Campaign->Heroes[1].StarterArmor.Get()), Wayfarer);
			TestNull(TEXT("Iselle StarterRelic is null"), Campaign->Heroes[1].StarterRelic.Get());

			TestEqual(TEXT("Brannoc StarterWeapon is QuarryMaul"), static_cast<const UBattleGearDefinition*>(Campaign->Heroes[2].StarterWeapon.Get()), LoadedGearMap.FindRef(TEXT("QuarryMaul")));
			TestEqual(TEXT("Brannoc StarterArmor is WayfarerBrigandine"), static_cast<const UBattleGearDefinition*>(Campaign->Heroes[2].StarterArmor.Get()), Wayfarer);
			TestNull(TEXT("Brannoc StarterRelic is null"), Campaign->Heroes[2].StarterRelic.Get());
		}

		// Encounters 0/1/2/3 first-clear gear drops (2 each for 0/1/2, 1 for 3 SanctumSovereign)
		if (TestEqual(TEXT("Campaign has 4 encounters for first-clear gear"), Campaign->Encounters.Num(), 4))
		{
			if (TestEqual(TEXT("Enc 0 has 2 first-clear gear drops"), Campaign->Encounters[0].FirstClearGearDrops.Num(), 2))
			{
				TestEqual(TEXT("Enc 0 drop 0 is CinderwardTalisman"), static_cast<const UBattleGearDefinition*>(Campaign->Encounters[0].FirstClearGearDrops[0].Get()), LoadedGearMap.FindRef(TEXT("CinderwardTalisman")));
				TestEqual(TEXT("Enc 0 drop 1 is IronwillAnklet"), static_cast<const UBattleGearDefinition*>(Campaign->Encounters[0].FirstClearGearDrops[1].Get()), LoadedGearMap.FindRef(TEXT("IronwillAnklet")));
			}
			if (TestEqual(TEXT("Enc 1 has 2 first-clear gear drops"), Campaign->Encounters[1].FirstClearGearDrops.Num(), 2))
			{
				TestEqual(TEXT("Enc 1 drop 0 is SunforgedBroadblade"), static_cast<const UBattleGearDefinition*>(Campaign->Encounters[1].FirstClearGearDrops[0].Get()), LoadedGearMap.FindRef(TEXT("SunforgedBroadblade")));
				TestEqual(TEXT("Enc 1 drop 1 is AethergraceLance"), static_cast<const UBattleGearDefinition*>(Campaign->Encounters[1].FirstClearGearDrops[1].Get()), LoadedGearMap.FindRef(TEXT("AethergraceLance")));
			}
			if (TestEqual(TEXT("Enc 2 has 2 first-clear gear drops"), Campaign->Encounters[2].FirstClearGearDrops.Num(), 2))
			{
				TestEqual(TEXT("Enc 2 drop 0 is MonolithWarhammer"), static_cast<const UBattleGearDefinition*>(Campaign->Encounters[2].FirstClearGearDrops[0].Get()), LoadedGearMap.FindRef(TEXT("MonolithWarhammer")));
				TestEqual(TEXT("Enc 2 drop 1 is AstralAegisPlate"), static_cast<const UBattleGearDefinition*>(Campaign->Encounters[2].FirstClearGearDrops[1].Get()), LoadedGearMap.FindRef(TEXT("AstralAegisPlate")));
			}
			TestEqual(TEXT("Enc 3 EncounterId is SanctumSovereign"), Campaign->Encounters[3].EncounterId, FName(TEXT("SanctumSovereign")));
			if (TestEqual(TEXT("Enc 3 has 1 first-clear gear drop"), Campaign->Encounters[3].FirstClearGearDrops.Num(), 1))
			{
				TestEqual(TEXT("Enc 3 drop 0 is AstralCrown"), static_cast<const UBattleGearDefinition*>(Campaign->Encounters[3].FirstClearGearDrops[0].Get()), LoadedGearMap.FindRef(TEXT("AstralCrown")));
			}
		}

		TArray<FHeroCampaignSpec> HeroSpecs;
		TArray<FBattleItemSpec> ItemCatalog;
		TArray<FBattleInventorySlot> StartInv;
		TArray<FEncounterCampaignSpec> EncSpecs;
		TArray<FBattleGearSpec> GearCatalog;
		TArray<FBattleArmorySlot> StartArmory;
		Campaign->BuildCoreSpecs(HeroSpecs, ItemCatalog, StartInv, EncSpecs, GearCatalog, StartArmory);

		if (!TestEqual(TEXT("GearCatalog has 14 entries"), GearCatalog.Num(), 14)
			|| !TestEqual(TEXT("HeroSpecs has 3 entries"), HeroSpecs.Num(), 3))
		{
			return;
		}

		// Starter gear keeps Lv 1 baseline stats 420/60, 330/80, 520/55
		const FCampaignState BaselineState = FBattleProgression::MakeInitialState(HeroSpecs, StartInv, GearCatalog, StartArmory);
		const int32 ExpectedLv1HP[3] = { 420, 330, 520 };
		const int32 ExpectedLv1MP[3] = { 60, 80, 55 };
		for (int32 H = 0; H < 3; ++H)
		{
			const FCombatantStats Eff = FBattleProgression::ComputeEffectiveStats(
				HeroSpecs[H].BaseStats, 1, BaselineState.Party[H].EquippedGear, GearCatalog);
			TestEqual(FString::Printf(TEXT("Hero %d Lv 1 baseline MaxHP"), H), Eff.MaxHP, ExpectedLv1HP[H]);
			TestEqual(FString::Printf(TEXT("Hero %d Lv 1 baseline MaxMP"), H), Eff.MaxMP, ExpectedLv1MP[H]);
		}

		// Validate upgraded endgame gear builds cleanly at Lv 1 and Lv 10 across all encounters
		const int32 GearedLevels[] = { 1, 10 };
		for (int32 TestLv : GearedLevels)
		{
			FCampaignState GearedState = FBattleProgression::MakeInitialState(HeroSpecs, StartInv, GearCatalog, StartArmory);
			const FName EndgameDrops[] = {
				TEXT("SunforgedBroadblade"),
				TEXT("AstralAegisPlate"),
				TEXT("CinderwardTalisman"),
				TEXT("AethergraceLance"),
				TEXT("StonewardHauberk"),
				TEXT("StarweaverCharm"),
				TEXT("MonolithWarhammer"),
				TEXT("IronwillAnklet")
			};
			for (const FName& GearId : EndgameDrops)
			{
				FBattleProgression::AddGearToArmory(GearedState.Armory, GearId, 1);
			}

			TestTrue(TEXT("Equip Dart SunforgedBroadblade"), FBattleProgression::EquipGear(GearedState, HeroSpecs, GearCatalog, 0, EBattleGearSlot::Weapon, TEXT("SunforgedBroadblade")));
			TestTrue(TEXT("Equip Dart AstralAegisPlate"), FBattleProgression::EquipGear(GearedState, HeroSpecs, GearCatalog, 0, EBattleGearSlot::Armor, TEXT("AstralAegisPlate")));
			TestTrue(TEXT("Equip Dart CinderwardTalisman"), FBattleProgression::EquipGear(GearedState, HeroSpecs, GearCatalog, 0, EBattleGearSlot::Relic, TEXT("CinderwardTalisman")));

			TestTrue(TEXT("Equip Iselle AethergraceLance"), FBattleProgression::EquipGear(GearedState, HeroSpecs, GearCatalog, 1, EBattleGearSlot::Weapon, TEXT("AethergraceLance")));
			TestTrue(TEXT("Equip Iselle StonewardHauberk"), FBattleProgression::EquipGear(GearedState, HeroSpecs, GearCatalog, 1, EBattleGearSlot::Armor, TEXT("StonewardHauberk")));
			TestTrue(TEXT("Equip Iselle StarweaverCharm"), FBattleProgression::EquipGear(GearedState, HeroSpecs, GearCatalog, 1, EBattleGearSlot::Relic, TEXT("StarweaverCharm")));

			TestTrue(TEXT("Equip Brannoc MonolithWarhammer"), FBattleProgression::EquipGear(GearedState, HeroSpecs, GearCatalog, 2, EBattleGearSlot::Weapon, TEXT("MonolithWarhammer")));
			TestTrue(TEXT("Equip Brannoc WayfarerBrigandine"), FBattleProgression::EquipGear(GearedState, HeroSpecs, GearCatalog, 2, EBattleGearSlot::Armor, TEXT("WayfarerBrigandine")));
			TestTrue(TEXT("Equip Brannoc IronwillAnklet"), FBattleProgression::EquipGear(GearedState, HeroSpecs, GearCatalog, 2, EBattleGearSlot::Relic, TEXT("IronwillAnklet")));

			for (int32 H = 0; H < 3; ++H)
			{
				GearedState.Party[H].Level = TestLv;
				GearedState.Party[H].XP = FBattleProgression::XPForLevel(TestLv);
				const FCombatantStats EffStats = FBattleProgression::ComputeEffectiveStats(
					HeroSpecs[H].BaseStats, TestLv, GearedState.Party[H].EquippedGear, GearCatalog);
				GearedState.Party[H].CurrentHP = EffStats.MaxHP;
				GearedState.Party[H].CurrentMP = EffStats.MaxMP;
			}

			for (int32 EncIdx = 0; EncIdx < Campaign->Encounters.Num(); ++EncIdx)
			{
				const UBattleEncounterDefinition* Enc = Campaign->Encounters[EncIdx].Encounter;
				if (!TestNotNull(TEXT("Encounter pointer valid"), Enc))
				{
					continue;
				}
				FBattleSettings Settings;
				Settings.Seed = 31 + EncIdx;
				Settings.bTimingAssist = false;
				FBattleSetup Setup;
				TArray<FString> Errors;
				TestTrue(
					FString::Printf(TEXT("Geared Enc %d valid at Lv %d"), EncIdx, TestLv),
					FBattleSetupBuilder::BuildForCampaign(*Enc, *Campaign, GearedState, Settings, Setup, Errors));
				TestEqual(
					FString::Printf(TEXT("Geared Enc %d Lv %d zero errors"), EncIdx, TestLv),
					Errors.Num(),
					0);

				// Verify geared stats & passives propagated into FCombatantSetup on first encounter
				if (EncIdx == 0 && Setup.Combatants.Num() >= 3)
				{
					const FCombatantSetup& DartSetup = Setup.Combatants[0];
					const FCombatantSetup& IselleSetup = Setup.Combatants[1];
					const FCombatantSetup& BrannocSetup = Setup.Combatants[2];

					const FCombatantStats DartScaled = FBattleProgression::ComputeScaledStats(HeroSpecs[0].BaseStats, TestLv);
					TestEqual(FString::Printf(TEXT("Dart geared MaxHP at Lv %d"), TestLv), DartSetup.Stats.MaxHP, DartScaled.MaxHP + 120);
					TestEqual(FString::Printf(TEXT("Dart geared Attack at Lv %d"), TestLv), DartSetup.Stats.Attack, DartScaled.Attack + 14);
					TestEqual(FString::Printf(TEXT("Dart geared Defense at Lv %d"), TestLv), DartSetup.Stats.Defense, DartScaled.Defense + 16);
					TestEqual(FString::Printf(TEXT("Dart geared MaxMP at Lv %d"), TestLv), DartSetup.Stats.MaxMP, DartScaled.MaxMP + 15);
					TestTrue(TEXT("Dart geared wards Astral"), DartSetup.Passives.HasElementWard(EBattleElement::Astral));
					TestTrue(TEXT("Dart geared wards Ember"), DartSetup.Passives.HasElementWard(EBattleElement::Ember));
					TestTrue(TEXT("Dart geared immune Burn"), DartSetup.Passives.IsImmuneToStatus(EBattleStatus::Burn));
					TestNearlyEqual(TEXT("Dart geared SpiritGainMultiplier"), DartSetup.Passives.SpiritGainMultiplier, 1.10f, 1e-4f);

					const FCombatantStats IselleScaled = FBattleProgression::ComputeScaledStats(HeroSpecs[1].BaseStats, TestLv);
					TestEqual(FString::Printf(TEXT("Iselle geared MaxHP at Lv %d"), TestLv), IselleSetup.Stats.MaxHP, IselleScaled.MaxHP + 50);
					TestEqual(FString::Printf(TEXT("Iselle geared Attack at Lv %d"), TestLv), IselleSetup.Stats.Attack, IselleScaled.Attack + 11);
					TestEqual(FString::Printf(TEXT("Iselle geared Defense at Lv %d"), TestLv), IselleSetup.Stats.Defense, IselleScaled.Defense + 8);
					TestEqual(FString::Printf(TEXT("Iselle geared Speed at Lv %d"), TestLv), IselleSetup.Stats.Speed, IselleScaled.Speed + 3);
					TestEqual(FString::Printf(TEXT("Iselle geared MaxMP at Lv %d"), TestLv), IselleSetup.Stats.MaxMP, IselleScaled.MaxMP + 45);
					TestTrue(TEXT("Iselle geared wards Stone"), IselleSetup.Passives.HasElementWard(EBattleElement::Stone));
					TestNearlyEqual(TEXT("Iselle geared SpellPowerMultiplier"), IselleSetup.Passives.SpellPowerMultiplier, 1.25f, 1e-4f);

					const FCombatantStats BrannocScaled = FBattleProgression::ComputeScaledStats(HeroSpecs[2].BaseStats, TestLv);
					TestEqual(FString::Printf(TEXT("Brannoc geared MaxHP at Lv %d"), TestLv), BrannocSetup.Stats.MaxHP, BrannocScaled.MaxHP + 100);
					TestEqual(FString::Printf(TEXT("Brannoc geared Attack at Lv %d"), TestLv), BrannocSetup.Stats.Attack, BrannocScaled.Attack + 18);
					TestEqual(FString::Printf(TEXT("Brannoc geared Defense at Lv %d"), TestLv), BrannocSetup.Stats.Defense, BrannocScaled.Defense + 12);
					TestTrue(TEXT("Brannoc geared immune Sunder"), BrannocSetup.Passives.IsImmuneToStatus(EBattleStatus::Sunder));
				}
			}
		}
	});

	It(TEXT("loads DA_Enemy_SanctumSovereign 3 phases DA_Encounter_SanctumSovereign and validates geared Lv 5 to Lv 10 finale"), [this]()
	{
		const UEnemyDefinition* Sovereign = LoadObject<UEnemyDefinition>(
			nullptr,
			TEXT("/Game/Battle/Enemies/DA_Enemy_SanctumSovereign.DA_Enemy_SanctumSovereign"));
		if (!TestNotNull(TEXT("DA_Enemy_SanctumSovereign loaded"), Sovereign))
		{
			return;
		}

		TestEqual(TEXT("Sovereign EnemyId"), Sovereign->EnemyId, FName(TEXT("SanctumSovereign")));
		TestEqual(TEXT("Sovereign DisplayName"), Sovereign->DisplayName.ToString(), FString(TEXT("Sanctum Sovereign")));
		TestEqual(TEXT("Sovereign MaxHP"), Sovereign->MaxHP, 2400);
		TestEqual(TEXT("Sovereign Attack"), Sovereign->Attack, 74);
		TestEqual(TEXT("Sovereign Defense"), Sovereign->Defense, 26);
		TestEqual(TEXT("Sovereign Speed"), Sovereign->Speed, 13);
		TestEqual(TEXT("Sovereign XPReward"), Sovereign->XPReward, 900);
		TestEqual(TEXT("Sovereign Element"), Sovereign->Element, EBattleElementType::Astral);
		TestEqual(TEXT("Sovereign StrongAttackStatus"), Sovereign->StrongAttackStatus, EBattleStatusType::Sunder);
		TestNearlyEqual(TEXT("Sovereign BasicWeight"), Sovereign->BasicWeight, 0.45f, 1e-4f);
		TestNearlyEqual(TEXT("Sovereign StrongWeight"), Sovereign->StrongWeight, 0.35f, 1e-4f);
		TestNearlyEqual(TEXT("Sovereign BuffWeight"), Sovereign->BuffWeight, 0.20f, 1e-4f);
		TestNearlyEqual(TEXT("Sovereign CounterChance"), Sovereign->CounterChance, 0.25f, 1e-4f);
		TestNearlyEqual(TEXT("Sovereign JudgmentDamageMultiplier"), Sovereign->JudgmentDamageMultiplier, 1.45f, 1e-4f);
		TestEqual(TEXT("Sovereign JudgmentCooldownTurns"), Sovereign->JudgmentCooldownTurns, 2);
		TestNotNull(TEXT("Sovereign resolves AnimSet"), Sovereign->Visual.ResolveAnimSet());
		TestNotNull(TEXT("Sovereign resolves WeaponMesh"), Sovereign->Visual.ResolveWeaponMesh());

		if (TestEqual(TEXT("Sovereign has 3 BossPhases"), Sovereign->BossPhases.Num(), 3))
		{
			// Phase 0: 1.00 Astral
			TestNearlyEqual(TEXT("Phase 0 MaxHPPercentThreshold"), Sovereign->BossPhases[0].MaxHPPercentThreshold, 1.00f, 1e-4f);
			TestEqual(TEXT("Phase 0 Element is Astral"), Sovereign->BossPhases[0].Element, EBattleElementType::Astral);
			TestNearlyEqual(TEXT("Phase 0 BasicWeight"), Sovereign->BossPhases[0].BasicWeight, 0.45f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 0 StrongWeight"), Sovereign->BossPhases[0].StrongWeight, 0.35f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 0 BuffWeight"), Sovereign->BossPhases[0].BuffWeight, 0.20f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 0 JudgmentWeight"), Sovereign->BossPhases[0].JudgmentWeight, 0.00f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 0 CounterChance"), Sovereign->BossPhases[0].CounterChance, 0.25f, 1e-4f);
			TestEqual(TEXT("Phase 0 StrongAttackStatus"), Sovereign->BossPhases[0].StrongAttackStatus, EBattleStatusType::Sunder);
			TestEqual(TEXT("Phase 0 BonusAttack"), Sovereign->BossPhases[0].BonusAttack, 0);
			TestEqual(TEXT("Phase 0 BonusSpeed"), Sovereign->BossPhases[0].BonusSpeed, 0);

			// Phase 1: 0.65 Ember
			TestNearlyEqual(TEXT("Phase 1 MaxHPPercentThreshold"), Sovereign->BossPhases[1].MaxHPPercentThreshold, 0.65f, 1e-4f);
			TestEqual(TEXT("Phase 1 Element is Ember"), Sovereign->BossPhases[1].Element, EBattleElementType::Ember);
			TestNearlyEqual(TEXT("Phase 1 BasicWeight"), Sovereign->BossPhases[1].BasicWeight, 0.25f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 1 StrongWeight"), Sovereign->BossPhases[1].StrongWeight, 0.35f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 1 BuffWeight"), Sovereign->BossPhases[1].BuffWeight, 0.10f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 1 JudgmentWeight"), Sovereign->BossPhases[1].JudgmentWeight, 0.30f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 1 CounterChance"), Sovereign->BossPhases[1].CounterChance, 0.35f, 1e-4f);
			TestEqual(TEXT("Phase 1 StrongAttackStatus"), Sovereign->BossPhases[1].StrongAttackStatus, EBattleStatusType::Burn);
			TestEqual(TEXT("Phase 1 BonusAttack"), Sovereign->BossPhases[1].BonusAttack, 6);
			TestEqual(TEXT("Phase 1 BonusSpeed"), Sovereign->BossPhases[1].BonusSpeed, 2);

			// Phase 2: 0.30 Eclipse
			TestNearlyEqual(TEXT("Phase 2 MaxHPPercentThreshold"), Sovereign->BossPhases[2].MaxHPPercentThreshold, 0.30f, 1e-4f);
			TestEqual(TEXT("Phase 2 Element is Eclipse"), Sovereign->BossPhases[2].Element, EBattleElementType::Eclipse);
			TestNearlyEqual(TEXT("Phase 2 BasicWeight"), Sovereign->BossPhases[2].BasicWeight, 0.15f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 2 StrongWeight"), Sovereign->BossPhases[2].StrongWeight, 0.35f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 2 BuffWeight"), Sovereign->BossPhases[2].BuffWeight, 0.10f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 2 JudgmentWeight"), Sovereign->BossPhases[2].JudgmentWeight, 0.40f, 1e-4f);
			TestNearlyEqual(TEXT("Phase 2 CounterChance"), Sovereign->BossPhases[2].CounterChance, 0.45f, 1e-4f);
			TestEqual(TEXT("Phase 2 StrongAttackStatus"), Sovereign->BossPhases[2].StrongAttackStatus, EBattleStatusType::Sunder);
			TestEqual(TEXT("Phase 2 BonusAttack"), Sovereign->BossPhases[2].BonusAttack, 12);
			TestEqual(TEXT("Phase 2 BonusSpeed"), Sovereign->BossPhases[2].BonusSpeed, 4);
		}

#if WITH_EDITOR
		{
			FDataValidationContext SovereignValidation;
			TestEqual(
				TEXT("DA_Enemy_SanctumSovereign passes IsDataValid"),
				Sovereign->IsDataValid(SovereignValidation),
				EDataValidationResult::Valid);
		}
#endif

		const UBattleEncounterDefinition* SovereignEnc = LoadObject<UBattleEncounterDefinition>(
			nullptr,
			TEXT("/Game/Battle/Encounters/DA_Encounter_SanctumSovereign.DA_Encounter_SanctumSovereign"));
		const UCampaignDefinition* Campaign = LoadObject<UCampaignDefinition>(
			nullptr,
			TEXT("/Game/Battle/Campaign/DA_Campaign_Sanctum.DA_Campaign_Sanctum"));
		if (!TestNotNull(TEXT("DA_Encounter_SanctumSovereign loaded"), SovereignEnc)
			|| !TestNotNull(TEXT("DA_Campaign_Sanctum loaded"), Campaign))
		{
			return;
		}

		TestEqual(TEXT("Sovereign encounter has 3 heroes"), SovereignEnc->Party.Num(), 3);
		if (TestEqual(TEXT("Sovereign encounter has 1 boss enemy"), SovereignEnc->Enemies.Num(), 1))
		{
			TestEqual(
				TEXT("Sovereign encounter enemy 0 is DA_Enemy_SanctumSovereign"),
				static_cast<const UEnemyDefinition*>(SovereignEnc->Enemies[0].Get()),
				Sovereign);
		}
		if (TestTrue(TEXT("Campaign has at least 4 encounters"), Campaign->Encounters.Num() >= 4))
		{
			TestEqual(
				TEXT("Campaign encounter 3 links DA_Encounter_SanctumSovereign"),
				static_cast<const UBattleEncounterDefinition*>(Campaign->Encounters[3].Encounter.Get()),
				SovereignEnc);
			TestEqual(TEXT("Campaign encounter 3 RecommendedLevel is 5"), Campaign->Encounters[3].RecommendedLevel, 5);
			const TArray<FCampaignItemStackDef>& Drops = Campaign->Encounters[3].GuaranteedDrops;
			TestEqual(TEXT("Campaign encounter 3 has 3 guaranteed consumable drops"), Drops.Num(), 3);
			TestTrue(
				TEXT("Campaign encounter 3 drops 2x StarwellElixir"),
				Drops.ContainsByPredicate([](const FCampaignItemStackDef& Drop)
				{
					return Drop.Item && Drop.Item->EffectiveId() == TEXT("StarwellElixir") && Drop.Quantity == 2;
				}));
			TestTrue(
				TEXT("Campaign encounter 3 drops 1x DawnsparkBalm"),
				Drops.ContainsByPredicate([](const FCampaignItemStackDef& Drop)
				{
					return Drop.Item && Drop.Item->EffectiveId() == TEXT("DawnsparkBalm") && Drop.Quantity == 1;
				}));
			TestTrue(
				TEXT("Campaign encounter 3 drops 1x MoondewPhial"),
				Drops.ContainsByPredicate([](const FCampaignItemStackDef& Drop)
				{
					return Drop.Item && Drop.Item->EffectiveId() == TEXT("MoondewPhial") && Drop.Quantity == 1;
				}));
		}

#if WITH_EDITOR
		{
			FDataValidationContext EncValidation;
			TestEqual(
				TEXT("DA_Encounter_SanctumSovereign passes IsDataValid"),
				SovereignEnc->IsDataValid(EncValidation),
				EDataValidationResult::Valid);
		}
#endif

		TArray<FHeroCampaignSpec> HeroSpecs;
		TArray<FBattleItemSpec> ItemCatalog;
		TArray<FBattleInventorySlot> StartInv;
		TArray<FEncounterCampaignSpec> EncSpecs;
		TArray<FBattleGearSpec> GearCatalog;
		TArray<FBattleArmorySlot> StartArmory;
		Campaign->BuildCoreSpecs(HeroSpecs, ItemCatalog, StartInv, EncSpecs, GearCatalog, StartArmory);

		const int32 FinaleLevels[] = { 5, 10 };
		for (int32 TestLv : FinaleLevels)
		{
			FCampaignState FinaleState = FBattleProgression::MakeInitialState(HeroSpecs, StartInv, GearCatalog, StartArmory);
			FBattleProgression::AddGearToArmory(FinaleState.Armory, TEXT("AstralCrown"), 1);
			TestTrue(
				FString::Printf(TEXT("Equip AstralCrown on Dart at Lv %d"), TestLv),
				FBattleProgression::EquipGear(FinaleState, HeroSpecs, GearCatalog, 0, EBattleGearSlot::Relic, TEXT("AstralCrown")));

			for (int32 H = 0; H < FinaleState.Party.Num(); ++H)
			{
				FinaleState.Party[H].Level = TestLv;
				FinaleState.Party[H].XP = FBattleProgression::XPForLevel(TestLv);
				const FCombatantStats EffStats = FBattleProgression::ComputeEffectiveStats(
					HeroSpecs[H].BaseStats, TestLv, FinaleState.Party[H].EquippedGear, GearCatalog);
				FinaleState.Party[H].CurrentHP = EffStats.MaxHP;
				FinaleState.Party[H].CurrentMP = EffStats.MaxMP;
			}

			for (bool bAssist : { false, true })
			{
				FBattleSettings Settings;
				Settings.Seed = 77;
				Settings.bTimingAssist = bAssist;
				FBattleSetup Setup;
				TArray<FString> Errors;
				TestTrue(
					FString::Printf(TEXT("Sovereign finale valid at Lv %d Assist %d"), TestLv, bAssist ? 1 : 0),
					FBattleSetupBuilder::BuildForCampaign(*SovereignEnc, *Campaign, FinaleState, Settings, Setup, Errors));
				TestEqual(
					FString::Printf(TEXT("Sovereign finale Lv %d Assist %d zero errors"), TestLv, bAssist ? 1 : 0),
					Errors.Num(),
					0);

				if (TestEqual(TEXT("Sovereign finale setup has 4 combatants"), Setup.Combatants.Num(), 4))
				{
					const FCombatantSetup& DartSetup = Setup.Combatants[0];
					const FCombatantStats DartScaled = FBattleProgression::ComputeScaledStats(HeroSpecs[0].BaseStats, TestLv);
					TestEqual(FString::Printf(TEXT("Dart with AstralCrown MaxHP Lv %d"), TestLv), DartSetup.Stats.MaxHP, DartScaled.MaxHP + 50);
					TestEqual(FString::Printf(TEXT("Dart with AstralCrown Attack Lv %d"), TestLv), DartSetup.Stats.Attack, DartScaled.Attack + 6);
					TestEqual(FString::Printf(TEXT("Dart with AstralCrown Defense Lv %d"), TestLv), DartSetup.Stats.Defense, DartScaled.Defense + 6);
					TestEqual(FString::Printf(TEXT("Dart with AstralCrown Speed Lv %d"), TestLv), DartSetup.Stats.Speed, DartScaled.Speed + 2);
					TestEqual(FString::Printf(TEXT("Dart with AstralCrown MaxMP Lv %d"), TestLv), DartSetup.Stats.MaxMP, DartScaled.MaxMP + 20);
					TestNearlyEqual(TEXT("Dart with AstralCrown SpiritGainMultiplier"), DartSetup.Passives.SpiritGainMultiplier, 1.25f, 1e-4f);
					TestNearlyEqual(TEXT("Dart with AstralCrown SpellPowerMultiplier"), DartSetup.Passives.SpellPowerMultiplier, 1.25f, 1e-4f);

					const FCombatantSetup& BossSetup = Setup.Combatants[3];
					TestTrue(TEXT("Built Sovereign combatant IsBoss"), BossSetup.IsBoss());
					TestEqual(TEXT("Built Sovereign combatant has 3 phases"), BossSetup.BossPhases.Num(), 3);
					TestNearlyEqual(TEXT("Built Sovereign Judgment DamageMultiplier"), BossSetup.BossJudgment.DamageMultiplier, 1.45f, 1e-4f);
					TestEqual(TEXT("Built Sovereign Judgment CooldownTurns"), BossSetup.BossJudgment.CooldownTurns, 2);
				}
			}
		}
	});
}

#endif
