# 3D Field Exploration (`L_SanctumApproach`) & Seamless Field ↔ Battle Transitions (Slice 3B) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a playable third-person 3D exploration level (`L_SanctumApproach`) featuring Rhen with orbit camera & C++ skeletal animation, 3 visible Milestone Guardians, an overhead Threat Sigil for roaming skirmishes, a Sanctum Rest Shrine, 3 Supply Reliquaries, seamless Field ↔ Battle transitions (`L_SanctumApproach` ↔ `L_BattleArena`), and `UAscendantSaveGame` v2 with automatic v1 → v2 migration.

**Architecture:** Dual-map clean travel (`L_SanctumApproach` ↔ `L_BattleArena`) coordinated by `UAscendantCampaignSubsystem` (`UGameInstanceSubsystem`, surviving `OpenLevel`) with zero `BattleCore` changes. Pure-C++ `FFieldThreatModel` and `FFieldSanctumLayout` keep threat math and 3-terrace spatial geometry `UObject`-free and unit-testable; `AAscendantFieldGameMode`, `AFieldPlayerController`, `AFieldHeroCharacter`, `AFieldSanctumStage`, `AFieldShrineActor`, `AFieldReliquaryActor`, `AFieldGuardianActor`, and `UFieldHUDWidget` construct the entire 3D field experience in C++ (reusing `UBattleAnimInstance`, `UBattleCampWidget`, `UBattleOptionsWidget`, and the Astral Sanctum Nanite/Lumen kit plus 4 new Python-synthesized Nanite field meshes).

**Tech Stack:** Unreal Engine 5.8.4, C++20 (`AscendantGame` — Enhanced Input, UMG/Slate, `UGameInstanceSubsystem`, `USaveGame`, `UBattleAnimInstance`, Nanite/Lumen), Python 3 GLB mesh synthesis (`Content/Python/synth_field_props.py` reusing `synth_battle_arena.ArchMeshBuilder`) and headless UE asset/map seeding (`Content/Python/seed_battle_content.py`).

## Global Constraints

- **100% original IP:** Zero names, items, locations, UI copy, or identifiers from *The Legend of Dragoon* or any existing game. Original terminology: `Sanctum Approach`, `Sanctuary Forecourt`, `Outer Steps`, `Shattered Colonnade`, `Inner Sanctum Dais`, `Threat Sigil`, `Sanctum Rest Shrine`, `Supply Reliquary`.
- **`BattleCore` untouched & pure:** Zero edits to `Source/BattleCore/` in Slice 3B (`PublicDependencyModuleNames = { "Core" }`, `bUseUnity = false`, `bWarningsAsErrors = true`).
- **Zero Blueprint graphs & zero extra `.uproject` plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` unchanged.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` object pointers, `UPROPERTY(Transient)` GC roots on dynamically loaded assets/widgets, zero `-Wshadow`, zero `UE_DEPRECATED` calls).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, and always delete test `.sav` files on teardown.
- **Map & Test Isolation:** `Config/DefaultEngine.ini` keeps `GlobalDefaultGameMode=/Script/AscendantGame.AscendantBattleGameMode` (so `/Engine/Maps/Entry` tests keep `AAscendantBattleGameMode`) while setting `GameDefaultMap` and `EditorStartupMap` to `/Game/Maps/L_SanctumApproach.L_SanctumApproach`; `L_SanctumApproach` sets per-map `WorldSettings->DefaultGameMode = AAscendantFieldGameMode` and `L_BattleArena` sets `WorldSettings->DefaultGameMode = AAscendantBattleGameMode`; `ArenaE2E.AutoPlay.FullBattle` and standalone `L_BattleArena` launches have `HasActiveFieldEncounter() == false` and stay 100% isolated.
- **Repository & LFS Hygiene:** Keep `Intermediate/` and `Saved/` untracked; all `.uasset`/`.umap` files under `Content/` are tracked by Git LFS; no timestamp-only binary churn on untouched assets.

## File Structure

| Action | File | Responsibility |
|---|---|---|
| Create | `Source/AscendantGame/Public/Field/FieldThreatModel.h` | Pure-C++ `EFieldThreatTier` & `FFieldThreatModel` (distance accumulation, tier thresholds, Sanctuary reset, grace window) |
| Create | `Source/AscendantGame/Private/Field/FieldThreatModel.cpp` | `FFieldThreatModel` implementation |
| Create | `Source/AscendantGame/Public/Field/FieldSanctumLayout.h` | Pure-C++ `FFieldZoneSpec`, `FFieldReliquarySpec`, `FFieldGuardianSpec`, `FFieldSanctumLayout` |
| Create | `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp` | Deterministic 3-terrace geometry, stair/walkway/architectural placement, zone lookup, guardian/reliquary tables |
| Create | `Source/AscendantGame/Private/Tests/FieldThreatAndLayoutTests.cpp` | Unit specs `Ascendant.Game.Field.ThreatModel` and `Ascendant.Game.Field.Layout` |
| Modify | `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h` | Bump `CurrentSaveVersion = 2`, add serialized field transform, opened reliquaries, defeated guardians, threat meter |
| Modify | `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` | Add `FFieldWorldState`, `FFieldReturnContext`, reliquary loot, field encounter travel & return lifecycle APIs |
| Modify | `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp` | Implement v2 save/load + v1→v2 migration, corrupted field-transform guard, pouch-safe reliquary loot, field return transitions |
| Create | `Source/AscendantGame/Private/Tests/AscendantSaveV2MigrationTests.cpp` | Unit spec `Ascendant.Game.Campaign.SaveV2` |
| Create | `Source/AscendantGame/Public/Field/FieldInteractable.h` | C++ `UFieldInteractable` / `IFieldInteractable` interface |
| Create | `Source/AscendantGame/Public/Field/FieldSanctumStage.h` | `AFieldSanctumStage` Lumen/Nanite 3-terrace architectural stage actor |
| Create | `Source/AscendantGame/Private/Field/FieldSanctumStage.cpp` | Assemble walkways, staircases, columns, broken arches, balustrades, braziers, monoliths, inner dais, lighting/fog/PP |
| Create | `Source/AscendantGame/Public/Field/FieldHeroCharacter.h` | Third-person `AFieldHeroCharacter` (orbit spring-arm, `UBattleAnimInstance`, 3D overhead Threat Sigil, transition zoom) |
| Create | `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp` | Movement/sprint, `Idle`/`RunForward` crossfade, 3D Threat Sigil visual & pulse, camera push-in |
| Create | `Source/AscendantGame/Public/Field/FieldShrineActor.h` | `AFieldShrineActor` (`IFieldInteractable` safe-zone Rest Shrine) |
| Create | `Source/AscendantGame/Private/Field/FieldShrineActor.cpp` | Shrine brazier/rune visual, full-HP rest + Threat reset interaction |
| Create | `Source/AscendantGame/Public/Field/FieldReliquaryActor.h` | `AFieldReliquaryActor` (`IFieldInteractable` Supply Reliquary chest) |
| Create | `Source/AscendantGame/Private/Field/FieldReliquaryActor.cpp` | Reliquary visual open/closed state, pouch-full-safe loot grant |
| Create | `Source/AscendantGame/Public/Field/FieldGuardianActor.h` | `AFieldGuardianActor` (`IFieldInteractable` visible patrolling milestone guardian) |
| Create | `Source/AscendantGame/Private/Field/FieldGuardianActor.cpp` | Patrol waypoints, sight alert ring, chase/engage radii, skeletal `UBattleAnimInstance`, defeated hiding |
| Create | `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp` | World spec `Ascendant.Game.Field.Actors` |
| Create | `Source/AscendantGame/Public/Input/FieldInputConfig.h` | Runtime Enhanced Input config for field exploration & modals |
| Create | `Source/AscendantGame/Private/Input/FieldInputConfig.cpp` | Construct `IA_Field_*` actions & `IMC_Field` |
| Create | `Source/AscendantGame/Public/UI/FieldHUDWidget.h` | 100% C++ UMG Field HUD (zone banner, Threat badge, party strip, interact prompt, toast, transition overlay, Camp/Options modals) |
| Create | `Source/AscendantGame/Private/UI/FieldHUDWidget.cpp` | Construct and update Field HUD widgets |
| Create | `Source/AscendantGame/Public/Game/AscendantFieldGameMode.h` | `AAscendantFieldGameMode` (`?NoField`, stage/actor spawning, pending battle return handling) |
| Create | `Source/AscendantGame/Private/Game/AscendantFieldGameMode.cpp` | Spawn `AFieldSanctumStage`, Shrine, 3 Reliquaries, 3 Guardians, and Rhen at consumed return/saved/Shrine transform |
| Create | `Source/AscendantGame/Public/Game/FieldPlayerController.h` | `AFieldPlayerController` (movement/look/sprint, Threat stepping, guardian/interact polling, `0.55 s` engage transition, Camp/Options modals) |
| Create | `Source/AscendantGame/Private/Game/FieldPlayerController.cpp` | Complete field controller input, transition, and modal routing |
| Modify | `Source/AscendantGame/Private/UI/BattleText.cpp` | Add all 21 Slice 3B `Field_*`, `Victory_ReturnField`, `Defeat_ReturnShrine`, `Options_RetreatField` keys |
| Modify | `Content/Localization/StringTables/BattleUI.csv` | Add matching English copy for all 21 Slice 3B keys |
| Create | `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp` | World & UI specs `Ascendant.Game.Field.WorldLoop` and `Ascendant.Game.Field.BattleReturn` |
| Modify | `Source/AscendantGame/Private/Battle/BattleDirector.cpp` | Notify `CompleteFieldBattleVictory()` / `CompleteFieldBattleDefeatOrRetreat(true)` when `HasActiveFieldEncounter()` |
| Modify | `Source/AscendantGame/Public/UI/BattleResultsWidget.h` | Add optional `bool bInReturnToField = false` to `ShowCampaignVictory` / `ShowCampaignDefeat` |
| Modify | `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp` | Render `Victory_ReturnField` / `Defeat_ReturnShrine` when `bInReturnToField` |
| Modify | `Source/AscendantGame/Public/UI/BattleOptionsWidget.h` | Add optional `bool bInFieldEncounter = false` to `ShowModel` |
| Modify | `Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp` | Render row 9 as `Options_RetreatField` when `bInFieldEncounter` |
| Modify | `Source/AscendantGame/Public/UI/BattleHUDWidget.h` | Pass `bInReturnToField`/`bInFieldEncounter` + add transition flash fade-in/fade-out overlay |
| Modify | `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp` | Construct & animate battle transition overlay; wire field-aware Results/Options labels |
| Modify | `Source/AscendantGame/Public/Game/BattlePlayerController.h` | Add `TravelToFieldMap` callback hook (default `OpenLevel`) & pending return transition state |
| Modify | `Source/AscendantGame/Private/Game/BattlePlayerController.cpp` | Route Victory `Return to Sanctum`, Defeat `Return to Shrine`, and Options `Retreat to Sanctum` cleanly |
| Create | `Content/Python/synth_field_props.py` | Synthesize `SM_Field_Walkway`, `SM_Field_Staircase`, `SM_Field_Reliquary`, `SM_Field_ThreatSigil` reusing `synth_battle_arena` |
| Create | `Content/Python/test_synth_field_props.py` | Unit tests verifying determinism, `dot > 0.999` outward unit normals, manifold geometry, `Z = 0` ground contact |
| Modify | `Content/Python/seed_battle_content.py` | Import 4 Nanite `SM_Field_*` meshes, seed `L_SanctumApproach.umap` (`AscendantFieldGameMode`), set `L_BattleArena.umap` `DefaultGameMode` |
| Modify | `Config/DefaultEngine.ini` | Point `GameDefaultMap` and `EditorStartupMap` at `/Game/Maps/L_SanctumApproach.L_SanctumApproach` |
| Modify | `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` | Validate `/Game/Maps/L_SanctumApproach`, `/Game/Maps/L_BattleArena`, and 4 `SM_Field_*` Nanite meshes |
| Modify | `README.md` | Document Slice 3B 3D Field Exploration, Threat Sigil, Milestone Guardians, Reliquaries, and Save v2 |
| Modify | `docs/playtest/battle-prototype-checklist.md` | Append §15 3D Field Exploration (`L_SanctumApproach`) & Seamless Field ↔ Battle Transitions |

---

### Task 1: Pure-C++ `FFieldThreatModel` & `FFieldSanctumLayout` (`AscendantGame`)

**Files:**
- Create: `Source/AscendantGame/Public/Field/FieldThreatModel.h`
- Create: `Source/AscendantGame/Private/Field/FieldThreatModel.cpp`
- Create: `Source/AscendantGame/Public/Field/FieldSanctumLayout.h`
- Create: `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp`
- Test: `Source/AscendantGame/Private/Tests/FieldThreatAndLayoutTests.cpp`

**Interfaces:**
- Consumes: `CoreMinimal.h`, `BattleTypes.h` (`FBattleInventorySlot`), `BattleProgression.h` (`FCampaignState`, `FEncounterCampaignSpec`, `FBattleProgression::IsEncounterUnlocked`).
- Produces:
  - `enum class EFieldThreatTier : uint8 { Safe, Low, Rising, Imminent }`
  - `class ASCENDANTGAME_API FFieldThreatModel` (`Reset`, `SetZone`, `AdvanceMovement`, `GetThreatMeter`, `GetGraceRemainingSeconds`, `IsInGracePeriod`, `GetActiveZoneIndex`, `IsInHostileZone`, `GetTier`)
  - `struct FFieldZoneSpec`, `struct FFieldReliquarySpec`, `struct FFieldGuardianSpec`, `struct FFieldPlacementTransform`, `struct FFieldSanctumPlacement`
  - `class ASCENDANTGAME_API FFieldSanctumLayout` (`BuildSanctumApproach`, `FindZoneAtLocation`, `GetShrineSpawnLocation`, `GetShrineSpawnYaw`, `GetShrineLocation`, `ResolveRoamingEncounterIndex`, `FindGuardianIdForEncounterId`, `IsLocationWithinPlayableBounds`)

- [ ] **Step 1: Write the failing test `Source/AscendantGame/Private/Tests/FieldThreatAndLayoutTests.cpp`**

