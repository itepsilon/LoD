# Combat Audio & VFX Juice (Slice 2A) — Design Spec

- **Date:** 2026-12-06
- **Project (working title):** Ascendant
- **Sub-project:** 2A of N — Vertical Slice Feel: Combat Audio & Niagara VFX
- **Depends on:** Sub-project 1 (`BattleCore` + `AscendantGame` grey-box battle prototype on `main`)
- **Status:** Drafted from approved brainstorming sections, pending written-spec review

## 1. Goal & Scope

Add responsive rhythmic combat audio, 3-stem dynamic battle music, and Niagara particle VFX to the existing battle prototype so timed Chain Strikes, Counter Beats, Ascended Strikes, and UI actions have immediate tactile feedback out of the box—while keeping every sound and particle asset data-driven for drop-in studio/Fab replacement.

### In Scope (Slice 2A)
- `UBattleJuiceTheme` DataAsset holding `TSoftObjectPtr<USoundBase>` and `TSoftObjectPtr<UNiagaraSystem>` slots, linked on `UBattleEncounterDefinition` (`JuiceTheme`), plus optional per-combatant hit sound/VFX overrides on `UCombatantDefinition` and `UEnemyDefinition`.
- Pure-C++ `FBattleAudioCuePlanner` (`UObject`-free): pre-beat anticipation cues (`0.18 s` normal, `0.28 s` Counter Beat), dial zone-entry ticks, `+2` semitone rising combo pitch per landed hit, UI/calibration cues, and 3-stem dynamic music target weights (`Base`, `Strike`, `Ascended`).
- Pure-C++ `FBattleVfxCuePlanner` (`UObject`-free): one-shot world-space burst specs (location, orientation, scale, tint) and persistent combatant aura state (`AscensionAura`, `EnemyBuffAura`, `DefendAura`).
- Thin Unreal runtime players (`UBattleAudioPlayer`, `UBattleVfxPlayer`) owned by `ABattleDirector` (and routed for UI/calibration cues from `ABattlePlayerController` / `UBattleCalibrationWidget`).
- Persisted audio preferences in `UAscendantUserSettings` and the in-battle `FBattleOptionsModel` / `UBattleOptionsWidget`: `MusicVolumePercent` (`0..100`, default `70`), `SfxVolumePercent` (`0..100`, default `85`), and `bAudioBeatGuide` (default `true`).
- Reproducible asset generation in `scripts/seed-content.sh`: pure-Python 48 kHz `.wav` synthesis (`Content/Python/synth_battle_audio.py`) imported into `Content/Audio/SW_*.uasset`, Niagara systems duplicated/configured into `Content/VFX/NS_*.uasset`, and `/Game/Battle/Juice/DA_Juice_Default` wired to `DA_Encounter_Prologue`.

### Out of Scope (Deferred to Slices 2B & 2C)
- Rigged skeletal meshes, UE5 Mannequin combat montages, and beat-synced animation warping (**Slice 2B**).
- Sequencer-driven Ascension transformation cinematics and Lumen/Nanite architectural arena overhaul (**Slice 2C**).
- Voice-over / barks, spatialized reverb zones, and field exploration music transitions.

## 2. Constraints

- **100% original IP:** All synthesized audio waveforms, melodies/harmonies, Niagara presets, and identifiers are original.
- **BattleCore untouched:** `BattleCore` remains `Core`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero audio or VFX concepts.
- **Module dependencies:** Enable the `Niagara` plugin in `Ascendant.uproject` and add `"Niagara"` to `AscendantGame.Build.cs` (`bWarningsAsErrors = true` preserved) (and disable unused engine plugin `"AndroidFileServer"` in `Ascendant.uproject` so Editor launches stop writing a random `SecurityToken` into `Config/DefaultEngine.ini`).
- **Timing & hit-stop isolation:** Pre-beat anticipation and dial zone ticks read `FBattleFlow::GetStrikeElapsed(Director->GetNow())` (the undilated real-time strike clock). One-shot Niagara bursts spawn in world space (`ENCPoolMethod::AutoRelease`) so combatant `CustomTimeDilation` hit-stop never freezes particles or affects audio timing.
- **Headless / null-asset resilience:** Running with `-nosound -nullrhi` (`scripts/test.sh`) or with null slots on `UBattleJuiceTheme` produces zero crashes, zero log warnings, and zero per-frame `UObject` allocations.
- **Localization:** New Options row labels (`Options_MusicVolume`, `Options_SfxVolume`, `Options_AudioBeatGuide`, `Options_PercentValue`) live in `Content/Localization/StringTables/BattleUI.csv` and resolve via `BattleText`.

