# Skeletal Characters & Beat-Synced Combat Animations (Slice 2B) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the static primitive combatant figures in `L_BattleArena` with articulated 21-bone skeletal characters, attached `weapon_r` signature hero weapons, smooth C++ crossfaded combat animations, and beat-warped strike choreography whose weapon swings reach their contact frame right on `Beat.TargetTime`.

**Architecture:** Data-driven `UCombatantAnimSet` assets and `FCombatantVisualSpec` weapon fields feed a pure-C++ `UObject`-free `FBattleAnimPlanner` (which maps the undilated real-time `StrikeClock` into beat-warped normalized cursors and freezes contact silhouettes during `CustomTimeDilation` hit-stop) and a zero-`AnimBlueprint` `UBattleAnimInstance` (`FBattleAnimInstanceProxy::Evaluate` using `GetAnimationPose` + `FAnimationRuntime::BlendTwoPosesTogether`). Deterministic pure-Python binary glTF 2.0 (`.glb`) synthesis (`Content/Python/synth_battle_skeletal.py`) and headless UE 5.8 Interchange import in `scripts/seed-content.sh` generate and wire 3 starter character rigs (`Humanoid`, `Brute`, `Wisp`), keyframed `30 fps` clips, and 3 signature weapons onto all 6 prologue combatants.

**Tech Stack:** Unreal Engine 5.8.4, C++20 (`BattleCore` untouched + `AscendantGame` using `Engine` animation APIs with zero new module dependencies), UE 5.8 Interchange glTF 2.0 importer (`UInterchangeManager`), Python 3 stdlib (`json`, `struct`, `math`, `hashlib`, `os`).

## Global Constraints

- **100% original IP:** Zero names, proportions, meshes, animations, weapons, or identifiers from *The Legend of Dragoon* or any existing game.
- **`BattleCore` untouched:** `Source/BattleCore/` remains strictly `Core`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero diffs against `main`.
- **Zero Blueprint graphs:** No `ABP_*` or `WBP_*` assets; all animation evaluation and pose crossfading run in C++ (`UBattleAnimInstance` / `FBattleAnimInstanceProxy`).
- **Compiler & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In` prefixes, `TObjectPtr` on `UPROPERTY` object pointers, zero `-Wshadow` variable shadowing, zero `UE_DEPRECATED` APIs — use `SetAnimInstanceClass`, `SetSkeletalMeshAsset`, `GetPlayLength`, `GetRefSkeleton`, `GetMaterials`/`SetMaterials`).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, and NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings.
- **Real-Time Beat Sync & Hit-Stop Crispness:** Pre-beat windup cursors read `FBattleFlow::GetStrikeElapsed(Director->GetNow())` so `ImpactNormalizedTime` arrives on `Beat.TargetTime`; during `HitStopRemaining > 0.0f` (`CustomTimeDilation == 0.05f`), contact poses hold locked before crossfading into the next beat's windup.
- **GC & Repository Hygiene:** Root all dynamically loaded `UObject` assets (`UCombatantAnimSet`, `USkeletalMesh`, `UStaticMesh`, `UAnimSequence`, `UMaterialInstanceDynamic`) in `UPROPERTY(Transient)` members so >60 s battles never GC-evict soft references. Keep `Intermediate/` untracked; all `.uasset`/`.umap` files under `Content/` are tracked by Git LFS.

## File Structure

| Action | File | Responsibility |
|---|---|---|
| Create | `Source/AscendantGame/Public/Data/CombatantAnimSet.h` | `EBattleAnimCue` (19 cues), `IsLoopingBattleAnimCue`, `FBattleAnimClipSpec`, and `UCombatantAnimSet` DataAsset interface |
| Create | `Source/AscendantGame/Private/Data/CombatantAnimSet.cpp` | Quiet soft-asset resolution, cue fallback chain, `ImpactNormalizedTime` clamping, and GC preload collection |
| Modify | `Source/AscendantGame/Public/Data/BattleDefinitions.h` | Add `AnimSet`, `WeaponMesh`, `WeaponSocketName`, `WeaponRelativeTransform`, `WeaponTint` + quiet resolvers on `FCombatantVisualSpec`, and Python-friendly setters on `UCombatantDefinition` / `UEnemyDefinition` |
| Modify | `Source/AscendantGame/Private/Data/BattleDefinitions.cpp` | Implement visual resolvers and definition visual setters |
| Create | `Source/AscendantGame/Private/Tests/CombatantAnimSetTests.cpp` | Unit spec `Ascendant.Game.Data.AnimSet` |
| Create | `Source/AscendantGame/Public/Animation/BattleAnimPlanner.h` | Pure-C++ `UObject`-free beat-warped strike & state animation planner interface |
| Create | `Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp` | Beat windup warping, hit-stop contact holding, follow-through, dial swings, reactions, and crossfade progression |
| Create | `Source/AscendantGame/Private/Tests/BattleAnimPlannerTests.cpp` | Unit spec `Ascendant.Game.Anim.Planner` |
| Create | `Source/AscendantGame/Public/Animation/BattleAnimInstance.h` | `FBattleAnimPoseRequest`, `FBattleAnimInstanceProxy`, and `UBattleAnimInstance` |
| Create | `Source/AscendantGame/Private/Animation/BattleAnimInstance.cpp` | Game-thread skeleton compatibility validation and worker-thread `GetAnimationPose` + `BlendTwoPosesTogether` evaluation |
| Create | `Source/AscendantGame/Private/Tests/BattleAnimInstanceTests.cpp` | Headless world spec `Ascendant.Game.Anim.Instance` |
| Modify | `Source/AscendantGame/Public/Arena/BattleCombatantActor.h` | `WeaponMeshComp`, `UPROPERTY(Transient)` GC roots, `FBattleAnimPlanner` integration, beat-sync & reaction hooks, test diagnostics |
| Modify | `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp` | Skeletal/weapon setup, multi-slot `M_Greybox` MIDs, skeletal vs primitive state handling, pose pushing in `Tick` |
| Modify | `Source/AscendantGame/Public/Battle/BattleDirector.h` | Counter retaliation animation state tracking |
| Modify | `Source/AscendantGame/Private/Battle/BattleDirector.cpp` | `SyncStrikeAnimation` in `Tick` and combatant animation event routing in `HandleFlowEvent` |
| Create | `Source/AscendantGame/Private/Tests/BattleAnimWorldTests.cpp` | Headless integration spec `Ascendant.Game.Battle.AnimWorld` |
| Create | `Content/Python/synth_battle_skeletal.py` | Pure-Python deterministic `.glb` synthesizer for 3 21-bone rigs, 40 total `30 fps` clips, and 3 signature hero weapons |
| Create | `Content/Python/test_synth_battle_skeletal.py` | Python `unittest` suite verifying `.glb` chunks, 21-bone trees, unit quaternions, normalized skin weights, outward CCW winding, and clips |
| Modify | `Content/Python/seed_battle_content.py` | Headless Interchange `.glb` import with SHA-256 idempotency, `M_Greybox` slot assignment, `DA_AnimSet_*` creation, and Prologue combatant wiring |
| Modify | `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` | Content assertions for `DA_AnimSet_*`, `SKM_*`, `SM_Weapon_*`, 21-bone `weapon_r`, and all 6 Prologue bindings |
| Modify | `README.md` | Document Slice 2B skeletal characters, beat-warped choreography, weapons, and `UCombatantAnimSet` drop-in replacement |
| Modify | `docs/playtest/battle-prototype-checklist.md` | Update §5 defeated-enemy behavior and add §12 Skeletal Characters, Weapons & Beat-Synced Animations |

---

### Task 1: `UCombatantAnimSet` DataAsset & Weapon Visual Spec

**Files:**
- Create: `Source/AscendantGame/Public/Data/CombatantAnimSet.h`
- Create: `Source/AscendantGame/Private/Data/CombatantAnimSet.cpp`
- Modify: `Source/AscendantGame/Public/Data/BattleDefinitions.h:1-249`
- Modify: `Source/AscendantGame/Private/Data/BattleDefinitions.cpp:1-75`
- Test: `Source/AscendantGame/Private/Tests/CombatantAnimSetTests.cpp`

**Interfaces:**
- Consumes: Existing `FCombatantVisualSpec`, `UCombatantDefinition`, and `UEnemyDefinition` in `Source/AscendantGame/Public/Data/BattleDefinitions.h`.
- Produces:
  - `enum class EBattleAnimCue : uint8` (19 values: `Idle`, `AscendedIdle`, `RunForward`, `ReturnHome`, `SlashA`, `SlashB`, `StrikeFinisher`, `DialSlash`, `WhiffRecoil`, `EnemyAttack`, `EnemyHeavyAttack`, `CounterAttack`, `EnemyBuff`, `HitLight`, `HitHeavy`, `DefendLoop`, `AscendTransform`, `VictoryLoop`, `DefeatCollapse`)
  - `bool IsLoopingBattleAnimCue(EBattleAnimCue InCue)`
  - `struct FBattleAnimClipSpec { TSoftObjectPtr<UAnimSequence> Sequence; float ImpactNormalizedTime = 0.45f; }`
  - `class UCombatantAnimSet : public UPrimaryDataAsset` with `SetSkeletalMesh(USkeletalMesh*)`, `SetClip(EBattleAnimCue, UAnimSequence*, float = 0.45f)`, `ResolveSkeletalMesh() const`, `ResolveClip(EBattleAnimCue, float* OutImpactNormalizedTime = nullptr) const`, `CollectPreloadedClips(TArray<TObjectPtr<UAnimSequence>>& OutClips) const`
  - `FCombatantVisualSpec` fields `AnimSet`, `WeaponMesh`, `WeaponSocketName`, `WeaponRelativeTransform`, `WeaponTint` + quiet resolvers `ResolveAnimSet()`, `ResolveSkeletalMesh()`, `ResolveIdleAnimation()`, `ResolveWeaponMesh()`
  - `UCombatantDefinition::SetVisualAnimSet`, `UCombatantDefinition::SetVisualWeapon`, `UEnemyDefinition::SetVisualAnimSet`, `UEnemyDefinition::SetVisualWeapon`

- [ ] **Step 1: Write the failing test `CombatantAnimSetTests.cpp`**

Create `Source/AscendantGame/Private/Tests/CombatantAnimSetTests.cpp`:

```cpp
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
}

#endif
```

- [ ] **Step 2: Run build to verify RED (fails to compile because `CombatantAnimSet.h` does not exist yet)**

Run: `scripts/build.sh`
Expected: FAIL with `'Data/CombatantAnimSet.h' file not found`.

- [ ] **Step 3: Implement `CombatantAnimSet.h`, `CombatantAnimSet.cpp`, and extend `BattleDefinitions.h` / `BattleDefinitions.cpp`**

Create `Source/AscendantGame/Public/Data/CombatantAnimSet.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "Engine/DataAsset.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/SoftObjectPtr.h"
#include "CombatantAnimSet.generated.h"

UENUM(BlueprintType)
enum class EBattleAnimCue : uint8
{
	Idle,
	AscendedIdle,
	RunForward,
	ReturnHome,
	SlashA,
	SlashB,
	StrikeFinisher,
	DialSlash,
	WhiffRecoil,
	EnemyAttack,
	EnemyHeavyAttack,
	CounterAttack,
	EnemyBuff,
	HitLight,
	HitHeavy,
	DefendLoop,
	AscendTransform,
	VictoryLoop,
	DefeatCollapse
};

ASCENDANTGAME_API bool IsLoopingBattleAnimCue(EBattleAnimCue InCue);

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FBattleAnimClipSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TSoftObjectPtr<UAnimSequence> Sequence;

	/** Normalized [0..1] contact frame aligned to Beat.TargetTime on strike clips. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation", meta=(ClampMin="0.05", ClampMax="0.95"))
	float ImpactNormalizedTime = 0.45f;
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UCombatantAnimSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TMap<EBattleAnimCue, FBattleAnimClipSpec> Clips;

	UFUNCTION(BlueprintCallable, Category="Animation")
	void SetSkeletalMesh(USkeletalMesh* InMesh);

	UFUNCTION(BlueprintCallable, Category="Animation")
	void SetClip(EBattleAnimCue InCue, UAnimSequence* InSequence, float InImpactNormalizedTime = 0.45f);

	USkeletalMesh* ResolveSkeletalMesh() const;

	/** Resolves InCue using the spec fallback chain; writes clamped ImpactNormalizedTime when OutImpactNormalizedTime is non-null. */
	UAnimSequence* ResolveClip(EBattleAnimCue InCue, float* OutImpactNormalizedTime = nullptr) const;

	/** Resolves all non-null clips in this set and appends unique strong references to OutClips for GC rooting. */
	void CollectPreloadedClips(TArray<TObjectPtr<UAnimSequence>>& OutClips) const;
};
```

Create `Source/AscendantGame/Private/Data/CombatantAnimSet.cpp`:

```cpp
#include "Data/CombatantAnimSet.h"
#include "Misc/PackageName.h"

namespace
{
	constexpr float MinImpactNormalized = 0.05f;
	constexpr float MaxImpactNormalized = 0.95f;
	constexpr float DefaultImpactNormalized = 0.45f;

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
		const FString PackageName = SoftPtr.ToSoftObjectPath().GetLongPackageName();
		if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
		{
			return nullptr;
		}
		return SoftPtr.LoadSynchronous();
	}

	UAnimSequence* TryResolveDirectClip(
		const TMap<EBattleAnimCue, FBattleAnimClipSpec>& Clips,
		EBattleAnimCue Cue,
		float* OutImpactNormalizedTime)
	{
		const FBattleAnimClipSpec* Spec = Clips.Find(Cue);
		if (!Spec)
		{
			return nullptr;
		}
		UAnimSequence* Seq = ResolveSoftAssetQuietly(Spec->Sequence);
		if (!Seq)
		{
			return nullptr;
		}
		if (OutImpactNormalizedTime)
		{
			*OutImpactNormalizedTime = FMath::Clamp(Spec->ImpactNormalizedTime, MinImpactNormalized, MaxImpactNormalized);
		}
		return Seq;
	}
}

bool IsLoopingBattleAnimCue(EBattleAnimCue InCue)
{
	switch (InCue)
	{
	case EBattleAnimCue::Idle:
	case EBattleAnimCue::AscendedIdle:
	case EBattleAnimCue::RunForward:
	case EBattleAnimCue::DefendLoop:
	case EBattleAnimCue::VictoryLoop:
		return true;
	default:
		return false;
	}
}

void UCombatantAnimSet::SetSkeletalMesh(USkeletalMesh* InMesh)
{
	SkeletalMesh = TSoftObjectPtr<USkeletalMesh>(InMesh);
}

void UCombatantAnimSet::SetClip(EBattleAnimCue InCue, UAnimSequence* InSequence, float InImpactNormalizedTime)
{
	if (!InSequence)
	{
		Clips.Remove(InCue);
		return;
	}

	FBattleAnimClipSpec Spec;
	Spec.Sequence = TSoftObjectPtr<UAnimSequence>(InSequence);
	Spec.ImpactNormalizedTime = FMath::Clamp(InImpactNormalizedTime, MinImpactNormalized, MaxImpactNormalized);
	Clips.Add(InCue, Spec);
}

USkeletalMesh* UCombatantAnimSet::ResolveSkeletalMesh() const
{
	return ResolveSoftAssetQuietly(SkeletalMesh);
}

UAnimSequence* UCombatantAnimSet::ResolveClip(EBattleAnimCue InCue, float* OutImpactNormalizedTime) const
{
	if (OutImpactNormalizedTime)
	{
		*OutImpactNormalizedTime = DefaultImpactNormalized;
	}

	if (UAnimSequence* Direct = TryResolveDirectClip(Clips, InCue, OutImpactNormalizedTime))
	{
		return Direct;
	}

	switch (InCue)
	{
	case EBattleAnimCue::AscendedIdle:
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::SlashB:
	case EBattleAnimCue::StrikeFinisher:
	case EBattleAnimCue::DialSlash:
		if (UAnimSequence* SlashA = TryResolveDirectClip(Clips, EBattleAnimCue::SlashA, OutImpactNormalizedTime))
		{
			return SlashA;
		}
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::EnemyHeavyAttack:
	case EBattleAnimCue::CounterAttack:
		if (UAnimSequence* EnemyAtk = TryResolveDirectClip(Clips, EBattleAnimCue::EnemyAttack, OutImpactNormalizedTime))
		{
			return EnemyAtk;
		}
		if (UAnimSequence* SlashA = TryResolveDirectClip(Clips, EBattleAnimCue::SlashA, OutImpactNormalizedTime))
		{
			return SlashA;
		}
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::EnemyAttack:
		if (UAnimSequence* SlashA = TryResolveDirectClip(Clips, EBattleAnimCue::SlashA, OutImpactNormalizedTime))
		{
			return SlashA;
		}
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::HitHeavy:
		if (UAnimSequence* HitLight = TryResolveDirectClip(Clips, EBattleAnimCue::HitLight, OutImpactNormalizedTime))
		{
			return HitLight;
		}
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);

	case EBattleAnimCue::Idle:
		return nullptr;

	default:
		return TryResolveDirectClip(Clips, EBattleAnimCue::Idle, OutImpactNormalizedTime);
	}
}

void UCombatantAnimSet::CollectPreloadedClips(TArray<TObjectPtr<UAnimSequence>>& OutClips) const
{
	for (const TPair<EBattleAnimCue, FBattleAnimClipSpec>& Pair : Clips)
	{
		if (UAnimSequence* Seq = ResolveSoftAssetQuietly(Pair.Value.Sequence))
		{
			OutClips.AddUnique(Seq);
		}
	}
}
```

Update `Source/AscendantGame/Public/Data/BattleDefinitions.h`:
- Add `#include "Data/CombatantAnimSet.h"` and `#include "Engine/StaticMesh.h"` at the top alongside existing includes.
- Replace `FCombatantVisualSpec` with:

```cpp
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

	UCombatantAnimSet* ResolveAnimSet() const;
	USkeletalMesh* ResolveSkeletalMesh() const;
	UAnimSequence* ResolveIdleAnimation() const;
	UStaticMesh* ResolveWeaponMesh() const;
};
```

- On `UCombatantDefinition` (below `GetEquippedChainStrike()`) and on `UEnemyDefinition` (below `JuiceOverrides`), add:

```cpp
	UFUNCTION(BlueprintCallable, Category="Visual")
	void SetVisualAnimSet(UCombatantAnimSet* InAnimSet);

	UFUNCTION(BlueprintCallable, Category="Visual")
	void SetVisualWeapon(
		UStaticMesh* InWeaponMesh,
		FName InSocketName,
		const FTransform& InRelativeTransform,
		const FLinearColor& InWeaponTint);
```

Update `Source/AscendantGame/Private/Data/BattleDefinitions.cpp`:
- Include `"Misc/PackageName.h"`.
- Add quiet soft-asset helper + implementations for `FCombatantVisualSpec::ResolveAnimSet`, `ResolveSkeletalMesh`, `ResolveIdleAnimation`, `ResolveWeaponMesh`, and `UCombatantDefinition`/`UEnemyDefinition::SetVisualAnimSet` + `SetVisualWeapon`:

```cpp
namespace
{
	template <typename TAsset>
	TAsset* ResolveVisualAssetQuietly(const TSoftObjectPtr<TAsset>& SoftPtr)
	{
		if (SoftPtr.IsNull())
		{
			return nullptr;
		}
		if (TAsset* Existing = SoftPtr.Get())
		{
			return Existing;
		}
		const FString PackageName = SoftPtr.ToSoftObjectPath().GetLongPackageName();
		if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
		{
			return nullptr;
		}
		return SoftPtr.LoadSynchronous();
	}
}

UCombatantAnimSet* FCombatantVisualSpec::ResolveAnimSet() const
{
	return ResolveVisualAssetQuietly(AnimSet);
}

USkeletalMesh* FCombatantVisualSpec::ResolveSkeletalMesh() const
{
	return ResolveVisualAssetQuietly(SkeletalMesh);
}

UAnimSequence* FCombatantVisualSpec::ResolveIdleAnimation() const
{
	return ResolveVisualAssetQuietly(IdleAnimation);
}

UStaticMesh* FCombatantVisualSpec::ResolveWeaponMesh() const
{
	return ResolveVisualAssetQuietly(WeaponMesh);
}

void UCombatantDefinition::SetVisualAnimSet(UCombatantAnimSet* InAnimSet)
{
	Visual.AnimSet = TSoftObjectPtr<UCombatantAnimSet>(InAnimSet);
}

void UCombatantDefinition::SetVisualWeapon(
	UStaticMesh* InWeaponMesh,
	FName InSocketName,
	const FTransform& InRelativeTransform,
	const FLinearColor& InWeaponTint)
{
	Visual.WeaponMesh = TSoftObjectPtr<UStaticMesh>(InWeaponMesh);
	Visual.WeaponSocketName = InSocketName;
	Visual.WeaponRelativeTransform = InRelativeTransform;
	Visual.WeaponTint = InWeaponTint;
}

void UEnemyDefinition::SetVisualAnimSet(UCombatantAnimSet* InAnimSet)
{
	Visual.AnimSet = TSoftObjectPtr<UCombatantAnimSet>(InAnimSet);
}

void UEnemyDefinition::SetVisualWeapon(
	UStaticMesh* InWeaponMesh,
	FName InSocketName,
	const FTransform& InRelativeTransform,
	const FLinearColor& InWeaponTint)
{
	Visual.WeaponMesh = TSoftObjectPtr<UStaticMesh>(InWeaponMesh);
	Visual.WeaponSocketName = InSocketName;
	Visual.WeaponRelativeTransform = InRelativeTransform;
	Visual.WeaponTint = InWeaponTint;
}
```

- [ ] **Step 4: Build and run tests to verify GREEN**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Data.AnimSet`
Expected: Build succeeds with 0 warnings; `Ascendant.Game.Data.AnimSet` reports 4/4 PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Data/CombatantAnimSet.h \
        Source/AscendantGame/Private/Data/CombatantAnimSet.cpp \
        Source/AscendantGame/Public/Data/BattleDefinitions.h \
        Source/AscendantGame/Private/Data/BattleDefinitions.cpp \
        Source/AscendantGame/Private/Tests/CombatantAnimSetTests.cpp
git commit -m "feat(data): add UCombatantAnimSet and weapon visual specs"
```

---

### Task 2: Pure-C++ Beat-Warped `FBattleAnimPlanner`

**Files:**
- Create: `Source/AscendantGame/Public/Animation/BattleAnimPlanner.h`
- Create: `Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleAnimPlannerTests.cpp`

**Interfaces:**
- Consumes: `EBattleAnimCue`, `IsLoopingBattleAnimCue` (`Public/Data/CombatantAnimSet.h`), and `EBeatResult` (`BattleTypes.h`).
- Produces:
  - `struct FBattleAnimClipMetrics { float DurationSeconds = 0.60f; float ImpactNormalizedTime = 0.45f; }`
  - `using FBattleAnimMetricsQuery = TFunction<FBattleAnimClipMetrics(EBattleAnimCue)>;`
  - `struct FBattleAnimPoseSample { EBattleAnimCue ActiveCue; float ActiveNormalizedTime; bool bActiveLooping; EBattleAnimCue PreviousCue; float PreviousNormalizedTime; bool bPreviousLooping; float BlendAlpha; }`
  - `class FBattleAnimPlanner` (`UObject`-free) with `Reset`, `BeginChainStrike`, `SyncChainStrike`, `NotifyBeatJudged`, `BeginAscendedStrike`, `NotifyDialJudged`, `EndStrike`, `NotifyMoveForward`, `NotifyReturnHome`, `NotifyEnemyAttack`, `NotifyCounterAttack`, `NotifyEnemyBuff`, `NotifyHitReaction`, `SetDefending`, `SetAscended`, `NotifyVictory`, `NotifyDefeat`, `Tick`, `GetCurrentSample`.

- [ ] **Step 1: Write the failing test `BattleAnimPlannerTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleAnimPlannerTests.cpp`:

