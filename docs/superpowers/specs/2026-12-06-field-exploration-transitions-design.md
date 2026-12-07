# Ascendant — Slice 3B Design Spec: 3D Field Exploration (`L_SanctumApproach`) & Seamless Field ↔ Battle Transitions

**Date:** 2026-12-06  
**Milestone:** Sub-Project 3, Slice 3B  
**Branch:** `feat/field-exploration-transitions` (branched from `main` at `327c23a`)  
**Target Engine:** Unreal Engine 5.8.4 (C++20, Zero Blueprint Graphs, Zero New Plugins)

---

## 1. Purpose & Goals

Transform **Ascendant** from a battle-arena-only campaign loop into a playable third-person 3D JRPG exploration-and-combat vertical slice:

1. **Playable 3D Sanctum Approach (`L_SanctumApproach`):** Players start in a dramatic three-terrace Lumen/Nanite astral ruin promenade (`Sanctuary Forecourt` → `Outer Steps` → `Shattered Colonnade` → `Inner Sanctum Dais`) controlling **Rhen** in third-person with smooth orbit camera, sprint, and zero-`AnimBlueprint` C++ skeletal animation (`Anim_Idle` ↔ `Anim_RunForward`).
2. **Hybrid Encounter Design (Visible Milestone Guardians + Overhead Threat Sigil):**
   - **3 Visible Milestone Guardians** stationed on escalating Sanctum terraces (`Ashen Sentinel`, `Obsidian Juggernaut`, `Astral Archon`) provide unmistakable 3D world landmarks and tactical approach/avoidance.
   - **Overhead Threat Sigil** floating above Rhen's head (and mirrored in an accessible HUD badge) escalates deterministically with walking distance inside hostile terraces (`Safe` → `Low` Sapphire → `Rising` Amber → `Imminent` Pulsing Crimson) to trigger roaming Sanctum skirmishes for XP & Chain Strike Mastery farming.
3. **Meaningful Exploration Interactables:**
   - **Sanctum Rest Shrine** in the safe Forecourt (full 100% HP recovery, Threat Sigil reset, and quick Camp/Save access).
   - **3 Supply Reliquaries (Chests)** tucked in side alcoves granting consumables into the 32-item Pouch, protected against pouch overflow so no loot is ever lost.
4. **Seamless Field ↔ Battle Transitions & SaveGame v2:**
   - Engaging a guardian or hitting `Imminent` Threat triggers a crisp `0.55 s` dramatic camera zoom + audio swell + golden-white flash transition into `L_BattleArena`, coordinated by `UAscendantCampaignSubsystem` (`UGameInstanceSubsystem`).
   - Victory returns Rhen to his exact pre-battle field transform (with the milestone guardian cleared and a `2.5 s` encounter grace window); Defeat or Retreat returns Rhen safely to the Sanctum Rest Shrine.
   - `UAscendantSaveGame` upgrades to **v2** (persisting field location/yaw, opened reliquaries, cleared guardians, and Threat meter) with seamless **v1 → v2** migration.
5. **100% Isolation for Existing Battle Tests & `ArenaE2E`:**
   - `BattleCore` remains untouched (`Core`-only, `bUseUnity = false`).
   - `L_BattleArena` stays directly launchable with its own per-map `AAscendantBattleGameMode`, keeping all `267` existing `Ascendant.*` specs and `ArenaE2E.AutoPlay.FullBattle` completely isolated.

---

## 2. Hard Constraints & IP Discipline

- **100% Original IP:** Zero names, locations, UI copy, items, or visual terminology from *The Legend of Dragoon* or any existing game. Original terminology: `Sanctum Approach`, `Sanctuary Forecourt`, `Outer Steps`, `Shattered Colonnade`, `Inner Sanctum Dais`, `Threat Sigil`, `Sanctum Rest Shrine`, `Supply Reliquary`.
- **`BattleCore` Purity:** Zero changes to `Source/BattleCore/`. All Slice 3B field threat math, spatial layout, actors, widgets, and transitions live cleanly inside `Source/AscendantGame/`.
- **Zero Blueprint Graphs & Zero New Plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` unchanged. All character animation uses the existing pure-C++ `UBattleAnimInstance` (`SetPoseRequest`); all UI is constructed in C++ UMG.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true`; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots on dynamically loaded assets/widgets, zero `-Wshadow`, zero `UE_DEPRECATED`).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, and always delete test `.sav` files on teardown.
- **Repository & LFS Hygiene:** `Intermediate/` and `Saved/` remain untracked; all `.uasset`/`.umap` files are tracked via Git LFS; Python content seeding (`scripts/seed-content.sh`) is idempotent across repeated runs with zero timestamp churn on untouched assets.

---

## 3. Architecture Overview (Approach 1: Dual-Map Clean Travel)