Create `Source/AscendantGame/Private/Tests/FieldThreatAndLayoutTests.cpp`:

```cpp
#include "Field/FieldSanctumLayout.h"
#include "Field/FieldThreatModel.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFieldThreatModelSpec, "Ascendant.Game.Field.ThreatModel", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldThreatModelSpec)

void FFieldThreatModelSpec::Define()
{
	It(TEXT("accumulates Threat by horizontal movement distance transitions tiers and resets in Safe zones"), [this]()
	{
		FFieldThreatModel Model;
		TestEqual(TEXT("Starts Safe"), Model.GetTier(), EFieldThreatTier::Safe);
		TestNearlyEqual(TEXT("Starts at zero Threat"), Model.GetThreatMeter(), 0.0f);

		// Safe zone ignores movement
		Model.SetZone(0, false, 0.0f);
		TestFalse(TEXT("Safe zone never triggers"), Model.AdvanceMovement(5000.0f, 1.0f));
		TestEqual(TEXT("Remains Safe"), Model.GetTier(), EFieldThreatTier::Safe);

		// Hostile zone with 2000 cm trigger distance
		Model.SetZone(1, true, 2000.0f);
		TestEqual(TEXT("Enters hostile zone at Low tier"), Model.GetTier(), EFieldThreatTier::Low);

		TestFalse(TEXT("Standing still adds zero Threat"), Model.AdvanceMovement(0.0f, 5.0f));
		TestNearlyEqual(TEXT("Threat still zero"), Model.GetThreatMeter(), 0.0f);

		// 1000 cm -> 0.50 (Rising)
		TestFalse(TEXT("Half distance does not trigger"), Model.AdvanceMovement(1000.0f, 1.0f));
		TestNearlyEqual(TEXT("Threat at 0.50"), Model.GetThreatMeter(), 0.50f, 0.001f);
		TestEqual(TEXT("0.50 is Rising tier"), Model.GetTier(), EFieldThreatTier::Rising);

		// +700 cm -> 0.85 (Imminent)
		TestFalse(TEXT("85 percent does not trigger yet"), Model.AdvanceMovement(700.0f, 1.0f));
		TestEqual(TEXT("0.85 is Imminent tier"), Model.GetTier(), EFieldThreatTier::Imminent);

		// +350 cm -> >= 1.0 (Triggers)
		TestTrue(TEXT("Crossing 1.0 triggers roaming encounter"), Model.AdvanceMovement(350.0f, 0.5f));
		TestNearlyEqual(TEXT("Clamped at 1.0"), Model.GetThreatMeter(), 1.0f, 0.001f);

		// Returning to Safe zone clears Threat immediately
		Model.SetZone(0, false, 0.0f);
		TestNearlyEqual(TEXT("Safe zone resets Threat to zero"), Model.GetThreatMeter(), 0.0f);
		TestEqual(TEXT("Tier back to Safe"), Model.GetTier(), EFieldThreatTier::Safe);
	});

	It(TEXT("suppresses Threat buildup during the post-battle grace period then resumes cleanly"), [this]()
	{
		FFieldThreatModel Model;
		Model.SetZone(1, true, 1000.0f);
		Model.Reset(0.0f, 2.5f);

		TestTrue(TEXT("Grace active initially"), Model.IsInGracePeriod());
		TestFalse(TEXT("Movement during grace ignored"), Model.AdvanceMovement(2000.0f, 1.5f));
		TestNearlyEqual(TEXT("Threat still zero while in grace"), Model.GetThreatMeter(), 0.0f);
		TestTrue(TEXT("1.0s grace still remaining"), Model.IsInGracePeriod());

		// Tick through remaining 1.0s grace
		TestFalse(TEXT("Grace expiry tick does not count movement"), Model.AdvanceMovement(500.0f, 1.0f));
		TestFalse(TEXT("Grace expired"), Model.IsInGracePeriod());

		// Next movement accumulates normally
		TestFalse(TEXT("500 cm builds 0.5 Threat"), Model.AdvanceMovement(500.0f, 0.5f));
		TestNearlyEqual(TEXT("Threat now 0.5"), Model.GetThreatMeter(), 0.5f, 0.001f);
	});
}

BEGIN_DEFINE_SPEC(FFieldSanctumLayoutSpec, "Ascendant.Game.Field.Layout", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldSanctumLayoutSpec)

void FFieldSanctumLayoutSpec::Define()
{
	It(TEXT("builds 3 terraces 3 reliquaries 3 guardians and resolves zones and roaming fallbacks cleanly"), [this]()
	{
		const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();

		TestEqual(TEXT("Four defined zones (Forecourt plus 3 hostile terraces)"), Placement.Zones.Num(), 4);
		TestEqual(TEXT("Three Supply Reliquaries"), Placement.Reliquaries.Num(), 3);
		TestEqual(TEXT("Three Milestone Guardians"), Placement.Guardians.Num(), 3);
		TestTrue(TEXT("Has walkway tiles"), Placement.Walkways.Num() >= 10);
		TestEqual(TEXT("Has two ceremonial staircases"), Placement.Staircases.Num(), 2);
		TestTrue(TEXT("Has columns"), Placement.Columns.Num() >= 12);
		TestTrue(TEXT("Has braziers"), Placement.Braziers.Num() >= 8);

		// Verify zone lookup across promenade
		const int32 ForecourtIdx = FFieldSanctumLayout::FindZoneAtLocation(Placement, FFieldSanctumLayout::GetShrineSpawnLocation());
		TestEqual(TEXT("Shrine spawn is in Sanctuary Forecourt (zone 0)"), ForecourtIdx, 0);
		TestFalse(TEXT("Forecourt is Safe"), Placement.Zones[ForecourtIdx].bHostile);

		const int32 OuterIdx = FFieldSanctumLayout::FindZoneAtLocation(Placement, FVector(5000.0, 0.0, 240.0));
		TestEqual(TEXT("X=5000 is Outer Steps (zone 1)"), OuterIdx, 1);
		TestTrue(TEXT("Outer Steps is Hostile"), Placement.Zones[OuterIdx].bHostile);
		TestEqual(TEXT("Outer Steps tier is 0"), Placement.Zones[OuterIdx].EncounterIndex, 0);

		const int32 ColonnadeIdx = FFieldSanctumLayout::FindZoneAtLocation(Placement, FVector(9000.0, 0.0, 480.0));
		TestEqual(TEXT("X=9000 is Shattered Colonnade (zone 2)"), ColonnadeIdx, 2);
		TestEqual(TEXT("Colonnade tier is 1"), Placement.Zones[ColonnadeIdx].EncounterIndex, 1);

		const int32 DaisIdx = FFieldSanctumLayout::FindZoneAtLocation(Placement, FVector(12200.0, 0.0, 480.0));
		TestEqual(TEXT("X=12200 is Inner Sanctum Dais (zone 3)"), DaisIdx, 3);
		TestEqual(TEXT("Inner Dais tier is 2"), Placement.Zones[DaisIdx].EncounterIndex, 2);

		// Verify roaming encounter fallback when exploring ahead before clearing tier 0
		TArray<FEncounterCampaignSpec> EncSpecs = {
			{ TEXT("OuterSteps"), 1, {} },
			{ TEXT("ColonnadeWardens"), 2, {} },
			{ TEXT("ShatteredDaisVanguard"), 4, {} }
		};
		FCampaignState FreshState;
		TestEqual(
			TEXT("Tier 2 zone clamps to unlocked tier 0 on fresh campaign"),
			FFieldSanctumLayout::ResolveRoamingEncounterIndex(FreshState, EncSpecs, 2),
			0);

		FreshState.ClearedEncounters.Add(TEXT("OuterSteps"));
		TestEqual(
			TEXT("Tier 2 zone clamps to unlocked tier 1 after clearing OuterSteps"),
			FFieldSanctumLayout::ResolveRoamingEncounterIndex(FreshState, EncSpecs, 2),
			1);

		FreshState.ClearedEncounters.Add(TEXT("ColonnadeWardens"));
		TestEqual(
			TEXT("Tier 2 zone unlocks tier 2 after clearing ColonnadeWardens"),
			FFieldSanctumLayout::ResolveRoamingEncounterIndex(FreshState, EncSpecs, 2),
			2);

		// Verify playable bounds check
		TestTrue(TEXT("Shrine spawn within playable bounds"), FFieldSanctumLayout::IsLocationWithinPlayableBounds(FFieldSanctumLayout::GetShrineSpawnLocation()));
		TestFalse(TEXT("Out-of-world Z=-9000 rejected"), FFieldSanctumLayout::IsLocationWithinPlayableBounds(FVector(0.0, 0.0, -9000.0)));
		TestFalse(TEXT("NaN location rejected"), FFieldSanctumLayout::IsLocationWithinPlayableBounds(FVector(NAN, 0.0, 0.0)));
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL with `'Field/FieldSanctumLayout.h' file not found`.

- [ ] **Step 3: Implement `FieldThreatModel.h/.cpp` and `FieldSanctumLayout.h/.cpp`**

Create `Source/AscendantGame/Public/Field/FieldThreatModel.h`:

```cpp
#pragma once

#include "CoreMinimal.h"

UENUM()
enum class EFieldThreatTier : uint8
{
	Safe,
	Low,
	Rising,
	Imminent
};

/**
 * Pure-C++ (UObject-free) Threat Sigil state machine driven by horizontal walking distance in hostile zones.
 */
class ASCENDANTGAME_API FFieldThreatModel
{
public:
	static constexpr float RisingThreshold = 0.45f;
	static constexpr float ImminentThreshold = 0.80f;
	static constexpr float DefaultPostBattleGraceSeconds = 2.5f;

	void Reset(float InInitialThreat = 0.0f, float InGraceSeconds = 0.0f);
	void SetZone(int32 InZoneIndex, bool bInHostileZone, float InTriggerDistanceCm);

	/**
	 * Advances grace timer and adds distance-based Threat when inside a hostile zone after grace expires.
	 * Returns true on the step that Threat reaches 1.0 (roaming encounter trigger).
	 */
	bool AdvanceMovement(float InHorizontalDistanceCm, float InDeltaSeconds);

	float GetThreatMeter() const { return ThreatMeter; }
	float GetGraceRemainingSeconds() const { return GraceRemainingSeconds; }
	bool IsInGracePeriod() const { return GraceRemainingSeconds > 0.0f; }
	int32 GetActiveZoneIndex() const { return ActiveZoneIndex; }
	bool IsInHostileZone() const { return bHostileZone; }
	EFieldThreatTier GetTier() const;

private:
	float ThreatMeter = 0.0f;
	float GraceRemainingSeconds = 0.0f;
	int32 ActiveZoneIndex = INDEX_NONE;
	bool bHostileZone = false;
	float TriggerDistanceCm = 0.0f;
};
```

Create `Source/AscendantGame/Private/Field/FieldThreatModel.cpp`:

```cpp
#include "Field/FieldThreatModel.h"

void FFieldThreatModel::Reset(float InInitialThreat, float InGraceSeconds)
{
	ThreatMeter = bHostileZone ? FMath::Clamp(InInitialThreat, 0.0f, 0.99f) : 0.0f;
	GraceRemainingSeconds = FMath::Max(0.0f, InGraceSeconds);
}

void FFieldThreatModel::SetZone(int32 InZoneIndex, bool bInHostileZone, float InTriggerDistanceCm)
{
	ActiveZoneIndex = InZoneIndex;
	bHostileZone = bInHostileZone;
	TriggerDistanceCm = bInHostileZone ? FMath::Max(1.0f, InTriggerDistanceCm) : 0.0f;
	if (!bHostileZone)
	{
		ThreatMeter = 0.0f;
	}
}

bool FFieldThreatModel::AdvanceMovement(float InHorizontalDistanceCm, float InDeltaSeconds)
{
	const float SafeDt = FMath::Max(0.0f, InDeltaSeconds);
	if (GraceRemainingSeconds > 0.0f)
	{
		GraceRemainingSeconds = FMath::Max(0.0f, GraceRemainingSeconds - SafeDt);
		return false;
	}
	if (!bHostileZone || TriggerDistanceCm <= 0.0f || InHorizontalDistanceCm <= 0.0f)
	{
		return false;
	}

	ThreatMeter = FMath::Clamp(ThreatMeter + (InHorizontalDistanceCm / TriggerDistanceCm), 0.0f, 1.0f);
	return ThreatMeter >= 1.0f;
}

EFieldThreatTier FFieldThreatModel::GetTier() const
{
	if (!bHostileZone)
	{
		return EFieldThreatTier::Safe;
	}
	if (ThreatMeter >= ImminentThreshold)
	{
		return EFieldThreatTier::Imminent;
	}
	if (ThreatMeter >= RisingThreshold)
	{
		return EFieldThreatTier::Rising;
	}
	return EFieldThreatTier::Low;
}
```

Create `Source/AscendantGame/Public/Field/FieldSanctumLayout.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "BattleProgression.h"
#include "BattleTypes.h"

struct FFieldZoneSpec
{
	FName ZoneId;
	FName LocalizationKey;
	double MinX = 0.0;
	double MaxX = 0.0;
	double FloorZ = 0.0;
	bool bHostile = false;
	int32 EncounterIndex = INDEX_NONE;
	float ThreatTriggerDistanceCm = 0.0f;
};

struct FFieldReliquarySpec
{
	FName ReliquaryId;
	FVector Location = FVector::ZeroVector;
	float YawDegrees = 0.0f;
	TArray<FBattleInventorySlot> Contents;
};

struct FFieldGuardianSpec
{
	FName GuardianId;
	FName MatchingEncounterId;
	int32 EncounterIndex = 0;
	FString EnemyAssetPath;
	FVector PatrolStart = FVector::ZeroVector;
	FVector PatrolEnd = FVector::ZeroVector;
	float PatrolSpeed = 160.0f;
	float SightRadius = 750.0f;
	float EngageRadius = 190.0f;
};

struct FFieldSanctumPlacement
{
	TArray<FFieldZoneSpec> Zones;
	TArray<FFieldReliquarySpec> Reliquaries;
	TArray<FFieldGuardianSpec> Guardians;