```cpp
#include "Animation/BattleAnimPlanner.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FBattleAnimClipMetrics MakeFixedMetrics(EBattleAnimCue InCue)
	{
		FBattleAnimClipMetrics Metrics;
		Metrics.DurationSeconds = 0.60f;
		Metrics.ImpactNormalizedTime = (InCue == EBattleAnimCue::StrikeFinisher || InCue == EBattleAnimCue::EnemyHeavyAttack) ? 0.48f : 0.45f;
		return Metrics;
	}
}

BEGIN_DEFINE_SPEC(FBattleAnimPlannerSpec, "Ascendant.Game.Anim.Planner", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAnimPlannerSpec)

void FBattleAnimPlannerSpec::Define()
{
	It(TEXT("warps pre-beat windup to hit exact ImpactNormalizedTime at Beat TargetTime on fast and heavy chains"), [this]()
	{
		// Fast chain (Iselle 4-beat cadence: 0.80, 1.22, 1.64, 2.08)
		FBattleAnimPlanner FastPlanner;
		FastPlanner.Reset(&MakeFixedMetrics);
		FastPlanner.BeginChainStrike({ 0.80, 1.22, 1.64, 2.08 });

		FastPlanner.SyncChainStrike(0.10, false);
		TestEqual(TEXT("dash-in plays RunForward"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::RunForward);

		FastPlanner.SyncChainStrike(0.525, false);
		TestEqual(TEXT("beat 0 selects SlashA"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		TestTrue(TEXT("mid-windup strictly below impact"), FastPlanner.GetCurrentSample().ActiveNormalizedTime > 0.10f && FastPlanner.GetCurrentSample().ActiveNormalizedTime < 0.45f);

		FastPlanner.SyncChainStrike(0.80, false);
		TestNearlyEqual(TEXT("beat 0 arrives at exact ImpactNormalizedTime"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);

		// Late-Good press at 0.89 + 0.05s hit-stop still reaches beat 1 (1.22) cleanly.
		FastPlanner.NotifyBeatJudged(0, EBeatResult::Good, 0.89);
		FastPlanner.SyncChainStrike(0.92, true);
		TestEqual(TEXT("hit-stop holds SlashA contact pose"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		TestNearlyEqual(TEXT("hit-stop holds contact cursor"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);

		// Hit-stop releases at 0.94 -> transitions to SlashB windup and hits 0.45 at 1.22.
		FastPlanner.SyncChainStrike(0.94, false);
		TestEqual(TEXT("beat 1 selects SlashB"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashB);
		TestTrue(TEXT("crossfade starts below 1"), FastPlanner.GetCurrentSample().BlendAlpha < 1.0f);
		FastPlanner.SyncChainStrike(1.22, false);
		TestNearlyEqual(TEXT("beat 1 arrives at exact ImpactNormalizedTime"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);

		// Beat 2 -> SlashA, Beat 3 (final) -> StrikeFinisher (Impact 0.48)
		FastPlanner.NotifyBeatJudged(1, EBeatResult::Perfect, 1.22);
		FastPlanner.SyncChainStrike(1.30, false);
		TestEqual(TEXT("beat 2 alternates back to SlashA"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		FastPlanner.SyncChainStrike(1.64, false);
		TestNearlyEqual(TEXT("beat 2 arrives at exact ImpactNormalizedTime"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);

		FastPlanner.NotifyBeatJudged(2, EBeatResult::Perfect, 1.64);
		FastPlanner.SyncChainStrike(1.72, false);
		TestEqual(TEXT("final beat selects StrikeFinisher"), FastPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		FastPlanner.SyncChainStrike(2.08, false);
		TestNearlyEqual(TEXT("final beat arrives at finisher ImpactNormalizedTime"), FastPlanner.GetCurrentSample().ActiveNormalizedTime, 0.48f, 1e-4f);

		// Heavy chain (Brannoc 2-beat cadence: 0.95, 1.65)
		FBattleAnimPlanner HeavyPlanner;
		HeavyPlanner.Reset(&MakeFixedMetrics);
		HeavyPlanner.BeginChainStrike({ 0.95, 1.65 });
		HeavyPlanner.SyncChainStrike(0.95, false);
		TestEqual(TEXT("heavy beat 0 selects SlashA"), HeavyPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashA);
		TestNearlyEqual(TEXT("heavy beat 0 hits exact impact"), HeavyPlanner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);
		HeavyPlanner.NotifyBeatJudged(0, EBeatResult::Perfect, 0.95);
		HeavyPlanner.SyncChainStrike(1.03, false);
		TestEqual(TEXT("heavy final beat selects StrikeFinisher"), HeavyPlanner.GetCurrentSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		HeavyPlanner.SyncChainStrike(1.65, false);
		TestNearlyEqual(TEXT("heavy beat 1 hits exact finisher impact"), HeavyPlanner.GetCurrentSample().ActiveNormalizedTime, 0.48f, 1e-4f);
	});

	It(TEXT("plays final-beat follow-through after hit-stop and transitions to WhiffRecoil on Miss"), [this]()
	{
		FBattleAnimPlanner Planner;
		Planner.Reset(&MakeFixedMetrics);
		Planner.BeginChainStrike({ 0.80, 1.40 });
		Planner.SyncChainStrike(0.80, false);
		Planner.NotifyBeatJudged(0, EBeatResult::Perfect, 0.80);
		Planner.SyncChainStrike(0.88, false);
		Planner.SyncChainStrike(1.40, false);

		// Final beat judged with hit-stop active
		Planner.NotifyBeatJudged(1, EBeatResult::Perfect, -1.0);
		Planner.Tick(0.05f, true);
		TestEqual(TEXT("finisher stays active during hit-stop"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		TestNearlyEqual(TEXT("finisher cursor frozen during hit-stop"), Planner.GetCurrentSample().ActiveNormalizedTime, 0.48f, 1e-4f);

		// Release hit-stop -> follow-through advances toward 1.0
		Planner.Tick(0.14f, false);
		TestTrue(TEXT("finisher advances past impact"), Planner.GetCurrentSample().ActiveNormalizedTime > 0.70f);
		Planner.EndStrike(0.30f);
		TestEqual(TEXT("EndStrike plays ReturnHome"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::ReturnHome);
		Planner.Tick(0.35f, false);
		TestEqual(TEXT("ReturnHome settles back to Idle"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::Idle);

		// Miss transitions immediately to WhiffRecoil
		Planner.BeginChainStrike({ 0.80, 1.40 });
		Planner.SyncChainStrike(0.80, false);
		Planner.NotifyBeatJudged(0, EBeatResult::Miss, 0.95);
		TestEqual(TEXT("Miss selects WhiffRecoil"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::WhiffRecoil);
	});

	It(TEXT("drives Ascended Strike DialSlash alternation finisher and whiff"), [this]()
	{
		FBattleAnimPlanner Planner;
		Planner.Reset(&MakeFixedMetrics);
		Planner.SetAscended(true);
		Planner.Tick(0.90f, false);
		TestEqual(TEXT("AscendTransform settles into AscendedIdle"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::AscendedIdle);

		Planner.BeginAscendedStrike(3);
		TestEqual(TEXT("AscendedStrike begins with RunForward"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::RunForward);
		Planner.Tick(0.30f, false);
		TestEqual(TEXT("AscendedStrike dash settles into AscendedIdle"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::AscendedIdle);

		Planner.NotifyDialJudged(0, true);
		TestEqual(TEXT("first dial hit plays DialSlash"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DialSlash);
		Planner.Tick(0.04f, true);
		TestNearlyEqual(TEXT("dial hit holds contact during hit-stop"), Planner.GetCurrentSample().ActiveNormalizedTime, 0.45f, 1e-4f);
		Planner.Tick(0.25f, false);

		Planner.NotifyDialJudged(1, true);
		TestEqual(TEXT("second dial hit alternates SlashB"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::SlashB);
		Planner.Tick(0.25f, false);

		Planner.NotifyDialJudged(2, true);
		TestEqual(TEXT("final dial hit plays StrikeFinisher"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::StrikeFinisher);
		Planner.Tick(0.25f, false);

		Planner.NotifyDialJudged(3, false);
		TestEqual(TEXT("dial miss plays WhiffRecoil"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::WhiffRecoil);
	});

	It(TEXT("handles DefendLoop enemy actions CounterAttack HitReaction VictoryLoop DefeatCollapse and crossfade BlendAlpha"), [this]()
	{
		FBattleAnimPlanner Planner;
		Planner.Reset(&MakeFixedMetrics);

		Planner.SetDefending(true);
		TestEqual(TEXT("Defend enters DefendLoop"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DefendLoop);
		TestTrue(TEXT("crossfade starts at 0"), Planner.GetCurrentSample().BlendAlpha < 0.01f);
		Planner.Tick(0.04f, false);
		TestTrue(TEXT("crossfade progresses smoothly"), Planner.GetCurrentSample().BlendAlpha > 0.20f && Planner.GetCurrentSample().BlendAlpha < 1.0f);
		Planner.Tick(0.20f, false);
		TestNearlyEqual(TEXT("crossfade reaches 1"), Planner.GetCurrentSample().BlendAlpha, 1.0f, 1e-4f);

		Planner.NotifyHitReaction(true);
		TestEqual(TEXT("heavy hit plays HitHeavy"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::HitHeavy);
		Planner.Tick(0.05f, true);
		TestNearlyEqual(TEXT("hit reaction pauses during hit-stop"), Planner.GetCurrentSample().ActiveNormalizedTime, 0.0f, 1e-4f);
		Planner.Tick(0.40f, false);
		TestEqual(TEXT("after hit reaction returns to DefendLoop"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DefendLoop);

		Planner.SetDefending(false);
		Planner.NotifyCounterAttack(0.35f);
		TestEqual(TEXT("CounterAttack cue selected"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::CounterAttack);
		Planner.Tick(0.40f, false);
		TestEqual(TEXT("CounterAttack returns to Idle"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::Idle);

		Planner.NotifyEnemyAttack(true, 0.40f);
		TestEqual(TEXT("heavy enemy attack selected"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::EnemyHeavyAttack);
		Planner.Tick(0.45f, false);

		Planner.NotifyEnemyBuff(0.50f);
		TestEqual(TEXT("enemy buff selected"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::EnemyBuff);
		Planner.Tick(0.55f, false);

		Planner.NotifyVictory();
		TestEqual(TEXT("victory enters VictoryLoop"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::VictoryLoop);

		Planner.NotifyDefeat();
		TestEqual(TEXT("defeat enters DefeatCollapse"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DefeatCollapse);
		Planner.Tick(1.50f, false);
		TestEqual(TEXT("defeat stays on DefeatCollapse"), Planner.GetCurrentSample().ActiveCue, EBattleAnimCue::DefeatCollapse);
		TestNearlyEqual(TEXT("defeat clamps at 1"), Planner.GetCurrentSample().ActiveNormalizedTime, 1.0f, 1e-4f);
		TestFalse(TEXT("defeat is non-looping"), Planner.GetCurrentSample().bActiveLooping);
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL with `'Animation/BattleAnimPlanner.h' file not found`.

- [ ] **Step 3: Implement `BattleAnimPlanner.h` and `BattleAnimPlanner.cpp`**

Create `Source/AscendantGame/Public/Animation/BattleAnimPlanner.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"
#include "Data/CombatantAnimSet.h"

struct ASCENDANTGAME_API FBattleAnimClipMetrics
{
	float DurationSeconds = 0.60f;
	float ImpactNormalizedTime = 0.45f;
};

using FBattleAnimMetricsQuery = TFunction<FBattleAnimClipMetrics(EBattleAnimCue)>;

struct ASCENDANTGAME_API FBattleAnimPoseSample
{
	EBattleAnimCue ActiveCue = EBattleAnimCue::Idle;
	float ActiveNormalizedTime = 0.0f;
	bool bActiveLooping = true;

	EBattleAnimCue PreviousCue = EBattleAnimCue::Idle;
	float PreviousNormalizedTime = 0.0f;
	bool bPreviousLooping = true;

	float BlendAlpha = 1.0f;
};

/**
 * Pure-C++ UObject-free combatant animation state machine & beat-warped strike choreographer.
 */
class ASCENDANTGAME_API FBattleAnimPlanner
{
public:
	void Reset(FBattleAnimMetricsQuery InMetricsQuery = nullptr);

	void BeginChainStrike(const TArray<double>& InBeatTargetTimes);
	void SyncChainStrike(double InDisplayTime, bool bInHitStop);
	void NotifyBeatJudged(int32 InBeatIndex, EBeatResult InResult, double InDisplayTime);

	void BeginAscendedStrike(int32 InMaxPresses);
	void NotifyDialJudged(int32 InPressIndex, bool bInHit);
	void EndStrike(float InReturnHomeDuration);

	void NotifyMoveForward(float InDuration);
	void NotifyReturnHome(float InDuration);
	void NotifyEnemyAttack(bool bInHeavy, float InDuration = 0.38f);
	void NotifyCounterAttack(float InDuration = 0.35f);
	void NotifyEnemyBuff(float InDuration = 0.55f);
	void NotifyHitReaction(bool bInHeavy);

	void SetDefending(bool bInDefending);
	void SetAscended(bool bInAscended);
	void NotifyVictory();
	void NotifyDefeat();

	void Tick(float InUndilatedDeltaSeconds, bool bInHitStop);
	const FBattleAnimPoseSample& GetCurrentSample() const { return Sample; }

private:
	enum class EMode : uint8
	{
		BaseLoop,
		OneShot,
		ChainDash,
		ChainWindup,
		ChainContactHold,
		DefeatedClamp
	};

	FBattleAnimClipMetrics QueryMetrics(EBattleAnimCue InCue) const;
	EBattleAnimCue GetBaseLoopCue() const;
	EBattleAnimCue SelectChainBeatCue(int32 InBeatIndex) const;
	void TransitionToCue(EBattleAnimCue InCue, float InStartNormalizedTime, bool bInLooping, float InCrossfadeSeconds);
	void StartOneShot(
		EBattleAnimCue InCue,
		float InStartNormalizedTime,
		float InEndNormalizedTime,
		float InDurationSeconds,
		float InCrossfadeSeconds,
		bool bInClampAtEnd = false);
	void EnterBaseLoop(float InCrossfadeSeconds);
	void BeginNextBeatWindup(double InReleaseDisplayTime);
	void UpdateChainWindupCursor(double InDisplayTime);

	FBattleAnimMetricsQuery MetricsQuery;
	FBattleAnimPoseSample Sample;

	EMode Mode = EMode::BaseLoop;
	float CrossfadeDuration = 0.08f;

	// Persistent state flags
	bool bDefending = false;
	bool bAscended = false;
	bool bCelebrating = false;
	bool bDefeated = false;

	// One-shot playback state
	float OneShotStartNorm = 0.0f;
	float OneShotEndNorm = 1.0f;
	float OneShotElapsed = 0.0f;
	float OneShotDuration = 0.30f;
	bool bOneShotClampAtEnd = false;

	// Chain Strike beat-warping state
	TArray<double> ChainBeatTargets;
	double ChainDashEndTime = 0.25;
	double CurrentWindupStartTime = 0.25;
	int32 ActiveBeatIndex = 0;
	int32 PendingNextBeatIndex = INDEX_NONE;
	bool bChainFollowThroughPending = false;
	float ContactHoldImpactNorm = 0.45f;

	// Ascended Strike dial state
	int32 DialMaxPresses = 0;
	int32 DialHitsLanded = 0;
};
```

Create `Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp`:

```cpp
#include "Animation/BattleAnimPlanner.h"

namespace
{
	constexpr float CrossfadeActionSeconds = 0.08f;
	constexpr float CrossfadeChainStepSeconds = 0.06f;
	constexpr float CrossfadeReturnBaseSeconds = 0.14f;
	constexpr double MaxDashDurationSeconds = 0.25;
	constexpr double MinBeatLeadBeforeDashEnd = 0.15;
	constexpr double MinWindupWindowSeconds = 0.12;
	constexpr float FollowThroughDurationSeconds = 0.28f;
	constexpr float WhiffRecoilDurationSeconds = 0.32f;
	constexpr float DialSwingDurationSeconds = 0.22f;
	constexpr float AscendTransformDurationSeconds = 0.85f;
	constexpr float DefeatCollapseDurationSeconds = 0.65f;
}

void FBattleAnimPlanner::Reset(FBattleAnimMetricsQuery InMetricsQuery)
{
	MetricsQuery = MoveTemp(InMetricsQuery);
	Sample = FBattleAnimPoseSample();
	Mode = EMode::BaseLoop;
	CrossfadeDuration = CrossfadeActionSeconds;

	bDefending = false;
	bAscended = false;
	bCelebrating = false;
	bDefeated = false;

	OneShotStartNorm = 0.0f;
	OneShotEndNorm = 1.0f;
	OneShotElapsed = 0.0f;
	OneShotDuration = 0.30f;
	bOneShotClampAtEnd = false;

	ChainBeatTargets.Reset();
	ChainDashEndTime = MaxDashDurationSeconds;
	CurrentWindupStartTime = MaxDashDurationSeconds;
	ActiveBeatIndex = 0;
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;
	ContactHoldImpactNorm = 0.45f;

	DialMaxPresses = 0;
	DialHitsLanded = 0;
}

FBattleAnimClipMetrics FBattleAnimPlanner::QueryMetrics(EBattleAnimCue InCue) const
{
	FBattleAnimClipMetrics Metrics;
	if (MetricsQuery)
	{
		Metrics = MetricsQuery(InCue);
	}
	Metrics.DurationSeconds = FMath::Max(0.10f, Metrics.DurationSeconds);
	Metrics.ImpactNormalizedTime = FMath::Clamp(Metrics.ImpactNormalizedTime, 0.05f, 0.95f);
	return Metrics;
}

EBattleAnimCue FBattleAnimPlanner::GetBaseLoopCue() const
{
	if (bDefeated)
	{
		return EBattleAnimCue::DefeatCollapse;
	}
	if (bCelebrating)
	{
		return EBattleAnimCue::VictoryLoop;
	}
	if (bDefending)
	{
		return EBattleAnimCue::DefendLoop;
	}
	if (bAscended)
	{
		return EBattleAnimCue::AscendedIdle;
	}
	return EBattleAnimCue::Idle;
}

EBattleAnimCue FBattleAnimPlanner::SelectChainBeatCue(int32 InBeatIndex) const
{
	const int32 NumBeats = ChainBeatTargets.Num();
	if (NumBeats >= 2 && InBeatIndex == NumBeats - 1)
	{
		return EBattleAnimCue::StrikeFinisher;
	}
	return ((InBeatIndex % 2) == 0) ? EBattleAnimCue::SlashA : EBattleAnimCue::SlashB;
}

void FBattleAnimPlanner::TransitionToCue(
	EBattleAnimCue InCue,
	float InStartNormalizedTime,
	bool bInLooping,
	float InCrossfadeSeconds)
{
	Sample.PreviousCue = Sample.ActiveCue;
	Sample.PreviousNormalizedTime = Sample.ActiveNormalizedTime;
	Sample.bPreviousLooping = Sample.bActiveLooping;

	Sample.ActiveCue = InCue;
	Sample.ActiveNormalizedTime = FMath::Clamp(InStartNormalizedTime, 0.0f, 1.0f);
	Sample.bActiveLooping = bInLooping;

	CrossfadeDuration = FMath::Max(0.0f, InCrossfadeSeconds);
	Sample.BlendAlpha = (CrossfadeDuration > 1e-4f) ? 0.0f : 1.0f;
}

void FBattleAnimPlanner::StartOneShot(
	EBattleAnimCue InCue,
	float InStartNormalizedTime,
	float InEndNormalizedTime,
	float InDurationSeconds,
	float InCrossfadeSeconds,
	bool bInClampAtEnd)
{
	OneShotStartNorm = FMath::Clamp(InStartNormalizedTime, 0.0f, 1.0f);
	OneShotEndNorm = FMath::Clamp(InEndNormalizedTime, OneShotStartNorm, 1.0f);
	OneShotElapsed = 0.0f;
	OneShotDuration = FMath::Max(0.05f, InDurationSeconds);
	bOneShotClampAtEnd = bInClampAtEnd;
	Mode = EMode::OneShot;
	TransitionToCue(InCue, OneShotStartNorm, false, InCrossfadeSeconds);
}

void FBattleAnimPlanner::EnterBaseLoop(float InCrossfadeSeconds)
{
	if (bDefeated)
	{
		Mode = EMode::DefeatedClamp;
		Sample.ActiveCue = EBattleAnimCue::DefeatCollapse;
		Sample.ActiveNormalizedTime = 1.0f;
		Sample.bActiveLooping = false;
		return;
	}
	Mode = EMode::BaseLoop;
	const EBattleAnimCue BaseCue = GetBaseLoopCue();
	if (Sample.ActiveCue != BaseCue)
	{
		TransitionToCue(BaseCue, 0.0f, IsLoopingBattleAnimCue(BaseCue), InCrossfadeSeconds);
	}
	else
	{
		Sample.bActiveLooping = IsLoopingBattleAnimCue(BaseCue);
	}
}

void FBattleAnimPlanner::BeginChainStrike(const TArray<double>& InBeatTargetTimes)
{
	if (bDefeated)
	{
		return;
	}
	ChainBeatTargets = InBeatTargetTimes;
	ActiveBeatIndex = 0;
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;

	if (ChainBeatTargets.Num() == 0)
	{
		EnterBaseLoop(CrossfadeActionSeconds);
		return;
	}

	ChainDashEndTime = FMath::Max(0.0, FMath::Min(MaxDashDurationSeconds, ChainBeatTargets[0] - MinBeatLeadBeforeDashEnd));
	CurrentWindupStartTime = ChainDashEndTime;

	if (ChainDashEndTime > 1e-4)
	{
		Mode = EMode::ChainDash;
		TransitionToCue(EBattleAnimCue::RunForward, 0.0f, true, CrossfadeActionSeconds);
	}
	else
	{
		Mode = EMode::ChainWindup;
		TransitionToCue(SelectChainBeatCue(0), 0.0f, false, CrossfadeActionSeconds);
	}
}

void FBattleAnimPlanner::BeginNextBeatWindup(double InReleaseDisplayTime)
{
	ActiveBeatIndex = PendingNextBeatIndex;
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;

	if (!ChainBeatTargets.IsValidIndex(ActiveBeatIndex))
	{
		EnterBaseLoop(CrossfadeReturnBaseSeconds);
		return;
	}

	const double NextTargetTime = ChainBeatTargets[ActiveBeatIndex];
	CurrentWindupStartTime = FMath::Min(InReleaseDisplayTime, NextTargetTime - MinWindupWindowSeconds);
	Mode = EMode::ChainWindup;
	TransitionToCue(SelectChainBeatCue(ActiveBeatIndex), 0.0f, false, CrossfadeChainStepSeconds);
	UpdateChainWindupCursor(InReleaseDisplayTime);
}

void FBattleAnimPlanner::UpdateChainWindupCursor(double InDisplayTime)
{
	if (!ChainBeatTargets.IsValidIndex(ActiveBeatIndex))
	{
		return;
	}

	const EBattleAnimCue Cue = SelectChainBeatCue(ActiveBeatIndex);
	const float ImpactNorm = QueryMetrics(Cue).ImpactNormalizedTime;
	const double TargetTime = ChainBeatTargets[ActiveBeatIndex];
	const double WindupStart = FMath::Min(CurrentWindupStartTime, TargetTime - MinWindupWindowSeconds);

	if (InDisplayTime <= TargetTime)
	{
		const double Span = FMath::Max(0.05, TargetTime - WindupStart);
		const double Alpha = FMath::Clamp((InDisplayTime - WindupStart) / Span, 0.0, 1.0);
		Sample.ActiveNormalizedTime = static_cast<float>(Alpha) * ImpactNorm;
	}
	else
	{
		const double LateAlpha = FMath::Clamp((InDisplayTime - TargetTime) / 0.15, 0.0, 1.0);
		const float TensionCap = FMath::Min(ImpactNorm + 0.06f, 0.95f);
		Sample.ActiveNormalizedTime = FMath::Lerp(ImpactNorm, TensionCap, static_cast<float>(LateAlpha));
	}
}