```
┌────────────────────────────────────────────────────────────────────────────┐
│                   UAscendantCampaignSubsystem (GameInstance)               │
│  • FCampaignState (Party XP/Lv/HP/SP/Chains/Mastery, Pouch, Cleared)       │
│  • FFieldWorldState (Location, Yaw, OpenedReliquaries, DefeatedGuardians,  │
│                      ThreatMeter)                                          │
│  • FFieldReturnContext (bActiveFieldEncounter, bPendingReturnToField,      │
│                         GuardianId, EncounterIndex, PreBattleTransform)    │
│  • UAscendantSaveGame v2 (3 slots, v1 → v2 automatic migration)            │
└──────────────┬───────────────────────────────────────────────┬─────────────┘
               │ BeginFieldEncounter()                         │ CompleteFieldReturn()
               │ OpenLevel(/Game/Maps/L_BattleArena)           │ OpenLevel(/Game/Maps/L_SanctumApproach)
               ▼                                               │
┌──────────────────────────────────────┐    ┌──────────────────┴───────────────────────┐
│   L_SanctumApproach.umap             │    │   L_BattleArena.umap                     │
│   WorldSettings: AscendantFieldGM    │    │   WorldSettings: AscendantBattleGM       │
│  • AFieldSanctumStage (Nanite/Lumen) │    │  • ABattleArena (unchanged at origin)    │
│  • AFieldHeroCharacter (Rhen + 3D    │    │  • ABattleDirector + LS_Ascend_*         │
│    Threat Sigil + Orbit Camera)      │    │  • ABattlePlayerController:              │
│  • AFieldShrineActor (Forecourt)     │    │      - Victory -> "Return to Sanctum"    │
│  • 3× AFieldReliquaryActor (Chests)  │    │      - Defeat  -> "Return to Shrine"     │
│  • 3× AFieldGuardianActor (Patrols)  │    │      - Options -> "Retreat to Sanctum"   │
│  • AFieldPlayerController +          │    │  (Direct launch / ArenaE2E sees          │
│    UFieldHUDWidget (+ Camp/Options)  │    │   HasActiveFieldEncounter() == false)    │
└──────────────────────────────────────┘    └──────────────────────────────────────────┘
```

### Startup Map & WorldSettings Isolation

- **`Config/DefaultEngine.ini`:**
  - `GameDefaultMap=/Game/Maps/L_SanctumApproach.L_SanctumApproach`
  - `EditorStartupMap=/Game/Maps/L_SanctumApproach.L_SanctumApproach`
  - `GlobalDefaultGameMode=/Script/AscendantGame.AscendantBattleGameMode` *(preserved so all existing headless tests booting `/Engine/Maps/Entry` continue receiving `AAscendantBattleGameMode`)*.
- **Per-Map `WorldSettings->DefaultGameMode` (seeded by `Content/Python/seed_battle_content.py`):**
  - `/Game/Maps/L_SanctumApproach` explicitly sets `WorldSettings->DefaultGameMode = AAscendantFieldGameMode::StaticClass()`.
  - `/Game/Maps/L_BattleArena` explicitly sets `WorldSettings->DefaultGameMode = AAscendantBattleGameMode::StaticClass()`.
- **`AAscendantFieldGameMode` URL Option:** Respects `?NoField` so automated world-creation tests can spawn isolated actors without auto-spawning the full level stage.

---

## 4. Section 1 — `L_SanctumApproach` 3D Environment, Modular Meshes & Field Actors

### 4.1 Pure-C++ `FFieldSanctumLayout` (`Source/AscendantGame/Public/Field/FieldSanctumLayout.h`)

A deterministic, `UObject`-free layout builder describing the ~140 m north-south promenade along `+X` (`Y = 0` centerline):

| Terrace / Zone | `ZoneId` | X Span (`cm`) | Floor Z (`cm`) | Hostile? | Encounter Tier | Threat Trigger Distance |
|---|---|---|---|---|---|---|
| **Sanctuary Forecourt** | `SanctuaryForecourt` | `-800 .. 2200` | `0` | No (Safe) | `INDEX_NONE` | — |
| **Outer Steps** | `OuterSteps` | `2200 .. 6800` | `0 → 240` | Yes | `0` (`OuterSteps`) | `2800 cm` |
| **Shattered Colonnade** | `ShatteredColonnade` | `6800 .. 10800` | `240 → 480` | Yes | `1` (`ColonnadeWardens`) | `2400 cm` |
| **Inner Sanctum Dais** | `InnerSanctumDais` | `10800 .. 14200` | `480` | Yes | `2` (`ShatteredDaisVanguard`) | `2400 cm` |

- **Elevation Profile:**
  - Forecourt slab (`X = -600 .. 2200`, width `2200 cm`, `Z = 0`).
  - Staircase 1 (`X = 2200 .. 3160`, `960 cm` run rising `0 → 240 cm`, slope `14°`, smooth ramp collision).
  - Outer Steps terrace (`X = 3160 .. 6800`, width `2000 cm`, `Z = 240`), with side alcove at `(4900, +900, 240)` for Reliquary 2.
  - Staircase 2 (`X = 6800 .. 7760`, `960 cm` run rising `240 → 480 cm`, slope `14°`, smooth ramp collision).
  - Shattered Colonnade bridge (`X = 7760 .. 10800`, width `1600 cm`, `Z = 480`), with side overlook at `(9300, -860, 480)` for Reliquary 3.
  - Inner Sanctum Dais (`X = 12200, Y = 0, Z = 480`, centered `SM_Arena_Dais` + `SM_Arena_RuneRing` encircled by monoliths and braziers).
