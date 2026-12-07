# Sequencer Ascension Cinematics & Lumen/Nanite Arena Art (Slice 2C) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Deliver per-hero 3-shot Unreal Sequencer (`ULevelSequence`) Ascension transformation cinematics with instant skip and an accessibility pacing toggle, paired with a 7-piece Nanite architectural battle stage ("Shattered Astral Sanctum") illuminated by Lumen GI, Lumen Reflections, Virtual Shadow Maps, and reactive Ascension mood lighting.

**Architecture:** Data-driven `UBattleArenaTheme` assets, `ULevelSequence` slots (`AscendSequenceOverride` / `DefaultAscendSequence`), and `EAscendCinematicMode` user settings feed two pure-C++ `UObject`-free planners (`FBattleCinematicPlanner` and `FBattleArenaLayout`). Thin UE runtime classes (`UBattleCinematicPlayer` driving `ALevelSequenceActor` + `UDefaultLevelSequenceInstanceData::TransformOrigin`, and `ABattleArena` assembling Nanite static meshes/HISMs + reactive Lumen lights) integrate with `ABattleDirector`, `UBattleHUDWidget` (`2.35:1` letterbox + skip hint), and `ABattlePlayerController` (`Confirm`/`Back` skip), while a `#if WITH_EDITOR` C++ sequence builder (`UBattleSequenceSeedLibrary`) and pure-Python `.glb` architecture synthesizer (`synth_battle_arena.py`) seed all assets deterministically in `scripts/seed-content.sh`.

**Tech Stack:** Unreal Engine 5.8.4, C++20 (`BattleCore` untouched + `AscendantGame` adding built-in Engine modules `LevelSequence`, `MovieScene`, `MovieSceneTracks`, `CinematicCamera`, `AssetRegistry`), UE 5.8 Interchange glTF 2.0 importer (`bBuildNanite = true`), Python 3 stdlib (`json`, `struct`, `math`, `hashlib`, `os`).

## Global Constraints

- **100% original IP:** Zero names, architectural motifs, runes, camera choreographies, or identifiers from *The Legend of Dragoon* or any existing game.
- **`BattleCore` untouched:** `Source/BattleCore/` remains strictly `Core`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero diffs against `main`.
- **Zero Blueprint graphs & zero extra `.uproject` plugins:** No `ABP_*` or `WBP_*` assets; no new plugins in `Ascendant.uproject` (`AscendantGame.Build.cs` uses only built-in Engine modules).
- **Compiler & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In` prefixes, `TObjectPtr` on `UPROPERTY` object pointers, `UPROPERTY(Transient)` GC roots on all dynamically loaded assets, zero `-Wshadow`, zero `UE_DEPRECATED` APIs — use `ALevelSequenceActor::GetSequencePlayer()` and `UStaticMesh::GetNaniteSettings().bEnabled`).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, and NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings.
- **Camera Sightlines & Performance:** Preserve `Z = 0.0` fighting deck alignment for all combatant slots, keep the `55°..125°` `+Y` camera viewing corridor clear of tall columns/braziers, and hold **60 fps** (`Frame` ≤ **16.6 ms**) at `2560×1440` on Apple Silicon M1 Max.
- **Repository Hygiene:** Keep `Intermediate/` untracked; all `.uasset`/`.umap` files under `Content/` are tracked by Git LFS.

## File Structure

| Action | File | Responsibility |
|---|---|---|
| Modify | `Source/AscendantGame/AscendantGame.Build.cs` | Add built-in Engine dependencies `LevelSequence`, `MovieScene`, `MovieSceneTracks`, `CinematicCamera`, `AssetRegistry` |
| Create | `Source/AscendantGame/Public/Data/BattleArenaTheme.h` | `UBattleArenaTheme` DataAsset (7 Nanite mesh slots, 3 Lumen material slots, base & Ascended lighting parameters) |
| Create | `Source/AscendantGame/Private/Data/BattleArenaTheme.cpp` | Quiet soft-asset resolution, Python setters, and GC preload collection for arena theme |
| Modify | `Source/AscendantGame/Public/Data/BattleJuiceTheme.h` | Add `DefaultAscendSequence` soft slot, setter, and resolver |
| Modify | `Source/AscendantGame/Private/Data/BattleJuiceTheme.cpp` | Implement `DefaultAscendSequence` setter, quiet resolver, and `PreloadAll` warming |
| Modify | `Source/AscendantGame/Public/Data/BattleDefinitions.h` | Add `UCombatantDefinition::AscendSequenceOverride` and `UBattleEncounterDefinition::ArenaTheme` + setters/resolvers |
| Modify | `Source/AscendantGame/Private/Data/BattleDefinitions.cpp` | Implement sequence and arena theme setters/resolvers |
| Modify | `Source/AscendantGame/Public/Settings/AscendantUserSettings.h` | Add `EAscendCinematicMode` (`Full`, `Short`, `Off`) and persisted getter/setter |
| Modify | `Source/AscendantGame/Private/Settings/AscendantUserSettings.cpp` | Sanitize, store, and default `AscendCinematicMode` to `Full` |
| Modify | `Source/AscendantGame/Public/UI/BattleOptionsModel.h` | Add `EBattleOptionRow::AscendCinematics` (`NumRows = 9`) and `EAscendCinematicMode` state |
| Modify | `Source/AscendantGame/Private/UI/BattleOptionsModel.cpp` | Implement 9-row wrapping, `Full <-> Short <-> Off` cycling, and dirty tracking |
| Modify | `Source/AscendantGame/Public/UI/BattleOptionsWidget.h` | Expand `NumOptionRows` from `8` to `9` |
| Modify | `Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp` | Render `Options_AscendCinematics` row and localized mode label |
| Modify | `Source/AscendantGame/Public/UI/BattleText.h` | Expose string table keys (unchanged signature) |
| Modify | `Source/AscendantGame/Private/UI/BattleText.cpp` | Register `Options_AscendCinematics`, `Options_CineFull`, `Options_CineShort`, `Options_CineOff`, `Hint_SkipCinematic` |
| Modify | `Content/Localization/StringTables/BattleUI.csv` | Add English copy for the 5 new Slice 2C UI keys |
| Create | `Source/AscendantGame/Private/Tests/BattleArenaThemeTests.cpp` | Unit spec `Ascendant.Game.Data.ArenaTheme` |
| Modify | `Source/AscendantGame/Private/Tests/AscendantUserSettingsTests.cpp` | Test `EAscendCinematicMode` defaults, sanitization, and reset |
| Modify | `Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp` | Update to 9-row Options model and test `AscendCinematics` cycling & persistence |
| Create | `Source/AscendantGame/Public/Cinematics/BattleCinematicPlanner.h` | Pure-C++ `UObject`-free `FBattleCinematicPlanner` |
| Create | `Source/AscendantGame/Private/Cinematics/BattleCinematicPlanner.cpp` | Mode/AutoPlay/null resolution, play rate, hold duration, `+X` hero `TransformOrigin`, and key light tint |
| Create | `Source/AscendantGame/Public/Arena/BattleArenaLayout.h` | Pure-C++ `UObject`-free `FBattleArenaLayout` |
| Create | `Source/AscendantGame/Private/Arena/BattleArenaLayout.cpp` | Deterministic ring transforms, `+Y` `55°..125°` camera sightline exclusion, monolith bob & brazier flicker |
| Create | `Source/AscendantGame/Private/Tests/BattleCinematicPlannerTests.cpp` | Unit spec `Ascendant.Game.Cinematics.Planner` |
| Create | `Source/AscendantGame/Private/Tests/BattleArenaLayoutTests.cpp` | Unit spec `Ascendant.Game.Arena.Layout` |
| Create | `Source/AscendantGame/Public/Cinematics/BattleSequenceSeedLibrary.h` | `EBattleAscendCameraProfile` and `UBattleSequenceSeedLibrary` (`PopulateAscendLevelSequence`, `CreateOrUpdateAscendSequenceAsset`, `EvaluateShotCameraTransform`) |
| Create | `Source/AscendantGame/Private/Cinematics/BattleSequenceSeedLibrary.cpp` | Build 3-shot `ULevelSequence` spawnable `ACineCameraActor` tracks, focal lengths, and `UMovieSceneCameraCutTrack` |
| Create | `Source/AscendantGame/Public/Cinematics/BattleCinematicPlayer.h` | Runtime `UBattleCinematicPlayer` managing `ALevelSequenceActor`, hero key light, hold lifecycle, and skip |
| Create | `Source/AscendantGame/Private/Cinematics/BattleCinematicPlayer.cpp` | `CreateLevelSequencePlayer`, `TransformOrigin` override, `OnNativeFinished`/timeout safety, and camera restore |
| Create | `Source/AscendantGame/Private/Tests/BattleSequenceSeedTests.cpp` | Unit spec `Ascendant.Game.Cinematics.SequenceSeed` (3 spawnables, 3 cuts, `> 0.90` forward aim dot-product) |
| Modify | `Source/AscendantGame/Public/Arena/BattleArena.h` | Nanite static mesh / HISM components, 6 brazier point lights, `SetArenaTheme`, `SetAscensionMood`, GC roots |
| Modify | `Source/AscendantGame/Private/Arena/BattleArena.cpp` | Theme assembly, grey-box fallback, reactive Lumen sun/sky dimming + rune emissive surge, monolith/brazier tick |
| Modify | `Source/AscendantGame/Public/Battle/BattleDirector.h` | `CinematicPlayer`, `bAllowCinematicsInAutoPlay`, `IsCinematicActive`, `SkipActiveCinematic`, `OnCinematicStateChanged` |
| Modify | `Source/AscendantGame/Private/Battle/BattleDirector.cpp` | Wire `ArenaTheme`, route `Ascended` through `CinematicPlayer`, sync reactive arena mood, clean up on restart/end |
| Modify | `Source/AscendantGame/Public/UI/BattleHUDWidget.h` | `LetterboxLayer` (`2.35:1` bars + skip hint), `SetCinematicMode`, `IsLetterboxVisible` |
| Modify | `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp` | Construct letterbox widgets, bind `OnCinematicStateChanged`, hide/restore tactical HUD chrome |
| Modify | `Source/AscendantGame/Private/Game/BattlePlayerController.cpp` | Guard `SetViewTarget(Rig)` while cinematic active; route `Confirm`/`Back` to `SkipActiveCinematic()` + 9-row Options |
| Create | `Source/AscendantGame/Private/Tests/BattleCinematicAndArenaWorldTests.cpp` | Headless integration spec `Ascendant.Game.Battle.CinematicsAndArena` |
| Create | `Content/Python/synth_battle_arena.py` | Pure-Python stdlib `.glb` synthesizer for 7 outward-CCW architectural meshes |
| Create | `Content/Python/test_synth_battle_arena.py` | Python `unittest` suite verifying `.glb` chunks, determinism, outward CCW normals, and `Z = 0` dais deck |
| Modify | `Content/Python/seed_battle_content.py` | Nanite Interchange `.glb` import, `M_Arena_*` materials, `DA_Arena_AstralSanctum`, `LS_Ascend_*` seeding & wiring |
| Modify | `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` | Content assertions for `DA_Arena_AstralSanctum`, 7 Nanite `SM_Arena_*`, 3 `M_Arena_*`, and 4 `LS_Ascend_*` sequences |
| Modify | `README.md` | Document Slice 2C Sequencer cinematics, Nanite/Lumen arena theme, and 1-click asset swapping |
| Modify | `docs/playtest/battle-prototype-checklist.md` | Append §13 Sequencer Ascension Cinematics & Lumen/Nanite Arena Art |

---

### Task 1: Engine Module Dependencies, `UBattleArenaTheme`, Sequence Data Slots, `EAscendCinematicMode` & 9-Row Options Menu

**Files:**
- Modify: `Source/AscendantGame/AscendantGame.Build.cs:1-24`
- Create: `Source/AscendantGame/Public/Data/BattleArenaTheme.h`
- Create: `Source/AscendantGame/Private/Data/BattleArenaTheme.cpp`
- Modify: `Source/AscendantGame/Public/Data/BattleJuiceTheme.h:84-122`
- Modify: `Source/AscendantGame/Private/Data/BattleJuiceTheme.cpp:36-107`
- Modify: `Source/AscendantGame/Public/Data/BattleDefinitions.h:124-265`
- Modify: `Source/AscendantGame/Private/Data/BattleDefinitions.cpp:50-115`
- Modify: `Source/AscendantGame/Public/Settings/AscendantUserSettings.h:1-54`
- Modify: `Source/AscendantGame/Private/Settings/AscendantUserSettings.cpp:1-124`
- Modify: `Source/AscendantGame/Public/UI/BattleOptionsModel.h:1-73`
- Modify: `Source/AscendantGame/Private/UI/BattleOptionsModel.cpp:1-144`
- Modify: `Source/AscendantGame/Public/UI/BattleOptionsWidget.h:1-42`
- Modify: `Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp:120-171`
- Modify: `Source/AscendantGame/Private/UI/BattleText.cpp:42-97`
- Modify: `Content/Localization/StringTables/BattleUI.csv:1-51`
- Modify: `Source/AscendantGame/Private/Game/BattlePlayerController.cpp:357-436, 557-590, 739-779`
- Create: `Source/AscendantGame/Private/Tests/BattleArenaThemeTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/AscendantUserSettingsTests.cpp:15-90`
- Modify: `Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp:97-370, 680-810`

**Interfaces:**
- Consumes: `AscendantAnimData::ResolveSoftAssetQuietly` (`Public/Data/CombatantAnimSet.h`), `ULevelSequence` (`LevelSequence.h`), `UStaticMesh`, `UMaterialInterface`.
- Produces:
  - `enum class EAscendCinematicMode : uint8 { Full, Short, Off }` + `UAscendantUserSettings::GetAscendCinematicMode()` / `SetAscendCinematicMode(EAscendCinematicMode)`
  - `EBattleOptionRow::AscendCinematics` (index `3` of `9` rows: `TimingAssist=0, AutoStrike=1, AudioBeatGuide=2, AscendCinematics=3, MusicVolume=4, SfxVolume=5, LatencyOffset=6, Calibrate=7, Close=8`) + `FBattleOptionsModel::GetAscendCinematicMode()` / `SetAscendCinematicMode(EAscendCinematicMode)`
  - `class UBattleArenaTheme : public UPrimaryDataAsset` with 7 mesh slots (`DaisMesh`, `RuneRingMesh`, `ColumnMesh`, `BrokenArchMesh`, `BalustradeMesh`, `BrazierMesh`, `MonolithMesh`), 3 material slots (`StoneMaterial`, `TrimMaterial`, `RuneEmissiveMaterial`), lighting properties, `SetMeshes`, `SetMaterials`, quiet `Resolve*()` methods, and `CollectPreloadedAssets(TArray<TObjectPtr<UObject>>& OutAssets) const`
  - `UBattleJuiceTheme::DefaultAscendSequence`, `SetDefaultAscendSequence(ULevelSequence*)`, `ResolveDefaultAscendSequence() const`
  - `UCombatantDefinition::AscendSequenceOverride`, `SetAscendSequenceOverride(ULevelSequence*)`, `ResolveAscendSequence() const`
  - `UBattleEncounterDefinition::ArenaTheme`, `SetArenaTheme(UBattleArenaTheme*)`, `ResolveArenaTheme() const`

- [ ] **Step 1: Write the failing test `BattleArenaThemeTests.cpp` and add `EAscendCinematicMode` assertions to `AscendantUserSettingsTests.cpp` and `BattleOptionsModelTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleArenaThemeTests.cpp`:

```cpp
#include "Data/BattleArenaTheme.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "Engine/StaticMesh.h"
#include "LevelSequence.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleArenaThemeSpec, "Ascendant.Game.Data.ArenaTheme", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleArenaThemeSpec)

void FBattleArenaThemeSpec::Define()
{
	It(TEXT("stores and resolves arena meshes materials and preloaded assets quietly"), [this]()
	{
		UBattleArenaTheme* Theme = NewObject<UBattleArenaTheme>(GetTransientPackage());
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* BasicMat = LoadObject<UMaterialInterface>(
			nullptr,
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!TestNotNull(TEXT("Cube loaded"), Cube)
			|| !TestNotNull(TEXT("Cylinder loaded"), Cylinder)
			|| !TestNotNull(TEXT("BasicShapeMaterial loaded"), BasicMat))
		{
			return;
		}

		Theme->SetMeshes(Cylinder, Cylinder, Cube, Cube, Cube, Cube, Cube);
		Theme->SetMaterials(BasicMat, BasicMat, BasicMat);

		TestEqual(TEXT("DaisMesh resolved"), Theme->ResolveDaisMesh(), Cylinder);
		TestEqual(TEXT("RuneRingMesh resolved"), Theme->ResolveRuneRingMesh(), Cylinder);
		TestEqual(TEXT("ColumnMesh resolved"), Theme->ResolveColumnMesh(), Cube);
		TestEqual(TEXT("BrokenArchMesh resolved"), Theme->ResolveBrokenArchMesh(), Cube);
		TestEqual(TEXT("BalustradeMesh resolved"), Theme->ResolveBalustradeMesh(), Cube);
		TestEqual(TEXT("BrazierMesh resolved"), Theme->ResolveBrazierMesh(), Cube);
		TestEqual(TEXT("MonolithMesh resolved"), Theme->ResolveMonolithMesh(), Cube);
		TestEqual(TEXT("StoneMaterial resolved"), Theme->ResolveStoneMaterial(), BasicMat);
		TestEqual(TEXT("TrimMaterial resolved"), Theme->ResolveTrimMaterial(), BasicMat);
		TestEqual(TEXT("RuneEmissiveMaterial resolved"), Theme->ResolveRuneEmissiveMaterial(), BasicMat);

		TArray<TObjectPtr<UObject>> Preloaded;
		Theme->CollectPreloadedAssets(Preloaded);
		TestEqual(TEXT("three unique assets preloaded"), Preloaded.Num(), 3);

		// Bogus soft path resolves quietly to nullptr without warnings
		Theme->DaisMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/DoesNotExist/SM_Missing.SM_Missing")));
		TestNull(TEXT("missing soft mesh returns nullptr quietly"), Theme->ResolveDaisMesh());
	});

	It(TEXT("links ArenaTheme and Ascend LevelSequence slots on encounter hero and juice definitions"), [this]()
	{
		UBattleArenaTheme* ArenaTheme = NewObject<UBattleArenaTheme>(GetTransientPackage());
		ULevelSequence* DefaultSeq = NewObject<ULevelSequence>(GetTransientPackage());
		ULevelSequence* HeroSeq = NewObject<ULevelSequence>(GetTransientPackage());

		UBattleJuiceTheme* Juice = NewObject<UBattleJuiceTheme>(GetTransientPackage());
		Juice->SetDefaultAscendSequence(DefaultSeq);
		TestEqual(TEXT("Juice resolves DefaultAscendSequence"), Juice->ResolveDefaultAscendSequence(), DefaultSeq);

		UCombatantDefinition* Hero = NewObject<UCombatantDefinition>(GetTransientPackage());
		Hero->SetAscendSequenceOverride(HeroSeq);
		TestEqual(TEXT("Hero resolves AscendSequenceOverride"), Hero->ResolveAscendSequence(), HeroSeq);

		UBattleEncounterDefinition* Encounter = NewObject<UBattleEncounterDefinition>(GetTransientPackage());
		Encounter->SetArenaTheme(ArenaTheme);
		TestEqual(TEXT("Encounter resolves ArenaTheme"), Encounter->ResolveArenaTheme(), ArenaTheme);
	});
}