	TArray<FTransform> Walkways;
	TArray<FTransform> Staircases;
	TArray<FTransform> Columns;
	TArray<FTransform> BrokenArches;
	TArray<FTransform> Balustrades;
	TArray<FTransform> Braziers;
	TArray<FTransform> Monoliths;
	FTransform InnerDaisTransform = FTransform::Identity;
	FTransform InnerRuneRingTransform = FTransform::Identity;
};

/**
 * Deterministic 3-terrace spatial layout for L_SanctumApproach (Sanctuary Forecourt -> Outer Steps -> Shattered Colonnade -> Inner Sanctum Dais).
 */
class ASCENDANTGAME_API FFieldSanctumLayout
{
public:
	static FFieldSanctumPlacement BuildSanctumApproach();

	static FVector GetShrineSpawnLocation() { return FVector(300.0, 0.0, 92.0); }
	static float GetShrineSpawnYaw() { return 0.0f; }
	static FVector GetShrineLocation() { return FVector(900.0, 0.0, 0.0); }

	static int32 FindZoneAtLocation(const FFieldSanctumPlacement& InPlacement, const FVector& InLocation);

	/** Clamps a zone's desired EncounterIndex down to the highest unlocked encounter in InState. */
	static int32 ResolveRoamingEncounterIndex(
		const FCampaignState& InState,
		const TArray<FEncounterCampaignSpec>& InEncounters,
		int32 InDesiredEncounterIndex);

	/** Maps a Slice 3A EncounterId (OuterSteps / ColonnadeWardens / ShatteredDaisVanguard) to its Milestone GuardianId for Save v1->v2 migration. */
	static FName FindGuardianIdForEncounterId(FName InEncounterId);

	static bool IsLocationWithinPlayableBounds(const FVector& InLocation);
};
```

Create `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp`:

```cpp
#include "Field/FieldSanctumLayout.h"

FFieldSanctumPlacement FFieldSanctumLayout::BuildSanctumApproach()
{
	FFieldSanctumPlacement Out;

	// 1. Zones along +X promenade
	Out.Zones = {
		{ TEXT("SanctuaryForecourt"), TEXT("Field_Zone_Forecourt"), -1000.0, 2200.0, 0.0, false, INDEX_NONE, 0.0f },
		{ TEXT("OuterSteps"), TEXT("Field_Zone_OuterSteps"), 2200.0, 6800.0, 240.0, true, 0, 2800.0f },
		{ TEXT("ShatteredColonnade"), TEXT("Field_Zone_Colonnade"), 6800.0, 10800.0, 480.0, true, 1, 2400.0f },
		{ TEXT("InnerSanctumDais"), TEXT("Field_Zone_InnerDais"), 10800.0, 15000.0, 480.0, true, 2, 2400.0f }
	};

	// 2. Modular Walkways (base SM_Field_Walkway is 1200x1200x80 with Z=0 top surface)
	// Forecourt (X = -600 .. 2200, width 2200)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(100.0, 0.0, 0.0), FVector(1.17f, 1.85f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(1500.0, 0.0, 0.0), FVector(1.17f, 1.85f, 1.0f)));

	// Staircase 1 (SM_Field_Staircase is 960x1200x240, origin at bottom-start X=0..960, Z=0..240)
	Out.Staircases.Add(FTransform(FRotator::ZeroRotator, FVector(2200.0, 0.0, 0.0), FVector(1.0f, 1.15f, 1.0f)));

	// Outer Steps terrace (X = 3160 .. 6800, Z = 240)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(3760.0, 0.0, 240.0), FVector(1.02f, 1.68f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(4980.0, 0.0, 240.0), FVector(1.02f, 1.68f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(6200.0, 0.0, 240.0), FVector(1.02f, 1.68f, 1.0f)));
	// Reliquary 2 side alcove (+Y wing at X=4900)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(4900.0, 1100.0, 240.0), FVector(0.70f, 0.60f, 1.0f)));

	// Staircase 2 (X = 6800 .. 7760, Z = 240 -> 480)
	Out.Staircases.Add(FTransform(FRotator::ZeroRotator, FVector(6800.0, 0.0, 240.0), FVector(1.0f, 1.15f, 1.0f)));

	// Shattered Colonnade bridge (X = 7760 .. 10960, Z = 480)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(8360.0, 0.0, 480.0), FVector(1.02f, 1.35f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(9560.0, 0.0, 480.0), FVector(1.02f, 1.35f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(10560.0, 0.0, 480.0), FVector(0.75f, 1.35f, 1.0f)));
	// Reliquary 3 side overlook (-Y wing at X=9300)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(9300.0, -1040.0, 480.0), FVector(0.70f, 0.60f, 1.0f)));

	// Inner Sanctum Dais (reuses SM_Arena_Dais + SM_Arena_RuneRing centered at X=12200, Z=480)
	Out.InnerDaisTransform = FTransform(FRotator::ZeroRotator, FVector(12200.0, 0.0, 480.0), FVector(1.0f, 1.0f, 1.0f));
	Out.InnerRuneRingTransform = FTransform(FRotator::ZeroRotator, FVector(12200.0, 0.0, 480.0), FVector(1.0f, 1.0f, 1.0f));

	// 3. Architectural colonnade framing (columns, broken arches, balustrades, braziers, monoliths)
	auto AddFlankingPair = [](TArray<FTransform>& Target, double X, double HalfY, double Z, double Scale = 1.0)
	{
		Target.Add(FTransform(FRotator(0.0, 0.0, 0.0), FVector(X, -HalfY, Z), FVector(Scale)));
		Target.Add(FTransform(FRotator(0.0, 180.0, 0.0), FVector(X, HalfY, Z), FVector(Scale)));
	};

	// Forecourt columns, braziers & entry broken arch
	AddFlankingPair(Out.Columns, 200.0, 960.0, 0.0, 1.0);
	AddFlankingPair(Out.Columns, 1100.0, 960.0, 0.0, 1.0);
	AddFlankingPair(Out.Columns, 1950.0, 960.0, 0.0, 1.0);
	AddFlankingPair(Out.Braziers, 620.0, 620.0, 0.0, 1.0);
	AddFlankingPair(Out.Braziers, 1820.0, 620.0, 0.0, 1.0);
	Out.BrokenArches.Add(FTransform(FRotator(0.0, 90.0, 0.0), FVector(2150.0, 0.0, 420.0), FVector(1.25f)));

	// Outer Steps colonnade columns, balustrades & braziers
	for (double X = 3450.0; X <= 6550.0; X += 1000.0)
	{
		AddFlankingPair(Out.Columns, X, 880.0, 240.0, 1.0);
	}
	AddFlankingPair(Out.Braziers, 3600.0, 660.0, 240.0, 1.0);
	AddFlankingPair(Out.Braziers, 6350.0, 660.0, 240.0, 1.0);
	Out.BrokenArches.Add(FTransform(FRotator(0.0, 90.0, 0.0), FVector(6750.0, 0.0, 660.0), FVector(1.20f)));

	// Balustrades along terrace edges (respecting alcove openings)
	for (double X = 200.0; X <= 1850.0; X += 360.0)
	{
		Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, 1040.0, 0.0), FVector(1.0f)));
		if (X < 1050.0 || X > 1650.0)
		{
			Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, -1040.0, 0.0), FVector(1.0f)));
		}
	}
	for (double X = 3450.0; X <= 6450.0; X += 360.0)
	{
		Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, -950.0, 240.0), FVector(1.0f)));
		if (X < 4550.0 || X > 5250.0)
		{
			Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, 950.0, 240.0), FVector(1.0f)));
		}
	}

	// Shattered Colonnade columns, balustrades & braziers
	for (double X = 8050.0; X <= 10450.0; X += 800.0)
	{
		AddFlankingPair(Out.Columns, X, 720.0, 480.0, 1.0);
	}
	AddFlankingPair(Out.Braziers, 8150.0, 540.0, 480.0, 1.0);
	AddFlankingPair(Out.Braziers, 10250.0, 540.0, 480.0, 1.0);
	for (double X = 8050.0; X <= 10350.0; X += 360.0)
	{
		Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, 760.0, 480.0), FVector(1.0f)));
		if (X < 8950.0 || X > 9650.0)
		{
			Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, -760.0, 480.0), FVector(1.0f)));
		}
	}

	// Inner Sanctum Dais perimeter monoliths & braziers (6 floating monoliths around X=12200)
	for (int32 Idx = 0; Idx < 6; ++Idx)
	{
		const double AngleRad = FMath::DegreesToRadians(-135.0 + static_cast<double>(Idx) * 54.0);
		const double Radius = 1480.0;
		const FVector Pos(
			12200.0 + FMath::Cos(AngleRad) * Radius,
			FMath::Sin(AngleRad) * Radius,
			480.0 + 360.0 + ((Idx % 2 == 0) ? 70.0 : -35.0));
		const double YawDeg = FMath::RadiansToDegrees(AngleRad) + 180.0;
		Out.Monoliths.Add(FTransform(FRotator(0.0, YawDeg, 0.0), Pos, FVector(1.15f)));
	}
	AddFlankingPair(Out.Braziers, 11400.0, 760.0, 480.0, 1.0);
	AddFlankingPair(Out.Braziers, 13000.0, 760.0, 480.0, 1.0);

	// 4. Three Supply Reliquaries
	Out.Reliquaries = {
		{
			TEXT("Reliquary_Forecourt"),
			FVector(1350.0, -780.0, 0.0),
			90.0f,
			{ { TEXT("SunleafTonic"), 2 } }
		},
		{
			TEXT("Reliquary_Colonnade"),
			FVector(4900.0, 880.0, 240.0),
			-90.0f,
			{ { TEXT("CinderDraught"), 2 } }
		},
		{
			TEXT("Reliquary_Overlook"),
			FVector(9300.0, -840.0, 480.0),
			90.0f,
			{ { TEXT("StarwellElixir"), 1 }, { TEXT("DawnsparkBalm"), 1 } }
		}
	};

	// 5. Three Visible Milestone Guardians
	Out.Guardians = {
		{
			TEXT("Guardian_OuterSteps"),
			TEXT("OuterSteps"),
			0,
			TEXT("/Game/Battle/Enemies/DA_Enemy_AshenSentinel.DA_Enemy_AshenSentinel"),
			FVector(5100.0, -340.0, 240.0),
			FVector(5100.0, 340.0, 240.0),
			155.0f,
			750.0f,
			190.0f
		},
		{
			TEXT("Guardian_ColonnadeWardens"),
			TEXT("ColonnadeWardens"),
			1,
			TEXT("/Game/Battle/Enemies/DA_Enemy_ObsidianJuggernaut.DA_Enemy_ObsidianJuggernaut"),
			FVector(9150.0, -280.0, 480.0),
			FVector(9150.0, 280.0, 480.0),
			140.0f,
			780.0f,
			200.0f
		},
		{
			TEXT("Guardian_AstralVanguard"),
			TEXT("ShatteredDaisVanguard"),
			2,
			TEXT("/Game/Battle/Enemies/DA_Enemy_AstralArchon.DA_Enemy_AstralArchon"),
			FVector(12200.0, -320.0, 480.0),
			FVector(12200.0, 320.0, 480.0),
			165.0f,
			820.0f,
			210.0f
		}
	};

	return Out;
}

int32 FFieldSanctumLayout::FindZoneAtLocation(const FFieldSanctumPlacement& InPlacement, const FVector& InLocation)
{
	for (int32 Idx = 0; Idx < InPlacement.Zones.Num(); ++Idx)
	{
		const FFieldZoneSpec& Zone = InPlacement.Zones[Idx];
		if (InLocation.X >= Zone.MinX && InLocation.X < Zone.MaxX)
		{
			return Idx;
		}
	}
	if (!InPlacement.Zones.IsEmpty())
	{
		return (InLocation.X < InPlacement.Zones[0].MinX) ? 0 : (InPlacement.Zones.Num() - 1);
	}
	return INDEX_NONE;
}

int32 FFieldSanctumLayout::ResolveRoamingEncounterIndex(
	const FCampaignState& InState,
	const TArray<FEncounterCampaignSpec>& InEncounters,
	int32 InDesiredEncounterIndex)
{
	if (InEncounters.IsEmpty())
	{
		return 0;
	}
	const int32 ClampedDesired = FMath::Clamp(InDesiredEncounterIndex, 0, InEncounters.Num() - 1);
	for (int32 Candidate = ClampedDesired; Candidate >= 0; --Candidate)
	{
		if (FBattleProgression::IsEncounterUnlocked(InState, InEncounters, Candidate))
		{
			return Candidate;
		}
	}
	return 0;
}

FName FFieldSanctumLayout::FindGuardianIdForEncounterId(FName InEncounterId)
{
	if (InEncounterId == TEXT("OuterSteps"))
	{
		return TEXT("Guardian_OuterSteps");
	}
	if (InEncounterId == TEXT("ColonnadeWardens"))
	{
		return TEXT("Guardian_ColonnadeWardens");
	}
	if (InEncounterId == TEXT("ShatteredDaisVanguard"))
	{
		return TEXT("Guardian_AstralVanguard");
	}
	return NAME_None;
}

bool FFieldSanctumLayout::IsLocationWithinPlayableBounds(const FVector& InLocation)
{
	if (InLocation.ContainsNaN())
	{
		return false;
	}
	return InLocation.X >= -1000.0 && InLocation.X <= 15000.0
		&& InLocation.Y >= -3000.0 && InLocation.Y <= 3000.0
		&& InLocation.Z >= -200.0 && InLocation.Z <= 1500.0;
}
```

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.Field
```
Expected: Build succeeds with 0 warnings; `Ascendant.Game.Field.ThreatModel` and `Ascendant.Game.Field.Layout` PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Field/FieldThreatModel.h \
        Source/AscendantGame/Private/Field/FieldThreatModel.cpp \
        Source/AscendantGame/Public/Field/FieldSanctumLayout.h \
        Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp \
        Source/AscendantGame/Private/Tests/FieldThreatAndLayoutTests.cpp