- **Deterministic Landmark Spawns:**
  - **Shrine Spawn (Default Player Spawn):** `(300, 0, 92)` facing `+X` (`Yaw = 0°`), right in front of the **Sanctum Rest Shrine** at `(900, 0, 0)`.
  - **3 Supply Reliquaries:**
    1. `Reliquary_Forecourt` at `(1350, -780, 0)` → `2× SunleafTonic`
    2. `Reliquary_Colonnade` at `(4900, 880, 240)` → `2× CinderDraught`
    3. `Reliquary_Overlook` at `(9300, -840, 480)` → `1× StarwellElixir`, `1× DawnsparkBalm`
  - **3 Visible Milestone Guardians:**
    1. `Guardian_OuterSteps` (`EncounterIndex = 0`, `DA_Enemy_AshenSentinel`, `SKM_Humanoid` + `SM_Weapon_Broadblade`): patrols between `(5100, -340, 240)` and `(5100, +340, 240)`.
    2. `Guardian_ColonnadeWardens` (`EncounterIndex = 1`, `DA_Enemy_ObsidianJuggernaut`, `SKM_Brute`): patrols between `(9150, -280, 480)` and `(9150, +280, 480)`.
    3. `Guardian_AstralVanguard` (`EncounterIndex = 2`, `DA_Enemy_AstralArchon`, `SKM_Wisp`): patrols between `(12200, -320, 480)` and `(12200, +320, 480)`.
  - **Architectural Framing:** Reuses `SM_Arena_Column`, `SM_Arena_BrokenArch`, `SM_Arena_Balustrade`, `SM_Arena_Brazier`, `SM_Arena_Monolith`, `SM_Arena_Dais`, and `SM_Arena_RuneRing` via `UInstancedStaticMeshComponent`s, plus full Lumen directional sun, sky light, sky atmosphere, exponential height fog, warm brazier point lights, and an unbound post-process volume tuned to match the Astral Sanctum twilight aesthetic.
  - **Fallback Roaming Encounter Tier Rule:** When Threat hits `1.0` inside a terrace whose `EncounterIndex` is not yet unlocked in `FCampaignState`, the encounter falls back to the highest unlocked encounter index (`0..EncounterIndex`) so exploring ahead before clearing an earlier guardian never fails or softlocks.

### 4.2 New Modular Python-Synthesized Field Meshes (`Content/Python/synth_field_props.py`)

Four deterministic GLB meshes synthesized with exact unit outward geometric normals (`dot > 0.999`), flat-shaded beveled silhouettes, `Z = 0` ground bases, Nanite enabled on import, and existing `M_Arena_Stone` / `M_Arena_TrimGold` / `M_Arena_RuneEmissive` material slot assignments:

| Asset Path | Dimensions | Purpose |
|---|---|---|
| `/Game/Environment/AstralSanctum/SM_Field_Walkway` | `1200 × 1200 × 80 cm` (`Z = -80..0`) | Modular beveled stone causeway / terrace floor slab with inlaid rune trim & blocking box collision |
| `/Game/Environment/AstralSanctum/SM_Field_Staircase` | `960 × 1200 × 240 cm` (`Z = 0..240`) | 12-step ceremonial stone stair flight connecting terrace elevations with smooth walkable ramp collision (`UCX` / complex-as-simple ramp) |
| `/Game/Environment/AstralSanctum/SM_Field_Reliquary` | `110 × 75 × 85 cm` (`Z = 0..85`) | Faceted gilded astral chest with carved stone plinth, gold bands, and top rune crystal |
| `/Game/Environment/AstralSanctum/SM_Field_ThreatSigil` | `28 × 28 × 44 cm` (centered) | Faceted octahedral crystal diamond rendered above Rhen's head with dynamic emissive color & bob/pulse animation |

Verified by a new Python unit test suite: `Content/Python/test_synth_field_props.py`.

### 4.3 Field Actors & Character (Zero Blueprints)

- **`IFieldInteractable` (`Source/AscendantGame/Public/Field/FieldInteractable.h`):**
  - Pure C++ interface (`UInterface`) with `GetInteractPrompt() const`, `CanInteract() const`, `GetInteractLocation() const`, and `ExecuteInteract(AFieldPlayerController* InController)`.
- **`AFieldHeroCharacter` (`ACharacter`):**
  - Capsule (`Radius = 42`, `HalfHeight = 90`), `UCharacterMovementComponent` (`MaxWalkSpeed = 420 cm/s`, sprint `660 cm/s`, `bOrientRotationToMovement = true`, `RotationRate = 540°/s`, `MaxStepHeight = 45 cm`, `SetWalkableFloorAngle(45.0f)`).
  - Loads `DA_Hero_Rhen` → `DA_AnimSet_Humanoid` (`SKM_Humanoid` + `UBattleAnimInstance`, crossfading `Anim_Idle` ↔ `Anim_RunForward` based on horizontal speed) and attaches `SM_Weapon_Broadblade` to the hand/back socket with `UPROPERTY(Transient)` GC roots.
  - `USpringArmComponent` (`TargetArmLength = 420 cm`, `SocketOffset = (0, 0, 75)`, `bUsePawnControlRotation = true`, `bDoCollisionTest = true`, smooth camera lag) + `UCameraComponent` (supports transient zoom/Dutch-roll override during the `0.55 s` battle-engage transition).
  - **Overhead 3D Threat Sigil (`UStaticMeshComponent` + `UMaterialInstanceDynamic`):** Attached at `(0, 0, 225 cm)` above Rhen's feet. Smoothly interpolates emissive color and bob/spin speed by `EFieldThreatTier`:
    - `Safe`: hidden (scale `0`)
    - `Low`: calm Sapphire `(0.20, 0.62, 1.00)`, gentle bob (`1.2 rad/s`)
    - `Rising`: warm Amber `(1.00, 0.72, 0.16)`, faster spin (`2.8 rad/s`)
    - `Imminent`: pulsing Crimson `(1.00, 0.18, 0.16)`, intense pulse (`6.5 rad/s`, `1.0x → 1.32x` scale)
  - Exposes `SetMovementFrozen(bool)` for modals and battle-engage transitions.