#endif
```

In `Source/AscendantGame/Private/Tests/AscendantUserSettingsTests.cpp`:
- In the first `It(...)`, assert `TestEqual(TEXT("default AscendCinematicMode Full"), Settings->GetAscendCinematicMode(), EAscendCinematicMode::Full);`.
- In the third `It(...)`, set `Settings->SetAscendCinematicMode(EAscendCinematicMode::Short);`, verify `GetAscendCinematicMode() == EAscendCinematicMode::Short`, call `Settings->SetToDefaults();`, and verify `GetAscendCinematicMode() == EAscendCinematicMode::Full`.

In `Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp`:
- Save/restore `AscendCinematicMode` in `FScopedUserSettingsRestore`.
- Update the 8-row navigation assertions to the 9-row layout (`TimingAssist=0`, `AutoStrike=1`, `AudioBeatGuide=2`, `AscendCinematics=3`, `MusicVolume=4`, `SfxVolume=5`, `LatencyOffset=6`, `Calibrate=7`, `Close=8`) — including `PC->OnNavigate(0, 7)` (instead of `6`) to reach `Calibrate` in the calibration routing test — and test `Adjust(1)` / `Adjust(-1)` / `Confirm()` cycling `Full -> Short -> Off -> Full` and `IsDirty()` tracking on `AscendCinematics`.

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL with `'Data/BattleArenaTheme.h' file not found` and `'LevelSequence.h' file not found`.

- [ ] **Step 3: Implement module dependencies, `UBattleArenaTheme`, sequence slots, `EAscendCinematicMode`, 9-row Options UI, and string table keys**

Update `Source/AscendantGame/AscendantGame.Build.cs`:

```csharp
using UnrealBuildTool;

public class AscendantGame : ModuleRules
{
	public AscendantGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bWarningsAsErrors = true;
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"UMG",
			"Slate",
			"SlateCore",
			"DeveloperSettings",
			"Niagara",
			"LevelSequence",
			"MovieScene",
			"MovieSceneTracks",
			"CinematicCamera",
			"AssetRegistry",
			"BattleCore"
		});
	}
}
```

Create `Source/AscendantGame/Public/Data/BattleArenaTheme.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/SoftObjectPtr.h"
#include "BattleArenaTheme.generated.h"

UCLASS(BlueprintType)
class ASCENDANTGAME_API UBattleArenaTheme : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> DaisMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> RuneRingMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> ColumnMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> BrokenArchMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> BalustradeMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> BrazierMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meshes")
	TSoftObjectPtr<UStaticMesh> MonolithMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> StoneMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> TrimMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> RuneEmissiveMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float SunIntensity = 5.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FLinearColor SunColor = FLinearColor(1.0f, 0.84f, 0.66f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FRotator SunRotation = FRotator(-28.0, -40.0, 0.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float SkyIntensity = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float BrazierLightIntensity = 4200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FLinearColor BrazierColor = FLinearColor(1.0f, 0.62f, 0.28f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FLinearColor BaseRuneColor = FLinearColor(0.28f, 0.56f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float BaseRuneEmissiveStrength = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float AscendedSkyDimMultiplier = 0.38f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	float AscendedRuneEmissiveBoost = 4.2f;

	UFUNCTION(BlueprintCallable, Category="Arena")
	void SetMeshes(
		UStaticMesh* InDais,
		UStaticMesh* InRuneRing,
		UStaticMesh* InColumn,
		UStaticMesh* InBrokenArch,
		UStaticMesh* InBalustrade,
		UStaticMesh* InBrazier,
		UStaticMesh* InMonolith);

	UFUNCTION(BlueprintCallable, Category="Arena")
	void SetMaterials(
		UMaterialInterface* InStone,
		UMaterialInterface* InTrim,
		UMaterialInterface* InRuneEmissive);

	UStaticMesh* ResolveDaisMesh() const;
	UStaticMesh* ResolveRuneRingMesh() const;
	UStaticMesh* ResolveColumnMesh() const;
	UStaticMesh* ResolveBrokenArchMesh() const;
	UStaticMesh* ResolveBalustradeMesh() const;
	UStaticMesh* ResolveBrazierMesh() const;
	UStaticMesh* ResolveMonolithMesh() const;

	UMaterialInterface* ResolveStoneMaterial() const;
	UMaterialInterface* ResolveTrimMaterial() const;
	UMaterialInterface* ResolveRuneEmissiveMaterial() const;

	void CollectPreloadedAssets(TArray<TObjectPtr<UObject>>& OutAssets) const;
};
```

Create `Source/AscendantGame/Private/Data/BattleArenaTheme.cpp`:

```cpp
#include "Data/BattleArenaTheme.h"
#include "Data/CombatantAnimSet.h"

void UBattleArenaTheme::SetMeshes(
	UStaticMesh* InDais,
	UStaticMesh* InRuneRing,
	UStaticMesh* InColumn,
	UStaticMesh* InBrokenArch,
	UStaticMesh* InBalustrade,
	UStaticMesh* InBrazier,
	UStaticMesh* InMonolith)
{
	DaisMesh = TSoftObjectPtr<UStaticMesh>(InDais);
	RuneRingMesh = TSoftObjectPtr<UStaticMesh>(InRuneRing);
	ColumnMesh = TSoftObjectPtr<UStaticMesh>(InColumn);
	BrokenArchMesh = TSoftObjectPtr<UStaticMesh>(InBrokenArch);
	BalustradeMesh = TSoftObjectPtr<UStaticMesh>(InBalustrade);
	BrazierMesh = TSoftObjectPtr<UStaticMesh>(InBrazier);
	MonolithMesh = TSoftObjectPtr<UStaticMesh>(InMonolith);
}

void UBattleArenaTheme::SetMaterials(
	UMaterialInterface* InStone,
	UMaterialInterface* InTrim,
	UMaterialInterface* InRuneEmissive)
{
	StoneMaterial = TSoftObjectPtr<UMaterialInterface>(InStone);
	TrimMaterial = TSoftObjectPtr<UMaterialInterface>(InTrim);
	RuneEmissiveMaterial = TSoftObjectPtr<UMaterialInterface>(InRuneEmissive);
}

UStaticMesh* UBattleArenaTheme::ResolveDaisMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(DaisMesh); }
UStaticMesh* UBattleArenaTheme::ResolveRuneRingMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(RuneRingMesh); }
UStaticMesh* UBattleArenaTheme::ResolveColumnMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(ColumnMesh); }
UStaticMesh* UBattleArenaTheme::ResolveBrokenArchMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(BrokenArchMesh); }
UStaticMesh* UBattleArenaTheme::ResolveBalustradeMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(BalustradeMesh); }
UStaticMesh* UBattleArenaTheme::ResolveBrazierMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(BrazierMesh); }
UStaticMesh* UBattleArenaTheme::ResolveMonolithMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(MonolithMesh); }

UMaterialInterface* UBattleArenaTheme::ResolveStoneMaterial() const { return AscendantAnimData::ResolveSoftAssetQuietly(StoneMaterial); }
UMaterialInterface* UBattleArenaTheme::ResolveTrimMaterial() const { return AscendantAnimData::ResolveSoftAssetQuietly(TrimMaterial); }
UMaterialInterface* UBattleArenaTheme::ResolveRuneEmissiveMaterial() const { return AscendantAnimData::ResolveSoftAssetQuietly(RuneEmissiveMaterial); }

void UBattleArenaTheme::CollectPreloadedAssets(TArray<TObjectPtr<UObject>>& OutAssets) const
{
	auto AddIfValid = [&OutAssets](UObject* Obj)
	{
		if (Obj)
		{
			OutAssets.AddUnique(Obj);
		}
	};
	AddIfValid(ResolveDaisMesh());
	AddIfValid(ResolveRuneRingMesh());
	AddIfValid(ResolveColumnMesh());
	AddIfValid(ResolveBrokenArchMesh());
	AddIfValid(ResolveBalustradeMesh());
	AddIfValid(ResolveBrazierMesh());
	AddIfValid(ResolveMonolithMesh());
	AddIfValid(ResolveStoneMaterial());
	AddIfValid(ResolveTrimMaterial());
	AddIfValid(ResolveRuneEmissiveMaterial());
}
```

Extend `BattleJuiceTheme.h/.cpp` with:
- `#include "LevelSequence.h"` in `BattleJuiceTheme.h`
- `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cinematics") TSoftObjectPtr<ULevelSequence> DefaultAscendSequence;`
- `UFUNCTION(BlueprintCallable, Category="Juice") void SetDefaultAscendSequence(ULevelSequence* InSequence);`
- `ULevelSequence* ResolveDefaultAscendSequence() const;` (using `AscendantAnimData::ResolveSoftAssetQuietly(DefaultAscendSequence)` and warmed in `PreloadAll()`).

Extend `BattleDefinitions.h/.cpp` with:
- `#include "Data/BattleArenaTheme.h"` and `#include "LevelSequence.h"` in `BattleDefinitions.h`
- On `UCombatantDefinition`:
  - `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ascension") TSoftObjectPtr<ULevelSequence> AscendSequenceOverride;`
  - `UFUNCTION(BlueprintCallable, Category="Ascension") void SetAscendSequenceOverride(ULevelSequence* InSequence);`
  - `ULevelSequence* ResolveAscendSequence() const;`
- On `UBattleEncounterDefinition`:
  - `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TSoftObjectPtr<UBattleArenaTheme> ArenaTheme;`
  - `UFUNCTION(BlueprintCallable, Category="Presentation") void SetArenaTheme(UBattleArenaTheme* InArenaTheme);`
  - `UBattleArenaTheme* ResolveArenaTheme() const;`

Extend `AscendantUserSettings.h/.cpp`:
- Define:
  ```cpp
  UENUM(BlueprintType)
  enum class EAscendCinematicMode : uint8
  {
      Full,
      Short,
      Off
  };
  ```
- Add `UPROPERTY(Config) EAscendCinematicMode AscendCinematicMode = EAscendCinematicMode::Full;`, `EAscendCinematicMode GetAscendCinematicMode() const;`, `void SetAscendCinematicMode(EAscendCinematicMode InMode);` (sanitizing out-of-range enum byte values back to `EAscendCinematicMode::Full`), and reset `AscendCinematicMode = EAscendCinematicMode::Full;` in `SetToDefaults()`.

Extend `BattleOptionsModel.h/.cpp`, `BattleOptionsWidget.h/.cpp`, `BattleText.cpp`, `BattleUI.csv`, and `BattlePlayerController.cpp`:
- In `BattleOptionsModel.h`:
  - Include `"Settings/AscendantUserSettings.h"`.
  - `enum class EBattleOptionRow : uint8 { TimingAssist, AutoStrike, AudioBeatGuide, AscendCinematics, MusicVolume, SfxVolume, LatencyOffset, Calibrate, Close };` (`NumRows = 9`).
  - Add trailing defaulted parameter `EAscendCinematicMode InAscendCinematicMode = EAscendCinematicMode::Full` to `Open(...)`.
  - Add `EAscendCinematicMode GetAscendCinematicMode() const { return AscendCinematicMode; }` and `void SetAscendCinematicMode(EAscendCinematicMode InMode);`.
  - In `Adjust(Direction)` on `AscendCinematics`: step `(static_cast<int32>(AscendCinematicMode) + StepSign + 3) % 3`; in `Confirm()` on `AscendCinematics`: cycle forward `(static_cast<int32>(AscendCinematicMode) + 1) % 3` and return `EBattleOptionsAction::None`; include `AscendCinematicMode != InitialAscendCinematicMode` in `IsDirty()`.
- In `BattleText.cpp` & `Content/Localization/StringTables/BattleUI.csv`, add:
  - `Options_AscendCinematics,"Ascension Cinematics"`
  - `Options_CineFull,"Full"`
  - `Options_CineShort,"Short"`
  - `Options_CineOff,"Off"`
  - `Hint_SkipCinematic,"Confirm / Back: Skip"`
- In `BattleOptionsWidget.h/.cpp`: set `NumOptionRows = 9`, insert `TEXT("Options_AscendCinematics")` at index `3`, and format `EAscendCinematicMode` with `Options_CineFull` / `Options_CineShort` / `Options_CineOff`.
- In `BattlePlayerController.cpp`: pass `UserSettings->GetAscendCinematicMode()` into `OptionsModel.Open(...)`, persist `UserSettings->SetAscendCinematicMode(OptionsModel.GetAscendCinematicMode())` in `CloseOptionsAndApply()`, play `MenuConfirm` when `Confirm()` cycles `AscendCinematics`, and include `OptionsModel.GetAscendCinematicMode() != PrevCineMode` in `OnNavigate`'s `bChanged` check.

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.Data.ArenaTheme
scripts/test.sh Ascendant.Game.Settings
scripts/test.sh Ascendant.Game.UI
```
Expected: Build succeeds with 0 warnings; `ArenaTheme`, `Settings.User`, `UI.OptionsModel`, and `UI.Text` all PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/AscendantGame.Build.cs \
        Source/AscendantGame/Public/Data/BattleArenaTheme.h \
        Source/AscendantGame/Private/Data/BattleArenaTheme.cpp \
        Source/AscendantGame/Public/Data/BattleJuiceTheme.h \
        Source/AscendantGame/Private/Data/BattleJuiceTheme.cpp \
        Source/AscendantGame/Public/Data/BattleDefinitions.h \
        Source/AscendantGame/Private/Data/BattleDefinitions.cpp \
        Source/AscendantGame/Public/Settings/AscendantUserSettings.h \
        Source/AscendantGame/Private/Settings/AscendantUserSettings.cpp \
        Source/AscendantGame/Public/UI/BattleOptionsModel.h \
        Source/AscendantGame/Private/UI/BattleOptionsModel.cpp \
        Source/AscendantGame/Public/UI/BattleOptionsWidget.h \
        Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp \
        Source/AscendantGame/Private/UI/BattleText.cpp \
        Content/Localization/StringTables/BattleUI.csv \
        Source/AscendantGame/Private/Game/BattlePlayerController.cpp \
        Source/AscendantGame/Private/Tests/BattleArenaThemeTests.cpp \
        Source/AscendantGame/Private/Tests/AscendantUserSettingsTests.cpp \
        Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp
git commit -m "feat(data): add UBattleArenaTheme sequence slots and Ascension Cinematics option"
```

---

### Task 2: Pure-C++ `FBattleCinematicPlanner` & `FBattleArenaLayout`

**Files:**
- Create: `Source/AscendantGame/Public/Cinematics/BattleCinematicPlanner.h`
- Create: `Source/AscendantGame/Private/Cinematics/BattleCinematicPlanner.cpp`
- Create: `Source/AscendantGame/Public/Arena/BattleArenaLayout.h`
- Create: `Source/AscendantGame/Private/Arena/BattleArenaLayout.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleCinematicPlannerTests.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleArenaLayoutTests.cpp`

**Interfaces:**
- Consumes: `EAscendCinematicMode` (`Public/Settings/AscendantUserSettings.h`).
- Produces:
  - `struct FBattleCinematicContext`, `struct FBattleCinematicPlan`, `class FBattleCinematicPlanner` (`PlanAscendCinematic`)
  - `struct FBattleArenaPlacement`, `class FBattleArenaLayout` (`CameraCorridorMinDeg = 55.0`, `CameraCorridorMaxDeg = 125.0`, `IsAngleInCameraCorridor`, `Build`, `EvaluateMonolithZOffset`, `EvaluateBrazierFlickerMultiplier`)

- [ ] **Step 1: Write the failing tests `BattleCinematicPlannerTests.cpp` and `BattleArenaLayoutTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleCinematicPlannerTests.cpp`:

```cpp
#include "Cinematics/BattleCinematicPlanner.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleCinematicPlannerSpec, "Ascendant.Game.Cinematics.Planner", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCinematicPlannerSpec)

void FBattleCinematicPlannerSpec::Define()
{
	It(TEXT("plans Full Short and Off modes with accurate play rates holds and hero TransformOrigin"), [this]()
	{
		FBattleCinematicContext Ctx;
		Ctx.bHasSequenceAsset = true;
		Ctx.SequenceDurationSeconds = 2.60f;
		Ctx.FallbackPacingSeconds = 1.20f;
		Ctx.HeroSlotTransform = FTransform(FRotator(0.0, 35.0, 0.0), FVector(-340.0, 180.0, 0.0), FVector(1.12, 1.12, 1.12));
		Ctx.HeroTint = FLinearColor(0.82f, 0.25f, 0.20f, 1.0f);

		// Full mode
		Ctx.Mode = EAscendCinematicMode::Full;
		const FBattleCinematicPlan FullPlan = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestTrue(TEXT("Full plays sequence"), FullPlan.bShouldPlaySequence);
		TestTrue(TEXT("Full shows letterbox"), FullPlan.bShowLetterbox);
		TestNearlyEqual(TEXT("Full PlayRate is 1"), FullPlan.PlayRate, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Full hold equals 2x60s"), FullPlan.HoldDurationSeconds, 2.60f, 1e-3f);
		TestTrue(TEXT("TransformOrigin preserves hero location"), FullPlan.TransformOrigin.GetLocation().Equals(FVector(-340.0, 180.0, 0.0), 1e-3));
		TestTrue(TEXT("TransformOrigin aligns yaw along +X"), FullPlan.TransformOrigin.GetRotation().GetForwardVector().Equals(FVector::ForwardVector, 1e-3));
		TestTrue(TEXT("TransformOrigin normalizes scale to 1"), FullPlan.TransformOrigin.GetScale3D().Equals(FVector::OneVector, 1e-3));
		TestTrue(TEXT("KeyLightColor warmed toward gold"), FullPlan.KeyLightColor.R > 0.80f && FullPlan.KeyLightColor.G > Ctx.HeroTint.G);

		// Short mode
		Ctx.Mode = EAscendCinematicMode::Short;
		const FBattleCinematicPlan ShortPlan = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestTrue(TEXT("Short plays sequence"), ShortPlan.bShouldPlaySequence);
		TestNearlyEqual(TEXT("Short PlayRate is 2x2"), ShortPlan.PlayRate, 2.2f, 1e-4f);
		TestNearlyEqual(TEXT("Short hold is 2x60 divided by 2x2"), ShortPlan.HoldDurationSeconds, 2.60f / 2.2f, 1e-3f);

		// Off mode
		Ctx.Mode = EAscendCinematicMode::Off;
		const FBattleCinematicPlan OffPlan = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestFalse(TEXT("Off skips sequence"), OffPlan.bShouldPlaySequence);
		TestFalse(TEXT("Off hides letterbox"), OffPlan.bShowLetterbox);
		TestNearlyEqual(TEXT("Off uses compact 0x55s hold"), OffPlan.HoldDurationSeconds, 0.55f, 1e-3f);
	});

	It(TEXT("skips sequence during AutoPlay unless explicitly allowed or when sequence asset is missing"), [this]()
	{
		FBattleCinematicContext Ctx;
		Ctx.Mode = EAscendCinematicMode::Full;
		Ctx.bHasSequenceAsset = true;
		Ctx.SequenceDurationSeconds = 2.60f;
		Ctx.FallbackPacingSeconds = 0.0f; // Instant pacing
		Ctx.bAutoPlay = true;
		Ctx.bAllowCinematicsInAutoPlay = false;

		const FBattleCinematicPlan AutoSkipped = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestFalse(TEXT("AutoPlay skips sequence by default"), AutoSkipped.bShouldPlaySequence);
		TestNearlyEqual(TEXT("Instant pacing yields zero hold"), AutoSkipped.HoldDurationSeconds, 0.0f, 1e-4f);

		Ctx.bAllowCinematicsInAutoPlay = true;
		const FBattleCinematicPlan AutoAllowed = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestTrue(TEXT("bAllowCinematicsInAutoPlay enables sequence"), AutoAllowed.bShouldPlaySequence);
		TestNearlyEqual(TEXT("Allowed AutoPlay uses full duration"), AutoAllowed.HoldDurationSeconds, 2.60f, 1e-3f);

		Ctx.bHasSequenceAsset = false;
		Ctx.FallbackPacingSeconds = 1.20f;
		const FBattleCinematicPlan MissingAsset = FBattleCinematicPlanner::PlanAscendCinematic(Ctx);
		TestFalse(TEXT("Missing asset falls back cleanly"), MissingAsset.bShouldPlaySequence);
		TestNearlyEqual(TEXT("Missing asset caps fallback hold at 0x55s"), MissingAsset.HoldDurationSeconds, 0.55f, 1e-3f);
	});
}

#endif
```

