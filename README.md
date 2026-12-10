# Ascendant — Battle System Prototype

An original turn-based JRPG battle prototype built in C++20 on Unreal Engine 5.8.4. Combat centers on **Chain Strikes** (multi-beat timed button-press attack chains with enemy **Counter Beats**) that build **Spirit (SP)** to unlock **Ascension** (a 3-turn transformation featuring a sweeping-needle **Ascended Strike** dial and **Ascended Elemental Magic** across **5 Elemental Affinities** and **4 Status Effects**).

All game rules and presentation logic live in C++ with zero Blueprint graphs or Widget Blueprints:
- **`BattleCore`** (`Source/BattleCore/`): Pure-C++ deterministic combat simulation, multi-phase boss rules (`FBossPhaseSpec`, `FBossJudgmentSpec`, `BossPhaseShifted`/`BossJudgmentWindup`/`BossJudgmentUnleashed`, 1-turn telegraphed windup → party-wide AoE `Sovereign Judgment`, debuff purge on phase shift), elemental affinity & status-effect rules (`FBattleElements`, `EBattleElement`, `EBattleStatus`, `FBattleSpellSpec`), equipment/relic & passive rules (`BattleGear.h`, `FBattleGearSpec`, `FHeroGearLoadout`, `FCombatantPassives`, Elemental Ward / Status Immunity / Spirit Gain Bonus / Spell Power Bonus), consumable item rules, and campaign progression math (`FBattleProgression` including MP scaling, spell unlocks, Armory shared-pool loadouts, effective stat computation, first-clear gear drops, and derived `IsCampaignCleared`) depending only on UE `Core`.
- **`AscendantGame`** (`Source/AscendantGame/`): DataAssets (`UCombatantAnimSet`, `UBattleJuiceTheme`, `UBattleArenaTheme`, `UBattleSpellDefinition`, `UBattleItemDefinition`, `UBattleGearDefinition`, `UCampaignDefinition`, `UEnemyDefinition` boss phase/judgment authoring), `UAscendantCampaignSubsystem` + `UAscendantSaveGame` v4 (with v1/v2/v3→v4 and legacy `"Rhen"` → `"Dart"` hero ID migration) 3-slot persistence, 3D field exploration & Threat Sigil logic (`FFieldThreatModel`, `FFieldSanctumLayout`, `AAscendantFieldGameMode`, `AFieldPlayerController`, `AFieldHeroCharacter`, `AFieldSanctumStage`, `AFieldShrineActor`, `AFieldReliquaryActor`, `AFieldGuardianActor`, `UFieldHUDWidget` on `L_SanctumApproach`), event-paced battle flow and director, Nanite Shattered Astral Sanctum arena & field props with reactive Lumen lighting/materials and skeletal/weapon combatants (including Dart's 6-slot authored Lumen PBR `SKM_Dart` rig with preserved per-slot materials, hit-flash, Ascension emissive, and live 3D weapon tinting), beat-warped animation state machine & pose evaluator (`FBattleAnimPlanner` / `UBattleAnimInstance`), event-driven camera rig + Sequencer Ascension cinematics (`FBattleCinematicPlayer` / `FBattleCinematicPlanner`), rhythmic audio + 3-stem music (`UBattleAudioPlayer` / `FBattleAudioCuePlanner`), Niagara VFX (`UBattleVfxPlayer` / `FBattleVfxCuePlanner`), Enhanced Input with latency calibration and safe Left-Click / `Enter` Strike support, 180 localized UI strings (`BattleText` / `BattleUI.csv`), and C++-constructed UMG/Slate UI (battle HUD with event-driven top-center `UBattleBossBannerWidget`, azure MP progress bars + numeric readouts, field HUD with HP bars, numeric `cur/max MP` readouts, and `Sanctum Reclaimed ★` pacified badge, 4-command battle menu with dynamic `Ascend` ↔ `Magic` swap, elemental badges, status chips, `WEAK!` / `RESIST` / `{0} IMMUNE!` (`BURN IMMUNE!` / `SUNDER IMMUNE!`) / boss phase & judgment popups, Victory & `SANCTUM RECLAIMED` Campaign Clear Triumph summary with first-clear gear drops, 5-tab Camp & Party modal with `★ SANCTUM CLEAR` / `★ CLEAR` badges, **Armory** live stat/passive delta preview and numeric `cur/max MP` readouts, and 10-row Options).
- **Reproducible Content** (`Content/Python/seed_battle_content.py` + `Content/Python/synth_battle_audio.py` + `Content/Python/synth_battle_skeletal.py` + `Content/Python/synth_battle_arena.py` + `Content/Python/synth_field_props.py` + `Content/SourceArt/Dart/`): Synthesizes 29 48 kHz mono SFX and 3 looping 16 s (`120 BPM`) stereo music stems into `Intermediate/AudioSeed/`, packs 4 articulated 21-bone skeletal rigs (`SKM_Dart` loaded from the Blender-authored 6-slot ~76k-triangle `Content/SourceArt/Dart/Dart_Authored.glb`, plus synthesized `SKM_Humanoid`, `SKM_Brute`, `SKM_Wisp`), 59 `30 fps` animation clips, and 3 signature hero weapons (`SM_Weapon_Broadblade`, `SM_Weapon_RapierLance`, `SM_Weapon_Warhammer`) into `Intermediate/SkeletalSeed/`, imports 18 Blender-baked 2K/1K PBR textures (`/Game/Characters/Dart/Textures/T_Dart_<Slot>_{BC,N,ORM}`) and compiles 6 textured Lumen PBR character materials for Dart (`/Game/Characters/Dart/Materials/M_Dart_{CrimsonArmor,HairBlonde,HeadbandRed,Skin,DarkCloth,BrownLeather}`), synthesizes 7 Nanite architectural kit meshes (`SM_Arena_Dais`, `SM_Arena_RuneRing`, `SM_Arena_Column`, `SM_Arena_BrokenArch`, `SM_Arena_Balustrade`, `SM_Arena_Brazier`, `SM_Arena_Monolith`, with `CTF_USE_COMPLEX_AS_SIMPLE` collision on `Dais` & `Balustrade`) into `Intermediate/ArenaSeed/` and 4 Nanite field prop meshes (`SM_Field_Walkway`, `SM_Field_Staircase`, `SM_Field_Reliquary`, `SM_Field_ThreatSigil`, with `CTF_USE_COMPLEX_AS_SIMPLE` collision on `Walkway`, `Staircase`, & `Reliquary`) into `Intermediate/FieldSeed/` imported headlessly via UE 5.8 Interchange (`UInterchangeManager`), compiles 3 Lumen arena materials (`M_Arena_Stone`, `M_Arena_TrimGold`, `M_Arena_RuneEmissive`), seeds 4 3-shot Sequencer Ascension assets (`/Game/Cinematics/LS_Ascend_{Default,Dart,Iselle,Brannoc}`), duplicates UE 5.8 Niagara templates into `/Game/VFX/NS_*`, builds `/Game/Battle/AnimSets/DA_AnimSet_{Dart,Humanoid,Brute,Wisp}`, `/Game/Battle/Juice/DA_Juice_Default`, and `/Game/Battle/Environment/DA_Arena_AstralSanctum`, and generates all DataAssets (3 heroes — `DA_Hero_Dart`, `DA_Hero_Iselle`, `DA_Hero_Brannoc` — with MP pools & affinities, 9 Chain Strikes, 6 Ascended Spells, 7 enemies with affinities & strong-attack statuses plus the 3-phase `DA_Enemy_SanctumSovereign` final boss, 6 consumable items including `DA_Item_MoondewPhial`, 14 equipment & relic assets (`/Game/Battle/Gear/DA_Gear_*`, including `DA_Gear_AstralCrown`), 4 escalating Sanctum encounters, and `DA_Campaign_Sanctum`), `M_Greybox`, `L_BattleArena`, and `L_SanctumApproach` headlessly.

---

## Prerequisites

- **OS:** macOS (Apple Silicon)
- **Compiler:** Xcode 27.2+ command-line / app toolchain
- **Engine:** Unreal Engine **5.8.4** installed at `/Users/Shared/Epic Games/UE_5.8` (override with `export UE_ROOT="/path/to/UE_5.8"` if installed elsewhere)
- **VCS:** Git + Git LFS (`git lfs install`)

---

## Command-Line Workflow

Run all commands from the repository root:

```bash
# 1. Compile AscendantEditor (bWarningsAsErrors = true in all modules)
scripts/build.sh

# 2. Generate or refresh DataAssets, Nanite arena & field meshes & Lumen materials, LS_Ascend_* sequences, skeletal rigs/clips/weapons, 48 kHz audio, Niagara VFX, DA_AnimSet_*, DA_Juice_Default, DA_Arena_AstralSanctum, M_Greybox, L_BattleArena.umap, and L_SanctumApproach.umap
scripts/seed-content.sh

# 3. Run the fast headless automation test suite (BattleCore + AscendantGame)
scripts/test.sh

# 4. Run a targeted test subset by prefix
scripts/test.sh Ascendant.BattleCore
scripts/test.sh Ascendant.Game.Battle

# 5. Run the full-length map-level auto-play E2E test on L_BattleArena
scripts/test.sh ArenaE2E

# 6. (Optional — requires Blender 4.5+) Rebuild Dart's editable .blend, Dart_Authored.glb, and 18 baked PBR textures
scripts/build-dart-blender.sh
```

---

## Opening in the Editor & Playing

1. Ensure the project is built and content is seeded (`scripts/build.sh && scripts/seed-content.sh`).
2. Launch the editor:
   ```bash
   open -a "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app" --args "$PWD/Ascendant.uproject"
   ```
   Or directly via the binary:
   ```bash
   "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Ascendant.uproject"
   ```
3. The startup map `/Game/Maps/L_SanctumApproach` (`AAscendantFieldGameMode`) opens automatically. Press **Play (PIE)** in the toolbar to explore the 3-terrace Astral Sanctum approach (`Sanctuary Forecourt` → `Outer Steps` → `Shattered Colonnade` → `Inner Sanctum Dais`) as **Dart**, interact with the **Sanctum Rest Shrine** and **Supply Reliquaries**, and engage **Milestone Guardians** or build Threat to transition seamlessly into `/Game/Maps/L_BattleArena` (`AAscendantBattleGameMode`).

### Standalone & URL Options

`AAscendantBattleGameMode` and `AAscendantFieldGameMode` support URL query options when launching standalone or opening maps:

- **Launch 3D Field Exploration directly:**
  ```bash
  "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Ascendant.uproject" \
    "/Game/Maps/L_SanctumApproach" -game -ResX=2560 -ResY=1440 -windowed
  ```
- **Auto-play a battle with a fixed seed:**
  ```bash
  "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Ascendant.uproject" \
    "/Game/Maps/L_BattleArena?AutoPlay=1&Seed=7" -game -ResX=2560 -ResY=1440 -windowed
  ```
- **Skip battle startup (`?NoBattle`):** Used by `scripts/test.sh` (`/Engine/Maps/Entry?NoBattle`) so unit tests run in an idle world.
- **Skip field spawning (`?NoField`):** Supported on `AAscendantFieldGameMode` for headless field harness tests.

---

## Controls

Every action supports keyboard and gamepad simultaneously without requiring widget focus, plus mouse clicks on menu/modal buttons and safe Left-Click Strikes during active Chain/Ascended Strikes (`Strike! [Space / Click]`). Battle bindings live in `Config/DefaultInput.ini` under `[/Script/AscendantGame.AscendantInputSettings]` (and in **Project Settings → Game → Ascendant Battle Input**), while 3D field exploration bindings are built in `UFieldInputConfig`.

### Battle & Modal Controls

| Action | Keyboard | Gamepad | Mouse |
|---|---|---|---|
| **Strike** (Chain Strike / Dial / Calibration) | `SpaceBar`, `Enter` | Face Button Bottom (`Cross` / `A`) | Left-click (during active `Striking` phase only; never intercepts menus/modals) |
| **Confirm** (also skips Ascension cinematic immediately) | `Enter`, `SpaceBar` | Face Button Bottom (`Cross` / `A`) | Left-click row / button |
| **Back / Cancel** (also skips Ascension cinematic immediately) | `Escape`, `BackSpace` | Face Button Right (`Circle` / `B`) | — |
| **Navigate Up / Down** | `W` / `S`, `Up` / `Down` | D-Pad Up/Down, Left Stick Up/Down | Hover / click row |
| **Navigate Left / Right** (Target & Sliders) | `A` / `D`, `Left` / `Right` | D-Pad Left/Right, Left Stick Left/Right | Click target / adjust |
| **Options Menu** (between turns or on results) | `Tab`, `O` | Special Right (`Options` / `Menu`) | — |

### 3D Field Exploration Controls (`L_SanctumApproach`)

| Action | Keyboard | Gamepad | Mouse |
|---|---|---|---|
| **Move** | `W` / `A` / `S` / `D`, Arrow Keys | Left Stick | — |
| **Camera Look** | — | Right Stick | Mouse Move |
| **Sprint** (hold) | `LeftShift` | Left Shoulder (`L1` / `LB`) | — |
| **Interact** (Shrine / Reliquary / Guardian) | `E`, `Enter` | Face Button Bottom (`Cross` / `A`) | — |
| **Camp & Party Modal** (`Q` / `E` or `L1` / `R1` switches tabs) | `Tab`, `M` | Face Button Top (`Triangle` / `Y`) | Click modal tabs/rows |
| **Options / System Menu** | `Escape` | Special Right (`Options` / `Menu`) | — |

---

## Accessibility & Timing Calibration

Press **Tab** / **O** / **Gamepad Options** during any `AwaitingCommand` turn or on the Victory/Defeat screen to open **Options**. Settings persist in `GameUserSettings.ini` via `UAscendantUserSettings` and apply immediately between turns:

- **Timing Assist:** Widens all Chain Strike Perfect/Good windows and Ascended Strike dial zones by **×1.5**. Every encounter is validated at load time so widened windows never overlap.
- **Auto-Strike:** Automatically lands every Chain Strike beat as *Good* and hits every Ascended Strike dial zone without timed button presses.
- **Input Latency Offset (−100 ms … +100 ms):** Subtracted from Strike input timestamps to compensate for display and controller latency.
- **Latency Calibration:** Interactive 8-pulse audiovisual calibration tool that measures your press timing against converging rings paired with zero-latency `SW_CalibrationPulse` ticks, discards the single worst outlier (when ≥ 5 samples are recorded), and suggests a rounded millisecond offset.
- **Audio Beat Guide (On / Off):** Enables pre-beat anticipation whooshes, distinct Counter Beat warnings, and Ascended Strike dial zone ticks timed off the undilated strike clock (`FBattleFlow::GetStrikeElapsed`).
- **Ascension Cinematics (`Full` / `Short` / `Off`):** Controls Sequencer Ascension camera playback: `Full` plays the full `2.60 s` 3-shot sequence with `2.35:1` letterbox bars, `Short` plays at `2.2×` speed (`1.18 s`), and `Off` skips the Sequencer cut in favor of a compact `0.55 s` burst. Pressing **Confirm** or **Back / Cancel** during playback skips immediately.
- **Music Volume (0% … 100%, step 5%, default 70%):** Live volume slider for the 3-stem adaptive battle soundtrack; takes effect immediately.
- **SFX Volume (0% … 100%, step 5%, default 85%):** Live volume slider for combat, UI, and calibration sound effects; takes effect immediately.
- **Shape + Color Redundancy:** Normal beats use circular rings, Counter Beats use rotated diamond markers with `!`, party/enemy turn chips use distinct shapes, and result popups pair distinct icons (star, circle, X, diamond, plus) with color.

---

## Rhythmic Audio, 3-Stem Music & Niagara VFX

Battle presentation juice is driven by pure-C++ cue planners paired with thin UE runtime players (keeping `BattleCore` 100% audio/VFX-free and headless test runs warning-free under `-nosound -nullrhi`):

- **Rhythmic Audio (`FBattleAudioCuePlanner` + `UBattleAudioPlayer`):**
  - Maps all combat, UI, and calibration events to 29 `EBattleSoundCue` slots.
  - Emits pre-beat anticipation cues (`BeatAnticipation`, `CounterWarning`) and Ascended Strike dial zone-entry ticks (`DialZoneEnter`) from the undilated real-time strike clock (`FBattleFlow::GetStrikeElapsed`) so hit-stop dilation never drifts rhythm cues.
  - Escalates Chain Strike hit pitch by **+2 semitones** per consecutive beat for unmistakable musical combo feedback.
- **3-Stem Adaptive Music (`SW_Music_Base`, `SW_Music_Strike`, `SW_Music_Ascended`):**
  - Three phase-locked `16.0 s` (`768,000`-frame, `120 BPM`) stereo loops imported with `bLooping = true` and `EVirtualizationMode::PlayWhenSilent` so silent stems stay sample-accurate across bar boundaries.
  - Smoothly swells the **Strike** stem during active Chain/Ascended Strikes and layers the **Ascended** stem whenever any party hero is Ascended, ducking cleanly on Victory/Defeat stingers.
- **Niagara VFX (`FBattleVfxCuePlanner` + `UBattleVfxPlayer`):**
  - Spawns 8 one-shot world-space burst cues (`PerfectHit`, `GoodHit`, `CounterFlash`, `EnemyHit`, `HeavyHit`, `HealShimmer`, `AscendExplosion`, `DefeatBurst`) with `ENCPoolMethod::AutoRelease` so combatant `CustomTimeDilation` hit-stop never freezes impact particles.
  - Manages 3 persistent combatant aura loops (`AscensionAura`, `EnemyBuffAura`, `DefendAura`) attached to `ABattleCombatantActor` and torn down automatically when states expire or combatants fall.

### Drop-In Asset Swapping (`DA_Juice_Default` & `FCombatantJuiceOverrides`)

All audio and VFX references are data-driven soft references (`TSoftObjectPtr`) preloaded at encounter startup:

1. **Encounter-wide swap:** Open `/Game/Battle/Juice/DA_Juice_Default` (`UBattleJuiceTheme`) — or duplicate it and assign your custom theme to an encounter's **Presentation → Juice Theme** (`UBattleEncounterDefinition::JuiceTheme`) — to replace any of the 29 SFX slots, 3 music stems, or 11 Niagara systems with authored `USoundWave`/`USoundCue`/`MetaSoundSource` or `UNiagaraSystem` assets.
2. **Per-combatant overrides:** Open any hero (`DA_Hero_*`) or enemy (`DA_Enemy_*`) DataAsset and set **Juice → Juice Overrides** (`FCombatantJuiceOverrides::AttackImpactSoundOverride` and `HitVfxOverride`) to override that combatant's attack impact sound or hit burst without modifying `DA_Juice_Default`. Unset slots automatically fall back to the encounter theme.

---

## Skeletal Characters, Beat-Synced Choreography & Drop-In Replacement (`DA_AnimSet_*`)

Out of the box, all 6 prologue combatants use articulated 21-bone rigs (`/Game/Characters/Dart/SKM_Dart` with 6 authored Lumen PBR material slots — `M_Dart_CrimsonArmor`, `M_Dart_HairBlonde`, `M_Dart_HeadbandRed`, `M_Dart_Skin`, `M_Dart_DarkCloth`, `M_Dart_BrownLeather` — shared identically across Battle Arena and 3D Field Exploration via `FCombatantVisualSpec::bUseAuthoredMeshMaterials = true`, plus `/Game/Characters/{Humanoid,Brute,Wisp}/SKM_*`), 59 `30 fps` animation clips, and signature hero `weapon_r` static meshes (`/Game/Weapons/SM_Weapon_Broadblade`, `SM_Weapon_RapierLance`, `SM_Weapon_Warhammer`) wired through `/Game/Battle/AnimSets/DA_AnimSet_*` (`UCombatantAnimSet`).

- **Beat-Warped Strike Choreography (`FBattleAnimPlanner` + `UBattleAnimInstance`):**
  - Pure-C++ state machine and `UAnimInstance`/`FAnimInstanceProxy` pose evaluator (zero AnimBlueprint graphs).
  - Stretches or accelerates each swing's windup (`SlashA`, `SlashB`, `StrikeFinisher`, `DialSlash`) so the authored contact frame (`ImpactNormalizedTime`) lands cleanly on `Beat.TargetTime`, holds on the contact pose during hit-stop, and crossfades smoothly into recovery, `WhiffRecoil`, `DefendLoop`, `AscendTransform -> AscendedIdle`, `VictoryLoop`, or clamped `DefeatCollapse`.
- **1-Click Drop-In Replacement (UE5 Mannequin or Fab Characters):**
  1. Import your character asset pack (e.g., **Add → Add Feature or Content Pack… → Third Person** for `/Game/Characters/Mannequins/`, or a Fab skeletal character + animations).
  2. Open `/Game/Battle/AnimSets/DA_AnimSet_Humanoid` (or `DA_AnimSet_Brute` / `DA_AnimSet_Wisp`, or duplicate one for a specific combatant):
     - Replace **Skeletal Mesh** (`UCombatantAnimSet::SkeletalMesh`) with your target mesh (`SKM_Manny`, `SKM_Quinn`, etc.).
     - Assign any `EBattleAnimCue` slots in **Clips** (`UCombatantAnimSet::Clips`) and tune **Impact Normalized Time** (`0.05`–`0.95`) to align the contact frame of each strike clip to beat rings. Unpopulated cues automatically fall back cleanly (`AscendedIdle -> Idle`, `SlashB/StrikeFinisher/DialSlash -> SlashA -> Idle`, `HitHeavy -> HitLight -> Idle`, etc.).
  3. Open any hero (`Content/Battle/Heroes/DA_Hero_*`) or enemy (`Content/Battle/Enemies/DA_Enemy_*`) DataAsset and under **Visual** point **Anim Set** (`FCombatantVisualSpec::AnimSet`) to your `UCombatantAnimSet`, and optionally set **Weapon Mesh** (`WeaponMesh`) and **Weapon Socket Name** (`WeaponSocketName`, e.g., `weapon_r` or `hand_r`) plus **Weapon Relative Transform** / **Weapon Tint**.
  4. Save and press **Play** — `ABattleCombatantActor` preserves all dynamic tinting, hit-flashes, Ascension emissive glow, weapon attachment, beat-synced choreography, and camera framing automatically (and falls back to grey-box primitives when `AnimSet` is left unset).

---

## Sequencer Ascension Cinematics, Nanite Sanctum & 1-Click Asset Swapping (`LS_Ascend_*` & `DA_Arena_AstralSanctum`)

- **Per-Hero 3-Shot Sequencer Ascension Cinematics (`UBattleCinematicPlayer` / `FBattleCinematicPlanner`):**
  - `/Game/Cinematics/LS_Ascend_{Default,Dart,Iselle,Brannoc}` are authored in Unreal **Sequencer** (`ULevelSequence` with 3 `ACineCameraActor` spawnables and 3 `UMovieSceneCameraCutSection` cuts over `2.60 s`).
  - Camera tracks are authored relative to the ascending hero's battle slot via `TransformOrigin` (`bOverrideInstanceData = true`), so a single sequence frames any party slot (`[0, 1, 2]`) cleanly without duplicating hero-slot variants.
  - Open any `LS_Ascend_*` asset in Unreal **Sequencer** to adjust camera keyframes, focal lengths, or cuts directly, or assign custom `ULevelSequence` assets on any hero DataAsset (`Content/Battle/Heroes/DA_Hero_*` → **Ascension → Ascend Sequence Override**) and fallback theme (`Content/Battle/Juice/DA_Juice_Default` → **Cinematics → Default Ascend Sequence**).
- **Nanite Shattered Astral Sanctum & Lumen Lighting (`DA_Arena_AstralSanctum` / `UBattleArenaTheme`):**
  - `/Game/Environment/AstralSanctum/` houses 7 Nanite-enabled (`bEnabled = true`) architectural kit meshes (`SM_Arena_Dais`, `SM_Arena_RuneRing`, `SM_Arena_Column`, `SM_Arena_BrokenArch`, `SM_Arena_Balustrade`, `SM_Arena_Brazier`, `SM_Arena_Monolith`) and 3 Lumen-ready materials (`M_Arena_Stone`, `M_Arena_TrimGold`, `M_Arena_RuneEmissive`), paired with reactive twilight directional sunlight, skylight, brazier firelight, and emissive rune bounce that surge with the Ascended hero's tint during Ascension.
  - To swap in custom Fab architectural packs or materials, open `/Game/Battle/Environment/DA_Arena_AstralSanctum` (`UBattleArenaTheme`) and replace any of the 7 static meshes or 3 materials (or clear **Presentation → Arena Theme** on a `UBattleEncounterDefinition` to fall back cleanly to grey-box primitives).

---

## Ascended Elemental Magic, Affinities & Status Effects

Combat expands Ascension with **MP-driven Ascended Elemental Magic**, **5 Elemental Affinities**, and **4 Deterministic Status Effects** across all battles, Camp screens, and HUD indicators:

- **Elemental Affinity Matrix (5 Elements):**
  - Triangle: **Ember → Gale → Stone → Ember** (`1.5×` **Weak**)
  - Mutual pair: **Astral ↔ Eclipse** (`1.5×` **Weak**)
  - Same element: **Resist** (`0.5×`); all other pairs / `None`: **Neutral** (`1.0×`).
  - Applies to **Ascended Spells**, **Ascended Strike** dial hits (using the hero's element), **Enemy Strong Attacks** (using the enemy's element), and **Burn** ticks (`Ember`). Baseline physical Chain Strikes and enemy Basic Attacks remain non-elemental (`None`).
- **4 Status Effects (`2`-turn default duration):**
  - **Burn (`BRN`):** Deals `8% MaxHP` Ember damage at turn start (scaled by Ember affinity).
  - **Barrier (`BAR`):** Reduces incoming damage to `0.65×` (`-35%`).
  - **Sunder (`SND`):** Reduces effective Defense to `0.70×` (`-30%`).
  - **Haste (`HST`):** Boosts effective Speed to `1.30×` (`+30%`).
- **6 Ascended Spells (`/Game/Battle/Spells/DA_Spell_*`, unlocked at Lv 1 & Lv 3):**
  - While a hero is **Ascended**, the 4th battle command dynamically swaps from **Ascend** to **Magic**, opening the Spell sub-menu (`Attack / Ascended Strike`, `Defend`, `Item`, `Magic`):
  - **Dart** (`Ember`, `60` base MaxMP):
    - `DA_Spell_CinderFlare` (**Cinder Flare**, Lv 1, `20 MP`, Single Enemy): `1.85×` Ember + `Burn` (2 turns)
    - `DA_Spell_SolarTempest` (**Solar Tempest**, Lv 3, `35 MP`, All Enemies): `1.55×` Ember
  - **Iselle** (`Gale`, `80` base MaxMP):
    - `DA_Spell_ZephyrMend` (**Zephyr Mend**, Lv 1, `20 MP`, All Allies): `+170 HP` + `Haste` (2 turns)
    - `DA_Spell_TempestLance` (**Tempest Lance**, Lv 3, `35 MP`, Single Enemy): `2.00×` Gale + `Sunder` (2 turns)
  - **Brannoc** (`Stone`, `55` base MaxMP):
    - `DA_Spell_EarthenAegis` (**Earthen Aegis**, Lv 1, `20 MP`, All Allies): `+90 HP` + `Barrier` (2 turns)
    - `DA_Spell_TectonicShatter` (**Tectonic Shatter**, Lv 3, `35 MP`, All Enemies): `1.65×` Stone + `Sunder` (2 turns)
- **Enemy Affinities & Strong-Attack Statuses:**
  - `Husk Sentry` (`Gale`), `Ironhide Brute` (`Stone`), `Mirror Wisp` (`Astral`), `Ashen Halberdier` (`Ember`, Strong inflicts `Burn`), `Obsidian Juggernaut` (`Stone`, Strong inflicts `Sunder`), `Astral Archon` (`Astral`, Strong inflicts `Sunder`), `Eclipse Wisp` (`Eclipse`, Strong inflicts `Burn`), `Sanctum Sovereign` (3-phase finale boss: `Astral`/`Sunder` → `Ember`/`Burn` → `Eclipse`/`Sunder`).

---

## Equipment, Relics & Armory

Each hero equips up to 3 gear slots (**Weapon** — hero-specific, **Armor** — shared, **Relic** — shared, optional) from a shared campaign **Armory** pool backed by 14 DataAssets (`/Game/Battle/Gear/DA_Gear_*`, `UBattleGearDefinition`):

- **4 Deterministic Combat Passives (`FCombatantPassives`):**
  - **Elemental Ward:** Reduces incoming damage of the warded element to `0.65×` (`-35%`), stacking cleanly with affinities and `Barrier`.
  - **Status Immunity:** Blocks infliction of the protected status (`Burn` or `Sunder`) with a `BURN IMMUNE!` / `SUNDER IMMUNE!` (`{0} IMMUNE!`) popup, SFX, and VFX burst.
  - **Spirit Gain Bonus:** Multiplies Spirit gained on Chain Strike beats (`+10%` / `+25%`).
  - **Spell Power Bonus:** Multiplies Ascended Spell damage and healing (`+25%`).
- **14 Sanctum Gear & Relic Assets (`/Game/Battle/Gear/DA_Gear_*`):**
  - **Starter Loadout (preserves Lv 1 baselines — Dart `420/60`, Iselle `330/80`, Brannoc `520/55`):** `Iron Broadblade` (Dart Weapon), `Zephyr Foil` (Iselle Weapon), `Quarry Maul` (Brannoc Weapon), `Wayfarer Brigandine` (shared starter Armor), plus `1× Vanguard Crest` (`+2 SPD`, `+25% Spirit Gain`) in the starting Armory.
  - **First-Clear Encounter Gear Drops (awarded once per encounter clear on the Victory summary):**
    - `Outer Steps`: `Cinderward Talisman` (`+4 DEF`, Ember Ward, Burn Immunity), `Ironwill Anklet` (`+40 HP`, `+6 DEF`, Sunder Immunity)
    - `Colonnade Wardens`: `Sunforged Broadblade` (Dart, `+40 HP`, `+14 ATK`, `+10% Spirit Gain`, solar-gold weapon tint), `Aethergrace Lance` (Iselle, `+11 ATK`, `+3 SPD`, `+20 MP`, crystalline-teal weapon tint)
    - `Shattered Dais Vanguard`: `Monolith Warhammer` (Brannoc, `+60 HP`, `+18 ATK`, `+6 DEF`, ancient-bronze weapon tint), `Astral Aegis Plate` (`+80 HP`, `+12 DEF`, `+15 MP`, Astral Ward)
    - `Sanctum Sovereign` (Boss Finale Trophy): `Astral Crown` (Relic, `+50 HP`, `+6 ATK`, `+6 DEF`, `+2 SPD`, `+20 MP`, `+25% Spirit Gain`, `+25% Spell Power`)
  - **Field Reliquary Gear Pickups (`L_SanctumApproach`):**
    - `Reliquary_Colonnade`: `Stoneward Hauberk` (`+50 HP`, `+8 DEF`, Stone Ward)
    - `Reliquary_Overlook`: `Starweaver Charm` (`+25 MP`, `+25% Spell Power`)
- **Live 3D Weapon Tinting & Camp Armory Tab:**
  - Equipping upgraded weapons (`Sunforged Broadblade`, `Aethergrace Lance`, `Monolith Warhammer`) dynamically tints the hero's 3D `weapon_r` mesh in both `L_BattleArena` and `L_SanctumApproach` (updating immediately on Dart when exiting Field Camp).
  - Open **Camp & Party → Armory** (Tab 2 of the 5-tab Camp modal) to swap any hero's Weapon, Armor, or Relic (or unequip a Relic) with live stat delta (`HP / MP / ATK / DEF / SPD`) and passive previews while enforcing shared-pool inventory counts.

---

## Multi-Phase Sanctum Sovereign Boss Finale & Campaign Clear

Encounter 4 (`DA_Encounter_SanctumSovereign`, Rec Lv 5, `900 XP`) culminates the Sanctum campaign in a 3-phase elemental-shifting showdown against the **Sanctum Sovereign** (`DA_Enemy_SanctumSovereign`: `2400 HP`, `74 ATK`, `26 DEF`, `13 SPD`, `Humanoid` rig with gilded `SM_Weapon_Broadblade`):

- **3 Elemental-Shifting Boss Phases (debuffs purge cleanly on every shift):**
  1. **Phase I — Astral Ward (`100% → 66% HP`, `PHASE I • ASTRAL`):** `Astral` affinity, `25%` counter chance, Strong Attack inflicts `Sunder`, gilded-gold body & blade tint.
  2. **Phase II — Solar Crucible (`≤ 65% HP`, `PHASE II — Ember!`):** Shifts to `Ember` affinity (`+6 ATK`, `+2 SPD`, `35%` counter chance, Strong Attack inflicts `Burn`), unlocks `30%` **Sovereign Judgment** windup weight, shifts live 3D tint to molten ember.
  3. **Phase III — Eclipse Overdrive (`≤ 30% HP`, `PHASE III — Eclipse!`):** Shifts to `Eclipse` affinity (`+12 ATK`, `+4 SPD`, `45%` counter chance, Strong Attack inflicts `Sunder`), raises **Sovereign Judgment** windup weight to `40%`, shifts live 3D tint to twilight violet.
- **Telegraphed `Sovereign Judgment` AoE State Machine (`1.45×` Multiplier, `2`-Turn Cooldown):**
  - When rolled in Phase II/III, the Sovereign spends its turn telegraphing (`GATHERING RADIANCE!` popup, `BossJudgmentWindup` aura/camera cue, and high-contrast `SOVEREIGN JUDGMENT IMMINENT — DEFEND OR WARD!` banner warning) so players can raise **Defend**, **Barrier**, or matching **Elemental Wards**.
  - On its next turn, the Sovereign unleashes **Sovereign Judgment** (`SOVEREIGN JUDGMENT!` popup), dealing `1.45×` active-element AoE damage across all living party members and entering a `2`-turn cooldown.
- **Event-Driven Top-Center Boss Banner (`UBattleBossBannerWidget`):** Displays the boss name, active phase & element chip (`PHASE I • ASTRAL`), continuous element-tinted HP progress bar with numeric `HP / MaxHP HP` readout, and high-contrast windup warning strictly driven by paced `FBattleEvent`s.
- **Campaign Clear Triumph & Pacified Post-Clear Sanctum:**
  - Defeating the **Sanctum Sovereign** awards `900 XP`, consumables (`2× Starwell Elixir`, `1× Dawnspark Balm`, `1× Moondew Phial`), and the first-clear endgame trophy Relic **`Astral Crown`**, presenting the gold **`SANCTUM RECLAIMED`** (`Campaign Clear — The Astral Sanctum stands restored!`) Victory banner.
  - Camp & Party displays a persistent **`★ SANCTUM CLEAR`** header badge and marks cleared save slots with **`★ CLEAR`** in **Save / Load** (derived from `ClearedEncounters` with full `UAscendantSaveGame` v4 compatibility).
  - Returning to `L_SanctumApproach` enters pacified post-clear exploration: the Field HUD Threat readout shows **`Sanctum Reclaimed ★`**, `SM_Field_ThreatSigil` stays hidden, roaming encounters are suppressed, all 4 Milestone Guardians are cleared, and players can freely explore, open remaining Reliquaries, equip `Astral Crown`, or rematch any encounter (including `Sanctum Sovereign`) from **Camp → Encounters**.

---

## Campaign Progression, Consumable Pouch, Camp Menu & Save/Load

`UAscendantCampaignSubsystem` auto-loads `/Game/Battle/Campaign/DA_Campaign_Sanctum` (`UCampaignDefinition`) and persists party progression, HP/MP/Spirit pools, Armory inventory, equipped gear loadouts, pouch inventory, and encounter unlocks across battles and **Slots 1–3** (`USaveGame`):

- **Hero Leveling (`Lv 1..10`) & Stat Scaling:** Winning encounters awards XP to all party heroes (scaling `MaxHP`, `MaxMP`, `Attack`, `Defense`, and `Speed` through `Lv 10` via `FBattleProgression`, with equipped gear bonuses layered cleanly on top). Clearing the opening **Outer Steps** encounter awards `200 XP`, advancing the Lv 1 party directly to **Lv 2**.
- **Lv 1 / Lv 2 / Lv 4 Chain Strike Unlocks, Lv 1 / Lv 3 Spell Unlocks & Persistent Mastery:** Each hero has 3 Chain Strikes unlocking at **Lv 1**, **Lv 2**, and **Lv 4** (`Dart`: `Ember Rush`, `Twin Fang`, `Skyfall Edge`; `Iselle`: `Needle Dance`, `Gale Thread`, `Aether Spiral`; `Brannoc`: `Anvil Drop`, `Quarry Breaker`, `Titan Sunder`), all verified non-overlapping at `1.5×` Timing Assist, plus 2 Ascended Spells unlocking at **Lv 1** and **Lv 3**. Full Chain Strike completions accumulate persistently across battles to advance Mastery ranks and damage multipliers.
- **6 Consumables & 32-Item Pouch (`MaxPouchItems = 32`):**
  - `/Game/Battle/Items/DA_Item_SunleafTonic` (`Sunleaf Tonic`: restores `180 HP` to one ally)
  - `/Game/Battle/Items/DA_Item_StarwellElixir` (`Starwell Elixir`: restores `420 HP` to one ally)
  - `/Game/Battle/Items/DA_Item_CinderDraught` (`Cinder Draught`: restores `50 Spirit` to one ally)
  - `/Game/Battle/Items/DA_Item_DawnsparkBalm` (`Dawnspark Balm`: revives a fallen ally with `50% HP`)
  - `/Game/Battle/Items/DA_Item_SanctumMist` (`Sanctum Mist`: restores `160 HP` to all living allies)
  - `/Game/Battle/Items/DA_Item_MoondewPhial` (`Moondew Phial`: restores `40 MP` to one ally)
  - Starting pouch holds `11` items (`4× Sunleaf Tonic`, `2× Cinder Draught`, `2× Dawnspark Balm`, `1× Sanctum Mist`, `2× Moondew Phial`); guaranteed encounter drops respect the `32/32` Pouch cap and report overflow cleanly on the Victory summary.
- **In-Battle `Item` & `Magic` Commands:** Selecting **Item** in the 4-command battle menu (`Attack`, `Defend`, `Item`, `Ascend` / `Magic`) opens the Pouch sub-menu and targets an ally (`Dawnspark Balm` revives KO'd heroes from `DefeatCollapse` back to `Idle` with `HealShimmer` VFX and `Heal` SFX; `Moondew Phial` restores `+40 MP` with a `+40 MP` popup). While Ascended, the 4th command becomes **Magic** to cast unlocked elemental spells.
- **4 Escalating Sanctum Encounters:**
  1. `OuterSteps` (**Outer Steps**, Rec Lv 1, `DA_Encounter_Prologue`, `200 XP`): `Husk Sentry` (`Gale`), `Ironhide Brute` (`Stone`), `Mirror Wisp` (`Astral`) → drops `2× Sunleaf Tonic`, `1× Cinder Draught` + first-clear gear `Cinderward Talisman`, `Ironwill Anklet`.
  2. `ColonnadeWardens` (**Colonnade Wardens**, Rec Lv 2, `DA_Encounter_SanctumWardens`, `320 XP`): `Ashen Halberdier` (`Ember`/`Burn`), `Obsidian Juggernaut` (`Stone`/`Sunder`), `Ashen Halberdier` (`Ember`/`Burn`) → drops `1× Starwell Elixir`, `1× Dawnspark Balm`, `1× Moondew Phial` + first-clear gear `Sunforged Broadblade`, `Aethergrace Lance`.
  3. `ShatteredDaisVanguard` (**Shattered Dais Vanguard**, Rec Lv 4, `DA_Encounter_AstralVanguard`, `520 XP`): `Obsidian Juggernaut` (`Stone`/`Sunder`), `Astral Archon` (`Astral`/`Sunder`), `Eclipse Wisp` (`Eclipse`/`Burn`) → drops `1× Sanctum Mist`, `1× Starwell Elixir` + first-clear gear `Monolith Warhammer`, `Astral Aegis Plate`.
  4. `SanctumSovereign` (**Sanctum Sovereign**, Rec Lv 5, `DA_Encounter_SanctumSovereign`, `900 XP`): 3-phase final boss `Sanctum Sovereign` (`Astral` → `Ember` → `Eclipse`, telegraphed AoE `Sovereign Judgment`) → drops `2× Starwell Elixir`, `1× Dawnspark Balm`, `1× Moondew Phial` + first-clear trophy Relic `Astral Crown` and unlocks **Campaign Clear**.
- **5-Tab Camp & Party Modal, 3-Slot Save/Load & Retreat to Camp:**
  - Open **Camp & Party** from the Victory screen, from `L_SanctumApproach` (`Tab` / `M` / `Triangle`), or via **Options → Retreat to Camp** (Row 9 of the 10-row Options modal during an active battle, which returns to Camp without mutating pre-battle HP, MP, Spirit, or Pouch state).
  - Switch between **Party & Chains** (inspect effective stats/MP/Mastery, view unlocked & upcoming Lv 3 Ascended Spells, and equip unlocked Chain Strikes), **Armory** (equip Weapon, Armor, and Relic loadouts with live stat & passive delta previews), **Pouch & Rest** (spend HP/MP recovery items including `Moondew Phial` between fights, or **Rest at Camp** to restore all party heroes to `100% MaxHP` & `100% MaxMP`, preserving current Spirit), **Encounters** (select any unlocked encounter tier), and **Save / Load** (save, load, or start a **New Campaign** across Slots 1–3).

---

## 3D Field Exploration (`L_SanctumApproach`) & Seamless Field ↔ Battle Transitions

`L_SanctumApproach` serves as the campaign startup map (`GameDefaultMap` and `EditorStartupMap`), connecting four ascending sanctum terraces (`Sanctuary Forecourt` → `Outer Steps` → `Shattered Colonnade` → `Inner Sanctum Dais`) built from Nanite modular walkways, 12-step staircases (`CTF_USE_COMPLEX_AS_SIMPLE` collision), colonnade props, and the shared Inner Dais:

- **Threat Sigil & Roaming Encounters:** Moving through combat terraces fills the field Threat meter (`Safe` hidden → `Low` sapphire → `Rising` amber → `Imminent` pulsing crimson on `SM_Field_ThreatSigil` above **Dart**). Reaching `Imminent` triggers a dramatic camera zoom/FOV/roll transition into `L_BattleArena` with the terrace's unlocked encounter tier; winning or retreating returns seamlessly to `L_SanctumApproach` at the saved position with a brief arrival grace window.
- **Milestone Guardians (`AFieldGuardianActor`):** Three visible patrol guardians (`Outer Steps`, `Colonnade Wardens`, `Shattered Dais Vanguard`) plus the stationary zero-aggro apex boss **`Guardian_SanctumSovereign`** atop the Inner Sanctum Dais (unlocked after clearing `Shattered Dais Vanguard` and engaged deliberately via **Interact**) launch their respective encounters; clearing them removes them permanently from the world, while retreating restores them. Once the **Sanctum Sovereign** is defeated, the field enters pacified post-clear exploration (`Sanctum Reclaimed ★`, zero Threat buildup).
- **Supply Reliquaries (`AFieldReliquaryActor`):** Three side-alcove reliquaries (`Reliquary_Forecourt`: `2× Sunleaf Tonic`; `Reliquary_Colonnade`: `2× Cinder Draught`, `1× Moondew Phial`, `Stoneward Hauberk`; `Reliquary_Overlook`: `1× Starwell Elixir`, `1× Dawnspark Balm`, `Starweaver Charm`) grant Pouch consumables and Armory gear once, dim their rune gem and light when opened, and persist across battles and Save/Load.
- **Sanctum Rest Shrine (`AFieldShrineActor`):** Interacting with the Forecourt shrine restores the party to `100% MaxHP` & `100% MaxMP` (preserving Spirit), resets the Threat meter, and spawns an `NS_HealShimmer` burst.
- **SaveGame v4 + Legacy v1/v2/v3 & Hero ID Migration:** `UAscendantSaveGame` v4 persists Armory inventory and per-hero `EquippedGear` loadouts alongside v3 `CurrentMP` and v2 field coordinates, yaw, Threat meter, opened reliquary IDs, and cleared encounter/guardian state across Slots 1–3, while transparently migrating legacy v1, v2, and v3 saves (plus legacy `"Rhen"` → `"Dart"` hero IDs via `UAscendantCampaignSubsystem::MigrateLegacyHeroIdsIfNeeded`) with starter gear, `1× Vanguard Crest`, retroactive first-clear gear drops for already-cleared encounters, and retroactive gear grants for v2/v3 opened reliquaries (as well as v1/v2 `CurrentMP` and v1 Forecourt spawn defaults).
