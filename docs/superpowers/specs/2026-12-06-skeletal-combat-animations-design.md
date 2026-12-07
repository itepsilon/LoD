# Skeletal Characters & Beat-Synced Combat Animations (Slice 2B) — Design Spec

- **Date:** 2026-12-06
- **Project (working title):** Ascendant
- **Sub-project:** 2B of N — Vertical Slice Feel: Skeletal Characters & Beat-Synced Combat Animations
- **Depends on:** Sub-project 1 (`BattleCore` + `AscendantGame` battle prototype) and Slice 2A (`feat/combat-audio-vfx` merged on `main`)
- **Status:** Drafted from approved brainstorming sections, pending written-spec review

## 1. Goal & Scope

Replace the static primitive combatant figures in `L_BattleArena` with articulated skeletal characters, attached signature hero weapons, smooth crossfaded combat animations, and beat-warped strike choreography whose weapon swings reach their contact frame right on `Beat.TargetTime`—while keeping every mesh, weapon, and animation clip data-driven for 1-click UE5 Mannequin or Fab character replacement.

### In Scope (Slice 2B)
- `UCombatantAnimSet` DataAsset (`USkeletalMesh` + `TMap<EBattleAnimCue, FBattleAnimClipSpec>` with per-clip `ImpactNormalizedTime` and automatic cue fallbacks) plus weapon attachment fields (`WeaponMesh`, `WeaponSocketName`, `WeaponRelativeTransform`, `WeaponTint`) on `FCombatantVisualSpec`.
- Pure-C++ `FBattleAnimPlanner` (`UObject`-free): maps combatant state, movement (`RunForward`, `ReturnHome`), battle events, hit-stop holds, and real-time `StrikeClock` elapsed time into `(ActiveCue, ActiveNormalizedTime, PreviousCue, PreviousNormalizedTime, BlendAlpha)` with pre-beat windup warping (`0.0 -> ImpactNormalizedTime` arriving at `Beat.TargetTime`).
- Pure-C++ `UBattleAnimInstance` (`UAnimInstance` + `FBattleAnimInstanceProxy` overriding `Evaluate`) sampling and crossfading any `UAnimSequence` clips in C++ with zero `AnimBlueprint` (`ABP_*`) graph assets.
- `ABattleCombatantActor` skeletal + `weapon_r` socket weapon integration, dynamic `M_Greybox` tint/hit-flash/Ascension emissive material updates across skeletal and weapon meshes, strong `UPROPERTY(Transient)` GC rooting, and automatic fallback to primitive geometry when no skeletal mesh is configured.
- Reproducible asset generation in `scripts/seed-content.sh`: pure-Python binary glTF 2.0 (`.glb`) synthesis (`Content/Python/synth_battle_skeletal.py`) generating 3 articulated starter rigs (`Humanoid`, `Brute`, `Wisp`), full keyframed animation sets, and 3 signature hero weapons (`Broadblade`, `RapierLance`, `Warhammer`), imported headlessly via UE 5.8 Interchange into `/Game/Characters/*` and `/Game/Weapons/*` and wired onto all 3 prologue heroes and 3 enemies.

