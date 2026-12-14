#include "Data/BattleDefinitions.h"
#include "Data/CombatantAnimSet.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UAnimSequence* MakeTransientAnimClip(const TCHAR* Name)
	{
		return NewObject<UAnimSequence>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UAnimSequence::StaticClass(), Name));
	}
}

BEGIN_DEFINE_SPEC(FCombatantAnimSetSpec, "Ascendant.Game.Data.AnimSet", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FCombatantAnimSetSpec)

void FCombatantAnimSetSpec::Define()
{
	It(TEXT("classifies looping and one-shot cues accurately"), [this]()
	{
		TestTrue(TEXT("Idle loops"), IsLoopingBattleAnimCue(EBattleAnimCue::Idle));
		TestTrue(TEXT("AscendedIdle loops"), IsLoopingBattleAnimCue(EBattleAnimCue::AscendedIdle));
		TestTrue(TEXT("RunForward loops"), IsLoopingBattleAnimCue(EBattleAnimCue::RunForward));
		TestTrue(TEXT("DefendLoop loops"), IsLoopingBattleAnimCue(EBattleAnimCue::DefendLoop));
		TestTrue(TEXT("VictoryLoop loops"), IsLoopingBattleAnimCue(EBattleAnimCue::VictoryLoop));

		TestFalse(TEXT("ReturnHome is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::ReturnHome));
		TestFalse(TEXT("SlashA is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::SlashA));
		TestFalse(TEXT("SlashB is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::SlashB));
		TestFalse(TEXT("StrikeFinisher is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::StrikeFinisher));
		TestFalse(TEXT("DialSlash is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::DialSlash));
		TestFalse(TEXT("WhiffRecoil is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::WhiffRecoil));
		TestFalse(TEXT("EnemyAttack is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::EnemyAttack));
		TestFalse(TEXT("EnemyHeavyAttack is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::EnemyHeavyAttack));
		TestFalse(TEXT("CounterAttack is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::CounterAttack));
		TestFalse(TEXT("EnemyBuff is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::EnemyBuff));
		TestFalse(TEXT("HitLight is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::HitLight));
		TestFalse(TEXT("HitHeavy is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::HitHeavy));
		TestFalse(TEXT("AscendTransform is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::AscendTransform));
		TestFalse(TEXT("DefeatCollapse is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::DefeatCollapse));
		TestFalse(TEXT("SlashSpin is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::SlashSpin));
		TestFalse(TEXT("SlashThrust is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::SlashThrust));
		TestFalse(TEXT("SlashUppercut is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::SlashUppercut));
		TestFalse(TEXT("SlashLeapSlam is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::SlashLeapSlam));
		TestFalse(TEXT("SlashKick is one-shot"), IsLoopingBattleAnimCue(EBattleAnimCue::SlashKick));
	});

	It(TEXT("clamps ImpactNormalizedTime removes null slots and follows the fallback chain"), [this]()
	{
		UCombatantAnimSet* AnimSet = NewObject<UCombatantAnimSet>(GetTransientPackage());
		UAnimSequence* IdleClip = MakeTransientAnimClip(TEXT("IdleClip"));
		UAnimSequence* SlashAClip = MakeTransientAnimClip(TEXT("SlashAClip"));
		UAnimSequence* EnemyAttackClip = MakeTransientAnimClip(TEXT("EnemyAttackClip"));
		UAnimSequence* HitLightClip = MakeTransientAnimClip(TEXT("HitLightClip"));

		AnimSet->SetClip(EBattleAnimCue::Idle, IdleClip, 0.50f);
		AnimSet->SetClip(EBattleAnimCue::SlashA, SlashAClip, 0.01f);
		AnimSet->SetClip(EBattleAnimCue::EnemyAttack, EnemyAttackClip, 0.99f);
		AnimSet->SetClip(EBattleAnimCue::HitLight, HitLightClip, 0.35f);

		float ImpactNorm = 0.0f;
		TestEqual(TEXT("AscendedIdle falls back to Idle"), AnimSet->ResolveClip(EBattleAnimCue::AscendedIdle, &ImpactNorm), IdleClip);
		TestEqual(TEXT("RunForward falls back to Idle"), AnimSet->ResolveClip(EBattleAnimCue::RunForward, &ImpactNorm), IdleClip);
		TestEqual(TEXT("ReturnHome falls back to Idle"), AnimSet->ResolveClip(EBattleAnimCue::ReturnHome, &ImpactNorm), IdleClip);
		TestEqual(TEXT("DefendLoop falls back to Idle"), AnimSet->ResolveClip(EBattleAnimCue::DefendLoop, &ImpactNorm), IdleClip);
		TestEqual(TEXT("VictoryLoop falls back to Idle"), AnimSet->ResolveClip(EBattleAnimCue::VictoryLoop, &ImpactNorm), IdleClip);
		TestEqual(TEXT("EnemyBuff falls back to Idle"), AnimSet->ResolveClip(EBattleAnimCue::EnemyBuff, &ImpactNorm), IdleClip);
		TestEqual(TEXT("AscendTransform falls back to Idle"), AnimSet->ResolveClip(EBattleAnimCue::AscendTransform, &ImpactNorm), IdleClip);
		TestEqual(TEXT("WhiffRecoil falls back to Idle"), AnimSet->ResolveClip(EBattleAnimCue::WhiffRecoil, &ImpactNorm), IdleClip);

		TestEqual(TEXT("SlashB falls back to SlashA"), AnimSet->ResolveClip(EBattleAnimCue::SlashB, &ImpactNorm), SlashAClip);
		TestNearlyEqual(TEXT("SlashA impact clamped at lower bound"), ImpactNorm, 0.05f, 1e-4f);
		TestEqual(TEXT("StrikeFinisher falls back to SlashA"), AnimSet->ResolveClip(EBattleAnimCue::StrikeFinisher, &ImpactNorm), SlashAClip);
		TestEqual(TEXT("DialSlash falls back to SlashA"), AnimSet->ResolveClip(EBattleAnimCue::DialSlash, &ImpactNorm), SlashAClip);

		TestEqual(TEXT("EnemyHeavyAttack falls back to EnemyAttack"), AnimSet->ResolveClip(EBattleAnimCue::EnemyHeavyAttack, &ImpactNorm), EnemyAttackClip);
		TestNearlyEqual(TEXT("EnemyAttack impact clamped at upper bound"), ImpactNorm, 0.95f, 1e-4f);
		TestEqual(TEXT("CounterAttack falls back to EnemyAttack"), AnimSet->ResolveClip(EBattleAnimCue::CounterAttack, &ImpactNorm), EnemyAttackClip);

		TestEqual(TEXT("HitHeavy falls back to HitLight"), AnimSet->ResolveClip(EBattleAnimCue::HitHeavy, &ImpactNorm), HitLightClip);
		TestNearlyEqual(TEXT("HitLight impact preserved"), ImpactNorm, 0.35f, 1e-4f);

		// Removing EnemyAttack makes EnemyHeavyAttack and CounterAttack fall through to SlashA.
		AnimSet->SetClip(EBattleAnimCue::EnemyAttack, nullptr, 0.45f);
		TestEqual(TEXT("CounterAttack falls through to SlashA"), AnimSet->ResolveClip(EBattleAnimCue::CounterAttack, &ImpactNorm), SlashAClip);
		TestEqual(TEXT("EnemyHeavyAttack falls through to SlashA"), AnimSet->ResolveClip(EBattleAnimCue::EnemyHeavyAttack, &ImpactNorm), SlashAClip);

		TArray<TObjectPtr<UAnimSequence>> Preloaded;
		AnimSet->CollectPreloadedClips(Preloaded);
		TestEqual(TEXT("three unique clips collected"), Preloaded.Num(), 3);
	});

	It(TEXT("resolves missing or bogus soft references quietly without warnings"), [this]()
	{
		UCombatantAnimSet* AnimSet = NewObject<UCombatantAnimSet>(GetTransientPackage());
		AnimSet->SkeletalMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/DoesNotExist/SKM_Missing.SKM_Missing")));
		FBattleAnimClipSpec MissingSpec;
		MissingSpec.Sequence = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/DoesNotExist/Anim_Missing.Anim_Missing")));
		AnimSet->Clips.Add(EBattleAnimCue::Idle, MissingSpec);

		float ImpactNorm = 0.0f;
		TestNull(TEXT("missing skeletal mesh returns null"), AnimSet->ResolveSkeletalMesh());
		TestNull(TEXT("missing clip returns null"), AnimSet->ResolveClip(EBattleAnimCue::Idle, &ImpactNorm));
		TestNearlyEqual(TEXT("default impact returned when missing"), ImpactNorm, 0.45f, 1e-4f);
	});

	It(TEXT("wires AnimSet and weapon visual metadata on hero and enemy definitions"), [this]()
	{
		UCombatantAnimSet* AnimSet = NewObject<UCombatantAnimSet>(GetTransientPackage());
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
		UStaticMesh* WeaponMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("engine SkeletalCube loaded"), Mesh) || !TestNotNull(TEXT("engine Cube loaded"), WeaponMesh))
		{
			return;
		}
		AnimSet->SetSkeletalMesh(Mesh);
		TestEqual(TEXT("AnimSet resolves skeletal mesh"), AnimSet->ResolveSkeletalMesh(), Mesh);

		const FTransform Offset(FRotator(0.0, 15.0, 0.0), FVector(2.0, 0.0, 4.0), FVector(1.0, 1.0, 1.0));
		const FLinearColor Tint(0.90f, 0.85f, 0.72f, 1.0f);

		UCombatantDefinition* Hero = NewObject<UCombatantDefinition>(GetTransientPackage());
		Hero->SetVisualAnimSet(AnimSet);
		Hero->SetVisualWeapon(WeaponMesh, FName(TEXT("weapon_r")), Offset, Tint);
		TestEqual(TEXT("hero resolves AnimSet"), Hero->Visual.ResolveAnimSet(), AnimSet);
		TestEqual(TEXT("hero resolves WeaponMesh"), Hero->Visual.ResolveWeaponMesh(), WeaponMesh);
		TestEqual(TEXT("hero socket name"), Hero->Visual.WeaponSocketName, FName(TEXT("weapon_r")));
		TestTrue(TEXT("hero weapon transform stored"), Hero->Visual.WeaponRelativeTransform.Equals(Offset, 1e-4));
		TestTrue(TEXT("hero weapon tint stored"), Hero->Visual.WeaponTint.Equals(Tint, 1e-4f));

		UEnemyDefinition* Enemy = NewObject<UEnemyDefinition>(GetTransientPackage());
		Enemy->SetVisualAnimSet(AnimSet);
		Enemy->SetVisualWeapon(nullptr, FName(TEXT("weapon_r")), FTransform::Identity, Tint);
		TestEqual(TEXT("enemy resolves AnimSet"), Enemy->Visual.ResolveAnimSet(), AnimSet);
		TestNull(TEXT("enemy weapon mesh unset"), Enemy->Visual.ResolveWeaponMesh());
	});

	It(TEXT("round-trips BattleAnimCue tags and maps Idle to NAME_None"), [this]()
	{
		TestEqual(TEXT("Idle converts to NAME_None"), BattleAnimCueToTag(EBattleAnimCue::Idle), FName(NAME_None));
		TestEqual(TEXT("NAME_None converts to Idle"), BattleAnimCueFromTag(NAME_None), EBattleAnimCue::Idle);
		TestEqual(TEXT("Unknown tag converts to Idle"), BattleAnimCueFromTag(FName(TEXT("UnknownCueTag"))), EBattleAnimCue::Idle);

		const EBattleAnimCue RoundTripCues[] = {
			EBattleAnimCue::SlashA,
			EBattleAnimCue::SlashB,
			EBattleAnimCue::StrikeFinisher,
			EBattleAnimCue::DialSlash,
			EBattleAnimCue::SlashSpin,
			EBattleAnimCue::SlashThrust,
			EBattleAnimCue::SlashUppercut,
			EBattleAnimCue::SlashLeapSlam,
			EBattleAnimCue::SlashKick
		};
		for (EBattleAnimCue Cue : RoundTripCues)
		{
			const FName Tag = BattleAnimCueToTag(Cue);
			TestFalse(TEXT("Non-Idle cue tag is non-None"), Tag.IsNone());
			TestEqual(TEXT("Cue tag round-trips back to enum"), BattleAnimCueFromTag(Tag), Cue);
		}

		FBeatSpec DefaultBeat;
		TestEqual(TEXT("Default FBeatSpec AnimCue is Idle"), DefaultBeat.AnimCue, EBattleAnimCue::Idle);
		TestEqual(TEXT("Default FBeatSpec ToCore AnimCueTag is NAME_None"), DefaultBeat.ToCore().AnimCueTag, FName(NAME_None));

		FBeatSpec UppercutBeat;
		UppercutBeat.AnimCue = EBattleAnimCue::SlashUppercut;
		TestEqual(TEXT("SlashUppercut FBeatSpec ToCore populates AnimCueTag"), UppercutBeat.ToCore().AnimCueTag, FName(TEXT("SlashUppercut")));
	});

	It(TEXT("resolves fallback chain for new Addition cues and manages FieldIdleFidgetClip"), [this]()
	{
		UCombatantAnimSet* AnimSet = NewObject<UCombatantAnimSet>(GetTransientPackage());
		UAnimSequence* IdleClip = MakeTransientAnimClip(TEXT("FieldIdleClip"));
		UAnimSequence* WalkClip = MakeTransientAnimClip(TEXT("FieldWalkClip"));
		UAnimSequence* RunClip = MakeTransientAnimClip(TEXT("FieldRunClip"));
		UAnimSequence* FidgetClip = MakeTransientAnimClip(TEXT("FieldFidgetClip"));
		UAnimSequence* SlashAClip = MakeTransientAnimClip(TEXT("AddSlashAClip"));
		UAnimSequence* FinisherClip = MakeTransientAnimClip(TEXT("AddFinisherClip"));

		AnimSet->SetClip(EBattleAnimCue::Idle, IdleClip, 0.50f);
		AnimSet->SetClip(EBattleAnimCue::SlashA, SlashAClip, 0.42f);
		AnimSet->SetClip(EBattleAnimCue::StrikeFinisher, FinisherClip, 0.48f);

		float ImpactNorm = 0.0f;
		TestEqual(TEXT("SlashLeapSlam falls back to StrikeFinisher"), AnimSet->ResolveClip(EBattleAnimCue::SlashLeapSlam, &ImpactNorm), FinisherClip);
		TestNearlyEqual(TEXT("SlashLeapSlam preserves StrikeFinisher impact"), ImpactNorm, 0.48f, 1e-4f);
		TestEqual(TEXT("SlashSpin falls back to SlashA"), AnimSet->ResolveClip(EBattleAnimCue::SlashSpin, &ImpactNorm), SlashAClip);
		TestEqual(TEXT("SlashThrust falls back to SlashA"), AnimSet->ResolveClip(EBattleAnimCue::SlashThrust, &ImpactNorm), SlashAClip);
		TestEqual(TEXT("SlashUppercut falls back to SlashA"), AnimSet->ResolveClip(EBattleAnimCue::SlashUppercut, &ImpactNorm), SlashAClip);
		TestEqual(TEXT("SlashKick falls back to SlashA"), AnimSet->ResolveClip(EBattleAnimCue::SlashKick, &ImpactNorm), SlashAClip);

		AnimSet->SetClip(EBattleAnimCue::StrikeFinisher, nullptr, 0.45f);
		TestEqual(TEXT("SlashLeapSlam falls through to SlashA when StrikeFinisher is removed"), AnimSet->ResolveClip(EBattleAnimCue::SlashLeapSlam, &ImpactNorm), SlashAClip);

		AnimSet->SetFieldClips(IdleClip, WalkClip, RunClip);
		TestNull(TEXT("3-arg SetFieldClips leaves ResolveFieldIdleFidgetClip null without falling back to FieldIdle"), AnimSet->ResolveFieldIdleFidgetClip());

		AnimSet->SetFieldClips(IdleClip, WalkClip, RunClip, FidgetClip);
		TestEqual(TEXT("4-arg SetFieldClips resolves FieldIdleFidgetClip"), AnimSet->ResolveFieldIdleFidgetClip(), FidgetClip);

		TArray<TObjectPtr<UAnimSequence>> Preloaded;
		AnimSet->CollectPreloadedClips(Preloaded);
		TestTrue(TEXT("CollectPreloadedClips includes FieldIdleFidgetClip"), Preloaded.Contains(FidgetClip));
	});
}

#endif