Create `Source/AscendantGame/Private/Tests/BattleArenaLayoutTests.cpp`:

```cpp
#include "Arena/BattleArenaLayout.h"
#include "Arena/BattleFormation.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleArenaLayoutSpec, "Ascendant.Game.Arena.Layout", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleArenaLayoutSpec)

void FBattleArenaLayoutSpec::Define()
{
	It(TEXT("places sanctum architecture deterministically at Z zero while keeping the +Y camera corridor unobstructed"), [this]()
	{
		const FVector Center(100.0, -50.0, 0.0);
		const FBattleArenaPlacement Layout = FBattleArenaLayout::Build(Center);

		TestTrue(TEXT("Dais centered at ArenaCenter Z=0"), Layout.DaisTransform.GetLocation().Equals(Center, 1e-3));
		TestNearlyEqual(TEXT("RuneRing sits just above Z=0"), static_cast<float>(Layout.RuneRingTransform.GetLocation().Z), 0.5f, 1e-3f);

		TestEqual(TEXT("10 fluted columns placed"), Layout.ColumnTransforms.Num(), 10);
		TestEqual(TEXT("4 broken arches placed"), Layout.BrokenArchTransforms.Num(), 4);
		TestEqual(TEXT("10 balustrade curbs placed"), Layout.BalustradeTransforms.Num(), 10);
		TestEqual(TEXT("6 braziers placed"), Layout.BrazierTransforms.Num(), 6);
		TestEqual(TEXT("6 brazier lights placed"), Layout.BrazierLightLocations.Num(), 6);
		TestEqual(TEXT("8 outer monoliths placed"), Layout.MonolithTransforms.Num(), 8);
		TestEqual(TEXT("8 monolith bob phases generated"), Layout.MonolithBobPhases.Num(), 8);

		auto AngleFromCenterDeg = [&Center](const FVector& Pos) -> double
		{
			const FVector Delta = Pos - Center;
			double Deg = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
			if (Deg < 0.0)
			{
				Deg += 360.0;
			}
			return Deg;
		};

		// No tall column, arch, or brazier may sit inside [55..125] deg (+Y camera viewing corridor) or inside combat zone (< 950 cm).
		for (const FTransform& Col : Layout.ColumnTransforms)
		{
			const double Dist2D = FVector::Dist2D(Col.GetLocation(), Center);
			TestTrue(TEXT("column outside combat zone"), Dist2D >= 1250.0);
			TestFalse(TEXT("column outside +Y camera corridor"), FBattleArenaLayout::IsAngleInCameraCorridor(AngleFromCenterDeg(Col.GetLocation())));
		}
		for (const FTransform& Arch : Layout.BrokenArchTransforms)
		{
			TestFalse(TEXT("broken arch outside +Y camera corridor"), FBattleArenaLayout::IsAngleInCameraCorridor(AngleFromCenterDeg(Arch.GetLocation())));
		}
		for (int32 BrazierIdx = 0; BrazierIdx < Layout.BrazierTransforms.Num(); ++BrazierIdx)
		{
			const FVector BrazierPos = Layout.BrazierTransforms[BrazierIdx].GetLocation();
			TestTrue(TEXT("brazier outside combatant formation"), FVector::Dist2D(BrazierPos, Center) >= 1000.0);
			TestFalse(TEXT("brazier outside +Y camera corridor"), FBattleArenaLayout::IsAngleInCameraCorridor(AngleFromCenterDeg(BrazierPos)));
			TestTrue(TEXT("brazier light sits above pedestal"), Layout.BrazierLightLocations[BrazierIdx].Z > BrazierPos.Z + 120.0);
		}
		for (const FTransform& Mono : Layout.MonolithTransforms)
		{
			TestTrue(TEXT("monolith floats outside inner sanctum"), FVector::Dist2D(Mono.GetLocation(), Center) >= 1600.0);
			TestTrue(TEXT("monolith elevated above floor"), Mono.GetLocation().Z >= 150.0);
		}

		// Bob and flicker helpers remain bounded and smooth
		const float BobA = FBattleArenaLayout::EvaluateMonolithZOffset(0.0, 0.0f);
		const float BobB = FBattleArenaLayout::EvaluateMonolithZOffset(1.25, 0.0f);
		TestTrue(TEXT("monolith bob bounded within +/- 30 cm"), FMath::Abs(BobA) <= 30.0f && FMath::Abs(BobB) <= 30.0f);
		TestTrue(TEXT("monolith bob varies over time"), !FMath::IsNearlyEqual(BobA, BobB, 1e-3f));

		const float Flicker = FBattleArenaLayout::EvaluateBrazierFlickerMultiplier(0.73, 2);
		TestTrue(TEXT("brazier flicker stays in subtle [0.85..1.15] band"), Flicker >= 0.85f && Flicker <= 1.15f);
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL with `'Cinematics/BattleCinematicPlanner.h' file not found`.

- [ ] **Step 3: Implement `BattleCinematicPlanner.h/.cpp` and `BattleArenaLayout.h/.cpp`**

Create `Source/AscendantGame/Public/Cinematics/BattleCinematicPlanner.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Settings/AscendantUserSettings.h"

struct ASCENDANTGAME_API FBattleCinematicContext
{
	EAscendCinematicMode Mode = EAscendCinematicMode::Full;
	bool bAutoPlay = false;
	bool bAllowCinematicsInAutoPlay = false;
	bool bHasSequenceAsset = false;
	float SequenceDurationSeconds = 2.60f;
	float FallbackPacingSeconds = 0.55f;
	FTransform HeroSlotTransform = FTransform::Identity;
	FLinearColor HeroTint = FLinearColor::White;
};

struct ASCENDANTGAME_API FBattleCinematicPlan
{
	bool bShouldPlaySequence = false;
	float PlayRate = 1.0f;
	float HoldDurationSeconds = 0.0f;
	FTransform TransformOrigin = FTransform::Identity;
	FLinearColor KeyLightColor = FLinearColor::White;
	bool bShowLetterbox = false;
};

/**
 * Pure-C++ UObject-free planner for Ascension Sequencer playback, hero-slot origin framing, and hold timing.
 */
class ASCENDANTGAME_API FBattleCinematicPlanner
{
public:
	static constexpr float ShortModePlayRate = 2.2f;
	static constexpr float MaxFallbackHoldSeconds = 0.55f;

	static FBattleCinematicPlan PlanAscendCinematic(const FBattleCinematicContext& InContext);
};
```

Create `Source/AscendantGame/Private/Cinematics/BattleCinematicPlanner.cpp`:

```cpp
#include "Cinematics/BattleCinematicPlanner.h"

FBattleCinematicPlan FBattleCinematicPlanner::PlanAscendCinematic(const FBattleCinematicContext& InContext)
{
	FBattleCinematicPlan Plan;
	const bool bAllowedInCurrentRun = !InContext.bAutoPlay || InContext.bAllowCinematicsInAutoPlay;
	Plan.bShouldPlaySequence = InContext.bHasSequenceAsset
		&& (InContext.Mode != EAscendCinematicMode::Off)
		&& bAllowedInCurrentRun;

	Plan.PlayRate = (InContext.Mode == EAscendCinematicMode::Short) ? ShortModePlayRate : 1.0f;
	if (Plan.bShouldPlaySequence)
	{
		const float ClampedSeqDuration = FMath::Max(0.20f, InContext.SequenceDurationSeconds);
		Plan.HoldDurationSeconds = ClampedSeqDuration / Plan.PlayRate;
	}
	else
	{
		Plan.HoldDurationSeconds = FMath::Max(0.0f, FMath::Min(MaxFallbackHoldSeconds, InContext.FallbackPacingSeconds));
	}

	// Anchor TransformOrigin at the ascending hero's slot location facing +X toward the enemy formation.
	Plan.TransformOrigin = FTransform(FRotator::ZeroRotator, InContext.HeroSlotTransform.GetLocation(), FVector::OneVector);
	Plan.KeyLightColor = FLinearColor::LerpUsingHSV(InContext.HeroTint, FLinearColor(1.0f, 0.88f, 0.45f, 1.0f), 0.40f);
	Plan.KeyLightColor.A = 1.0f;
	Plan.bShowLetterbox = Plan.bShouldPlaySequence;
	return Plan;
}
```

Create `Source/AscendantGame/Public/Arena/BattleArenaLayout.h`:

```cpp
#pragma once

#include "CoreMinimal.h"

struct ASCENDANTGAME_API FBattleArenaPlacement
{
	FTransform DaisTransform = FTransform::Identity;
	FTransform RuneRingTransform = FTransform::Identity;
	TArray<FTransform> ColumnTransforms;
	TArray<FTransform> BrokenArchTransforms;
	TArray<FTransform> BalustradeTransforms;
	TArray<FTransform> BrazierTransforms;
	TArray<FVector> BrazierLightLocations;
	TArray<FTransform> MonolithTransforms;
	TArray<float> MonolithBobPhases;
};

/**
 * Pure-C++ UObject-free architectural layout planner for the Shattered Astral Sanctum arena.
 */
class ASCENDANTGAME_API FBattleArenaLayout
{
public:
	static constexpr double CameraCorridorMinDeg = 55.0;
	static constexpr double CameraCorridorMaxDeg = 125.0;
	static constexpr double ColumnRadius = 1320.0;
	static constexpr double BalustradeRadius = 1275.0;
	static constexpr double BrazierRadius = 1100.0;

	static bool IsAngleInCameraCorridor(double InAngleDegrees);
	static FBattleArenaPlacement Build(const FVector& InArenaCenter);
	static float EvaluateMonolithZOffset(double InTimeSeconds, float InPhaseRadians);
	static float EvaluateBrazierFlickerMultiplier(double InTimeSeconds, int32 InBrazierIndex);
};
```

Create `Source/AscendantGame/Private/Arena/BattleArenaLayout.cpp`:

```cpp
#include "Arena/BattleArenaLayout.h"

namespace
{
	double NormalizeDegrees360(double InDegrees)
	{
		double Norm = FMath::Fmod(InDegrees, 360.0);
		if (Norm < 0.0)
		{
			Norm += 360.0;
		}
		return Norm;
	}

	FTransform MakeRingTransform(const FVector& Center, double Radius, double AngleDeg, double ZOffset, double ExtraYawDeg = 0.0, double UniformScale = 1.0)
	{
		const double Rad = FMath::DegreesToRadians(AngleDeg);
		const FVector Pos = Center + FVector(FMath::Cos(Rad) * Radius, FMath::Sin(Rad) * Radius, ZOffset);
		// Face inward toward ArenaCenter (+180 deg from radial outward angle)
		const FRotator Rot(0.0, AngleDeg + 180.0 + ExtraYawDeg, 0.0);
		return FTransform(Rot, Pos, FVector(UniformScale));
	}
}

bool FBattleArenaLayout::IsAngleInCameraCorridor(double InAngleDegrees)
{
	const double Norm = NormalizeDegrees360(InAngleDegrees);
	return Norm >= CameraCorridorMinDeg && Norm <= CameraCorridorMaxDeg;
}

FBattleArenaPlacement FBattleArenaLayout::Build(const FVector& InArenaCenter)
{
	FBattleArenaPlacement Out;
	Out.DaisTransform = FTransform(FRotator::ZeroRotator, InArenaCenter, FVector::OneVector);
	Out.RuneRingTransform = FTransform(FRotator::ZeroRotator, InArenaCenter + FVector(0.0, 0.0, 0.5), FVector::OneVector);

	// 12-bay perimeter at 30 deg steps (0, 30, 60, 90, 120, 150, ...): skipping 60 & 120 (& 90) leaves 10 columns outside [55..125] deg!
	const double ColumnAngles[10] = { 0.0, 30.0, 150.0, 180.0, 210.0, 240.0, 270.0, 300.0, 330.0, 345.0 };
	// Symmetric 10-column horseshoe: 5 around -Y/flanks and symmetric pairs at +/-X
	const double SymmetricColumnAngles[10] = { 15.0, 42.0, 138.0, 165.0, 195.0, 225.0, 255.0, 285.0, 315.0, 345.0 };
	(void)ColumnAngles;
	Out.ColumnTransforms.Reserve(10);
	for (double Deg : SymmetricColumnAngles)
	{
		Out.ColumnTransforms.Add(MakeRingTransform(InArenaCenter, ColumnRadius, Deg, 0.0));
	}

	// 4 broken arch lintels spanning rear (-Y) and far flank bays at Z = 430 cm
	const double ArchAngles[4] = { 151.5, 210.0, 270.0, 328.5 };
	Out.BrokenArchTransforms.Reserve(4);
	for (double Deg : ArchAngles)
	{
		// Tangent alignment (+90 deg) so lintel spans along the colonnade arc
		Out.BrokenArchTransforms.Add(MakeRingTransform(InArenaCenter, ColumnRadius, Deg, 430.0, 90.0));
	}

	// 10 low carved balustrade curbs spanning perimeter bays
	const double BalustradeAngles[10] = { 0.0, 28.5, 151.5, 180.0, 210.0, 240.0, 270.0, 300.0, 330.0, 90.0 };
	Out.BalustradeTransforms.Reserve(10);
	for (double Deg : BalustradeAngles)
	{
		Out.BalustradeTransforms.Add(MakeRingTransform(InArenaCenter, BalustradeRadius, Deg, 0.0, 90.0));
	}

	// 6 warm flame braziers framing the combat stage outside the +Y camera corridor
	const double BrazierAngles[6] = { 28.0, 152.0, 204.0, 248.0, 292.0, 336.0 };
	Out.BrazierTransforms.Reserve(6);
	Out.BrazierLightLocations.Reserve(6);
	for (double Deg : BrazierAngles)
	{
		const FTransform BrazierXf = MakeRingTransform(InArenaCenter, BrazierRadius, Deg, 0.0);
		Out.BrazierTransforms.Add(BrazierXf);
		Out.BrazierLightLocations.Add(BrazierXf.GetLocation() + FVector(0.0, 0.0, 162.0));
	}

	// 8 levitating outer monolith shards encircling the horizon backdrop
	const double MonolithAngles[8] = { 18.0, 162.0, 196.0, 228.0, 256.0, 284.0, 312.0, 342.0 };
	const double MonolithRadii[8] = { 1740.0, 1740.0, 1860.0, 1700.0, 1920.0, 1920.0, 1700.0, 1860.0 };
	const double MonolithHeights[8] = { 210.0, 225.0, 320.0, 260.0, 390.0, 375.0, 255.0, 315.0 };
	Out.MonolithTransforms.Reserve(8);
	Out.MonolithBobPhases.Reserve(8);
	for (int32 Idx = 0; Idx < 8; ++Idx)
	{
		FTransform MonoXf = MakeRingTransform(
			InArenaCenter,
			MonolithRadii[Idx],
			MonolithAngles[Idx],
			MonolithHeights[Idx],
			0.0,
			(Idx % 2 == 0) ? 1.0 : 0.86);
		const FRotator Tilted(
			(Idx % 2 == 0) ? 7.0 : -6.0,
			MonoXf.Rotator().Yaw,
			(Idx % 3 == 0) ? 5.0 : -4.0);
		MonoXf.SetRotation(Tilted.Quaternion());
		Out.MonolithTransforms.Add(MonoXf);
		Out.MonolithBobPhases.Add(static_cast<float>(Idx) * 0.785398f);
	}

	return Out;
}

float FBattleArenaLayout::EvaluateMonolithZOffset(double InTimeSeconds, float InPhaseRadians)
{
	return static_cast<float>(FMath::Sin(InTimeSeconds * 1.15 + static_cast<double>(InPhaseRadians))) * 22.0f;
}

float FBattleArenaLayout::EvaluateBrazierFlickerMultiplier(double InTimeSeconds, int32 InBrazierIndex)
{
	const double Phase = static_cast<double>(InBrazierIndex) * 1.37;
	const double WaveA = FMath::Sin(InTimeSeconds * 7.3 + Phase) * 0.07;
	const double WaveB = FMath::Sin(InTimeSeconds * 13.1 + Phase * 1.9) * 0.05;
	return FMath::Clamp(static_cast<float>(1.0 + WaveA + WaveB), 0.85f, 1.15f);
}
```

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.Cinematics.Planner
scripts/test.sh Ascendant.Game.Arena.Layout
```
Expected: Build succeeds with 0 warnings; both specs PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Cinematics/BattleCinematicPlanner.h \
        Source/AscendantGame/Private/Cinematics/BattleCinematicPlanner.cpp \
        Source/AscendantGame/Public/Arena/BattleArenaLayout.h \
        Source/AscendantGame/Private/Arena/BattleArenaLayout.cpp \
        Source/AscendantGame/Private/Tests/BattleCinematicPlannerTests.cpp \
        Source/AscendantGame/Private/Tests/BattleArenaLayoutTests.cpp
git commit -m "feat(cinematics): add pure-C++ FBattleCinematicPlanner and FBattleArenaLayout"
```

---

### Task 3: C++ `UBattleSequenceSeedLibrary` & Runtime `UBattleCinematicPlayer`

**Files:**
- Create: `Source/AscendantGame/Public/Cinematics/BattleSequenceSeedLibrary.h`
- Create: `Source/AscendantGame/Private/Cinematics/BattleSequenceSeedLibrary.cpp`
- Create: `Source/AscendantGame/Public/Cinematics/BattleCinematicPlayer.h`
- Create: `Source/AscendantGame/Private/Cinematics/BattleCinematicPlayer.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleSequenceSeedTests.cpp`

**Interfaces:**
- Consumes:
  - `FBattleCinematicPlanner`, `FBattleCinematicContext`, `FBattleCinematicPlan` (Task 2)
  - `UCombatantDefinition::ResolveAscendSequence`, `UBattleJuiceTheme::ResolveDefaultAscendSequence` (Task 1)
  - UE 5.8 `ULevelSequence`, `ALevelSequenceActor`, `ULevelSequencePlayer`, `UDefaultLevelSequenceInstanceData`, `UMovieScene`, `UMovieSceneCameraCutTrack`, `UMovieSceneCameraCutSection`, `UMovieScene3DTransformTrack`, `UMovieScene3DTransformSection`, `ACineCameraActor`, `UCineCameraComponent`
- Produces:
  - `enum class EBattleAscendCameraProfile : uint8 { Default, Rhen, Iselle, Brannoc }`
  - `UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(ULevelSequence*, EBattleAscendCameraProfile)`
  - `UBattleSequenceSeedLibrary::CreateOrUpdateAscendSequenceAsset(const FString& InPackagePath, const FString& InAssetName, EBattleAscendCameraProfile InProfile)`
  - `UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(const ULevelSequence* InSequence, double InTimeSeconds, FTransform& OutTransform)`
  - `DECLARE_MULTICAST_DELEGATE_OneParam(FOnBattleCinematicStateChanged, bool /*bActive*/)`
  - `class UBattleCinematicPlayer : public UObject` (`InitializeForEncounter`, `StartAscendCinematic`, `TickCinematic`, `SkipActiveCinematic`, `Shutdown`, `IsCinematicActive`, `GetActiveSequence`, `GetActiveTransformOrigin`, `GetPreloadedSequenceCount`, `OnCinematicStateChanged`)

- [ ] **Step 1: Write the failing test `BattleSequenceSeedTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleSequenceSeedTests.cpp`:

```cpp
#include "Cinematics/BattleSequenceSeedLibrary.h"
#include "LevelSequence.h"
#include "MovieScene.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSequenceSeedSpec, "Ascendant.Game.Cinematics.SequenceSeed", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSequenceSeedSpec)