## 3. Architecture

```mermaid
flowchart LR
  subgraph Pure["Pure C++ Planners (UObject-free)"]
    AP["FBattleAudioCuePlanner"]
    VP["FBattleVfxCuePlanner"]
  end
  subgraph Data["DataAssets"]
    Theme["UBattleJuiceTheme"]
    Overrides["FCombatantJuiceOverrides"]
  end
  subgraph Runtime["AscendantGame Runtime"]
    Dir["ABattleDirector"]
    PC["ABattlePlayerController + Calibration"]
    Audio["UBattleAudioPlayer"]
    VFX["UBattleVfxPlayer"]
    Actor["ABattleCombatantActor"]
  end
  Dir --> AP & VP
  PC --> AP
  Theme & Overrides --> Audio & VFX
  AP --> Audio
  VP --> VFX --> Actor
```

### 3.1 Data Layer (`Public/Data/BattleJuiceTheme.h` & `BattleDefinitions.h`)
- `EBattleSoundCue` (`uint8` `UENUM`):
  - Combat: `BattleStart`, `TurnReady`, `BeatAnticipation`, `CounterWarning`, `StrikePerfect`, `StrikeGood`, `StrikeMiss`, `CounterAttack`, `ChainComplete`, `DialZoneEnter`, `DialHit`, `DialMiss`, `EnemyAttack`, `EnemyHeavyAttack`, `EnemyBuff`, `DamageLight`, `DamageHeavy`, `Defend`, `Heal`, `AscendTransform`, `AscensionEnd`, `MasteryUp`, `CombatantDefeated`, `VictoryStinger`, `DefeatStinger`.
  - UI: `MenuNavigate`, `MenuConfirm`, `MenuBack`, `CalibrationPulse`.
- `EBattleVfxCue` (`uint8` `UENUM`):
  - One-shot bursts: `PerfectHit`, `GoodHit`, `CounterFlash`, `EnemyHit`, `HeavyHit`, `HealShimmer`, `AscendExplosion`, `DefeatBurst`.
  - Persistent combatant loops: `AscensionAura`, `EnemyBuffAura`, `DefendAura`.
- `UBattleJuiceTheme` (`UPrimaryDataAsset`):
  - `TMap<EBattleSoundCue, TSoftObjectPtr<USoundBase>> Sounds;`
  - `TSoftObjectPtr<USoundBase> MusicBase;`, `MusicStrike;`, `MusicAscended;` (synchronized looping stems of identical bar length).
  - `TMap<EBattleVfxCue, TSoftObjectPtr<UNiagaraSystem>> Effects;`
- `FCombatantJuiceOverrides` (`USTRUCT` on `UCombatantDefinition` and `UEnemyDefinition`):
  - Optional `TSoftObjectPtr<USoundBase> AttackImpactSoundOverride;` and `TSoftObjectPtr<UNiagaraSystem> HitVfxOverride;` (falls back to `UBattleJuiceTheme` when unset).
- `UBattleEncounterDefinition` adds `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TSoftObjectPtr<UBattleJuiceTheme> JuiceTheme;` (defaulting in `DA_Encounter_Prologue` to `/Game/Battle/Juice/DA_Juice_Default`).