git commit -m "feat(field): add pure-C++ FFieldThreatModel and FFieldSanctumLayout"
```

---

### Task 2: `FFieldWorldState`, `FFieldReturnContext` & `UAscendantSaveGame` v2 (+ v1 → v2 Migration)

**Files:**
- Modify: `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h:58-83`
- Modify: `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h:1-111`
- Modify: `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp:1-327`
- Test: `Source/AscendantGame/Private/Tests/AscendantSaveV2MigrationTests.cpp`

**Interfaces:**
- Consumes: `FFieldSanctumLayout::GetShrineSpawnLocation()`, `GetShrineSpawnYaw()`, `ResolveRoamingEncounterIndex()`, `FindGuardianIdForEncounterId()`, `IsLocationWithinPlayableBounds()`, `FFieldThreatModel::DefaultPostBattleGraceSeconds` (Task 1).
- Produces:
  - `UAscendantSaveGame::CurrentSaveVersion = 2` (plus `bHasSavedFieldTransform`, `FieldPlayerLocation`, `FieldPlayerYaw`, `OpenedReliquaries`, `DefeatedGuardians`, `FieldThreatMeter`)
  - `struct FFieldWorldState`, `struct FFieldReturnContext`
  - `UAscendantCampaignSubsystem` methods: `GetFieldState()`, `GetFieldReturnContext()`, `UpdateFieldTransformAndThreat(...)`, `HasOpenedReliquary(FName)`, `GrantFieldReliquaryLoot(FName, const TArray<FBattleInventorySlot>&, int32&)`, `IsGuardianDefeated(FName)`, `IsEncounterIndexUnlocked(int32)`, `BeginFieldEncounter(int32, FName, bool, const FVector&, float)`, `HasActiveFieldEncounter()`, `CompleteFieldBattleVictory()`, `CompleteFieldBattleDefeatOrRetreat(bool)`, `RequestReturnToField()`, `ConsumePendingFieldReturn(FVector&, float&, float&)`, `ClearFieldReturnContext()`

- [ ] **Step 1: Write the failing test `Source/AscendantGame/Private/Tests/AscendantSaveV2MigrationTests.cpp`**

Create `Source/AscendantGame/Private/Tests/AscendantSaveV2MigrationTests.cpp`:

```cpp
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Campaign/AscendantSaveGame.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Field/FieldSanctumLayout.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UCampaignDefinition* MakeFieldSaveTestCampaign()
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 11);
		UBattleEncounterDefinition* Enc1 = MakeTransientEncounter(2, 1, 22);
		Enc1->Party = Enc0->Party;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, { Tonic }, { 1 });
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc1, {}, {});
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FAscendantSaveV2MigrationSpec, "Ascendant.Game.Campaign.SaveV2", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantSaveV2MigrationSpec)