void FBattleSequenceSeedSpec::Define()
{
	It(TEXT("populates 3-shot LevelSequences for Default Rhen Iselle and Brannoc aimed accurately at the hero"), [this]()
	{
		const EBattleAscendCameraProfile Profiles[] = {
			EBattleAscendCameraProfile::Default,
			EBattleAscendCameraProfile::Rhen,
			EBattleAscendCameraProfile::Iselle,
			EBattleAscendCameraProfile::Brannoc
		};

		FTransform RhenOrbitXf = FTransform::Identity;
		FTransform IselleOrbitXf = FTransform::Identity;
		FTransform BrannocOrbitXf = FTransform::Identity;

		for (EBattleAscendCameraProfile Profile : Profiles)
		{
			ULevelSequence* Seq = NewObject<ULevelSequence>(GetTransientPackage());
			TestTrue(TEXT("PopulateAscendLevelSequence succeeded"), UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(Seq, Profile));

			UMovieScene* MovieScene = Seq->GetMovieScene();
			if (!TestNotNull(TEXT("MovieScene initialized"), MovieScene))
			{
				continue;
			}

			TestEqual(TEXT("three camera cuts created"), MovieScene->GetCameraCutTrack() ? MovieScene->GetCameraCutTrack()->GetAllSections().Num() : 0, 3);

			const double DurationSec = MovieScene->GetTickResolution().AsSeconds(MovieScene->GetPlaybackRange().Size<FFrameNumber>());
			TestNearlyEqual(TEXT("playback duration is 2x60s"), static_cast<float>(DurationSec), 2.60f, 0.02f);

			// Verify camera aims toward the ascending hero focus region across all 3 shots
			const double SampleTimes[] = { 0.15, 0.70, 1.05, 1.65, 2.20 };
			const FVector HeroAimRegion(30.0, 0.0, 128.0);
			for (double SampleT : SampleTimes)
			{
				FTransform CamXf = FTransform::Identity;
				if (TestTrue(TEXT("evaluated active camera cut transform"), UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(Seq, SampleT, CamXf)))
				{
					const FVector ToHero = (HeroAimRegion - CamXf.GetLocation()).GetSafeNormal();
					const double AimDot = FVector::DotProduct(CamXf.GetRotation().GetForwardVector(), ToHero);
					TestTrue(
						FString::Printf(TEXT("profile %d at %.2fs aims toward hero (dot=%.3f)"), static_cast<int32>(Profile), SampleT, AimDot),
						AimDot > 0.88);
					TestTrue(TEXT("camera stays above floor"), CamXf.GetLocation().Z >= 35.0);
				}
			}

			if (Profile == EBattleAscendCameraProfile::Rhen)
			{
				UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(Seq, 1.35, RhenOrbitXf);
			}
			else if (Profile == EBattleAscendCameraProfile::Iselle)
			{
				UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(Seq, 1.35, IselleOrbitXf);
			}
			else if (Profile == EBattleAscendCameraProfile::Brannoc)
			{
				UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(Seq, 1.35, BrannocOrbitXf);
			}
		}

		// Confirm the 3 heroes have genuinely distinct Shot 2 camera choreographies
		TestTrue(TEXT("Rhen and Iselle orbit trajectories differ"), FVector::Dist(RhenOrbitXf.GetLocation(), IselleOrbitXf.GetLocation()) > 40.0);
		TestTrue(TEXT("Iselle and Brannoc orbit trajectories differ"), FVector::Dist(IselleOrbitXf.GetLocation(), BrannocOrbitXf.GetLocation()) > 40.0);
		TestTrue(TEXT("Rhen and Brannoc orbit trajectories differ"), FVector::Dist(RhenOrbitXf.GetLocation(), BrannocOrbitXf.GetLocation()) > 30.0);
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL with `'Cinematics/BattleSequenceSeedLibrary.h' file not found`.

- [ ] **Step 3: Implement `BattleSequenceSeedLibrary.h/.cpp` and `BattleCinematicPlayer.h/.cpp`**

Create `Source/AscendantGame/Public/Cinematics/BattleSequenceSeedLibrary.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BattleSequenceSeedLibrary.generated.h"

class ULevelSequence;

UENUM(BlueprintType)
enum class EBattleAscendCameraProfile : uint8
{
	Default,
	Rhen,
	Iselle,
	Brannoc
};

UCLASS()
class ASCENDANTGAME_API UBattleSequenceSeedLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static constexpr double SequenceLengthSeconds = 2.60;

	/** Populates InSequence with a 3-shot hero-origin-relative Ascension camera choreography. */
	UFUNCTION(BlueprintCallable, Category="Cinematics")
	static bool PopulateAscendLevelSequence(ULevelSequence* InSequence, EBattleAscendCameraProfile InProfile);

	/** Editor asset helper for Content/Python/seed_battle_content.py. Returns nullptr outside WITH_EDITOR. */
	UFUNCTION(BlueprintCallable, Category="Cinematics")
	static ULevelSequence* CreateOrUpdateAscendSequenceAsset(
		const FString& InPackagePath,
		const FString& InAssetName,
		EBattleAscendCameraProfile InProfile);

	/** Evaluates the active camera-cut 3D transform at InTimeSeconds (hero-local TransformOrigin space). */
	static bool EvaluateShotCameraTransform(const ULevelSequence* InSequence, double InTimeSeconds, FTransform& OutTransform);
};
```

Create `Source/AscendantGame/Private/Cinematics/BattleSequenceSeedLibrary.cpp`:

```cpp
#include "Cinematics/BattleSequenceSeedLibrary.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "LevelSequence.h"
#include "Math/RotationMatrix.h"
#include "MovieScene.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "Sections/MovieScene3DTransformSection.h"
#include "Sections/MovieSceneCameraCutSection.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "UObject/Package.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/PackageName.h"
#endif

namespace
{
	struct FCameraPoseKey
	{
		double TimeSeconds = 0.0;
		FVector Location = FVector::ZeroVector;
		FVector LookAt = FVector(0.0, 0.0, 128.0);
	};

	struct FShotSpec
	{
		const TCHAR* Name = TEXT("Cam_Shot");
		float FocalLengthMm = 35.0f;
		double StartSeconds = 0.0;
		double EndSeconds = 1.0;
		TArray<FCameraPoseKey> Keys;
	};

	FRotator AimAtTarget(const FVector& CamLocation, const FVector& TargetLocation)
	{
		const FVector AimDir = (TargetLocation - CamLocation).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		return FRotationMatrix::MakeFromXZ(AimDir, FVector::UpVector).Rotator();
	}

	void BuildProfileShots(EBattleAscendCameraProfile InProfile, TArray<FShotSpec>& OutShots)
	{
		OutShots.Reset();

		// Shot 1 (0.00 - 0.85 s): Low heroic push-in on hands/weapon & chest gathering Spirit energy
		FShotSpec Shot1;
		Shot1.Name = TEXT("Cam_CloseUp");
		Shot1.FocalLengthMm = 35.0f;
		Shot1.StartSeconds = 0.00;
		Shot1.EndSeconds = 0.85;
		Shot1.Keys = {
			{ 0.00, FVector(165.0, 130.0, 82.0), FVector(10.0, 0.0, 118.0) },
			{ 0.85, FVector(128.0, 96.0, 102.0), FVector(12.0, 0.0, 128.0) }
		};
		OutShots.Add(Shot1);

		// Shot 2 (0.85 - 1.85 s): Per-hero signature transformation crane / orbit reveal
		FShotSpec Shot2;
		Shot2.Name = TEXT("Cam_OrbitReveal");
		Shot2.FocalLengthMm = 28.0f;
		Shot2.StartSeconds = 0.85;
		Shot2.EndSeconds = 1.85;
		switch (InProfile)
		{
		case EBattleAscendCameraProfile::Rhen:
			// Blazing low-to-high rising cleave reveal
			Shot2.Keys = {
				{ 0.85, FVector(190.0, -145.0, 68.0), FVector(15.0, 0.0, 126.0) },
				{ 1.35, FVector(85.0, 225.0, 148.0), FVector(20.0, 0.0, 134.0) },
				{ 1.85, FVector(-140.0, 240.0, 210.0), FVector(35.0, 0.0, 136.0) }
			};
			break;

		case EBattleAscendCameraProfile::Iselle:
			// Swift 150-degree aerial spiral crane
			Shot2.Keys = {
				{ 0.85, FVector(230.0, 155.0, 185.0), FVector(15.0, 0.0, 132.0) },
				{ 1.35, FVector(-65.0, 265.0, 235.0), FVector(20.0, 0.0, 136.0) },
				{ 1.85, FVector(-205.0, 140.0, 155.0), FVector(35.0, 0.0, 132.0) }
			};
			break;

		case EBattleAscendCameraProfile::Brannoc:
			// Earth-shaking low anvil push & imposing upward tilt
			Shot2.FocalLengthMm = 24.0f;
			Shot2.Keys = {
				{ 0.85, FVector(175.0, 180.0, 52.0), FVector(15.0, 0.0, 126.0) },
				{ 1.35, FVector(115.0, 245.0, 62.0), FVector(20.0, 0.0, 134.0) },
				{ 1.85, FVector(-95.0, 275.0, 118.0), FVector(35.0, 0.0, 136.0) }
			};
			break;

		case EBattleAscendCameraProfile::Default:
		default:
			Shot2.Keys = {
				{ 0.85, FVector(195.0, -110.0, 95.0), FVector(15.0, 0.0, 128.0) },
				{ 1.35, FVector(65.0, 235.0, 150.0), FVector(20.0, 0.0, 134.0) },
				{ 1.85, FVector(-135.0, 225.0, 175.0), FVector(35.0, 0.0, 134.0) }
			};
			break;
		}
		OutShots.Add(Shot2);

		// Shot 3 (1.85 - 2.60 s): Dramatic over-the-shoulder heroic lock toward the enemy line
		FShotSpec Shot3;
		Shot3.Name = TEXT("Cam_HeroLock");
		Shot3.FocalLengthMm = 40.0f;
		Shot3.StartSeconds = 1.85;
		Shot3.EndSeconds = UBattleSequenceSeedLibrary::SequenceLengthSeconds;
		Shot3.Keys = {
			{ 1.85, FVector(-225.0, 185.0, 150.0), FVector(65.0, 0.0, 132.0) },
			{ UBattleSequenceSeedLibrary::SequenceLengthSeconds, FVector(-255.0, 215.0, 158.0), FVector(85.0, 0.0, 130.0) }
		};
		OutShots.Add(Shot3);
	}
}

bool UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(ULevelSequence* InSequence, EBattleAscendCameraProfile InProfile)
{
	if (!InSequence)
	{
		return false;
	}

	// Re-initialize cleanly so repeated seeding overwrites stale bindings/tracks without duplicates.
	InSequence->Initialize();
	UMovieScene* MovieScene = InSequence->GetMovieScene();
	if (!MovieScene)
	{
		return false;
	}

	const FFrameRate TickRes(24000, 1);
	const FFrameRate DisplayRate(60, 1);
	MovieScene->SetTickResolutionDirectly(TickRes);
	MovieScene->SetDisplayRate(DisplayRate);

	const FFrameNumber StartFrame(0);
	const FFrameNumber EndFrame = TickRes.AsFrameNumber(SequenceLengthSeconds);
	MovieScene->SetPlaybackRange(TRange<FFrameNumber>(StartFrame, EndFrame));

	if (UMovieSceneTrack* ExistingCut = MovieScene->GetCameraCutTrack())
	{
		MovieScene->RemoveCameraCutTrack();
		(void)ExistingCut;
	}
	UMovieSceneCameraCutTrack* CutTrack = Cast<UMovieSceneCameraCutTrack>(
		MovieScene->AddCameraCutTrack(UMovieSceneCameraCutTrack::StaticClass()));
	if (!CutTrack)
	{
		return false;
	}

	TArray<FShotSpec> Shots;
	BuildProfileShots(InProfile, Shots);

	for (const FShotSpec& Shot : Shots)
	{
		ACineCameraActor* TemplateCam = NewObject<ACineCameraActor>(
			GetTransientPackage(),
			MakeUniqueObjectName(GetTransientPackage(), ACineCameraActor::StaticClass(), FName(Shot.Name)));
		if (UCineCameraComponent* CineComp = TemplateCam->GetCineCameraComponent())
		{
			CineComp->CurrentFocalLength = Shot.FocalLengthMm;
			CineComp->FocusSettings.FocusMethod = ECameraFocusMethod::Disable;
		}

		const FGuid CamGuid = static_cast<UMovieSceneSequence*>(InSequence)->CreateSpawnable(TemplateCam);
		if (!CamGuid.IsValid())
		{
			return false;
		}

		UMovieScene3DTransformTrack* TransformTrack = MovieScene->AddTrack<UMovieScene3DTransformTrack>(CamGuid);
		UMovieScene3DTransformSection* TransformSection = TransformTrack
			? Cast<UMovieScene3DTransformSection>(TransformTrack->CreateNewSection())
			: nullptr;
		if (!TransformTrack || !TransformSection)
		{
			return false;
		}

		TransformSection->SetRange(TRange<FFrameNumber>::All());
		TransformSection->SetUseQuaternionInterpolation(true);
		TransformTrack->AddSection(*TransformSection);

		TArrayView<FMovieSceneDoubleChannel*> Channels = TransformSection->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();
		if (Channels.Num() < 9)
		{
			return false;
		}

		for (const FCameraPoseKey& PoseKey : Shot.Keys)
		{
			const FFrameNumber KeyFrame = TickRes.AsFrameNumber(PoseKey.TimeSeconds);
			const FRotator AimRot = AimAtTarget(PoseKey.Location, PoseKey.LookAt);

			Channels[0]->AddCubicKey(KeyFrame, PoseKey.Location.X);
			Channels[1]->AddCubicKey(KeyFrame, PoseKey.Location.Y);
			Channels[2]->AddCubicKey(KeyFrame, PoseKey.Location.Z);
			// UMovieScene3DTransformSection Rotation[0..2] = (Roll, Pitch, Yaw)
			Channels[3]->AddCubicKey(KeyFrame, AimRot.Roll);
			Channels[4]->AddCubicKey(KeyFrame, AimRot.Pitch);
			Channels[5]->AddCubicKey(KeyFrame, AimRot.Yaw);
			Channels[6]->AddCubicKey(KeyFrame, 1.0);
			Channels[7]->AddCubicKey(KeyFrame, 1.0);
			Channels[8]->AddCubicKey(KeyFrame, 1.0);
		}
		for (int32 ChanIdx = 0; ChanIdx < 9; ++ChanIdx)
		{
			Channels[ChanIdx]->AutoSetTangents();
		}

		const FFrameNumber CutStart = TickRes.AsFrameNumber(Shot.StartSeconds);
		const FFrameNumber CutEnd = TickRes.AsFrameNumber(Shot.EndSeconds);
		if (UMovieSceneCameraCutSection* CutSection = CutTrack->AddNewCameraCut(
			UE::MovieScene::FRelativeObjectBindingID(CamGuid),
			CutStart))
		{
			CutSection->SetRange(TRange<FFrameNumber>(CutStart, CutEnd));
		}
	}

	MovieScene->MarkPackageDirty();
	InSequence->MarkPackageDirty();
	return true;
}

ULevelSequence* UBattleSequenceSeedLibrary::CreateOrUpdateAscendSequenceAsset(
	const FString& InPackagePath,
	const FString& InAssetName,
	EBattleAscendCameraProfile InProfile)
{
#if WITH_EDITOR
	if (InPackagePath.IsEmpty() || InAssetName.IsEmpty())
	{
		return nullptr;
	}

	const FString FullPackageName = InPackagePath / InAssetName;
	const FString ObjectPath = FString::Printf(TEXT("%s.%s"), *FullPackageName, *InAssetName);

	ULevelSequence* Sequence = nullptr;
	bool bCreatedNew = false;
	if (FPackageName::DoesPackageExist(FullPackageName))
	{
		Sequence = LoadObject<ULevelSequence>(nullptr, *ObjectPath);
	}
	if (!Sequence)
	{
		UPackage* Package = CreatePackage(*FullPackageName);
		if (!Package)
		{
			return nullptr;
		}
		Package->FullyLoad();
		Sequence = NewObject<ULevelSequence>(Package, *InAssetName, RF_Public | RF_Standalone | RF_Transactional);
		bCreatedNew = (Sequence != nullptr);
	}
	if (!Sequence || !PopulateAscendLevelSequence(Sequence, InProfile))
	{
		return nullptr;
	}
	if (bCreatedNew)
	{
		FAssetRegistryModule::AssetCreated(Sequence);
	}
	return Sequence;
#else
	(void)InPackagePath;
	(void)InAssetName;
	(void)InProfile;
	return nullptr;
#endif
}

bool UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(
	const ULevelSequence* InSequence,
	double InTimeSeconds,
	FTransform& OutTransform)
{
	if (!InSequence || !InSequence->GetMovieScene())
	{
		return false;
	}

	const UMovieScene* MovieScene = InSequence->GetMovieScene();
	const UMovieSceneTrack* CutTrack = MovieScene->GetCameraCutTrack();
	if (!CutTrack)
	{
		return false;
	}

	const FFrameRate TickRes = MovieScene->GetTickResolution();
	const FFrameTime EvalTime = TickRes.AsFrameTime(InTimeSeconds);
	const FFrameNumber EvalFrame = EvalTime.FloorToFrame();

	FGuid ActiveCamGuid;
	for (UMovieSceneSection* Sec : CutTrack->GetAllSections())
	{
		const UMovieSceneCameraCutSection* CutSec = Cast<UMovieSceneCameraCutSection>(Sec);
		if (CutSec && CutSec->GetRange().Contains(EvalFrame))
		{
			ActiveCamGuid = CutSec->GetCameraBindingID().GetGuid();
			break;
		}
	}
	if (!ActiveCamGuid.IsValid())
	{
		return false;
	}

	const UMovieScene3DTransformTrack* TransformTrack = MovieScene->FindTrack<UMovieScene3DTransformTrack>(ActiveCamGuid);
	if (!TransformTrack || TransformTrack->GetAllSections().Num() == 0)
	{
		return false;
	}

	UMovieScene3DTransformSection* TransformSec = Cast<UMovieScene3DTransformSection>(TransformTrack->GetAllSections()[0]);
	if (!TransformSec)
	{
		return false;
	}

	TArrayView<FMovieSceneDoubleChannel*> Channels = TransformSec->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();
	if (Channels.Num() < 6)
	{
		return false;
	}

	double Values[6] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
	for (int32 Idx = 0; Idx < 6; ++Idx)
	{
		Channels[Idx]->Evaluate(EvalTime, Values[Idx]);
	}

	const FVector Pos(Values[0], Values[1], Values[2]);
	const FRotator Rot(Values[4], Values[5], Values[3]); // FRotator(InPitch, InYaw, InRoll)
	OutTransform = FTransform(Rot, Pos, FVector::OneVector);
	return true;
}
```

Create `Source/AscendantGame/Public/Cinematics/BattleCinematicPlayer.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BattleCinematicPlayer.generated.h"

class ABattleDirector;
class AActor;
class ALevelSequenceActor;
class UBattleEncounterDefinition;
class ULevelSequence;
class ULevelSequencePlayer;
class UWorld;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBattleCinematicStateChanged, bool /*bActive*/);

/**
 * Thin UE runtime controller for Sequencer Ascension transformation cinematics.
 */
UCLASS(Transient)
class ASCENDANTGAME_API UBattleCinematicPlayer : public UObject
{
	GENERATED_BODY()

public:
	void InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter);
	bool StartAscendCinematic(
		ABattleDirector& InDirector,
		int32 InHeroCombatantIndex,
		const FTransform& InHeroSlotTransform,
		const FLinearColor& InHeroTint);
	void TickCinematic(float InUndilatedDeltaSeconds);
	void SkipActiveCinematic();
	void Shutdown();

	bool IsCinematicActive() const { return bCinematicActive; }
	ULevelSequence* GetActiveSequence() const { return ActiveSequence.Get(); }
	FTransform GetActiveTransformOrigin() const { return ActiveTransformOrigin; }
	int32 GetPreloadedSequenceCount() const { return PreloadedSequences.Num(); }

	FOnBattleCinematicStateChanged OnCinematicStateChanged;

private:
	ULevelSequence* ResolveAscendSequenceForHero(int32 InHeroCombatantIndex) const;
	void FinishCinematicInternal(bool bRestoreViewTarget);

	TWeakObjectPtr<UWorld> CachedWorld;
	TWeakObjectPtr<const UBattleEncounterDefinition> CachedEncounter;
	TWeakObjectPtr<ABattleDirector> ActiveDirector;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULevelSequence>> PreloadedSequences;

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequence> ActiveSequence;

	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> ActiveSequenceActor;

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequencePlayer> ActiveSequencePlayer;

	UPROPERTY(Transient)
	TObjectPtr<AActor> ActiveKeyLightActor;

	FTransform ActiveTransformOrigin = FTransform::Identity;
	int32 ActiveHoldId = INDEX_NONE;
	float ElapsedSeconds = 0.0f;
	float ExpectedDurationSeconds = 0.0f;
	bool bCinematicActive = false;
};
```

Create `Source/AscendantGame/Private/Cinematics/BattleCinematicPlayer.cpp`:

```cpp
#include "Cinematics/BattleCinematicPlayer.h"
#include "Arena/BattleCameraRig.h"
#include "Battle/BattleDirector.h"
#include "Cinematics/BattleCinematicPlanner.h"
#include "Components/PointLightComponent.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "DefaultLevelSequenceInstanceData.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"
#include "Settings/AscendantUserSettings.h"

void UBattleCinematicPlayer::InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter)
{
	Shutdown();
	CachedWorld = InWorld;
	CachedEncounter = InEncounter;
	PreloadedSequences.Reset();

	if (!InEncounter)
	{
		return;
	}

	if (UBattleJuiceTheme* Juice = InEncounter->ResolveJuiceTheme())
	{
		if (ULevelSequence* DefaultSeq = Juice->ResolveDefaultAscendSequence())
		{
			PreloadedSequences.AddUnique(DefaultSeq);
		}
	}

	for (const TObjectPtr<UCombatantDefinition>& HeroDef : InEncounter->Party)
	{
		if (HeroDef)
		{
			if (ULevelSequence* HeroSeq = HeroDef->ResolveAscendSequence())
			{
				PreloadedSequences.AddUnique(HeroSeq);
			}
		}
	}
}

ULevelSequence* UBattleCinematicPlayer::ResolveAscendSequenceForHero(int32 InHeroCombatantIndex) const
{
	const UBattleEncounterDefinition* Encounter = CachedEncounter.Get();
	if (!Encounter)
	{
		return nullptr;
	}

	if (Encounter->Party.IsValidIndex(InHeroCombatantIndex) && Encounter->Party[InHeroCombatantIndex])
	{
		if (ULevelSequence* HeroOverride = Encounter->Party[InHeroCombatantIndex]->ResolveAscendSequence())
		{
			return HeroOverride;
		}
	}

	if (UBattleJuiceTheme* Juice = Encounter->ResolveJuiceTheme())
	{
		return Juice->ResolveDefaultAscendSequence();
	}
	return nullptr;
}

bool UBattleCinematicPlayer::StartAscendCinematic(
	ABattleDirector& InDirector,
	int32 InHeroCombatantIndex,
	const FTransform& InHeroSlotTransform,
	const FLinearColor& InHeroTint)
{
	FinishCinematicInternal(false);

	UWorld* World = InDirector.GetWorld();
	if (!World)
	{
		return false;
	}

	ULevelSequence* Sequence = ResolveAscendSequenceForHero(InHeroCombatantIndex);
	float SeqDuration = 2.60f;
	if (Sequence && Sequence->GetMovieScene())
	{
		const UMovieScene* MS = Sequence->GetMovieScene();
		SeqDuration = static_cast<float>(MS->GetTickResolution().AsSeconds(MS->GetPlaybackRange().Size<FFrameNumber>()));
	}

	EAscendCinematicMode Mode = EAscendCinematicMode::Full;
	if (const UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		Mode = UserSettings->GetAscendCinematicMode();
	}

	FBattleCinematicContext Context;
	Context.Mode = Mode;
	Context.bAutoPlay = InDirector.bAutoPlay;
	Context.bAllowCinematicsInAutoPlay = InDirector.bAllowCinematicsInAutoPlay;
	Context.bHasSequenceAsset = (Sequence != nullptr);
	Context.SequenceDurationSeconds = SeqDuration;
	Context.FallbackPacingSeconds = InDirector.Pacing.Ascended;
	Context.HeroSlotTransform = InHeroSlotTransform;
	Context.HeroTint = InHeroTint;

	const FBattleCinematicPlan Plan = FBattleCinematicPlanner::PlanAscendCinematic(Context);
	ActiveDirector = &InDirector;
	ActiveTransformOrigin = Plan.TransformOrigin;
	ElapsedSeconds = 0.0f;
	ExpectedDurationSeconds = Plan.HoldDurationSeconds;

	if (!Plan.bShouldPlaySequence || !Sequence)
	{
		if (Plan.HoldDurationSeconds > 0.0f)
		{
			ActiveHoldId = InDirector.AcquirePresentationHold();
			bCinematicActive = false;
			// Non-sequence fallback hold ticks down via ExpectedDurationSeconds without entering letterbox/skip state.
		}
		return false;
	}

	ActiveHoldId = InDirector.AcquirePresentationHold();

	FMovieSceneSequencePlaybackSettings PlaybackSettings;
	PlaybackSettings.bAutoPlay = false;
	PlaybackSettings.PlayRate = Plan.PlayRate;
	PlaybackSettings.bRestoreState = true;
	PlaybackSettings.bDisableCameraCuts = false;

	ALevelSequenceActor* SpawnedSeqActor = nullptr;
	ULevelSequencePlayer* CreatedPlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(
		World,
		Sequence,
		PlaybackSettings,
		SpawnedSeqActor);

	if (!CreatedPlayer || !SpawnedSeqActor)
	{
		if (ActiveHoldId != INDEX_NONE)
		{
			InDirector.ReleasePresentationHold(ActiveHoldId);
			ActiveHoldId = INDEX_NONE;
		}
		return false;
	}

	SpawnedSeqActor->bOverrideInstanceData = true;
	if (UDefaultLevelSequenceInstanceData* InstanceData = Cast<UDefaultLevelSequenceInstanceData>(SpawnedSeqActor->DefaultInstanceData))
	{
		InstanceData->TransformOrigin = Plan.TransformOrigin;
	}

	// Spawn transient hero-tinted Lumen key light illuminating the ascending warrior
	FActorSpawnParameters LightSpawnParams;
	LightSpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector LightWorldLoc = Plan.TransformOrigin.TransformPosition(FVector(135.0, 65.0, 145.0));
	if (AActor* KeyLightHost = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(LightWorldLoc), LightSpawnParams))
	{
		UPointLightComponent* KeyLight = NewObject<UPointLightComponent>(KeyLightHost, TEXT("AscendKeyLight"));
		KeyLightHost->SetRootComponent(KeyLight);
		KeyLight->SetMobility(EComponentMobility::Movable);
		KeyLight->SetWorldLocation(LightWorldLoc);
		KeyLight->SetIntensity(6800.0f);
		KeyLight->SetAttenuationRadius(720.0f);
		KeyLight->SetLightColor(Plan.KeyLightColor);
		KeyLight->SetCastShadows(false);
		KeyLight->RegisterComponent();
		ActiveKeyLightActor = KeyLightHost;
	}

	ActiveSequence = Sequence;
	ActiveSequenceActor = SpawnedSeqActor;
	ActiveSequencePlayer = CreatedPlayer;
	bCinematicActive = true;

	CreatedPlayer->OnNativeFinished.AddUObject(this, &UBattleCinematicPlayer::SkipActiveCinematic);
	CreatedPlayer->SetPlayRate(Plan.PlayRate);
	CreatedPlayer->Play();

	OnCinematicStateChanged.Broadcast(true);
	return true;
}

void UBattleCinematicPlayer::TickCinematic(float InUndilatedDeltaSeconds)
{
	if (InUndilatedDeltaSeconds <= 0.0f || (ActiveHoldId == INDEX_NONE && !bCinematicActive))
	{
		return;
	}

	ElapsedSeconds += InUndilatedDeltaSeconds;
	const float SafetyAllowance = bCinematicActive ? 0.25f : 0.0f;
	if (ElapsedSeconds >= (ExpectedDurationSeconds + SafetyAllowance))
	{
		FinishCinematicInternal(bCinematicActive);
	}
}

void UBattleCinematicPlayer::SkipActiveCinematic()
{
	if (!bCinematicActive && ActiveHoldId == INDEX_NONE)
	{
		return;
	}
	FinishCinematicInternal(true);
}

void UBattleCinematicPlayer::Shutdown()
{
	FinishCinematicInternal(false);
	PreloadedSequences.Reset();
	CachedWorld.Reset();
	CachedEncounter.Reset();
}

void UBattleCinematicPlayer::FinishCinematicInternal(bool bRestoreViewTarget)
{
	const bool bWasActive = bCinematicActive;
	bCinematicActive = false;

	if (ActiveSequencePlayer)
	{
		ActiveSequencePlayer->OnNativeFinished.RemoveAll(this);
		if (ActiveSequencePlayer->IsPlaying())
		{
			ActiveSequencePlayer->Stop();
		}
		ActiveSequencePlayer->RestoreState();
		ActiveSequencePlayer = nullptr;
	}

	if (IsValid(ActiveSequenceActor))
	{
		ActiveSequenceActor->Destroy();
	}
	ActiveSequenceActor = nullptr;
	ActiveSequence = nullptr;

	if (IsValid(ActiveKeyLightActor))
	{
		ActiveKeyLightActor->Destroy();
	}
	ActiveKeyLightActor = nullptr;

	ABattleDirector* Director = ActiveDirector.Get();
	if (bRestoreViewTarget && Director && Director->GetWorld())
	{
		if (ABattleCameraRig* CameraRig = Director->GetCameraRig())
		{
			if (APlayerController* PC = Director->GetWorld()->GetFirstPlayerController())
			{
				PC->SetViewTarget(CameraRig);
			}
		}
	}

	if (ActiveHoldId != INDEX_NONE)
	{
		const int32 HoldToRelease = ActiveHoldId;
		ActiveHoldId = INDEX_NONE;
		if (Director)
		{
			Director->ReleasePresentationHold(HoldToRelease);
		}
	}

	ElapsedSeconds = 0.0f;
	ExpectedDurationSeconds = 0.0f;
	ActiveDirector.Reset();

	if (bWasActive)
	{
		OnCinematicStateChanged.Broadcast(false);
	}
}
```

*Note:* Add `UPROPERTY(EditAnywhere, Category="Cinematics") bool bAllowCinematicsInAutoPlay = false;` on `ABattleDirector` (`BattleDirector.h`) in this task so `UBattleCinematicPlayer.cpp` compiles cleanly!

- [ ] **Step 4: Build and run tests to verify GREEN**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Cinematics`
Expected: Build succeeds with 0 warnings; `Ascendant.Game.Cinematics.Planner` and `Ascendant.Game.Cinematics.SequenceSeed` both PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Battle/BattleDirector.h \
        Source/AscendantGame/Public/Cinematics/BattleSequenceSeedLibrary.h \
        Source/AscendantGame/Private/Cinematics/BattleSequenceSeedLibrary.cpp \
        Source/AscendantGame/Public/Cinematics/BattleCinematicPlayer.h \
        Source/AscendantGame/Private/Cinematics/BattleCinematicPlayer.cpp \
        Source/AscendantGame/Private/Tests/BattleSequenceSeedTests.cpp
git commit -m "feat(cinematics): add UBattleSequenceSeedLibrary and UBattleCinematicPlayer"
```

---

### Task 4: `ABattleArena`, `ABattleDirector`, `UBattleHUDWidget` & `ABattlePlayerController` Integration

**Files:**
- Modify: `Source/AscendantGame/Public/Arena/BattleArena.h:1-61`
- Modify: `Source/AscendantGame/Private/Arena/BattleArena.cpp:1-154`
- Modify: `Source/AscendantGame/Public/Battle/BattleDirector.h:1-130`
- Modify: `Source/AscendantGame/Private/Battle/BattleDirector.cpp:90-650`
- Modify: `Source/AscendantGame/Public/UI/BattleHUDWidget.h:40-124`
- Modify: `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp:180-285`
- Modify: `Source/AscendantGame/Private/Game/BattlePlayerController.cpp:140-158, 525-685`
- Test: `Source/AscendantGame/Private/Tests/BattleCinematicAndArenaWorldTests.cpp`

**Interfaces:**
- Consumes: `UBattleArenaTheme` (Task 1), `FBattleArenaLayout` (Task 2), `UBattleCinematicPlayer` & `UBattleSequenceSeedLibrary` (Task 3).
- Produces:
  - `ABattleArena::SetArenaTheme(UBattleArenaTheme*)`, `SetAscensionMood(bool bInActive, const FLinearColor& InAccentColor)`, `IsUsingArenaTheme() const`, `GetAscensionMoodAlpha() const`, `GetColumnInstanceCount() const`, `GetBrazierLightCount() const`
  - `ABattleDirector::IsCinematicActive() const`, `SkipActiveCinematic()`, `GetCinematicPlayer() const`, `GetArena() const`, `OnCinematicStateChanged`
  - `UBattleHUDWidget::SetCinematicMode(bool bInActive)`, `IsLetterboxVisible() const`
  - `ABattlePlayerController`: view-target guard during active cinematic + `Confirm`/`Back` skip routing

- [ ] **Step 1: Write the failing test `BattleCinematicAndArenaWorldTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleCinematicAndArenaWorldTests.cpp`:

```cpp
#include "Arena/BattleArena.h"
#include "Battle/BattleDirector.h"
#include "Cinematics/BattleCinematicPlayer.h"
#include "Cinematics/BattleSequenceSeedLibrary.h"
#include "Data/BattleArenaTheme.h"
#include "Data/BattleJuiceTheme.h"
#include "Game/BattlePlayerController.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleHUDWidget.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "LevelSequence.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedCineTestWorld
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

		~FScopedCineTestWorld()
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

	UBattleArenaTheme* MakeTransientArenaTheme()
	{
		UBattleArenaTheme* Theme = NewObject<UBattleArenaTheme>(GetTransientPackage());
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		Theme->SetMeshes(Cylinder, Cylinder, Cube, Cube, Cube, Cube, Cube);
		Theme->SetMaterials(Mat, Mat, Mat);
		return Theme;
	}
}

BEGIN_DEFINE_SPEC(FBattleCinematicAndArenaWorldSpec, "Ascendant.Game.Battle.CinematicsAndArena", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCinematicAndArenaWorldSpec)

void FBattleCinematicAndArenaWorldSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("plays Sequencer Ascension cinematic shows letterbox dims arena sky and skips cleanly on Confirm"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created test world"), TestWorld.Create()))
		{
			return;
		}

		UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get();
		const EAscendCinematicMode SavedMode = UserSettings ? UserSettings->GetAscendCinematicMode() : EAscendCinematicMode::Full;
		if (UserSettings)
		{
			UserSettings->SetAscendCinematicMode(EAscendCinematicMode::Full);
		}

		ULevelSequence* HeroSeq = NewObject<ULevelSequence>(GetTransientPackage());
		UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(HeroSeq, EBattleAscendCameraProfile::Rhen);

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 21);
		// Give hero fast 1-beat 100-SP chain so 1 attack fills Spirit to 100
		Encounter->Party[0]->ChainStrikes[0]->Beats.SetNum(1);
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].TargetTime = 0.50;
		Encounter->Party[0]->ChainStrikes[0]->Beats[0].SpiritGain = 100;
		Encounter->Party[0]->SetAscendSequenceOverride(HeroSeq);
		Encounter->Enemies[0]->MaxHP = 900;
		Encounter->SetArenaTheme(MakeTransientArenaTheme());

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 50.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->Pacing.Ascended = 2.60f;
		Director->bAutoPlay = false;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("PC spawned"), PC) || !TestNotNull(TEXT("Arena spawned"), Director->GetArena()))
		{
			return;
		}

		TestTrue(TEXT("Arena uses themed Nanite assembly"), Director->GetArena()->IsUsingArenaTheme());
		TestEqual(TEXT("Arena spawned 10 columns"), Director->GetArena()->GetColumnInstanceCount(), 10);
		TestEqual(TEXT("Arena spawned 6 brazier lights"), Director->GetArena()->GetBrazierLightCount(), 6);
		TestEqual(TEXT("CinematicPlayer preloaded 1 sequence"), Director->GetCinematicPlayer()->GetPreloadedSequenceCount(), 1);

		// Reach hero turn 1 -> Attack -> land beat to gain 100 SP
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 60.0;
		TestWorld.Tick(0.016f);
		Director->StrikePressedAt(60.50);

		for (int32 Step = 0; Step < 30 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Hero reached turn 2 with full SP"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		// Submit Ascend -> triggers Sequencer cinematic, presentation hold, letterbox, and reactive arena mood
		TestEqual(TEXT("Ascend submitted"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
		FakeNow += 0.016;
		TestWorld.Tick(0.016f);

		TestTrue(TEXT("Cinematic active after Ascended event"), Director->IsCinematicActive());
		TestEqual(TEXT("Flow held in Presenting during cinematic"), Director->GetFlowState(), EBattleFlowState::Presenting);
		TestEqual(TEXT("Active sequence is HeroSeq"), Director->GetCinematicPlayer()->GetActiveSequence(), HeroSeq);
		if (UBattleHUDWidget* Hud = PC->GetHUDWidget())
		{
			TestTrue(TEXT("HUD letterbox visible during cinematic"), Hud->IsLetterboxVisible());
		}

		FakeNow += 0.30;
		TestWorld.Tick(0.30f);
		TestTrue(TEXT("Arena Ascension mood ramps up"), Director->GetArena()->GetAscensionMoodAlpha() > 0.40f);

		// Pressing Confirm on ABattlePlayerController skips the active cinematic immediately and releases the hold!
		PC->HandleConfirm();
		TestFalse(TEXT("Cinematic stopped on Confirm skip"), Director->IsCinematicActive());
		if (UBattleHUDWidget* Hud = PC->GetHUDWidget())
		{
			TestFalse(TEXT("HUD letterbox hidden after skip"), Hud->IsLetterboxVisible());
		}

		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Battle resumed to AwaitingCommand after skip"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		// Arena mood remains active while the hero's 3 Ascended turns are active
		TestTrue(TEXT("Arena mood stays active while hero is Ascended"), Director->GetArena()->GetAscensionMoodAlpha() > 0.40f);

		if (UserSettings)
		{
			UserSettings->SetAscendCinematicMode(SavedMode);
		}
	});

	It(TEXT("preserves grey-box arena fallback when ArenaTheme is unset and cleans up cinematic on RestartBattle"), [this]()
	{
		FScopedCineTestWorld TestWorld;
		if (!TestTrue(TEXT("created fallback world"), TestWorld.Create()))
		{
			return;
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = MakeTransientEncounter(1, 1, 9);
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		TestNotNull(TEXT("Arena spawned"), Director->GetArena());
		TestFalse(TEXT("Arena stays in grey-box fallback when ArenaTheme is null"), Director->GetArena()->IsUsingArenaTheme());
		Director->RestartBattle();
		TestFalse(TEXT("No active cinematic after RestartBattle"), Director->IsCinematicActive());
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL because `IsUsingArenaTheme`, `GetColumnInstanceCount`, `GetBrazierLightCount`, `GetAscensionMoodAlpha`, `IsCinematicActive`, `GetCinematicPlayer`, `GetArena`, and `IsLetterboxVisible` are not yet declared.

- [ ] **Step 3: Update `BattleArena.h/.cpp`, `BattleDirector.h/.cpp`, `BattleHUDWidget.h/.cpp`, and `BattlePlayerController.cpp`**

In `Source/AscendantGame/Public/Arena/BattleArena.h` and `Private/Arena/BattleArena.cpp`:
- Enable `PrimaryActorTick.bCanEverTick = true;`.
- Add themed components: `DaisComp` (`UStaticMeshComponent`), `RuneRingComp` (`UStaticMeshComponent`), `ColumnsHISM`, `BrokenArchesHISM`, `BalustradesHISM`, `BraziersHISM`, `MonolithsHISM` (`UInstancedStaticMeshComponent`), and `TArray<TObjectPtr<UPointLightComponent>> BrazierLights` (6 movable non-shadow-casting warm lights with `AttenuationRadius = 880.0f`).
- Add `UPROPERTY(Transient)` GC roots: `LoadedArenaTheme`, `TArray<TObjectPtr<UObject>> PreloadedThemeAssets`, `StoneMID`, `TrimMID`, `RuneMID`, `BrazierEmberMID`, `MonolithRuneMID`.
- Implement `SetArenaTheme(UBattleArenaTheme* InTheme)`:
  - When `InTheme == nullptr` or `InTheme->ResolveDaisMesh() == nullptr`: hide themed components & brazier lights, show grey-box `FloorMesh` + `PillarRing`, reset `SunLight` (`6.0f`) and `SkyLight` (`1.0f`), set `bUsingArenaTheme = false`.
  - When valid: `bUsingArenaTheme = true;`, hide `FloorMesh` & `PillarRing`, call `InTheme->CollectPreloadedAssets(PreloadedThemeAssets)`, build `CachedPlacement = FBattleArenaLayout::Build(FVector::ZeroVector)` (relative to `SceneRoot`), populate mesh & HISM instances + 6 `BrazierLights`, create MIDs from `ResolveStoneMaterial()` / `ResolveTrimMaterial()` / `ResolveRuneEmissiveMaterial()` (falling back to `ResolveArenaGreyboxMaterial(FallbackMaterial)` if any material slot is unset), assign slot 0 & slot 1 materials (`BraziersHISM`: slot 0 stone, slot 1 ember emissive; `MonolithsHISM`: slot 0 stone, slot 1 rune emissive; `RuneRingComp`: slot 0 rune emissive; `BrokenArchesHISM` & `BalustradesHISM`: trim/stone), and apply `SunRotation`, `SunColor`, `SunIntensity`, `SkyIntensity`.
- Implement `SetAscensionMood(bool bInAscended, const FLinearColor& InAccentColor)` and `Tick(float DeltaSeconds)` (interpolating `AscensionMoodAlpha` with half-life `0.22f`, updating `SunLight` & `SkyLight` dimming toward `AscendedSkyDimMultiplier`, updating `RuneMID` / `MonolithRuneMID` `EmissiveColor` & `EmissiveStrength`, updating `MonolithsHISM` instance Z-bobbing via `UpdateInstanceTransform(..., /*bWorldSpace=*/false, /*bMarkRenderStateDirty=*/true)`, and pulsing `BrazierLights` via `EvaluateBrazierFlickerMultiplier`).

In `Source/AscendantGame/Public/Battle/BattleDirector.h` and `Private/Battle/BattleDirector.cpp`:
- Include `"Cinematics/BattleCinematicPlayer.h"`.
- Add `UPROPERTY(Transient) TObjectPtr<UBattleCinematicPlayer> CinematicPlayer;`, `FOnBattleCinematicStateChanged OnCinematicStateChanged;`, `bool IsCinematicActive() const;`, `void SkipActiveCinematic();`, `UBattleCinematicPlayer* GetCinematicPlayer() const { return CinematicPlayer; }`, `ABattleArena* GetArena() const { return Arena; }`, and private `void RefreshArenaAscensionMood();`.
- In `StartBattleInternal`: create/bind `CinematicPlayer` (`CinematicPlayer->OnCinematicStateChanged.AddLambda(...)` forwarding to `OnCinematicStateChanged` and `RefreshArenaAscensionMood()`), call `CinematicPlayer->Shutdown()` before respawning combatants, call `Arena->SetArenaTheme(Encounter->ResolveArenaTheme())` + `Arena->SetAscensionMood(false, FLinearColor::White)`, and call `CinematicPlayer->InitializeForEncounter(World, Encounter)`.
- In `Tick`: compute `const float UndilatedDelta = (GetWorld() != nullptr) ? GetWorld()->GetDeltaSeconds() : DeltaSeconds;` and call `if (CinematicPlayer) { CinematicPlayer->TickCinematic(UndilatedDelta); }`.
- In `HandleFlowEvent`:
  - `EBattleEventType::Ascended`:
    - Keep `SourceActor->SetAscended(true);` and `CameraRig->SetShot(EBattleShot::ActorFocus, ...)` (so when Sequencer finishes or is skipped, `CameraRig` is already framed on the hero!).
    - Replace the fixed `1.2 s` `PendingHolds` block with `CinematicPlayer->StartAscendCinematic(*this, Event.Source, FTransform(SourceActor ? SourceActor->GetHomeLocation() : FVector::ZeroVector), SourceActor ? SourceActor->GetBaseTint() : FLinearColor::White)` and call `RefreshArenaAscensionMood();`!
  - `EBattleEventType::AscensionEnded`, `CombatantDefeated`, `BattleStarted`, `Victory`, `Defeat`: call `RefreshArenaAscensionMood();` (which checks if `IsCinematicActive()` or any living party combatant `IsAscended()`, passing that hero's `GetBaseTint()` to `Arena->SetAscensionMood(...)`).
- In `EndPlay`: call `if (CinematicPlayer) { CinematicPlayer->Shutdown(); }`.

In `Source/AscendantGame/Public/UI/BattleHUDWidget.h` and `Private/UI/BattleHUDWidget.cpp`:
- Construct `LetterboxLayer` (`UCanvasPanel`, ZOrder `45`, `Collapsed` by default) containing:
  - `LetterboxTopBar` (`UBorder`, solid black `FLinearColor(0.0f, 0.0f, 0.0f, 0.96f)`, anchored top `(0,0 -> 1,0)`, height `96.0f`)
  - `LetterboxBottomBar` (`UBorder`, solid black, anchored bottom `(0,1 -> 1,1)`, height `96.0f`, hosting right-aligned `UTextBlock` displaying `BattleText::Get(TEXT("Hint_SkipCinematic"))`)
- Bind `CinematicStateHandle = InDirector->OnCinematicStateChanged.AddUObject(this, &UBattleHUDWidget::SetCinematicMode)` in `BindDirector` (and unbind + reset letterbox in `UnbindDirector`).
- Implement `SetCinematicMode(bool bInActive)` and `bool IsLetterboxVisible() const { return bCinematicModeActive; }`: when active, show `LetterboxLayer` (`HitTestInvisible`) and collapse `TurnOrderWidget`, `PartyStatusBox`, `EnemyStatusBox`, `PopupLayer`, and `CommandMenu`; when inactive, collapse `LetterboxLayer`, restore `TurnOrderWidget`, `PartyStatusBox`, `EnemyStatusBox`, `PopupLayer`, and call `RefreshAll()`.

In `Source/AscendantGame/Private/Game/BattlePlayerController.cpp`:
- In `ResolveAndBindDirector()`: change `if (GetViewTarget() != Rig)` to `if (!FoundDirector->IsCinematicActive() && GetViewTarget() != Rig)` so `PlayerTick` never stomps Sequencer camera cuts!
- At the top of `HandleConfirm()` and `HandleBack()`: when `ActiveModal == EActiveModal::None`, check:
  ```cpp
  if (ABattleDirector* CineDirector = ResolveAndBindDirector())
  {
      if (CineDirector->IsCinematicActive())
      {
          CineDirector->SkipActiveCinematic();
          PlayUISound(EBattleSoundCue::MenuBack);
          return;
      }
  }
  ```

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.Battle
scripts/test.sh Ascendant.Game.UI
```
Expected: Build succeeds with 0 warnings; all `Ascendant.Game.Battle.*` (including `CinematicsAndArena`) and `Ascendant.Game.UI.*` specs PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Arena/BattleArena.h \
        Source/AscendantGame/Private/Arena/BattleArena.cpp \
        Source/AscendantGame/Public/Battle/BattleDirector.h \
        Source/AscendantGame/Private/Battle/BattleDirector.cpp \
        Source/AscendantGame/Public/UI/BattleHUDWidget.h \
        Source/AscendantGame/Private/UI/BattleHUDWidget.cpp \
        Source/AscendantGame/Private/Game/BattlePlayerController.cpp \
        Source/AscendantGame/Private/Tests/BattleCinematicAndArenaWorldTests.cpp
git commit -m "feat(arena): integrate Nanite sanctum stage reactive Lumen mood and Sequencer skip HUD"
```


---

### Task 5: Procedural Nanite Architectural `.glb` Synthesizer (`synth_battle_arena.py`)

**Files:**
- Create: `Content/Python/synth_battle_arena.py`
- Test: `Content/Python/test_synth_battle_arena.py`

**Interfaces:**
- Consumes: Python 3 stdlib (`json`, `math`, `os`, `struct`), verified UE 5.8 Interchange glTF coordinate convention (`ue_cm_to_gltf_m(ux, uy, uz) = (ux / 100.0, uz / 100.0, uy / 100.0)`).
- Produces:
  - `ARENA_MESH_KEYS: tuple[str, ...] = ("SM_Arena_Dais", "SM_Arena_RuneRing", "SM_Arena_Column", "SM_Arena_BrokenArch", "SM_Arena_Balustrade", "SM_Arena_Brazier", "SM_Arena_Monolith")`
  - `TWO_MATERIAL_MESH_KEYS: frozenset[str] = frozenset({"SM_Arena_Brazier", "SM_Arena_Monolith"})`
  - `generate_all(output_dir: str) -> dict[str, str]` returning absolute `.glb` paths keyed by `ARENA_MESH_KEYS`.

- [ ] **Step 1: Write the failing Python test suite `Content/Python/test_synth_battle_arena.py`**

Create `Content/Python/test_synth_battle_arena.py`:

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

import synth_battle_arena


def parse_glb(path: str) -> tuple[dict, bytes]:
    with open(path, "rb") as f:
        raw = f.read()
    magic, version, total_len = struct.unpack_from("<III", raw, 0)
    assert magic == 0x46546C67, f"Invalid glTF magic in {path}"
    assert version == 2, f"Unexpected glTF version {version}"
    assert total_len == len(raw), f"Length mismatch {total_len} != {len(raw)}"

    json_len, json_type = struct.unpack_from("<II", raw, 12)
    assert json_type == 0x4E4F534A
    doc = json.loads(raw[20 : 20 + json_len].decode("utf-8"))

    bin_offset = 20 + json_len
    bin_len, bin_type = struct.unpack_from("<II", raw, bin_offset)
    assert bin_type == 0x004E4942
    bin_blob = raw[bin_offset + 8 : bin_offset + 8 + bin_len]
    return doc, bin_blob


def read_accessor_vec3(doc: dict, blob: bytes, acc_idx: int) -> list[tuple[float, float, float]]:
    acc = doc["accessors"][acc_idx]
    bv = doc["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    count = acc["count"]
    return [struct.unpack_from("<3f", blob, offset + i * 12) for i in range(count)]


def read_accessor_indices(doc: dict, blob: bytes, acc_idx: int) -> list[int]:
    acc = doc["accessors"][acc_idx]
    bv = doc["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    count = acc["count"]
    comp = acc["componentType"]
    if comp == 5123:
        return [struct.unpack_from("<H", blob, offset + i * 2)[0] for i in range(count)]
    if comp == 5125:
        return [struct.unpack_from("<I", blob, offset + i * 4)[0] for i in range(count)]
    raise AssertionError(f"Unsupported index componentType {comp}")


class SynthBattleArenaTests(unittest.TestCase):
    def test_generates_seven_valid_deterministic_outward_ccw_glbs(self) -> None:
        with tempfile.TemporaryDirectory() as dir_a, tempfile.TemporaryDirectory() as dir_b:
            rel_a = os.path.relpath(dir_a)
            paths_a = synth_battle_arena.generate_all(rel_a)
            paths_b = synth_battle_arena.generate_all(dir_b)

            self.assertEqual(set(paths_a.keys()), set(synth_battle_arena.ARENA_MESH_KEYS))
            for key in synth_battle_arena.ARENA_MESH_KEYS:
                path_a = paths_a[key]
                path_b = paths_b[key]
                self.assertTrue(os.path.isabs(path_a), f"{key} path must be absolute")
                self.assertTrue(os.path.isfile(path_a), f"{key} missing at {path_a}")

                with open(path_a, "rb") as fa, open(path_b, "rb") as fb:
                    bytes_a = fa.read()
                    bytes_b = fb.read()
                self.assertEqual(bytes_a, bytes_b, f"{key} must be byte-for-byte deterministic")

                doc, blob = parse_glb(path_a)
                for bv in doc["bufferViews"]:
                    self.assertEqual(bv.get("byteOffset", 0) % 4, 0, f"{key} bufferView misaligned")

                prims = doc["meshes"][0]["primitives"]
                expected_prim_count = 2 if key in synth_battle_arena.TWO_MATERIAL_MESH_KEYS else 1
                self.assertEqual(len(prims), expected_prim_count, f"{key} primitive count")

                total_tris = 0
                max_gltf_y = -1e9
                min_gltf_y = 1e9
                for prim_idx, prim in enumerate(prims):
                    self.assertEqual(prim["material"], prim_idx)
                    positions = read_accessor_vec3(doc, blob, prim["attributes"]["POSITION"])
                    normals = read_accessor_vec3(doc, blob, prim["attributes"]["NORMAL"])
                    indices = read_accessor_indices(doc, blob, prim["indices"])
                    self.assertEqual(len(indices) % 3, 0)
                    total_tris += len(indices) // 3

                    for px, py, pz in positions:
                        self.assertTrue(math.isfinite(px) and math.isfinite(py) and math.isfinite(pz))
                        max_gltf_y = max(max_gltf_y, py)
                        min_gltf_y = min(min_gltf_y, py)

                    for t in range(0, len(indices), 3):
                        i0, i1, i2 = indices[t], indices[t + 1], indices[t + 2]
                        p0, p1, p2 = positions[i0], positions[i1], positions[i2]
                        e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                        e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                        cx = e1[1] * e2[2] - e1[2] * e2[1]
                        cy = e1[2] * e2[0] - e1[0] * e2[2]
                        cz = e1[0] * e2[1] - e1[1] * e2[0]
                        area2 = math.sqrt(cx * cx + cy * cy + cz * cz)
                        self.assertGreater(area2, 1e-7, f"Degenerate triangle in {key} prim {prim_idx}")
                        n = normals[i0]
                        dot = (cx * n[0] + cy * n[1] + cz * n[2]) / area2
                        self.assertGreater(dot, 0.25, f"Inverted winding in {key} prim {prim_idx} tri {t // 3}")

                self.assertGreaterEqual(total_tris, 32, f"{key} should have rich faceted geometry")
                if key == "SM_Arena_Dais":
                    # Top fighting surface MUST sit at exact UE Z = 0.0 (glTF Y = 0.0) and steps descend below 0
                    self.assertAlmostEqual(max_gltf_y, 0.0, places=5)
                    self.assertLess(min_gltf_y, -0.70)
                if key == "SM_Arena_Balustrade":
                    # Low perimeter curb must stay <= 0.85 m (85 cm) tall
                    self.assertLessEqual(max_gltf_y, 0.85)


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run Python test to verify RED**

Run: `python3 -B -m unittest Content/Python/test_synth_battle_arena.py -v`
Expected: FAIL with `ModuleNotFoundError: No module named 'synth_battle_arena'`.

- [ ] **Step 3: Implement `Content/Python/synth_battle_arena.py`**

Create `Content/Python/synth_battle_arena.py`:

```python
"""Deterministic pure-Python glTF 2.0 (.glb) architectural kit synthesizer for Ascendant's Shattered Astral Sanctum.

Coordinate convention verified against UE 5.8 Interchange GLTFCore ConversionUtilities.h:
  ConvertVec3(gltf) = (gltf.x, gltf.z, gltf.y) * 100
  => ue_cm_to_gltf_m(ux, uy, uz) = (ux / 100.0, uz / 100.0, uy / 100.0)
"""

from __future__ import annotations

import json
import math
import os
import struct

ARENA_MESH_KEYS: tuple[str, ...] = (
    "SM_Arena_Dais",
    "SM_Arena_RuneRing",
    "SM_Arena_Column",
    "SM_Arena_BrokenArch",
    "SM_Arena_Balustrade",
    "SM_Arena_Brazier",
    "SM_Arena_Monolith",
)

TWO_MATERIAL_MESH_KEYS: frozenset[str] = frozenset(
    {
        "SM_Arena_Brazier",
        "SM_Arena_Monolith",
    }
)


def ue_cm_to_gltf_m(p: tuple[float, float, float]) -> tuple[float, float, float]:
    return (p[0] / 100.0, p[2] / 100.0, p[1] / 100.0)


def ue_dir_to_gltf(d: tuple[float, float, float]) -> tuple[float, float, float]:
    gx, gy, gz = d[0], d[2], d[1]
    mag = math.sqrt(gx * gx + gy * gy + gz * gz)
    if mag < 1e-8:
        return (0.0, 1.0, 0.0)
    return (gx / mag, gy / mag, gz / mag)


class ArchMeshBuilder:
    """Outward-CCW static mesh primitive builder in UE centimeter coordinates."""

    def __init__(self) -> None:
        self.positions: list[tuple[float, float, float]] = []
        self.normals: list[tuple[float, float, float]] = []
        self.uvs: list[tuple[float, float]] = []
        self.indices: list[int] = []

    def add_face_ue(
        self,
        verts_ue: list[tuple[float, float, float]],
        outward_dir_ue: tuple[float, float, float],
        uv_scale: float = 0.005,
    ) -> None:
        pts = [ue_cm_to_gltf_m(v) for v in verts_ue]
        norm = ue_dir_to_gltf(outward_dir_ue)
        base = len(self.positions)
        ax, ay, az = abs(outward_dir_ue[0]), abs(outward_dir_ue[1]), abs(outward_dir_ue[2])
        for v_ue, pt in zip(verts_ue, pts):
            self.positions.append(pt)
            self.normals.append(norm)
            if az >= ax and az >= ay:
                u, v = v_ue[0] * uv_scale, v_ue[1] * uv_scale
            elif ax >= ay:
                u, v = v_ue[1] * uv_scale, v_ue[2] * uv_scale
            else:
                u, v = v_ue[0] * uv_scale, v_ue[2] * uv_scale
            self.uvs.append((u, v))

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

        self.add_face_ue([b0, b1, b2, b3], (0.0, 0.0, -1.0))
        self.add_face_ue([t0, t3, t2, t1], (0.0, 0.0, 1.0))
        self.add_face_ue([b3, b2, t2, t3], (0.0, 1.0, height_z * 0.02))
        self.add_face_ue([b1, b0, t0, t1], (0.0, -1.0, height_z * 0.02))
        self.add_face_ue([b2, b1, t1, t2], (1.0, 0.0, height_z * 0.02))
        self.add_face_ue([b0, b3, t3, t0], (-1.0, 0.0, height_z * 0.02))

    def add_prism_frustum_ue(
        self,
        sides: int,
        z_bot: float,
        z_top: float,
        r_bot: float,
        r_top: float,
        phase_rad: float = 0.0,
        cap_bottom: bool = True,
        cap_top: bool = True,
        top_z_mod_fn=None,
    ) -> None:
        bot_ring: list[tuple[float, float, float]] = []
        top_ring: list[tuple[float, float, float]] = []
        for i in range(sides):
            ang = phase_rad + (2.0 * math.pi * i) / sides
            c, s = math.cos(ang), math.sin(ang)
            zt = z_top if top_z_mod_fn is None else top_z_mod_fn(i, ang, z_top)
            bot_ring.append((c * r_bot, s * r_bot, z_bot))
            top_ring.append((c * r_top, s * r_top, zt))

        slope_z = (r_bot - r_top) * 0.35
        for i in range(sides):
            j = (i + 1) % sides
            mid_x = (bot_ring[i][0] + bot_ring[j][0]) * 0.5
            mid_y = (bot_ring[i][1] + bot_ring[j][1]) * 0.5
            self.add_face_ue([bot_ring[i], bot_ring[j], top_ring[j], top_ring[i]], (mid_x, mid_y, slope_z))
            if cap_top:
                self.add_face_ue([(0.0, 0.0, z_top), top_ring[i], top_ring[j]], (0.0, 0.0, 1.0))
            if cap_bottom:
                self.add_face_ue([(0.0, 0.0, z_bot), bot_ring[j], bot_ring[i]], (0.0, 0.0, -1.0))

    def add_annulus_ring_ue(
        self,
        sides: int,
        z_bot: float,
        z_top: float,
        r_inner: float,
        r_outer: float,
    ) -> None:
        for i in range(sides):
            a0 = (2.0 * math.pi * i) / sides
            a1 = (2.0 * math.pi * (i + 1)) / sides
            c0, s0 = math.cos(a0), math.sin(a0)
            c1, s1 = math.cos(a1), math.sin(a1)
            am = 0.5 * (a0 + a1)
            cm, sm = math.cos(am), math.sin(am)

            ib0, ib1 = (c0 * r_inner, s0 * r_inner, z_bot), (c1 * r_inner, s1 * r_inner, z_bot)
            it0, it1 = (c0 * r_inner, s0 * r_inner, z_top), (c1 * r_inner, s1 * r_inner, z_top)
            ob0, ob1 = (c0 * r_outer, s0 * r_outer, z_bot), (c1 * r_outer, s1 * r_outer, z_bot)
            ot0, ot1 = (c0 * r_outer, s0 * r_outer, z_top), (c1 * r_outer, s1 * r_outer, z_top)

            self.add_face_ue([it0, ot0, ot1, it1], (0.0, 0.0, 1.0))
            self.add_face_ue([ib0, ib1, ob1, ob0], (0.0, 0.0, -1.0))
            self.add_face_ue([ob0, ob1, ot1, ot0], (cm, sm, 0.0))
            self.add_face_ue([ib1, ib0, it0, it1], (-cm, -sm, 0.0))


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
        json_bytes += b" " * ((-len(json_bytes)) % 4)

        total_len = 12 + 8 + len(json_bytes) + 8 + len(self.bin_data)
        header = struct.pack("<III", 0x46546C67, 2, total_len)
        json_chunk = struct.pack("<II", len(json_bytes), 0x4E4F534A) + json_bytes
        bin_chunk = struct.pack("<II", len(self.bin_data), 0x004E4942) + bytes(self.bin_data)

        os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
        with open(out_path, "wb") as f:
            f.write(header)
            f.write(json_chunk)
            f.write(bin_chunk)


def _pack_primitive(writer: GlbWriter, mb: ArchMeshBuilder, mat_index: int) -> dict:
    pos_bytes = b"".join(struct.pack("<3f", *p) for p in mb.positions)
    min_p = [min(p[i] for p in mb.positions) for i in range(3)]
    max_p = [max(p[i] for p in mb.positions) for i in range(3)]
    pos_acc = writer.add_accessor(pos_bytes, 5126, len(mb.positions), "VEC3", target=34962, min_vals=min_p, max_vals=max_p)

    nrm_bytes = b"".join(struct.pack("<3f", *n) for n in mb.normals)
    nrm_acc = writer.add_accessor(nrm_bytes, 5126, len(mb.normals), "VEC3", target=34962)

    uv_bytes = b"".join(struct.pack("<2f", *u) for u in mb.uvs)
    uv_acc = writer.add_accessor(uv_bytes, 5126, len(mb.uvs), "VEC2", target=34962)

    if len(mb.positions) <= 65535:
        idx_bytes = b"".join(struct.pack("<H", idx) for idx in mb.indices)
        idx_acc = writer.add_accessor(idx_bytes, 5123, len(mb.indices), "SCALAR", target=34963)
    else:
        idx_bytes = b"".join(struct.pack("<I", idx) for idx in mb.indices)
        idx_acc = writer.add_accessor(idx_bytes, 5125, len(mb.indices), "SCALAR", target=34963)

    return {
        "attributes": {"POSITION": pos_acc, "NORMAL": nrm_acc, "TEXCOORD_0": uv_acc},
        "indices": idx_acc,
        "material": mat_index,
    }


def export_arch_glb(out_path: str, mesh_name: str, builders: list[tuple[str, ArchMeshBuilder]]) -> None:
    writer = GlbWriter()
    primitives: list[dict] = []
    materials: list[dict] = []
    for mat_idx, (mat_name, mb) in enumerate(builders):
        primitives.append(_pack_primitive(writer, mb, mat_idx))
        materials.append(
            {
                "name": mat_name,
                "pbrMetallicRoughness": {
                    "baseColorFactor": [0.52, 0.55, 0.62, 1.0],
                    "metallicFactor": 0.15,
                    "roughnessFactor": 0.65,
                },
            }
        )
    gltf_doc = {
        "asset": {"version": "2.0", "generator": "Ascendant synth_battle_arena"},
        "scene": 0,
        "scenes": [{"name": mesh_name, "nodes": [0]}],
        "nodes": [{"name": mesh_name, "mesh": 0}],
        "materials": materials,
        "meshes": [{"name": mesh_name, "primitives": primitives}],
    }
    writer.write_glb(out_path, gltf_doc)


def build_dais() -> list[tuple[str, ArchMeshBuilder]]:
    """Stepped 16-sided sanctum fighting dais with exact Z = 0.0 top deck and 3 descending stone tiers."""
    stone = ArchMeshBuilder()
    phase = math.pi / 16.0
    # Upper fighting deck: Z = -24..0.0 cm (exact Z = 0.0 top surface), radius 1220..1185 cm
    stone.add_prism_frustum_ue(16, -24.0, 0.0, 1225.0, 1190.0, phase_rad=phase, cap_bottom=False, cap_top=True)
    # Middle stepped tier: Z = -54..-24 cm
    stone.add_prism_frustum_ue(16, -54.0, -24.0, 1320.0, 1290.0, phase_rad=phase, cap_bottom=False, cap_top=True)
    # Lower foundation plinth: Z = -86..-54 cm
    stone.add_prism_frustum_ue(16, -86.0, -54.0, 1425.0, 1395.0, phase_rad=phase, cap_bottom=True, cap_top=True)
    return [("M_Arena_Stone", stone)]


def build_rune_ring() -> list[tuple[str, ArchMeshBuilder]]:
    """Concentric inlaid astrolabe rune rings + 8 cardinal pointer wedges."""
    rune = ArchMeshBuilder()
    rune.add_annulus_ring_ue(48, 0.0, 1.4, 620.0, 652.0)
    rune.add_annulus_ring_ue(48, 0.0, 1.4, 848.0, 882.0)
    rune.add_annulus_ring_ue(32, 0.0, 1.2, 240.0, 266.0)
    for k in range(8):
        ang = (2.0 * math.pi * k) / 8.0
        c, s = math.cos(ang), math.sin(ang)
        tx, ty = -s, c
        r0, r1 = 656.0, 844.0
        hw0, hw1 = 18.0, 7.0
        z0, z1 = 0.0, 1.6
        b0 = (c * r0 - tx * hw0, s * r0 - ty * hw0, z0)
        b1 = (c * r1 - tx * hw1, s * r1 - ty * hw1, z0)
        b2 = (c * r1 + tx * hw1, s * r1 + ty * hw1, z0)
        b3 = (c * r0 + tx * hw0, s * r0 + ty * hw0, z0)
        t0 = (b0[0], b0[1], z1)
        t1 = (b1[0], b1[1], z1)
        t2 = (b2[0], b2[1], z1)
        t3 = (b3[0], b3[1], z1)
        rune.add_face_ue([t0, t1, t2, t3], (0.0, 0.0, 1.0))
        rune.add_face_ue([b0, b3, b2, b1], (0.0, 0.0, -1.0))
        rune.add_face_ue([b0, b1, t1, t0], (-tx, -ty, 0.0))
        rune.add_face_ue([b2, b3, t3, t2], (tx, ty, 0.0))
        rune.add_face_ue([b1, b2, t2, t1], (c, s, 0.0))
        rune.add_face_ue([b3, b0, t0, t3], (-c, -s, 0.0))
    return [("M_Arena_RuneEmissive", rune)]


def build_column() -> list[tuple[str, ArchMeshBuilder]]:
    """12-flute sanctum column (486 cm tall) with stepped plinth, fluted shaft, capital, and weathered crown."""
    stone = ArchMeshBuilder()
    stone.add_tapered_box_ue((0.0, 0.0, 0.0), 28.0, 74.0, 74.0, 70.0, 70.0)
    stone.add_prism_frustum_ue(12, 28.0, 56.0, 66.0, 58.0, cap_bottom=False, cap_top=True)

    # 24-vertex alternating fluted shaft (12 outer arrises + 12 recessed flutes) across 4 vertical segments
    sides = 24
    z_levels = [56.0, 175.0, 295.0, 412.0]
    tapers = [1.0, 0.96, 0.92, 0.88]
    rings: list[list[tuple[float, float, float]]] = []
    for z_val, tap in zip(z_levels, tapers):
        ring: list[tuple[float, float, float]] = []
        for i in range(sides):
            ang = (2.0 * math.pi * i) / sides
            rad = (54.0 if (i % 2 == 0) else 45.5) * tap
            ring.append((math.cos(ang) * rad, math.sin(ang) * rad, z_val))
        rings.append(ring)

    for seg in range(len(rings) - 1):
        rb, rt = rings[seg], rings[seg + 1]
        for i in range(sides):
            j = (i + 1) % sides
            mx = 0.5 * (rb[i][0] + rb[j][0])
            my = 0.5 * (rb[i][1] + rb[j][1])
            stone.add_face_ue([rb[i], rb[j], rt[j], rt[i]], (mx, my, 4.0))

    # Necking + flared echinus + square abacus + fractured crown
    stone.add_prism_frustum_ue(12, 412.0, 438.0, 50.0, 68.0, cap_bottom=True, cap_top=True)
    stone.add_tapered_box_ue((0.0, 0.0, 438.0), 24.0, 72.0, 72.0, 74.0, 74.0)
    stone.add_prism_frustum_ue(
        8,
        462.0,
        486.0,
        58.0,
        46.0,
        cap_bottom=False,
        cap_top=True,
        top_z_mod_fn=lambda idx, _a, zt: zt - (14.0 if idx in (2, 3, 4) else (6.0 if idx in (1, 5) else 0.0)),
    )
    return [("M_Arena_Stone", stone)]


def build_broken_arch() -> list[tuple[str, ArchMeshBuilder]]:
    """Fractured entablature & arch springer pair spanning 680 cm along local X with a shattered center gap."""
    stone = ArchMeshBuilder()
    # Left & right arch springers leaving a dramatic ruined sky gap in the middle (-72..+72 cm)
    for sign in (-1.0, 1.0):
        stone.add_tapered_box_ue((sign * 270.0, 0.0, -36.0), 46.0, 72.0, 46.0, 68.0, 44.0)
        stone.add_tapered_box_ue((sign * 215.0, 0.0, 10.0), 44.0, 118.0, 42.0, 108.0, 40.0)
        stone.add_tapered_box_ue((sign * 145.0, 0.0, 42.0), 36.0, 76.0, 38.0, 58.0, 34.0)
    return [("M_Arena_TrimGold", stone)]


def build_balustrade() -> list[tuple[str, ArchMeshBuilder]]:
    """Low carved sanctum parapet curb (340 cm long, 78 cm tall — strictly <= 85 cm camera floor budget)."""
    stone = ArchMeshBuilder()
    stone.add_tapered_box_ue((0.0, 0.0, 0.0), 18.0, 170.0, 24.0, 166.0, 21.0)
    for bx in (-136.0, -68.0, 0.0, 68.0, 136.0):
        stone.add_tapered_box_ue((bx, 0.0, 18.0), 42.0, 14.0, 14.0, 11.0, 11.0)
    stone.add_tapered_box_ue((0.0, 0.0, 60.0), 18.0, 172.0, 25.0, 164.0, 19.0)
    return [("M_Arena_Stone", stone)]


def build_brazier() -> list[tuple[str, ArchMeshBuilder]]:
    """Carved stone fire-bowl pedestal (slot 0) + glowing faceted ember crystal core (slot 1)."""
    stone = ArchMeshBuilder()
    stone.add_prism_frustum_ue(8, 0.0, 24.0, 52.0, 42.0, cap_bottom=True, cap_top=True)
    stone.add_prism_frustum_ue(8, 24.0, 92.0, 30.0, 24.0, cap_bottom=False, cap_top=False)
    stone.add_prism_frustum_ue(10, 92.0, 132.0, 28.0, 58.0, cap_bottom=True, cap_top=True)

    ember = ArchMeshBuilder()
    ember.add_prism_frustum_ue(8, 126.0, 144.0, 42.0, 28.0, cap_bottom=True, cap_top=False)
    ember.add_prism_frustum_ue(8, 144.0, 158.0, 28.0, 6.0, cap_bottom=False, cap_top=True)
    return [("M_Arena_Stone", stone), ("M_Arena_RuneEmissive", ember)]


def build_monolith() -> list[tuple[str, ArchMeshBuilder]]:
    """Levitating faceted crystal-stone obelisk shard (360 cm tall, slot 0) + inlaid rune strip (slot 1)."""
    stone = ArchMeshBuilder()
    stone.add_prism_frustum_ue(6, -180.0, -110.0, 10.0, 58.0, cap_bottom=True, cap_top=False)
    stone.add_prism_frustum_ue(6, -110.0, 105.0, 58.0, 48.0, cap_bottom=False, cap_top=False)
    stone.add_prism_frustum_ue(6, 105.0, 180.0, 48.0, 8.0, cap_bottom=False, cap_top=True)

    rune = ArchMeshBuilder()
    for sign in (-1.0, 1.0):
        for cz in (-75.0, -10.0, 55.0):
            rune.add_tapered_box_ue((sign * 51.0, 0.0, cz), 42.0, 4.5, 11.0, 3.5, 7.0)
    return [("M_Arena_Stone", stone), ("M_Arena_RuneEmissive", rune)]


def generate_all(output_dir: str) -> dict[str, str]:
    abs_dir = os.path.abspath(output_dir)
    os.makedirs(abs_dir, exist_ok=True)
    recipes = {
        "SM_Arena_Dais": build_dais,
        "SM_Arena_RuneRing": build_rune_ring,
        "SM_Arena_Column": build_column,
        "SM_Arena_BrokenArch": build_broken_arch,
        "SM_Arena_Balustrade": build_balustrade,
        "SM_Arena_Brazier": build_brazier,
        "SM_Arena_Monolith": build_monolith,
    }
    out_paths: dict[str, str] = {}
    for key in ARENA_MESH_KEYS:
        glb_path = os.path.join(abs_dir, f"{key}.glb")
        export_arch_glb(glb_path, key, recipes[key]())
        out_paths[key] = glb_path
    return out_paths


if __name__ == "__main__":
    import sys as _sys

    target = _sys.argv[1] if len(_sys.argv) > 1 else os.path.join(os.getcwd(), "Intermediate", "ArenaSeed")
    generated = generate_all(target)
    for k, p in generated.items():
        print(f"{k}: {p}")
```

- [ ] **Step 4: Run Python test suite to verify GREEN**

Run: `python3 -B -m unittest Content/Python/test_synth_battle_arena.py -v`
Expected: `OK` (all `.glb` framing, determinism, primitive-slot count, outward CCW triangle normal, `SM_Arena_Dais` `Z = 0.0`, and `SM_Arena_Balustrade` `<= 85 cm` assertions PASS).

- [ ] **Step 5: Commit**

```bash
git add Content/Python/synth_battle_arena.py Content/Python/test_synth_battle_arena.py
git commit -m "feat(content): add deterministic Python glTF synthesizer for 7-piece Nanite arena kit"
```

---

### Task 6: Headless Nanite Interchange Seeding, Lumen Materials, `LS_Ascend_*` Sequences, Content Tests & Docs

**Files:**
- Modify: `Content/Python/seed_battle_content.py:1-20, 340-390, 545-759`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp:1-25, 360-380`
- Modify: `README.md:1-138`
- Modify: `docs/playtest/battle-prototype-checklist.md:55-67`

**Interfaces:**
- Consumes:
  - `synth_battle_arena.generate_all`, `ARENA_MESH_KEYS`, `TWO_MATERIAL_MESH_KEYS` (Task 5)
  - `UBattleArenaTheme`, `UBattleJuiceTheme::SetDefaultAscendSequence`, `UCombatantDefinition::SetAscendSequenceOverride`, `UBattleEncounterDefinition::SetArenaTheme` (Task 1)
  - `UBattleSequenceSeedLibrary::CreateOrUpdateAscendSequenceAsset`, `UBattleSequenceSeedLibrary::EvaluateShotCameraTransform`, `EBattleAscendCameraProfile` (Task 3)
- Produces:
  - `/Game/Environment/AstralSanctum/M_Arena_{Stone,TrimGold,RuneEmissive}`
  - `/Game/Environment/AstralSanctum/SM_Arena_{Dais,RuneRing,Column,BrokenArch,Balustrade,Brazier,Monolith}` (`GetNaniteSettings().bEnabled == true`)
  - `/Game/Battle/Environment/DA_Arena_AstralSanctum` wired to `DA_Encounter_Prologue`
  - `/Game/Cinematics/LS_Ascend_{Default,Rhen,Iselle,Brannoc}` wired to `DA_Juice_Default` and `DA_Hero_{Rhen,Iselle,Brannoc}`
  - Automated content spec assertions + updated `README.md` & `docs/playtest/battle-prototype-checklist.md` §13.

- [ ] **Step 1: Add failing Slice 2C content assertions to `BattleContentTests.cpp`**

In `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`:
1. Add headers at top:
   ```cpp
   #include "Cinematics/BattleSequenceSeedLibrary.h"
   #include "Data/BattleArenaTheme.h"
   #include "LevelSequence.h"
   #include "Materials/MaterialInterface.h"
   #include "MovieScene.h"
   #include "Tracks/MovieSceneCameraCutTrack.h"
   ```
2. Add a new `It(...)` inside `FBattleContentSpec::Define()` (remember: NO dots `.` inside the `It(...)` description string!):

```cpp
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
		if (Encounter->Party.Num() == 3 && Encounter->Party[0] && Encounter->Party[1] && Encounter->Party[2])
		{
			TestEqual(TEXT("Rhen links LS_Ascend_Rhen"), Encounter->Party[0]->ResolveAscendSequence(), LoadedSeqs[1]);
			TestEqual(TEXT("Iselle links LS_Ascend_Iselle"), Encounter->Party[1]->ResolveAscendSequence(), LoadedSeqs[2]);
			TestEqual(TEXT("Brannoc links LS_Ascend_Brannoc"), Encounter->Party[2]->ResolveAscendSequence(), LoadedSeqs[3]);
		}
	});
```

- [ ] **Step 2: Build and run `Ascendant.Game.Content` before seeding to verify RED**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Content`
Expected: FAIL because `DA_Arena_AstralSanctum`, `SM_Arena_*`, `M_Arena_*`, and `LS_Ascend_*` have not been seeded yet.

- [ ] **Step 3: Extend `Content/Python/seed_battle_content.py` to seed Nanite arena meshes, Lumen materials, `DA_Arena_AstralSanctum`, and `LS_Ascend_*` sequences**

In `Content/Python/seed_battle_content.py`:
1. Import `synth_battle_arena` alongside `synth_battle_audio` and `synth_battle_skeletal`.
2. Update `make_interchange_import_params(use_source_name: bool, build_nanite: bool = False)` so `mesh_pipeline.set_editor_property("build_nanite", build_nanite)` is configurable while defaulting to `False` for characters/weapons.
3. Add Lumen material, Nanite Interchange import, arena theme, and sequence seeding functions (using UE 5.8 Python's single-return `imported_objects = manager.import_asset(dest_dir, source_data, params)`):

```python
def load_or_create_material(package_path: str, asset_name: str) -> unreal.Material:
    full_path = f"{package_path}/{asset_name}"
    if ASSET_SUBSYSTEM.does_asset_exist(full_path):
        mat = ASSET_SUBSYSTEM.load_asset(full_path)
    else:
        mat = ASSET_TOOLS.create_asset(
            asset_name,
            package_path,
            unreal.Material.static_class(),
            unreal.MaterialFactoryNew(),
        )
    if mat is None or not isinstance(mat, unreal.Material):
        raise RuntimeError(f"Failed to load or create material {full_path}")
    return mat


def seed_arena_materials() -> dict[str, unreal.Material]:
    pkg = "/Game/Environment/AstralSanctum"
    mel = unreal.MaterialEditingLibrary

    # 1. M_Arena_Stone: world-position macro variation into slate BaseColor & Roughness for Lumen GI/Reflections
    stone = load_or_create_material(pkg, "M_Arena_Stone")
    mel.delete_all_material_expressions(stone)
    mel.set_base_material_usage(stone, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    wp = mel.create_material_expression(stone, unreal.MaterialExpressionWorldPosition.static_class(), -920, 0)
    freq = mel.create_material_expression(stone, unreal.MaterialExpressionConstant3Vector.static_class(), -920, 180)
    freq.set_editor_property("constant", unreal.LinearColor(r=0.0023, g=0.0029, b=0.0037, a=1.0))
    dot = mel.create_material_expression(stone, unreal.MaterialExpressionDotProduct.static_class(), -680, 60)
    mel.connect_material_expressions(wp, "", dot, "A")
    mel.connect_material_expressions(freq, "", dot, "B")

    sine = mel.create_material_expression(stone, unreal.MaterialExpressionSine.static_class(), -520, 60)
    sine.set_editor_property("period", 1.0)
    mel.connect_material_expressions(dot, "", sine, "")

    half_mul = mel.create_material_expression(stone, unreal.MaterialExpressionMultiply.static_class(), -380, 60)
    half_mul.set_editor_property("const_b", 0.5)
    mel.connect_material_expressions(sine, "", half_mul, "A")

    mask_01 = mel.create_material_expression(stone, unreal.MaterialExpressionAdd.static_class(), -240, 60)
    mask_01.set_editor_property("const_b", 0.5)
    mel.connect_material_expressions(half_mul, "", mask_01, "A")

    col_dark = mel.create_material_expression(stone, unreal.MaterialExpressionVectorParameter.static_class(), -520, -240)
    col_dark.set_editor_property("parameter_name", unreal.Name("BaseColor"))
    col_dark.set_editor_property("default_value", unreal.LinearColor(r=0.18, g=0.20, b=0.25, a=1.0))
    col_light = mel.create_material_expression(stone, unreal.MaterialExpressionConstant3Vector.static_class(), -520, -80)
    col_light.set_editor_property("constant", unreal.LinearColor(r=0.30, g=0.33, b=0.39, a=1.0))

    col_lerp = mel.create_material_expression(stone, unreal.MaterialExpressionLinearInterpolate.static_class(), -120, -140)
    mel.connect_material_expressions(col_dark, "RGB", col_lerp, "A")
    mel.connect_material_expressions(col_light, "", col_lerp, "B")
    mel.connect_material_expressions(mask_01, "", col_lerp, "Alpha")
    mel.connect_material_property(col_lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough_lerp = mel.create_material_expression(stone, unreal.MaterialExpressionLinearInterpolate.static_class(), -120, 120)
    rough_lerp.set_editor_property("const_a", 0.52)
    rough_lerp.set_editor_property("const_b", 0.78)
    mel.connect_material_expressions(mask_01, "", rough_lerp, "Alpha")
    mel.connect_material_property(rough_lerp, "", unreal.MaterialProperty.MP_ROUGHNESS)

    metal_const = mel.create_material_expression(stone, unreal.MaterialExpressionConstant.static_class(), -120, 260)
    metal_const.set_editor_property("r", 0.08)
    mel.connect_material_property(metal_const, "", unreal.MaterialProperty.MP_METALLIC)

    errs = list(mel.recompile_material(stone))
    if errs:
        raise RuntimeError(f"M_Arena_Stone compile errors: {errs}")
    save_asset_checked(stone, f"{pkg}/M_Arena_Stone")

    # 2. M_Arena_TrimGold: weathered bronze-gold metallic trim
    trim = load_or_create_material(pkg, "M_Arena_TrimGold")
    mel.delete_all_material_expressions(trim)
    mel.set_base_material_usage(trim, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    trim_col = mel.create_material_expression(trim, unreal.MaterialExpressionVectorParameter.static_class(), -420, -120)
    trim_col.set_editor_property("parameter_name", unreal.Name("BaseColor"))
    trim_col.set_editor_property("default_value", unreal.LinearColor(r=0.58, g=0.45, b=0.24, a=1.0))
    mel.connect_material_property(trim_col, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)

    trim_metal = mel.create_material_expression(trim, unreal.MaterialExpressionConstant.static_class(), -420, 80)
    trim_metal.set_editor_property("r", 0.78)
    mel.connect_material_property(trim_metal, "", unreal.MaterialProperty.MP_METALLIC)

    trim_rough = mel.create_material_expression(trim, unreal.MaterialExpressionConstant.static_class(), -420, 200)
    trim_rough.set_editor_property("r", 0.34)
    mel.connect_material_property(trim_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    errs = list(mel.recompile_material(trim))
    if errs:
        raise RuntimeError(f"M_Arena_TrimGold compile errors: {errs}")
    save_asset_checked(trim, f"{pkg}/M_Arena_TrimGold")

    # 3. M_Arena_RuneEmissive: parameterized EmissiveColor * EmissiveStrength for Lumen GI floor/monolith bounce
    rune = load_or_create_material(pkg, "M_Arena_RuneEmissive")
    mel.delete_all_material_expressions(rune)
    mel.set_base_material_usage(rune, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    rune_base = mel.create_material_expression(rune, unreal.MaterialExpressionVectorParameter.static_class(), -460, -160)
    rune_base.set_editor_property("parameter_name", unreal.Name("BaseColor"))
    rune_base.set_editor_property("default_value", unreal.LinearColor(r=0.14, g=0.26, b=0.44, a=1.0))
    mel.connect_material_property(rune_base, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)

    em_col = mel.create_material_expression(rune, unreal.MaterialExpressionVectorParameter.static_class(), -560, 60)
    em_col.set_editor_property("parameter_name", unreal.Name("EmissiveColor"))
    em_col.set_editor_property("default_value", unreal.LinearColor(r=0.28, g=0.56, b=0.95, a=1.0))

    em_str = mel.create_material_expression(rune, unreal.MaterialExpressionScalarParameter.static_class(), -560, 260)
    em_str.set_editor_property("parameter_name", unreal.Name("EmissiveStrength"))
    em_str.set_editor_property("default_value", 1.4)

    em_mul = mel.create_material_expression(rune, unreal.MaterialExpressionMultiply.static_class(), -260, 120)
    mel.connect_material_expressions(em_col, "RGB", em_mul, "A")
    mel.connect_material_expressions(em_str, "", em_mul, "B")
    mel.connect_material_property(em_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    rune_rough = mel.create_material_expression(rune, unreal.MaterialExpressionConstant.static_class(), -420, 380)
    rune_rough.set_editor_property("r", 0.28)
    mel.connect_material_property(rune_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    errs = list(mel.recompile_material(rune))
    if errs:
        raise RuntimeError(f"M_Arena_RuneEmissive compile errors: {errs}")
    save_asset_checked(rune, f"{pkg}/M_Arena_RuneEmissive")

    return {
        "M_Arena_Stone": stone,
        "M_Arena_TrimGold": trim,
        "M_Arena_RuneEmissive": rune,
    }


def import_arena_mesh(
    mesh_name: str,
    glb_path: str,
    slot_materials: list[unreal.Material],
) -> unreal.StaticMesh:
    dest_dir = "/Game/Environment/AstralSanctum"
    full_path = f"{dest_dir}/{mesh_name}"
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
    params, _keep_pipeline_alive = make_interchange_import_params(use_source_name=True, build_nanite=True)
    imported_objects = manager.import_asset(dest_dir, source_data, params)
    if not imported_objects:
        raise RuntimeError(f"Interchange failed importing Nanite arena mesh {glb_path}")

    arena_mesh = None
    for obj in imported_objects:
        if isinstance(obj, unreal.StaticMesh):
            arena_mesh = obj
            break
    if arena_mesh is None:
        raise RuntimeError(f"No StaticMesh imported for {mesh_name}")

    static_mats = list(arena_mesh.get_editor_property("static_materials"))
    if len(static_mats) < len(slot_materials):
        raise RuntimeError(f"{mesh_name} imported {len(static_mats)} material slots, expected >= {len(slot_materials)}")
    for slot_idx, mat in enumerate(slot_materials):
        arena_mesh.set_material(slot_idx, mat)

    save_asset_checked(arena_mesh, full_path)
    with open(stamp_path, "w", encoding="utf-8") as f:
        f.write(digest)
    return arena_mesh


def seed_arena_environment() -> unreal.BattleArenaTheme:
    arena_mats = seed_arena_materials()
    seed_dir = os.path.join(unreal.Paths.project_intermediate_dir(), "ArenaSeed")
    glb_paths = synth_battle_arena.generate_all(seed_dir)

    stone = arena_mats["M_Arena_Stone"]
    trim = arena_mats["M_Arena_TrimGold"]
    rune = arena_mats["M_Arena_RuneEmissive"]

    slot_recipes: dict[str, list[unreal.Material]] = {
        "SM_Arena_Dais": [stone],
        "SM_Arena_RuneRing": [rune],
        "SM_Arena_Column": [stone],
        "SM_Arena_BrokenArch": [trim],
        "SM_Arena_Balustrade": [stone],
        "SM_Arena_Brazier": [stone, rune],
        "SM_Arena_Monolith": [stone, rune],
    }
    meshes: dict[str, unreal.StaticMesh] = {}
    for key in synth_battle_arena.ARENA_MESH_KEYS:
        meshes[key] = import_arena_mesh(key, glb_paths[key], slot_recipes[key])

    arena_theme = load_or_create_data_asset(
        "/Game/Battle/Environment",
        "DA_Arena_AstralSanctum",
        unreal.BattleArenaTheme,
    )
    arena_theme.set_meshes(
        meshes["SM_Arena_Dais"],
        meshes["SM_Arena_RuneRing"],
        meshes["SM_Arena_Column"],
        meshes["SM_Arena_BrokenArch"],
        meshes["SM_Arena_Balustrade"],
        meshes["SM_Arena_Brazier"],
        meshes["SM_Arena_Monolith"],
    )
    arena_theme.set_materials(stone, trim, rune)
    save_asset_checked(arena_theme, "/Game/Battle/Environment/DA_Arena_AstralSanctum")
    return arena_theme


def seed_ascend_sequences() -> dict[str, unreal.LevelSequence]:
    pkg = "/Game/Cinematics"
    specs = [
        ("LS_Ascend_Default", unreal.BattleAscendCameraProfile.DEFAULT),
        ("LS_Ascend_Rhen", unreal.BattleAscendCameraProfile.RHEN),
        ("LS_Ascend_Iselle", unreal.BattleAscendCameraProfile.ISELLE),
        ("LS_Ascend_Brannoc", unreal.BattleAscendCameraProfile.BRANNOC),
    ]
    out: dict[str, unreal.LevelSequence] = {}
    for asset_name, profile in specs:
        seq = unreal.BattleSequenceSeedLibrary.create_or_update_ascend_sequence_asset(pkg, asset_name, profile)
        if seq is None:
            raise RuntimeError(f"Failed creating LevelSequence {pkg}/{asset_name}")
        save_asset_checked(seq, f"{pkg}/{asset_name}")
        out[asset_name] = seq
    return out
```

4. Update `seed_juice_theme(waves, vfx, default_ascend_seq: unreal.LevelSequence)` to call `theme.set_default_ascend_sequence(default_ascend_seq)` before `save_asset_checked`.
5. In `main()`:
   - Call `arena_theme = seed_arena_environment()` and `ascend_seqs = seed_ascend_sequences()`.
   - Call `rhen.set_ascend_sequence_override(ascend_seqs["LS_Ascend_Rhen"])` before saving `rhen`.
   - Call `iselle.set_ascend_sequence_override(ascend_seqs["LS_Ascend_Iselle"])` before saving `iselle`.
   - Call `brannoc.set_ascend_sequence_override(ascend_seqs["LS_Ascend_Brannoc"])` before saving `brannoc`.
   - Pass `ascend_seqs["LS_Ascend_Default"]` into `seed_juice_theme(waves, vfx, ascend_seqs["LS_Ascend_Default"])`.
   - Call `encounter.set_arena_theme(arena_theme)` before saving `DA_Encounter_Prologue`.

- [ ] **Step 4: Update `README.md` and `docs/playtest/battle-prototype-checklist.md`**

In `README.md`:
1. Update the top summary bullets (`AscendantGame` and `Reproducible Content`) and `scripts/seed-content.sh` comment to mention `UBattleArenaTheme` (`DA_Arena_AstralSanctum`), `UBattleCinematicPlayer` / `FBattleCinematicPlanner`, `synth_battle_arena.py` (7 Nanite `SM_Arena_*` meshes + 3 Lumen `M_Arena_*` materials), and `/Game/Cinematics/LS_Ascend_{Default,Rhen,Iselle,Brannoc}`.
2. In **Controls**, note on **Confirm** and **Back / Cancel** that pressing either during an Ascension cinematic skips immediately.
3. In **Accessibility & Timing Calibration**, add the **Ascension Cinematics (`Full` / `Short` / `Off`)** bullet (`2.60 s` full 3-shot sequence, `1.18 s` `2.2×` accelerated sequence, or `Off` compact `0.55 s` burst).
4. Append a new section **Sequencer Ascension Cinematics, Nanite Sanctum & 1-Click Asset Swapping (`LS_Ascend_*` & `DA_Arena_AstralSanctum`)** documenting:
   - Editing `/Game/Cinematics/LS_Ascend_{Default,Rhen,Iselle,Brannoc}` directly in Unreal **Sequencer** (camera tracks are authored relative to the ascending hero's slot via `TransformOrigin`, so one sequence frames any party slot `[0, 1, 2]`), or assigning custom `ULevelSequence` assets on `DA_Hero_*` (**Ascension → Ascend Sequence Override**) and `DA_Juice_Default` (**Cinematics → Default Ascend Sequence**).
   - Swapping any of the 7 Nanite static meshes or 3 Lumen materials in `/Game/Battle/Environment/DA_Arena_AstralSanctum` (`UBattleArenaTheme`) with Fab architectural packs (or clearing `ArenaTheme` on an encounter to fall back cleanly to grey-box primitives).

In `docs/playtest/battle-prototype-checklist.md`, append **§13. Sequencer Ascension Cinematics & Lumen/Nanite Arena Art**:

```markdown
## 13. Sequencer Ascension Cinematics & Lumen/Nanite Arena Art
- [ ] **Shattered Astral Sanctum Stage & Sightlines:** Open `/Game/Maps/L_BattleArena`, press **Play**, and confirm the octagonal stepped stone dais (`Z = 0` deck), glowing inlaid astrolabe rune ring, 10 fluted columns, 4 broken arch lintels, 10 low balustrades, 6 flickering warm braziers, and 8 levitating outer monolith shards frame the encounter with zero camera occlusion across `Overview`, `ActorFocus`, `StrikeCloseUp`, and `Victory` shots.
- [ ] **Lumen GI, Reflections & Shadows:** Confirm warm twilight directional sun + cool skylight cast crisp shadows from columns and combatants across the stone dais, and warm brazier firelight + blue floor astrolabe runes cast visible Lumen GI bounce onto surrounding stonework.
- [ ] **Per-Hero 3-Shot Sequencer Ascension Cinematics:** Fill Spirit to `100 SP` on **Rhen**, **Iselle**, and **Brannoc** and trigger **Ascend** on each; confirm `2.35:1` letterbox bars + `"Confirm / Back: Skip"` appear while tactical HUD panels tuck away, each hero plays a distinct 3-shot camera sequence centered on their party slot (`0`, `1`, or `2`), and tactical HUD + `ABattleCameraRig` restore seamlessly when the sequence finishes.
- [ ] **Instant Skip & Options Modes (`Full` / `Short` / `Off`):** Trigger **Ascend** and press `Enter`/`SpaceBar`/`Escape` (or Gamepad `Cross`/`Circle`) mid-sequence to confirm instant skip with zero stuck holds or letterbox bars; then open **Options → Ascension Cinematics** and verify `Short` (`~1.2 s` accelerated playback) and `Off` (skips Sequencer cut, keeping the compact `0.55 s` burst).
- [ ] **Reactive Ascension Arena Mood & 60 fps Budget:** Confirm the sanctum sky deepens and floor/monolith runes surge with the Ascended hero's signature tint throughout active Ascended turns before easing back to twilight slate when Ascension ends, holding **60 fps** (`Frame` ≤ **16.6 ms**) at `2560×1440` (`stat unit`).
```

- [ ] **Step 5: Seed twice (idempotency check), run full test suites, verify `BattleCore` & Git LFS, and commit**

Run:
```bash
python3 -B -m unittest Content/Python/test_synth_battle_arena.py -v
python3 -B -m unittest Content/Python/test_synth_battle_skeletal.py -v
scripts/build.sh
scripts/seed-content.sh
scripts/seed-content.sh
scripts/test.sh
scripts/test.sh ArenaE2E
git diff main -- Source/BattleCore
git status --short
git lfs status
```
Expected:
- Both Python `unittest` suites PASS.
- Both `scripts/seed-content.sh` runs print `SEED OK` with zero errors (second run hits SHA-256 `.glb` caches cleanly).
- `scripts/test.sh` runs all `Ascendant.BattleCore.*` and `Ascendant.Game.*` specs with **0 failures** and **0 warnings**.
- `scripts/test.sh ArenaE2E` (`ArenaE2E.AutoPlay.FullBattle`) PASSES with **0 warnings**.
- `git diff main -- Source/BattleCore` is completely empty; `Intermediate/` remains untracked; all `.uasset`/`.umap` files are tracked under Git LFS (`LFS:` in `git lfs status`).

Commit:
```bash
git add Content/Python/seed_battle_content.py \
        Source/AscendantGame/Private/Tests/BattleContentTests.cpp \
        README.md \
        docs/playtest/battle-prototype-checklist.md \
        Content/
git commit -m "feat(content): seed Nanite Astral Sanctum kit Lumen materials and Sequencer Ascension cinematics"
```