### 3.2 Rhythmic Audio & Dynamic Music (`FBattleAudioCuePlanner` + `UBattleAudioPlayer`)
- **Anticipation Cues (Chain Strike):**
  - Constants: `NormalAnticipationLead = 0.18` s, `CounterAnticipationLead = 0.28` s.
  - During `EBattleFlowState::Striking` (`ChainStrike`), `TickChainStrike(const FChainStrikeRun& Run, double DisplayTime, bool bAudioGuideEnabled)` inspects each unjudged beat (`BeatIndex >= Run.GetCurrentBeat()`). When `Beat.TargetTime - DisplayTime <= LeadTime` and `Beat.TargetTime - DisplayTime >= -GoodWindowScaled`, it emits `BeatAnticipation` (or `CounterWarning` if `BeatIndex == Run.GetCounterBeatIndex()`) **at most once per beat index** (tracked by a bitmask/index watermark reset on `ChainStrikeBegan`).
  - Suppressed completely when `!bAudioGuideEnabled` or `Run.GetTiming()` / simulation has `bAutoStrike == true`.
- **Dial Zone-Entry Cues (Ascended Strike):**
  - During `AscendedStrike`, `TickDialStrike(const FAscendedStrikeRun& Run, double DisplayTime, bool bAudioGuideEnabled)` tracks `Run.IsInZone(Run.NeedlePosition(DisplayTime))` and emits `DialZoneEnter` on a `false -> true` edge (suppressed when `!bAudioGuideEnabled` or `bAutoStrike`).
- **Combo Pitch Progression:**
  - Landed `BeatJudged` (`Perfect` / `Good`) and `DialJudged` (`bFlag == true`) increment a per-strike landed counter `LandedInCurrentStrike` (`0, 1, 2, ...`, reset on strike start).
  - Pitch multiplier = `2^(min(LandedIndex * 2, 10) / 12.0f)` (`+2` semitones per landed hit, capped at `+10` semitones). `StrikePerfect` adds a slight volume accent (`1.0f` vs `0.88f` on `StrikeGood`).
  - On `ChainStrikeEnded` with `bFlag == true` (full completion), `ChainComplete` fires at pitch `1.0f`.
- **3-Stem Dynamic Music Mixer:**
  - `FBattleMusicMix { float Base = 0.0f; float Strike = 0.0f; float Ascended = 0.0f; };`
  - Target mix rules:
    - `Idle`: `{0, 0, 0}`
    - Active battle (`Presenting` / `AwaitingCommand` / `Striking`): `Base = 1.0f`; `Strike = (FlowState == Striking) ? 1.0f : 0.0f`; `Ascended = bAnyLivingHeroAscended ? 1.0f : 0.0f`.
    - `Finished` (`Victory` / `Defeat`): `{0.0f, 0.0f, 0.0f}` (stinger plays cleanly as stems fade out).
  - Smoothed per tick using exponential half-life (`HalfLife = 0.20f` s on attack/swell, `0.45f` s on release/fade).
  - `UBattleAudioPlayer` spawns 3 non-spatialized looping `UAudioComponent`s on battle start (when audio device is active and stems exist) so all 3 stems stay phase-locked from sample `0`, multiplying each stem's smoothed gain by `MusicVolumePercent / 100.0f`. One-shot SFX multiply cue volume by `SfxVolumePercent / 100.0f`.
- **Latency Calibration Pulse Audio:**
  - `UBattleCalibrationWidget::SetClock(NowSeconds)` detects when `Elapsed` crosses each of the 8 `PulseTime(Index)` instants and triggers `CalibrationPulse` once per pulse via the controller/audio player, allowing simultaneous visual + audio lag calibration.