void FAscendantSaveV2MigrationSpec::Define()
{
	It(TEXT("round-trips Save v2 field state migrates Save v1 cleanly and rejects invalid versions"), [this]()
	{
		if (!GEngine)
		{
			return;
		}
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		GI->Init();
		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			GI->Shutdown();
			return;
		}

		const FString Prefix = TEXT("AscendantTest_SaveV2_");
		Sub->SetSlotPrefixForTesting(Prefix);
		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}

		UCampaignDefinition* Campaign = MakeFieldSaveTestCampaign();
		Sub->InitializeWithDefinition(Campaign);

		// 1. Reliquary loot grant + pouch-full protection
		int32 NeededSlots = 0;
		TestTrue(
			TEXT("Reliquary grant succeeds when space available"),
			Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Forecourt"), { { TEXT("SunleafTonic"), 2 } }, NeededSlots));
		TestTrue(TEXT("Reliquary recorded opened"), Sub->HasOpenedReliquary(TEXT("Reliquary_Forecourt")));
		TestEqual(TEXT("Pouch now has 4 Tonics"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory), 4);

		// Fill pouch to 31 items, then attempt a 2-item reliquary -> must refuse & stay unopened
		Sub->GetMutableStateForTesting().Inventory = { { TEXT("SunleafTonic"), 31 } };
		NeededSlots = 0;
		TestFalse(
			TEXT("Reliquary refuses when pouch lacks full stack room"),
			Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Colonnade"), { { TEXT("SunleafTonic"), 2 } }, NeededSlots));
		TestEqual(TEXT("Reports 2 needed slots"), NeededSlots, 2);
		TestFalse(TEXT("Unclaimed reliquary stays unopened"), Sub->HasOpenedReliquary(TEXT("Reliquary_Colonnade")));

		// 2. Save v2 round-trip
		Sub->GetMutableStateForTesting().Inventory = { { TEXT("SunleafTonic"), 4 } };
		const FVector SavedLoc(4820.0, 120.0, 240.0);
		Sub->UpdateFieldTransformAndThreat(SavedLoc, 45.0f, 0.62f);
		TestTrue(TEXT("BeginFieldEncounter succeeds"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, SavedLoc, 45.0f));
		Sub->CompleteFieldBattleVictory();
		TestTrue(TEXT("Milestone guardian marked defeated"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));

		TestTrue(TEXT("SaveToSlot 0 writes v2"), Sub->SaveToSlot(0));
		Sub->StartNewCampaign();
		TestFalse(TEXT("NewCampaign clears field opened reliquaries"), Sub->HasOpenedReliquary(TEXT("Reliquary_Forecourt")));
		TestFalse(TEXT("NewCampaign clears defeated guardians"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));

		TestTrue(TEXT("LoadFromSlot 0 restores v2"), Sub->LoadFromSlot(0));
		TestTrue(TEXT("Saved field transform flag restored"), Sub->GetFieldState().bHasSavedFieldTransform);
		TestNearlyEqual(TEXT("Saved X restored"), Sub->GetFieldState().PlayerLocation.X, 4820.0, 0.1);
		TestNearlyEqual(TEXT("Saved Yaw restored"), Sub->GetFieldState().PlayerYaw, 45.0f, 0.1f);
		TestTrue(TEXT("Opened reliquary restored"), Sub->HasOpenedReliquary(TEXT("Reliquary_Forecourt")));
		TestTrue(TEXT("Defeated guardian restored"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));

		// 3. v1 -> v2 migration
		UAscendantSaveGame* LegacyV1 = Cast<UAscendantSaveGame>(UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
		LegacyV1->SaveVersion = 1;
		LegacyV1->SavedTimestampUtc = TEXT("2026-12-06T00:00:00Z");
		LegacyV1->ActiveEncounterIndex = 1;
		LegacyV1->ClearedEncounters = { TEXT("OuterSteps") };
		LegacyV1->Inventory = { { TEXT("SunleafTonic"), 3 } };
		TestTrue(TEXT("Wrote synthetic v1 save to slot 1"), UGameplayStatics::SaveGameToSlot(LegacyV1, Prefix + TEXT("1"), 0));

		TestTrue(TEXT("Slot 1 summary recognizes v1 save"), Sub->GetSlotSummary(1).bOccupied);
		TestTrue(TEXT("LoadFromSlot 1 migrates v1 cleanly"), Sub->LoadFromSlot(1));
		TestFalse(TEXT("Migrated v1 spawns at Shrine (no saved field transform)"), Sub->GetFieldState().bHasSavedFieldTransform);
		TestTrue(TEXT("Migrated v1 maps ClearedEncounters OuterSteps to Guardian_OuterSteps"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));
		TestNearlyEqual(TEXT("Migrated v1 threat is zero"), Sub->GetFieldState().ThreatMeter, 0.0f);

		// 4. Corrupted v2 transform falls back cleanly to Shrine; unsupported v99 rejected
		UAscendantSaveGame* CorruptLoc = Cast<UAscendantSaveGame>(UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
		CorruptLoc->SaveVersion = 2;
		CorruptLoc->bHasSavedFieldTransform = true;
		CorruptLoc->FieldPlayerLocation = FVector(999999.0, 0.0, -5000.0);
		CorruptLoc->FieldThreatMeter = 1.5f;
		UGameplayStatics::SaveGameToSlot(CorruptLoc, Prefix + TEXT("2"), 0);
		TestTrue(TEXT("Corrupted v2 still loads sanitized"), Sub->LoadFromSlot(2));
		TestFalse(TEXT("Out-of-bounds location falls back to Shrine"), Sub->GetFieldState().bHasSavedFieldTransform);
		TestTrue(TEXT("Threat clamped below 1.0"), Sub->GetFieldState().ThreatMeter <= 0.99f);

		CorruptLoc->SaveVersion = 99;
		UGameplayStatics::SaveGameToSlot(CorruptLoc, Prefix + TEXT("2"), 0);
		TestFalse(TEXT("Future version 99 rejected"), Sub->LoadFromSlot(2));

		// 5. Return context: Victory exact-spot vs Defeat Shrine respawn
		const FVector CombatLoc(6000.0, -100.0, 240.0);
		Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, CombatLoc, 90.0f);
		Sub->CompleteFieldBattleVictory();
		Sub->RequestReturnToField();
		FVector SpawnLoc = FVector::ZeroVector;
		float SpawnYaw = 0.0f;
		float GraceSec = 0.0f;
		TestTrue(TEXT("Consumes pending Victory return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Victory returns to pre-battle X"), SpawnLoc.X, 6000.0, 0.1);
		TestNearlyEqual(TEXT("Victory returns to pre-battle Yaw"), SpawnYaw, 90.0f, 0.1f);
		TestNearlyEqual(TEXT("Victory grants 2.5s grace"), GraceSec, 2.5f, 0.01f);

		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 0;
		Sub->BeginFieldEncounter(1, TEXT("Guardian_ColonnadeWardens"), true, FVector(9000.0, 0.0, 480.0), 180.0f);
		Sub->CompleteFieldBattleDefeatOrRetreat(true);
		Sub->RequestReturnToField();
		TestTrue(TEXT("Consumes pending Defeat return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Defeat respawns at Shrine X"), SpawnLoc.X, FFieldSanctumLayout::GetShrineSpawnLocation().X, 0.1);
		TestEqual(TEXT("Defeat keeps Hero 0 alive at >= 1 HP"), Sub->GetState().Party[0].CurrentHP, 1);
		TestFalse(TEXT("Defeat does NOT mark Guardian_ColonnadeWardens defeated"), Sub->IsGuardianDefeated(TEXT("Guardian_ColonnadeWardens")));

		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}
		GI->Shutdown();
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL because `GrantFieldReliquaryLoot`, `HasOpenedReliquary`, `BeginFieldEncounter`, `GetFieldState`, and v2 save fields do not exist yet.

- [ ] **Step 3: Implement `AscendantSaveGame.h` v2 and `AscendantCampaignSubsystem.h/.cpp` field state & migration**

1. Update `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h`:
   - Change `CurrentSaveVersion = 2`.
   - Add `UPROPERTY() bool bHasSavedFieldTransform = false;`, `UPROPERTY() FVector FieldPlayerLocation = FVector::ZeroVector;`, `UPROPERTY() float FieldPlayerYaw = 0.0f;`, `UPROPERTY() TArray<FName> OpenedReliquaries;`, `UPROPERTY() TArray<FName> DefeatedGuardians;`, `UPROPERTY() float FieldThreatMeter = 0.0f;`.
2. Update `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` & `Private/Campaign/AscendantCampaignSubsystem.cpp`:
   - Add `FFieldWorldState` and `FFieldReturnContext` structs.
   - Add `FieldState` and `FieldReturnContext` members on `UAscendantCampaignSubsystem`, reset in `StartNewCampaign()`.
   - Update `RestAtCamp()` to also clear `FieldState.ThreatMeter = 0.0f;`.
   - Implement `UpdateFieldTransformAndThreat`, `HasOpenedReliquary`, `GrantFieldReliquaryLoot` (check `TotalPouchCount + TotalIncoming <= BattleRules::MaxPouchItems` BEFORE adding any items so chest loot is never partially lost), `IsGuardianDefeated`, `IsEncounterIndexUnlocked`, `BeginFieldEncounter` (using `FFieldSanctumLayout::ResolveRoamingEncounterIndex` when `!bInIsMilestoneGuardian`, or checking `IsEncounterUnlocked` when milestone), `HasActiveFieldEncounter`, `CompleteFieldBattleVictory`, `CompleteFieldBattleDefeatOrRetreat`, `RequestReturnToField`, `ConsumePendingFieldReturn`, and `ClearFieldReturnContext`.
   - Update `PopulateSaveGameFromState` / `LoadFromSlot` / `GetSlotSummary` to support `SaveVersion == 1` (migrate `ClearedEncounters` -> `DefeatedGuardians` via `FFieldSanctumLayout::FindGuardianIdForEncounterId`, `bHasSavedFieldTransform = false`, `ThreatMeter = 0.0f`) and `SaveVersion == 2` (validate `IsLocationWithinPlayableBounds`, normalize yaw, prune `NAME_None`, clamp `ThreatMeter` to `[0.0f, 0.99f]`), rejecting `< 1` or `> CurrentSaveVersion`.

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.Campaign
```
Expected: Build succeeds with 0 warnings; `Ascendant.Game.Campaign.Subsystem` and `Ascendant.Game.Campaign.SaveV2` PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Campaign/AscendantSaveGame.h \
        Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h \
        Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp \
        Source/AscendantGame/Private/Tests/AscendantSaveV2MigrationTests.cpp
git commit -m "feat(campaign): add field world state return context and SaveGame v2 with v1 migration"
```


---

### Task 3: 3D Field World Actors (`IFieldInteractable`, `AFieldSanctumStage`, `AFieldHeroCharacter`, `AFieldShrineActor`, `AFieldReliquaryActor`, `AFieldGuardianActor`)

**Files:**
- Create: `Source/AscendantGame/Public/Field/FieldInteractable.h`
- Create: `Source/AscendantGame/Public/Field/FieldSanctumStage.h`
- Create: `Source/AscendantGame/Private/Field/FieldSanctumStage.cpp`
- Create: `Source/AscendantGame/Public/Field/FieldHeroCharacter.h`
- Create: `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp`
- Create: `Source/AscendantGame/Public/Field/FieldShrineActor.h`
- Create: `Source/AscendantGame/Private/Field/FieldShrineActor.cpp`
- Create: `Source/AscendantGame/Public/Field/FieldReliquaryActor.h`
- Create: `Source/AscendantGame/Private/Field/FieldReliquaryActor.cpp`
- Create: `Source/AscendantGame/Public/Field/FieldGuardianActor.h`
- Create: `Source/AscendantGame/Private/Field/FieldGuardianActor.cpp`
- Test: `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp`

**Interfaces:**
- Consumes: `FFieldSanctumLayout`, `FFieldSanctumPlacement`, `EFieldThreatTier` (Task 1), `UAscendantCampaignSubsystem` (Task 2), `UCombatantDefinition`, `UCombatantAnimSet`, `UBattleAnimInstance`, `AscendantAnimData::ResolveSoftAssetQuietly`.
- Produces:
  - `UFieldInteractable` / `IFieldInteractable` (`GetInteractPrompt() const`, `CanInteract() const`, `GetInteractLocation() const`, `ExecuteInteract(AFieldPlayerController* InController)`)
  - `class AFieldSanctumStage : public AActor` (`BuildFromLayout(const FFieldSanctumPlacement&)`, `GetWalkwayInstanceCount()`, `GetStaircaseInstanceCount()`, `GetBrazierLightCount()`)
  - `class AFieldHeroCharacter : public ACharacter` (`SetSprinting(bool)`, `SetMovementFrozen(bool)`, `IsMovementFrozen()`, `SetThreatVisual(EFieldThreatTier, float)`, `GetThreatVisualTier()`, `SetBattleTransitionAlpha(float)`, `IsUsingSkeletalAnim()`, `GetActiveAnimCue()`, `GetSpringArm()`)
  - `class AFieldShrineActor : public AActor` (implements `IFieldInteractable`, `PlayRestShimmer()`)
  - `class AFieldReliquaryActor : public AActor` (implements `IFieldInteractable`, `InitializeReliquary(const FFieldReliquarySpec&, bool bInOpened)`, `SetOpenedState(bool)`, `IsOpened()`, `GetReliquaryId()`, `GetContents()`)
  - `class AFieldGuardianActor : public AActor` (implements `IFieldInteractable`, `InitializeGuardian(const FFieldGuardianSpec&, bool bInDefeated, bool bInUnlocked)`, `SetDefeatedState(bool)`, `IsDefeated()`, `SetUnlockedState(bool)`, `IsUnlocked()`, `SetPatrolPaused(bool)`, `UpdateAlertAndPatrol(float DeltaSeconds, const FVector& HeroLocation, bool bCanAggro, bool& OutTriggeredEngage)`, `GetGuardianId()`, `GetEncounterIndex()`, `GetDisplayName()`)

- [ ] **Step 1: Write the failing test `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp`**

Create `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp`:

```cpp
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Field/FieldGuardianActor.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/FieldReliquaryActor.h"
#include "Field/FieldSanctumLayout.h"
#include "Field/FieldSanctumStage.h"
#include "Field/FieldShrineActor.h"
#include "Field/FieldThreatModel.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedFieldActorsWorld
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
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			Ctx.SetCurrentWorld(World);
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

		~FScopedFieldActorsWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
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

BEGIN_DEFINE_SPEC(FFieldActorsSpec, "Ascendant.Game.Field.Actors", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldActorsSpec)

void FFieldActorsSpec::Define()
{
	It(TEXT("spawns SanctumStage Hero Shrine Reliquary and Guardian with Threat Sigil sprint patrol and defeat state"), [this]()
	{
		FScopedFieldActorsWorld TestWorld;
		if (!TestTrue(TEXT("Created field actors test world"), TestWorld.Create()))
		{
			return;
		}

		const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();

		AFieldSanctumStage* Stage = TestWorld.World->SpawnActor<AFieldSanctumStage>();
		if (!TestNotNull(TEXT("Stage spawned"), Stage))
		{
			return;
		}
		Stage->BuildFromLayout(Placement);
		TestEqual(TEXT("Stage walkway instances match layout"), Stage->GetWalkwayInstanceCount(), Placement.Walkways.Num());
		TestEqual(TEXT("Stage staircase instances match layout"), Stage->GetStaircaseInstanceCount(), Placement.Staircases.Num());
		TestTrue(TEXT("Stage created brazier lights"), Stage->GetBrazierLightCount() > 0);

		AFieldHeroCharacter* Hero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineSpawnLocation(),
			FRotator(0.0, FFieldSanctumLayout::GetShrineSpawnYaw(), 0.0));
		if (!TestNotNull(TEXT("Hero spawned"), Hero))
		{
			return;
		}

		TestNearlyEqual(TEXT("Default walk speed is 420"), Hero->GetCharacterMovement()->MaxWalkSpeed, 420.0f, 0.1f);
		Hero->SetSprinting(true);
		TestNearlyEqual(TEXT("Sprint speed is 660"), Hero->GetCharacterMovement()->MaxWalkSpeed, 660.0f, 0.1f);
		Hero->SetSprinting(false);

		Hero->SetThreatVisual(EFieldThreatTier::Imminent, 0.90f);
		TestEqual(TEXT("Threat visual updated to Imminent"), Hero->GetThreatVisualTier(), EFieldThreatTier::Imminent);
		Hero->SetBattleTransitionAlpha(0.5f);
		TestTrue(TEXT("Spring arm zooms in during transition"), Hero->GetSpringArm() && Hero->GetSpringArm()->TargetArmLength < 420.0f);
		Hero->SetBattleTransitionAlpha(0.0f);

		AFieldShrineActor* Shrine = TestWorld.World->SpawnActor<AFieldShrineActor>(FFieldSanctumLayout::GetShrineLocation(), FRotator::ZeroRotator);
		TestNotNull(TEXT("Shrine spawned"), Shrine);
		TestTrue(TEXT("Shrine is interactable"), Shrine && Shrine->CanInteract());

		AFieldReliquaryActor* Reliquary = TestWorld.World->SpawnActor<AFieldReliquaryActor>(
			Placement.Reliquaries[0].Location,
			FRotator(0.0, Placement.Reliquaries[0].YawDegrees, 0.0));
		if (!TestNotNull(TEXT("Reliquary spawned"), Reliquary))
		{
			return;
		}
		Reliquary->InitializeReliquary(Placement.Reliquaries[0], false);
		TestTrue(TEXT("Unopened reliquary can interact"), Reliquary->CanInteract());
		Reliquary->SetOpenedState(true);
		TestFalse(TEXT("Opened reliquary cannot interact"), Reliquary->CanInteract());

		AFieldGuardianActor* Guardian = TestWorld.World->SpawnActor<AFieldGuardianActor>(
			Placement.Guardians[0].PatrolStart,
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("Guardian spawned"), Guardian))
		{
			return;
		}
		Guardian->InitializeGuardian(Placement.Guardians[0], false, true);
		const FVector InitialPos = Guardian->GetActorLocation();
		bool bTriggered = false;
		Guardian->UpdateAlertAndPatrol(0.5f, FVector::ZeroVector, true, bTriggered);
		TestFalse(TEXT("Distant hero does not trigger engage"), bTriggered);
		TestTrue(TEXT("Guardian moved along patrol path"), FVector::DistSquared2D(InitialPos, Guardian->GetActorLocation()) > 10.0);

		// Hero stepping into engage radius triggers combat
		Guardian->UpdateAlertAndPatrol(0.1f, Guardian->GetActorLocation() + FVector(50.0, 0.0, 0.0), true, bTriggered);
		TestTrue(TEXT("Hero within engage radius triggers combat"), bTriggered);

		// Defeated state hides guardian and suppresses triggers
		Guardian->SetDefeatedState(true);
		TestTrue(TEXT("Defeated guardian marked defeated"), Guardian->IsDefeated());
		TestTrue(TEXT("Defeated guardian hidden in game"), Guardian->IsHidden());
		bTriggered = false;
		Guardian->UpdateAlertAndPatrol(0.1f, Guardian->GetActorLocation(), true, bTriggered);
		TestFalse(TEXT("Defeated guardian never triggers engage"), bTriggered);

		TestWorld.Tick(0.033f);
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL because `FieldInteractable.h`, `FieldSanctumStage.h`, `FieldHeroCharacter.h`, `FieldShrineActor.h`, `FieldReliquaryActor.h`, and `FieldGuardianActor.h` do not exist yet.

- [ ] **Step 3: Implement all 6 Field actor/character classes**

1. Create `Source/AscendantGame/Public/Field/FieldInteractable.h`:
   - `UINTERFACE(MinimalAPI) class UFieldInteractable : public UInterface` and `class ASCENDANTGAME_API IFieldInteractable` with `virtual FText GetInteractPrompt() const = 0;`, `virtual bool CanInteract() const = 0;`, `virtual FVector GetInteractLocation() const = 0;`, `virtual void ExecuteInteract(AFieldPlayerController* InController) = 0;`.
2. Create `Source/AscendantGame/Public/Field/FieldSanctumStage.h` & `Private/Field/FieldSanctumStage.cpp`:
   - Mirrors `ABattleArena`: `UInstancedStaticMeshComponent`s for `WalkwaysHISM`, `StaircasesHISM`, `ColumnsHISM`, `BrokenArchesHISM`, `BalustradesHISM`, `BraziersHISM`, `MonolithsHISM`, plus `InnerDaisComp`, `InnerRuneRingComp`, `UDirectionalLightComponent`, `USkyLightComponent`, `USkyAtmosphereComponent`, `UExponentialHeightFogComponent`, `UPostProcessComponent`, and `TArray<TObjectPtr<UPointLightComponent>> BrazierLights` (all `UPROPERTY(VisibleAnywhere)` / `UPROPERTY(Transient)` GC-rooted).
   - Quietly loads `/Game/Environment/AstralSanctum/SM_Field_{Walkway,Staircase}` and `SM_Arena_{Dais,RuneRing,Column,BrokenArch,Balustrade,Brazier,Monolith}` plus `M_Arena_{Stone,TrimGold,RuneEmissive}` using `FPackageName::DoesPackageExist` (falling back to `/Engine/BasicShapes/Cube` + `/Engine/BasicShapes/Cylinder` if not seeded yet so tests never warn in headless runs!).
   - `WalkwaysHISM` & `StaircasesHISM` enable `ECollisionEnabled::QueryAndPhysics` (`ECC_WorldStatic`) so Rhen walks smoothly across every terrace and staircase.
3. Create `Source/AscendantGame/Public/Field/FieldHeroCharacter.h` & `Private/Field/FieldHeroCharacter.cpp`:
   - Configures capsule (`42`, `90`), `CharacterMovement` (`MaxWalkSpeed = 420.0f`, `SprintSpeed = 660.0f`, `bOrientRotationToMovement = true`, `RotationRate = FRotator(0, 540, 0)`, `MaxStepHeight = 45.0f`, `SetWalkableFloorAngle(45.0f)`).
   - Creates `USpringArmComponent` (`TargetArmLength = 420.0f`, `SocketOffset = FVector(0, 0, 75)`, `bUsePawnControlRotation = true`, `bEnableCameraLag = true`, `CameraLagSpeed = 10.0f`) + `UCameraComponent`.
   - Quietly loads `DA_Hero_Rhen` → `DA_AnimSet_Humanoid` (`SKM_Humanoid` + `UBattleAnimInstance` + preloaded `Idle` & `RunForward` clips in `UPROPERTY(Transient)`) and `SM_Weapon_Broadblade` (attached to `WeaponSocket` / `hand_r` if present), keeping full zero-warning fallback if assets aren't present.
   - In `Tick`: crossfades `EBattleAnimCue::Idle` ↔ `EBattleAnimCue::RunForward` via `UBattleAnimInstance::SetPoseRequest(...)` based on horizontal ground speed (`> 35 cm/s`), animates the overhead `ThreatSigilComp` (`SM_Field_ThreatSigil` fallback `/Engine/BasicShapes/Cone`) color/bob/spin/pulse according to `ThreatVisualTier` (`Safe` hidden, `Low` Sapphire, `Rising` Amber, `Imminent` pulsing Crimson).
   - `SetBattleTransitionAlpha(float InAlpha)`: smoothly lerps `SpringArm->TargetArmLength` (`420 → 230`), `Camera->FieldOfView` (`90 → 72`), and relative roll (`0 → 8°`).
4. Create `Source/AscendantGame/Public/Field/FieldShrineActor.h/.cpp`:
   - Renders `SM_Arena_Brazier` + `SM_Arena_RuneRing` (scale `0.18f`) + sapphire `UPointLightComponent` (quiet asset lookup + basic-shape fallback).
   - `ExecuteInteract` calls `InController->HandleShrineInteract(this)`.
5. Create `Source/AscendantGame/Public/Field/FieldReliquaryActor.h/.cpp`:
   - Renders `SM_Field_Reliquary` (fallback cube) with a glowing top accent `UStaticMeshComponent` / dynamic material tint that dims when `bOpened == true`.
   - `ExecuteInteract` calls `InController->HandleReliquaryInteract(this)`.
6. Create `Source/AscendantGame/Public/Field/FieldGuardianActor.h/.cpp`:
   - Quietly loads `Spec.EnemyAssetPath` (`UCombatantDefinition` → `UCombatantAnimSet` + `UBattleAnimInstance`, weapon mesh, base tint, scale; greybox fallback if missing), plus a ground alert ring `UStaticMeshComponent` that shifts blue/gold → crimson when chasing.
   - `UpdateAlertAndPatrol(...)`: skips when `bDefeated || bPatrolPaused`; patrols between `PatrolStart` and `PatrolEnd` at `PatrolSpeed`; if `bUnlocked && bCanAggro && Dist2D <= SightRadius` (and within `900 cm` of patrol midpoint), chases toward `HeroLocation` and sets `OutTriggeredEngage = true` when `Dist2D <= EngageRadius`.
   - `GetInteractPrompt()` returns `Field_Prompt_Guardian` (formatted with `DisplayName`) when `bUnlocked`, or `Field_Prompt_GuardianLocked` when `!bUnlocked`; `ExecuteInteract` calls `InController->HandleGuardianInteract(this)`.

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.Field
```
Expected: Build succeeds with 0 warnings; `Ascendant.Game.Field.ThreatModel`, `Ascendant.Game.Field.Layout`, and `Ascendant.Game.Field.Actors` PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Field/ \
        Source/AscendantGame/Private/Field/ \
        Source/AscendantGame/Private/Tests/FieldActorsTests.cpp
git commit -m "feat(field): add SanctumStage HeroCharacter Shrine Reliquary and Guardian field actors"
```

---

### Task 4: `UFieldInputConfig`, `UFieldHUDWidget`, `AAscendantFieldGameMode`, `AFieldPlayerController` & Localization Keys

**Files:**
- Create: `Source/AscendantGame/Public/Input/FieldInputConfig.h`
- Create: `Source/AscendantGame/Private/Input/FieldInputConfig.cpp`
- Create: `Source/AscendantGame/Public/UI/FieldHUDWidget.h`
- Create: `Source/AscendantGame/Private/UI/FieldHUDWidget.cpp`
- Create: `Source/AscendantGame/Public/Game/AscendantFieldGameMode.h`
- Create: `Source/AscendantGame/Private/Game/AscendantFieldGameMode.cpp`
- Create: `Source/AscendantGame/Public/Game/FieldPlayerController.h`
- Create: `Source/AscendantGame/Private/Game/FieldPlayerController.cpp`
- Modify: `Source/AscendantGame/Private/UI/BattleText.cpp:115-160`
- Modify: `Content/Localization/StringTables/BattleUI.csv:75-105`
- Test: `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp`

**Interfaces:**
- Consumes: `FFieldThreatModel`, `FFieldSanctumLayout`, `AFieldSanctumStage`, `AFieldHeroCharacter`, `AFieldShrineActor`, `AFieldReliquaryActor`, `AFieldGuardianActor` (Tasks 1 & 3), `UAscendantCampaignSubsystem` (Task 2), `FBattleCampModel`, `UBattleCampWidget`, `FBattleOptionsModel`, `UBattleOptionsWidget`, `BattleText`.
- Produces:
  - `class UFieldInputConfig : public UObject` (`Create(UObject*, const UAscendantInputSettings&)`)
  - `class UFieldHUDWidget : public UUserWidget` (`RefreshZone(const FText&)`, `RefreshThreat(EFieldThreatTier, float)`, `RefreshPartyStrip(const UAscendantCampaignSubsystem&)`, `SetInteractPrompt(const FText&, bool bVisible)`, `ShowToast(const FText&, float DurationSeconds = 2.6f)`, `SetTransitionOverlay(const FLinearColor&, float Alpha)`, `ShowCamp(...)`, `ShowOptions(...)`, `CloseModal()`, `GetCampWidget()`, `GetOptionsWidget()`)
  - `class AAscendantFieldGameMode : public AGameModeBase` (`?NoField`, `GetStage()`, `GetShrine()`, `GetReliquaries()`, `GetGuardians()`, `GetLayout()`, `RefreshWorldActorsFromCampaign()`)
  - `class AFieldPlayerController : public APlayerController` (`HandleInteract()`, `OpenCampModal()`, `OpenOptionsModal()`, `HandleConfirm()`, `HandleBack()`, `OnNavigate(int32, int32)`, `SwitchCampTab(int32)`, `HandleShrineInteract(...)`, `HandleReliquaryInteract(...)`, `HandleGuardianInteract(...)`, `SetTravelToBattleOverride(TFunction<void()>)` for deterministic headless testing, `GetThreatModel()`, `GetHUDWidget()`, `IsBattleTransitionActive()`, `AdvanceFieldSimulationForTesting(float DeltaSeconds)`)
  - 21 new localization keys in BOTH `BattleText.cpp` and `BattleUI.csv`.

- [ ] **Step 1: Write the failing test `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp`**

Create `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp`:

```cpp
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Field/FieldGuardianActor.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/FieldReliquaryActor.h"
#include "Field/FieldSanctumLayout.h"
#include "Field/FieldShrineActor.h"
#include "Game/AscendantFieldGameMode.h"
#include "Game/FieldPlayerController.h"
#include "Misc/AutomationTest.h"
#include "UI/FieldHUDWidget.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedFieldLoopWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create(const TCHAR* InUrlOptions = TEXT("?NoField"))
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
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			Ctx.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			const FString UrlStr = FString::Printf(TEXT("/Engine/Maps/Entry?Game=/Script/AscendantGame.AscendantFieldGameMode%s"), InUrlOptions);
			FURL TravelURL(nullptr, *UrlStr, TRAVEL_Absolute);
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

		~FScopedFieldLoopWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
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

	UCampaignDefinition* MakeFieldLoopCampaign()
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 11);
		UBattleEncounterDefinition* Enc1 = MakeTransientEncounter(2, 1, 22);
		Enc1->Party = Enc0->Party;
		UBattleEncounterDefinition* Enc2 = MakeTransientEncounter(2, 1, 33);
		Enc2->Party = Enc0->Party;

		auto MakeItem = [](FName Id, const TCHAR* Name, EBattleConsumableEffect Eff, int32 Pot)
		{
			UBattleItemDefinition* Item = NewObject<UBattleItemDefinition>(GetTransientPackage());
			Item->ItemId = Id;
			Item->DisplayName = FText::FromString(Name);
			Item->Effect = Eff;
			Item->Potency = Pot;
			return Item;
		};

		UBattleItemDefinition* Tonic = MakeItem(TEXT("SunleafTonic"), TEXT("Sunleaf Tonic"), EBattleConsumableEffect::HealHP, 180);
		UBattleItemDefinition* Elixir = MakeItem(TEXT("StarwellElixir"), TEXT("Starwell Elixir"), EBattleConsumableEffect::HealHP, 420);
		UBattleItemDefinition* Draught = MakeItem(TEXT("CinderDraught"), TEXT("Cinder Draught"), EBattleConsumableEffect::RestoreSpirit, 50);
		UBattleItemDefinition* Balm = MakeItem(TEXT("DawnsparkBalm"), TEXT("Dawnspark Balm"), EBattleConsumableEffect::ReviveAlly, 50);

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddItem(Elixir);
		Campaign->AddItem(Draught);
		Campaign->AddItem(Balm);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, { Tonic }, { 1 });
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc1, {}, {});
		Campaign->AddEncounterEntry(TEXT("ShatteredDaisVanguard"), FText::FromString(TEXT("Shattered Dais Vanguard")), 4, Enc2, {}, {});
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FFieldWorldLoopSpec, "Ascendant.Game.Field.WorldLoop", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldWorldLoopSpec)