- **`AFieldGuardianActor` (`AActor`, implements `IFieldInteractable`):**
  - Configured with `FName GuardianId`, `int32 EncounterIndex`, `FText DisplayName`, `FVector PatrolStart`, `FVector PatrolEnd`, `float PatrolSpeed = 160 cm/s`, `float SightRadius = 750 cm`, `float EngageRadius = 190 cm`.
  - Loads enemy visual definition (`UCombatantDefinition` → `UCombatantAnimSet` + `UBattleAnimInstance` driving `Idle`/`RunForward`, plus optional weapon mesh + greybox fallback).
  - Patrols smoothly between `PatrolStart` and `PatrolEnd`; when Rhen enters `SightRadius` (and is not in post-battle grace or modal), turns toward Rhen, shifts an emissive alert halo to crimson, and advances toward Rhen up to `MaxChaseOffset = 900 cm` from its patrol anchor.
  - Entering `EngageRadius` (or pressing `Interact` within `260 cm`) triggers the milestone battle!
  - `SetDefeatedState(bool bInDefeated)` hides and disables collision cleanly when `DefeatedGuardians.Contains(GuardianId)`.
- **`AFieldShrineActor` (`AActor`, implements `IFieldInteractable`):**
  - Renders an ornate luminous astral brazier/rune plinth (`SM_Arena_Brazier` + `SM_Arena_RuneRing` scaled `0.18x` + sapphire `UPointLightComponent`).
  - `ExecuteInteract`: calls `Sub->RestAtCamp()`, resets `ThreatModel` to `0.0f` (`Safe`), plays heal sound/VFX shimmer, displays a status toast (`Sanctum Shrine restored full HP`), and refreshes the Field HUD party strip.
- **`AFieldReliquaryActor` (`AActor`, implements `IFieldInteractable`):**
  - Configured with `FName ReliquaryId` and `TArray<FBattleInventorySlot> Contents`.
  - Renders `SM_Field_Reliquary` with a glowing gold-sapphire rune indicator when unopened (`bOpened == false`), dimming and slightly rotating its top crystal when opened (`bOpened == true`, `CanInteract() == false`).
  - **Pouch-Full Protection:** Computes total incoming item count `Needed`. If `FBattleProgression::TotalPouchCount(Inv) + Needed > BattleRules::MaxPouchItems` (`32`), leaves the reliquary **unopened** and shows toast `"Pouch full — need N free slots"` so loot is never permanently lost! Otherwise adds all stacks via `UAscendantCampaignSubsystem::GrantFieldReliquaryLoot(...)`, marks `ReliquaryId` in `OpenedReliquaries`, plays reward chime, and displays a toast listing granted items.

---

## 5. Section 2 — Pure-C++ `FFieldThreatModel`, `FFieldWorldState`, Cross-Map Transitions & SaveGame v2

### 5.1 Pure-C++ `FFieldThreatModel` (`Source/AscendantGame/Public/Field/FieldThreatModel.h`)

- `enum class EFieldThreatTier : uint8 { Safe, Low, Rising, Imminent };`
- State:
  - `float ThreatMeter = 0.0f;` (`[0.0f, 1.0f]`)
  - `float GraceRemainingSeconds = 0.0f;` (default `2.5f` after battle return)
  - `int32 ActiveZoneIndex = INDEX_NONE;` (`INDEX_NONE` = Safe Sanctuary)
  - `bool bHostileZone = false;`
- Methods:
  - `void Reset(float InInitialThreat = 0.0f, float InGraceSeconds = 0.0f);`
  - `void SetZone(int32 InZoneIndex, bool bInHostileZone, float InTriggerDistanceCm);`
    - When `!bInHostileZone` (entering Sanctuary Forecourt), immediately clears `ThreatMeter = 0.0f`.
  - `bool AdvanceMovement(float InHorizontalDistanceCm, float InDeltaSeconds);`
    - Decrements `GraceRemainingSeconds = FMath::Max(0.0f, GraceRemainingSeconds - InDeltaSeconds)`.
    - Returns `false` if `!bHostileZone`, `GraceRemainingSeconds > 0.0f`, `InHorizontalDistanceCm <= 0.0f`, or `TriggerDistanceCm <= 0.0f`.
    - Adds `InHorizontalDistanceCm / TriggerDistanceCm` to `ThreatMeter`. If `ThreatMeter >= 1.0f`, clamps `ThreatMeter = 1.0f` and returns `true` (roaming encounter triggered!).
  - `EFieldThreatTier GetTier() const`:
    - `!bHostileZone` → `Safe`
    - `ThreatMeter < 0.45f` → `Low`
    - `ThreatMeter < 0.80f` → `Rising`
    - `>= 0.80f` → `Imminent`
  - `bool IsInGracePeriod() const { return GraceRemainingSeconds > 0.0f; }`