void FBattleAnimPlanner::SyncChainStrike(double InDisplayTime, bool bInHitStop)
{
	if (bDefeated || ChainBeatTargets.Num() == 0)
	{
		return;
	}

	if (Mode == EMode::ChainContactHold)
	{
		if (bInHitStop)
		{
			Sample.ActiveNormalizedTime = ContactHoldImpactNorm;
			return;
		}
		if (PendingNextBeatIndex != INDEX_NONE && ChainBeatTargets.IsValidIndex(PendingNextBeatIndex))
		{
			BeginNextBeatWindup(InDisplayTime);
		}
		else if (bChainFollowThroughPending)
		{
			bChainFollowThroughPending = false;
			StartOneShot(
				Sample.ActiveCue,
				ContactHoldImpactNorm,
				1.0f,
				FollowThroughDurationSeconds,
				0.0f,
				false);
		}
		return;
	}

	if (Mode == EMode::ChainDash)
	{
		if (InDisplayTime < ChainDashEndTime)
		{
			return;
		}
		Mode = EMode::ChainWindup;
		CurrentWindupStartTime = ChainDashEndTime;
		TransitionToCue(SelectChainBeatCue(ActiveBeatIndex), 0.0f, false, CrossfadeActionSeconds);
	}

	if (Mode == EMode::ChainWindup)
	{
		UpdateChainWindupCursor(InDisplayTime);
	}
}

void FBattleAnimPlanner::NotifyBeatJudged(int32 InBeatIndex, EBeatResult InResult, double InDisplayTime)
{
	if (bDefeated)
	{
		return;
	}

	if (InResult == EBeatResult::Miss)
	{
		PendingNextBeatIndex = INDEX_NONE;
		bChainFollowThroughPending = false;
		StartOneShot(EBattleAnimCue::WhiffRecoil, 0.0f, 1.0f, WhiffRecoilDurationSeconds, CrossfadeChainStepSeconds, false);
		return;
	}

	const int32 EffectiveBeatIndex = ChainBeatTargets.IsValidIndex(InBeatIndex) ? InBeatIndex : ActiveBeatIndex;
	const EBattleAnimCue Cue = SelectChainBeatCue(EffectiveBeatIndex);
	const float ImpactNorm = QueryMetrics(Cue).ImpactNormalizedTime;
	if (Sample.ActiveCue != Cue)
	{
		TransitionToCue(Cue, ImpactNorm, false, CrossfadeChainStepSeconds);
	}
	ContactHoldImpactNorm = FMath::Max(Sample.ActiveNormalizedTime, ImpactNorm);
	Sample.ActiveNormalizedTime = ContactHoldImpactNorm;
	Sample.bActiveLooping = false;

	const bool bHasNextBeat = ChainBeatTargets.IsValidIndex(EffectiveBeatIndex + 1);
	PendingNextBeatIndex = bHasNextBeat ? (EffectiveBeatIndex + 1) : INDEX_NONE;
	bChainFollowThroughPending = !bHasNextBeat;
	Mode = EMode::ChainContactHold;
	(void)InDisplayTime;
}