### 3.3 Niagara VFX (`FBattleVfxCuePlanner` + `UBattleVfxPlayer`)
- **One-Shot Bursts (`FBattleVfxSpawnRequest`):**
  - `BeatJudged` (`Perfect`): `PerfectHit` at target `GetFocusLocation()`, oriented from attacker to target, scale `1.35f`, hero tint blended with gold.
  - `BeatJudged` (`Good`) / `DialJudged` (`Hit`): `GoodHit` at target focus, oriented attacker → target, scale `1.0f`.
  - `CounterBeatScheduled` (or `CounterWarning` lead-in) and missed-counter `DamageDealt`: `CounterFlash` at striker/enemy focus, scale `1.2f`, violet tint.
  - Enemy `DamageDealt`: `HeavyHit` (scale `1.3f`) when `Amount >= 20%` of victim `MaxHP`, else `EnemyHit` (scale `0.95f`).
  - `Healed`: `HealShimmer` at target base/focus, emerald tint.
  - `Ascended`: `AscendExplosion` at hero focus, scale `1.5f`.
  - `CombatantDefeated`: `DefeatBurst` at defeated combatant focus.
  - All bursts spawn in world space via `UNiagaraFunctionLibrary::SpawnSystemAtLocation(..., ENCPoolMethod::AutoRelease)` and pass optional user/color parameters safely (`SetVariableLinearColor(TEXT("User.Tint"), Request.Tint)`).
- **Persistent Combatant Auras:**
  - `ABattleCombatantActor` / `UBattleVfxPlayer` manages at most one active `UNiagaraComponent` per aura slot (`AscensionAura`, `EnemyBuffAura`, `DefendAura`) attached to the combatant's root/visual component:
    - `Ascended` -> attach/activate `AscensionAura`; `AscensionEnded` / `CombatantDefeated` -> `Deactivate()` + clear.
    - `EnemyBuffed` -> attach/activate `EnemyBuffAura`; `EnemyBuffEnded` / `CombatantDefeated` -> `Deactivate()` + clear.
    - `Defended` -> attach/activate `DefendAura`; cleared on that hero's next `TurnStarted` or `CombatantDefeated`.
    - `RestartBattle` / `EndPlay` cleans up all active aura components immediately.

### 3.4 User Settings & Options UI
- `UAscendantUserSettings` adds `UPROPERTY(Config)` fields:
  - `int32 MusicVolumePercent = 70;` (clamped `0..100`, stepped by `5%` in Options)
  - `int32 SfxVolumePercent = 85;` (clamped `0..100`, stepped by `5%` in Options)
  - `bool bAudioBeatGuide = true;`
  - Overrides `SetToDefaults()` to reset both accessibility and audio fields cleanly.
- `EBattleOptionRow` & `FBattleOptionsModel` expand from 5 to 8 rows:
  `TimingAssist`, `AutoStrike`, `AudioBeatGuide`, `MusicVolume`, `SfxVolume`, `LatencyOffset`, `Calibrate`, `Close`.
- Adjusting `MusicVolume` or `SfxVolume` in `UBattleOptionsWidget` updates `UBattleAudioPlayer` live (previewing the volume level immediately on UI ticks and music stems) and saves to `GameUserSettings.ini` on close when `IsDirty()`.

## 4. Reproducible Content Seed (`scripts/seed-content.sh`)

- `Content/Python/synth_battle_audio.py`:
  - Pure Python 3 (`wave`, `math`, `struct`) generating deterministic 48 kHz 16-bit PCM `.wav` files under `Intermediate/AudioSeed/` (untracked scratch directory):
    - Crisp transient/harmonic SFX for all `EBattleSoundCue` entries (distinct attack envelope, frequency sweep, and timbre per cue; e.g., bright fifth harmonic + transient click for `StrikePerfect`, warm mid punch for `StrikeGood`, low muted thud for `StrikeMiss`, metallic FM bell for `CounterWarning`, rising arpeggio for `ChainComplete` / `MasteryUp` / `VictoryStinger`).
    - 3 seamlessly looping 8-bar (`120 BPM`, `16.0 s`, exact `768,000`-frame) stereo stems: `SW_Music_Base` (driving bass + ambient pad), `SW_Music_Strike` (syncopated rhythmic percussion layer), `SW_Music_Ascended` (soaring harmonic lead/choir pad).