### 5.2 `FFieldWorldState` & `FFieldReturnContext` on `UAscendantCampaignSubsystem`

Added cleanly to `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` (zero `BattleCore` edits):

```cpp
struct FFieldWorldState
{
    bool bHasSavedFieldTransform = false;
    FVector PlayerLocation = FVector::ZeroVector;
    float PlayerYaw = 0.0f;
    TSet<FName> OpenedReliquaries;
    TSet<FName> DefeatedGuardians;
    float ThreatMeter = 0.0f;
};

struct FFieldReturnContext
{
    bool bActiveFieldEncounter = false;
    bool bPendingReturnToField = false;
    bool bLastBattleWon = false;
    bool bWasMilestoneGuardian = false;
    FName EngagedGuardianId;
    int32 EncounterIndex = 0;
    FVector PreBattleLocation = FVector::ZeroVector;
    float PreBattleYaw = 0.0f;
};
```

Key subsystem APIs:
- `const FFieldWorldState& GetFieldState() const` / `void UpdateFieldTransformAndThreat(const FVector& InLocation, float InYaw, float InThreatMeter)`
- `bool HasOpenedReliquary(FName InReliquaryId) const` / `bool GrantFieldReliquaryLoot(FName InReliquaryId, const TArray<FBattleInventorySlot>& InItems, int32& OutNeededSlots)`
- `bool IsGuardianDefeated(FName InGuardianId) const`
- `bool BeginFieldEncounter(int32 InEncounterIndex, FName InGuardianId, bool bInIsMilestoneGuardian, const FVector& InPlayerLocation, float InPlayerYaw)`
  - Clamps/validates `InEncounterIndex` against unlocked encounters (falling back to highest unlocked encounter for roaming triggers), sets `State.ActiveEncounterIndex`, records `FieldReturnContext` (`bActiveFieldEncounter = true`), and updates `FieldState` transform.
- `bool HasActiveFieldEncounter() const`
- `void CompleteFieldBattleVictory()` — called from `ABattleDirector` (alongside `RecordBattleVictory`) when `HasActiveFieldEncounter()` is true: adds `EngagedGuardianId` to `FieldState.DefeatedGuardians` (if `bWasMilestoneGuardian && !EngagedGuardianId.IsNone()`), resets `FieldState.ThreatMeter = 0.0f`, preserves `PreBattleLocation`/`PreBattleYaw` in `FieldState`, and marks `bLastBattleWon = true`.
- `void CompleteFieldBattleDefeatOrRetreat(bool bInWasDefeat)` — resets `FieldState.ThreatMeter = 0.0f`, sets `FieldState.bHasSavedFieldTransform = false` (forcing Shrine respawn), does NOT mark guardian defeated, leaves pre-battle pouch untouched, and when `bInWasDefeat` is true ensures every hero's `CurrentHP >= 1` (`1 HP` minimum) so returning to the Shrine never leaves a `0 HP` hero.
- `bool ConsumePendingFieldReturn(FVector& OutSpawnLocation, float& OutSpawnYaw, float& OutGraceSeconds)` — called by `AAscendantFieldGameMode` when spawning Rhen in `L_SanctumApproach`; clears `FieldReturnContext`, returns either `PreBattleLocation`/`PreBattleYaw` (Victory) or default Shrine spawn (Defeat/Retreat/Fresh Start) plus `OutGraceSeconds = 2.5f` when returning from battle (`0.0f` on fresh campaign start).
- `RestAtCamp()` also clears `FieldState.ThreatMeter = 0.0f`.
- `StartNewCampaign()` resets both `State` and `FieldState` / `FieldReturnContext`.

### 5.3 Seamless Field ↔ Battle Transition Sequence

- **Field → Battle (`0.55 s`):**
  1. Triggered by `AFieldGuardianActor` engagement, `FFieldThreatModel::AdvanceMovement(...) == true`, or Camp `Encounters` tab launch.
  2. `AFieldPlayerController` freezes Rhen (`SetMovementFrozen(true)`), pauses guardian patrols, plays an engage sound cue (`EBattleSoundCue::Ascend` / chime swell), drives a smooth `0.55 s` camera push-in (`TargetArmLength 420 → 230 cm`, FOV `90° → 72°`, roll `0° → 8°`), and ramps `UFieldHUDWidget`'s full-screen golden-white flash overlay from `0.0 → 1.0`.
  3. At `t >= 0.55 s`, invokes `Sub->BeginFieldEncounter(...)` and `UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/L_BattleArena"))`.
  4. On `L_BattleArena` startup, `UBattleHUDWidget` fades in smoothly from the white/gold flash over `0.35 s` when `Sub->HasActiveFieldEncounter()` is true.