void FFieldWorldLoopSpec::Define()
{
	It(TEXT("runs Shrine rest Reliquary pickup Field Camp Save Load and 0x55s Guardian engage transition"), [this]()
	{
		FScopedFieldLoopWorld TestWorld;
		if (!TestTrue(TEXT("Created field loop world"), TestWorld.Create(TEXT(""))))
		{
			return;
		}

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			return;
		}
		Sub->SetSlotPrefixForTesting(TEXT("AscendantTest_FieldLoop_"));
		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}
		Sub->InitializeWithDefinition(MakeFieldLoopCampaign());

		AAscendantFieldGameMode* FieldGM = Cast<AAscendantFieldGameMode>(TestWorld.World->GetAuthGameMode());
		if (!TestNotNull(TEXT("AscendantFieldGameMode active"), FieldGM))
		{
			return;
		}
		FieldGM->RefreshWorldActorsFromCampaign();

		AFieldPlayerController* PC = TestWorld.World->SpawnActor<AFieldPlayerController>();
		AFieldHeroCharacter* Hero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineSpawnLocation(),
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("FieldPlayerController spawned"), PC) || !TestNotNull(TEXT("FieldHeroCharacter spawned"), Hero))
		{
			return;
		}
		PC->Possess(Hero);

		// 1. Injure Hero 0 then interact with Sanctum Rest Shrine
		const int32 MaxHP = Sub->GetState().Party[0].CurrentHP;
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 50;
		PC->HandleShrineInteract(FieldGM->GetShrine());
		TestEqual(TEXT("Shrine restored full HP"), Sub->GetState().Party[0].CurrentHP, MaxHP);
		TestNearlyEqual(TEXT("Shrine reset Threat to zero"), PC->GetThreatModel().GetThreatMeter(), 0.0f);

		// 2. Open Reliquary 0 -> grants 2x SunleafTonic
		TestTrue(TEXT("Has 3 reliquaries"), FieldGM->GetReliquaries().Num() == 3);
		PC->HandleReliquaryInteract(FieldGM->GetReliquaries()[0]);
		TestTrue(TEXT("Reliquary 0 marked opened in campaign"), Sub->HasOpenedReliquary(TEXT("Reliquary_Forecourt")));
		TestTrue(TEXT("Reliquary 0 actor marked opened"), FieldGM->GetReliquaries()[0]->IsOpened());
		TestEqual(TEXT("Pouch gained 2 Tonics to 4"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory), 4);

		// 3. Locked Guardian 1 cannot be engaged before OuterSteps is cleared
		TestTrue(TEXT("Has 3 guardians"), FieldGM->GetGuardians().Num() == 3);
		bool bTraveledToBattle = false;
		PC->SetTravelToBattleOverride([&bTraveledToBattle]() { bTraveledToBattle = true; });
		PC->HandleGuardianInteract(FieldGM->GetGuardians()[1]);
		TestFalse(TEXT("Locked Guardian 1 does not start battle transition"), PC->IsBattleTransitionActive());

		// 4. Engaging unlocked Guardian 0 runs 0.55s transition and calls BeginFieldEncounter + travel
		Hero->SetActorLocation(FVector(4950.0, 0.0, 240.0));
		PC->HandleGuardianInteract(FieldGM->GetGuardians()[0]);
		TestTrue(TEXT("Battle transition started"), PC->IsBattleTransitionActive());
		TestTrue(TEXT("Hero movement frozen during transition"), Hero->IsMovementFrozen());
		for (int32 Step = 0; Step < 25 && !bTraveledToBattle; ++Step)
		{
			PC->AdvanceFieldSimulationForTesting(0.033f);
		}
		TestTrue(TEXT("Battle travel callback fired after 0.55s"), bTraveledToBattle);
		TestTrue(TEXT("CampaignSubsystem recorded active field encounter"), Sub->HasActiveFieldEncounter());
		TestEqual(TEXT("Active encounter index is 0"), Sub->GetState().ActiveEncounterIndex, 0);

		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL because `AscendantFieldGameMode.h`, `FieldPlayerController.h`, and `FieldHUDWidget.h` do not exist yet.

- [ ] **Step 3: Implement Localization Keys, `UFieldInputConfig`, `UFieldHUDWidget`, `AAscendantFieldGameMode`, and `AFieldPlayerController`**

1. Add all 21 new Slice 3B keys to BOTH `Source/AscendantGame/Private/UI/BattleText.cpp` AND `Content/Localization/StringTables/BattleUI.csv`:
   - `Field_Zone_Forecourt` = `"Sanctuary Forecourt"`
   - `Field_Zone_OuterSteps` = `"Outer Steps"`
   - `Field_Zone_Colonnade` = `"Shattered Colonnade"`
   - `Field_Zone_InnerDais` = `"Inner Sanctum Dais"`
   - `Field_ControlsHint` = `"WASD Move  •  Shift Sprint  •  E Interact  •  Tab Camp  •  Esc Options"`
   - `Field_Threat_Safe` = `"SAFE"`
   - `Field_Threat_Low` = `"LOW"`
   - `Field_Threat_Rising` = `"RISING"`
   - `Field_Threat_Imminent` = `"IMMINENT"`
   - `Field_Prompt_Shrine` = `"[E] Rest at Sanctum Shrine"`
   - `Field_Prompt_Reliquary` = `"[E] Open Supply Reliquary"`
   - `Field_Prompt_Guardian` = `"[E] Engage {0}"`
   - `Field_Prompt_GuardianLocked` = `"Defeat the preceding guardian first"`
   - `Field_Toast_ShrineRested` = `"Sanctum Shrine restored full HP."`
   - `Field_Toast_ReliquaryOpened` = `"Found {0}"`
   - `Field_Toast_PouchFull` = `"Pouch full — need {0} free slots."`
   - `Field_Toast_EncounterEngage` = `"Encounter Engaged!"`
   - `Field_Toast_GuardianLocked` = `"Defeat the preceding guardian to challenge this warden."`
   - `Victory_ReturnField` = `"Return to Sanctum"`
   - `Defeat_ReturnShrine` = `"Return to Shrine"`
   - `Options_RetreatField` = `"Retreat to Sanctum"`
2. Create `Source/AscendantGame/Public/Input/FieldInputConfig.h` & `Private/Input/FieldInputConfig.cpp`:
   - `Move` (`Axis2D`: `WASD` + Arrows with `SwizzleAxis` / `Negate` modifiers + `Gamepad_Left2D`), `Look` (`Axis2D`: `Mouse2D` + `Gamepad_Right2D`), `Sprint` (`Boolean` hold: `LeftShift` + `Gamepad_LeftShoulder`), `Interact` (`E` / `Enter` / `Gamepad_FaceButton_Bottom`), `OpenCamp` (`Tab` / `M` / `Gamepad_FaceButton_Top`), `OpenOptions` (`Escape` / `Gamepad_Special_Right`), plus modal `Confirm`, `Cancel`, `NavigateUp/Down/Left/Right` mirroring `UBattleInputConfig`.
3. Create `Source/AscendantGame/Public/UI/FieldHUDWidget.h` & `Private/UI/FieldHUDWidget.cpp`:
   - 100% C++ UMG (`UPROPERTY(Transient) TObjectPtr<...>` on all child widgets): Zone Banner + Controls Hint (top-left), Threat Sigil Badge + fill bar (top-center), 3-Hero Party Status Strip (top-right), Contextual Interact Prompt + Toast Banner (bottom-center), Modal Layer hosting `UBattleCampWidget` & `UBattleOptionsWidget`, and Full-Screen `HitTestInvisible` Transition Overlay (`UBorder`).