### Out of Scope (Deferred to Slice 2C)
- Multi-shot Sequencer Ascension transformation cinematics and Lumen/Nanite architectural arena art (**Slice 2C**).
- Cloth simulation, facial morph targets, IK foot placement on uneven terrain, and root-motion world translation (world translation continues to be driven cleanly by `ABattleCombatantActor`'s deterministic slide/lunge math).

## 2. Constraints

- **100% original IP:** All generated skeletal proportions, meshes, weapon silhouettes, keyframe curves, and identifiers are original.
- **BattleCore untouched:** `BattleCore` remains `Core`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero skeletal or animation concepts.
- **Zero Blueprint graphs:** Animation playback and pose crossfading run entirely in C++ (`UBattleAnimInstance` / `FBattleAnimInstanceProxy` in `AscendantGame`) with `bWarningsAsErrors = true` preserved.
- **Real-time beat sync + hit-stop crispness:** Pre-beat windup cursors read `FBattleFlow::GetStrikeElapsed(Director->GetNow())` (the undilated real-time strike clock) so every swing's `ImpactNormalizedTime` aligns with `Beat.TargetTime`. During combatant hit-stop (`CustomTimeDilation == 0.05f` for `0.08 s` Perfect / `0.05 s` Good), contact poses hold crisply before smoothly warping into the next beat's windup.
- **Headless / null-asset resilience:** Running with `-nosound -nullrhi` (`scripts/test.sh`) or with null/partial `UCombatantAnimSet` slots produces zero crashes, zero log warnings (`bElevateLogWarningsToErrors = true`), and zero per-frame `UObject` allocations.

## 3. Architecture

```mermaid
flowchart LR
  subgraph Pure["Pure C++ Planner (UObject-free)"]
    AP["FBattleAnimPlanner"]
  end
  subgraph Data["DataAssets"]
    Set["UCombatantAnimSet"]
    Vis["FCombatantVisualSpec + Weapon"]
  end
  subgraph Runtime["AscendantGame Runtime"]
    Dir["ABattleDirector"]
    Actor["ABattleCombatantActor + WeaponMeshComp"]
    Anim["UBattleAnimInstance + FBattleAnimInstanceProxy"]
  end
  Dir --> Actor --> AP
  Set & Vis --> Actor --> Anim
  AP --> Anim
```

### 3.1 Data Layer (`Public/Data/CombatantAnimSet.h` & `BattleDefinitions.h`)
- `EBattleAnimCue` (`uint8` `UENUM`):
  - Looping states: `Idle`, `AscendedIdle`, `RunForward`, `DefendLoop`, `VictoryLoop`.
  - One-shot & beat-warped actions: `ReturnHome`, `SlashA`, `SlashB`, `StrikeFinisher`, `DialSlash`, `WhiffRecoil`, `EnemyAttack`, `EnemyHeavyAttack`, `CounterAttack`, `EnemyBuff`, `HitLight`, `HitHeavy`, `AscendTransform`, `DefeatCollapse`.
- `FBattleAnimClipSpec` (`USTRUCT`):
  - `UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UAnimSequence> Sequence;`
  - `UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.05", ClampMax="0.95")) float ImpactNormalizedTime = 0.45f;` (normalized `[0..1]` contact frame for attack clips).
- `UCombatantAnimSet` (`UPrimaryDataAsset`):
  - `TSoftObjectPtr<USkeletalMesh> SkeletalMesh;`
  - `TMap<EBattleAnimCue, FBattleAnimClipSpec> Clips;`
  - Fallback resolution (`ResolveClip(EBattleAnimCue InCue, float& OutImpactNormalizedTime) const`):
    - `AscendedIdle -> Idle`
    - `SlashB / StrikeFinisher / DialSlash -> SlashA`
    - `EnemyHeavyAttack / CounterAttack -> EnemyAttack -> SlashA`
    - `HitHeavy -> HitLight`
    - `RunForward / ReturnHome / DefendLoop / VictoryLoop / EnemyBuff / AscendTransform / WhiffRecoil -> Idle` (when optional clips are omitted on a minimal custom rig).
- `FCombatantVisualSpec` extensions (`BattleDefinitions.h`):
  - `TSoftObjectPtr<UCombatantAnimSet> AnimSet;` (takes precedence when set; legacy `SkeletalMesh` + `IdleAnimation` remain supported as a minimal fallback).
  - `TSoftObjectPtr<UStaticMesh> WeaponMesh;`
  - `FName WeaponSocketName = TEXT("weapon_r");`
  - `FTransform WeaponRelativeTransform = FTransform::Identity;`
  - `FLinearColor WeaponTint = FLinearColor(0.78f, 0.80f, 0.85f);`

### 3.2 Pure-C++ Choreography & Beat Warping (`FBattleAnimPlanner`)
- Outputs `FBattleAnimPoseSample`:
  - `EBattleAnimCue ActiveCue = EBattleAnimCue::Idle;`
  - `float ActiveNormalizedTime = 0.0f;` (`[0..1]`)
  - `bool bActiveLooping = true;`
  - `EBattleAnimCue PreviousCue = EBattleAnimCue::Idle;`
  - `float PreviousNormalizedTime = 0.0f;`
  - `float BlendAlpha = 1.0f;` (`0.0 = Previous`, `1.0 = Active`; advances over `CrossfadeDuration`, default `0.08f` s on combat actions, `0.14f` s returning to `Idle`).
- **Chain Strike Beat-Warped State Machine:**
  1. **Dash-In (`ChainStrikeBegan`):** Plays `RunForward` while `DisplayTime < DashEndTime` (`0.25 s`, clamped `<= Beat[0].TargetTime - 0.15 s`).
  2. **Pre-Beat Windup (`BeatIndex = 0 .. NumBeats - 1`):**
     - Clip selection: `StrikeFinisher` when `BeatIndex == NumBeats - 1 && NumBeats >= 2`, else alternates `SlashA` (even `BeatIndex`) and `SlashB` (odd `BeatIndex`).
     - Maps `DisplayTime` in `[WindupStartTime, Beat.TargetTime]` linearly onto `[0.0f, ImpactNormalizedTime]` so the weapon reaches the contact frame at `DisplayTime == Beat.TargetTime` regardless of beat cadence. If the player waits slightly past `Beat.TargetTime` inside the late Good window before pressing, the pose holds/eases slightly (`ImpactNormalizedTime .. min(ImpactNormalizedTime + 0.06f, 0.95f)`) under tension until judged.
  3. **Beat Judgment (`OnBeatJudged`):**
     - `Perfect` / `Good`: snaps cursor to `max(Current, ImpactNormalizedTime)`. During hit-stop (`bInHitStop == true`), cursor holds at the contact frame so impact silhouette locks on screen. Once hit-stop ends:
       - If another beat follows (`BeatIndex + 1 < NumBeats`), `WindupStartTime` sets to current `DisplayTime` (clamped `<= NextBeat.TargetTime - 0.12 s`) and crossfades (`0.06 s`) into Beat `BeatIndex + 1`'s windup!
       - If final beat, plays the remaining follow-through `[ImpactNormalizedTime -> 1.0f]` over `0.28 s`.
     - `Miss`: immediately crossfades (`0.06 s`) into `WhiffRecoil` (`0.32 s` one-shot).
  4. **Counter Retaliation:** When a Counter Beat is missed, the defending enemy plays `CounterAttack` (`0.35 s` one-shot) on its retaliation action while the hero plays `HitLight`/`HitHeavy`.
- **Ascended Strike (Dial) Choreography:**
  - Plays `RunForward` (`0.25 s`) into `AscendedIdle`; each `DialJudged(bHit = true)` triggers a crisp `0.22 s` swing (`StrikeFinisher` on final `MaxPresses` hit, else alternating `DialSlash` / `SlashB`), holding contact during hit-stop; `DialJudged(bHit = false)` triggers `WhiffRecoil`.
- **Non-Strike States & Reactions:**
  - `ReturnHome(Duration)` -> `ReturnHome` clip -> crossfades to `AscendedIdle` (if `bIsAscended`) or `Idle`.
  - `Defended` -> `DefendLoop` until cleared on next `TurnStarted` (while keeping the subtle blue `DefendAura` Niagara effect from Slice 2A; when skeletal mode is active, the grey-box `ShieldMesh` cube stays hidden so the character's skeletal guard stance + weapon + Niagara aura read cleanly).
  - `PlayLunge` (enemy turn) -> `EnemyHeavyAttack` (for `StrongAttack`) or `EnemyAttack` (for `BasicAttack`); `EnemyBuffed` -> `EnemyBuff`.
  - `PlayHitReaction(bHeavy)` -> `HitHeavy` or `HitLight` (pausing advancement while `HitStopRemaining > 0.0f`), then returning to `DefendLoop` / `AscendedIdle` / `Idle`.
  - `SetAscended(true)` -> plays `AscendTransform` (`0.85 s`) then loops `AscendedIdle`.
  - `PlayVictory()` -> loops `VictoryLoop` (disabling the primitive vertical sine bounce when skeletal mode is active).
  - `PlayDefeat()` -> plays and clamps at `1.0f` of `DefeatCollapse` (disabling the primitive `-85°` rigid pitch tip-over and keeping the defeated body visible on the arena floor until battle end/restart instead of hiding the actor!).

### 3.3 C++ Pose Evaluator (`UBattleAnimInstance` + `ABattleCombatantActor`)
- `UBattleAnimInstance` (`Public/Animation/BattleAnimInstance.h`):
  - Subclasses `UAnimInstance` with a custom `FBattleAnimInstanceProxy : public FAnimInstanceProxy`.
  - Game-thread `SetPoseRequest(UAnimSequenceBase* InActiveSeq, float InActiveTimeSeconds, bool bInActiveLooping, UAnimSequenceBase* InPrevSeq, float InPrevTimeSeconds, float InBlendAlpha)` copies plain pointers/floats into the proxy during `PreUpdate`.
  - Worker-thread `FBattleAnimInstanceProxy::Evaluate(FPoseContext& Output)`:
    - Resets to ref pose (`Output.ResetToRefPose()`) when `ActiveSeq == nullptr` or skeleton compatibility mismatches (`!ActiveSeq->GetSkeleton()->IsCompatibleForEditor(...)` / runtime `IsCompatibleMesh`), preventing crashes if a mismatched clip is ever assigned.
    - Evaluates `ActiveSeq->GetAnimationPose(ActivePoseData, FAnimExtractContext(static_cast<double>(ActiveTimeSeconds), false, FDeltaTimeRecord(), bActiveLooping))`.
    - When `BlendAlpha < 0.999f` and `PrevSeq` is valid/compatible, evaluates `PrevSeq` into a stack `FCompactPose`/`FBlendedCurve`/`UE::Anim::FStackAttributeContainer` and blends via `FAnimationRuntime::BlendTwoPosesTogether(PrevPoseData, ActivePoseData, 1.0f - BlendAlpha, ActivePoseData)`.
- `ABattleCombatantActor` updates:
  - Adds `UPROPERTY(VisibleAnywhere, Category="Visual") TObjectPtr<UStaticMeshComponent> WeaponMeshComp;` attached to `SkeletalComp` at `Visual.WeaponSocketName` (when the socket/bone exists on `SkeletalComp`, else `VisualRoot`).
  - Stores `UPROPERTY(Transient)` strong references (`LoadedAnimSet`, `LoadedSkeletalMesh`, `LoadedWeaponMesh`, `PreloadedClips`) so UE's 60 s GC never evicts skeletal meshes or `UAnimSequence` clips mid-battle.
  - Applies dynamic `M_Greybox` `UMaterialInstanceDynamic` instances across all material slots of `SkeletalComp` and `WeaponMeshComp` so character tint, hit-flash, and Ascension gold emissive glow work identically to Slice 1/2A.
  - Exposes `SyncStrikeAnimation(const FBattleFlow& InFlow, double InNowSeconds)` called from `ABattleDirector::Tick` while `Striking` (and routes `ChainStrikeBegan`, `AscendedStrikeBegan`, `BeatJudged`, `DialJudged`, `CounterBeatScheduled`, `EnemyActionChosen`, `EnemyBuffed` from `ABattleDirector::HandleFlowEvent`).

## 4. Reproducible `.glb` Skeletal & Weapon Seed (`scripts/seed-content.sh`)

- `Content/Python/synth_battle_skeletal.py`:
  - Pure Python 3 (`json`, `struct`, `math`, `os`) writing deterministic binary glTF 2.0 (`.glb`) files into `Intermediate/SkeletalSeed/` (untracked):
    - Standard 21-bone hierarchy (`root`, `pelvis`, `spine_01`, `spine_02`, `neck_01`, `head`, `clavicle_l`, `upperarm_l`, `lowerarm_l`, `hand_l`, `clavicle_r`, `upperarm_r`, `lowerarm_r`, `hand_r`, `weapon_r`, `thigh_l`, `calf_l`, `foot_l`, `thigh_r`, `calf_r`, `foot_r`) with smooth rigid/blended bone weights (`JOINTS_0`, `WEIGHTS_0`) and normals:
      - `Humanoid.glb`: proportioned armored warrior silhouette + 19 keyframed `30 fps` combat animations (`Idle`, `AscendedIdle`, `RunForward`, `ReturnHome`, `SlashA`, `SlashB`, `StrikeFinisher`, `DialSlash`, `WhiffRecoil`, `EnemyAttack`, `EnemyHeavyAttack`, `CounterAttack`, `EnemyBuff`, `HitLight`, `HitHeavy`, `DefendLoop`, `AscendTransform`, `VictoryLoop`, `DefeatCollapse`).
      - `Brute.glb`: wide-shouldered juggernaut silhouette + enemy combat animation set (`Idle`, `RunForward`, `ReturnHome`, `EnemyAttack`, `EnemyHeavyAttack`, `CounterAttack`, `EnemyBuff`, `HitLight`, `HitHeavy`, `DefeatCollapse`, `VictoryLoop`).
      - `Wisp.glb`: levitating crystalline core + articulated wing-shards + wisp animation set (`Idle`, `RunForward`, `ReturnHome`, `EnemyAttack`, `CounterAttack`, `EnemyBuff`, `HitLight`, `HitHeavy`, `DefeatCollapse`, `VictoryLoop`).
    - 3 static weapon `.glb` meshes centered at grip origin (`+Z` / `+X` blade alignment matching `weapon_r`):
      - `SM_Weapon_Broadblade.glb` (Rhen)
      - `SM_Weapon_RapierLance.glb` (Iselle)
      - `SM_Weapon_Warhammer.glb` (Brannoc)
- `Content/Python/seed_battle_content.py`:
  - Generates `.glb` files via `synth_battle_skeletal.generate_all(...)` and imports them idempotently into `/Game/Characters/Humanoid/`, `/Game/Characters/Brute/`, `/Game/Characters/Wisp/`, and `/Game/Weapons/` via UE 5.8 Interchange (`UAutomatedAssetImportData` with `bReplaceExisting = True`), assigning `/Game/Greybox/M_Greybox` onto imported mesh material slots.
  - Creates/updates `/Game/Battle/AnimSets/DA_AnimSet_Humanoid`, `DA_AnimSet_Brute`, and `DA_AnimSet_Wisp` (`UCombatantAnimSet`) with calibrated `ImpactNormalizedTime` per strike clip.
  - Links `DA_AnimSet_Humanoid` + signature weapons onto `DA_Hero_Rhen`, `DA_Hero_Iselle`, and `DA_Hero_Brannoc`, and links `DA_AnimSet_Humanoid` / `DA_AnimSet_Brute` / `DA_AnimSet_Wisp` onto `DA_Enemy_HuskSentry`, `DA_Enemy_IronhideBrute`, and `DA_Enemy_MirrorWisp` (`SEED OK`).

## 5. Error Handling & Edge Cases

- **Missing `AnimSet` / partial clips / mismatched skeleton:** Unset `AnimSet` falls back cleanly to legacy `SkeletalMesh`+`IdleAnimation` or procedural primitive meshes; missing optional `EBattleAnimCue` clips fall back through `UCombatantAnimSet::ResolveClip`; incompatible skeletons fall back to ref pose in `FBattleAnimInstanceProxy::Evaluate` with zero crashes or warnings.
- **Headless `-nullrhi` execution:** `UBattleAnimInstance`, `ABattleCombatantActor`, and `WeaponMeshComp` guard null worlds/components and run cleanly in `-nullrhi -nosound` without emitting `LogSkeletalMesh` or `LogAnimation` warnings.
- **Rapid beat chains & early/late presses:** `WindupStartTime` for Beat `i + 1` is clamped to `<= NextBeat.TargetTime - 0.12 s` so even after a late-Good press + `0.05 s` hit-stop on a fast `0.42 s` chain (`Iselle`), Beat `i + 1`'s windup still converges smoothly onto `ImpactNormalizedTime` at `NextBeat.TargetTime`.
- **Target death mid-chain / battle restart:** `ChainStrikeEnded` / `AscendedStrikeEnded` immediately transitions the striker into `ReturnHome -> Idle`; `RestartBattle` / `EndPlay` clears preloaded references and destroys combatant + weapon components cleanly.

## 6. Testing & Verification

- **`BattleAnimPlannerTests.cpp` (`Ascendant.Game.Anim.Planner`):**
  - Verifies pre-beat windup normalized cursor reaches exact `ImpactNormalizedTime` at `Beat.TargetTime` across both fast (`0.42 s`) and heavy (`0.70 s`) chains.
  - Verifies `SlashA` / `SlashB` alternation and `StrikeFinisher` selection on final beat, hit-stop pose hold, `WhiffRecoil` on `Miss`, enemy `CounterAttack` on missed Counter Beat, `DialSlash` progression, `DefendLoop` / `AscendTransform` / `AscendedIdle` / `VictoryLoop` / `DefeatCollapse` transitions, and crossfade `BlendAlpha` progression.
- **`CombatantAnimSetTests.cpp` (`Ascendant.Game.Data.AnimSet`):**
  - Verifies `UCombatantAnimSet` clip storage, `ImpactNormalizedTime` clamping, null-slot safety, and fallback chain (`SlashB -> SlashA`, `AscendedIdle -> Idle`, `HitHeavy -> HitLight`).
- **`BattleAnimWorldTests.cpp` (`Ascendant.Game.Battle.AnimWorld`):**
  - Verifies `ABattleCombatantActor` spawns `UBattleAnimInstance` and attaches `WeaponMeshComp` to `weapon_r`, preserves GC-rooted assets, updates pose cues across a simulated `ABattleDirector` Chain Strike + Defend + Defeat in `-nullrhi` with zero warnings, and keeps primitive fallback working when `AnimSet` is null.
- **`BattleContentTests.cpp` (`Ascendant.Game.Content`):**
  - Verifies `DA_AnimSet_Humanoid`, `DA_AnimSet_Brute`, `DA_AnimSet_Wisp`, all 3 `SKM_*` skeletal meshes (`weapon_r` bone present on `SKM_Humanoid`), all 3 `SM_Weapon_*` static meshes, and all required `UAnimSequence` clips load and resolve on `DA_Encounter_Prologue`'s 3 heroes and 3 enemies.
- **Manual Editor Playtest Additions (`docs/playtest/battle-prototype-checklist.md`):**
  - Visual verification in `L_BattleArena` that all 6 combatants animate smoothly, hero weapons (`Broadblade`, `RapierLance`, `Warhammer`) swing into contact right as the beat ring meets the target circle, hit-stop freezes contact poses cleanly, defeated enemies collapse on the floor rather than tipping like rigid statues, and frame time holds 60 fps.