- **Battle → Field (`0.35 s`):**
  1. When `Sub->HasActiveFieldEncounter()` is true, `ABattlePlayerController` presents field-aware Results (`Return to Sanctum` / `Return to Shrine` + `Camp & Party`) and Options (`Retreat to Sanctum`).
  2. Confirming return (or `Retreat to Sanctum`) finalizes `FieldReturnContext` (`bPendingReturnToField = true`), ramps a quick `0.35 s` fade overlay (or immediate travel under headless/instant pacing), and calls `UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/L_SanctumApproach"))`.
  3. `AAscendantFieldGameMode` spawns Rhen at the exact returned/Shrine transform, hides any `DefeatedGuardians`, sets opened state on any `OpenedReliquaries`, applies the `2.5 s` post-battle grace period, and fades `UFieldHUDWidget` cleanly in over `0.35 s`.

### 5.4 `UAscendantSaveGame` v2 & v1 → v2 Migration

- `UAscendantSaveGame::CurrentSaveVersion = 2` (up from `1`).
- New serialized fields on `UAscendantSaveGame`:
  - `UPROPERTY() bool bHasSavedFieldTransform = false;`
  - `UPROPERTY() FVector FieldPlayerLocation = FVector::ZeroVector;`
  - `UPROPERTY() float FieldPlayerYaw = 0.0f;`
  - `UPROPERTY() TArray<FName> OpenedReliquaries;`
  - `UPROPERTY() TArray<FName> DefeatedGuardians;`
  - `UPROPERTY() float FieldThreatMeter = 0.0f;`
- **Migration & Sanitization Rules in `LoadFromSlot`:**
  - Accepts `SaveVersion == 1` OR `SaveVersion == 2` (rejects `< 1` or `> 2` without mutating live `State` or `FieldState`).
  - For **`SaveVersion == 1`**: migrates into `FFieldWorldState` with `bHasSavedFieldTransform = false` (spawns safely at the Sanctum Rest Shrine), empty `OpenedReliquaries`, `FieldThreatMeter = 0.0f`, and maps any `ClearedEncounters` (`OuterSteps` → `Guardian_OuterSteps`, `ColonnadeWardens` → `Guardian_ColonnadeWardens`, `ShatteredDaisVanguard` → `Guardian_AstralVanguard`) into `DefeatedGuardians` so already-cleared Slice 3A milestones stay respected!
  - For **`SaveVersion == 2`**: restores `bHasSavedFieldTransform`, validates `FieldPlayerLocation` is finite (`!ContainsNaN()`) and within playable Sanctum bounds (`X ∈ [-1000, 15000], Y ∈ [-3000, 3000], Z ∈ [-200, 1500]`, falling back to `bHasSavedFieldTransform = false` if corrupted), normalizes `FieldPlayerYaw`, prunes `NAME_None` entries from `OpenedReliquaries` / `DefeatedGuardians`, and clamps `FieldThreatMeter` into `[0.0f, 0.99f]` (never triggering an instant frame-0 ambush on load).

---

## 6. Section 3 — Field HUD, Controls, Camp/Options Integration & Localization

### 6.1 `UFieldHUDWidget` (`Source/AscendantGame/Public/UI/FieldHUDWidget.h`)

100% C++-constructed UMG widget (`UPROPERTY(Transient) TObjectPtr<...>` on every child widget):
- **Top-Left Zone Banner:** Active terrace name (`Field_Zone_Forecourt`, `Field_Zone_OuterSteps`, `Field_Zone_Colonnade`, `Field_Zone_InnerDais`) + compact keybind legend (`Field_ControlsHint`).
- **Top-Center Threat Sigil Badge:** Color-coded border + accessible label (`SAFE`, `LOW`, `RISING`, `IMMINENT`) + subtle fill bar reflecting `FFieldThreatModel::GetThreatMeter()`.
- **Top-Right Party Status Strip:** 3 compact rows showing each hero's `Name`, `Lv`, `HP / MaxHP`, and `SP`, updated live whenever `FCampaignState` changes.
- **Bottom-Center Interact Prompt & Toast Banner:**
  - Contextual prompt card (`[E] ...`) visible when `NearestInteractable != nullptr && ActiveModal == None`.
  - Timed toast banner (`2.6 s` default duration) for Shrine heals, Reliquary item grants, Pouch-full warnings, and Save/Load confirmations.
- **Modal Layer:** Hosts shared instances of `UBattleCampWidget` and `UBattleOptionsWidget` (100% reused from Slice 3A!).
- **Transition Overlay (`UBorder`):** Full-screen `HitTestInvisible` overlay supporting both Battle-Engage golden-white flash (`#FFF6DC`) and map-arrival fade-in (`#080B14`).

### 6.2 `UFieldInputConfig` & `AFieldPlayerController`

- **`UFieldInputConfig`:** Runtime-constructed Enhanced Input `UInputMappingContext` + `UInputAction`s (mirroring `UBattleInputConfig`):
  - `Move` (`WASD` / Arrow Keys / Gamepad Left Stick, 2D axis)
  - `Look` (`Mouse 2D` / Gamepad Right Stick, 2D axis)
  - `Sprint` (`Left Shift` / Gamepad Left Shoulder, hold)
  - `Interact` (`E` / `Enter` / Gamepad Face Bottom)
  - `OpenCamp` (`Tab` / `M` / Gamepad Face Top)
  - `OpenOptions` (`Escape` / Gamepad Special Right)
  - Modal navigation reuses `Confirm`, `Back`, `Navigate`, and Camp tab keys (`Q`/`E`/LB/RB with `.bConsumeInput = false`).