- `Content/Python/seed_battle_content.py`:
  - Calls `synth_battle_audio.generate_all(...)`, imports `.wav` files into `/Game/Audio/SW_*` via `UAutomatedAssetImportData` (`bReplaceExisting = True`), and sets `bLooping = True` on the 3 music `USoundWave` assets.
  - Duplicates UE 5.8's built-in Niagara systems (`/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight`, `RadialBurst`, `FountainLightweight`) into `/Game/VFX/NS_*` for burst and fountain/aura effects.
  - Creates/updates `/Game/Battle/Juice/DA_Juice_Default` (`UBattleJuiceTheme`), assigns every sound, music stem, and Niagara system, links `DA_Juice_Default` onto `/Game/Battle/Encounters/DA_Encounter_Prologue`, and saves all packages idempotently (`SEED OK`).

## 5. Error Handling & Edge Cases

- **Headless / `-nosound` / `-nullrhi`:** `UBattleAudioPlayer` checks `GEngine && GEngine->UseSound()` and `World->GetAudioDevice()` before spawning `UAudioComponent`s; `UBattleVfxPlayer` checks `!GUsingNullRHI` (or valid `UNiagaraSystem`) before spawning Niagara components so headless automation runs stay warning-free.
- **Unassigned theme or cue slot:** Any missing `UBattleJuiceTheme` or unset `TSoftObjectPtr` logs nothing in normal play (`IsNull()` is treated as an intentional opt-out) and never crashes.
- **Strike interruption / target death / restart:** `ChainStrikeEnded`, `AscendedStrikeEnded`, and `FBattleFlow::Begin` reset anticipation watermarks and combo counters immediately; `RestartBattle` stops any playing stingers, resets stem gains cleanly, and destroys prior combatant aura components.

## 6. Testing & Verification

- **`BattleAudioCuePlannerTests.cpp` (`Ascendant.Game.Audio.Planner`):**
  - Verifies anticipation cue fires exactly once per beat at `TargetTime - 0.18 s` (`0.28 s` for Counter Beat), never fires early, never repeats on subsequent ticks, and is suppressed when `bAudioGuideEnabled == false` or `bAutoStrike == true`.
  - Verifies `+2` semitone pitch scaling (`2^(2n/12)` capped at `+10` semitones), reset across strikes, `ChainComplete` only on full completion, dial zone-entry edge detection, and 3-stem music target/smoothing curves across `Presenting` -> `Striking` -> `Ascended` -> `Finished`.
- **`BattleVfxCuePlannerTests.cpp` (`Ascendant.Game.VFX.Planner`):**
  - Verifies burst selection, attacker→target orientation, `Perfect` (`1.35×`) vs `Good` (`1.0×`) scale, heavy-damage threshold (`>= 20%` MaxHP), and aura state transitions (`Ascended`/`AscensionEnded`, `EnemyBuffed`/`EnemyBuffEnded`, `Defended`/next `TurnStarted`, `CombatantDefeated`).
- **`BattleOptionsModelTests.cpp` & `AscendantUserSettingsTests.cpp`:**
  - Updated for 8-row navigation, `5%` volume stepping/clamping (`0..100`), `bAudioBeatGuide` toggle, `SetToDefaults()`, and live audio settings propagation.
- **`BattleContentTests.cpp` (`Ascendant.Game.Content`):**
  - Verifies `/Game/Battle/Juice/DA_Juice_Default` loads, `DA_Encounter_Prologue->JuiceTheme` resolves to it, all 3 music stems have `bLooping == true`, and all seeded `SW_*` and `NS_*` packages exist.
- **Manual Editor Playtest Additions (`docs/playtest/battle-prototype-checklist.md`):**
  - Audible pre-beat anticipation & Counter warning clarity, rising combo pitch feel, seamless 3-stem music swells during Strikes & Ascension, Niagara burst/aura readability at 60 fps, and live Music/SFX volume sliders in Options.