4. Create `Source/AscendantGame/Public/Game/AscendantFieldGameMode.h` & `Private/Game/AscendantFieldGameMode.cpp`:
   - Sets `DefaultPawnClass = AFieldHeroCharacter::StaticClass()`, `PlayerControllerClass = AFieldPlayerController::StaticClass()`.
   - In `StartPlay()`: unless `?NoField`, builds `Layout = FFieldSanctumLayout::BuildSanctumApproach()`, spawns `AFieldSanctumStage`, `AFieldShrineActor`, 3 `AFieldReliquaryActor`s, and 3 `AFieldGuardianActor`s, then positions the player pawn via `Sub->ConsumePendingFieldReturn(...)` (or saved v2 `FieldState` transform, or `GetShrineSpawnLocation()`) and passes any post-battle `GraceSeconds` into `AFieldPlayerController`.
   - `RefreshWorldActorsFromCampaign()` updates every reliquary's `SetOpenedState(...)` and every guardian's `SetDefeatedState(...)` + `SetUnlockedState(...)` live (called on startup and after `LoadSlot`/`StartNewCampaign`).
5. Create `Source/AscendantGame/Public/Game/FieldPlayerController.h` & `Private/Game/FieldPlayerController.cpp`:
   - Binds `UFieldInputConfig` Enhanced Input actions + Camp tab keys (`Q`/`E`/`Gamepad_LeftShoulder`/`Gamepad_RightShoulder` with `.bConsumeInput = false`).
   - `PlayerTick`: updates toast timer, arrival fade-in (`0.35 s`), or active `0.55 s` battle-engage transition (driving `Hero->SetBattleTransitionAlpha`, golden-white overlay, and executing `Sub->BeginFieldEncounter(...)` + `TravelToBattleLevel()` at `t >= 0.55 s`).
   - When `ActiveModal == None && !bBattleTransitionActive`: computes horizontal movement delta (`FVector::Dist2D(PrevHeroLoc, HeroLoc)`), looks up active zone via `FFieldSanctumLayout::FindZoneAtLocation`, advances `ThreatModel`, updates Hero 3D Threat Sigil + Field HUD badge, ticks guardians' `UpdateAlertAndPatrol(...)`, finds nearest interactable within `260 cm` to update `[E]` prompt, and starts the battle-engage transition if a guardian engages or Threat hits `1.0`.
   - Full Field Camp (`Tab`) & Options (`Esc`) modal routing reusing `FBattleCampModel`/`UBattleCampWidget` and `FBattleOptionsModel`/`UBattleOptionsWidget` (`bCanRetreatToCamp = false`):
     - `SaveSlot`: calls `Sub->UpdateFieldTransformAndThreat(HeroLoc, HeroYaw, ThreatModel.GetThreatMeter())` before `Sub->SaveToSlot(SlotIdx)`.
     - `LoadSlot` / `StartNewCampaign`: teleports Hero to loaded `FieldState` location (or Shrine), calls `FieldGM->RefreshWorldActorsFromCampaign()`, resets `ThreatModel` with `1.0 s` grace, and refreshes Field HUD.
     - `LaunchEncounter`: closes Camp and triggers the `0.55 s` battle-engage transition for that encounter index.

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.Text
scripts/test.sh Ascendant.Game.Field
scripts/test.sh
```
Expected: Build succeeds with 0 warnings; `Ascendant.Game.Text`, `Ascendant.Game.Field.*`, and all existing `Ascendant.*` specs PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Input/FieldInputConfig.h \
        Source/AscendantGame/Private/Input/FieldInputConfig.cpp \
        Source/AscendantGame/Public/UI/FieldHUDWidget.h \
        Source/AscendantGame/Private/UI/FieldHUDWidget.cpp \
        Source/AscendantGame/Public/Game/AscendantFieldGameMode.h \
        Source/AscendantGame/Private/Game/AscendantFieldGameMode.cpp \
        Source/AscendantGame/Public/Game/FieldPlayerController.h \
        Source/AscendantGame/Private/Game/FieldPlayerController.cpp \
        Source/AscendantGame/Private/UI/BattleText.cpp \
        Content/Localization/StringTables/BattleUI.csv \
        Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp
git commit -m "feat(field): add FieldGameMode FieldPlayerController FieldHUDWidget FieldInputConfig and localization"
```


---

### Task 5: Seamless Battle → Field Return Wiring (`ABattleDirector`, `UBattleResultsWidget`, `UBattleOptionsWidget`, `UBattleHUDWidget`, `ABattlePlayerController`)

**Files:**
- Modify: `Source/AscendantGame/Private/Battle/BattleDirector.cpp:850-876`
- Modify: `Source/AscendantGame/Public/UI/BattleResultsWidget.h:20-36`
- Modify: `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp:315-445`
- Modify: `Source/AscendantGame/Public/UI/BattleOptionsWidget.h:35-42`
- Modify: `Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp:135-195`
- Modify: `Source/AscendantGame/Public/UI/BattleHUDWidget.h:48-65, 145-162`
- Modify: `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp:225-285, 580-690`
- Modify: `Source/AscendantGame/Public/Game/BattlePlayerController.h:35-52, 110-120`
- Modify: `Source/AscendantGame/Private/Game/BattlePlayerController.cpp:545-815, 995-1108`
- Modify: `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp` (append `Ascendant.Game.Field.BattleReturn`)

**Interfaces:**
- Consumes: `UAscendantCampaignSubsystem::HasActiveFieldEncounter()`, `CompleteFieldBattleVictory()`, `CompleteFieldBattleDefeatOrRetreat(bool)`, `RequestReturnToField()` (Task 2), `Victory_ReturnField`, `Defeat_ReturnShrine`, `Options_RetreatField` localization keys (Task 4).
- Produces:
  - `UBattleResultsWidget::ShowCampaignVictory(..., bool bInReturnToField = false)` & `ShowCampaignDefeat(..., bool bInReturnToField = false)` (100% backward compatible default `false`)
  - `UBattleOptionsWidget::ShowModel(const FBattleOptionsModel&, bool bInFieldEncounter = false)` (100% backward compatible default `false`)
  - `UBattleHUDWidget::StartArrivalFadeIn(float DurationSeconds = 0.35f)` & `SetTransitionOverlay(const FLinearColor&, float Alpha)`
  - `ABattlePlayerController::SetTravelToFieldOverride(TFunction<void()>)` (default calls `UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/L_SanctumApproach"))`)

- [ ] **Step 1: Append failing `Ascendant.Game.Field.BattleReturn` spec to `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp`**

Append to `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp`:

```cpp
BEGIN_DEFINE_SPEC(FFieldBattleReturnSpec, "Ascendant.Game.Field.BattleReturn", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldBattleReturnSpec)

void FFieldBattleReturnSpec::Define()
{
	It(TEXT("routes field-originated Victory Defeat and Retreat to Sanctum without affecting direct battle launches"), [this]()
	{
		if (!GEngine)
		{
			return;
		}
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("GI"), GI) || !TestNotNull(TEXT("World"), World))
		{
			return;
		}
		World->bShouldSimulatePhysics = false;
		FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
		Ctx.OwningGameInstance = GI;
		World->SetGameInstance(GI);
		Ctx.SetCurrentWorld(World);
		GI->Init();

		const uint64 SavedFrame = GFrameCounter;
		FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
		World->SetGameMode(TravelURL);
		World->InitializeActorsForPlay(TravelURL);
		World->BeginPlay();

		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		UCampaignDefinition* Campaign = MakeFieldLoopCampaign();
		Campaign->Encounters[0].Encounter->Enemies[0]->MaxHP = 40;
		Campaign->Encounters[0].Encounter->Enemies[0]->XPReward = 200;
		Sub->InitializeWithDefinition(Campaign);

		const FVector PreBattleLoc(5050.0, 40.0, 240.0);
		TestTrue(TEXT("BeginFieldEncounter set active"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, PreBattleLoc, 30.0f));

		ABattleDirector* Director = World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Campaign->Encounters[0].Encounter;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("Battle started"), Director->StartBattle());
		Director->ApplyAccessibility(0.0f, false, true);

		ABattlePlayerController* BattlePC = World->SpawnActor<ABattlePlayerController>();
		bool bReturnedToField = false;
		BattlePC->SetTravelToFieldOverride([&bReturnedToField]() { bReturnedToField = true; });

		for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++S)
		{
			FakeNow += 0.033;
			World->Tick(LEVELTICK_All, 0.033f);
			++GFrameCounter;
		}

		// 1. Test Options -> Retreat to Sanctum leaves pre-battle state intact and returns to Shrine
		BattlePC->OnOptions();
		for (int32 Step = 0; Step < 8; ++Step)
		{
			BattlePC->OnNavigate(0, 1);
		}
		TestEqual(TEXT("Selected RetreatToCamp/Sanctum row"), BattlePC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::RetreatToCamp);
		BattlePC->HandleConfirm();
		TestTrue(TEXT("Retreat to Sanctum triggered field travel"), bReturnedToField);
		TestFalse(TEXT("Retreat did not mark Guardian_OuterSteps defeated"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));

		FVector SpawnLoc = FVector::ZeroVector;
		float SpawnYaw = 0.0f;
		float GraceSec = 0.0f;
		TestTrue(TEXT("Retreat queued field return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Retreat returns to Shrine X"), SpawnLoc.X, FFieldSanctumLayout::GetShrineSpawnLocation().X, 0.1);

		// 2. Now win a field-originated encounter and confirm button 0 ("Return to Sanctum")
		bReturnedToField = false;
		TestTrue(TEXT("BeginFieldEncounter 2"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, PreBattleLoc, 30.0f));
		Director->RestartBattle();
		Director->ApplyAccessibility(0.0f, false, true);
		for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++S)
		{
			FakeNow += 0.033;
			World->Tick(LEVELTICK_All, 0.033f);
			++GFrameCounter;
		}
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
		for (int32 S = 0; S < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++S)
		{
			FakeNow += 0.10;
			World->Tick(LEVELTICK_All, 0.033f);
			++GFrameCounter;
		}
		TestEqual(TEXT("Reached Victory"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		TestTrue(TEXT("Victory marked Guardian_OuterSteps defeated"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));

		// Confirm Return to Sanctum (button 0)
		BattlePC->HandleConfirm();
		TestTrue(TEXT("Victory Return to Sanctum fired travel callback"), bReturnedToField);
		TestTrue(TEXT("Victory queued field return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Victory returns to exact PreBattleLoc X"), SpawnLoc.X, PreBattleLoc.X, 0.1);
		TestNearlyEqual(TEXT("Victory returns to exact PreBattleYaw"), SpawnYaw, 30.0f, 0.1f);

		World->BeginTearingDown();
		World->EndPlay(EEndPlayReason::Quit);
		GFrameCounter = SavedFrame;
		GI->Shutdown();
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	});
}
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL because `ABattlePlayerController::SetTravelToFieldOverride` does not exist yet.

- [ ] **Step 3: Implement Battle → Field return hooks across `BattleDirector`, `BattleResultsWidget`, `BattleOptionsWidget`, `BattleHUDWidget`, and `BattlePlayerController`**

1. **`Source/AscendantGame/Private/Battle/BattleDirector.cpp`:**
   - In `HandleFlowEvent` `EBattleEventType::Victory` (right after `CampaignSub->RecordBattleVictory(...)`): if `CampaignSub->HasActiveFieldEncounter()`, call `CampaignSub->CompleteFieldBattleVictory();`.
   - In `HandleFlowEvent` `EBattleEventType::Defeat`: if `bUseCampaignState`, if `UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem()` and `CampaignSub->HasActiveFieldEncounter()`, call `CampaignSub->CompleteFieldBattleDefeatOrRetreat(true);`.
2. **`Source/AscendantGame/Public/UI/BattleResultsWidget.h` & `.cpp`:**
   - Add trailing `bool bInReturnToField = false` parameter to `ShowCampaignVictory` and `ShowCampaignDefeat`.
   - On `ShowCampaignVictory(..., bInReturnToField == true)`: button 0 = `Victory_ReturnField` (`"Return to Sanctum"`, enabled & visible), button 1 = `Victory_CampParty` (`"Camp & Party"`, enabled & visible), button 2 hidden/disabled.
   - On `ShowCampaignDefeat(..., bInReturnToField == true)`: button 0 = `Defeat_ReturnShrine` (`"Return to Shrine"`, enabled & visible), button 1 = `Defeat_CampParty` (`"Camp & Party"`, enabled & visible), button 2 hidden/disabled.
3. **`Source/AscendantGame/Public/UI/BattleOptionsWidget.h` & `.cpp`:**
   - Add trailing `bool bInFieldEncounter = false` parameter to `ShowModel`; when `bInFieldEncounter` is `true`, set row `8` (`RetreatToCamp`) label text to `BattleText::Get(TEXT("Options_RetreatField"))` instead of `Options_RetreatToCamp`.
4. **`Source/AscendantGame/Public/UI/BattleHUDWidget.h` & `.cpp`:**
   - Forward `bool bInReturnToField = false` in `ShowCampaignResults(...)` and `bool bInFieldEncounter = false` in `ShowOptions(...)`.
   - Add `UPROPERTY(Transient) TObjectPtr<UBorder> TransitionOverlay;` (`HitTestInvisible`, rendered topmost on root overlay) + `StartArrivalFadeIn(float DurationSeconds = 0.35f)` (animates golden-white `1.0 → 0.0` in `NativeTick`).
5. **`Source/AscendantGame/Public/Game/BattlePlayerController.h` & `.cpp`:**
   - Add `void SetTravelToFieldOverride(TFunction<void()> InOverride);` and private helper `TravelToFieldLevel()` (calls `TravelToFieldOverride()` if set, else `UGameplayStatics::OpenLevel(GetWorld(), TEXT("/Game/Maps/L_SanctumApproach"))`).
   - In `BeginPlay()` / `EnsureHUD()`: if `CampaignSub && CampaignSub->HasActiveFieldEncounter()`, call `HUDWidget->StartArrivalFadeIn(0.35f)`.
   - In `OpenOptionsModal()`: pass `CampaignSub && CampaignSub->HasActiveFieldEncounter()` to `HUDWidget->ShowOptions(OptionsModel, bIsFieldEncounter)`.
   - In `HandleConfirm()` when `OptionsModel.Confirm() == EBattleOptionsAction::RetreatToCamp`:
     - If `CampaignSub && CampaignSub->HasActiveFieldEncounter()`: apply options settings, call `CampaignSub->CompleteFieldBattleDefeatOrRetreat(false); CampaignSub->RequestReturnToField();`, close modal, and call `TravelToFieldLevel();` (leaving pre-battle inventory/state untouched and returning safely to Shrine!).
     - Else: keep Slice 3A `OpenCampModal()` behavior unchanged.
   - In `ShowResultsForCurrentBattle()` and `HandleConfirm()` (`ActiveModal == EActiveModal::Results`):
     - When `CampaignSub && CampaignSub->HasActiveFieldEncounter()`: pass `bInReturnToField = true` to `ShowCampaignResults(...)` (and on Victory set `SelectedResultsButton = 0` so `Return to Sanctum` is focused first). Confirming button `0` on Victory or Defeat calls `CampaignSub->RequestReturnToField()` and `TravelToFieldLevel()`.
     - Note: if the player opens Camp from field-battle Results and runs `LoadSlot`/`StartNewCampaign`, `CloseCampModal()` should still respect the loaded save cleanly (returning to field at the loaded save's spot via `RequestReturnToField()` + `TravelToFieldLevel()` when `HasActiveFieldEncounter()` was true!).

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.Field
scripts/test.sh Ascendant.Game.Battle
scripts/test.sh
scripts/test.sh ArenaE2E
```
Expected: Build succeeds with 0 warnings; all `Ascendant.*` specs and `ArenaE2E` PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Private/Battle/BattleDirector.cpp \
        Source/AscendantGame/Public/UI/BattleResultsWidget.h \
        Source/AscendantGame/Private/UI/BattleResultsWidget.cpp \
        Source/AscendantGame/Public/UI/BattleOptionsWidget.h \
        Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp \
        Source/AscendantGame/Public/UI/BattleHUDWidget.h \
        Source/AscendantGame/Private/UI/BattleHUDWidget.cpp \
        Source/AscendantGame/Public/Game/BattlePlayerController.h \
        Source/AscendantGame/Private/Game/BattlePlayerController.cpp \
        Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp
git commit -m "feat(field): wire seamless battle return to Sanctum Approach on Victory Defeat and Retreat"
```

---

### Task 6: Python Field Prop Synthesis (`SM_Field_*`), `L_SanctumApproach.umap` & `L_BattleArena.umap` Seeding, `DefaultEngine.ini`, Content Tests & Docs

**Files:**
- Create: `Content/Python/synth_field_props.py`
- Create: `Content/Python/test_synth_field_props.py`
- Modify: `Content/Python/seed_battle_content.py:760-845, 1180-1230`
- Modify: `Config/DefaultEngine.ini:12-16`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp:515-560`
- Modify: `README.md:1-190`
- Modify: `docs/playtest/battle-prototype-checklist.md:75-95`

**Interfaces:**
- Consumes: `synth_battle_arena.ArchMeshBuilder`, `synth_battle_arena.export_arch_glb`, `seed_battle_content.import_arena_mesh`, `unreal.AscendantFieldGameMode`, `unreal.AscendantBattleGameMode`.
- Produces:
  - `Content/Python/synth_field_props.py` (`FIELD_MESH_KEYS`, `generate_all(output_dir)`) + `Content/Python/test_synth_field_props.py`
  - `/Game/Environment/AstralSanctum/SM_Field_{Walkway,Staircase,Reliquary,ThreatSigil}` (Nanite-enabled; `CTF_USE_COMPLEX_AS_SIMPLE` collision on `Walkway` & `Staircase`)
  - `/Game/Maps/L_SanctumApproach` (`WorldSettings->DefaultGameMode = AscendantFieldGameMode`)
  - `/Game/Maps/L_BattleArena` (`WorldSettings->DefaultGameMode = AscendantBattleGameMode`)
  - `Config/DefaultEngine.ini` (`GameDefaultMap` & `EditorStartupMap` = `/Game/Maps/L_SanctumApproach.L_SanctumApproach`, `GlobalDefaultGameMode` preserved as `AscendantBattleGameMode`)
  - Slice 3B content validation test + updated `README.md` and `docs/playtest/battle-prototype-checklist.md` §15.

- [ ] **Step 1: Write failing Python test `Content/Python/test_synth_field_props.py` and failing UE content test in `BattleContentTests.cpp`**

Create `Content/Python/test_synth_field_props.py`:

```python
import math
import os
import struct
import json
import tempfile
import unittest

from Content.Python import synth_field_props


def _read_glb_primitives(glb_path: str):
    with open(glb_path, "rb") as f:
        magic, version, total_len = struct.unpack("<4sII", f.read(12))
        assert magic == b"glTF" and version == 2
        json_len, json_type = struct.unpack("<II", f.read(8))
        gltf = json.loads(f.read(json_len).decode("utf-8"))
        bin_len, bin_type = struct.unpack("<II", f.read(8))
        blob = f.read(bin_len)
    return gltf, blob


def _extract_vec3(gltf, blob, acc_idx):
    acc = gltf["accessors"][acc_idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    out = []
    for i in range(acc["count"]):
        out.append(struct.unpack_from("<fff", blob, offset + i * 12))
    return out


def _extract_indices(gltf, blob, acc_idx):
    acc = gltf["accessors"][acc_idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    fmt = "<I" if acc["componentType"] == 5125 else "<H"
    stride = 4 if acc["componentType"] == 5125 else 2
    return [struct.unpack_from(fmt, blob, offset + i * stride)[0] for i in range(acc["count"])]


class SynthFieldPropsTests(unittest.TestCase):
    def test_generates_four_valid_deterministic_outward_ccw_field_glbs(self) -> None:
        with tempfile.TemporaryDirectory() as d1, tempfile.TemporaryDirectory() as d2:
            paths1 = synth_field_props.generate_all(d1)
            paths2 = synth_field_props.generate_all(d2)

            self.assertEqual(set(paths1.keys()), set(synth_field_props.FIELD_MESH_KEYS))
            for key in synth_field_props.FIELD_MESH_KEYS:
                with open(paths1[key], "rb") as f1, open(paths2[key], "rb") as f2:
                    b1, b2 = f1.read(), f2.read()
                self.assertEqual(b1, b2, f"{key} must be deterministic byte-for-byte")

                gltf, blob = _read_glb_primitives(paths1[key])
                total_tris = 0
                min_y = 1e9
                max_y = -1e9
                for prim in gltf["meshes"][0]["primitives"]:
                    pos = _extract_vec3(gltf, blob, prim["attributes"]["POSITION"])
                    nrm = _extract_vec3(gltf, blob, prim["attributes"]["NORMAL"])
                    idx = _extract_indices(gltf, blob, prim["indices"])
                    self.assertGreater(len(idx), 0)
                    for p in pos:
                        min_y = min(min_y, p[1])
                        max_y = max(max_y, p[1])
                    for t in range(0, len(idx), 3):
                        p0, p1, p2 = pos[idx[t]], pos[idx[t + 1]], pos[idx[t + 2]]
                        e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                        e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                        cx = e1[1] * e2[2] - e1[2] * e2[1]
                        cy = e1[2] * e2[0] - e1[0] * e2[2]
                        cz = e1[0] * e2[1] - e1[1] * e2[0]
                        mag = math.sqrt(cx * cx + cy * cy + cz * cz)
                        self.assertGreater(mag, 1e-8, f"Degenerate triangle in {key}")
                        gn = (cx / mag, cy / mag, cz / mag)
                        for v_idx in (idx[t], idx[t + 1], idx[t + 2]):
                            vn = nrm[v_idx]
                            dot = gn[0] * vn[0] + gn[1] * vn[1] + gn[2] * vn[2]
                            self.assertGreater(dot, 0.999, f"Normal mismatch in {key}: dot={dot}")
                        total_tris += 1
                self.assertGreaterEqual(total_tris, 8)
                if key == "SM_Field_Walkway":
                    self.assertAlmostEqual(max_y, 0.0, places=3)
                elif key in ("SM_Field_Staircase", "SM_Field_Reliquary"):
                    self.assertAlmostEqual(min_y, 0.0, places=3)


if __name__ == "__main__":
    unittest.main()
```

Add a new `It(...)` inside `FBattleContentSpec::Define()` in `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` (ZERO dots `.` in the `It` leaf string!):

```cpp
	It(TEXT("loads L_SanctumApproach map L_BattleArena map and all four Nanite SM_Field meshes"), [this]()
	{
		TestTrue(TEXT("L_SanctumApproach package exists"), FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_SanctumApproach")));
		TestTrue(TEXT("L_BattleArena package exists"), FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_BattleArena")));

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
			}
		}
	});
```

- [ ] **Step 2: Run Python test and UE content test to verify RED**

Run:
```bash
python3 -B -m unittest Content/Python/test_synth_field_props.py -v
scripts/build.sh && scripts/test.sh Ascendant.Game.Content
```
Expected: Python test FAILS (`cannot import name 'synth_field_props'`); `Ascendant.Game.Content` FAILS (`L_SanctumApproach` and `SM_Field_*` not yet seeded).

- [ ] **Step 3: Implement `synth_field_props.py`, extend `seed_battle_content.py`, update `Config/DefaultEngine.ini`, and update docs**

1. Create `Content/Python/synth_field_props.py`:
   - Imports `ArchMeshBuilder` and `export_arch_glb` from `synth_battle_arena` (zero duplicated GLB/normal logic!).
   - Defines `FIELD_MESH_KEYS = ("SM_Field_Walkway", "SM_Field_Staircase", "SM_Field_Reliquary", "SM_Field_ThreatSigil")`.
   - `build_walkway()`: `1200 × 1200 × 80 cm` beveled stone causeway slab (`Z = -80..0`, top walkable face at exact `Z = 0`) + subtle inlaid recessed gold-rune side ribs (`M_Arena_Stone`, `M_Arena_TrimGold`).
   - `build_staircase()`: `960 × 1200 × 240 cm` (`X = 0..960`, `Y = -600..+600`, `Z = 0..240`) 12-step ceremonial staircase with flanking stone curb stringers and clean sloped underside (`M_Arena_Stone`, `M_Arena_TrimGold`).
   - `build_reliquary()`: `110 × 75 × 85 cm` (`Z = 0..85`) faceted stone plinth (`M_Arena_Stone`), gilded corner bands (`M_Arena_TrimGold`), and inlaid top rune gem (`M_Arena_RuneEmissive`).
   - `build_threat_sigil()`: `28 × 28 × 44 cm` centered octahedral diamond crystal (`Z = -22..+22`, `M_Arena_RuneEmissive`).
   - `generate_all(output_dir)` exports all 4 GLBs deterministically.
2. Extend `Content/Python/seed_battle_content.py`:
   - Import `synth_field_props`.
   - Add `seed_field_props(arena_mats)`: generates GLBs into `Intermediate/FieldSeed`, imports all 4 Nanite meshes via `import_arena_mesh(...)`, and sets `CTF_USE_COMPLEX_AS_SIMPLE` collision on `SM_Field_Walkway` and `SM_Field_Staircase` before saving (`body_setup = mesh.get_editor_property("body_setup"); body_setup.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)`).
   - Update `seed_arena_map()`: sets `world.get_world_settings().set_editor_property("default_game_mode", unreal.AscendantBattleGameMode)` before saving `/Game/Maps/L_BattleArena`.
   - Add `seed_field_map()`: creates `/Game/Maps/L_SanctumApproach`, sets `world.get_world_settings().set_editor_property("default_game_mode", unreal.AscendantFieldGameMode)` before saving `/Game/Maps/L_SanctumApproach`.
   - Call `seed_field_props(...)` and `seed_field_map()` from `main()`.
3. Update `Config/DefaultEngine.ini`:
   - Keep `GlobalDefaultGameMode=/Script/AscendantGame.AscendantBattleGameMode`.
   - Set `GameDefaultMap=/Game/Maps/L_SanctumApproach.L_SanctumApproach` and `EditorStartupMap=/Game/Maps/L_SanctumApproach.L_SanctumApproach`.
4. Update `README.md` and `docs/playtest/battle-prototype-checklist.md` (§15: 3D Field Exploration `L_SanctumApproach`, Threat Sigil, Milestone Guardians, Supply Reliquaries, Sanctum Rest Shrine, Field ↔ Battle Transitions, SaveGame v2 + v1 Migration).

- [ ] **Step 4: Seed twice, clean untouched binary churn, run ALL Python & UE verification suites**

Run:
```bash
python3 -B -m unittest Content/Python/test_synth_field_props.py -v
python3 -B -m unittest Content/Python/test_synth_battle_arena.py -v
python3 -B -m unittest Content/Python/test_synth_battle_skeletal.py -v
scripts/build.sh
scripts/seed-content.sh
scripts/seed-content.sh
git checkout -- Content/Greybox Content/Audio Content/VFX Content/Weapons Content/Characters Content/Battle Content/Cinematics
# Also revert untouched SM_Arena_* / M_Arena_* timestamps under Content/Environment/AstralSanctum/
git checkout -- Content/Environment/AstralSanctum/M_Arena_* Content/Environment/AstralSanctum/SM_Arena_*
scripts/test.sh
scripts/test.sh ArenaE2E
git status --short
git lfs status
```
Expected:
- All 3 Python test suites PASS.
- Both `scripts/seed-content.sh` runs print `SEED OK` with 0 errors.
- `scripts/test.sh` runs all `Ascendant.*` specs with **0 failures** and **0 warnings**.
- `scripts/test.sh ArenaE2E` PASSES (`1/1`, **0 warnings**).
- Only the 4 new `SM_Field_*.uasset` files, `L_SanctumApproach.umap`, and updated `L_BattleArena.umap` appear under `Content/` (all tracked via Git LFS).

- [ ] **Step 5: Commit**

```bash
git add Content/Python/synth_field_props.py \
        Content/Python/test_synth_field_props.py \
        Content/Python/seed_battle_content.py \
        Config/DefaultEngine.ini \
        Source/AscendantGame/Private/Tests/BattleContentTests.cpp \
        README.md \
        docs/playtest/battle-prototype-checklist.md \
        Content/Environment/AstralSanctum/SM_Field_*.uasset \
        Content/Maps/L_SanctumApproach.umap \
        Content/Maps/L_BattleArena.umap
git commit -m "feat(content): synthesize SM_Field meshes seed L_SanctumApproach and enable field startup map"
```