- **Field Modal Behavior:**
  - **Camp (`Tab`):** Freezes movement/guardians/Threat, opens `FBattleCampModel` + `UBattleCampWidget`.
    - `SaveSlot`: pushes Rhen's live transform & Threat meter into `UAscendantCampaignSubsystem` before calling `SaveToSlot(Idx)`.
    - `LoadSlot` / `StartNewCampaign`: refreshes Rhen's transform (teleporting to loaded spot or Shrine), refreshes all `AFieldReliquaryActor` and `AFieldGuardianActor` states in the world, resets `ThreatModel` with `1.0 s` grace, and updates the Field HUD immediately!
    - `LaunchEncounter`: transitions into `L_BattleArena` using the same `0.55 s` battle-engage flash wipe (recording Rhen's current field spot for Victory return).
    - `RestAtCamp`: heals 100% HP and resets `ThreatModel` to `0.0f`.
  - **Options (`Esc`):** Opens `FBattleOptionsModel` with `bInCanRetreatToCamp = false` (hiding row 9 cleanly since the player is already on the field) and applies Audio/Accessibility/Cinematic settings live.
- **Battle Side Return Adaptation (`ABattlePlayerController` + `UBattleResultsWidget` + `UBattleOptionsWidget`):**
  - When `Sub->HasActiveFieldEncounter()` is `true`:
    - `ShowCampaignVictory` button 0 displays `Victory_ReturnField` (`"Return to Sanctum"`) instead of `"Next Encounter"` (and button 2 `"Replay"` is hidden/collapsed so Victory cleanly offers `"Return to Sanctum"` and `"Camp & Party"`).
    - `ShowCampaignDefeat` button 0 displays `Defeat_ReturnShrine` (`"Return to Shrine"`) alongside `"Camp & Party"`.
    - `UBattleOptionsWidget` row 9 displays `Options_RetreatField` (`"Retreat to Sanctum"`) when `bFieldEncounterActive == true`, triggering `CompleteFieldBattleDefeatOrRetreat(false)` and returning to `L_SanctumApproach` at the Rest Shrine.
  - When `Sub->HasActiveFieldEncounter()` is `false`: Slice 3A battle-only behavior is 100% unchanged!

### 6.3 Localization Keys (`BattleText.cpp` ↔ `Content/Localization/StringTables/BattleUI.csv`)

Every new UI string is added to BOTH `BattleText.cpp` and `BattleUI.csv` with 100% bidirectional parity (`Ascendant.Game.Text`):
- `Field_Zone_Forecourt`, `Field_Zone_OuterSteps`, `Field_Zone_Colonnade`, `Field_Zone_InnerDais`
- `Field_ControlsHint`
- `Field_Threat_Safe`, `Field_Threat_Low`, `Field_Threat_Rising`, `Field_Threat_Imminent`
- `Field_Prompt_Shrine`, `Field_Prompt_Reliquary`, `Field_Prompt_Guardian`, `Field_Prompt_GuardianLocked`
- `Field_Toast_ShrineRested`, `Field_Toast_ReliquaryOpened`, `Field_Toast_PouchFull`, `Field_Toast_EncounterEngage`, `Field_Toast_GuardianLocked`
- `Victory_ReturnField`, `Defeat_ReturnShrine`, `Options_RetreatField`

---

## 7. File Organization & Module Boundaries

| Area | New / Modified Files | Responsibility |
|---|---|---|
| **Field Logic (Pure C++)** | `Source/AscendantGame/Public/Field/FieldThreatModel.h`, `Private/Field/FieldThreatModel.cpp` | `UObject`-free Threat Sigil distance accumulation, tiers, Sanctuary reset, grace timer |
| **Field Layout (Pure C++)** | `Source/AscendantGame/Public/Field/FieldSanctumLayout.h`, `Private/Field/FieldSanctumLayout.cpp` | Deterministic 3-terrace geometry, stair/walkway/landmark transforms, zone lookup, guardian/reliquary tables |
| **Field Actors & Character** | `Source/AscendantGame/Public/Field/FieldInteractable.h`, `FieldSanctumStage.h/.cpp`, `FieldHeroCharacter.h/.cpp`, `FieldShrineActor.h/.cpp`, `FieldReliquaryActor.h/.cpp`, `FieldGuardianActor.h/.cpp` | 3D Sanctum world assembly, Rhen movement/camera/3D Threat Sigil/`UBattleAnimInstance`, Shrine, 3 Reliquaries, 3 Guardians |
| **Field GameMode, Input & Controller** | `Source/AscendantGame/Public/Input/FieldInputConfig.h/.cpp`, `Public/Game/AscendantFieldGameMode.h/.cpp`, `Public/Game/FieldPlayerController.h/.cpp` | Field game mode (`?NoField`), Enhanced Input, interact/patrol/Threat polling, `0.55 s` battle transition, field Camp/Options modal routing |
| **Field HUD & Battle Return UI** | `Source/AscendantGame/Public/UI/FieldHUDWidget.h/.cpp`, modified `BattleResultsWidget.h/.cpp`, `BattleOptionsWidget.h/.cpp`, `BattleHUDWidget.h/.cpp`, `BattlePlayerController.h/.cpp`, `BattleDirector.cpp`, `BattleText.cpp`, `BattleUI.csv` | Field HUD (zone/party/Threat/prompt/toast/flash overlay), battle-to-field Victory/Defeat/Retreat return flow, localization parity |
| **Campaign & SaveGame v2** | Modified `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h`, `AscendantCampaignSubsystem.h/.cpp` | `FFieldWorldState`, `FFieldReturnContext`, Save v2 fields, v1 → v2 migration, reliquary loot & field encounter travel hooks |
| **Content & Seeding** | `Content/Python/synth_field_props.py`, `Content/Python/test_synth_field_props.py`, modified `Content/Python/seed_battle_content.py`, `Config/DefaultEngine.ini`, seeded `SM_Field_*` + `L_SanctumApproach.umap` + `L_BattleArena.umap` | Synthesize 4 Nanite field meshes, seed `L_SanctumApproach` & per-map `WorldSettings->DefaultGameMode`, update default startup map |
| **Tests & Docs** | `FieldThreatAndLayoutTests.cpp`, `AscendantSaveV2MigrationTests.cpp`, `FieldWorldAndTransitionTests.cpp`, modified `BattleContentTests.cpp`, `README.md`, `docs/playtest/battle-prototype-checklist.md` (§15) | Full headless unit/world/UI/migration/content coverage & playtest verification |

---

## 8. Error Handling & Edge Cases

1. **Pouch Full on Reliquary Open:** Requires full stack space (`TotalPouchCount + Needed <= 32`) before opening; otherwise keeps reliquary unopened and shows `Field_Toast_PouchFull`, preventing permanent loot loss.
2. **Exploring Ahead Before Clearing Earlier Guardians:** Roaming Threat triggers clamp to the highest unlocked encounter index in `FCampaignState`, while visible Milestone Guardians 2 & 3 remain engageable only once their preceding encounter is cleared (showing a clear locked prompt `"Defeat the preceding guardian first"` if approached early, matching Slice 3A encounter gating!).
3. **Mid-Battle Return Edge Cases:**
   - Direct `L_BattleArena` launch (`HasActiveFieldEncounter() == false`) never travels to `L_SanctumApproach`.
   - Loading a different save or starting a New Campaign from Camp while in `L_BattleArena` after a field encounter updates `FieldState` cleanly; returning to field places Rhen at the loaded save's location (or Shrine).
   - Corrupted Save v2 coordinates (`NaN`, out-of-bounds) reset `bHasSavedFieldTransform = false` so Rhen spawns safely at the Rest Shrine rather than falling through the world.
4. **Headless `-nosound -nullrhi` Safety:** All audio/VFX/skeletal/UMG hooks guard null devices and soft-load assets cleanly without emitting warnings (`bElevateLogWarningsToErrors = true`).

---

## 9. Verification & Acceptance Criteria

Before Slice 3B is considered complete, fresh execution must confirm all of the following:

1. **Build:** `scripts/build.sh` exits `0` with `0` warnings (`bWarningsAsErrors = true`); `BattleCore` diff against `main` is **0 files changed**.
2. **Python Content & Mesh Tests:**
   - `python3 -B -m unittest Content/Python/test_synth_field_props.py -v` — PASS (determinism, exact unit geometric normals `dot > 0.999`, manifold geometry, `Z = 0` ground contact).
   - `python3 -B -m unittest Content/Python/test_synth_battle_arena.py -v` and `test_synth_battle_skeletal.py -v` — PASS.
   - `scripts/seed-content.sh` succeeds twice consecutively (`SEED OK`) with zero untouched-asset churn.
3. **UE Headless Automation (`scripts/test.sh` & `scripts/test.sh ArenaE2E`):**
   - `Ascendant.Game.Field.ThreatModel` — PASS (distance accumulation, tier thresholds, Sanctuary reset, grace timer, trigger clamp).
   - `Ascendant.Game.Field.Layout` — PASS (terrace elevation continuity, zone lookup, non-overlapping landmarks/waypoints).
   - `Ascendant.Game.Campaign.SaveV2` — PASS (v2 round-trip, v1 → v2 migration, corrupted transform fallback, version rejection, `BeginFieldEncounter` → Victory exact-spot return vs Defeat/Retreat Shrine return).
   - `Ascendant.Game.Field.WorldLoop` — PASS (full headless `L_SanctumApproach` actor loop: Rhen movement + `UBattleAnimInstance` `Idle`/`RunForward`, Shrine heal + Threat reset, Reliquary pickup + pouch-full protection, Guardian patrol/aggro/defeat hiding, `UFieldHUDWidget` + Camp/Options modal transitions, battle-to-field Victory/Defeat/Retreat controller routing).
   - `Ascendant.Game.Text` — PASS (100% `BattleText.cpp` ↔ `BattleUI.csv` parity).
   - `Ascendant.Game.Content` — PASS (`/Game/Maps/L_SanctumApproach`, 4 `SM_Field_*` Nanite meshes, `L_BattleArena`, and `DA_Campaign_Sanctum`).
   - Full `scripts/test.sh` (`Ascendant.*`) + `scripts/test.sh ArenaE2E` (`ArenaE2E.AutoPlay.FullBattle`) — **0 failures, 0 warnings**.
4. **Git & LFS Hygiene:** `git status --short` clean, `Saved/SaveGames/` clean, all `.uasset`/`.umap` files tracked under Git LFS.