void FBattleAnimPlanner::BeginAscendedStrike(int32 InMaxPresses)
{
	if (bDefeated)
	{
		return;
	}
	ChainBeatTargets.Reset();
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;
	DialMaxPresses = FMath::Max(1, InMaxPresses);
	DialHitsLanded = 0;
	StartOneShot(EBattleAnimCue::RunForward, 0.0f, 1.0f, static_cast<float>(MaxDashDurationSeconds), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyDialJudged(int32 InPressIndex, bool bInHit)
{
	(void)InPressIndex;
	if (bDefeated)
	{
		return;
	}
	if (!bInHit)
	{
		StartOneShot(EBattleAnimCue::WhiffRecoil, 0.0f, 1.0f, WhiffRecoilDurationSeconds, CrossfadeChainStepSeconds, false);
		return;
	}

	const bool bIsFinalDialHit = (DialMaxPresses >= 2) && (DialHitsLanded + 1 >= DialMaxPresses);
	const EBattleAnimCue Cue = bIsFinalDialHit
		? EBattleAnimCue::StrikeFinisher
		: (((DialHitsLanded % 2) == 0) ? EBattleAnimCue::DialSlash : EBattleAnimCue::SlashB);
	++DialHitsLanded;

	const float ImpactNorm = QueryMetrics(Cue).ImpactNormalizedTime;
	StartOneShot(Cue, ImpactNorm, 1.0f, DialSwingDurationSeconds, CrossfadeChainStepSeconds, false);
}

void FBattleAnimPlanner::EndStrike(float InReturnHomeDuration)
{
	ChainBeatTargets.Reset();
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;
	if (bDefeated)
	{
		return;
	}
	NotifyReturnHome(InReturnHomeDuration);
}

void FBattleAnimPlanner::NotifyMoveForward(float InDuration)
{
	if (bDefeated || Mode == EMode::ChainDash || Mode == EMode::ChainWindup || Mode == EMode::ChainContactHold)
	{
		return;
	}
	StartOneShot(EBattleAnimCue::RunForward, 0.0f, 1.0f, FMath::Max(0.10f, InDuration), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyReturnHome(float InDuration)
{
	if (bDefeated)
	{
		return;
	}
	StartOneShot(EBattleAnimCue::ReturnHome, 0.0f, 1.0f, FMath::Max(0.12f, InDuration), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyEnemyAttack(bool bInHeavy, float InDuration)
{
	if (bDefeated)
	{
		return;
	}
	const EBattleAnimCue Cue = bInHeavy ? EBattleAnimCue::EnemyHeavyAttack : EBattleAnimCue::EnemyAttack;
	StartOneShot(Cue, 0.0f, 1.0f, FMath::Max(0.20f, InDuration), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyCounterAttack(float InDuration)
{
	if (bDefeated)
	{
		return;
	}
	StartOneShot(EBattleAnimCue::CounterAttack, 0.0f, 1.0f, FMath::Max(0.20f, InDuration), CrossfadeChainStepSeconds, false);
}

void FBattleAnimPlanner::NotifyEnemyBuff(float InDuration)
{
	if (bDefeated)
	{
		return;
	}
	StartOneShot(EBattleAnimCue::EnemyBuff, 0.0f, 1.0f, FMath::Max(0.30f, InDuration), CrossfadeActionSeconds, false);
}

void FBattleAnimPlanner::NotifyHitReaction(bool bInHeavy)
{
	if (bDefeated)
	{
		return;
	}
	const EBattleAnimCue Cue = bInHeavy ? EBattleAnimCue::HitHeavy : EBattleAnimCue::HitLight;
	StartOneShot(Cue, 0.0f, 1.0f, bInHeavy ? 0.34f : 0.24f, CrossfadeChainStepSeconds, false);
}

void FBattleAnimPlanner::SetDefending(bool bInDefending)
{
	bDefending = bInDefending;
	if (!bDefeated && Mode == EMode::BaseLoop)
	{
		EnterBaseLoop(bDefending ? CrossfadeActionSeconds : CrossfadeReturnBaseSeconds);
	}
}

void FBattleAnimPlanner::SetAscended(bool bInAscended)
{
	const bool bWasAscended = bAscended;
	bAscended = bInAscended;
	if (bDefeated)
	{
		return;
	}
	if (bAscended && !bWasAscended)
	{
		StartOneShot(EBattleAnimCue::AscendTransform, 0.0f, 1.0f, AscendTransformDurationSeconds, CrossfadeActionSeconds, false);
	}
	else if (!bAscended && bWasAscended && Mode == EMode::BaseLoop)
	{
		EnterBaseLoop(CrossfadeReturnBaseSeconds);
	}
}

void FBattleAnimPlanner::NotifyVictory()
{
	if (bDefeated)
	{
		return;
	}
	bCelebrating = true;
	EnterBaseLoop(CrossfadeReturnBaseSeconds);
}

void FBattleAnimPlanner::NotifyDefeat()
{
	if (bDefeated)
	{
		return;
	}
	bDefeated = true;
	bDefending = false;
	bCelebrating = false;
	ChainBeatTargets.Reset();
	PendingNextBeatIndex = INDEX_NONE;
	bChainFollowThroughPending = false;
	StartOneShot(EBattleAnimCue::DefeatCollapse, 0.0f, 1.0f, DefeatCollapseDurationSeconds, CrossfadeActionSeconds, true);
}

void FBattleAnimPlanner::Tick(float InUndilatedDeltaSeconds, bool bInHitStop)
{
	if (InUndilatedDeltaSeconds <= 0.0f)
	{
		return;
	}

	if (!bInHitStop && Sample.BlendAlpha < 1.0f)
	{
		if (CrossfadeDuration <= 1e-4f)
		{
			Sample.BlendAlpha = 1.0f;
		}
		else
		{
			Sample.BlendAlpha = FMath::Clamp(Sample.BlendAlpha + (InUndilatedDeltaSeconds / CrossfadeDuration), 0.0f, 1.0f);
		}
	}

	if (bInHitStop)
	{
		return;
	}

	switch (Mode)
	{
	case EMode::BaseLoop:
	case EMode::ChainDash:
	{
		const float Duration = QueryMetrics(Sample.ActiveCue).DurationSeconds;
		Sample.ActiveNormalizedTime = FMath::Fmod(Sample.ActiveNormalizedTime + (InUndilatedDeltaSeconds / Duration), 1.0f);
		if (Sample.ActiveNormalizedTime < 0.0f)
		{
			Sample.ActiveNormalizedTime += 1.0f;
		}
		break;
	}

	case EMode::ChainContactHold:
		// If the final beat finished hit-stop while Flow is already in Presenting (so SyncChainStrike is no longer called),
		// begin the follow-through directly from Tick.
		if (bChainFollowThroughPending)
		{
			bChainFollowThroughPending = false;
			StartOneShot(
				Sample.ActiveCue,
				ContactHoldImpactNorm,
				1.0f,
				FollowThroughDurationSeconds,
				0.0f,
				false);
		}
		break;

	case EMode::OneShot:
	{
		OneShotElapsed += InUndilatedDeltaSeconds;
		const float Progress = FMath::Clamp(OneShotElapsed / OneShotDuration, 0.0f, 1.0f);
		Sample.ActiveNormalizedTime = FMath::Lerp(OneShotStartNorm, OneShotEndNorm, Progress);
		if (OneShotElapsed >= OneShotDuration)
		{
			if (bOneShotClampAtEnd)
			{
				Sample.ActiveNormalizedTime = OneShotEndNorm;
				Mode = EMode::DefeatedClamp;
			}
			else
			{
				EnterBaseLoop(CrossfadeReturnBaseSeconds);
			}
		}
		break;
	}

	case EMode::ChainWindup:
	case EMode::DefeatedClamp:
	default:
		break;
	}
}
```

- [ ] **Step 4: Build and run tests to verify GREEN**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Anim.Planner`
Expected: Build succeeds with 0 warnings; `Ascendant.Game.Anim.Planner` reports 4/4 PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Animation/BattleAnimPlanner.h \
        Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp \
        Source/AscendantGame/Private/Tests/BattleAnimPlannerTests.cpp
git commit -m "feat(anim): add pure-C++ beat-warped FBattleAnimPlanner"
```

---

### Task 3: Pure-C++ `UBattleAnimInstance` & `FBattleAnimInstanceProxy`

**Files:**
- Create: `Source/AscendantGame/Public/Animation/BattleAnimInstance.h`
- Create: `Source/AscendantGame/Private/Animation/BattleAnimInstance.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleAnimInstanceTests.cpp`

**Interfaces:**
- Consumes: UE 5.8 `Engine` animation APIs (`Animation/AnimInstance.h`, `Animation/AnimInstanceProxy.h`, `Animation/AnimNodeBase.h`, `Animation/AnimationPoseData.h`, `Animation/AnimationAsset.h`, `Animation/AnimSequenceBase.h`, `Animation/Skeleton.h`, `AnimationRuntime.h`).
- Produces:
  - `struct FBattleAnimPoseRequest` (`ActiveSequence`, `ActiveTimeSeconds`, `bActiveLooping`, `PreviousSequence`, `PreviousTimeSeconds`, `bPreviousLooping`, `BlendAlpha`)
  - `struct FBattleAnimInstanceProxy : public FAnimInstanceProxy`
  - `class UBattleAnimInstance : public UAnimInstance` with `SetPoseRequest(const FBattleAnimPoseRequest&)`, `GetPoseRequest() const`, `GetEvaluationCount() const`

- [ ] **Step 1: Write the failing test `BattleAnimInstanceTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleAnimInstanceTests.cpp`:

```cpp
#include "Animation/BattleAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedAnimInstanceTestWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create()
		{
			if (!GEngine)
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!GameInstance || !World)
			{
				return false;
			}
			World->bShouldSimulatePhysics = false;
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			WorldContext.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
			World->SetGameMode(TravelURL);
			World->InitializeActorsForPlay(TravelURL);
			World->BeginPlay();
			return World->HasBegunPlay();
		}

		void Tick(float DeltaSeconds)
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}

		~FScopedAnimInstanceTestWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				World->RemoveFromRoot();
				if (GameInstance)
				{
					GameInstance->Shutdown();
				}
				if (GEngine)
				{
					GEngine->DestroyWorldContext(World);
				}
				World->DestroyWorld(false);
				World = nullptr;
			}
		}
	};
}

BEGIN_DEFINE_SPEC(FBattleAnimInstanceSpec, "Ascendant.Game.Anim.Instance", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAnimInstanceSpec)

void FBattleAnimInstanceSpec::Define()
{
	It(TEXT("evaluates ref pose safely on null and mismatched-skeleton sequences without warnings"), [this]()
	{
		FScopedAnimInstanceTestWorld TestWorld;
		if (!TestTrue(TEXT("created test world"), TestWorld.Create()))
		{
			return;
		}

		USkeletalMesh* TestMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
		if (!TestNotNull(TEXT("loaded Engine SkeletalCube"), TestMesh))
		{
			return;
		}

		AActor* HostActor = TestWorld.World->SpawnActor<AActor>();
		USkeletalMeshComponent* SkelComp = NewObject<USkeletalMeshComponent>(HostActor);
		HostActor->SetRootComponent(SkelComp);
		SkelComp->RegisterComponent();
		SkelComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		SkelComp->SetSkeletalMeshAsset(TestMesh);
		SkelComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		SkelComp->SetAnimInstanceClass(UBattleAnimInstance::StaticClass());
		SkelComp->InitAnim(true);

		UBattleAnimInstance* AnimInst = Cast<UBattleAnimInstance>(SkelComp->GetAnimInstance());
		if (!TestNotNull(TEXT("UBattleAnimInstance instantiated"), AnimInst))
		{
			return;
		}

		// Null sequence falls back cleanly to ref pose and increments EvaluationCount.
		FBattleAnimPoseRequest NullReq;
		NullReq.ActiveSequence = nullptr;
		NullReq.BlendAlpha = 1.5f;
		AnimInst->SetPoseRequest(NullReq);
		TestNearlyEqual(TEXT("BlendAlpha clamped to 1"), AnimInst->GetPoseRequest().BlendAlpha, 1.0f, 1e-4f);

		TestWorld.Tick(1.0f / 30.0f);
		const uint32 EvalAfterNull = AnimInst->GetEvaluationCount();
		TestTrue(TEXT("Evaluate executed on null request"), EvalAfterNull > 0);

		// Mismatched skeleton sequence is filtered safely on the game thread in PreUpdate.
		USkeleton* UnrelatedSkeleton = NewObject<USkeleton>(GetTransientPackage());
		UAnimSequence* MismatchedSeq = NewObject<UAnimSequence>(GetTransientPackage());
		MismatchedSeq->SetSkeleton(UnrelatedSkeleton);

		FBattleAnimPoseRequest MismatchReq;
		MismatchReq.ActiveSequence = MismatchedSeq;
		MismatchReq.ActiveTimeSeconds = 0.2f;
		MismatchReq.PreviousSequence = MismatchedSeq;
		MismatchReq.PreviousTimeSeconds = 0.1f;
		MismatchReq.BlendAlpha = 0.5f;
		AnimInst->SetPoseRequest(MismatchReq);

		TestWorld.Tick(1.0f / 30.0f);
		TestTrue(TEXT("Evaluate executed cleanly with mismatched skeleton"), AnimInst->GetEvaluationCount() > EvalAfterNull);
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL with `'Animation/BattleAnimInstance.h' file not found`.

- [ ] **Step 3: Implement `BattleAnimInstance.h` and `BattleAnimInstance.cpp`**

Create `Source/AscendantGame/Public/Animation/BattleAnimInstance.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "BattleAnimInstance.generated.h"

class UAnimSequenceBase;

USTRUCT()
struct ASCENDANTGAME_API FBattleAnimPoseRequest
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> ActiveSequence = nullptr;

	float ActiveTimeSeconds = 0.0f;
	bool bActiveLooping = true;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> PreviousSequence = nullptr;

	float PreviousTimeSeconds = 0.0f;
	bool bPreviousLooping = true;

	float BlendAlpha = 1.0f;
};

USTRUCT()
struct ASCENDANTGAME_API FBattleAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

public:
	FBattleAnimInstanceProxy() = default;
	explicit FBattleAnimInstanceProxy(UAnimInstance* InAnimInstance)
		: FAnimInstanceProxy(InAnimInstance)
	{
	}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	uint32 GetEvaluationCount() const { return EvaluationCount; }

private:
	const UAnimSequenceBase* ActiveSeq = nullptr;
	float ActiveTime = 0.0f;
	bool bActiveLooping = true;

	const UAnimSequenceBase* PrevSeq = nullptr;
	float PrevTime = 0.0f;
	bool bPrevLooping = true;

	float BlendAlpha = 1.0f;
	uint32 EvaluationCount = 0;
};

/**
 * Pure-C++ UAnimInstance that evaluates and crossfades UAnimSequence clips without any AnimBlueprint graph.
 */
UCLASS(Transient)
class ASCENDANTGAME_API UBattleAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	void SetPoseRequest(const FBattleAnimPoseRequest& InRequest);
	const FBattleAnimPoseRequest& GetPoseRequest() const { return PendingRequest; }
	uint32 GetEvaluationCount() const;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	UPROPERTY(Transient)
	FBattleAnimPoseRequest PendingRequest;

	FBattleAnimInstanceProxy BattleProxy;
	bool bProxyInitialized = false;
};
```

Create `Source/AscendantGame/Private/Animation/BattleAnimInstance.cpp`:

```cpp
#include "Animation/BattleAnimInstance.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAsset.h"

namespace
{
	const UAnimSequenceBase* ValidateSequenceForMesh(
		const UAnimSequenceBase* InSequence,
		const USkinnedAsset* InSkinnedAsset)
	{
		if (!InSequence || !InSkinnedAsset)
		{
			return nullptr;
		}
		const USkeleton* SeqSkeleton = InSequence->GetSkeleton();
		if (!SeqSkeleton || !SeqSkeleton->IsCompatibleMesh(InSkinnedAsset))
		{
			return nullptr;
		}
		return InSequence;
	}
}

void FBattleAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	ActiveSeq = nullptr;
	PrevSeq = nullptr;
	ActiveTime = 0.0f;
	PrevTime = 0.0f;
	bActiveLooping = true;
	bPrevLooping = true;
	BlendAlpha = 1.0f;

	const UBattleAnimInstance* BattleAnim = Cast<UBattleAnimInstance>(InAnimInstance);
	if (!BattleAnim)
	{
		return;
	}

	const USkeletalMeshComponent* SkelComp = BattleAnim->GetSkelMeshComponent();
	const USkinnedAsset* SkinnedAsset = SkelComp ? SkelComp->GetSkinnedAsset() : nullptr;
	if (!SkinnedAsset)
	{
		return;
	}

	const FBattleAnimPoseRequest& Req = BattleAnim->GetPoseRequest();
	ActiveSeq = ValidateSequenceForMesh(Req.ActiveSequence.Get(), SkinnedAsset);
	ActiveTime = FMath::Max(0.0f, Req.ActiveTimeSeconds);
	bActiveLooping = Req.bActiveLooping;

	PrevSeq = ValidateSequenceForMesh(Req.PreviousSequence.Get(), SkinnedAsset);
	PrevTime = FMath::Max(0.0f, Req.PreviousTimeSeconds);
	bPrevLooping = Req.bPreviousLooping;

	BlendAlpha = FMath::Clamp(Req.BlendAlpha, 0.0f, 1.0f);
}

bool FBattleAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	++EvaluationCount;
	Output.ResetToRefPose();

	if (!ActiveSeq)
	{
		return true;
	}

	FAnimationPoseData ActivePoseData(Output);
	const FAnimExtractContext ActiveContext(
		static_cast<double>(ActiveTime),
		/*InbExtractRootMotion=*/false,
		FDeltaTimeRecord(),
		bActiveLooping);

	if (PrevSeq && BlendAlpha < 0.999f)
	{
		const FAnimExtractContext PrevContext(
			static_cast<double>(PrevTime),
			/*InbExtractRootMotion=*/false,
			FDeltaTimeRecord(),
			bPrevLooping);

		if (BlendAlpha <= 0.001f)
		{
			PrevSeq->GetAnimationPose(ActivePoseData, PrevContext);
			return true;
		}

		ActiveSeq->GetAnimationPose(ActivePoseData, ActiveContext);

		FPoseContext PrevPoseContext(Output);
		PrevPoseContext.ResetToRefPose();
		FAnimationPoseData PrevPoseData(PrevPoseContext);
		PrevSeq->GetAnimationPose(PrevPoseData, PrevContext);

		FAnimationRuntime::BlendTwoPosesTogether(
			PrevPoseData,
			ActivePoseData,
			1.0f - BlendAlpha,
			ActivePoseData);
		return true;
	}

	ActiveSeq->GetAnimationPose(ActivePoseData, ActiveContext);
	return true;
}

void UBattleAnimInstance::SetPoseRequest(const FBattleAnimPoseRequest& InRequest)
{
	PendingRequest = InRequest;
	PendingRequest.ActiveTimeSeconds = FMath::Max(0.0f, PendingRequest.ActiveTimeSeconds);
	PendingRequest.PreviousTimeSeconds = FMath::Max(0.0f, PendingRequest.PreviousTimeSeconds);
	PendingRequest.BlendAlpha = FMath::Clamp(PendingRequest.BlendAlpha, 0.0f, 1.0f);
}

uint32 UBattleAnimInstance::GetEvaluationCount() const
{
	return bProxyInitialized ? BattleProxy.GetEvaluationCount() : 0u;
}

FAnimInstanceProxy* UBattleAnimInstance::CreateAnimInstanceProxy()
{
	BattleProxy = FBattleAnimInstanceProxy(this);
	bProxyInitialized = true;
	return &BattleProxy;
}

void UBattleAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	(void)InProxy;
	bProxyInitialized = false;
}
```

- [ ] **Step 4: Build and run tests to verify GREEN**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Anim.Instance`
Expected: Build succeeds with 0 warnings; `Ascendant.Game.Anim.Instance` reports 1/1 PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Animation/BattleAnimInstance.h \
        Source/AscendantGame/Private/Animation/BattleAnimInstance.cpp \
        Source/AscendantGame/Private/Tests/BattleAnimInstanceTests.cpp
git commit -m "feat(anim): add pure-C++ UBattleAnimInstance pose evaluator"
```

---

### Task 4: `ABattleCombatantActor` & `ABattleDirector` Skeletal, Weapon & Beat-Sync Integration

**Files:**
- Modify: `Source/AscendantGame/Public/Arena/BattleCombatantActor.h:1-168`
- Modify: `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp:1-605`
- Modify: `Source/AscendantGame/Public/Battle/BattleDirector.h:1-122`
- Modify: `Source/AscendantGame/Private/Battle/BattleDirector.cpp:1-708`
- Test: `Source/AscendantGame/Private/Tests/BattleAnimWorldTests.cpp`

**Interfaces:**
- Consumes:
  - `UCombatantAnimSet`, `EBattleAnimCue`, `IsLoopingBattleAnimCue` (Task 1)
  - `FCombatantVisualSpec::ResolveAnimSet`, `ResolveSkeletalMesh`, `ResolveIdleAnimation`, `ResolveWeaponMesh`, `WeaponSocketName`, `WeaponRelativeTransform`, `WeaponTint` (Task 1)
  - `FBattleAnimPlanner`, `FBattleAnimPoseSample`, `FBattleAnimClipMetrics` (Task 2)
  - `UBattleAnimInstance`, `FBattleAnimPoseRequest` (Task 3)
  - `FBattleFlow::GetStrikeElapsed`, `FBattleSimulation::GetActiveChainRun`, `EEnemyAction` (`BattleEnemyBrain.h`)
- Produces:
  - `ABattleCombatantActor`: `NotifyChainStrikeBegan`, `NotifyAscendedStrikeBegan`, `SyncStrikeAnimation`, `NotifyBeatJudged`, `NotifyDialJudged`, `NotifyEnemyAttack`, `NotifyCounterRetaliation`, `NotifyEnemyBuff`, `IsUsingAnimSet`, `GetBattleAnimInstance`, `GetWeaponMeshComponent`, `GetCurrentAnimSample`, `GetPreloadedClipCount`, `IsShieldMeshVisible`
  - `ABattleDirector`: live beat-synced animation forwarding during `Tick` and all battle events in `HandleFlowEvent`

- [ ] **Step 1: Write the failing test `BattleAnimWorldTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleAnimWorldTests.cpp`:

```cpp
#include "Animation/BattleAnimInstance.h"
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Data/CombatantAnimSet.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedAnimWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create()
		{
			if (!GEngine)
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!GameInstance || !World)
			{
				return false;
			}
			World->bShouldSimulatePhysics = false;
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			WorldContext.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
			World->SetGameMode(TravelURL);
			World->InitializeActorsForPlay(TravelURL);
			World->BeginPlay();
			return World->HasBegunPlay();
		}

		void Tick(float DeltaSeconds)
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}

		~FScopedAnimWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				World->RemoveFromRoot();
				if (GameInstance)
				{
					GameInstance->Shutdown();
				}
				if (GEngine)
				{
					GEngine->DestroyWorldContext(World);
				}
				World->DestroyWorld(false);
				World = nullptr;
			}
		}
	};

	UCombatantAnimSet* MakeTransientTestAnimSet(USkeletalMesh* Mesh)
	{
		UCombatantAnimSet* Set = NewObject<UCombatantAnimSet>(GetTransientPackage());
		Set->SetSkeletalMesh(Mesh);

		const EBattleAnimCue AllCues[] = {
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
		for (EBattleAnimCue Cue : AllCues)
		{
			UAnimSequence* Clip = NewObject<UAnimSequence>(GetTransientPackage());
			Set->SetClip(Cue, Clip, (Cue == EBattleAnimCue::StrikeFinisher) ? 0.48f : 0.45f);
		}
		return Set;
	}
}

BEGIN_DEFINE_SPEC(FBattleAnimWorldSpec, "Ascendant.Game.Battle.AnimWorld", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAnimWorldSpec)

void FBattleAnimWorldSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("spawns UBattleAnimInstance attaches weapons drives beat-synced cues defends and collapses without hiding"), [this]()
	{
		FScopedAnimWorld TestWorld;
		if (!TestTrue(TEXT("created anim test world"), TestWorld.Create()))
		{
			return;
		}

		USkeletalMesh* TestMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
		UStaticMesh* TestWeapon = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("SkeletalCube loaded"), TestMesh) || !TestNotNull(TEXT("Cube loaded"), TestWeapon))
		{
			return;
		}

		UCombatantAnimSet* HeroAnimSet = MakeTransientTestAnimSet(TestMesh);
		UCombatantAnimSet* EnemyAnimSet = MakeTransientTestAnimSet(TestMesh);

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 42);
		Encounter->Party[0]->SetVisualAnimSet(HeroAnimSet);
		Encounter->Party[0]->SetVisualWeapon(TestWeapon, FName(TEXT("weapon_r")), FTransform::Identity, FLinearColor(0.85f, 0.85f, 0.90f));
		Encounter->Enemies[0]->MaxHP = 500;
		Encounter->Enemies[0]->SetVisualAnimSet(EnemyAnimSet);

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 100.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->bAutoPlay = false;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		ABattleCombatantActor* HeroActor = Director->GetCombatantActor(0);
		ABattleCombatantActor* EnemyActor = Director->GetCombatantActor(1);
		if (!TestNotNull(TEXT("hero spawned"), HeroActor) || !TestNotNull(TEXT("enemy spawned"), EnemyActor))
		{
			return;
		}

		TestTrue(TEXT("hero uses AnimSet"), HeroActor->IsUsingAnimSet());
		TestNotNull(TEXT("hero has UBattleAnimInstance"), HeroActor->GetBattleAnimInstance());
		TestEqual(TEXT("hero rooted 19 clips"), HeroActor->GetPreloadedClipCount(), 19);
		TestNotNull(TEXT("weapon component created"), HeroActor->GetWeaponMeshComponent());
		TestEqual(TEXT("weapon mesh assigned"), HeroActor->GetWeaponMeshComponent()->GetStaticMesh(), TestWeapon);
		TestTrue(TEXT("weapon visible"), HeroActor->GetWeaponMeshComponent()->IsVisible());

		// Advance into AwaitingCommand
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("AwaitingCommand reached"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		// Defend keeps primitive ShieldMesh hidden in skeletal mode while driving DefendLoop
		TestEqual(TEXT("Defend submitted"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
		HeroActor->SetDefending(true);
		TestEqual(TEXT("hero plays DefendLoop"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::DefendLoop);
		TestFalse(TEXT("primitive ShieldMesh stays hidden in skeletal mode"), HeroActor->IsShieldMeshVisible());

		// Advance through enemy turn back to hero AwaitingCommand
		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.05;
			TestWorld.Tick(0.05f);
		}
		TestEqual(TEXT("returned to AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		// Start Chain Strike (beats at 0.8, 1.4, 2.0) and verify RunForward -> SlashA -> SlashB -> StrikeFinisher
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 200.0;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("entered Striking"), Director->GetFlowState(), EBattleFlowState::Striking);

		FakeNow = 200.10;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("dash-in plays RunForward"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::RunForward);

		FakeNow = 200.80;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("beat 0 plays SlashA"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::SlashA);
		TestNearlyEqual(TEXT("beat 0 reaches exact ImpactNormalizedTime"), HeroActor->GetCurrentAnimSample().ActiveNormalizedTime, 0.45f, 1e-3f);

		Director->StrikePressedAt(200.80);
		// Tick past 0.08s hit-stop (two ticks so Actor::Tick clears HitStop before Director::Tick syncs regardless of tick order)
		FakeNow = 200.90;
		TestWorld.Tick(0.10f);
		FakeNow = 200.92;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("beat 1 transitions to SlashB"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::SlashB);

		FakeNow = 201.40;
		TestWorld.Tick(0.016f);
		TestNearlyEqual(TEXT("beat 1 reaches exact ImpactNormalizedTime"), HeroActor->GetCurrentAnimSample().ActiveNormalizedTime, 0.45f, 1e-3f);
		Director->StrikePressedAt(201.40);

		FakeNow = 201.50;
		TestWorld.Tick(0.10f);
		FakeNow = 201.52;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("final beat transitions to StrikeFinisher"), HeroActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::StrikeFinisher);

		FakeNow = 202.00;
		TestWorld.Tick(0.016f);
		TestNearlyEqual(TEXT("final beat reaches finisher impact"), HeroActor->GetCurrentAnimSample().ActiveNormalizedTime, 0.48f, 1e-3f);
		Director->StrikePressedAt(202.00);

		// Defeat in skeletal mode plays DefeatCollapse and keeps actor visible on floor
		EnemyActor->PlayDefeat();
		for (int32 Step = 0; Step < 30; ++Step)
		{
			FakeNow += 0.05;
			TestWorld.Tick(0.05f);
		}
		TestEqual(TEXT("defeated enemy stays on DefeatCollapse"), EnemyActor->GetCurrentAnimSample().ActiveCue, EBattleAnimCue::DefeatCollapse);
		TestNearlyEqual(TEXT("defeated enemy clamped at end"), EnemyActor->GetCurrentAnimSample().ActiveNormalizedTime, 1.0f, 1e-3f);
		TestFalse(TEXT("defeated skeletal enemy remains visible"), EnemyActor->IsHidden());
	});

	It(TEXT("preserves primitive grey-box fallback when AnimSet is unset"), [this]()
	{
		FScopedAnimWorld TestWorld;
		if (!TestTrue(TEXT("created fallback world"), TestWorld.Create()))
		{
			return;
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = MakeTransientEncounter(1, 1, 7);
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		ABattleCombatantActor* HeroActor = Director->GetCombatantActor(0);
		if (!TestNotNull(TEXT("hero spawned"), HeroActor))
		{
			return;
		}

		TestFalse(TEXT("primitive hero does not use AnimSet"), HeroActor->IsUsingAnimSet());
		TestNull(TEXT("primitive hero has no UBattleAnimInstance"), HeroActor->GetBattleAnimInstance());
		HeroActor->SetDefending(true);
		TestTrue(TEXT("primitive ShieldMesh visible when defending"), HeroActor->IsShieldMeshVisible());
		HeroActor->PlayDefeat();
		for (int32 Step = 0; Step < 20; ++Step)
		{
			FakeNow += 0.05;
			TestWorld.Tick(0.05f);
		}
		TestTrue(TEXT("primitive defeated actor hides after tip-over"), HeroActor->IsHidden());
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL because `IsUsingAnimSet`, `GetBattleAnimInstance`, `GetWeaponMeshComponent`, `GetCurrentAnimSample`, `GetPreloadedClipCount`, and `IsShieldMeshVisible` do not exist on `ABattleCombatantActor`.

- [ ] **Step 3: Update `BattleCombatantActor.h`, `BattleCombatantActor.cpp`, `BattleDirector.h`, and `BattleDirector.cpp`**

In `Source/AscendantGame/Public/Arena/BattleCombatantActor.h`:
- Include `"Animation/BattleAnimPlanner.h"` alongside existing includes and forward-declare `class UBattleAnimInstance;`, `class FBattleFlow;`, `class UCombatantAnimSet;`, `class USkeletalMesh;`, `class UAnimSequence;`.
- Add public methods:
```cpp
	void NotifyChainStrikeBegan(const FChainStrikeDefinition& InChainDef);
	void NotifyAscendedStrikeBegan(int32 InMaxPresses);
	void SyncStrikeAnimation(const FBattleFlow& InFlow, double InNowSeconds);
	void NotifyBeatJudged(int32 InBeatIndex, EBeatResult InResult, double InDisplayTime);
	void NotifyDialJudged(int32 InPressIndex, bool bInHit);
	void NotifyEnemyAttack(bool bInHeavy, const FVector& InTowardLocation, float InDuration = 0.35f);
	void NotifyCounterRetaliation(const FVector& InTowardLocation, float InDuration = 0.35f);
	void NotifyEnemyBuff();

	bool IsUsingAnimSet() const { return bUsingAnimSet; }
	UBattleAnimInstance* GetBattleAnimInstance() const { return ActiveAnimInstance.Get(); }
	UStaticMeshComponent* GetWeaponMeshComponent() const { return WeaponMeshComp.Get(); }
	const FBattleAnimPoseSample& GetCurrentAnimSample() const { return AnimPlanner.GetCurrentSample(); }
	int32 GetPreloadedClipCount() const { return PreloadedClips.Num(); }
	bool IsShieldMeshVisible() const;
```
- Add private helpers & members:
```cpp
	void PushCurrentAnimPose();
	void ClearLoadedVisualAssets();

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

	FBattleAnimPlanner AnimPlanner;
	FLinearColor WeaponTint = FLinearColor(0.78f, 0.80f, 0.85f);
	bool bUsingAnimSet = false;
```

In `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp`:
- Include `"Animation/BattleAnimInstance.h"` and `"Battle/BattleFlow.h"`.
- In `ABattleCombatantActor::ABattleCombatantActor()`:
  - Set `SkeletalComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;`
  - Create `WeaponMeshComp`:
    ```cpp
    WeaponMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMeshComp"));
    WeaponMeshComp->SetupAttachment(SkeletalComp);
    WeaponMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WeaponMeshComp->SetVisibility(false);
    ```
- Implement `ClearLoadedVisualAssets()`:
  ```cpp
  void ABattleCombatantActor::ClearLoadedVisualAssets()
  {
      LoadedAnimSet = nullptr;
      LoadedSkeletalMesh = nullptr;
      LoadedWeaponMesh = nullptr;
      PreloadedClips.Reset();
      WeaponMaterials.Reset();
      ActiveAnimInstance = nullptr;
      bUsingAnimSet = false;
      AnimPlanner.Reset();
  }
  ```
- In `BuildVisualGeometry(const FCombatantVisualSpec& Visual)`:
  - Call `ClearLoadedVisualAssets();` and set `WeaponTint = Visual.WeaponTint;`, `WeaponMeshComp->SetVisibility(false);`, `WeaponMeshComp->SetStaticMesh(nullptr);`.
  - Resolve `LoadedAnimSet = Visual.ResolveAnimSet();`
  - Resolve `USkeletalMesh* ResolvedSkel = (LoadedAnimSet != nullptr) ? LoadedAnimSet->ResolveSkeletalMesh() : nullptr;`
  - If `!ResolvedSkel`, fall back to `ResolvedSkel = Visual.ResolveSkeletalMesh();`
  - When `ResolvedSkel != nullptr`:
    - `LoadedSkeletalMesh = ResolvedSkel;`
    - Hide `BodyMesh` and `HeadMesh`, assign `SkeletalComp->SetSkeletalMeshAsset(LoadedSkeletalMesh);`, `SkeletalComp->SetVisibility(true);`.
    - Create `M_Greybox` MIDs for every material slot of `SkeletalComp`:
      ```cpp
      const int32 NumSkelSlots = FMath::Max(1, SkeletalComp->GetNumMaterials());
      for (int32 SlotIdx = 0; SlotIdx < NumSkelSlots; ++SlotIdx)
      {
          if (BaseMaterial)
          {
              if (UMaterialInstanceDynamic* SkelMid = UMaterialInstanceDynamic::Create(BaseMaterial, this))
              {
                  SkeletalComp->SetMaterial(SlotIdx, SkelMid);
                  DynamicMaterials.Add(SkelMid);
              }
          }
      }
      ```
    - If `LoadedAnimSet != nullptr`:
      ```cpp
      bUsingAnimSet = true;
      LoadedAnimSet->CollectPreloadedClips(PreloadedClips);
      SkeletalComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
      SkeletalComp->SetAnimInstanceClass(UBattleAnimInstance::StaticClass());
      SkeletalComp->InitAnim(true);
      ActiveAnimInstance = Cast<UBattleAnimInstance>(SkeletalComp->GetAnimInstance());

      UCombatantAnimSet* CapturedSet = LoadedAnimSet.Get();
      AnimPlanner.Reset([CapturedSet](EBattleAnimCue InCue) -> FBattleAnimClipMetrics
      {
          FBattleAnimClipMetrics Metrics;
          if (CapturedSet)
          {
              float ResolvedImpact = 0.45f;
              if (UAnimSequence* Seq = CapturedSet->ResolveClip(InCue, &ResolvedImpact))
              {
                  Metrics.DurationSeconds = FMath::Max(0.10f, Seq->GetPlayLength());
                  Metrics.ImpactNormalizedTime = ResolvedImpact;
              }
          }
          return Metrics;
      });
      PushCurrentAnimPose();
      ```
    - Else (legacy standalone `SkeletalMesh` + `IdleAnimation`):
      ```cpp
      SkeletalComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
      if (UAnimSequence* LoadedIdle = Visual.ResolveIdleAnimation())
      {
          PreloadedClips.AddUnique(LoadedIdle);
          SkeletalComp->PlayAnimation(LoadedIdle, true);
      }
      ```
    - Attach optional `WeaponMesh`:
      ```cpp
      LoadedWeaponMesh = Visual.ResolveWeaponMesh();
      if (LoadedWeaponMesh)
      {
          WeaponMeshComp->SetStaticMesh(LoadedWeaponMesh);
          const bool bHasSocket = !Visual.WeaponSocketName.IsNone() && SkeletalComp->DoesSocketExist(Visual.WeaponSocketName);
          if (bHasSocket)
          {
              WeaponMeshComp->AttachToComponent(
                  SkeletalComp,
                  FAttachmentTransformRules::SnapToTargetNotIncludingScale,
                  Visual.WeaponSocketName);
          }
          else
          {
              WeaponMeshComp->AttachToComponent(
                  VisualRoot,
                  FAttachmentTransformRules::SnapToTargetNotIncludingScale,
                  NAME_None);
          }
          WeaponMeshComp->SetRelativeTransform(Visual.WeaponRelativeTransform);
          const int32 NumWeaponSlots = FMath::Max(1, WeaponMeshComp->GetNumMaterials());
          for (int32 SlotIdx = 0; SlotIdx < NumWeaponSlots; ++SlotIdx)
          {
              if (BaseMaterial)
              {
                  if (UMaterialInstanceDynamic* WeaponMid = UMaterialInstanceDynamic::Create(BaseMaterial, this))
                  {
                      WeaponMeshComp->SetMaterial(SlotIdx, WeaponMid);
                      WeaponMaterials.Add(WeaponMid);
                  }
              }
          }
          WeaponMeshComp->SetVisibility(true);
      }
      ```
    - Set `FocusHeight = 140.0f * BaseScale;` and return.
  - Otherwise keep the existing primitive `Humanoid`/`Brute`/`Wisp` construction unchanged.
- In `RefreshMaterialParameters()`: after updating `DynamicMaterials`, also update `WeaponMaterials`:
  ```cpp
  const FLinearColor WeaponDisplayColor = bFlashing ? FLinearColor::White : WeaponTint;
  for (UMaterialInstanceDynamic* WeaponMid : WeaponMaterials)
  {
      if (WeaponMid)
      {
          WeaponMid->SetVectorParameterValue(TEXT("BaseColor"), WeaponDisplayColor);
          WeaponMid->SetVectorParameterValue(TEXT("Color"), WeaponDisplayColor);
          WeaponMid->SetVectorParameterValue(TEXT("EmissiveColor"), EmissiveColor);
          WeaponMid->SetScalarParameterValue(TEXT("EmissiveStrength"), EmissiveStrength);
      }
  }
  ```
- Implement `PushCurrentAnimPose()`:
  ```cpp
  void ABattleCombatantActor::PushCurrentAnimPose()
  {
      if (!bUsingAnimSet || !LoadedAnimSet || !ActiveAnimInstance)
      {
          return;
      }

      const FBattleAnimPoseSample& Sample = AnimPlanner.GetCurrentSample();
      UAnimSequence* ActiveSeq = LoadedAnimSet->ResolveClip(Sample.ActiveCue);
      UAnimSequence* PrevSeq = (Sample.BlendAlpha < 0.999f) ? LoadedAnimSet->ResolveClip(Sample.PreviousCue) : nullptr;

      FBattleAnimPoseRequest Req;
      Req.ActiveSequence = ActiveSeq;
      Req.ActiveTimeSeconds = ActiveSeq ? (Sample.ActiveNormalizedTime * FMath::Max(0.01f, ActiveSeq->GetPlayLength())) : 0.0f;
      Req.bActiveLooping = Sample.bActiveLooping;
      Req.PreviousSequence = PrevSeq;
      Req.PreviousTimeSeconds = PrevSeq ? (Sample.PreviousNormalizedTime * FMath::Max(0.01f, PrevSeq->GetPlayLength())) : 0.0f;
      Req.bPreviousLooping = Sample.bPreviousLooping;
      Req.BlendAlpha = Sample.BlendAlpha;
      ActiveAnimInstance->SetPoseRequest(Req);
  }
  ```
- Implement choreography & diagnostic hooks:
  ```cpp
  void ABattleCombatantActor::NotifyChainStrikeBegan(const FChainStrikeDefinition& InChainDef)
  {
      if (!bUsingAnimSet)
      {
          return;
      }
      TArray<double> BeatTargets;
      BeatTargets.Reserve(InChainDef.Beats.Num());
      for (const FBeatDefinition& Beat : InChainDef.Beats)
      {
          BeatTargets.Add(Beat.TargetTime);
      }
      AnimPlanner.BeginChainStrike(BeatTargets);
      PushCurrentAnimPose();
  }

  void ABattleCombatantActor::NotifyAscendedStrikeBegan(int32 InMaxPresses)
  {
      if (!bUsingAnimSet)
      {
          return;
      }
      AnimPlanner.BeginAscendedStrike(InMaxPresses);
      PushCurrentAnimPose();
  }

  void ABattleCombatantActor::SyncStrikeAnimation(const FBattleFlow& InFlow, double InNowSeconds)
  {
      if (!bUsingAnimSet || InFlow.GetState() != EBattleFlowState::Striking)
      {
          return;
      }
      if (InFlow.GetSimulation().GetActiveChainRun() != nullptr)
      {
          AnimPlanner.SyncChainStrike(InFlow.GetStrikeElapsed(InNowSeconds), HitStopRemaining > 0.0f);
          PushCurrentAnimPose();
      }
  }

  void ABattleCombatantActor::NotifyBeatJudged(int32 InBeatIndex, EBeatResult InResult, double InDisplayTime)
  {
      if (!bUsingAnimSet)
      {
          return;
      }
      AnimPlanner.NotifyBeatJudged(InBeatIndex, InResult, InDisplayTime);
      PushCurrentAnimPose();
  }

  void ABattleCombatantActor::NotifyDialJudged(int32 InPressIndex, bool bInHit)
  {
      if (!bUsingAnimSet)
      {
          return;
      }
      AnimPlanner.NotifyDialJudged(InPressIndex, bInHit);
      PushCurrentAnimPose();
  }

  void ABattleCombatantActor::NotifyEnemyAttack(bool bInHeavy, const FVector& InTowardLocation, float InDuration)
  {
      PlayLunge(InTowardLocation, InDuration);
      if (bUsingAnimSet)
      {
          AnimPlanner.NotifyEnemyAttack(bInHeavy, FMath::Max(0.35f, InDuration));
          PushCurrentAnimPose();
      }
  }

  void ABattleCombatantActor::NotifyCounterRetaliation(const FVector& InTowardLocation, float InDuration)
  {
      PlayLunge(InTowardLocation, InDuration);
      if (bUsingAnimSet)
      {
          AnimPlanner.NotifyCounterAttack(FMath::Max(0.35f, InDuration));
          PushCurrentAnimPose();
      }
  }

  void ABattleCombatantActor::NotifyEnemyBuff()
  {
      if (bUsingAnimSet)
      {
          AnimPlanner.NotifyEnemyBuff(0.55f);
          PushCurrentAnimPose();
      }
  }

  bool ABattleCombatantActor::IsShieldMeshVisible() const
  {
      return ShieldMesh != nullptr && ShieldMesh->IsVisible();
  }
  ```
- Update existing `ABattleCombatantActor` state methods to notify `AnimPlanner` and gate primitive-only transforms on `!bUsingAnimSet`:
  - `ReturnHome(float Duration)`: calls `MoveTo(HomeTransform.GetLocation(), Duration);` and if `bUsingAnimSet`, calls `AnimPlanner.EndStrike(Duration); PushCurrentAnimPose();`.
  - `PlayHitReaction(bool bHeavy)`: if `bUsingAnimSet`, calls `AnimPlanner.NotifyHitReaction(bHeavy); PushCurrentAnimPose();`.
  - `SetDefending(bool bDefending)`: `ShieldMesh->SetVisibility(bDefending && !bUsingAnimSet);` and if `bUsingAnimSet`, calls `AnimPlanner.SetDefending(bDefending); PushCurrentAnimPose();`.
  - `SetAscended(bool bAscended)`: if `bUsingAnimSet`, calls `AnimPlanner.SetAscended(bAscended); PushCurrentAnimPose();`.
  - `PlayDefeat()`: if `bUsingAnimSet`, calls `AnimPlanner.NotifyDefeat(); PushCurrentAnimPose();`.
  - `PlayVictory()`: if `!bDefeated && bUsingAnimSet`, calls `AnimPlanner.NotifyVictory(); PushCurrentAnimPose();`.
  - In `Tick(float DeltaSeconds)`:
    - Compute `const float UndilatedDelta = (GetWorld() != nullptr) ? GetWorld()->GetDeltaSeconds() : DeltaSeconds;` once at the top so `HitStopRemaining` and `AnimPlanner.Tick(UndilatedDelta, HitStopRemaining > 0.0f)` share the exact undilated delta (zero `-Wshadow`!).
    - In `bIsDefending`: only apply `LocalOffset.Z -= 16.0f; LocalScale.Z *= 0.88f;` when `!bUsingAnimSet`.
    - In `bJabbing`: use `const float JabDistance = bUsingAnimSet ? 12.0f : 42.0f; LocalOffset.X += JabDistance * Alpha;`.
    - In `bCelebrating`: only apply `LocalOffset.Z += FMath::Abs(FMath::Sin(VictoryElapsed * 5.0f)) * 22.0f;` when `!bUsingAnimSet`.
    - In `bDefeated`: only apply `LocalRotation.Pitch = -85.0f * Alpha; LocalOffset.Z -= 45.0f * Alpha;` and `SetActorHiddenInGame(true)` when `!bUsingAnimSet`.
    - At the end of `Tick`: if `bUsingAnimSet`, call `AnimPlanner.Tick(UndilatedDelta, HitStopRemaining > 0.0f); PushCurrentAnimPose();`.
  - In `EndPlay`: call `ClearLoadedVisualAssets();` alongside `ClearAllAuraEffects();`.

In `Source/AscendantGame/Public/Battle/BattleDirector.h`:
- Add private `bool bPendingCounterAnimRetaliation = false;` alongside `bFlowBound`.

In `Source/AscendantGame/Private/Battle/BattleDirector.cpp`:
- Include `"BattleEnemyBrain.h"`.
- In `StartBattleInternal`: reset `bPendingCounterAnimRetaliation = false;`.
- In `Tick`: immediately after `Flow.Tick(static_cast<double>(DeltaSeconds), NowSeconds);`, add:
  ```cpp
  if (Flow.GetState() == EBattleFlowState::Striking)
  {
      if (ABattleCombatantActor* StrikerActor = GetCombatantActor(Flow.GetSimulation().GetActiveCombatant()))
      {
          StrikerActor->SyncStrikeAnimation(Flow, NowSeconds);
      }
  }
  ```
- In `HandleFlowEvent`:
  - `EnemyActionChosen`:
    ```cpp
    case EBattleEventType::EnemyActionChosen:
        if (SourceActor && TargetActor)
        {
            const EEnemyAction EnemyAction = static_cast<EEnemyAction>(Event.Index);
            SourceActor->NotifyEnemyAttack(EnemyAction == EEnemyAction::StrongAttack, TargetActor->GetActorLocation());
            if (CameraRig)
            {
                CameraRig->SetShot(EBattleShot::TargetFocus, TargetActor->GetFocusLocation(), SourceActor->GetFocusLocation());
            }
        }
        break;
    ```
  - `EnemyBuffed`: call `SourceActor->NotifyEnemyBuff();` inside `if (SourceActor)`.
  - Split `ChainStrikeBegan` and `AscendedStrikeBegan`:
    ```cpp
    case EBattleEventType::ChainStrikeBegan:
        bPendingCounterAnimRetaliation = false;
        if (SourceActor && TargetActor)
        {
            const FVector StrikePos = FBattleFormation::StrikePosition(SourceActor->GetHomeLocation(), TargetActor->GetHomeLocation());
            const FVector FocusOffset = SourceActor->GetFocusLocation() - SourceActor->GetActorLocation();
            SourceActor->MoveTo(StrikePos, 0.25f);
            if (const FChainStrikeRun* ActiveChain = GetSimulation().GetActiveChainRun())
            {
                SourceActor->NotifyChainStrikeBegan(ActiveChain->GetDefinition());
            }
            if (CameraRig)
            {
                CameraRig->SetShot(EBattleShot::StrikeCloseUp, StrikePos + FocusOffset, TargetActor->GetFocusLocation(), 0.14f);
            }
        }
        break;

    case EBattleEventType::AscendedStrikeBegan:
        bPendingCounterAnimRetaliation = false;
        if (SourceActor && TargetActor)
        {
            const FVector StrikePos = FBattleFormation::StrikePosition(SourceActor->GetHomeLocation(), TargetActor->GetHomeLocation());
            const FVector FocusOffset = SourceActor->GetFocusLocation() - SourceActor->GetActorLocation();
            SourceActor->MoveTo(StrikePos, 0.25f);
            SourceActor->NotifyAscendedStrikeBegan(Event.Amount);
            if (CameraRig)
            {
                CameraRig->SetShot(EBattleShot::StrikeCloseUp, StrikePos + FocusOffset, TargetActor->GetFocusLocation(), 0.14f);
            }
        }
        break;
    ```
  - `BeatJudged`:
    ```cpp
    case EBattleEventType::BeatJudged:
    {
        const double DisplayTime = (Flow.GetState() == EBattleFlowState::Striking)
            ? Flow.GetStrikeElapsed(GetNow())
            : -1.0;
        if (Event.BeatResult == EBeatResult::Perfect || Event.BeatResult == EBeatResult::Good)
        {
            const float HitStop = (Event.BeatResult == EBeatResult::Perfect) ? HitStopPerfect : HitStopGood;
            if (SourceActor)
            {
                SourceActor->PlayStrikeJab();
                SourceActor->ApplyHitStop(HitStop);
                SourceActor->NotifyBeatJudged(Event.Index, Event.BeatResult, DisplayTime);
            }
            if (TargetActor)
            {
                TargetActor->ApplyHitStop(HitStop);
            }
            if (CameraRig)
            {
                CameraRig->AddShake(ShakeLight, 0.16f);
            }
        }
        else
        {
            bPendingCounterAnimRetaliation = Event.bFlag;
            if (SourceActor)
            {
                SourceActor->NotifyBeatJudged(Event.Index, Event.BeatResult, DisplayTime);
            }
        }
        break;
    }
    ```
  - `DialJudged`:
    ```cpp
    case EBattleEventType::DialJudged:
        if (Event.bFlag)
        {
            if (SourceActor)
            {
                SourceActor->PlayStrikeJab();
                SourceActor->ApplyHitStop(HitStopGood);
                SourceActor->NotifyDialJudged(Event.Index, true);
            }
            if (TargetActor)
            {
                TargetActor->ApplyHitStop(HitStopGood);
            }
            if (CameraRig)
            {
                CameraRig->AddShake(ShakeLight, 0.16f);
            }
        }
        else if (SourceActor)
        {
            SourceActor->NotifyDialJudged(Event.Index, false);
        }
        break;
    ```
  - `DamageDealt`: right before `TargetActor->PlayHitReaction(bHeavy);`, check for missed Counter Beat retaliation:
    ```cpp
    if (bPendingCounterAnimRetaliation
        && SourceActor
        && SourceActor->GetSide() == EBattleSide::Enemy)
    {
        bPendingCounterAnimRetaliation = false;
        SourceActor->NotifyCounterRetaliation(TargetActor->GetActorLocation());
    }
    ```
  - `ChainStrikeEnded` / `AscendedStrikeEnded`: reset `bPendingCounterAnimRetaliation = false;`.

- [ ] **Step 4: Build and run tests to verify GREEN**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Battle`
Expected: Build succeeds with 0 warnings; all `Ascendant.Game.Battle.*` specs (including `Ascendant.Game.Battle.AnimWorld` and `Ascendant.Game.Battle.DirectorWorld`) PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Arena/BattleCombatantActor.h \
        Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp \
        Source/AscendantGame/Public/Battle/BattleDirector.h \
        Source/AscendantGame/Private/Battle/BattleDirector.cpp \
        Source/AscendantGame/Private/Tests/BattleAnimWorldTests.cpp
git commit -m "feat(battle): integrate skeletal rigs weapons and beat-synced choreography"
```

---

### Task 5: Procedural `.glb` Rig, Animation & Weapon Synthesizer (`synth_battle_skeletal.py`)

**Files:**
- Create: `Content/Python/synth_battle_skeletal.py`
- Test: `Content/Python/test_synth_battle_skeletal.py`

**Interfaces:**
- Consumes: Python 3 stdlib only (`json`, `math`, `os`, `struct`).
- Produces:
  - `BONE_HIERARCHY` (21 bones: `root`, `pelvis`, `spine_01`, `spine_02`, `neck_01`, `head`, `clavicle_l`, `upperarm_l`, `lowerarm_l`, `hand_l`, `clavicle_r`, `upperarm_r`, `lowerarm_r`, `hand_r`, `weapon_r`, `thigh_l`, `calf_l`, `foot_l`, `thigh_r`, `calf_r`, `foot_r`)
  - `HUMANOID_CUES` (19 cue keys), `BRUTE_CUES` (11 cue keys), `WISP_CUES` (10 cue keys), `IMPACT_NORMALIZED_TIMES` (`dict[str, float]`)
  - `generate_all(output_dir: str) -> dict[str, str]` returning absolute `.glb` paths keyed by `"Humanoid"`, `"Brute"`, `"Wisp"`, `"SM_Weapon_Broadblade"`, `"SM_Weapon_RapierLance"`, `"SM_Weapon_Warhammer"`

- [ ] **Step 1: Write the failing test `Content/Python/test_synth_battle_skeletal.py`**

Create `Content/Python/test_synth_battle_skeletal.py`:

```python
import json
import math
import os
import struct
import sys
import tempfile
import unittest

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import synth_battle_skeletal


def parse_glb(path: str) -> tuple[dict, bytes]:
    with open(path, "rb") as f:
        data = f.read()
    magic, version, total_len = struct.unpack_from("<III", data, 0)
    if magic != 0x46546C67:
        raise AssertionError(f"Bad GLB magic: {hex(magic)}")
    if version != 2:
        raise AssertionError(f"Bad GLB version: {version}")
    if total_len != len(data):
        raise AssertionError(f"GLB length mismatch: header={total_len}, actual={len(data)}")

    json_len, json_type = struct.unpack_from("<II", data, 12)
    if json_type != 0x4E4F534A or (json_len % 4) != 0:
        raise AssertionError("Bad JSON chunk")
    gltf = json.loads(data[20 : 20 + json_len].decode("utf-8").strip())

    bin_offset = 20 + json_len
    bin_len, bin_type = struct.unpack_from("<II", data, bin_offset)
    if bin_type != 0x004E4942 or (bin_len % 4) != 0:
        raise AssertionError("Bad BIN chunk")
    bin_blob = data[bin_offset + 8 : bin_offset + 8 + bin_len]
    return gltf, bin_blob


def read_accessor(gltf: dict, blob: bytes, accessor_idx: int) -> list:
    acc = gltf["accessors"][accessor_idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    count = acc["count"]
    comp_map = {5121: "B", 5123: "H", 5125: "I", 5126: "f"}
    type_counts = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
    fmt_char = comp_map[acc["componentType"]]
    num_comps = type_counts[acc["type"]]
    elem_fmt = f"<{num_comps}{fmt_char}"
    stride = struct.calcsize(elem_fmt)
    out = []
    for i in range(count):
        vals = struct.unpack_from(elem_fmt, blob, offset + i * stride)
        out.append(vals[0] if num_comps == 1 else vals)
    return out


class TestSynthBattleSkeletal(unittest.TestCase):
    def test_generates_valid_rigs_animations_and_weapons(self) -> None:
        with tempfile.TemporaryDirectory() as tmpdir:
            paths = synth_battle_skeletal.generate_all(tmpdir)
            expected_keys = {
                "Humanoid",
                "Brute",
                "Wisp",
                "SM_Weapon_Broadblade",
                "SM_Weapon_RapierLance",
                "SM_Weapon_Warhammer",
            }
            self.assertEqual(set(paths.keys()), expected_keys)
            for key, path in paths.items():
                self.assertTrue(os.path.isfile(path), f"Missing {key}: {path}")
                self.assertGreater(os.path.getsize(path), 512, f"Too small {key}")

            expected_anim_counts = {
                "Humanoid": len(synth_battle_skeletal.HUMANOID_CUES),
                "Brute": len(synth_battle_skeletal.BRUTE_CUES),
                "Wisp": len(synth_battle_skeletal.WISP_CUES),
            }
            self.assertEqual(expected_anim_counts["Humanoid"], 19)
            self.assertEqual(expected_anim_counts["Brute"], 11)
            self.assertEqual(expected_anim_counts["Wisp"], 10)

            for archetype, expected_clips in expected_anim_counts.items():
                gltf, blob = parse_glb(paths[archetype])
                self.assertEqual(len(gltf["skins"]), 1)
                joints = gltf["skins"][0]["joints"]
                self.assertEqual(len(joints), 21, f"{archetype} must have 21 joints")
                joint_names = [gltf["nodes"][j]["name"] for j in joints]
                self.assertEqual(joint_names, [b[0] for b in synth_battle_skeletal.BONE_HIERARCHY])

                # Verify weapon_r is a child of hand_r
                hand_r_node = joints[joint_names.index("hand_r")]
                weapon_r_node = joints[joint_names.index("weapon_r")]
                self.assertIn(weapon_r_node, gltf["nodes"][hand_r_node].get("children", []))

                # Verify inverseBindMatrices count & valid 4x4 translation matrices
                ibms = read_accessor(gltf, blob, gltf["skins"][0]["inverseBindMatrices"])
                self.assertEqual(len(ibms), 21)
                for mat in ibms:
                    self.assertAlmostEqual(mat[0], 1.0, places=5)
                    self.assertAlmostEqual(mat[5], 1.0, places=5)
                    self.assertAlmostEqual(mat[10], 1.0, places=5)
                    self.assertAlmostEqual(mat[15], 1.0, places=5)

                # Verify normalized vertex weights, valid indices, and outward CCW normals
                prim = gltf["meshes"][0]["primitives"][0]
                positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
                normals = read_accessor(gltf, blob, prim["attributes"]["NORMAL"])
                weights = read_accessor(gltf, blob, prim["attributes"]["WEIGHTS_0"])
                indices = read_accessor(gltf, blob, prim["indices"])
                self.assertGreater(len(positions), 100)
                self.assertEqual(len(indices) % 3, 0)
                for w in weights:
                    self.assertAlmostEqual(sum(w), 1.0, places=4)
                for t in range(0, len(indices), 3):
                    p0, p1, p2 = positions[indices[t]], positions[indices[t + 1]], positions[indices[t + 2]]
                    e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                    e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                    cx = e1[1] * e2[2] - e1[2] * e2[1]
                    cy = e1[2] * e2[0] - e1[0] * e2[2]
                    cz = e1[0] * e2[1] - e1[1] * e2[0]
                    n = normals[indices[t]]
                    self.assertGreater(cx * n[0] + cy * n[1] + cz * n[2], 0.0, f"{archetype} triangle {t // 3} inverted")

                # Verify animation clips and unit quaternions
                anims = gltf["animations"]
                self.assertEqual(len(anims), expected_clips)
                anim_names = [a["name"] for a in anims]
                self.assertEqual(len(set(anim_names)), expected_clips)
                for anim in anims:
                    self.assertTrue(anim["name"].startswith("Anim_"))
                    for ch in anim["channels"]:
                        sampler = anim["samplers"][ch["sampler"]]
                        times = read_accessor(gltf, blob, sampler["input"])
                        self.assertGreaterEqual(len(times), 2)
                        self.assertGreater(times[-1], 0.1)
                        if ch["target"]["path"] == "rotation":
                            quats = read_accessor(gltf, blob, sampler["output"])
                            for q in quats:
                                mag = math.sqrt(q[0] ** 2 + q[1] ** 2 + q[2] ** 2 + q[3] ** 2)
                                self.assertAlmostEqual(mag, 1.0, places=4)

            # Verify static weapon meshes have outward CCW winding and non-degenerate bounds
            for weapon_key in ("SM_Weapon_Broadblade", "SM_Weapon_RapierLance", "SM_Weapon_Warhammer"):
                gltf, blob = parse_glb(paths[weapon_key])
                self.assertNotIn("skins", gltf)
                prim = gltf["meshes"][0]["primitives"][0]
                positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
                normals = read_accessor(gltf, blob, prim["attributes"]["NORMAL"])
                indices = read_accessor(gltf, blob, prim["indices"])
                self.assertGreater(len(positions), 24)
                ys = [p[1] for p in positions]
                self.assertGreater(max(ys) - min(ys), 0.7, f"{weapon_key} blade/haft length too short")
                for t in range(0, len(indices), 3):
                    p0, p1, p2 = positions[indices[t]], positions[indices[t + 1]], positions[indices[t + 2]]
                    e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                    e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                    cx = e1[1] * e2[2] - e1[2] * e2[1]
                    cy = e1[2] * e2[0] - e1[0] * e2[2]
                    cz = e1[0] * e2[1] - e1[1] * e2[0]
                    n = normals[indices[t]]
                    self.assertGreater(cx * n[0] + cy * n[1] + cz * n[2], 0.0, f"{weapon_key} triangle {t // 3} inverted")


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run Python unit test to verify RED**

Run: `python3 -m unittest Content/Python/test_synth_battle_skeletal.py -v`
Expected: FAIL with `ModuleNotFoundError: No module named 'synth_battle_skeletal'`.

- [ ] **Step 3: Implement `Content/Python/synth_battle_skeletal.py`**

Create `Content/Python/synth_battle_skeletal.py`:

```python
"""Deterministic pure-Python binary glTF 2.0 (.glb) generator for Ascendant starter rigs, clips, and weapons.

Coordinate convention verified against UE 5.8 Interchange GLTFCore ConversionUtilities.h:
  UE mesh space (cm): +X = character left, -X = character right, +Y = character forward (Actor +X after -90 deg Yaw), +Z = up
  ConvertVec3(gltf) = (gltf.x, gltf.z, gltf.y) * 100
  => ue_cm_to_gltf_m(ux, uy, uz) = (ux / 100.0, uz / 100.0, uy / 100.0)
  ConvertQuat(gltf) = (-gltf.x, -gltf.z, -gltf.y, gltf.w)
  => ue_quat_to_gltf(qx, qy, qz, qw) = (-qx, -qz, -qy, qw)
"""

from __future__ import annotations

import json
import math
import os
import struct
from typing import Callable

BONE_HIERARCHY: list[tuple[str, str | None]] = [
    ("root", None),
    ("pelvis", "root"),
    ("spine_01", "pelvis"),
    ("spine_02", "spine_01"),
    ("neck_01", "spine_02"),
    ("head", "neck_01"),
    ("clavicle_l", "spine_02"),
    ("upperarm_l", "clavicle_l"),
    ("lowerarm_l", "upperarm_l"),
    ("hand_l", "lowerarm_l"),
    ("clavicle_r", "spine_02"),
    ("upperarm_r", "clavicle_r"),
    ("lowerarm_r", "upperarm_r"),
    ("hand_r", "lowerarm_r"),
    ("weapon_r", "hand_r"),
    ("thigh_l", "pelvis"),
    ("calf_l", "thigh_l"),
    ("foot_l", "calf_l"),
    ("thigh_r", "pelvis"),
    ("calf_r", "thigh_r"),
    ("foot_r", "calf_r"),
]

BONE_INDEX: dict[str, int] = {name: idx for idx, (name, _) in enumerate(BONE_HIERARCHY)}

HUMANOID_CUES: list[str] = [
    "Idle",
    "AscendedIdle",
    "RunForward",
    "ReturnHome",
    "SlashA",
    "SlashB",
    "StrikeFinisher",
    "DialSlash",
    "WhiffRecoil",
    "EnemyAttack",
    "EnemyHeavyAttack",
    "CounterAttack",
    "EnemyBuff",
    "HitLight",
    "HitHeavy",
    "DefendLoop",
    "AscendTransform",
    "VictoryLoop",
    "DefeatCollapse",
]

BRUTE_CUES: list[str] = [
    "Idle",
    "RunForward",
    "ReturnHome",
    "EnemyAttack",
    "EnemyHeavyAttack",
    "CounterAttack",
    "EnemyBuff",
    "HitLight",
    "HitHeavy",
    "DefeatCollapse",
    "VictoryLoop",
]

WISP_CUES: list[str] = [
    "Idle",
    "RunForward",
    "ReturnHome",
    "EnemyAttack",
    "CounterAttack",
    "EnemyBuff",
    "HitLight",
    "HitHeavy",
    "DefeatCollapse",
    "VictoryLoop",
]

IMPACT_NORMALIZED_TIMES: dict[str, float] = {
    "SlashA": 0.45,
    "SlashB": 0.45,
    "StrikeFinisher": 0.48,
    "DialSlash": 0.45,
    "EnemyAttack": 0.45,
    "EnemyHeavyAttack": 0.48,
    "CounterAttack": 0.45,
}


def ue_cm_to_gltf_m(p: tuple[float, float, float]) -> tuple[float, float, float]:
    return (p[0] / 100.0, p[2] / 100.0, p[1] / 100.0)


def ue_dir_to_gltf(d: tuple[float, float, float]) -> tuple[float, float, float]:
    gx, gy, gz = d[0], d[2], d[1]
    mag = math.sqrt(gx * gx + gy * gy + gz * gz)
    if mag < 1e-8:
        return (0.0, 1.0, 0.0)
    return (gx / mag, gy / mag, gz / mag)


def quat_mul(a: tuple[float, float, float, float], b: tuple[float, float, float, float]) -> tuple[float, float, float, float]:
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (
        aw * bx + ax * bw + ay * bz - az * by,
        aw * by - ax * bz + ay * bw + az * bx,
        aw * bz + ax * by - ay * bx + az * bw,
        aw * bw - ax * bx - ay * by - az * bz,
    )


def euler_deg_ue_to_gltf_quat(rx: float, ry: float, rz: float) -> tuple[float, float, float, float]:
    """Converts UE mesh-space Euler rotations (degrees around +X left, +Y forward, +Z up) to glTF quaternion."""
    hx, hy, hz = math.radians(rx) * 0.5, math.radians(ry) * 0.5, math.radians(rz) * 0.5
    qx = (math.sin(hx), 0.0, 0.0, math.cos(hx))
    qy = (0.0, math.sin(hy), 0.0, math.cos(hy))
    qz = (0.0, 0.0, math.sin(hz), math.cos(hz))
    # Apply Z then Y then X in UE space
    ux, uy, uz, uw = quat_mul(qz, quat_mul(qy, qx))
    gx, gy, gz, gw = -ux, -uz, -uy, uw
    mag = math.sqrt(gx * gx + gy * gy + gz * gz + gw * gw)
    if mag < 1e-8:
        return (0.0, 0.0, 0.0, 1.0)
    return (gx / mag, gy / mag, gz / mag, gw / mag)


class MeshBuilder:
    """Builds outward-CCW triangulated geometry in glTF right-handed space with optional bone skinning."""

    def __init__(self, skinned: bool) -> None:
        self.skinned = skinned
        self.positions: list[tuple[float, float, float]] = []
        self.normals: list[tuple[float, float, float]] = []
        self.uvs: list[tuple[float, float]] = []
        self.joints: list[tuple[int, int, int, int]] = []
        self.weights: list[tuple[float, float, float, float]] = []
        self.indices: list[int] = []

    def add_face_ue(
        self,
        verts_ue: list[tuple[float, float, float]],
        outward_dir_ue: tuple[float, float, float],
        bone_idx: int = 0,
        secondary_bone: int = 0,
        secondary_weight: float = 0.0,
    ) -> None:
        pts = [ue_cm_to_gltf_m(v) for v in verts_ue]
        norm = ue_dir_to_gltf(outward_dir_ue)
        w1 = max(0.0, min(1.0, secondary_weight))
        w0 = 1.0 - w1
        base = len(self.positions)
        for k, pt in enumerate(pts):
            self.positions.append(pt)
            self.normals.append(norm)
            self.uvs.append((0.0 if k in (0, 3) else 1.0, 0.0 if k in (0, 1) else 1.0))
            if self.skinned:
                self.joints.append((bone_idx, secondary_bone, 0, 0))
                self.weights.append((w0, w1, 0.0, 0.0))

        tris = [(0, 1, 2)] if len(pts) == 3 else [(0, 1, 2), (0, 2, 3)]
        for a, b, c in tris:
            p0, p1, p2 = pts[a], pts[b], pts[c]
            e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
            e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
            cx = e1[1] * e2[2] - e1[2] * e2[1]
            cy = e1[2] * e2[0] - e1[0] * e2[2]
            cz = e1[0] * e2[1] - e1[1] * e2[0]
            if cx * norm[0] + cy * norm[1] + cz * norm[2] < 0.0:
                b, c = c, b
            self.indices.extend([base + a, base + b, base + c])

    def add_tapered_box_ue(
        self,
        center_bottom_ue: tuple[float, float, float],
        height_z: float,
        bot_hx: float,
        bot_hy: float,
        top_hx: float,
        top_hy: float,
        bone_idx: int = 0,
        top_bone_idx: int | None = None,
    ) -> None:
        cx, cy, cz = center_bottom_ue
        z0, z1 = cz, cz + height_z
        b0 = (cx - bot_hx, cy - bot_hy, z0)
        b1 = (cx + bot_hx, cy - bot_hy, z0)
        b2 = (cx + bot_hx, cy + bot_hy, z0)
        b3 = (cx - bot_hx, cy + bot_hy, z0)
        t0 = (cx - top_hx, cy - top_hy, z1)
        t1 = (cx + top_hx, cy - top_hy, z1)
        t2 = (cx + top_hx, cy + top_hy, z1)
        t3 = (cx - top_hx, cy + top_hy, z1)
        sec = bone_idx if top_bone_idx is None else top_bone_idx
        sec_w = 0.0 if top_bone_idx is None else 0.25

        self.add_face_ue([b0, b1, b2, b3], (0.0, 0.0, -1.0), bone_idx)
        self.add_face_ue([t0, t3, t2, t1], (0.0, 0.0, 1.0), sec)
        self.add_face_ue([b3, b2, t2, t3], (0.0, 1.0, 0.0), bone_idx, sec, sec_w)
        self.add_face_ue([b1, b0, t0, t1], (0.0, -1.0, 0.0), bone_idx, sec, sec_w)
        self.add_face_ue([b2, b1, t1, t2], (1.0, 0.0, 0.0), bone_idx, sec, sec_w)
        self.add_face_ue([b0, b3, t3, t0], (-1.0, 0.0, 0.0), bone_idx, sec, sec_w)

    def add_octahedron_ue(
        self,
        center_ue: tuple[float, float, float],
        rx: float,
        ry: float,
        rz: float,
        bone_idx: int = 0,
    ) -> None:
        cx, cy, cz = center_ue
        top = (cx, cy, cz + rz)
        bot = (cx, cy, cz - rz)
        ring = [
            (cx + rx, cy, cz),
            (cx, cy + ry, cz),
            (cx - rx, cy, cz),
            (cx, cy - ry, cz),
        ]
        for i in range(4):
            a = ring[i]
            b = ring[(i + 1) % 4]
            out_up = ((a[0] + b[0]) * 0.5 - cx, (a[1] + b[1]) * 0.5 - cy, rz * 0.5)
            out_dn = ((a[0] + b[0]) * 0.5 - cx, (a[1] + b[1]) * 0.5 - cy, -rz * 0.5)
            self.add_face_ue([a, b, top], out_up, bone_idx)
            self.add_face_ue([b, a, bot], out_dn, bone_idx)

    def add_limb_ue(
        self,
        p0_ue: tuple[float, float, float],
        p1_ue: tuple[float, float, float],
        r0: float,
        r1: float,
        bone_idx: int,
    ) -> None:
        dx, dy, dz = p1_ue[0] - p0_ue[0], p1_ue[1] - p0_ue[1], p1_ue[2] - p0_ue[2]
        length = math.sqrt(dx * dx + dy * dy + dz * dz)
        if length < 1e-4:
            return
        ax, ay, az = dx / length, dy / length, dz / length
        ref = (0.0, 1.0, 0.0) if abs(ay) < 0.9 else (1.0, 0.0, 0.0)
        # u = normalize(cross(axis, ref)), v = cross(axis, u)
        ux = ay * ref[2] - az * ref[1]
        uy = az * ref[0] - ax * ref[2]
        uz = ax * ref[1] - ay * ref[0]
        um = math.sqrt(ux * ux + uy * uy + uz * uz)
        ux, uy, uz = ux / um, uy / um, uz / um
        vx = ay * uz - az * uy
        vy = az * ux - ax * uz
        vz = ax * uy - ay * ux

        sides = 6
        ring0: list[tuple[float, float, float]] = []
        ring1: list[tuple[float, float, float]] = []
        dirs: list[tuple[float, float, float]] = []
        for s in range(sides):
            ang = 2.0 * math.pi * s / sides
            ca, sa = math.cos(ang), math.sin(ang)
            nx = ca * ux + sa * vx
            ny = ca * uy + sa * vy
            nz = ca * uz + sa * vz
            dirs.append((nx, ny, nz))
            ring0.append((p0_ue[0] + nx * r0, p0_ue[1] + ny * r0, p0_ue[2] + nz * r0))
            ring1.append((p1_ue[0] + nx * r1, p1_ue[1] + ny * r1, p1_ue[2] + nz * r1))

        for s in range(sides):
            sn = (s + 1) % sides
            out = (
                dirs[s][0] + dirs[sn][0],
                dirs[s][1] + dirs[sn][1],
                dirs[s][2] + dirs[sn][2],
            )
            self.add_face_ue([ring0[s], ring0[sn], ring1[sn], ring1[s]], out, bone_idx)
        for s in range(1, sides - 1):
            self.add_face_ue([ring0[0], ring0[s + 1], ring0[s]], (-ax, -ay, -az), bone_idx)
            self.add_face_ue([ring1[0], ring1[s], ring1[s + 1]], (ax, ay, az), bone_idx)


def build_humanoid_skeleton_ue() -> dict[str, tuple[float, float, float]]:
    return {
        "root": (0.0, 0.0, 0.0),
        "pelvis": (0.0, 0.0, 96.0),
        "spine_01": (0.0, 0.0, 112.0),
        "spine_02": (0.0, 0.0, 134.0),
        "neck_01": (0.0, 0.0, 152.0),
        "head": (0.0, 0.0, 162.0),
        "clavicle_l": (12.0, 0.0, 146.0),
        "upperarm_l": (24.0, 0.0, 144.0),
        "lowerarm_l": (28.0, 4.0, 114.0),
        "hand_l": (28.0, 10.0, 88.0),
        "clavicle_r": (-12.0, 0.0, 146.0),
        "upperarm_r": (-24.0, 0.0, 144.0),
        "lowerarm_r": (-28.0, 4.0, 114.0),
        "hand_r": (-28.0, 10.0, 88.0),
        "weapon_r": (-28.0, 16.0, 88.0),
        "thigh_l": (11.0, 0.0, 92.0),
        "calf_l": (12.0, 2.0, 48.0),
        "foot_l": (12.0, 4.0, 8.0),
        "thigh_r": (-11.0, 0.0, 92.0),
        "calf_r": (-12.0, 2.0, 48.0),
        "foot_r": (-12.0, 4.0, 8.0),
    }


def build_brute_skeleton_ue() -> dict[str, tuple[float, float, float]]:
    return {
        "root": (0.0, 0.0, 0.0),
        "pelvis": (0.0, 0.0, 92.0),
        "spine_01": (0.0, 2.0, 114.0),
        "spine_02": (0.0, 6.0, 144.0),
        "neck_01": (0.0, 12.0, 164.0),
        "head": (0.0, 16.0, 174.0),
        "clavicle_l": (20.0, 4.0, 156.0),
        "upperarm_l": (40.0, 4.0, 152.0),
        "lowerarm_l": (46.0, 10.0, 114.0),
        "hand_l": (46.0, 18.0, 78.0),
        "clavicle_r": (-20.0, 4.0, 156.0),
        "upperarm_r": (-40.0, 4.0, 152.0),
        "lowerarm_r": (-46.0, 10.0, 114.0),
        "hand_r": (-46.0, 18.0, 78.0),
        "weapon_r": (-46.0, 24.0, 78.0),
        "thigh_l": (18.0, 0.0, 88.0),
        "calf_l": (20.0, 2.0, 46.0),
        "foot_l": (20.0, 6.0, 10.0),
        "thigh_r": (-18.0, 0.0, 88.0),
        "calf_r": (-20.0, 2.0, 46.0),
        "foot_r": (-20.0, 6.0, 10.0),
    }


def build_wisp_skeleton_ue() -> dict[str, tuple[float, float, float]]:
    return {
        "root": (0.0, 0.0, 0.0),
        "pelvis": (0.0, 0.0, 118.0),
        "spine_01": (0.0, 0.0, 128.0),
        "spine_02": (0.0, 0.0, 140.0),
        "neck_01": (0.0, 0.0, 154.0),
        "head": (0.0, 0.0, 164.0),
        "clavicle_l": (16.0, -4.0, 140.0),
        "upperarm_l": (32.0, -8.0, 146.0),
        "lowerarm_l": (48.0, -10.0, 156.0),
        "hand_l": (60.0, -8.0, 162.0),
        "clavicle_r": (-16.0, -4.0, 140.0),
        "upperarm_r": (-32.0, -8.0, 146.0),
        "lowerarm_r": (-48.0, -10.0, 156.0),
        "hand_r": (-60.0, -8.0, 162.0),
        "weapon_r": (-60.0, -4.0, 162.0),
        "thigh_l": (12.0, 0.0, 102.0),
        "calf_l": (10.0, 0.0, 74.0),
        "foot_l": (6.0, 0.0, 48.0),
        "thigh_r": (-12.0, 0.0, 102.0),
        "calf_r": (-10.0, 0.0, 74.0),
        "foot_r": (-6.0, 0.0, 48.0),
    }


def build_humanoid_mesh(bones: dict[str, tuple[float, float, float]]) -> MeshBuilder:
    mb = MeshBuilder(skinned=True)
    mb.add_tapered_box_ue((0.0, 0.0, 88.0), 22.0, 14.0, 10.0, 13.0, 10.0, BONE_INDEX["pelvis"], BONE_INDEX["spine_01"])
    mb.add_tapered_box_ue((0.0, 0.0, 108.0), 24.0, 13.0, 10.0, 16.0, 12.0, BONE_INDEX["spine_01"], BONE_INDEX["spine_02"])
    mb.add_tapered_box_ue((0.0, 0.0, 130.0), 22.0, 16.0, 12.0, 19.0, 13.0, BONE_INDEX["spine_02"])
    mb.add_tapered_box_ue((0.0, 0.0, 150.0), 10.0, 6.0, 6.0, 5.5, 5.5, BONE_INDEX["neck_01"])
    mb.add_tapered_box_ue((0.0, 1.0, 158.0), 22.0, 9.0, 10.0, 8.0, 9.5, BONE_INDEX["head"])
    # Helmet crest
    mb.add_tapered_box_ue((0.0, 0.0, 178.0), 8.0, 2.5, 11.0, 1.5, 8.0, BONE_INDEX["head"])

    # Pauldrons & arms
    for side in ("l", "r"):
        sign = 1.0 if side == "l" else -1.0
        mb.add_tapered_box_ue((sign * 22.0, 0.0, 138.0), 14.0, 9.0, 11.0, 7.0, 9.0, BONE_INDEX[f"clavicle_{side}"])
        mb.add_limb_ue(bones[f"upperarm_{side}"], bones[f"lowerarm_{side}"], 6.5, 5.5, BONE_INDEX[f"upperarm_{side}"])
        mb.add_limb_ue(bones[f"lowerarm_{side}"], bones[f"hand_{side}"], 5.5, 4.5, BONE_INDEX[f"lowerarm_{side}"])
        mb.add_tapered_box_ue(
            (bones[f"hand_{side}"][0], bones[f"hand_{side}"][1], bones[f"hand_{side}"][2] - 6.0),
            9.0, 4.0, 4.5, 4.5, 5.0, BONE_INDEX[f"hand_{side}"],
        )
        # Legs & boots
        mb.add_limb_ue(bones[f"thigh_{side}"], bones[f"calf_{side}"], 8.5, 6.5, BONE_INDEX[f"thigh_{side}"])
        mb.add_limb_ue(bones[f"calf_{side}"], bones[f"foot_{side}"], 6.5, 5.0, BONE_INDEX[f"calf_{side}"])
        mb.add_tapered_box_ue((bones[f"foot_{side}"][0], bones[f"foot_{side}"][1] + 5.0, 0.0), 10.0, 5.5, 11.0, 5.0, 8.0, BONE_INDEX[f"foot_{side}"])
    return mb


def build_brute_mesh(bones: dict[str, tuple[float, float, float]]) -> MeshBuilder:
    mb = MeshBuilder(skinned=True)
    mb.add_tapered_box_ue((0.0, 0.0, 82.0), 28.0, 24.0, 18.0, 22.0, 18.0, BONE_INDEX["pelvis"], BONE_INDEX["spine_01"])
    mb.add_tapered_box_ue((0.0, 2.0, 108.0), 32.0, 23.0, 18.0, 32.0, 24.0, BONE_INDEX["spine_01"], BONE_INDEX["spine_02"])
    mb.add_tapered_box_ue((0.0, 6.0, 136.0), 30.0, 32.0, 24.0, 36.0, 26.0, BONE_INDEX["spine_02"])
    mb.add_tapered_box_ue((0.0, 14.0, 162.0), 24.0, 13.0, 14.0, 11.0, 12.0, BONE_INDEX["head"])

    for side in ("l", "r"):
        sign = 1.0 if side == "l" else -1.0
        mb.add_tapered_box_ue((sign * 36.0, 4.0, 142.0), 22.0, 16.0, 18.0, 12.0, 14.0, BONE_INDEX[f"clavicle_{side}"])
        mb.add_limb_ue(bones[f"upperarm_{side}"], bones[f"lowerarm_{side}"], 12.0, 10.0, BONE_INDEX[f"upperarm_{side}"])
        mb.add_limb_ue(bones[f"lowerarm_{side}"], bones[f"hand_{side}"], 11.0, 12.0, BONE_INDEX[f"lowerarm_{side}"])
        mb.add_tapered_box_ue(
            (bones[f"hand_{side}"][0], bones[f"hand_{side}"][1], bones[f"hand_{side}"][2] - 12.0),
            16.0, 10.0, 10.0, 11.0, 11.0, BONE_INDEX[f"hand_{side}"],
        )
        mb.add_limb_ue(bones[f"thigh_{side}"], bones[f"calf_{side}"], 13.0, 10.5, BONE_INDEX[f"thigh_{side}"])
        mb.add_limb_ue(bones[f"calf_{side}"], bones[f"foot_{side}"], 11.0, 9.5, BONE_INDEX[f"calf_{side}"])
        mb.add_tapered_box_ue((bones[f"foot_{side}"][0], bones[f"foot_{side}"][1] + 6.0, 0.0), 14.0, 10.0, 16.0, 9.0, 13.0, BONE_INDEX[f"foot_{side}"])
    return mb


def build_wisp_mesh(bones: dict[str, tuple[float, float, float]]) -> MeshBuilder:
    mb = MeshBuilder(skinned=True)
    # Central crystalline core & crown
    mb.add_octahedron_ue((0.0, 0.0, 126.0), 20.0, 20.0, 26.0, BONE_INDEX["spine_01"])
    mb.add_octahedron_ue((0.0, 0.0, 164.0), 12.0, 12.0, 16.0, BONE_INDEX["head"])
    # Articulated wing shards & floating tail spikes
    for side in ("l", "r"):
        sign = 1.0 if side == "l" else -1.0
        mb.add_octahedron_ue(bones[f"upperarm_{side}"], 14.0, 7.0, 20.0, BONE_INDEX[f"upperarm_{side}"])
        mb.add_octahedron_ue(bones[f"lowerarm_{side}"], 12.0, 6.0, 24.0, BONE_INDEX[f"lowerarm_{side}"])
        mb.add_octahedron_ue((bones[f"hand_{side}"][0] + sign * 4.0, bones[f"hand_{side}"][1], bones[f"hand_{side}"][2]), 8.0, 5.0, 16.0, BONE_INDEX[f"hand_{side}"])
        mb.add_limb_ue(bones[f"thigh_{side}"], bones[f"calf_{side}"], 6.5, 4.5, BONE_INDEX[f"thigh_{side}"])
        mb.add_limb_ue(bones[f"calf_{side}"], bones[f"foot_{side}"], 4.5, 1.5, BONE_INDEX[f"calf_{side}"])
    return mb


def build_weapon_broadblade() -> MeshBuilder:
    mb = MeshBuilder(skinned=False)
    # Grip (z=-14..+6), pommel, crossguard, beveled broad blade extending along +Z (upward from hand grip)
    mb.add_tapered_box_ue((0.0, 0.0, -20.0), 6.0, 4.0, 4.0, 3.0, 3.0)
    mb.add_tapered_box_ue((0.0, 0.0, -14.0), 20.0, 2.2, 2.6, 2.2, 2.6)
    mb.add_tapered_box_ue((0.0, 0.0, 6.0), 5.0, 14.0, 4.0, 12.0, 3.5)
    mb.add_tapered_box_ue((0.0, 0.0, 11.0), 76.0, 5.5, 1.8, 4.2, 1.4)
    mb.add_tapered_box_ue((0.0, 0.0, 87.0), 18.0, 4.2, 1.4, 0.4, 0.4)
    return mb


def build_weapon_rapier_lance() -> MeshBuilder:
    mb = MeshBuilder(skinned=False)
    mb.add_tapered_box_ue((0.0, 0.0, -16.0), 5.0, 3.2, 3.2, 2.4, 2.4)
    mb.add_tapered_box_ue((0.0, 0.0, -11.0), 17.0, 1.8, 2.0, 1.8, 2.0)
    mb.add_octahedron_ue((0.0, 0.0, 9.0), 7.5, 7.5, 5.5)
    mb.add_tapered_box_ue((0.0, 0.0, 12.0), 92.0, 2.4, 2.4, 1.0, 1.0)
    mb.add_tapered_box_ue((0.0, 0.0, 104.0), 16.0, 1.0, 1.0, 0.25, 0.25)
    return mb


def build_weapon_warhammer() -> MeshBuilder:
    mb = MeshBuilder(skinned=False)
    mb.add_tapered_box_ue((0.0, 0.0, -24.0), 96.0, 2.6, 2.6, 2.8, 2.8)
    # Heavy twin-faced maul head aligned along +Y (forward strike face)
    mb.add_tapered_box_ue((0.0, 0.0, 66.0), 22.0, 9.5, 22.0, 9.0, 20.0)
    mb.add_tapered_box_ue((0.0, 0.0, 88.0), 14.0, 4.0, 4.0, 0.5, 0.5)
    return mb


def _pose_value(
    keys: list[tuple[float, tuple[float, float, float]]],
    u: float,
) -> tuple[float, float, float]:
    if u <= keys[0][0]:
        return keys[0][1]
    if u >= keys[-1][0]:
        return keys[-1][1]
    for i in range(len(keys) - 1):
        t0, v0 = keys[i]
        t1, v1 = keys[i + 1]
        if t0 <= u <= t1:
            span = max(1e-6, t1 - t0)
            a = (u - t0) / span
            # Smoothstep for expressive anticipation and follow-through
            s = a * a * (3.0 - 2.0 * a)
            return (
                v0[0] + (v1[0] - v0[0]) * s,
                v0[1] + (v1[1] - v0[1]) * s,
                v0[2] + (v1[2] - v0[2]) * s,
            )
    return keys[-1][1]


def build_clip_tracks(
    cue: str,
    archetype: str,
    rest_pelvis_z_cm: float,
) -> tuple[float, dict[str, list[tuple[float, tuple[float, float, float]]]], list[tuple[float, tuple[float, float, float]]] | None]:
    """Returns (duration_seconds, bone_euler_deg_keys, optional_pelvis_translation_offset_cm_keys)."""
    wisp_scale = 0.6 if archetype == "Wisp" else 1.0
    pelvis_offset: list[tuple[float, tuple[float, float, float]]] | None = None

    if cue == "Idle":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.5, (0.0, 0.0, 3.5 if archetype == "Wisp" else -1.8)), (1.0, (0.0, 0.0, 0.0))]
        return 1.4, {
            "spine_01": [(0.0, (3.0, 0.0, -4.0)), (0.5, (6.0, 0.0, -2.0)), (1.0, (3.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (-22.0, -14.0, 8.0)), (0.5, (-18.0, -12.0, 10.0)), (1.0, (-22.0, -14.0, 8.0))],
            "lowerarm_r": [(0.0, (-42.0, 0.0, 10.0)), (0.5, (-38.0, 0.0, 10.0)), (1.0, (-42.0, 0.0, 10.0))],
            "upperarm_l": [(0.0, (-14.0, 16.0, -8.0)), (0.5, (-10.0, 14.0, -6.0)), (1.0, (-14.0, 16.0, -8.0))],
            "lowerarm_l": [(0.0, (-26.0, 0.0, -6.0)), (0.5, (-22.0, 0.0, -6.0)), (1.0, (-26.0, 0.0, -6.0))],
            "thigh_l": [(0.0, (-8.0 * wisp_scale, 0.0, 0.0)), (0.5, (-10.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (14.0 * wisp_scale, 0.0, 0.0)), (0.5, (18.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (6.0 * wisp_scale, 0.0, 0.0)), (0.5, (8.0 * wisp_scale, 0.0, 0.0)), (1.0, (6.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (10.0 * wisp_scale, 0.0, 0.0)), (0.5, (14.0 * wisp_scale, 0.0, 0.0)), (1.0, (10.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "AscendedIdle":
        pelvis_offset = [(0.0, (0.0, 0.0, 8.0)), (0.5, (0.0, 0.0, 14.0)), (1.0, (0.0, 0.0, 8.0))]
        return 1.2, {
            "spine_02": [(0.0, (-8.0, 0.0, 0.0)), (0.5, (-12.0, 0.0, 0.0)), (1.0, (-8.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (-28.0, -34.0, 14.0)), (0.5, (-34.0, -38.0, 16.0)), (1.0, (-28.0, -34.0, 14.0))],
            "lowerarm_r": [(0.0, (-34.0, 0.0, 14.0)), (0.5, (-30.0, 0.0, 16.0)), (1.0, (-34.0, 0.0, 14.0))],
            "upperarm_l": [(0.0, (-20.0, 36.0, -12.0)), (0.5, (-26.0, 42.0, -14.0)), (1.0, (-20.0, 36.0, -12.0))],
            "thigh_l": [(0.0, (12.0, 0.0, 0.0)), (0.5, (16.0, 0.0, 0.0)), (1.0, (12.0, 0.0, 0.0))],
            "thigh_r": [(0.0, (18.0, 0.0, 0.0)), (0.5, (22.0, 0.0, 0.0)), (1.0, (18.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "RunForward":
        pelvis_offset = [(0.0, (0.0, 0.0, -4.0)), (0.25, (0.0, 0.0, 2.0)), (0.5, (0.0, 0.0, -4.0)), (0.75, (0.0, 0.0, 2.0)), (1.0, (0.0, 0.0, -4.0))]
        return 0.50, {
            "spine_01": [(0.0, (22.0, 0.0, 8.0)), (0.5, (22.0, 0.0, -8.0)), (1.0, (22.0, 0.0, 8.0))],
            "upperarm_r": [(0.0, (24.0, -12.0, 0.0)), (0.5, (-46.0, -10.0, 0.0)), (1.0, (24.0, -12.0, 0.0))],
            "lowerarm_r": [(0.0, (-48.0, 0.0, 0.0)), (0.5, (-58.0, 0.0, 0.0)), (1.0, (-48.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (-46.0, 10.0, 0.0)), (0.5, (24.0, 12.0, 0.0)), (1.0, (-46.0, 10.0, 0.0))],
            "lowerarm_l": [(0.0, (-58.0, 0.0, 0.0)), (0.5, (-48.0, 0.0, 0.0)), (1.0, (-58.0, 0.0, 0.0))],
            "thigh_l": [(0.0, (-44.0 * wisp_scale, 0.0, 0.0)), (0.5, (38.0 * wisp_scale, 0.0, 0.0)), (1.0, (-44.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (24.0 * wisp_scale, 0.0, 0.0)), (0.5, (64.0 * wisp_scale, 0.0, 0.0)), (1.0, (24.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (38.0 * wisp_scale, 0.0, 0.0)), (0.5, (-44.0 * wisp_scale, 0.0, 0.0)), (1.0, (38.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (64.0 * wisp_scale, 0.0, 0.0)), (0.5, (24.0 * wisp_scale, 0.0, 0.0)), (1.0, (64.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "ReturnHome":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.45, (0.0, 0.0, 18.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.40, {
            "spine_01": [(0.0, (8.0, 0.0, 0.0)), (0.45, (-14.0, 0.0, 0.0)), (1.0, (3.0, 0.0, 0.0))],
            "thigh_l": [(0.0, (-10.0, 0.0, 0.0)), (0.45, (-34.0, 0.0, 0.0)), (1.0, (-8.0, 0.0, 0.0))],
            "calf_l": [(0.0, (16.0, 0.0, 0.0)), (0.45, (54.0, 0.0, 0.0)), (1.0, (14.0, 0.0, 0.0))],
            "thigh_r": [(0.0, (6.0, 0.0, 0.0)), (0.45, (-24.0, 0.0, 0.0)), (1.0, (6.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (-22.0, -14.0, 0.0)), (0.45, (-48.0, -28.0, 0.0)), (1.0, (-22.0, -14.0, 0.0))],
        }, pelvis_offset

    if cue == "SlashA":
        # Diagonal right-high to left-low strike peaking at ImpactNormalizedTime = 0.45
        return 0.60, {
            "spine_01": [(0.0, (4.0, 0.0, -34.0)), (0.28, (-8.0, 0.0, -48.0)), (0.45, (18.0, 0.0, 32.0)), (0.75, (14.0, 0.0, 40.0)), (1.0, (4.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (-70.0, -36.0, 10.0)), (0.28, (-128.0, -44.0, 18.0)), (0.45, (-44.0, 26.0, -24.0)), (0.75, (-18.0, 38.0, -30.0)), (1.0, (-22.0, -14.0, 8.0))],
            "lowerarm_r": [(0.0, (-48.0, 0.0, 0.0)), (0.28, (-64.0, 0.0, 0.0)), (0.45, (-12.0, 0.0, 0.0)), (0.75, (-18.0, 0.0, 0.0)), (1.0, (-42.0, 0.0, 10.0))],
            "weapon_r": [(0.0, (12.0, 0.0, 0.0)), (0.28, (-24.0, 0.0, 0.0)), (0.45, (68.0, 0.0, 0.0)), (0.75, (76.0, 0.0, 0.0)), (1.0, (14.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (-12.0, 24.0, 0.0)), (0.45, (20.0, 34.0, -18.0)), (1.0, (-14.0, 16.0, -8.0))],
        }, None

    if cue == "SlashB":
        # Backhand rising cross-slash peaking at 0.45
        return 0.60, {
            "spine_01": [(0.0, (10.0, 0.0, 34.0)), (0.28, (16.0, 0.0, 50.0)), (0.45, (-6.0, 0.0, -34.0)), (0.75, (-4.0, 0.0, -42.0)), (1.0, (4.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (-20.0, 42.0, -22.0)), (0.28, (-14.0, 54.0, -28.0)), (0.45, (-88.0, -46.0, 26.0)), (0.75, (-96.0, -52.0, 30.0)), (1.0, (-22.0, -14.0, 8.0))],
            "lowerarm_r": [(0.0, (-50.0, 0.0, 0.0)), (0.28, (-58.0, 0.0, 0.0)), (0.45, (-14.0, 0.0, 0.0)), (0.75, (-22.0, 0.0, 0.0)), (1.0, (-42.0, 0.0, 10.0))],
            "weapon_r": [(0.0, (52.0, 0.0, 0.0)), (0.28, (60.0, 0.0, 0.0)), (0.45, (28.0, -32.0, 0.0)), (0.75, (20.0, -36.0, 0.0)), (1.0, (14.0, 0.0, 0.0))],
        }, None

    if cue == "StrikeFinisher":
        # High overhead leaping cleave peaking at ImpactNormalizedTime = 0.48
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.28, (0.0, 0.0, 22.0)), (0.48, (0.0, 0.0, -8.0)), (0.78, (0.0, 0.0, -4.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.72, {
            "spine_01": [(0.0, (-12.0, 0.0, -16.0)), (0.28, (-28.0, 0.0, -24.0)), (0.48, (34.0, 0.0, 22.0)), (0.78, (28.0, 0.0, 24.0)), (1.0, (4.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (-100.0, -20.0, 0.0)), (0.28, (-156.0, -16.0, 10.0)), (0.48, (-28.0, 14.0, -14.0)), (0.78, (-10.0, 20.0, -18.0)), (1.0, (-22.0, -14.0, 8.0))],
            "lowerarm_r": [(0.0, (-46.0, 0.0, 0.0)), (0.28, (-52.0, 0.0, 0.0)), (0.48, (-8.0, 0.0, 0.0)), (1.0, (-42.0, 0.0, 10.0))],
            "weapon_r": [(0.0, (-10.0, 0.0, 0.0)), (0.28, (-36.0, 0.0, 0.0)), (0.48, (82.0, 0.0, 0.0)), (0.78, (88.0, 0.0, 0.0)), (1.0, (14.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (-90.0, 20.0, 0.0)), (0.28, (-136.0, 18.0, 0.0)), (0.48, (-16.0, 26.0, -12.0)), (1.0, (-14.0, 16.0, -8.0))],
        }, pelvis_offset

    if cue == "DialSlash":
        return 0.44, {
            "spine_01": [(0.0, (6.0, 0.0, -32.0)), (0.45, (20.0, 0.0, 38.0)), (1.0, (4.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (-96.0, -48.0, 0.0)), (0.45, (-52.0, 34.0, -20.0)), (1.0, (-28.0, -22.0, 10.0))],
            "lowerarm_r": [(0.0, (-44.0, 0.0, 0.0)), (0.45, (-10.0, 0.0, 0.0)), (1.0, (-34.0, 0.0, 10.0))],
            "weapon_r": [(0.0, (-14.0, 0.0, 0.0)), (0.45, (74.0, 0.0, 0.0)), (1.0, (20.0, 0.0, 0.0))],
        }, None

    if cue == "WhiffRecoil":
        return 0.42, {
            "spine_01": [(0.0, (16.0, 0.0, 26.0)), (0.35, (-22.0, 10.0, -18.0)), (1.0, (3.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (-36.0, 22.0, 0.0)), (0.35, (-86.0, -48.0, 20.0)), (1.0, (-22.0, -14.0, 8.0))],
            "upperarm_l": [(0.0, (-10.0, 22.0, 0.0)), (0.35, (-54.0, 44.0, 0.0)), (1.0, (-14.0, 16.0, -8.0))],
        }, None

    if cue in ("EnemyAttack", "CounterAttack"):
        return 0.56, {
            "spine_01": [(0.0, (-12.0, 0.0, -32.0)), (0.45, (26.0, 0.0, 34.0)), (1.0, (3.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (-108.0, -34.0, 0.0)), (0.45, (-44.0, 24.0, -18.0)), (1.0, (-22.0, -14.0, 8.0))],
            "lowerarm_r": [(0.0, (-56.0, 0.0, 0.0)), (0.45, (-12.0, 0.0, 0.0)), (1.0, (-42.0, 0.0, 10.0))],
            "upperarm_l": [(0.0, (-64.0, 28.0, 0.0)), (0.45, (-18.0, 40.0, -10.0)), (1.0, (-14.0, 16.0, -8.0))],
        }, None

    if cue == "EnemyHeavyAttack":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.30, (0.0, 0.0, 14.0)), (0.48, (0.0, 0.0, -12.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.72, {
            "spine_01": [(0.0, (-24.0, 0.0, 0.0)), (0.30, (-34.0, 0.0, 0.0)), (0.48, (38.0, 0.0, 0.0)), (1.0, (3.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (-120.0, -24.0, 0.0)), (0.30, (-158.0, -18.0, 0.0)), (0.48, (-24.0, 12.0, 0.0)), (1.0, (-22.0, -14.0, 8.0))],
            "upperarm_l": [(0.0, (-120.0, 24.0, 0.0)), (0.30, (-158.0, 18.0, 0.0)), (0.48, (-24.0, -12.0, 0.0)), (1.0, (-14.0, 16.0, -8.0))],
        }, pelvis_offset

    if cue == "EnemyBuff":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.45, (0.0, 0.0, 10.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.70, {
            "spine_01": [(0.0, (12.0, 0.0, 0.0)), (0.45, (-20.0, 0.0, 0.0)), (1.0, (3.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (-20.0, -14.0, 0.0)), (0.45, (-136.0, -42.0, 0.0)), (1.0, (-22.0, -14.0, 8.0))],
            "upperarm_l": [(0.0, (-20.0, 14.0, 0.0)), (0.45, (-136.0, 42.0, 0.0)), (1.0, (-14.0, 16.0, -8.0))],
            "head": [(0.0, (10.0, 0.0, 0.0)), (0.45, (-26.0, 0.0, 0.0)), (1.0, (0.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "HitLight":
        return 0.36, {
            "spine_01": [(0.0, (0.0, 0.0, 0.0)), (0.30, (-24.0, 8.0, 12.0)), (1.0, (3.0, 0.0, -4.0))],
            "head": [(0.0, (0.0, 0.0, 0.0)), (0.30, (-22.0, 0.0, 14.0)), (1.0, (0.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (-22.0, -14.0, 0.0)), (0.30, (-48.0, -38.0, 0.0)), (1.0, (-22.0, -14.0, 8.0))],
            "upperarm_l": [(0.0, (-14.0, 16.0, 0.0)), (0.30, (-44.0, 38.0, 0.0)), (1.0, (-14.0, 16.0, -8.0))],
        }, None

    if cue == "HitHeavy":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.35, (0.0, -14.0, -6.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.48, {
            "spine_01": [(0.0, (0.0, 0.0, 0.0)), (0.35, (-42.0, 12.0, 20.0)), (1.0, (3.0, 0.0, -4.0))],
            "head": [(0.0, (0.0, 0.0, 0.0)), (0.35, (-36.0, 0.0, 18.0)), (1.0, (0.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (-22.0, -14.0, 0.0)), (0.35, (-72.0, -56.0, 0.0)), (1.0, (-22.0, -14.0, 8.0))],
            "upperarm_l": [(0.0, (-14.0, 16.0, 0.0)), (0.35, (-72.0, 56.0, 0.0)), (1.0, (-14.0, 16.0, -8.0))],
        }, pelvis_offset

    if cue == "DefendLoop":
        pelvis_offset = [(0.0, (0.0, 0.0, -10.0)), (0.5, (0.0, 0.0, -12.0)), (1.0, (0.0, 0.0, -10.0))]
        return 1.0, {
            "spine_01": [(0.0, (14.0, 0.0, 14.0)), (0.5, (16.0, 0.0, 16.0)), (1.0, (14.0, 0.0, 14.0))],
            "upperarm_r": [(0.0, (-58.0, 26.0, -16.0)), (0.5, (-60.0, 28.0, -16.0)), (1.0, (-58.0, 26.0, -16.0))],
            "lowerarm_r": [(0.0, (-88.0, 0.0, 20.0)), (0.5, (-90.0, 0.0, 20.0)), (1.0, (-88.0, 0.0, 20.0))],
            "weapon_r": [(0.0, (0.0, 42.0, 0.0)), (1.0, (0.0, 42.0, 0.0))],
            "upperarm_l": [(0.0, (-52.0, -24.0, 14.0)), (0.5, (-54.0, -26.0, 14.0)), (1.0, (-52.0, -24.0, 14.0))],
            "lowerarm_l": [(0.0, (-84.0, 0.0, -18.0)), (0.5, (-86.0, 0.0, -18.0)), (1.0, (-84.0, 0.0, -18.0))],
            "thigh_l": [(0.0, (-28.0, 0.0, 0.0)), (1.0, (-28.0, 0.0, 0.0))],
            "calf_l": [(0.0, (46.0, 0.0, 0.0)), (1.0, (46.0, 0.0, 0.0))],
            "thigh_r": [(0.0, (-18.0, 0.0, 0.0)), (1.0, (-18.0, 0.0, 0.0))],
            "calf_r": [(0.0, (36.0, 0.0, 0.0)), (1.0, (36.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "AscendTransform":
        pelvis_offset = [(0.0, (0.0, 0.0, -12.0)), (0.35, (0.0, 0.0, -14.0)), (0.70, (0.0, 0.0, 20.0)), (1.0, (0.0, 0.0, 10.0))]
        return 0.90, {
            "spine_01": [(0.0, (24.0, 0.0, 0.0)), (0.35, (28.0, 0.0, 0.0)), (0.70, (-24.0, 0.0, 0.0)), (1.0, (-10.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (-48.0, 22.0, 0.0)), (0.35, (-54.0, 26.0, 0.0)), (0.70, (-130.0, -52.0, 18.0)), (1.0, (-34.0, -36.0, 14.0))],
            "upperarm_l": [(0.0, (-48.0, -22.0, 0.0)), (0.35, (-54.0, -26.0, 0.0)), (0.70, (-130.0, 52.0, -18.0)), (1.0, (-26.0, 38.0, -12.0))],
            "head": [(0.0, (22.0, 0.0, 0.0)), (0.70, (-30.0, 0.0, 0.0)), (1.0, (-8.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "VictoryLoop":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.5, (0.0, 0.0, 6.0)), (1.0, (0.0, 0.0, 0.0))]
        return 1.2, {
            "spine_01": [(0.0, (-8.0, 0.0, -8.0)), (0.5, (-12.0, 0.0, -4.0)), (1.0, (-8.0, 0.0, -8.0))],
            "upperarm_r": [(0.0, (-148.0, -18.0, 0.0)), (0.5, (-158.0, -22.0, 0.0)), (1.0, (-148.0, -18.0, 0.0))],
            "lowerarm_r": [(0.0, (-18.0, 0.0, 0.0)), (0.5, (-10.0, 0.0, 0.0)), (1.0, (-18.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (-22.0, 24.0, 0.0)), (0.5, (-28.0, 28.0, 0.0)), (1.0, (-22.0, 24.0, 0.0))],
        }, pelvis_offset

    # DefeatCollapse: drop pelvis smoothly onto the arena floor
    drop_z = -(rest_pelvis_z_cm - 14.0)
    pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.40, (0.0, -18.0, drop_z * 0.45)), (1.0, (0.0, -44.0, drop_z))]
    return 0.72, {
        "pelvis": [(0.0, (0.0, 0.0, 0.0)), (0.40, (-42.0, 8.0, 0.0)), (1.0, (-84.0, 12.0, 0.0))],
        "spine_01": [(0.0, (0.0, 0.0, 0.0)), (1.0, (-12.0, 0.0, 6.0))],
        "head": [(0.0, (0.0, 0.0, 0.0)), (1.0, (18.0, 0.0, -14.0))],
        "upperarm_r": [(0.0, (-22.0, -14.0, 0.0)), (1.0, (-12.0, -68.0, 0.0))],
        "upperarm_l": [(0.0, (-14.0, 16.0, 0.0)), (1.0, (-8.0, 62.0, 0.0))],
        "thigh_l": [(0.0, (0.0, 0.0, 0.0)), (1.0, (12.0, 14.0, 0.0))],
        "thigh_r": [(0.0, (0.0, 0.0, 0.0)), (1.0, (10.0, -12.0, 0.0))],
    }, pelvis_offset


class GlbWriter:
    def __init__(self) -> None:
        self.bin_data = bytearray()
        self.buffer_views: list[dict] = []
        self.accessors: list[dict] = []

    def _align4(self) -> None:
        pad = (-len(self.bin_data)) % 4
        if pad:
            self.bin_data.extend(b"\x00" * pad)

    def add_accessor(
        self,
        raw_bytes: bytes,
        component_type: int,
        count: int,
        acc_type: str,
        target: int | None = None,
        min_vals: list[float] | None = None,
        max_vals: list[float] | None = None,
    ) -> int:
        self._align4()
        offset = len(self.bin_data)
        self.bin_data.extend(raw_bytes)
        bv: dict = {"buffer": 0, "byteOffset": offset, "byteLength": len(raw_bytes)}
        if target is not None:
            bv["target"] = target
        bv_idx = len(self.buffer_views)
        self.buffer_views.append(bv)

        acc: dict = {
            "bufferView": bv_idx,
            "componentType": component_type,
            "count": count,
            "type": acc_type,
        }
        if min_vals is not None:
            acc["min"] = min_vals
        if max_vals is not None:
            acc["max"] = max_vals
        acc_idx = len(self.accessors)
        self.accessors.append(acc)
        return acc_idx

    def write_glb(self, out_path: str, gltf_doc: dict) -> None:
        self._align4()
        gltf_doc["buffers"] = [{"byteLength": len(self.bin_data)}]
        gltf_doc["bufferViews"] = self.buffer_views
        gltf_doc["accessors"] = self.accessors

        json_bytes = json.dumps(gltf_doc, separators=(",", ":")).encode("utf-8")
        json_pad = (-len(json_bytes)) % 4
        json_bytes += b" " * json_pad

        total_len = 12 + 8 + len(json_bytes) + 8 + len(self.bin_data)
        header = struct.pack("<III", 0x46546C67, 2, total_len)
        json_chunk = struct.pack("<II", len(json_bytes), 0x4E4F534A) + json_bytes
        bin_chunk = struct.pack("<II", len(self.bin_data), 0x004E4942) + bytes(self.bin_data)

        os.makedirs(os.path.dirname(out_path), exist_ok=True)
        with open(out_path, "wb") as f:
            f.write(header)
            f.write(json_chunk)
            f.write(bin_chunk)


def _pack_mesh_primitive(writer: GlbWriter, mb: MeshBuilder) -> dict:
    pos_bytes = b"".join(struct.pack("<3f", *p) for p in mb.positions)
    min_p = [min(p[i] for p in mb.positions) for i in range(3)]
    max_p = [max(p[i] for p in mb.positions) for i in range(3)]
    pos_acc = writer.add_accessor(pos_bytes, 5126, len(mb.positions), "VEC3", target=34962, min_vals=min_p, max_vals=max_p)

    nrm_bytes = b"".join(struct.pack("<3f", *n) for n in mb.normals)
    nrm_acc = writer.add_accessor(nrm_bytes, 5126, len(mb.normals), "VEC3", target=34962)

    uv_bytes = b"".join(struct.pack("<2f", *u) for u in mb.uvs)
    uv_acc = writer.add_accessor(uv_bytes, 5126, len(mb.uvs), "VEC2", target=34962)

    idx_bytes = b"".join(struct.pack("<H", idx) for idx in mb.indices)
    idx_acc = writer.add_accessor(idx_bytes, 5123, len(mb.indices), "SCALAR", target=34963)

    attrs: dict[str, int] = {"POSITION": pos_acc, "NORMAL": nrm_acc, "TEXCOORD_0": uv_acc}
    if mb.skinned:
        j_bytes = b"".join(struct.pack("<4B", *j) for j in mb.joints)
        w_bytes = b"".join(struct.pack("<4f", *w) for w in mb.weights)
        attrs["JOINTS_0"] = writer.add_accessor(j_bytes, 5121, len(mb.joints), "VEC4", target=34962)
        attrs["WEIGHTS_0"] = writer.add_accessor(w_bytes, 5126, len(mb.weights), "VEC4", target=34962)

    return {"attributes": attrs, "indices": idx_acc, "material": 0}


def export_character_glb(
    out_path: str,
    archetype: str,
    mesh_name: str,
    bones_ue: dict[str, tuple[float, float, float]],
    mesh_builder: MeshBuilder,
    cues: list[str],
) -> None:
    writer = GlbWriter()
    primitive = _pack_mesh_primitive(writer, mesh_builder)

    # Nodes 0..20 = joints; Node 21 = skinned mesh node
    world_gltf: dict[str, tuple[float, float, float]] = {
        name: ue_cm_to_gltf_m(bones_ue[name]) for name, _ in BONE_HIERARCHY
    }
    children_map: dict[int, list[int]] = {}
    nodes: list[dict] = []
    for idx, (name, parent_name) in enumerate(BONE_HIERARCHY):
        wx, wy, wz = world_gltf[name]
        if parent_name is None:
            lx, ly, lz = wx, wy, wz
        else:
            px, py, pz = world_gltf[parent_name]
            lx, ly, lz = wx - px, wy - py, wz - pz
            children_map.setdefault(BONE_INDEX[parent_name], []).append(idx)
        nodes.append({"name": name, "translation": [lx, ly, lz], "rotation": [0.0, 0.0, 0.0, 1.0]})
    for parent_idx, kids in children_map.items():
        nodes[parent_idx]["children"] = kids

    mesh_node_idx = len(nodes)
    nodes.append({"name": mesh_name, "mesh": 0, "skin": 0})

    # Column-major inverse bind matrices (pure negative world translation since rest rotations are identity)
    ibm_bytes = bytearray()
    for name, _ in BONE_HIERARCHY:
        wx, wy, wz = world_gltf[name]
        ibm_bytes.extend(
            struct.pack(
                "<16f",
                1.0, 0.0, 0.0, 0.0,
                0.0, 1.0, 0.0, 0.0,
                0.0, 0.0, 1.0, 0.0,
                -wx, -wy, -wz, 1.0,
            )
        )
    ibm_acc = writer.add_accessor(bytes(ibm_bytes), 5126, len(BONE_HIERARCHY), "MAT4")

    # Sample animations at 30 fps
    animations: list[dict] = []
    pelvis_rest_ue = bones_ue["pelvis"]
    for cue in cues:
        duration, rot_tracks, pelvis_offset_keys = build_clip_tracks(cue, archetype, pelvis_rest_ue[2])
        num_frames = max(2, int(round(duration * 30.0)) + 1)
        times = [duration * (f / (num_frames - 1)) for f in range(num_frames)]
        time_bytes = b"".join(struct.pack("<f", t) for t in times)
        time_acc = writer.add_accessor(time_bytes, 5126, num_frames, "SCALAR", min_vals=[times[0]], max_vals=[times[-1]])

        samplers: list[dict] = []
        channels: list[dict] = []
        for bone_name, key_list in rot_tracks.items():
            node_idx = BONE_INDEX[bone_name]
            q_bytes = bytearray()
            for f in range(num_frames):
                u = f / (num_frames - 1)
                rx, ry, rz = _pose_value(key_list, u)
                q_bytes.extend(struct.pack("<4f", *euler_deg_ue_to_gltf_quat(rx, ry, rz)))
            out_acc = writer.add_accessor(bytes(q_bytes), 5126, num_frames, "VEC4")
            sampler_idx = len(samplers)
            samplers.append({"input": time_acc, "interpolation": "LINEAR", "output": out_acc})
            channels.append({"sampler": sampler_idx, "target": {"node": node_idx, "path": "rotation"}})

        if pelvis_offset_keys is not None:
            pelvis_idx = BONE_INDEX["pelvis"]
            t_bytes = bytearray()
            for f in range(num_frames):
                u = f / (num_frames - 1)
                ox, oy, oz = _pose_value(pelvis_offset_keys, u)
                p_ue = (pelvis_rest_ue[0] + ox, pelvis_rest_ue[1] + oy, pelvis_rest_ue[2] + oz)
                t_bytes.extend(struct.pack("<3f", *ue_cm_to_gltf_m(p_ue)))
            out_acc = writer.add_accessor(bytes(t_bytes), 5126, num_frames, "VEC3")
            sampler_idx = len(samplers)
            samplers.append({"input": time_acc, "interpolation": "LINEAR", "output": out_acc})
            channels.append({"sampler": sampler_idx, "target": {"node": pelvis_idx, "path": "translation"}})

        animations.append({"name": f"Anim_{cue}", "samplers": samplers, "channels": channels})

    gltf_doc = {
        "asset": {"version": "2.0", "generator": "Ascendant synth_battle_skeletal"},
        "scene": 0,
        "scenes": [{"name": mesh_name, "nodes": [0, mesh_node_idx]}],
        "nodes": nodes,
        "materials": [{"name": "M_Greybox", "pbrMetallicRoughness": {"baseColorFactor": [0.7, 0.7, 0.72, 1.0], "metallicFactor": 0.15, "roughnessFactor": 0.6}}],
        "meshes": [{"name": mesh_name, "primitives": [primitive]}],
        "skins": [{"name": f"{mesh_name}_Skin", "inverseBindMatrices": ibm_acc, "skeleton": 0, "joints": list(range(len(BONE_HIERARCHY)))}],
        "animations": animations,
    }
    writer.write_glb(out_path, gltf_doc)


def export_static_mesh_glb(out_path: str, mesh_name: str, mesh_builder: MeshBuilder) -> None:
    writer = GlbWriter()
    primitive = _pack_mesh_primitive(writer, mesh_builder)
    gltf_doc = {
        "asset": {"version": "2.0", "generator": "Ascendant synth_battle_skeletal"},
        "scene": 0,
        "scenes": [{"name": mesh_name, "nodes": [0]}],
        "nodes": [{"name": mesh_name, "mesh": 0}],
        "materials": [{"name": "M_Greybox", "pbrMetallicRoughness": {"baseColorFactor": [0.78, 0.80, 0.85, 1.0], "metallicFactor": 0.55, "roughnessFactor": 0.35}}],
        "meshes": [{"name": mesh_name, "primitives": [primitive]}],
    }
    writer.write_glb(out_path, gltf_doc)


def generate_all(output_dir: str) -> dict[str, str]:
    os.makedirs(output_dir, exist_ok=True)
    outputs: dict[str, str] = {}

    specs: list[tuple[str, str, Callable[[], dict[str, tuple[float, float, float]]], Callable[[dict[str, tuple[float, float, float]]], MeshBuilder], list[str]]] = [
        ("Humanoid", "SKM_Humanoid", build_humanoid_skeleton_ue, build_humanoid_mesh, HUMANOID_CUES),
        ("Brute", "SKM_Brute", build_brute_skeleton_ue, build_brute_mesh, BRUTE_CUES),
        ("Wisp", "SKM_Wisp", build_wisp_skeleton_ue, build_wisp_mesh, WISP_CUES),
    ]
    for key, mesh_name, skel_fn, mesh_fn, cues in specs:
        out_path = os.path.join(output_dir, f"{key}.glb")
        bones = skel_fn()
        export_character_glb(out_path, key, mesh_name, bones, mesh_fn(bones), cues)
        outputs[key] = out_path

    weapon_specs: list[tuple[str, Callable[[], MeshBuilder]]] = [
        ("SM_Weapon_Broadblade", build_weapon_broadblade),
        ("SM_Weapon_RapierLance", build_weapon_rapier_lance),
        ("SM_Weapon_Warhammer", build_weapon_warhammer),
    ]
    for weapon_name, builder_fn in weapon_specs:
        out_path = os.path.join(output_dir, f"{weapon_name}.glb")
        export_static_mesh_glb(out_path, weapon_name, builder_fn())
        outputs[weapon_name] = out_path

    return outputs
```

- [ ] **Step 4: Run Python unit tests to verify GREEN**

Run: `python3 -m unittest Content/Python/test_synth_battle_skeletal.py -v`
Expected: `Ran 1 test ... OK` (verifying 21-bone trees, `weapon_r` parenting, exact inverseBindMatrices, normalized weights, unit quaternions, 19/11/10 clips, and outward CCW winding on every triangle of all 6 `.glb` files).

- [ ] **Step 5: Commit**

```bash
git add Content/Python/synth_battle_skeletal.py \
        Content/Python/test_synth_battle_skeletal.py
git commit -m "feat(content): add pure-Python .glb skeletal rig animation and weapon synthesizer"
```

---

### Task 6: Headless Interchange Seeding, `DA_AnimSet_*`, Content Tests & Docs

**Files:**
- Modify: `Content/Python/seed_battle_content.py:1-517`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp:1-207`
- Modify: `README.md:1-134`
- Modify: `docs/playtest/battle-prototype-checklist.md:1-61`

**Interfaces:**
- Consumes:
  - `synth_battle_skeletal.generate_all`, `HUMANOID_CUES`, `BRUTE_CUES`, `WISP_CUES`, `IMPACT_NORMALIZED_TIMES` (Task 5)
  - `UCombatantAnimSet::SetSkeletalMesh`, `SetClip`, `EBattleAnimCue`, `UCombatantDefinition::SetVisualAnimSet`, `SetVisualWeapon`, `UEnemyDefinition::SetVisualAnimSet`, `SetVisualWeapon` (Task 1)
  - UE 5.8 `unreal.InterchangeManager.get_interchange_manager_scripted().import_asset`, `unreal.InterchangeManager.create_source_data`, `unreal.ImportAssetParameters`, `unreal.InterchangeGenericAssetsPipeline`
- Produces:
  - `/Game/Characters/Humanoid/SKM_Humanoid` + 19 `Anim_*` `UAnimSequence` assets
  - `/Game/Characters/Brute/SKM_Brute` + 11 `Anim_*` `UAnimSequence` assets
  - `/Game/Characters/Wisp/SKM_Wisp` + 10 `Anim_*` `UAnimSequence` assets
  - `/Game/Weapons/SM_Weapon_Broadblade`, `SM_Weapon_RapierLance`, `SM_Weapon_Warhammer`
  - `/Game/Battle/AnimSets/DA_AnimSet_Humanoid`, `DA_AnimSet_Brute`, `DA_AnimSet_Wisp`
  - Prologue hero/enemy DataAssets wired with `AnimSet` + signature hero weapons

- [ ] **Step 1: Add the failing content verification test to `BattleContentTests.cpp`**

In `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`:
- Include `"Data/CombatantAnimSet.h"`, `"Animation/AnimSequence.h"`, `"Animation/Skeleton.h"`, `"Engine/SkeletalMesh.h"`, and `"Engine/StaticMesh.h"`.
- Append a new `It(...)` block inside `FBattleContentSpec::Define()`:

```cpp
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

		if (Encounter->Enemies.Num() == 3)
		{
			TestEqual(TEXT("Husk Sentry uses Humanoid anim set"), Encounter->Enemies[0]->Visual.ResolveAnimSet(), const_cast<UCombatantAnimSet*>(HumanoidSet));
			TestEqual(TEXT("Ironhide Brute uses Brute anim set"), Encounter->Enemies[1]->Visual.ResolveAnimSet(), const_cast<UCombatantAnimSet*>(BruteSet));
			TestEqual(TEXT("Mirror Wisp uses Wisp anim set"), Encounter->Enemies[2]->Visual.ResolveAnimSet(), const_cast<UCombatantAnimSet*>(WispSet));
		}
	});
```

- [ ] **Step 2: Build and run `Ascendant.Game.Content` to verify RED**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Content`
Expected: FAIL because `/Game/Battle/AnimSets/DA_AnimSet_*` and `/Game/Weapons/SM_Weapon_*` have not been seeded yet.

- [ ] **Step 3: Update `Content/Python/seed_battle_content.py` for headless Interchange `.glb` import and wiring**

In `Content/Python/seed_battle_content.py`:
- Import `hashlib` and `synth_battle_skeletal` alongside `synth_battle_audio`.
- Add `CUE_NAME_TO_ENUM` mapping all 19 string cue names to `unreal.BattleAnimCue`:

```python
CUE_NAME_TO_ENUM: dict[str, unreal.BattleAnimCue] = {
    "Idle": unreal.BattleAnimCue.IDLE,
    "AscendedIdle": unreal.BattleAnimCue.ASCENDED_IDLE,
    "RunForward": unreal.BattleAnimCue.RUN_FORWARD,
    "ReturnHome": unreal.BattleAnimCue.RETURN_HOME,
    "SlashA": unreal.BattleAnimCue.SLASH_A,
    "SlashB": unreal.BattleAnimCue.SLASH_B,
    "StrikeFinisher": unreal.BattleAnimCue.STRIKE_FINISHER,
    "DialSlash": unreal.BattleAnimCue.DIAL_SLASH,
    "WhiffRecoil": unreal.BattleAnimCue.WHIFF_RECOIL,
    "EnemyAttack": unreal.BattleAnimCue.ENEMY_ATTACK,
    "EnemyHeavyAttack": unreal.BattleAnimCue.ENEMY_HEAVY_ATTACK,
    "CounterAttack": unreal.BattleAnimCue.COUNTER_ATTACK,
    "EnemyBuff": unreal.BattleAnimCue.ENEMY_BUFF,
    "HitLight": unreal.BattleAnimCue.HIT_LIGHT,
    "HitHeavy": unreal.BattleAnimCue.HIT_HEAVY,
    "DefendLoop": unreal.BattleAnimCue.DEFEND_LOOP,
    "AscendTransform": unreal.BattleAnimCue.ASCEND_TRANSFORM,
    "VictoryLoop": unreal.BattleAnimCue.VICTORY_LOOP,
    "DefeatCollapse": unreal.BattleAnimCue.DEFEAT_COLLAPSE,
}
```

- Add helper functions `sha256_file`, `make_interchange_import_params`, `import_character_pack`, `import_weapon_mesh`, and `seed_anim_sets_and_weapons`:

```python
def sha256_file(file_path: str) -> str:
    h = hashlib.sha256()
    with open(file_path, "rb") as f:
        while chunk := f.read(65536):
            h.update(chunk)
    return h.hexdigest()


def make_interchange_import_params(use_source_name: bool) -> tuple[unreal.ImportAssetParameters, unreal.InterchangeGenericAssetsPipeline]:
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.set_editor_property("use_source_name_for_asset", use_source_name)
    mesh_pipeline = pipeline.get_editor_property("mesh_pipeline")
    mesh_pipeline.set_editor_property("create_physics_asset", False)
    mesh_pipeline.set_editor_property("build_nanite", False)
    mesh_pipeline.set_editor_property("collision", False)
    mat_pipeline = pipeline.get_editor_property("material_pipeline")
    mat_pipeline.set_editor_property("import_materials", False)

    params = unreal.ImportAssetParameters()
    params.set_editor_property("is_automated", True)
    params.set_editor_property("replace_existing", True)
    params.set_editor_property("override_pipelines", [unreal.SoftObjectPath(pipeline.get_path_name())])
    return params, pipeline


def assign_greybox_to_skeletal_mesh(skel_mesh: unreal.SkeletalMesh, greybox_mat: unreal.Material) -> None:
    mats = list(skel_mesh.get_editor_property("materials"))
    if not mats:
        slot = unreal.SkeletalMaterial()
        slot.set_editor_property("material_interface", greybox_mat)
        slot.set_editor_property("material_slot_name", unreal.Name("Greybox"))
        mats = [slot]
    else:
        for slot in mats:
            slot.set_editor_property("material_interface", greybox_mat)
    skel_mesh.set_editor_property("materials", mats)
    save_asset_checked(skel_mesh, skel_mesh.get_path_name())


def collect_character_assets(dest_dir: str, expected_mesh_name: str, expected_cues: list[str]) -> tuple[unreal.SkeletalMesh | None, dict[str, unreal.AnimSequence]]:
    asset_paths = ASSET_SUBSYSTEM.list_assets(dest_dir, recursive=True, include_folder=False)
    found_mesh: unreal.SkeletalMesh | None = None
    found_anims: dict[str, unreal.AnimSequence] = {}
    for asset_path in asset_paths:
        obj = ASSET_SUBSYSTEM.load_asset(asset_path)
        if isinstance(obj, unreal.SkeletalMesh):
            if obj.get_name() == expected_mesh_name or found_mesh is None:
                found_mesh = obj
        elif isinstance(obj, unreal.AnimSequence):
            name = obj.get_name()
            for cue in expected_cues:
                if name == f"Anim_{cue}" or name.endswith(f"_Anim_{cue}"):
                    found_anims[cue] = obj
    return found_mesh, found_anims


def import_character_pack(
    archetype: str,
    glb_path: str,
    expected_cues: list[str],
    greybox_mat: unreal.Material,
) -> tuple[unreal.SkeletalMesh, dict[str, unreal.AnimSequence]]:
    dest_dir = f"/Game/Characters/{archetype}"
    expected_mesh_name = f"SKM_{archetype}"
    stamp_path = f"{glb_path}.sha256"
    digest = sha256_file(glb_path)

    cached_ok = False
    if os.path.isfile(stamp_path):
        with open(stamp_path, "r", encoding="utf-8") as f:
            if f.read().strip() == digest:
                cached_mesh, cached_anims = collect_character_assets(dest_dir, expected_mesh_name, expected_cues)
                if cached_mesh is not None and cached_mesh.get_name() == expected_mesh_name and len(cached_anims) == len(expected_cues):
                    cached_ok = True
                    return cached_mesh, cached_anims

    if not cached_ok and ASSET_SUBSYSTEM.does_directory_exist(dest_dir):
        ASSET_SUBSYSTEM.delete_directory(dest_dir)

    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    source_data = unreal.InterchangeManager.create_source_data(glb_path)
    params, _keep_pipeline_alive = make_interchange_import_params(use_source_name=False)
    ok, imported_objects = manager.import_asset(dest_dir, source_data, params)
    if not ok or not imported_objects:
        raise RuntimeError(f"Interchange failed importing character {glb_path} into {dest_dir}")

    for obj in imported_objects:
        if obj is not None:
            save_asset_checked(obj, obj.get_path_name())

    skel_mesh, anims = collect_character_assets(dest_dir, expected_mesh_name, expected_cues)
    if skel_mesh is None:
        raise RuntimeError(f"No SkeletalMesh imported for {archetype} in {dest_dir}")

    desired_mesh_path = f"{dest_dir}/{expected_mesh_name}"
    if skel_mesh.get_name() != expected_mesh_name:
        current_path = skel_mesh.get_path_name().split(".")[0]
        if not ASSET_SUBSYSTEM.rename_asset(current_path, desired_mesh_path):
            raise RuntimeError(f"Failed renaming {current_path} -> {desired_mesh_path}")
        skel_mesh = ASSET_SUBSYSTEM.load_asset(desired_mesh_path)

    assign_greybox_to_skeletal_mesh(skel_mesh, greybox_mat)
    missing = [c for c in expected_cues if c not in anims]
    if missing:
        raise RuntimeError(f"Missing imported clips for {archetype}: {missing}")

    with open(stamp_path, "w", encoding="utf-8") as f:
        f.write(digest)
    return skel_mesh, anims


def import_weapon_mesh(weapon_name: str, glb_path: str, greybox_mat: unreal.Material) -> unreal.StaticMesh:
    dest_dir = "/Game/Weapons"
    full_path = f"{dest_dir}/{weapon_name}"
    stamp_path = f"{glb_path}.sha256"
    digest = sha256_file(glb_path)

    if os.path.isfile(stamp_path) and ASSET_SUBSYSTEM.does_asset_exist(full_path):
        with open(stamp_path, "r", encoding="utf-8") as f:
            if f.read().strip() == digest:
                existing = ASSET_SUBSYSTEM.load_asset(full_path)
                if isinstance(existing, unreal.StaticMesh):
                    return existing

    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    source_data = unreal.InterchangeManager.create_source_data(glb_path)
    params, _keep_pipeline_alive = make_interchange_import_params(use_source_name=True)
    ok, imported_objects = manager.import_asset(dest_dir, source_data, params)
    if not ok or not imported_objects:
        raise RuntimeError(f"Interchange failed importing weapon {glb_path}")

    weapon_mesh = None
    for obj in imported_objects:
        if isinstance(obj, unreal.StaticMesh):
            weapon_mesh = obj
            break
    if weapon_mesh is None:
        raise RuntimeError(f"No StaticMesh imported for {weapon_name}")

    weapon_mesh.set_material(0, greybox_mat)
    save_asset_checked(weapon_mesh, full_path)
    with open(stamp_path, "w", encoding="utf-8") as f:
        f.write(digest)
    return weapon_mesh


def seed_anim_sets_and_weapons(
    greybox_mat: unreal.Material,
) -> tuple[dict[str, unreal.CombatantAnimSet], dict[str, unreal.StaticMesh]]:
    seed_dir = os.path.join(unreal.Paths.project_intermediate_dir(), "SkeletalSeed")
    glb_paths = synth_battle_skeletal.generate_all(seed_dir)

    archetype_cues = [
        ("Humanoid", synth_battle_skeletal.HUMANOID_CUES),
        ("Brute", synth_battle_skeletal.BRUTE_CUES),
        ("Wisp", synth_battle_skeletal.WISP_CUES),
    ]
    anim_sets: dict[str, unreal.CombatantAnimSet] = {}
    for archetype, cues in archetype_cues:
        skel_mesh, clips = import_character_pack(archetype, glb_paths[archetype], cues, greybox_mat)
        anim_set = load_or_create_data_asset(
            "/Game/Battle/AnimSets",
            f"DA_AnimSet_{archetype}",
            unreal.CombatantAnimSet,
        )
        anim_set.set_skeletal_mesh(skel_mesh)
        for cue_name, clip in clips.items():
            impact = synth_battle_skeletal.IMPACT_NORMALIZED_TIMES.get(cue_name, 0.45)
            anim_set.set_clip(CUE_NAME_TO_ENUM[cue_name], clip, impact)
        save_asset_checked(anim_set, f"/Game/Battle/AnimSets/DA_AnimSet_{archetype}")
        anim_sets[archetype] = anim_set

    weapons: dict[str, unreal.StaticMesh] = {}
    for weapon_name in ("SM_Weapon_Broadblade", "SM_Weapon_RapierLance", "SM_Weapon_Warhammer"):
        weapons[weapon_name] = import_weapon_mesh(weapon_name, glb_paths[weapon_name], greybox_mat)

    return anim_sets, weapons
```

- In `main()`:
  - Capture `greybox_mat = seed_greybox_material()`
  - Immediately call `anim_sets, weapons = seed_anim_sets_and_weapons(greybox_mat)` (before loading/updating hero & enemy DataAssets).
  - After seeding `rhen`, `iselle`, `brannoc`, `husk_sentry`, `ironhide_brute`, `mirror_wisp`:
    - Wire `set_visual_anim_set` and `set_visual_weapon` + `save_asset_checked`:
      - `rhen`: `anim_sets["Humanoid"]`, `weapons["SM_Weapon_Broadblade"]`, socket `weapon_r`, tint `(0.86, 0.88, 0.94)`
      - `iselle`: `anim_sets["Humanoid"]`, `weapons["SM_Weapon_RapierLance"]`, socket `weapon_r`, tint `(0.76, 0.92, 0.94)`
      - `brannoc`: `anim_sets["Humanoid"]`, `weapons["SM_Weapon_Warhammer"]`, socket `weapon_r`, tint `(0.78, 0.72, 0.58)`
      - `husk_sentry`: `anim_sets["Humanoid"]`
      - `ironhide_brute`: `anim_sets["Brute"]`
      - `mirror_wisp`: `anim_sets["Wisp"]`

- [ ] **Step 4: Run `scripts/seed-content.sh` twice (idempotency check) and run `BattleContentTests` + full test suite + `ArenaE2E`**

Run:
```bash
scripts/seed-content.sh
scripts/seed-content.sh
scripts/test.sh
scripts/test.sh ArenaE2E
```
Expected:
- Both `scripts/seed-content.sh` runs print `SEED OK` and exit `0` (second run uses SHA-256 cache cleanly).
- `scripts/test.sh` passes ALL `Ascendant` specs (including `Ascendant.Game.Content`, `Ascendant.Game.Data.AnimSet`, `Ascendant.Game.Anim.Planner`, `Ascendant.Game.Anim.Instance`, `Ascendant.Game.Battle.AnimWorld`) with **0 warnings / 0 errors**.
- `scripts/test.sh ArenaE2E` passes `ArenaE2E.AutoPlay.FullBattle` (`1/1 PASS`) with **0 warnings / 0 errors**.

- [ ] **Step 5: Update `README.md` and `docs/playtest/battle-prototype-checklist.md`**

In `README.md`:
- Update the top architecture bullets to document `UCombatantAnimSet`, `FBattleAnimPlanner`, `UBattleAnimInstance`, and `synth_battle_skeletal.py` (generating 3 articulated 21-bone rigs, 40 `30 fps` clips, and 3 signature hero weapons imported via UE 5.8 Interchange).
- Replace the **Optional UE5 Mannequin Hookup** section with **Skeletal Characters, Beat-Synced Choreography & Drop-In Replacement (`DA_AnimSet_*`)** explaining how the 3 starter rigs + weapons work out of the box and how to 1-click swap any hero/enemy onto UE5 Mannequin or Fab characters by editing `DA_AnimSet_*` (`SkeletalMesh`, `Clips`, `ImpactNormalizedTime`) and `Visual -> WeaponMesh / WeaponSocketName`.

In `docs/playtest/battle-prototype-checklist.md`:
- Update §5 bullet 3 from `"Defeated enemies tip over, sink, and hide"` to `"Defeated enemies collapse onto the arena floor via DefeatCollapse (while primitive-fallback actors tip over and hide); defeated enemies are excluded from target selection and turn-order preview."`
- Append **§12. Skeletal Characters, Weapons & Beat-Synced Animations**:
  - [ ] **Articulated Rigs & Weapons:** Confirm all 3 heroes render with articulated 21-bone skeletal rigs holding their signature `weapon_r` weapons (**Rhen**: Broadblade, **Iselle**: Rapier-Lance, **Brannoc**: Warhammer) and all 3 enemies render distinct articulated silhouettes (`SKM_Humanoid`, `SKM_Brute`, `SKM_Wisp`) with dynamic tint, hit-flash, and Ascension emissive glow.
  - [ ] **Beat-Warped Strike Alignment & Hit-Stop:** Run Chain Strikes on Rhen (`Ember Rush`), Iselle (`Needle Dance`), and Brannoc (`Anvil Drop`) and confirm each swing's windup accelerates/warps smoothly to hit its contact pose right as the beat ring closes, holds crisply during Perfect (`0.08 s`) / Good (`0.05 s`) hit-stop, alternates `SlashA` / `SlashB` into a leaping `StrikeFinisher`, and triggers `WhiffRecoil` on `Miss`.
  - [ ] **Counter Retaliation & Ascended Dial Swings:** Miss a Mirror Wisp Counter Beat and confirm Mirror Wisp plays `CounterAttack` while the hero flinches; enter Ascension and confirm `AscendTransform -> AscendedIdle` and crisp `DialSlash` / `StrikeFinisher` hits during the Ascended Strike dial.
  - [ ] **Defend Stance, Victory & Defeat Collapse:** Confirm Defend holds the skeletal `DefendLoop` guard stance + `DefendAura` Niagara effect without the grey-box shield cube, Victory loops `VictoryLoop` without vertical primitive bounce, defeated enemies collapse onto the floor via `DefeatCollapse` and stay visible until battle end/restart, and frame time holds **60 fps** (`Frame` ≤ **16.6 ms**).

- [ ] **Step 6: Verify Git LFS tracking, `BattleCore` untouched, and commit**

Run:
```bash
git diff main -- Source/BattleCore
git status --short
git lfs status
```
Expected: `Source/BattleCore` diff is empty; all new `.uasset` files under `Content/Characters/`, `Content/Weapons/`, and `Content/Battle/AnimSets/` are tracked by Git LFS; `Intermediate/` is untracked/ignored.

```bash
git add Content/Python/seed_battle_content.py \
        Content/Characters/ \
        Content/Weapons/ \
        Content/Battle/ \
        Content/Maps/L_BattleArena.umap \
        Source/AscendantGame/Private/Tests/BattleContentTests.cpp \
        README.md \
        docs/playtest/battle-prototype-checklist.md
git commit -m "feat(content): seed skeletal rigs animations weapons and verify Slice 2B"
```
