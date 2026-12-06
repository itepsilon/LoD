# Battle Core (Plan 1 of 2) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Scaffold the `Ascendant` UE 5.8 C++ project and build the complete, fully-tested, presentation-free battle rules module (`BattleCore`): turn timeline, damage, Chain Strikes, Spirit, mastery, Ascension + Ascended Strike, Defend, enemy AI, Counter Beats, victory/defeat.

**Architecture:** `BattleCore` is a UE Runtime module depending only on `Core`. A single façade class `FBattleSimulation` accepts commands (`Attack`, `Defend`, `Ascend`, `StrikePress`, `AdvanceTime`) and emits an ordered `FBattleEvent` stream. Small focused units (timeline, damage, judge, runs, mastery, enemy brain, validator) are tested in isolation, then integrated. Enemy turns resolve instantly inside the core; the future presentation layer (Plan 2) paces playback of the event stream.

**Tech Stack:** Unreal Engine 5.8.4 (Launcher build, `/Users/Shared/Epic Games/UE_5.8`), C++20, Xcode 27.2 / Apple clang 21, UE Automation Spec tests run headless via `UnrealEditor-Cmd -game`, Git + Git LFS.

## Global Constraints

- 100% original IP: no names, characters, story, art, audio, UI, or data from any existing game.
- Engine: UE 5.8.4 at `/Users/Shared/Epic Games/UE_5.8`; `EngineAssociation` `"5.8"`.
- `BattleCore` depends only on the `Core` module. No `UObject`, actors, rendering, or `Engine` includes.
- Every project module sets `bWarningsAsErrors = true`. `BattleCore` sets `bUseUnity = false`.
- Epic C++ Coding Standard: `F` prefix for structs/classes, `E` for enums, `b` prefix for bools, `In` prefix for constructor parameters that would shadow members (shadowing is a compile error).
- No hard-coded player-facing text in `BattleCore`; it emits IDs/enums/numbers only. (Validator messages are developer-facing diagnostics.)
- Deterministic: all randomness comes from one seeded `FRandomStream`.
- Tests: Automation Specs under `Source/BattleCore/Private/Tests/`, wrapped in `#if WITH_DEV_AUTOMATION_TESTS`, test path prefix `Ascendant.BattleCore.`, flags `BATTLECORE_TEST_FLAGS` (must include `ClientContext` — tests run in `-game` mode because editor-mode headless runs crash in UE 5.8.4).
- Rule constants (from spec): initiative threshold 100; Spirit max 100; Ascension lasts 3 hero turns with ATK/DEF ×1.5; Perfect quality ×1.25, Good ×1.0; Perfect Spirit ×1.5; Defend damage ×0.5 and heal 10% max HP; Timing Assist windows ×1.5; input latency offset within ±0.1 s; enemy basic ×1.0, strong ×1.6, buff ATK ×1.25 for 2 turns; damage variance [0.9, 1.1]; mastery levels at 10/25/50 completions, +10% each; turn preview length 8.
- Design decisions fixed by this plan (spec deviations, recorded in spec in Task 13): the Ascend command consumes the hero's turn and does not count toward the 3 Ascended turns; when several combatants are ready on the same tick, highest initiative acts first, then higher Speed, then party before enemies, then lower slot index; the core does not wait for presentation (no `PresentationFinished` command) — the director in Plan 2 paces events.

---

## File Structure

```
LoD/
  .gitignore, .gitattributes
  Ascendant.uproject
  scripts/ue-env.sh, scripts/build.sh, scripts/test.sh
  Source/
    Ascendant.Target.cs, AscendantEditor.Target.cs
    AscendantGame/
      AscendantGame.Build.cs
      Private/AscendantGameModule.cpp
    BattleCore/
      BattleCore.Build.cs
      Public/
        BattleTypes.h              # rule constants, enums, stats, definitions, setup/settings
        BattleSetupValidator.h     # setup validation
        BattleDamage.h             # damage formula + variance roll
        BattleTurnTimeline.h       # speed-based initiative timeline
        BattleBeatJudge.h          # timing settings + beat judgment
        BattleChainStrike.h        # FChainStrikeRun (one Chain Strike in progress)
        BattleMastery.h            # mastery levels + Spirit per beat
        BattleAscendedStrike.h     # FAscendedStrikeRun (dial mini-game in progress)
        BattleEnemyBrain.h         # enemy action/target/counter choices
        BattleEvents.h             # event stream types
        BattleSimulation.h         # façade: state, commands, turn flow
      Private/
        BattleCoreModule.cpp
        BattleSetupValidator.cpp, BattleDamage.cpp, BattleTurnTimeline.cpp, BattleBeatJudge.cpp,
        BattleChainStrike.cpp, BattleMastery.cpp, BattleAscendedStrike.cpp, BattleEnemyBrain.cpp,
        BattleSimulation.cpp
        Tests/
          BattleTestFlags.h, BattleTestFixtures.h, BattleSimTestHelpers.h
          BattleCoreSmokeTests.cpp, BattleSetupValidatorTests.cpp, BattleDamageTests.cpp,
          BattleTurnTimelineTests.cpp, BattleBeatJudgeTests.cpp, BattleChainStrikeTests.cpp,
          BattleMasteryTests.cpp, BattleAscendedStrikeTests.cpp, BattleEnemyBrainTests.cpp,
          BattleSimulationFlowTests.cpp, BattleSimulationChainTests.cpp,
          BattleSimulationAscensionTests.cpp, BattleScriptedBattleTests.cpp
```

**Standard commands** (from repo root `/Users/ganbold/projects/LoD`):
- Build: `scripts/build.sh` → last line `Result: Succeeded`
- Test: `scripts/test.sh <Filter>` → last line `PASS: all '<Filter>' tests passed`; exits non-zero on failure or if no test matched.

---

### Task 1: Project scaffold, toolchain scripts, smoke test

**Files:**
- Create: `.gitignore`, `.gitattributes`, `Ascendant.uproject`
- Create: `scripts/ue-env.sh`, `scripts/build.sh`, `scripts/test.sh`
- Create: `Source/Ascendant.Target.cs`, `Source/AscendantEditor.Target.cs`
- Create: `Source/AscendantGame/AscendantGame.Build.cs`, `Source/AscendantGame/Private/AscendantGameModule.cpp`
- Create: `Source/BattleCore/BattleCore.Build.cs`, `Source/BattleCore/Private/BattleCoreModule.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleTestFlags.h`, `Source/BattleCore/Private/Tests/BattleCoreSmokeTests.cpp`

**Interfaces:**
- Consumes: nothing.
- Produces: modules `AscendantGame` (primary game module) and `BattleCore` (export macro `BATTLECORE_API`); macro `BATTLECORE_TEST_FLAGS` in `Tests/BattleTestFlags.h`; scripts `scripts/build.sh`, `scripts/test.sh [Filter]`.

- [ ] **Step 1: Install Git LFS**

Run: `brew install git-lfs && git lfs install`
Expected: ends with `Git LFS initialized.`

- [ ] **Step 2: Create repo hygiene files**

`.gitignore`:
```gitignore
# Unreal generated
Binaries/
Intermediate/
Saved/
DerivedDataCache/
Build/LowLevelTests/
*.xcworkspace
*.xcodeproj
# IDE / OS
.vscode/
.idea/
.DS_Store
```

`.gitattributes`:
```gitattributes
*.uasset filter=lfs diff=lfs merge=lfs -text
*.umap filter=lfs diff=lfs merge=lfs -text
*.fbx filter=lfs diff=lfs merge=lfs -text
*.png filter=lfs diff=lfs merge=lfs -text
*.tga filter=lfs diff=lfs merge=lfs -text
*.exr filter=lfs diff=lfs merge=lfs -text
*.psd filter=lfs diff=lfs merge=lfs -text
*.wav filter=lfs diff=lfs merge=lfs -text
```

- [ ] **Step 3: Create the project descriptor and targets**

`Ascendant.uproject`:
```json
{
	"FileVersion": 3,
	"EngineAssociation": "5.8",
	"Category": "",
	"Description": "Ascendant - an original turn-based JRPG",
	"Modules": [
		{ "Name": "AscendantGame", "Type": "Runtime", "LoadingPhase": "Default" },
		{ "Name": "BattleCore", "Type": "Runtime", "LoadingPhase": "Default" }
	]
}
```

`Source/Ascendant.Target.cs`:
```csharp
using UnrealBuildTool;

public class AscendantTarget : TargetRules
{
	public AscendantTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "AscendantGame", "BattleCore" });
	}
}
```

`Source/AscendantEditor.Target.cs`:
```csharp
using UnrealBuildTool;

public class AscendantEditorTarget : TargetRules
{
	public AscendantEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "AscendantGame", "BattleCore" });
	}
}
```

- [ ] **Step 4: Create the two modules**

`Source/BattleCore/BattleCore.Build.cs`:
```csharp
using UnrealBuildTool;

public class BattleCore : ModuleRules
{
	public BattleCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bWarningsAsErrors = true;
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] { "Core" });
	}
}
```

`Source/BattleCore/Private/BattleCoreModule.cpp`:
```cpp
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, BattleCore);
```

`Source/AscendantGame/AscendantGame.Build.cs`:
```csharp
using UnrealBuildTool;

public class AscendantGame : ModuleRules
{
	public AscendantGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bWarningsAsErrors = true;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "BattleCore" });
	}
}
```

`Source/AscendantGame/Private/AscendantGameModule.cpp`:
```cpp
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, AscendantGame, "Ascendant");
```

- [ ] **Step 5: Create the toolchain scripts**

`scripts/ue-env.sh`:
```bash
# Shared paths for project scripts. Source this file; do not execute it.
UE_ROOT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
UPROJECT="$PROJECT_ROOT/Ascendant.uproject"
```

`scripts/build.sh`:
```bash
#!/usr/bin/env bash
# Builds the editor target (used by both the editor and headless test runs).
set -euo pipefail
source "$(dirname "$0")/ue-env.sh"
"$UE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" AscendantEditor Mac Development -project="$UPROJECT" -waitmutex
```

`scripts/test.sh`:
```bash
#!/usr/bin/env bash
# Runs automation tests headless in -game mode.
# Usage: scripts/test.sh [Filter]   (default filter: Ascendant)
set -euo pipefail
source "$(dirname "$0")/ue-env.sh"
FILTER="${1:-Ascendant}"
LOG="$PROJECT_ROOT/Saved/Logs/test-run.log"
mkdir -p "$(dirname "$LOG")"

set +e
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd" "$UPROJECT" -game \
	-ExecCmds="Automation RunTests $FILTER; Quit" \
	-unattended -nullrhi -nosplash -nosound -stdout -FullStdOutLogOutput > "$LOG" 2>&1
CODE=$?
set -e

grep -E "LogAutomationController: (Display|Error): Test Completed|LogAutomationController: Error" "$LOG" \
	| sed -E 's/^\[[^]]*\]\[[^]]*\]//' || true

if ! grep -qE "Found [1-9][0-9]* automation tests" "$LOG"; then
	echo "FAIL: no tests matched '$FILTER'. Full log: $LOG"
	exit 1
fi
if [[ $CODE -ne 0 ]] || ! grep -q "TEST COMPLETE. EXIT CODE: 0" "$LOG"; then
	echo "FAIL (exit $CODE). Full log: $LOG"
	exit 1
fi
echo "PASS: all '$FILTER' tests passed"
```

Run: `chmod +x scripts/build.sh scripts/test.sh`

- [ ] **Step 6: Build and verify the test runner fails when no tests exist**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore`
Expected: build `Result: Succeeded`; test prints `FAIL: no tests matched 'Ascendant.BattleCore'` and exits 1.

- [ ] **Step 7: Add the test flags header and smoke test**

`Source/BattleCore/Private/Tests/BattleTestFlags.h`:
```cpp
#pragma once

#include "Misc/AutomationTest.h"

// ClientContext is required: tests run headless via `UnrealEditor-Cmd -game`.
#define BATTLECORE_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
```

`Source/BattleCore/Private/Tests/BattleCoreSmokeTests.cpp`:
```cpp
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleCoreSmokeSpec, "Ascendant.BattleCore.Smoke", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCoreSmokeSpec)

void FBattleCoreSmokeSpec::Define()
{
	It(TEXT("runs inside the automation framework"), [this]()
	{
		TestTrue(TEXT("sanity"), true);
	});
}

#endif
```

- [ ] **Step 8: Build and run the smoke test**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore`
Expected: `PASS: all 'Ascendant.BattleCore' tests passed`

- [ ] **Step 9: Commit**

```bash
git add .gitignore .gitattributes Ascendant.uproject scripts Source
git commit -m "chore: scaffold Ascendant UE 5.8 project with BattleCore module and headless test runner"
```

---

### Task 2: Battle types, test fixtures, setup validator

**Files:**
- Create: `Source/BattleCore/Public/BattleTypes.h`
- Create: `Source/BattleCore/Public/BattleSetupValidator.h`, `Source/BattleCore/Private/BattleSetupValidator.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleTestFixtures.h`, `Source/BattleCore/Private/Tests/BattleSetupValidatorTests.cpp`

**Interfaces:**
- Consumes: `BATTLECORE_TEST_FLAGS`.
- Produces:
  - namespace `BattleRules` constants (see code).
  - `enum class EBattleSide : uint8 { Party, Enemy }`, `enum class EBeatResult : uint8 { Perfect, Good, Miss }`.
  - structs `FCombatantStats{MaxHP, Attack, Defense, Speed}`, `FBeatDefinition{TargetTime, PerfectWindow, GoodWindow, DamageMultiplier, SpiritGain}`, `FChainStrikeDefinition{Id, Beats}`, `FDialZone{Start, End}`, `FAscendedStrikeDefinition{SweepPeriod, Zones, MaxPresses, MoveMultiplier}`, `FEnemyBehavior{BasicWeight, StrongWeight, BuffWeight, CounterChance}`, `FCombatantSetup{Id, Side, Stats, ChainStrike, ChainStrikeCompletions, AscendedStrike, Behavior, XPReward}`, `FBattleSettings{Seed, InputLatencyOffset, bTimingAssist, bAutoStrike}`, `FBattleSetup{Combatants, Settings}`.
  - `static bool FBattleSetupValidator::Validate(const FBattleSetup& Setup, TArray<FString>& OutErrors)`.
  - Test fixtures in namespace `BattleTestFixtures`: `MakeThreeBeatChain()`, `MakeDial()`, `MakeHero(FName, int32 Speed = 10)`, `MakeEnemy(FName, int32 Speed = 5)`, `MakeOneVsOne(int32 Seed = 42)`, `AnyContains(const TArray<FString>&, const TCHAR*)`.

- [ ] **Step 1: Write the types header (needed by fixtures)**

`Source/BattleCore/Public/BattleTypes.h`:
```cpp
#pragma once

#include "CoreMinimal.h"

/** Tunable rule constants. Values come from the battle system design spec. */
namespace BattleRules
{
	inline constexpr int32 InitiativeThreshold = 100;
	inline constexpr int32 MaxSpirit = 100;
	inline constexpr int32 AscensionTurns = 3;
	inline constexpr float AscensionStatMultiplier = 1.5f;
	inline constexpr float PerfectQualityMultiplier = 1.25f;
	inline constexpr float GoodQualityMultiplier = 1.0f;
	inline constexpr float PerfectSpiritMultiplier = 1.5f;
	inline constexpr float DefendDamageMultiplier = 0.5f;
	inline constexpr float DefendHealFraction = 0.1f;
	inline constexpr double TimingAssistWindowMultiplier = 1.5;
	inline constexpr double MaxInputLatencyOffset = 0.1;
	inline constexpr double JudgeEpsilon = 1e-9;
	inline constexpr float EnemyBasicMultiplier = 1.0f;
	inline constexpr float EnemyStrongMultiplier = 1.6f;
	inline constexpr float EnemyBuffAttackMultiplier = 1.25f;
	inline constexpr int32 EnemyBuffTurns = 2;
	inline constexpr float MinDamageVariance = 0.9f;
	inline constexpr float MaxDamageVariance = 1.1f;
	inline constexpr int32 MasteryThresholds[] = { 10, 25, 50 };
	inline constexpr float MasteryBonusPerLevel = 0.1f;
	inline constexpr int32 TurnPreviewLength = 8;
}

enum class EBattleSide : uint8
{
	Party,
	Enemy
};

enum class EBeatResult : uint8
{
	Perfect,
	Good,
	Miss
};

struct FCombatantStats
{
	int32 MaxHP = 1;
	int32 Attack = 0;
	int32 Defense = 0;
	int32 Speed = 1;
};

/** One timed press inside a Chain Strike. Times are seconds since the Chain Strike began. */
struct FBeatDefinition
{
	double TargetTime = 0.0;
	double PerfectWindow = 0.05;
	double GoodWindow = 0.12;
	float DamageMultiplier = 1.0f;
	int32 SpiritGain = 0;
};

struct FChainStrikeDefinition
{
	FName Id;
	TArray<FBeatDefinition> Beats;
};

/** Highlighted arc on the Ascended Strike dial, as fractions of one revolution: 0 <= Start < End <= 1. */
struct FDialZone
{
	float Start = 0.0f;
	float End = 0.0f;
};

struct FAscendedStrikeDefinition
{
	double SweepPeriod = 1.2;
	TArray<FDialZone> Zones;
	int32 MaxPresses = 5;
	float MoveMultiplier = 0.8f;
};

struct FEnemyBehavior
{
	float BasicWeight = 1.0f;
	float StrongWeight = 0.0f;
	float BuffWeight = 0.0f;
	/** Chance (0..1) that a Chain Strike targeting this enemy contains a Counter Beat. */
	float CounterChance = 0.0f;
};

struct FCombatantSetup
{
	FName Id;
	EBattleSide Side = EBattleSide::Party;
	FCombatantStats Stats;

	// Party only
	FChainStrikeDefinition ChainStrike;
	int32 ChainStrikeCompletions = 0;
	FAscendedStrikeDefinition AscendedStrike;

	// Enemy only
	FEnemyBehavior Behavior;
	int32 XPReward = 0;
};

struct FBattleSettings
{
	int32 Seed = 0;
	/** Seconds subtracted from every press timestamp to compensate display/controller lag. */
	double InputLatencyOffset = 0.0;
	/** Accessibility: widens all timing windows and dial zones. */
	bool bTimingAssist = false;
	/** Accessibility: every beat is judged Good and every dial zone is hit automatically. */
	bool bAutoStrike = false;
};

struct FBattleSetup
{
	TArray<FCombatantSetup> Combatants;
	FBattleSettings Settings;
};
```

- [ ] **Step 2: Write the test fixtures**

`Source/BattleCore/Private/Tests/BattleTestFixtures.h`:
```cpp
#pragma once

#include "BattleTypes.h"

/** Shared builders for BattleCore tests. Beats at 0.5 s, 1.0 s, 1.5 s; dial zones centred at 0.25 and 0.75. */
namespace BattleTestFixtures
{
	inline FChainStrikeDefinition MakeThreeBeatChain()
	{
		FChainStrikeDefinition Chain;
		Chain.Id = FName(TEXT("TestChain"));
		for (int32 BeatIndex = 0; BeatIndex < 3; ++BeatIndex)
		{
			FBeatDefinition& Beat = Chain.Beats.AddDefaulted_GetRef();
			Beat.TargetTime = 0.5 + 0.5 * static_cast<double>(BeatIndex);
			Beat.PerfectWindow = 0.05;
			Beat.GoodWindow = 0.12;
			Beat.DamageMultiplier = 1.0f;
			Beat.SpiritGain = 10;
		}
		return Chain;
	}

	inline FAscendedStrikeDefinition MakeDial()
	{
		FAscendedStrikeDefinition Dial;
		Dial.SweepPeriod = 1.0;
		Dial.Zones = { FDialZone{ 0.2f, 0.3f }, FDialZone{ 0.7f, 0.8f } };
		Dial.MaxPresses = 5;
		Dial.MoveMultiplier = 0.8f;
		return Dial;
	}

	inline FCombatantSetup MakeHero(FName Id, int32 Speed = 10)
	{
		FCombatantSetup Hero;
		Hero.Id = Id;
		Hero.Side = EBattleSide::Party;
		Hero.Stats.MaxHP = 100;
		Hero.Stats.Attack = 30;
		Hero.Stats.Defense = 10;
		Hero.Stats.Speed = Speed;
		Hero.ChainStrike = MakeThreeBeatChain();
		Hero.AscendedStrike = MakeDial();
		return Hero;
	}

	inline FCombatantSetup MakeEnemy(FName Id, int32 Speed = 5)
	{
		FCombatantSetup Enemy;
		Enemy.Id = Id;
		Enemy.Side = EBattleSide::Enemy;
		Enemy.Stats.MaxHP = 500;
		Enemy.Stats.Attack = 20;
		Enemy.Stats.Defense = 5;
		Enemy.Stats.Speed = Speed;
		Enemy.Behavior.BasicWeight = 1.0f;
		Enemy.XPReward = 10;
		return Enemy;
	}

	/** Index 0: hero (Speed 10). Index 1: enemy (Speed 5). */
	inline FBattleSetup MakeOneVsOne(int32 Seed = 42)
	{
		FBattleSetup BattleSetup;
		BattleSetup.Combatants.Add(MakeHero(FName(TEXT("Hero"))));
		BattleSetup.Combatants.Add(MakeEnemy(FName(TEXT("Enemy"))));
		BattleSetup.Settings.Seed = Seed;
		return BattleSetup;
	}

	inline bool AnyContains(const TArray<FString>& Messages, const TCHAR* Fragment)
	{
		return Messages.ContainsByPredicate([Fragment](const FString& Message) { return Message.Contains(Fragment); });
	}
}
```

- [ ] **Step 3: Write the failing validator tests**

`Source/BattleCore/Private/Tests/BattleSetupValidatorTests.cpp`:
```cpp
#include "BattleSetupValidator.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSetupValidatorSpec, "Ascendant.BattleCore.SetupValidator", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSetupValidatorSpec)

void FBattleSetupValidatorSpec::Define()
{
	using namespace BattleTestFixtures;

	It(TEXT("accepts the standard one-versus-one setup"), [this]()
	{
		TArray<FString> ValidationErrors;
		TestTrue(TEXT("valid"), FBattleSetupValidator::Validate(MakeOneVsOne(), ValidationErrors));
		TestEqual(TEXT("error count"), ValidationErrors.Num(), 0);
	});

	It(TEXT("rejects a setup without party combatants"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants.RemoveAt(0);
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("party combatant")));
	});

	It(TEXT("rejects a setup without enemy combatants"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants.RemoveAt(1);
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("enemy combatant")));
	});

	It(TEXT("rejects zero speed"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Stats.Speed = 0;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("Speed")));
	});

	It(TEXT("rejects zero MaxHP"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.MaxHP = 0;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("MaxHP")));
	});

	It(TEXT("rejects a Chain Strike without beats"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrike.Beats.Reset();
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("no beats")));
	});

	It(TEXT("rejects a Perfect window wider than the Good window"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrike.Beats[0].PerfectWindow = 0.2;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("PerfectWindow must not exceed")));
	});

	It(TEXT("rejects overlapping beat windows"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrike.Beats[1].TargetTime = 0.6;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("overlaps")));
	});

	It(TEXT("checks overlap using Timing Assist widened windows"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrike.Beats[1].TargetTime = 0.8;
		BattleSetup.Combatants[0].ChainStrike.Beats[2].TargetTime = 1.4;
		TArray<FString> ValidationErrors;
		TestTrue(TEXT("valid without assist"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		BattleSetup.Settings.bTimingAssist = true;
		TestFalse(TEXT("invalid with assist"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("overlaps")));
	});

	It(TEXT("rejects enemy weights that sum to zero"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Behavior.BasicWeight = 0.0f;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("weights must sum")));
	});

	It(TEXT("rejects a counter chance above 1"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Behavior.CounterChance = 1.5f;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("CounterChance")));
	});

	It(TEXT("rejects an input latency offset beyond 100 ms"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Settings.InputLatencyOffset = 0.2;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("InputLatencyOffset")));
	});

	It(TEXT("rejects an inverted dial zone"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].AscendedStrike.Zones[0] = FDialZone{ 0.5f, 0.4f };
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("zone 0")));
	});
}

#endif
```

- [ ] **Step 4: Run to verify it fails**

Run: `scripts/build.sh`
Expected: build fails with `'BattleSetupValidator.h' file not found`.

- [ ] **Step 5: Implement the validator**

`Source/BattleCore/Public/BattleSetupValidator.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

/** Checks a battle setup before simulation. Messages are developer-facing diagnostics. */
struct BATTLECORE_API FBattleSetupValidator
{
	/** Returns true when valid. OutErrors is reset and filled with one message per problem. */
	static bool Validate(const FBattleSetup& Setup, TArray<FString>& OutErrors);
};
```

`Source/BattleCore/Private/BattleSetupValidator.cpp`:
```cpp
#include "BattleSetupValidator.h"

namespace
{
	void ValidateChainStrike(const FString& Label, const FChainStrikeDefinition& Chain, double WindowScale, TArray<FString>& OutErrors)
	{
		if (Chain.Beats.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Chain Strike '%s' has no beats"), *Label, *Chain.Id.ToString()));
			return;
		}
		for (int32 BeatIndex = 0; BeatIndex < Chain.Beats.Num(); ++BeatIndex)
		{
			const FBeatDefinition& Beat = Chain.Beats[BeatIndex];
			if (Beat.TargetTime < 0.0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d TargetTime must not be negative"), *Label, BeatIndex));
			}
			if (Beat.PerfectWindow <= 0.0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d PerfectWindow must be greater than 0"), *Label, BeatIndex));
			}
			if (Beat.PerfectWindow > Beat.GoodWindow)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d PerfectWindow must not exceed GoodWindow"), *Label, BeatIndex));
			}
			if (Beat.DamageMultiplier <= 0.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d DamageMultiplier must be greater than 0"), *Label, BeatIndex));
			}
			if (Beat.SpiritGain < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d SpiritGain must not be negative"), *Label, BeatIndex));
			}
			if (BeatIndex > 0)
			{
				const FBeatDefinition& Previous = Chain.Beats[BeatIndex - 1];
				const double PreviousEnd = Previous.TargetTime + Previous.GoodWindow * WindowScale;
				const double CurrentStart = Beat.TargetTime - Beat.GoodWindow * WindowScale;
				if (CurrentStart < PreviousEnd)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: beat %d timing window overlaps beat %d"), *Label, BeatIndex, BeatIndex - 1));
				}
			}
		}
	}

	void ValidateAscendedStrike(const FString& Label, const FAscendedStrikeDefinition& Dial, TArray<FString>& OutErrors)
	{
		if (Dial.SweepPeriod <= 0.0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike SweepPeriod must be greater than 0"), *Label));
		}
		if (Dial.Zones.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike needs at least one zone"), *Label));
		}
		for (int32 ZoneIndex = 0; ZoneIndex < Dial.Zones.Num(); ++ZoneIndex)
		{
			const FDialZone& Zone = Dial.Zones[ZoneIndex];
			if (Zone.Start < 0.0f || Zone.Start >= Zone.End || Zone.End > 1.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike zone %d must satisfy 0 <= Start < End <= 1"), *Label, ZoneIndex));
			}
		}
		if (Dial.MaxPresses <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike MaxPresses must be greater than 0"), *Label));
		}
		if (Dial.MoveMultiplier <= 0.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike MoveMultiplier must be greater than 0"), *Label));
		}
	}

	void ValidateBehavior(const FString& Label, const FEnemyBehavior& Behavior, TArray<FString>& OutErrors)
	{
		if (Behavior.BasicWeight < 0.0f || Behavior.StrongWeight < 0.0f || Behavior.BuffWeight < 0.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: enemy action weights must not be negative"), *Label));
		}
		if (Behavior.BasicWeight + Behavior.StrongWeight + Behavior.BuffWeight <= 0.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: enemy action weights must sum to more than 0"), *Label));
		}
		if (Behavior.CounterChance < 0.0f || Behavior.CounterChance > 1.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: CounterChance must be between 0 and 1"), *Label));
		}
	}
}

bool FBattleSetupValidator::Validate(const FBattleSetup& Setup, TArray<FString>& OutErrors)
{
	OutErrors.Reset();

	if (FMath::Abs(Setup.Settings.InputLatencyOffset) > BattleRules::MaxInputLatencyOffset)
	{
		OutErrors.Add(FString::Printf(TEXT("InputLatencyOffset %.3f must be within +/-%.3f seconds"),
			Setup.Settings.InputLatencyOffset, BattleRules::MaxInputLatencyOffset));
	}

	const double WindowScale = Setup.Settings.bTimingAssist ? BattleRules::TimingAssistWindowMultiplier : 1.0;
	int32 NumParty = 0;
	int32 NumEnemies = 0;

	for (int32 Index = 0; Index < Setup.Combatants.Num(); ++Index)
	{
		const FCombatantSetup& Combatant = Setup.Combatants[Index];
		const FString Label = FString::Printf(TEXT("Combatant %d (%s)"), Index, *Combatant.Id.ToString());

		if (Combatant.Stats.MaxHP <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: MaxHP must be greater than 0"), *Label));
		}
		if (Combatant.Stats.Attack < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Attack must not be negative"), *Label));
		}
		if (Combatant.Stats.Defense < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Defense must not be negative"), *Label));
		}
		if (Combatant.Stats.Speed <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Speed must be greater than 0"), *Label));
		}

		if (Combatant.Side == EBattleSide::Party)
		{
			++NumParty;
			ValidateChainStrike(Label, Combatant.ChainStrike, WindowScale, OutErrors);
			ValidateAscendedStrike(Label, Combatant.AscendedStrike, OutErrors);
			if (Combatant.ChainStrikeCompletions < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: ChainStrikeCompletions must not be negative"), *Label));
			}
		}
		else
		{
			++NumEnemies;
			ValidateBehavior(Label, Combatant.Behavior, OutErrors);
			if (Combatant.XPReward < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: XPReward must not be negative"), *Label));
			}
		}
	}

	if (NumParty == 0)
	{
		OutErrors.Add(TEXT("Setup needs at least one party combatant"));
	}
	if (NumEnemies == 0)
	{
		OutErrors.Add(TEXT("Setup needs at least one enemy combatant"));
	}
	return OutErrors.IsEmpty();
}
```

- [ ] **Step 6: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.SetupValidator`
Expected: `PASS: all 'Ascendant.BattleCore.SetupValidator' tests passed` (13 tests).

- [ ] **Step 7: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add battle types, rule constants and setup validator"
```

---

### Task 3: Damage formula

**Files:**
- Create: `Source/BattleCore/Public/BattleDamage.h`, `Source/BattleCore/Private/BattleDamage.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleDamageTests.cpp`

**Interfaces:**
- Consumes: `BattleRules::MinDamageVariance`, `BattleRules::MaxDamageVariance`.
- Produces: `static int32 FBattleDamage::Compute(int32 Attack, int32 Defense, float MoveMultiplier, float QualityMultiplier, float Variance)`; `static float FBattleDamage::RollVariance(FRandomStream& Stream)`.

- [ ] **Step 1: Write the failing tests**

`Source/BattleCore/Private/Tests/BattleDamageTests.cpp`:
```cpp
#include "BattleDamage.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleDamageSpec, "Ascendant.BattleCore.Damage", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleDamageSpec)

void FBattleDamageSpec::Define()
{
	Describe(TEXT("Compute"), [this]()
	{
		It(TEXT("subtracts defense from scaled attack"), [this]()
		{
			TestEqual(TEXT("damage"), FBattleDamage::Compute(30, 10, 1.0f, 1.0f, 1.0f), 20);
		});

		It(TEXT("applies the quality multiplier before defense and rounds half up"), [this]()
		{
			// 30 * 1.25 = 37.5; 37.5 - 10 = 27.5 -> 28
			TestEqual(TEXT("damage"), FBattleDamage::Compute(30, 10, 1.0f, 1.25f, 1.0f), 28);
		});

		It(TEXT("applies the move multiplier"), [this]()
		{
			// 20 * 1.6 = 32; 32 - 10 = 22
			TestEqual(TEXT("damage"), FBattleDamage::Compute(20, 10, 1.6f, 1.0f, 1.0f), 22);
		});

		It(TEXT("applies variance after defense"), [this]()
		{
			TestEqual(TEXT("low"), FBattleDamage::Compute(30, 10, 1.0f, 1.0f, 0.9f), 18);
			TestEqual(TEXT("high"), FBattleDamage::Compute(30, 10, 1.0f, 1.0f, 1.1f), 22);
		});

		It(TEXT("never deals less than 1"), [this]()
		{
			TestEqual(TEXT("defense exceeds attack"), FBattleDamage::Compute(5, 50, 1.0f, 1.0f, 1.0f), 1);
			TestEqual(TEXT("zero attack"), FBattleDamage::Compute(0, 0, 1.0f, 1.0f, 1.0f), 1);
		});
	});

	Describe(TEXT("RollVariance"), [this]()
	{
		It(TEXT("stays within 0.9 and 1.1"), [this]()
		{
			FRandomStream Stream(1234);
			for (int32 Roll = 0; Roll < 1000; ++Roll)
			{
				const float Variance = FBattleDamage::RollVariance(Stream);
				if (Variance < 0.9f || Variance > 1.1f)
				{
					AddError(FString::Printf(TEXT("variance %f out of range"), Variance));
					return;
				}
			}
		});

		It(TEXT("is deterministic for a given seed"), [this]()
		{
			FRandomStream First(77);
			FRandomStream Second(77);
			for (int32 Roll = 0; Roll < 20; ++Roll)
			{
				TestEqual(TEXT("same roll"), FBattleDamage::RollVariance(First), FBattleDamage::RollVariance(Second));
			}
		});
	});
}

#endif
```

- [ ] **Step 2: Run to verify it fails**

Run: `scripts/build.sh`
Expected: build fails with `'BattleDamage.h' file not found`.

- [ ] **Step 3: Implement**

`Source/BattleCore/Public/BattleDamage.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

struct BATTLECORE_API FBattleDamage
{
	/** max(1, round((Attack * Move * Quality - Defense) * Variance)). */
	static int32 Compute(int32 Attack, int32 Defense, float MoveMultiplier, float QualityMultiplier, float Variance);

	/** Uniform roll in [MinDamageVariance, MaxDamageVariance]. */
	static float RollVariance(FRandomStream& Stream);
};
```

`Source/BattleCore/Private/BattleDamage.cpp`:
```cpp
#include "BattleDamage.h"
#include "BattleTypes.h"

int32 FBattleDamage::Compute(int32 Attack, int32 Defense, float MoveMultiplier, float QualityMultiplier, float Variance)
{
	const float Scaled = static_cast<float>(Attack) * MoveMultiplier * QualityMultiplier;
	const float Raw = (Scaled - static_cast<float>(Defense)) * Variance;
	return FMath::Max(1, FMath::RoundToInt(Raw));
}

float FBattleDamage::RollVariance(FRandomStream& Stream)
{
	return Stream.FRandRange(BattleRules::MinDamageVariance, BattleRules::MaxDamageVariance);
}
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.Damage`
Expected: `PASS: all 'Ascendant.BattleCore.Damage' tests passed`

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add damage formula with seeded variance"
```

---

### Task 4: Speed-based turn timeline

**Files:**
- Create: `Source/BattleCore/Public/BattleTurnTimeline.h`, `Source/BattleCore/Private/BattleTurnTimeline.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleTurnTimelineTests.cpp`

**Interfaces:**
- Consumes: `BattleRules::InitiativeThreshold`.
- Produces: `class FBattleTurnTimeline` with `void Reset()`, `int32 AddCombatant(int32 Speed, bool bIsParty)` (returns slot index, sequential from 0), `void SetAlive(int32 Index, bool bAlive)`, `int32 AdvanceToNextTurn()` (returns slot index or `INDEX_NONE` if nobody is alive), `TArray<int32> Preview(int32 Count) const` (does not mutate).

- [ ] **Step 1: Write the failing tests**

`Source/BattleCore/Private/Tests/BattleTurnTimelineTests.cpp`:
```cpp
#include "BattleTurnTimeline.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleTurnTimelineSpec, "Ascendant.BattleCore.TurnTimeline", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleTurnTimelineSpec)

void FBattleTurnTimelineSpec::Define()
{
	It(TEXT("lets a twice-as-fast combatant act twice as often"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);  // 0
		Timeline.AddCombatant(5, false);  // 1
		TArray<int32> Order;
		for (int32 Turn = 0; Turn < 6; ++Turn)
		{
			Order.Add(Timeline.AdvanceToNextTurn());
		}
		TestTrue(TEXT("order A A B A A B"), Order == TArray<int32>{ 0, 0, 1, 0, 0, 1 });
	});

	It(TEXT("breaks equal-speed ties in favour of the party"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, false); // 0 enemy
		Timeline.AddCombatant(10, true);  // 1 party
		TestEqual(TEXT("first"), Timeline.AdvanceToNextTurn(), 1);
		TestEqual(TEXT("second"), Timeline.AdvanceToNextTurn(), 0);
	});

	It(TEXT("breaks same-side ties by lower slot index"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(7, true); // 0
		Timeline.AddCombatant(7, true); // 1
		TestEqual(TEXT("first"), Timeline.AdvanceToNextTurn(), 0);
		TestEqual(TEXT("second"), Timeline.AdvanceToNextTurn(), 1);
	});

	It(TEXT("skips defeated combatants"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);
		Timeline.AddCombatant(50, false);
		Timeline.SetAlive(1, false);
		for (int32 Turn = 0; Turn < 4; ++Turn)
		{
			TestEqual(TEXT("only the living act"), Timeline.AdvanceToNextTurn(), 0);
		}
	});

	It(TEXT("returns INDEX_NONE when nobody is alive"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);
		Timeline.SetAlive(0, false);
		TestEqual(TEXT("none"), Timeline.AdvanceToNextTurn(), static_cast<int32>(INDEX_NONE));
	});

	It(TEXT("previews upcoming turns without changing state"), [this]()
	{
		FBattleTurnTimeline Timeline;
		Timeline.AddCombatant(10, true);
		Timeline.AddCombatant(5, false);
		const TArray<int32> Preview = Timeline.Preview(6);
		TArray<int32> Actual;
		for (int32 Turn = 0; Turn < 6; ++Turn)
		{
			Actual.Add(Timeline.AdvanceToNextTurn());
		}
		TestTrue(TEXT("preview matches"), Preview == Actual);
	});
}

#endif
```

- [ ] **Step 2: Run to verify it fails**

Run: `scripts/build.sh`
Expected: build fails with `'BattleTurnTimeline.h' file not found`.

- [ ] **Step 3: Implement**

`Source/BattleCore/Public/BattleTurnTimeline.h`:
```cpp
#pragma once

#include "CoreMinimal.h"

/**
 * Initiative timeline. Every tick each living combatant gains Speed initiative; a combatant at or above
 * the threshold may act, then loses the threshold. When several are ready: highest initiative, then
 * higher Speed, then party before enemies, then lower slot index.
 */
class BATTLECORE_API FBattleTurnTimeline
{
public:
	void Reset();
	int32 AddCombatant(int32 Speed, bool bIsParty);
	void SetAlive(int32 Index, bool bAlive);
	int32 AdvanceToNextTurn();
	TArray<int32> Preview(int32 Count) const;

private:
	struct FEntry
	{
		int32 Speed = 1;
		int32 Initiative = 0;
		bool bIsParty = true;
		bool bAlive = true;
	};

	int32 PickReady() const;
	static bool IsHigherPriority(const FEntry& Candidate, const FEntry& Current);

	TArray<FEntry> Entries;
};
```

`Source/BattleCore/Private/BattleTurnTimeline.cpp`:
```cpp
#include "BattleTurnTimeline.h"
#include "BattleTypes.h"

void FBattleTurnTimeline::Reset()
{
	Entries.Reset();
}

int32 FBattleTurnTimeline::AddCombatant(int32 Speed, bool bIsParty)
{
	FEntry& Entry = Entries.AddDefaulted_GetRef();
	Entry.Speed = FMath::Max(1, Speed);
	Entry.bIsParty = bIsParty;
	return Entries.Num() - 1;
}

void FBattleTurnTimeline::SetAlive(int32 Index, bool bAlive)
{
	if (Entries.IsValidIndex(Index))
	{
		Entries[Index].bAlive = bAlive;
	}
}

int32 FBattleTurnTimeline::AdvanceToNextTurn()
{
	const bool bAnyAlive = Entries.ContainsByPredicate([](const FEntry& Candidate) { return Candidate.bAlive; });
	if (!bAnyAlive)
	{
		return INDEX_NONE;
	}

	int32 Ready = PickReady();
	while (Ready == INDEX_NONE)
	{
		for (FEntry& Entry : Entries)
		{
			if (Entry.bAlive)
			{
				Entry.Initiative += Entry.Speed;
			}
		}
		Ready = PickReady();
	}

	Entries[Ready].Initiative -= BattleRules::InitiativeThreshold;
	return Ready;
}

TArray<int32> FBattleTurnTimeline::Preview(int32 Count) const
{
	FBattleTurnTimeline Copy = *this;
	TArray<int32> Order;
	Order.Reserve(Count);
	for (int32 Turn = 0; Turn < Count; ++Turn)
	{
		const int32 Next = Copy.AdvanceToNextTurn();
		if (Next == INDEX_NONE)
		{
			break;
		}
		Order.Add(Next);
	}
	return Order;
}

int32 FBattleTurnTimeline::PickReady() const
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const FEntry& Candidate = Entries[Index];
		if (!Candidate.bAlive || Candidate.Initiative < BattleRules::InitiativeThreshold)
		{
			continue;
		}
		if (Best == INDEX_NONE || IsHigherPriority(Candidate, Entries[Best]))
		{
			Best = Index;
		}
	}
	return Best;
}

bool FBattleTurnTimeline::IsHigherPriority(const FEntry& Candidate, const FEntry& Current)
{
	if (Candidate.Initiative != Current.Initiative)
	{
		return Candidate.Initiative > Current.Initiative;
	}
	if (Candidate.Speed != Current.Speed)
	{
		return Candidate.Speed > Current.Speed;
	}
	if (Candidate.bIsParty != Current.bIsParty)
	{
		return Candidate.bIsParty;
	}
	return false; // equal: the earlier (lower) slot index keeps priority
}
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.TurnTimeline`
Expected: `PASS: all 'Ascendant.BattleCore.TurnTimeline' tests passed`

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add speed-based initiative turn timeline"
```

---

### Task 5: Beat judge (timing windows, latency offset, Timing Assist)

**Files:**
- Create: `Source/BattleCore/Public/BattleBeatJudge.h`, `Source/BattleCore/Private/BattleBeatJudge.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleBeatJudgeTests.cpp`

**Interfaces:**
- Consumes: `FBeatDefinition`, `EBeatResult`, `BattleRules::TimingAssistWindowMultiplier`, `BattleRules::JudgeEpsilon`.
- Produces: `struct FTimingSettings { double InputLatencyOffset = 0.0; bool bTimingAssist = false; }`; `FBattleBeatJudge::WindowMultiplier(const FTimingSettings&) -> double`; `FBattleBeatJudge::Judge(const FBeatDefinition&, double PressTime, const FTimingSettings&) -> EBeatResult`; `FBattleBeatJudge::WindowEnd(const FBeatDefinition&, const FTimingSettings&) -> double` (raw press time after which the beat is missed).

- [ ] **Step 1: Write the failing tests**

`Source/BattleCore/Private/Tests/BattleBeatJudgeTests.cpp`:
```cpp
#include "BattleBeatJudge.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleBeatJudgeSpec, "Ascendant.BattleCore.BeatJudge", BATTLECORE_TEST_FLAGS)
	FBeatDefinition Beat;
	FTimingSettings Plain;
END_DEFINE_SPEC(FBattleBeatJudgeSpec)

void FBattleBeatJudgeSpec::Define()
{
	BeforeEach([this]()
	{
		Beat = FBeatDefinition();
		Beat.TargetTime = 1.0;
		Beat.PerfectWindow = 0.05;
		Beat.GoodWindow = 0.12;
		Plain = FTimingSettings();
	});

	It(TEXT("judges an exact press as Perfect"), [this]()
	{
		TestTrue(TEXT("perfect"), FBattleBeatJudge::Judge(Beat, 1.0, Plain) == EBeatResult::Perfect);
	});

	It(TEXT("includes the Perfect boundary"), [this]()
	{
		TestTrue(TEXT("late edge"), FBattleBeatJudge::Judge(Beat, 1.05, Plain) == EBeatResult::Perfect);
		TestTrue(TEXT("early edge"), FBattleBeatJudge::Judge(Beat, 0.95, Plain) == EBeatResult::Perfect);
	});

	It(TEXT("judges just outside Perfect as Good"), [this]()
	{
		TestTrue(TEXT("late"), FBattleBeatJudge::Judge(Beat, 1.051, Plain) == EBeatResult::Good);
		TestTrue(TEXT("early"), FBattleBeatJudge::Judge(Beat, 0.949, Plain) == EBeatResult::Good);
	});

	It(TEXT("includes the Good boundary"), [this]()
	{
		TestTrue(TEXT("late edge"), FBattleBeatJudge::Judge(Beat, 1.12, Plain) == EBeatResult::Good);
		TestTrue(TEXT("early edge"), FBattleBeatJudge::Judge(Beat, 0.88, Plain) == EBeatResult::Good);
	});

	It(TEXT("judges outside Good as Miss"), [this]()
	{
		TestTrue(TEXT("late"), FBattleBeatJudge::Judge(Beat, 1.121, Plain) == EBeatResult::Miss);
		TestTrue(TEXT("early"), FBattleBeatJudge::Judge(Beat, 0.5, Plain) == EBeatResult::Miss);
	});

	It(TEXT("subtracts the input latency offset from presses"), [this]()
	{
		FTimingSettings Laggy;
		Laggy.InputLatencyOffset = 0.1;
		TestTrue(TEXT("late press becomes perfect"), FBattleBeatJudge::Judge(Beat, 1.1, Laggy) == EBeatResult::Perfect);
		TestTrue(TEXT("on-time press becomes good"), FBattleBeatJudge::Judge(Beat, 1.0, Laggy) == EBeatResult::Good);
	});

	It(TEXT("widens windows by 1.5x with Timing Assist"), [this]()
	{
		FTimingSettings Assisted;
		Assisted.bTimingAssist = true;
		TestTrue(TEXT("perfect widened"), FBattleBeatJudge::Judge(Beat, 1.07, Assisted) == EBeatResult::Perfect);
		TestTrue(TEXT("good widened"), FBattleBeatJudge::Judge(Beat, 1.15, Assisted) == EBeatResult::Good);
		TestTrue(TEXT("plain still misses"), FBattleBeatJudge::Judge(Beat, 1.15, Plain) == EBeatResult::Miss);
	});

	It(TEXT("reports when the beat window closes"), [this]()
	{
		TestEqual(TEXT("plain"), FBattleBeatJudge::WindowEnd(Beat, Plain), 1.12, 1e-9);
		FTimingSettings Assisted;
		Assisted.bTimingAssist = true;
		TestEqual(TEXT("assisted"), FBattleBeatJudge::WindowEnd(Beat, Assisted), 1.18, 1e-9);
		FTimingSettings Laggy;
		Laggy.InputLatencyOffset = 0.05;
		TestEqual(TEXT("laggy"), FBattleBeatJudge::WindowEnd(Beat, Laggy), 1.17, 1e-9);
	});
}

#endif
```

- [ ] **Step 2: Run to verify it fails**

Run: `scripts/build.sh`
Expected: build fails with `'BattleBeatJudge.h' file not found`.

- [ ] **Step 3: Implement**

`Source/BattleCore/Public/BattleBeatJudge.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

struct FTimingSettings
{
	double InputLatencyOffset = 0.0;
	bool bTimingAssist = false;
};

struct BATTLECORE_API FBattleBeatJudge
{
	static double WindowMultiplier(const FTimingSettings& Timing);

	/** Judges a press (seconds since Chain Strike start) against a beat. Boundaries are inclusive. */
	static EBeatResult Judge(const FBeatDefinition& Beat, double PressTime, const FTimingSettings& Timing);

	/** Raw press time after which this beat can no longer be hit. */
	static double WindowEnd(const FBeatDefinition& Beat, const FTimingSettings& Timing);
};
```

`Source/BattleCore/Private/BattleBeatJudge.cpp`:
```cpp
#include "BattleBeatJudge.h"

double FBattleBeatJudge::WindowMultiplier(const FTimingSettings& Timing)
{
	return Timing.bTimingAssist ? BattleRules::TimingAssistWindowMultiplier : 1.0;
}

EBeatResult FBattleBeatJudge::Judge(const FBeatDefinition& Beat, double PressTime, const FTimingSettings& Timing)
{
	const double Delta = FMath::Abs((PressTime - Timing.InputLatencyOffset) - Beat.TargetTime);
	const double Scale = WindowMultiplier(Timing);
	if (Delta <= Beat.PerfectWindow * Scale + BattleRules::JudgeEpsilon)
	{
		return EBeatResult::Perfect;
	}
	if (Delta <= Beat.GoodWindow * Scale + BattleRules::JudgeEpsilon)
	{
		return EBeatResult::Good;
	}
	return EBeatResult::Miss;
}

double FBattleBeatJudge::WindowEnd(const FBeatDefinition& Beat, const FTimingSettings& Timing)
{
	return Beat.TargetTime + Beat.GoodWindow * WindowMultiplier(Timing) + Timing.InputLatencyOffset;
}
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.BeatJudge`
Expected: `PASS: all 'Ascendant.BattleCore.BeatJudge' tests passed`

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add beat judge with latency offset and timing assist"
```

---

### Task 6: Chain Strike run

**Files:**
- Create: `Source/BattleCore/Public/BattleChainStrike.h`, `Source/BattleCore/Private/BattleChainStrike.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleChainStrikeTests.cpp`

**Interfaces:**
- Consumes: `FChainStrikeDefinition`, `FTimingSettings`, `FBattleBeatJudge::Judge`, `FBattleBeatJudge::WindowEnd`, fixture `MakeThreeBeatChain()`.
- Produces: `struct FBeatJudgement { int32 BeatIndex = INDEX_NONE; EBeatResult Result = EBeatResult::Miss; bool bCounterBeat = false; }`; `class FChainStrikeRun` with ctor `FChainStrikeRun(const FChainStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike, int32 InCounterBeatIndex = INDEX_NONE)`, `TOptional<FBeatJudgement> Press(double Time)`, `TArray<FBeatJudgement> Tick(double Time)`, `bool IsFinished() const`, `bool IsComplete() const`, `int32 GetCurrentBeat() const`, `int32 NumLanded() const`, `int32 GetCounterBeatIndex() const`.

- [ ] **Step 1: Write the failing tests**

`Source/BattleCore/Private/Tests/BattleChainStrikeTests.cpp`:
```cpp
#include "BattleChainStrike.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleChainStrikeSpec, "Ascendant.BattleCore.ChainStrike", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleChainStrikeSpec)

void FBattleChainStrikeSpec::Define()
{
	using namespace BattleTestFixtures;

	It(TEXT("completes when every beat is hit"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		const TOptional<FBeatJudgement> First = Run.Press(0.5);
		const TOptional<FBeatJudgement> Second = Run.Press(1.06);
		const TOptional<FBeatJudgement> Third = Run.Press(1.5);
		TestTrue(TEXT("first perfect"), First.IsSet() && First->Result == EBeatResult::Perfect && First->BeatIndex == 0);
		TestTrue(TEXT("second good"), Second.IsSet() && Second->Result == EBeatResult::Good && Second->BeatIndex == 1);
		TestTrue(TEXT("third perfect"), Third.IsSet() && Third->Result == EBeatResult::Perfect && Third->BeatIndex == 2);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestTrue(TEXT("complete"), Run.IsComplete());
		TestEqual(TEXT("landed"), Run.NumLanded(), 3);
	});

	It(TEXT("ends on a late press and keeps earlier hits"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		Run.Press(0.5);
		const TOptional<FBeatJudgement> Late = Run.Press(1.3);
		TestTrue(TEXT("miss"), Late.IsSet() && Late->Result == EBeatResult::Miss && Late->BeatIndex == 1);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestFalse(TEXT("not complete"), Run.IsComplete());
		TestEqual(TEXT("landed"), Run.NumLanded(), 1);
	});

	It(TEXT("treats an early press as a miss"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		const TOptional<FBeatJudgement> Early = Run.Press(0.1);
		TestTrue(TEXT("miss"), Early.IsSet() && Early->Result == EBeatResult::Miss);
		TestTrue(TEXT("finished"), Run.IsFinished());
	});

	It(TEXT("misses a beat whose window expires during Tick"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		TestEqual(TEXT("nothing before window end"), Run.Tick(0.6).Num(), 0);
		const TArray<FBeatJudgement> Expired = Run.Tick(0.63);
		TestEqual(TEXT("one judgement"), Expired.Num(), 1);
		TestTrue(TEXT("miss on beat 0"), Expired.Num() == 1 && Expired[0].Result == EBeatResult::Miss && Expired[0].BeatIndex == 0);
		TestTrue(TEXT("finished"), Run.IsFinished());
	});

	It(TEXT("ignores input after finishing"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false);
		Run.Press(0.1);
		TestFalse(TEXT("press ignored"), Run.Press(1.0).IsSet());
		TestEqual(TEXT("tick ignored"), Run.Tick(5.0).Num(), 0);
	});

	It(TEXT("auto-strikes every beat as Good and ignores presses"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), true);
		TestFalse(TEXT("press ignored"), Run.Press(0.5).IsSet());
		TestEqual(TEXT("one beat due"), Run.Tick(0.5).Num(), 1);
		const TArray<FBeatJudgement> Rest = Run.Tick(2.0);
		TestEqual(TEXT("two more"), Rest.Num(), 2);
		TestTrue(TEXT("good"), Rest.Num() == 2 && Rest[0].Result == EBeatResult::Good && Rest[1].Result == EBeatResult::Good);
		TestTrue(TEXT("complete"), Run.IsComplete());
	});

	It(TEXT("flags the counter beat"), [this]()
	{
		FChainStrikeRun Run(MakeThreeBeatChain(), FTimingSettings(), false, 1);
		TestEqual(TEXT("counter index"), Run.GetCounterBeatIndex(), 1);
		const TOptional<FBeatJudgement> First = Run.Press(0.5);
		const TOptional<FBeatJudgement> Second = Run.Press(1.0);
		TestTrue(TEXT("first not counter"), First.IsSet() && !First->bCounterBeat);
		TestTrue(TEXT("second counter"), Second.IsSet() && Second->bCounterBeat);
	});
}

#endif
```

- [ ] **Step 2: Run to verify it fails**

Run: `scripts/build.sh`
Expected: build fails with `'BattleChainStrike.h' file not found`.

- [ ] **Step 3: Implement**

`Source/BattleCore/Public/BattleChainStrike.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "BattleTypes.h"
#include "BattleBeatJudge.h"

struct FBeatJudgement
{
	int32 BeatIndex = INDEX_NONE;
	EBeatResult Result = EBeatResult::Miss;
	bool bCounterBeat = false;
};

/**
 * One Chain Strike in progress. Times are seconds since the Chain Strike began.
 * Any press is judged against the current beat; a Miss ends the chain.
 */
class BATTLECORE_API FChainStrikeRun
{
public:
	FChainStrikeRun(const FChainStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike, int32 InCounterBeatIndex = INDEX_NONE);

	/** Judges the current beat. Returns unset when finished or in auto-strike mode. */
	TOptional<FBeatJudgement> Press(double Time);

	/** Misses beats whose window has closed (manual) or lands due beats as Good (auto-strike). */
	TArray<FBeatJudgement> Tick(double Time);

	bool IsFinished() const { return bFinished; }
	bool IsComplete() const { return bFinished && Landed == Definition.Beats.Num(); }
	int32 GetCurrentBeat() const { return CurrentBeat; }
	int32 NumLanded() const { return Landed; }
	int32 GetCounterBeatIndex() const { return CounterBeatIndex; }

private:
	FBeatJudgement JudgeCurrent(EBeatResult Result);

	FChainStrikeDefinition Definition;
	FTimingSettings Timing;
	bool bAutoStrike = false;
	int32 CounterBeatIndex = INDEX_NONE;
	int32 CurrentBeat = 0;
	int32 Landed = 0;
	bool bFinished = false;
};
```

`Source/BattleCore/Private/BattleChainStrike.cpp`:
```cpp
#include "BattleChainStrike.h"

FChainStrikeRun::FChainStrikeRun(const FChainStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike, int32 InCounterBeatIndex)
	: Definition(InDefinition)
	, Timing(InTiming)
	, bAutoStrike(bInAutoStrike)
	, CounterBeatIndex(InCounterBeatIndex)
{
	bFinished = Definition.Beats.IsEmpty();
}

TOptional<FBeatJudgement> FChainStrikeRun::Press(double Time)
{
	if (bFinished || bAutoStrike)
	{
		return TOptional<FBeatJudgement>();
	}
	const EBeatResult Result = FBattleBeatJudge::Judge(Definition.Beats[CurrentBeat], Time, Timing);
	return TOptional<FBeatJudgement>(JudgeCurrent(Result));
}

TArray<FBeatJudgement> FChainStrikeRun::Tick(double Time)
{
	TArray<FBeatJudgement> Judgements;
	while (!bFinished)
	{
		const FBeatDefinition& Beat = Definition.Beats[CurrentBeat];
		if (bAutoStrike)
		{
			if (Time < Beat.TargetTime)
			{
				break;
			}
			Judgements.Add(JudgeCurrent(EBeatResult::Good));
		}
		else
		{
			if (Time <= FBattleBeatJudge::WindowEnd(Beat, Timing))
			{
				break;
			}
			Judgements.Add(JudgeCurrent(EBeatResult::Miss));
		}
	}
	return Judgements;
}

FBeatJudgement FChainStrikeRun::JudgeCurrent(EBeatResult Result)
{
	FBeatJudgement Judgement;
	Judgement.BeatIndex = CurrentBeat;
	Judgement.Result = Result;
	Judgement.bCounterBeat = (CurrentBeat == CounterBeatIndex);

	if (Result == EBeatResult::Miss)
	{
		bFinished = true;
	}
	else
	{
		++Landed;
		++CurrentBeat;
		bFinished = CurrentBeat >= Definition.Beats.Num();
	}
	return Judgement;
}
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.ChainStrike`
Expected: `PASS: all 'Ascendant.BattleCore.ChainStrike' tests passed`

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add Chain Strike run with miss, auto-strike and counter beat flag"
```

---

### Task 7: Mastery and Spirit gain

**Files:**
- Create: `Source/BattleCore/Public/BattleMastery.h`, `Source/BattleCore/Private/BattleMastery.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleMasteryTests.cpp`

**Interfaces:**
- Consumes: `BattleRules::MasteryThresholds`, `BattleRules::MasteryBonusPerLevel`, `BattleRules::PerfectSpiritMultiplier`, `EBeatResult`.
- Produces: `FBattleMastery::LevelForCompletions(int32) -> int32` (1..4); `FBattleMastery::BonusForLevel(int32) -> float`; `FBattleMastery::SpiritForBeat(int32 BaseGain, EBeatResult Result, int32 MasteryLevel) -> int32`.

- [ ] **Step 1: Write the failing tests**

`Source/BattleCore/Private/Tests/BattleMasteryTests.cpp`:
```cpp
#include "BattleMastery.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleMasterySpec, "Ascendant.BattleCore.Mastery", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleMasterySpec)

void FBattleMasterySpec::Define()
{
	It(TEXT("maps completions to levels at 10, 25 and 50"), [this]()
	{
		TestEqual(TEXT("0"), FBattleMastery::LevelForCompletions(0), 1);
		TestEqual(TEXT("9"), FBattleMastery::LevelForCompletions(9), 1);
		TestEqual(TEXT("10"), FBattleMastery::LevelForCompletions(10), 2);
		TestEqual(TEXT("24"), FBattleMastery::LevelForCompletions(24), 2);
		TestEqual(TEXT("25"), FBattleMastery::LevelForCompletions(25), 3);
		TestEqual(TEXT("49"), FBattleMastery::LevelForCompletions(49), 3);
		TestEqual(TEXT("50"), FBattleMastery::LevelForCompletions(50), 4);
		TestEqual(TEXT("500"), FBattleMastery::LevelForCompletions(500), 4);
	});

	It(TEXT("adds 10 percent per level above 1"), [this]()
	{
		TestEqual(TEXT("level 1"), FBattleMastery::BonusForLevel(1), 0.0f, 1e-6f);
		TestEqual(TEXT("level 4"), FBattleMastery::BonusForLevel(4), 0.3f, 1e-6f);
	});

	It(TEXT("computes Spirit per beat"), [this]()
	{
		TestEqual(TEXT("good L1"), FBattleMastery::SpiritForBeat(10, EBeatResult::Good, 1), 10);
		TestEqual(TEXT("perfect L1"), FBattleMastery::SpiritForBeat(10, EBeatResult::Perfect, 1), 15);
		TestEqual(TEXT("good L3"), FBattleMastery::SpiritForBeat(10, EBeatResult::Good, 3), 12);
		TestEqual(TEXT("perfect L3"), FBattleMastery::SpiritForBeat(10, EBeatResult::Perfect, 3), 18);
		TestEqual(TEXT("good L4"), FBattleMastery::SpiritForBeat(10, EBeatResult::Good, 4), 13);
		TestEqual(TEXT("miss"), FBattleMastery::SpiritForBeat(10, EBeatResult::Miss, 4), 0);
	});
}

#endif
```

- [ ] **Step 2: Run to verify it fails**

Run: `scripts/build.sh`
Expected: build fails with `'BattleMastery.h' file not found`.

- [ ] **Step 3: Implement**

`Source/BattleCore/Public/BattleMastery.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

struct BATTLECORE_API FBattleMastery
{
	/** Level 1 at start; +1 at each threshold in BattleRules::MasteryThresholds. */
	static int32 LevelForCompletions(int32 Completions);

	/** Additive damage/Spirit bonus: MasteryBonusPerLevel per level above 1. */
	static float BonusForLevel(int32 Level);

	/** Good = base * (1 + bonus); Perfect = base * 1.5 * (1 + bonus); Miss = 0. Rounded. */
	static int32 SpiritForBeat(int32 BaseGain, EBeatResult Result, int32 MasteryLevel);
};
```

`Source/BattleCore/Private/BattleMastery.cpp`:
```cpp
#include "BattleMastery.h"

int32 FBattleMastery::LevelForCompletions(int32 Completions)
{
	int32 Level = 1;
	for (const int32 Threshold : BattleRules::MasteryThresholds)
	{
		if (Completions >= Threshold)
		{
			++Level;
		}
	}
	return Level;
}

float FBattleMastery::BonusForLevel(int32 Level)
{
	return BattleRules::MasteryBonusPerLevel * static_cast<float>(FMath::Max(0, Level - 1));
}

int32 FBattleMastery::SpiritForBeat(int32 BaseGain, EBeatResult Result, int32 MasteryLevel)
{
	if (Result == EBeatResult::Miss)
	{
		return 0;
	}
	const float Quality = (Result == EBeatResult::Perfect) ? BattleRules::PerfectSpiritMultiplier : 1.0f;
	return FMath::RoundToInt(static_cast<float>(BaseGain) * Quality * (1.0f + BonusForLevel(MasteryLevel)));
}
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.Mastery`
Expected: `PASS: all 'Ascendant.BattleCore.Mastery' tests passed`

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add Chain Strike mastery levels and Spirit gain"
```

---

### Task 8: Ascended Strike run (dial mini-game)

**Files:**
- Create: `Source/BattleCore/Public/BattleAscendedStrike.h`, `Source/BattleCore/Private/BattleAscendedStrike.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleAscendedStrikeTests.cpp`

**Interfaces:**
- Consumes: `FAscendedStrikeDefinition`, `FDialZone`, `FTimingSettings`, `BattleRules::TimingAssistWindowMultiplier`, `BattleRules::JudgeEpsilon`, fixture `MakeDial()`.
- Produces: `struct FDialJudgement { int32 PressIndex = INDEX_NONE; bool bHit = false; }`; `class FAscendedStrikeRun` with ctor `FAscendedStrikeRun(const FAscendedStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike)`, `TOptional<FDialJudgement> Press(double Time)`, `TArray<FDialJudgement> Tick(double Time)`, `bool IsFinished() const`, `int32 NumHits() const`, `double NeedlePosition(double DisplayTime) const` (0..1), `bool IsInZone(double Position) const`.

- [ ] **Step 1: Write the failing tests**

`Source/BattleCore/Private/Tests/BattleAscendedStrikeTests.cpp`:
```cpp
#include "BattleAscendedStrike.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleAscendedStrikeSpec, "Ascendant.BattleCore.AscendedStrike", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAscendedStrikeSpec)

void FBattleAscendedStrikeSpec::Define()
{
	using namespace BattleTestFixtures;

	It(TEXT("lands up to five hits inside zones"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		const double Presses[] = { 0.25, 0.75, 1.25, 1.75, 2.25 };
		for (const double PressTime : Presses)
		{
			const TOptional<FDialJudgement> Judged = Run.Press(PressTime);
			TestTrue(TEXT("hit"), Judged.IsSet() && Judged->bHit);
		}
		TestEqual(TEXT("hits"), Run.NumHits(), 5);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestFalse(TEXT("sixth press ignored"), Run.Press(2.75).IsSet());
	});

	It(TEXT("ends on a press outside every zone"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		const TOptional<FDialJudgement> Judged = Run.Press(0.5);
		TestTrue(TEXT("miss"), Judged.IsSet() && !Judged->bHit && Judged->PressIndex == 0);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestEqual(TEXT("hits"), Run.NumHits(), 0);
	});

	It(TEXT("times out after a full sweep without a press"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		Run.Press(0.25);
		TestEqual(TEXT("still running"), Run.Tick(1.0).Num(), 0);
		const TArray<FDialJudgement> TimedOut = Run.Tick(1.3);
		TestTrue(TEXT("one miss"), TimedOut.Num() == 1 && !TimedOut[0].bHit);
		TestTrue(TEXT("finished"), Run.IsFinished());
		TestEqual(TEXT("hits"), Run.NumHits(), 1);
	});

	It(TEXT("widens zones with Timing Assist"), [this]()
	{
		FAscendedStrikeRun Plain(MakeDial(), FTimingSettings(), false);
		const TOptional<FDialJudgement> PlainPress = Plain.Press(0.32);
		TestTrue(TEXT("plain miss"), PlainPress.IsSet() && !PlainPress->bHit);

		FTimingSettings Assisted;
		Assisted.bTimingAssist = true;
		FAscendedStrikeRun Widened(MakeDial(), Assisted, false);
		const TOptional<FDialJudgement> WidenedPress = Widened.Press(0.32);
		TestTrue(TEXT("assisted hit"), WidenedPress.IsSet() && WidenedPress->bHit);
	});

	It(TEXT("applies the input latency offset"), [this]()
	{
		FTimingSettings Laggy;
		Laggy.InputLatencyOffset = 0.05;
		FAscendedStrikeRun Run(MakeDial(), Laggy, false);
		const TOptional<FDialJudgement> Judged = Run.Press(0.33);
		TestTrue(TEXT("hit"), Judged.IsSet() && Judged->bHit);
	});

	It(TEXT("auto-strikes at zone centres"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), true);
		TestFalse(TEXT("press ignored"), Run.Press(0.25).IsSet());
		TestEqual(TEXT("first centre"), Run.Tick(0.5).Num(), 1);
		TestFalse(TEXT("not finished"), Run.IsFinished());
		TestEqual(TEXT("remaining"), Run.Tick(10.0).Num(), 4);
		TestEqual(TEXT("hits"), Run.NumHits(), 5);
		TestTrue(TEXT("finished"), Run.IsFinished());
	});

	It(TEXT("reports the needle position"), [this]()
	{
		FAscendedStrikeRun Run(MakeDial(), FTimingSettings(), false);
		TestEqual(TEXT("wraps"), Run.NeedlePosition(1.25), 0.25, 1e-9);
	});
}

#endif
```

- [ ] **Step 2: Run to verify it fails**

Run: `scripts/build.sh`
Expected: build fails with `'BattleAscendedStrike.h' file not found`.

- [ ] **Step 3: Implement**

`Source/BattleCore/Public/BattleAscendedStrike.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "BattleTypes.h"
#include "BattleBeatJudge.h"

struct FDialJudgement
{
	int32 PressIndex = INDEX_NONE;
	bool bHit = false;
};

/**
 * Ascended Strike dial in progress. The needle sweeps one revolution per SweepPeriod seconds.
 * Each press must land in a zone and come within one sweep of the previous hit (or the start).
 */
class BATTLECORE_API FAscendedStrikeRun
{
public:
	FAscendedStrikeRun(const FAscendedStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike);

	TOptional<FDialJudgement> Press(double Time);
	TArray<FDialJudgement> Tick(double Time);

	bool IsFinished() const { return bFinished; }
	int32 NumHits() const { return Hits; }

	/** Needle position in [0, 1) for the time shown on screen (no latency offset). */
	double NeedlePosition(double DisplayTime) const;
	bool IsInZone(double Position) const;

private:
	FDialJudgement Register(bool bHit, double Time);
	double NextZoneCenterTime(double After) const;

	FAscendedStrikeDefinition Definition;
	FTimingSettings Timing;
	bool bAutoStrike = false;
	double LastHitTime = 0.0;
	int32 Hits = 0;
	int32 Presses = 0;
	bool bFinished = false;
};
```

`Source/BattleCore/Private/BattleAscendedStrike.cpp`:
```cpp
#include "BattleAscendedStrike.h"

FAscendedStrikeRun::FAscendedStrikeRun(const FAscendedStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike)
	: Definition(InDefinition)
	, Timing(InTiming)
	, bAutoStrike(bInAutoStrike)
{
	bFinished = Definition.Zones.IsEmpty() || Definition.MaxPresses <= 0;
}

double FAscendedStrikeRun::NeedlePosition(double DisplayTime) const
{
	const double Turns = DisplayTime / Definition.SweepPeriod;
	return Turns - FMath::FloorToDouble(Turns);
}

bool FAscendedStrikeRun::IsInZone(double Position) const
{
	const double Scale = Timing.bTimingAssist ? BattleRules::TimingAssistWindowMultiplier : 1.0;
	for (const FDialZone& Zone : Definition.Zones)
	{
		const double Start = static_cast<double>(Zone.Start);
		const double End = static_cast<double>(Zone.End);
		const double Center = 0.5 * (Start + End);
		const double HalfWidth = 0.5 * (End - Start) * Scale;
		if (FMath::Abs(Position - Center) <= HalfWidth + BattleRules::JudgeEpsilon)
		{
			return true;
		}
	}
	return false;
}

TOptional<FDialJudgement> FAscendedStrikeRun::Press(double Time)
{
	if (bFinished || bAutoStrike)
	{
		return TOptional<FDialJudgement>();
	}
	const double Adjusted = Time - Timing.InputLatencyOffset;
	const bool bTimedOut = (Adjusted - LastHitTime) > Definition.SweepPeriod;
	const bool bHit = !bTimedOut && IsInZone(NeedlePosition(Adjusted));
	return TOptional<FDialJudgement>(Register(bHit, Adjusted));
}

TArray<FDialJudgement> FAscendedStrikeRun::Tick(double Time)
{
	TArray<FDialJudgement> Judgements;
	if (bAutoStrike)
	{
		while (!bFinished)
		{
			const double Next = NextZoneCenterTime(LastHitTime);
			if (Time < Next)
			{
				break;
			}
			Judgements.Add(Register(true, Next));
		}
		return Judgements;
	}

	const double Adjusted = Time - Timing.InputLatencyOffset;
	if (!bFinished && (Adjusted - LastHitTime) > Definition.SweepPeriod)
	{
		Judgements.Add(Register(false, Adjusted));
	}
	return Judgements;
}

FDialJudgement FAscendedStrikeRun::Register(bool bHit, double Time)
{
	FDialJudgement Judgement;
	Judgement.PressIndex = Presses;
	Judgement.bHit = bHit;
	++Presses;

	if (bHit)
	{
		++Hits;
		LastHitTime = Time;
		bFinished = Hits >= Definition.MaxPresses;
	}
	else
	{
		bFinished = true;
	}
	return Judgement;
}

double FAscendedStrikeRun::NextZoneCenterTime(double After) const
{
	const double Period = Definition.SweepPeriod;
	const double SweepStart = FMath::FloorToDouble(After / Period) * Period;
	double Best = TNumericLimits<double>::Max();
	for (int32 Sweep = 0; Sweep < 2; ++Sweep)
	{
		for (const FDialZone& Zone : Definition.Zones)
		{
			const double Center = 0.5 * (static_cast<double>(Zone.Start) + static_cast<double>(Zone.End));
			const double Candidate = SweepStart + static_cast<double>(Sweep) * Period + Center * Period;
			if (Candidate > After + BattleRules::JudgeEpsilon && Candidate < Best)
			{
				Best = Candidate;
			}
		}
	}
	return Best;
}
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.AscendedStrike`
Expected: `PASS: all 'Ascendant.BattleCore.AscendedStrike' tests passed`

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add Ascended Strike dial run"
```

---

### Task 9: Enemy brain

**Files:**
- Create: `Source/BattleCore/Public/BattleEnemyBrain.h`, `Source/BattleCore/Private/BattleEnemyBrain.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleEnemyBrainTests.cpp`

**Interfaces:**
- Consumes: `FEnemyBehavior`, `BattleRules::EnemyBasicMultiplier`, `BattleRules::EnemyStrongMultiplier`.
- Produces: `enum class EEnemyAction : uint8 { BasicAttack, StrongAttack, Buff }`; static functions on `FBattleEnemyBrain`: `ChooseAction(const FEnemyBehavior&, FRandomStream&) -> EEnemyAction`, `ChooseTarget(const TArray<int32>& LivingPartyIndices, FRandomStream&) -> int32` (`INDEX_NONE` if empty), `MoveMultiplier(EEnemyAction) -> float` (Buff returns 0), `RollCounter(const FEnemyBehavior&, FRandomStream&) -> bool`, `ChooseCounterBeat(int32 NumBeats, FRandomStream&) -> int32` (`INDEX_NONE` if fewer than 2 beats; otherwise 1..NumBeats-1).

- [ ] **Step 1: Write the failing tests**

`Source/BattleCore/Private/Tests/BattleEnemyBrainTests.cpp`:
```cpp
#include "BattleEnemyBrain.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleEnemyBrainSpec, "Ascendant.BattleCore.EnemyBrain", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleEnemyBrainSpec)

void FBattleEnemyBrainSpec::Define()
{
	It(TEXT("only picks actions with weight"), [this]()
	{
		FRandomStream Stream(5);
		FEnemyBehavior StrongOnly;
		StrongOnly.BasicWeight = 0.0f;
		StrongOnly.StrongWeight = 1.0f;
		for (int32 Roll = 0; Roll < 200; ++Roll)
		{
			if (FBattleEnemyBrain::ChooseAction(StrongOnly, Stream) != EEnemyAction::StrongAttack)
			{
				AddError(TEXT("picked an action with zero weight"));
				return;
			}
		}
	});

	It(TEXT("follows the weight distribution"), [this]()
	{
		FRandomStream Stream(99);
		FEnemyBehavior Mixed;
		Mixed.BasicWeight = 1.0f;
		Mixed.StrongWeight = 1.0f;
		Mixed.BuffWeight = 2.0f;
		int32 Counts[3] = { 0, 0, 0 };
		const int32 Rolls = 10000;
		for (int32 Roll = 0; Roll < Rolls; ++Roll)
		{
			++Counts[static_cast<int32>(FBattleEnemyBrain::ChooseAction(Mixed, Stream))];
		}
		const float Total = static_cast<float>(Rolls);
		TestEqual(TEXT("basic ~25%"), static_cast<float>(Counts[0]) / Total, 0.25f, 0.03f);
		TestEqual(TEXT("strong ~25%"), static_cast<float>(Counts[1]) / Total, 0.25f, 0.03f);
		TestEqual(TEXT("buff ~50%"), static_cast<float>(Counts[2]) / Total, 0.5f, 0.03f);
	});

	It(TEXT("targets only living party members"), [this]()
	{
		FRandomStream Stream(3);
		const TArray<int32> Living = { 0, 2 };
		for (int32 Roll = 0; Roll < 100; ++Roll)
		{
			const int32 Target = FBattleEnemyBrain::ChooseTarget(Living, Stream);
			if (!Living.Contains(Target))
			{
				AddError(TEXT("targeted a non-living slot"));
				return;
			}
		}
		TestEqual(TEXT("empty"), FBattleEnemyBrain::ChooseTarget(TArray<int32>(), Stream), static_cast<int32>(INDEX_NONE));
	});

	It(TEXT("uses the spec move multipliers"), [this]()
	{
		TestEqual(TEXT("basic"), FBattleEnemyBrain::MoveMultiplier(EEnemyAction::BasicAttack), 1.0f);
		TestEqual(TEXT("strong"), FBattleEnemyBrain::MoveMultiplier(EEnemyAction::StrongAttack), 1.6f);
	});

	It(TEXT("rolls counters by chance"), [this]()
	{
		FRandomStream Stream(8);
		FEnemyBehavior Never;
		FEnemyBehavior Always;
		Always.CounterChance = 1.0f;
		for (int32 Roll = 0; Roll < 50; ++Roll)
		{
			TestFalse(TEXT("never"), FBattleEnemyBrain::RollCounter(Never, Stream));
			TestTrue(TEXT("always"), FBattleEnemyBrain::RollCounter(Always, Stream));
		}
	});

	It(TEXT("never places a counter on the first beat"), [this]()
	{
		FRandomStream Stream(21);
		TestEqual(TEXT("single beat"), FBattleEnemyBrain::ChooseCounterBeat(1, Stream), static_cast<int32>(INDEX_NONE));
		bool bSawOne = false;
		bool bSawTwo = false;
		for (int32 Roll = 0; Roll < 200; ++Roll)
		{
			const int32 Beat = FBattleEnemyBrain::ChooseCounterBeat(3, Stream);
			if (Beat < 1 || Beat > 2)
			{
				AddError(FString::Printf(TEXT("counter beat %d out of range"), Beat));
				return;
			}
			bSawOne |= (Beat == 1);
			bSawTwo |= (Beat == 2);
		}
		TestTrue(TEXT("both positions used"), bSawOne && bSawTwo);
	});
}

#endif
```

- [ ] **Step 2: Run to verify it fails**

Run: `scripts/build.sh`
Expected: build fails with `'BattleEnemyBrain.h' file not found`.

- [ ] **Step 3: Implement**

`Source/BattleCore/Public/BattleEnemyBrain.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "BattleTypes.h"

enum class EEnemyAction : uint8
{
	BasicAttack,
	StrongAttack,
	Buff
};

struct BATTLECORE_API FBattleEnemyBrain
{
	static EEnemyAction ChooseAction(const FEnemyBehavior& Behavior, FRandomStream& Stream);
	static int32 ChooseTarget(const TArray<int32>& LivingPartyIndices, FRandomStream& Stream);
	static float MoveMultiplier(EEnemyAction Action);
	static bool RollCounter(const FEnemyBehavior& Behavior, FRandomStream& Stream);
	static int32 ChooseCounterBeat(int32 NumBeats, FRandomStream& Stream);
};
```

`Source/BattleCore/Private/BattleEnemyBrain.cpp`:
```cpp
#include "BattleEnemyBrain.h"

EEnemyAction FBattleEnemyBrain::ChooseAction(const FEnemyBehavior& Behavior, FRandomStream& Stream)
{
	const float Total = Behavior.BasicWeight + Behavior.StrongWeight + Behavior.BuffWeight;
	const float Roll = Stream.GetFraction() * Total;
	if (Roll < Behavior.BasicWeight)
	{
		return EEnemyAction::BasicAttack;
	}
	if (Roll < Behavior.BasicWeight + Behavior.StrongWeight)
	{
		return EEnemyAction::StrongAttack;
	}
	return EEnemyAction::Buff;
}

int32 FBattleEnemyBrain::ChooseTarget(const TArray<int32>& LivingPartyIndices, FRandomStream& Stream)
{
	if (LivingPartyIndices.IsEmpty())
	{
		return INDEX_NONE;
	}
	return LivingPartyIndices[Stream.RandRange(0, LivingPartyIndices.Num() - 1)];
}

float FBattleEnemyBrain::MoveMultiplier(EEnemyAction Action)
{
	switch (Action)
	{
	case EEnemyAction::BasicAttack:
		return BattleRules::EnemyBasicMultiplier;
	case EEnemyAction::StrongAttack:
		return BattleRules::EnemyStrongMultiplier;
	default:
		return 0.0f;
	}
}

bool FBattleEnemyBrain::RollCounter(const FEnemyBehavior& Behavior, FRandomStream& Stream)
{
	return Behavior.CounterChance > 0.0f && Stream.GetFraction() < Behavior.CounterChance;
}

int32 FBattleEnemyBrain::ChooseCounterBeat(int32 NumBeats, FRandomStream& Stream)
{
	if (NumBeats < 2)
	{
		return INDEX_NONE;
	}
	return Stream.RandRange(1, NumBeats - 1);
}
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.EnemyBrain`
Expected: `PASS: all 'Ascendant.BattleCore.EnemyBrain' tests passed`

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add weighted enemy brain with counter beat rolls"
```

---

### Task 10: Battle simulation — events, state, turn flow, Defend, enemy turns, defeat

**Files:**
- Create: `Source/BattleCore/Public/BattleEvents.h`
- Create: `Source/BattleCore/Public/BattleSimulation.h`, `Source/BattleCore/Private/BattleSimulation.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleSimTestHelpers.h`, `Source/BattleCore/Private/Tests/BattleSimulationFlowTests.cpp`

**Interfaces:**
- Consumes: everything from Tasks 2–9.
- Produces:
  - `enum class EBattleEventType : uint8` and `struct FBattleEvent { Type, Source, Target, Amount, BeatResult, bFlag, Index }` (field meaning per type documented in `BattleEvents.h`).
  - `enum class EBattlePhase : uint8 { NotStarted, AwaitingCommand, ChainStrike, AscendedStrike, Victory, Defeat }`.
  - `enum class ECommandResult : uint8 { Ok, InvalidSetup, WrongPhase, InvalidTarget, SpiritNotFull, AlreadyAscended }`.
  - `struct FCombatantState { Setup, HP, Spirit, bDefending, AscendedTurnsRemaining, BuffTurnsRemaining, ChainStrikeCompletions; IsAlive(); IsAscended(); }`.
  - `class FBattleSimulation` public API: `Start(const FBattleSetup&, TArray<FString>* OutErrors = nullptr)`, `GetPhase()`, `IsOver()`, `GetActiveCombatant()`, `NumCombatants()`, `GetCombatant(int32)`, `PreviewTurnOrder(int32 Count = 8)`, `Attack(int32)`, `Defend()`, `Ascend()`, `StrikePress(double)`, `AdvanceTime(double)`, `ConsumeEvents()`. In this task `Attack`, `Ascend`, `StrikePress`, `AdvanceTime` are stubs returning `WrongPhase`; Tasks 11–12 replace them.
  - Test helpers in namespace `BattleSimTestHelpers`: `FilterEvents`, `CountEvents`, `FindFirst`, `PressPerfectChain` (returns presses made), `PressPerfectDial` (returns presses made), `ChargeSpirit(FBattleSimulation&, int32 EnemyIndex)`.

- [ ] **Step 1: Write the events header**

`Source/BattleCore/Public/BattleEvents.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

/**
 * Field usage per event type (unused fields keep their defaults):
 *  BattleStarted        -
 *  TurnStarted          Source = acting combatant
 *  EnemyActionChosen    Source = enemy, Index = (int32)EEnemyAction
 *  EnemyBuffed          Source = enemy, Amount = buff turns
 *  ChainStrikeBegan     Source = hero, Target = enemy, Amount = beat count
 *  CounterBeatScheduled Source = enemy, Target = hero, Index = beat index
 *  BeatJudged           Source = hero, Target = enemy, Index = beat index, BeatResult, bFlag = is counter beat
 *  ChainStrikeEnded     Source = hero, Target = enemy, Amount = beats landed, bFlag = complete
 *  MasteryLevelUp       Source = hero, Amount = new mastery level
 *  AscendedStrikeBegan  Source = hero, Target = enemy, Amount = max presses
 *  DialJudged           Source = hero, Target = enemy, Index = press index, bFlag = hit
 *  AscendedStrikeEnded  Source = hero, Target = enemy, Amount = hits
 *  DamageDealt          Source = attacker, Target = victim, Amount = damage
 *  Healed               Source = healer, Target = healed, Amount = HP restored
 *  SpiritChanged        Source = hero, Amount = new Spirit value
 *  Defended             Source = hero
 *  Ascended             Source = hero, Amount = Ascended turns granted
 *  AscensionEnded       Source = hero
 *  CombatantDefeated    Source = attacker, Target = defeated combatant
 *  Victory              Amount = total XP
 *  Defeat               -
 */
enum class EBattleEventType : uint8
{
	BattleStarted,
	TurnStarted,
	EnemyActionChosen,
	EnemyBuffed,
	ChainStrikeBegan,
	CounterBeatScheduled,
	BeatJudged,
	ChainStrikeEnded,
	MasteryLevelUp,
	AscendedStrikeBegan,
	DialJudged,
	AscendedStrikeEnded,
	DamageDealt,
	Healed,
	SpiritChanged,
	Defended,
	Ascended,
	AscensionEnded,
	CombatantDefeated,
	Victory,
	Defeat
};

struct FBattleEvent
{
	EBattleEventType Type = EBattleEventType::BattleStarted;
	int32 Source = INDEX_NONE;
	int32 Target = INDEX_NONE;
	int32 Amount = 0;
	EBeatResult BeatResult = EBeatResult::Miss;
	bool bFlag = false;
	int32 Index = INDEX_NONE;
};
```

- [ ] **Step 2: Write the simulation header**

`Source/BattleCore/Public/BattleSimulation.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Misc/Optional.h"
#include "BattleTypes.h"
#include "BattleEvents.h"
#include "BattleTurnTimeline.h"
#include "BattleChainStrike.h"
#include "BattleAscendedStrike.h"

enum class EBattlePhase : uint8
{
	NotStarted,
	AwaitingCommand,
	ChainStrike,
	AscendedStrike,
	Victory,
	Defeat
};

enum class ECommandResult : uint8
{
	Ok,
	InvalidSetup,
	WrongPhase,
	InvalidTarget,
	SpiritNotFull,
	AlreadyAscended
};

struct FCombatantState
{
	FCombatantSetup Setup;
	int32 HP = 0;
	int32 Spirit = 0;
	bool bDefending = false;
	int32 AscendedTurnsRemaining = 0;
	int32 BuffTurnsRemaining = 0;
	int32 ChainStrikeCompletions = 0;

	bool IsAlive() const { return HP > 0; }
	bool IsAscended() const { return AscendedTurnsRemaining > 0; }
};

/**
 * Pure-rules battle. Feed it commands; read the ordered event stream with ConsumeEvents().
 * Enemy turns resolve instantly; the presentation layer paces playback of the events.
 * Invalid commands return an error and never change state.
 */
class BATTLECORE_API FBattleSimulation
{
public:
	ECommandResult Start(const FBattleSetup& Setup, TArray<FString>* OutErrors = nullptr);

	EBattlePhase GetPhase() const { return Phase; }
	bool IsOver() const { return Phase == EBattlePhase::Victory || Phase == EBattlePhase::Defeat; }
	int32 GetActiveCombatant() const { return Active; }
	int32 NumCombatants() const { return Combatants.Num(); }
	const FCombatantState& GetCombatant(int32 Index) const;
	TArray<int32> PreviewTurnOrder(int32 Count = BattleRules::TurnPreviewLength) const;

	/** Party turn: Chain Strike (or Ascended Strike while Ascended) against a living enemy. */
	ECommandResult Attack(int32 TargetIndex);
	ECommandResult Defend();
	ECommandResult Ascend();

	/** Timed input. Time is seconds since the current strike began (as shown on screen). */
	ECommandResult StrikePress(double Time);
	/** Call every frame during a strike so expired windows are judged. */
	ECommandResult AdvanceTime(double Time);

	TArray<FBattleEvent> ConsumeEvents();

private:
	FBattleEvent& Emit(EBattleEventType Type, int32 Source = INDEX_NONE, int32 Target = INDEX_NONE, int32 Amount = 0);
	FTimingSettings MakeTimingSettings() const;
	TArray<int32> LivingIndices(EBattleSide Side) const;
	int32 EffectiveAttack(int32 Index) const;
	int32 EffectiveDefense(int32 Index) const;
	int32 ComputeDamage(int32 Source, int32 Target, float MoveMultiplier, float QualityMultiplier);
	void ApplyDamage(int32 Source, int32 Target, int32 Amount);
	void AddSpirit(int32 Index, int32 Amount);
	bool CheckBattleEnd();
	void BeginNextTurn();
	void RunEnemyTurn(int32 EnemyIndex);
	void EndPartyTurn(bool bCountAscensionTurn);
	void ProcessChainJudgements(const TArray<FBeatJudgement>& Judgements);
	void FinishChainStrike();
	void ProcessDialJudgements(const TArray<FDialJudgement>& Judgements);
	void FinishAscendedStrike();

	TArray<FCombatantState> Combatants;
	FBattleTurnTimeline Timeline;
	FRandomStream Stream;
	FBattleSettings Settings;
	EBattlePhase Phase = EBattlePhase::NotStarted;
	int32 Active = INDEX_NONE;
	int32 StrikeTarget = INDEX_NONE;
	bool bCounterPending = false;
	TOptional<FChainStrikeRun> ChainRun;
	TOptional<FAscendedStrikeRun> DialRun;
	TArray<FBattleEvent> PendingEvents;
};
```

- [ ] **Step 3: Write the simulation test helpers**

`Source/BattleCore/Private/Tests/BattleSimTestHelpers.h`:
```cpp
#pragma once

#include "BattleSimulation.h"

namespace BattleSimTestHelpers
{
	inline TArray<FBattleEvent> FilterEvents(const TArray<FBattleEvent>& Events, EBattleEventType Type)
	{
		return Events.FilterByPredicate([Type](const FBattleEvent& Event) { return Event.Type == Type; });
	}

	inline int32 CountEvents(const TArray<FBattleEvent>& Events, EBattleEventType Type)
	{
		return FilterEvents(Events, Type).Num();
	}

	inline int32 FindFirst(const TArray<FBattleEvent>& Events, EBattleEventType Type, int32 StartIndex = 0)
	{
		for (int32 Index = StartIndex; Index < Events.Num(); ++Index)
		{
			if (Events[Index].Type == Type)
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** Presses exactly on every beat of the active hero's Chain Strike. Returns presses made. */
	inline int32 PressPerfectChain(FBattleSimulation& Sim)
	{
		const TArray<FBeatDefinition> Beats = Sim.GetCombatant(Sim.GetActiveCombatant()).Setup.ChainStrike.Beats;
		int32 Presses = 0;
		for (const FBeatDefinition& Beat : Beats)
		{
			if (Sim.GetPhase() != EBattlePhase::ChainStrike)
			{
				break;
			}
			Sim.StrikePress(Beat.TargetTime);
			++Presses;
		}
		return Presses;
	}

	/** Presses at successive zone centres of the active hero's dial. Returns presses made. */
	inline int32 PressPerfectDial(FBattleSimulation& Sim)
	{
		const FAscendedStrikeDefinition Dial = Sim.GetCombatant(Sim.GetActiveCombatant()).Setup.AscendedStrike;
		double Last = 0.0;
		int32 Presses = 0;
		while (Sim.GetPhase() == EBattlePhase::AscendedStrike && Presses < Dial.MaxPresses)
		{
			const double SweepStart = FMath::FloorToDouble(Last / Dial.SweepPeriod) * Dial.SweepPeriod;
			double Best = TNumericLimits<double>::Max();
			for (int32 Sweep = 0; Sweep < 2; ++Sweep)
			{
				for (const FDialZone& Zone : Dial.Zones)
				{
					const double Center = 0.5 * (static_cast<double>(Zone.Start) + static_cast<double>(Zone.End));
					const double Candidate = SweepStart + static_cast<double>(Sweep) * Dial.SweepPeriod + Center * Dial.SweepPeriod;
					if (Candidate > Last + 1e-6 && Candidate < Best)
					{
						Best = Candidate;
					}
				}
			}
			Sim.StrikePress(Best);
			Last = Best;
			++Presses;
		}
		return Presses;
	}

	/** Runs perfect Chain Strikes on EnemyIndex until the active hero has full Spirit. */
	inline void ChargeSpirit(FBattleSimulation& Sim, int32 EnemyIndex)
	{
		for (int32 Guard = 0; Guard < 10; ++Guard)
		{
			if (Sim.GetPhase() != EBattlePhase::AwaitingCommand
				|| Sim.GetCombatant(Sim.GetActiveCombatant()).Spirit >= BattleRules::MaxSpirit)
			{
				return;
			}
			Sim.Attack(EnemyIndex);
			PressPerfectChain(Sim);
		}
	}
}
```

- [ ] **Step 4: Write the failing flow tests**

`Source/BattleCore/Private/Tests/BattleSimulationFlowTests.cpp`:
```cpp
#include "BattleSimulation.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "Tests/BattleSimTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSimulationFlowSpec, "Ascendant.BattleCore.Simulation.Flow", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSimulationFlowSpec)

void FBattleSimulationFlowSpec::Define()
{
	using namespace BattleTestFixtures;
	using namespace BattleSimTestHelpers;

	It(TEXT("rejects an invalid setup without changing state"), [this]()
	{
		FBattleSimulation Sim;
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.Speed = 0;
		TArray<FString> ValidationErrors;
		TestTrue(TEXT("invalid"), Sim.Start(BattleSetup, &ValidationErrors) == ECommandResult::InvalidSetup);
		TestTrue(TEXT("errors reported"), ValidationErrors.Num() > 0);
		TestTrue(TEXT("not started"), Sim.GetPhase() == EBattlePhase::NotStarted);
		TestEqual(TEXT("no combatants"), Sim.NumCombatants(), 0);
	});

	It(TEXT("rejects commands before the battle starts"), [this]()
	{
		FBattleSimulation Sim;
		TestTrue(TEXT("defend"), Sim.Defend() == ECommandResult::WrongPhase);
	});

	It(TEXT("starts on the fastest combatant's turn"), [this]()
	{
		FBattleSimulation Sim;
		TestTrue(TEXT("ok"), Sim.Start(MakeOneVsOne()) == ECommandResult::Ok);
		TestTrue(TEXT("awaiting command"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
		TestEqual(TEXT("hero acts"), Sim.GetActiveCombatant(), 0);
		TestEqual(TEXT("hero HP"), Sim.GetCombatant(0).HP, 100);
		TestEqual(TEXT("enemy HP"), Sim.GetCombatant(1).HP, 500);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		TestEqual(TEXT("two events"), Events.Num(), 2);
		TestTrue(TEXT("battle started"), Events.Num() == 2 && Events[0].Type == EBattleEventType::BattleStarted);
		TestTrue(TEXT("hero turn"), Events.Num() == 2 && Events[1].Type == EBattleEventType::TurnStarted && Events[1].Source == 0);
		TestEqual(TEXT("drained"), Sim.ConsumeEvents().Num(), 0);
	});

	It(TEXT("previews the upcoming turn order"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		TestTrue(TEXT("order"), Sim.PreviewTurnOrder() == TArray<int32>{ 0, 1, 0, 0, 1, 0, 0, 1 });
	});

	It(TEXT("resolves enemy turns automatically and halves damage while defending"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.Speed = 5;
		BattleSetup.Combatants[1].Stats.Speed = 10;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);

		const TArray<FBattleEvent> OpeningHits = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::DamageDealt);
		TestEqual(TEXT("two enemy hits before the hero acts"), OpeningHits.Num(), 2);
		for (const FBattleEvent& Hit : OpeningHits)
		{
			TestTrue(TEXT("undefended 9..11"), Hit.Amount >= 9 && Hit.Amount <= 11);
		}

		const int32 HPBeforeDefend = Sim.GetCombatant(0).HP;
		TestTrue(TEXT("defend ok"), Sim.Defend() == ECommandResult::Ok);
		const TArray<FBattleEvent> AfterDefend = Sim.ConsumeEvents();

		const TArray<FBattleEvent> Heals = FilterEvents(AfterDefend, EBattleEventType::Healed);
		TestTrue(TEXT("healed 10"), Heals.Num() == 1 && Heals[0].Amount == 10);
		TestEqual(TEXT("defended event"), CountEvents(AfterDefend, EBattleEventType::Defended), 1);

		const TArray<FBattleEvent> DefendedHits = FilterEvents(AfterDefend, EBattleEventType::DamageDealt);
		TestEqual(TEXT("two defended hits"), DefendedHits.Num(), 2);
		int32 DefendedDamage = 0;
		for (const FBattleEvent& Hit : DefendedHits)
		{
			TestTrue(TEXT("halved 5..6"), Hit.Amount >= 5 && Hit.Amount <= 6);
			DefendedDamage += Hit.Amount;
		}

		TestEqual(TEXT("HP bookkeeping"), Sim.GetCombatant(0).HP, HPBeforeDefend + 10 - DefendedDamage);
		TestEqual(TEXT("hero acts again"), Sim.GetActiveCombatant(), 0);
		TestFalse(TEXT("defend cleared at turn start"), Sim.GetCombatant(0).bDefending);
	});

	It(TEXT("ends in defeat when the party falls"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.MaxHP = 1;
		BattleSetup.Combatants[0].Stats.Speed = 1;
		BattleSetup.Combatants[1].Stats.Speed = 10;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		TestTrue(TEXT("defeat phase"), Sim.GetPhase() == EBattlePhase::Defeat);
		TestTrue(TEXT("is over"), Sim.IsOver());
		TestEqual(TEXT("hero defeated"), CountEvents(Events, EBattleEventType::CombatantDefeated), 1);
		TestEqual(TEXT("defeat event"), CountEvents(Events, EBattleEventType::Defeat), 1);
		TestTrue(TEXT("commands rejected"), Sim.Defend() == ECommandResult::WrongPhase);
	});

	It(TEXT("lets enemies buff themselves"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.Speed = 5;
		BattleSetup.Combatants[1].Stats.Speed = 10;
		BattleSetup.Combatants[1].Behavior.BasicWeight = 0.0f;
		BattleSetup.Combatants[1].Behavior.BuffWeight = 1.0f;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const TArray<FBattleEvent> Buffs = FilterEvents(Events, EBattleEventType::EnemyBuffed);
		TestEqual(TEXT("two buffs"), Buffs.Num(), 2);
		TestTrue(TEXT("two turns each"), Buffs.Num() == 2 && Buffs[0].Amount == 2 && Buffs[1].Amount == 2);
		TestEqual(TEXT("buff active"), Sim.GetCombatant(1).BuffTurnsRemaining, 2);
		TestEqual(TEXT("no damage"), CountEvents(Events, EBattleEventType::DamageDealt), 0);
	});
}

#endif
```

- [ ] **Step 5: Run to verify it fails**

Run: `scripts/build.sh`
Expected: build fails with `'BattleSimulation.cpp'`-related link errors or `undefined symbols ... FBattleSimulation::Start` (header exists, implementation does not).

- [ ] **Step 6: Implement the simulation (commands other than Defend are stubs for now)**

`Source/BattleCore/Private/BattleSimulation.cpp`:
```cpp
#include "BattleSimulation.h"
#include "BattleSetupValidator.h"
#include "BattleDamage.h"
#include "BattleEnemyBrain.h"
#include "BattleMastery.h"

ECommandResult FBattleSimulation::Start(const FBattleSetup& Setup, TArray<FString>* OutErrors)
{
	TArray<FString> ValidationErrors;
	if (!FBattleSetupValidator::Validate(Setup, ValidationErrors))
	{
		if (OutErrors)
		{
			*OutErrors = ValidationErrors;
		}
		return ECommandResult::InvalidSetup;
	}

	Combatants.Reset();
	Timeline.Reset();
	PendingEvents.Reset();
	ChainRun.Reset();
	DialRun.Reset();
	Settings = Setup.Settings;
	Stream.Initialize(Settings.Seed);
	Active = INDEX_NONE;
	StrikeTarget = INDEX_NONE;
	bCounterPending = false;

	for (const FCombatantSetup& CombatantSetup : Setup.Combatants)
	{
		FCombatantState& State = Combatants.AddDefaulted_GetRef();
		State.Setup = CombatantSetup;
		State.HP = CombatantSetup.Stats.MaxHP;
		State.ChainStrikeCompletions = CombatantSetup.ChainStrikeCompletions;
		Timeline.AddCombatant(CombatantSetup.Stats.Speed, CombatantSetup.Side == EBattleSide::Party);
	}

	Phase = EBattlePhase::AwaitingCommand;
	Emit(EBattleEventType::BattleStarted);
	BeginNextTurn();
	return ECommandResult::Ok;
}

const FCombatantState& FBattleSimulation::GetCombatant(int32 Index) const
{
	check(Combatants.IsValidIndex(Index));
	return Combatants[Index];
}

TArray<int32> FBattleSimulation::PreviewTurnOrder(int32 Count) const
{
	return Timeline.Preview(Count);
}

ECommandResult FBattleSimulation::Attack(int32 TargetIndex)
{
	return ECommandResult::WrongPhase; // Implemented in Task 11
}

ECommandResult FBattleSimulation::Ascend()
{
	return ECommandResult::WrongPhase; // Implemented in Task 12
}

ECommandResult FBattleSimulation::StrikePress(double Time)
{
	return ECommandResult::WrongPhase; // Implemented in Task 11
}

ECommandResult FBattleSimulation::AdvanceTime(double Time)
{
	return ECommandResult::WrongPhase; // Implemented in Task 11
}

ECommandResult FBattleSimulation::Defend()
{
	if (Phase != EBattlePhase::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}

	FCombatantState& Defender = Combatants[Active];
	Defender.bDefending = true;
	Emit(EBattleEventType::Defended, Active);

	const int32 MaxHP = Defender.Setup.Stats.MaxHP;
	const int32 HealGoal = FMath::Max(1, FMath::RoundToInt(static_cast<float>(MaxHP) * BattleRules::DefendHealFraction));
	const int32 Restored = FMath::Min(HealGoal, MaxHP - Defender.HP);
	Defender.HP += Restored;
	Emit(EBattleEventType::Healed, Active, Active, Restored);

	EndPartyTurn(true);
	return ECommandResult::Ok;
}

TArray<FBattleEvent> FBattleSimulation::ConsumeEvents()
{
	TArray<FBattleEvent> Events = MoveTemp(PendingEvents);
	PendingEvents.Reset();
	return Events;
}

FBattleEvent& FBattleSimulation::Emit(EBattleEventType Type, int32 Source, int32 Target, int32 Amount)
{
	FBattleEvent& Event = PendingEvents.AddDefaulted_GetRef();
	Event.Type = Type;
	Event.Source = Source;
	Event.Target = Target;
	Event.Amount = Amount;
	return Event;
}

FTimingSettings FBattleSimulation::MakeTimingSettings() const
{
	FTimingSettings Timing;
	Timing.InputLatencyOffset = Settings.InputLatencyOffset;
	Timing.bTimingAssist = Settings.bTimingAssist;
	return Timing;
}

TArray<int32> FBattleSimulation::LivingIndices(EBattleSide Side) const
{
	TArray<int32> Living;
	for (int32 Index = 0; Index < Combatants.Num(); ++Index)
	{
		if (Combatants[Index].Setup.Side == Side && Combatants[Index].IsAlive())
		{
			Living.Add(Index);
		}
	}
	return Living;
}

int32 FBattleSimulation::EffectiveAttack(int32 Index) const
{
	const FCombatantState& Combatant = Combatants[Index];
	float Value = static_cast<float>(Combatant.Setup.Stats.Attack);
	if (Combatant.IsAscended())
	{
		Value *= BattleRules::AscensionStatMultiplier;
	}
	if (Combatant.BuffTurnsRemaining > 0)
	{
		Value *= BattleRules::EnemyBuffAttackMultiplier;
	}
	return FMath::RoundToInt(Value);
}

int32 FBattleSimulation::EffectiveDefense(int32 Index) const
{
	const FCombatantState& Combatant = Combatants[Index];
	float Value = static_cast<float>(Combatant.Setup.Stats.Defense);
	if (Combatant.IsAscended())
	{
		Value *= BattleRules::AscensionStatMultiplier;
	}
	return FMath::RoundToInt(Value);
}

int32 FBattleSimulation::ComputeDamage(int32 Source, int32 Target, float MoveMultiplier, float QualityMultiplier)
{
	return FBattleDamage::Compute(EffectiveAttack(Source), EffectiveDefense(Target), MoveMultiplier, QualityMultiplier,
		FBattleDamage::RollVariance(Stream));
}

void FBattleSimulation::ApplyDamage(int32 Source, int32 Target, int32 Amount)
{
	FCombatantState& Victim = Combatants[Target];
	if (!Victim.IsAlive())
	{
		return;
	}

	int32 FinalAmount = Amount;
	if (Victim.bDefending)
	{
		FinalAmount = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Amount) * BattleRules::DefendDamageMultiplier));
	}
	Victim.HP = FMath::Max(0, Victim.HP - FinalAmount);
	Emit(EBattleEventType::DamageDealt, Source, Target, FinalAmount);

	if (!Victim.IsAlive())
	{
		Timeline.SetAlive(Target, false);
		Emit(EBattleEventType::CombatantDefeated, Source, Target);
		if (Victim.IsAscended())
		{
			Victim.AscendedTurnsRemaining = 0;
			Emit(EBattleEventType::AscensionEnded, Target);
		}
	}
}

bool FBattleSimulation::CheckBattleEnd()
{
	if (IsOver())
	{
		return true;
	}
	if (LivingIndices(EBattleSide::Enemy).IsEmpty())
	{
		int32 TotalXP = 0;
		for (const FCombatantState& Combatant : Combatants)
		{
			if (Combatant.Setup.Side == EBattleSide::Enemy)
			{
				TotalXP += Combatant.Setup.XPReward;
			}
		}
		Phase = EBattlePhase::Victory;
		Emit(EBattleEventType::Victory, INDEX_NONE, INDEX_NONE, TotalXP);
		return true;
	}
	if (LivingIndices(EBattleSide::Party).IsEmpty())
	{
		Phase = EBattlePhase::Defeat;
		Emit(EBattleEventType::Defeat);
		return true;
	}
	return false;
}

void FBattleSimulation::BeginNextTurn()
{
	while (!IsOver())
	{
		Active = Timeline.AdvanceToNextTurn();
		if (Active == INDEX_NONE)
		{
			CheckBattleEnd();
			return;
		}

		Emit(EBattleEventType::TurnStarted, Active);
		FCombatantState& Current = Combatants[Active];
		if (Current.Setup.Side == EBattleSide::Party)
		{
			Current.bDefending = false;
			Phase = EBattlePhase::AwaitingCommand;
			return;
		}
		RunEnemyTurn(Active);
	}
}

void FBattleSimulation::RunEnemyTurn(int32 EnemyIndex)
{
	FCombatantState& Enemy = Combatants[EnemyIndex];
	const EEnemyAction Action = FBattleEnemyBrain::ChooseAction(Enemy.Setup.Behavior, Stream);
	FBattleEvent& Chosen = Emit(EBattleEventType::EnemyActionChosen, EnemyIndex);
	Chosen.Index = static_cast<int32>(Action);

	if (Action == EEnemyAction::Buff)
	{
		Enemy.BuffTurnsRemaining = BattleRules::EnemyBuffTurns;
		Emit(EBattleEventType::EnemyBuffed, EnemyIndex, INDEX_NONE, BattleRules::EnemyBuffTurns);
		return;
	}

	const int32 Target = FBattleEnemyBrain::ChooseTarget(LivingIndices(EBattleSide::Party), Stream);
	if (Target != INDEX_NONE)
	{
		ApplyDamage(EnemyIndex, Target, ComputeDamage(EnemyIndex, Target, FBattleEnemyBrain::MoveMultiplier(Action), 1.0f));
	}
	if (Enemy.BuffTurnsRemaining > 0)
	{
		--Enemy.BuffTurnsRemaining;
	}
	CheckBattleEnd();
}

void FBattleSimulation::EndPartyTurn(bool bCountAscensionTurn)
{
	FCombatantState& Current = Combatants[Active];
	if (bCountAscensionTurn && Current.IsAscended())
	{
		--Current.AscendedTurnsRemaining;
		if (!Current.IsAscended())
		{
			Emit(EBattleEventType::AscensionEnded, Active);
		}
	}
	if (CheckBattleEnd())
	{
		return;
	}
	BeginNextTurn();
}
```

- [ ] **Step 7: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.Simulation.Flow`
Expected: `PASS: all 'Ascendant.BattleCore.Simulation.Flow' tests passed`

- [ ] **Step 8: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add battle simulation with turn flow, defend, enemy turns and defeat"
```

---

### Task 11: Simulation — Chain Strike integration, Spirit, mastery, Counter Beat, victory

**Files:**
- Modify: `Source/BattleCore/Private/BattleSimulation.cpp` (replace the `Attack`, `StrikePress`, `AdvanceTime` stubs; append five private functions)
- Test: `Source/BattleCore/Private/Tests/BattleSimulationChainTests.cpp`

**Interfaces:**
- Consumes: Task 10 simulation internals; `FChainStrikeRun`, `FAscendedStrikeRun`, `FBattleMastery`, `FBattleEnemyBrain::RollCounter/ChooseCounterBeat`.
- Produces: working `Attack`, `StrikePress`, `AdvanceTime`; private `AddSpirit`, `ProcessChainJudgements`, `FinishChainStrike`, `ProcessDialJudgements`, `FinishAscendedStrike` (the dial pair becomes reachable once Task 12 enables `Ascend`).

- [ ] **Step 1: Write the failing tests**

`Source/BattleCore/Private/Tests/BattleSimulationChainTests.cpp`:
```cpp
#include "BattleSimulation.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "Tests/BattleSimTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSimulationChainSpec, "Ascendant.BattleCore.Simulation.Chain", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSimulationChainSpec)

void FBattleSimulationChainSpec::Define()
{
	using namespace BattleTestFixtures;
	using namespace BattleSimTestHelpers;

	It(TEXT("rejects timed input outside a strike"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		TestTrue(TEXT("press"), Sim.StrikePress(0.5) == ECommandResult::WrongPhase);
		TestTrue(TEXT("advance"), Sim.AdvanceTime(0.5) == ECommandResult::WrongPhase);
	});

	It(TEXT("rejects invalid attack targets without changing state"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		Sim.ConsumeEvents();
		TestTrue(TEXT("ally"), Sim.Attack(0) == ECommandResult::InvalidTarget);
		TestTrue(TEXT("out of range"), Sim.Attack(99) == ECommandResult::InvalidTarget);
		TestTrue(TEXT("negative"), Sim.Attack(-1) == ECommandResult::InvalidTarget);
		TestTrue(TEXT("still awaiting"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
		TestEqual(TEXT("no events"), Sim.ConsumeEvents().Num(), 0);
	});

	It(TEXT("deals damage and builds Spirit on a perfect chain"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		Sim.ConsumeEvents();
		TestTrue(TEXT("attack ok"), Sim.Attack(1) == ECommandResult::Ok);
		TestTrue(TEXT("chain phase"), Sim.GetPhase() == EBattlePhase::ChainStrike);
		PressPerfectChain(Sim);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();

		const TArray<FBattleEvent> Beats = FilterEvents(Events, EBattleEventType::BeatJudged);
		TestEqual(TEXT("three beats"), Beats.Num(), 3);
		for (const FBattleEvent& Beat : Beats)
		{
			TestTrue(TEXT("perfect"), Beat.BeatResult == EBeatResult::Perfect);
		}

		const TArray<FBattleEvent> Hits = Events.FilterByPredicate([](const FBattleEvent& Event)
		{
			return Event.Type == EBattleEventType::DamageDealt && Event.Source == 0 && Event.Target == 1;
		});
		TestEqual(TEXT("three hits"), Hits.Num(), 3);
		for (const FBattleEvent& Hit : Hits)
		{
			TestTrue(TEXT("perfect damage 29..36"), Hit.Amount >= 29 && Hit.Amount <= 36);
		}

		TestEqual(TEXT("spirit"), Sim.GetCombatant(0).Spirit, 45);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::ChainStrikeEnded);
		TestTrue(TEXT("ended complete"), EndedIndex != INDEX_NONE && Events[EndedIndex].bFlag && Events[EndedIndex].Amount == 3);
		TestEqual(TEXT("completion counted"), Sim.GetCombatant(0).ChainStrikeCompletions, 1);
		TestTrue(TEXT("next command"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
	});

	It(TEXT("ends the chain on a missed beat"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		Sim.ConsumeEvents();
		Sim.Attack(1);
		Sim.StrikePress(0.5);
		Sim.StrikePress(1.3);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const TArray<FBattleEvent> Beats = FilterEvents(Events, EBattleEventType::BeatJudged);
		TestTrue(TEXT("miss on beat 1"), Beats.Num() == 2 && Beats[1].BeatResult == EBeatResult::Miss && Beats[1].Index == 1);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::ChainStrikeEnded);
		TestTrue(TEXT("incomplete, one landed"), EndedIndex != INDEX_NONE && !Events[EndedIndex].bFlag && Events[EndedIndex].Amount == 1);
		TestEqual(TEXT("spirit from one perfect"), Sim.GetCombatant(0).Spirit, 15);
		TestEqual(TEXT("no completion"), Sim.GetCombatant(0).ChainStrikeCompletions, 0);
	});

	It(TEXT("misses beats when time runs out"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		Sim.ConsumeEvents();
		Sim.Attack(1);
		Sim.StrikePress(0.5);
		TestTrue(TEXT("advance ok"), Sim.AdvanceTime(1.2) == ECommandResult::Ok);
		const TArray<FBattleEvent> Beats = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::BeatJudged);
		TestTrue(TEXT("expired beat 1"), Beats.Num() == 2 && Beats[1].BeatResult == EBeatResult::Miss && Beats[1].Index == 1);
		TestTrue(TEXT("back to commands"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
	});

	It(TEXT("auto-strikes with the accessibility setting"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Settings.bAutoStrike = true;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		Sim.AdvanceTime(5.0);
		const TArray<FBattleEvent> Beats = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::BeatJudged);
		TestEqual(TEXT("three beats"), Beats.Num(), 3);
		for (const FBattleEvent& Beat : Beats)
		{
			TestTrue(TEXT("good"), Beat.BeatResult == EBeatResult::Good);
		}
		TestEqual(TEXT("spirit"), Sim.GetCombatant(0).Spirit, 30);
	});

	It(TEXT("levels up mastery on the tenth completion"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrikeCompletions = 9;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		PressPerfectChain(Sim);
		const TArray<FBattleEvent> LevelUps = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::MasteryLevelUp);
		TestTrue(TEXT("level 2"), LevelUps.Num() == 1 && LevelUps[0].Amount == 2 && LevelUps[0].Source == 0);
		TestEqual(TEXT("completions"), Sim.GetCombatant(0).ChainStrikeCompletions, 10);
	});

	It(TEXT("applies the mastery bonus to Spirit"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrikeCompletions = 25;
		BattleSetup.Settings.bAutoStrike = true;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.Attack(1);
		Sim.AdvanceTime(5.0);
		TestEqual(TEXT("3 x 12"), Sim.GetCombatant(0).Spirit, 36);
	});

	It(TEXT("caps Spirit at 100"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Stats.MaxHP = 5000;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		ChargeSpirit(Sim, 1);
		TestEqual(TEXT("capped"), Sim.GetCombatant(0).Spirit, 100);
		const TArray<FBattleEvent> Changes = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::SpiritChanged);
		TestTrue(TEXT("last change is 100"), Changes.Num() > 0 && Changes.Last().Amount == 100);
	});

	It(TEXT("punishes a missed counter beat"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Behavior.CounterChance = 1.0f;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		const TArray<FBattleEvent> Opening = Sim.ConsumeEvents();
		const int32 ScheduledIndex = FindFirst(Opening, EBattleEventType::CounterBeatScheduled);
		if (!TestTrue(TEXT("counter scheduled"), ScheduledIndex != INDEX_NONE))
		{
			return;
		}
		const int32 CounterBeat = Opening[ScheduledIndex].Index;
		TestTrue(TEXT("never first beat"), CounterBeat >= 1 && CounterBeat <= 2);

		for (int32 Beat = 0; Beat < CounterBeat; ++Beat)
		{
			Sim.StrikePress(0.5 + 0.5 * static_cast<double>(Beat));
		}
		Sim.AdvanceTime(0.5 + 0.5 * static_cast<double>(CounterBeat) + 0.2);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();

		const int32 MissIndex = Events.IndexOfByPredicate([](const FBattleEvent& Event)
		{
			return Event.Type == EBattleEventType::BeatJudged && Event.bFlag && Event.BeatResult == EBeatResult::Miss;
		});
		if (!TestTrue(TEXT("counter missed"), MissIndex != INDEX_NONE && MissIndex + 1 < Events.Num()))
		{
			return;
		}
		const FBattleEvent& Counter = Events[MissIndex + 1];
		TestTrue(TEXT("enemy counter-attacks the striker"),
			Counter.Type == EBattleEventType::DamageDealt && Counter.Source == 1 && Counter.Target == 0);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::ChainStrikeEnded);
		TestTrue(TEXT("incomplete"), EndedIndex != INDEX_NONE && !Events[EndedIndex].bFlag);
	});

	It(TEXT("continues normally after a hit counter beat"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Behavior.CounterChance = 1.0f;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		PressPerfectChain(Sim);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::ChainStrikeEnded);
		TestTrue(TEXT("complete"), EndedIndex != INDEX_NONE && Events[EndedIndex].bFlag);
		for (int32 Index = 0; Index < EndedIndex; ++Index)
		{
			TestFalse(TEXT("no counter damage"), Events[Index].Type == EBattleEventType::DamageDealt && Events[Index].Target == 0);
		}
	});

	It(TEXT("wins when the last enemy falls"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Stats.MaxHP = 1;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		PressPerfectChain(Sim);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		TestTrue(TEXT("victory"), Sim.GetPhase() == EBattlePhase::Victory);
		const TArray<FBattleEvent> Wins = FilterEvents(Events, EBattleEventType::Victory);
		TestTrue(TEXT("xp"), Wins.Num() == 1 && Wins[0].Amount == 10);
		TestEqual(TEXT("enemy defeated once"), CountEvents(Events, EBattleEventType::CombatantDefeated), 1);
		TestTrue(TEXT("defend rejected"), Sim.Defend() == ECommandResult::WrongPhase);
		TestTrue(TEXT("attack rejected"), Sim.Attack(1) == ECommandResult::WrongPhase);
	});
}

#endif
```

- [ ] **Step 2: Run to verify it fails**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.Simulation.Chain`
Expected: build succeeds; tests FAIL (e.g. `attack ok` false because `Attack` is a stub), script prints `FAIL`.

- [ ] **Step 3: Replace the three stubs in `BattleSimulation.cpp`**

Replace the stub bodies of `Attack`, `StrikePress` and `AdvanceTime` with:
```cpp
ECommandResult FBattleSimulation::Attack(int32 TargetIndex)
{
	if (Phase != EBattlePhase::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}
	if (!Combatants.IsValidIndex(TargetIndex)
		|| Combatants[TargetIndex].Setup.Side != EBattleSide::Enemy
		|| !Combatants[TargetIndex].IsAlive())
	{
		return ECommandResult::InvalidTarget;
	}

	const FCombatantState& Attacker = Combatants[Active];
	const FTimingSettings Timing = MakeTimingSettings();
	StrikeTarget = TargetIndex;

	if (Attacker.IsAscended())
	{
		DialRun.Emplace(Attacker.Setup.AscendedStrike, Timing, Settings.bAutoStrike);
		Phase = EBattlePhase::AscendedStrike;
		Emit(EBattleEventType::AscendedStrikeBegan, Active, TargetIndex, Attacker.Setup.AscendedStrike.MaxPresses);
		return ECommandResult::Ok;
	}

	int32 CounterBeat = INDEX_NONE;
	if (FBattleEnemyBrain::RollCounter(Combatants[TargetIndex].Setup.Behavior, Stream))
	{
		CounterBeat = FBattleEnemyBrain::ChooseCounterBeat(Attacker.Setup.ChainStrike.Beats.Num(), Stream);
	}
	ChainRun.Emplace(Attacker.Setup.ChainStrike, Timing, Settings.bAutoStrike, CounterBeat);
	bCounterPending = false;
	Phase = EBattlePhase::ChainStrike;
	Emit(EBattleEventType::ChainStrikeBegan, Active, TargetIndex, Attacker.Setup.ChainStrike.Beats.Num());
	if (CounterBeat != INDEX_NONE)
	{
		FBattleEvent& Scheduled = Emit(EBattleEventType::CounterBeatScheduled, TargetIndex, Active);
		Scheduled.Index = CounterBeat;
	}
	return ECommandResult::Ok;
}
```
```cpp
ECommandResult FBattleSimulation::StrikePress(double Time)
{
	if (Phase == EBattlePhase::ChainStrike)
	{
		const TOptional<FBeatJudgement> Judgement = ChainRun->Press(Time);
		if (Judgement.IsSet())
		{
			ProcessChainJudgements({ Judgement.GetValue() });
		}
		if (ChainRun->IsFinished())
		{
			FinishChainStrike();
		}
		return ECommandResult::Ok;
	}
	if (Phase == EBattlePhase::AscendedStrike)
	{
		const TOptional<FDialJudgement> Judgement = DialRun->Press(Time);
		if (Judgement.IsSet())
		{
			ProcessDialJudgements({ Judgement.GetValue() });
		}
		if (DialRun->IsFinished())
		{
			FinishAscendedStrike();
		}
		return ECommandResult::Ok;
	}
	return ECommandResult::WrongPhase;
}
```
```cpp
ECommandResult FBattleSimulation::AdvanceTime(double Time)
{
	if (Phase == EBattlePhase::ChainStrike)
	{
		ProcessChainJudgements(ChainRun->Tick(Time));
		if (ChainRun->IsFinished())
		{
			FinishChainStrike();
		}
		return ECommandResult::Ok;
	}
	if (Phase == EBattlePhase::AscendedStrike)
	{
		ProcessDialJudgements(DialRun->Tick(Time));
		if (DialRun->IsFinished())
		{
			FinishAscendedStrike();
		}
		return ECommandResult::Ok;
	}
	return ECommandResult::WrongPhase;
}
```

- [ ] **Step 4: Append the strike-resolution functions to `BattleSimulation.cpp`**

```cpp
void FBattleSimulation::AddSpirit(int32 Index, int32 Amount)
{
	FCombatantState& Hero = Combatants[Index];
	if (Amount <= 0 || Hero.IsAscended())
	{
		return;
	}
	const int32 NewSpirit = FMath::Min(BattleRules::MaxSpirit, Hero.Spirit + Amount);
	if (NewSpirit != Hero.Spirit)
	{
		Hero.Spirit = NewSpirit;
		Emit(EBattleEventType::SpiritChanged, Index, INDEX_NONE, NewSpirit);
	}
}

void FBattleSimulation::ProcessChainJudgements(const TArray<FBeatJudgement>& Judgements)
{
	for (const FBeatJudgement& Judgement : Judgements)
	{
		FBattleEvent& Judged = Emit(EBattleEventType::BeatJudged, Active, StrikeTarget);
		Judged.BeatResult = Judgement.Result;
		Judged.bFlag = Judgement.bCounterBeat;
		Judged.Index = Judgement.BeatIndex;

		if (Judgement.Result == EBeatResult::Miss)
		{
			bCounterPending = Judgement.bCounterBeat;
			continue;
		}

		const FCombatantState& Attacker = Combatants[Active];
		const FBeatDefinition& Beat = Attacker.Setup.ChainStrike.Beats[Judgement.BeatIndex];
		const int32 Level = FBattleMastery::LevelForCompletions(Attacker.ChainStrikeCompletions);
		const float MoveMultiplier = Beat.DamageMultiplier * (1.0f + FBattleMastery::BonusForLevel(Level));
		const float QualityMultiplier = (Judgement.Result == EBeatResult::Perfect)
			? BattleRules::PerfectQualityMultiplier
			: BattleRules::GoodQualityMultiplier;

		if (Combatants[StrikeTarget].IsAlive())
		{
			ApplyDamage(Active, StrikeTarget, ComputeDamage(Active, StrikeTarget, MoveMultiplier, QualityMultiplier));
		}
		AddSpirit(Active, FBattleMastery::SpiritForBeat(Beat.SpiritGain, Judgement.Result, Level));
	}
}

void FBattleSimulation::FinishChainStrike()
{
	const bool bComplete = ChainRun->IsComplete();
	const int32 Landed = ChainRun->NumLanded();

	if (bCounterPending && Combatants[StrikeTarget].IsAlive() && Combatants[Active].IsAlive())
	{
		ApplyDamage(StrikeTarget, Active,
			ComputeDamage(StrikeTarget, Active, BattleRules::EnemyBasicMultiplier, BattleRules::GoodQualityMultiplier));
	}

	FBattleEvent& Ended = Emit(EBattleEventType::ChainStrikeEnded, Active, StrikeTarget, Landed);
	Ended.bFlag = bComplete;

	if (bComplete)
	{
		FCombatantState& Attacker = Combatants[Active];
		const int32 OldLevel = FBattleMastery::LevelForCompletions(Attacker.ChainStrikeCompletions);
		++Attacker.ChainStrikeCompletions;
		const int32 NewLevel = FBattleMastery::LevelForCompletions(Attacker.ChainStrikeCompletions);
		if (NewLevel > OldLevel)
		{
			Emit(EBattleEventType::MasteryLevelUp, Active, INDEX_NONE, NewLevel);
		}
	}

	ChainRun.Reset();
	bCounterPending = false;
	StrikeTarget = INDEX_NONE;
	EndPartyTurn(true);
}

void FBattleSimulation::ProcessDialJudgements(const TArray<FDialJudgement>& Judgements)
{
	for (const FDialJudgement& Judgement : Judgements)
	{
		FBattleEvent& Judged = Emit(EBattleEventType::DialJudged, Active, StrikeTarget);
		Judged.bFlag = Judgement.bHit;
		Judged.Index = Judgement.PressIndex;

		if (Judgement.bHit && Combatants[StrikeTarget].IsAlive())
		{
			const float MoveMultiplier = Combatants[Active].Setup.AscendedStrike.MoveMultiplier;
			ApplyDamage(Active, StrikeTarget, ComputeDamage(Active, StrikeTarget, MoveMultiplier, BattleRules::GoodQualityMultiplier));
		}
	}
}

void FBattleSimulation::FinishAscendedStrike()
{
	Emit(EBattleEventType::AscendedStrikeEnded, Active, StrikeTarget, DialRun->NumHits());
	DialRun.Reset();
	StrikeTarget = INDEX_NONE;
	EndPartyTurn(true);
}
```

- [ ] **Step 5: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.Simulation`
Expected: `PASS: all 'Ascendant.BattleCore.Simulation' tests passed` (Flow + Chain).

- [ ] **Step 6: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): integrate Chain Strikes, Spirit, mastery, counter beats and victory"
```

---

### Task 12: Simulation — Ascension and Ascended Strike

**Files:**
- Modify: `Source/BattleCore/Private/BattleSimulation.cpp` (replace the `Ascend` stub)
- Test: `Source/BattleCore/Private/Tests/BattleSimulationAscensionTests.cpp`

**Interfaces:**
- Consumes: Task 11 `Attack` ascended branch, `ProcessDialJudgements`, `FinishAscendedStrike`; helpers `ChargeSpirit`, `PressPerfectDial`.
- Produces: working `Ascend()` (consumes the turn; grants `BattleRules::AscensionTurns` Ascended turns that are counted down by later party turns).

- [ ] **Step 1: Write the failing tests**

`Source/BattleCore/Private/Tests/BattleSimulationAscensionTests.cpp`:
```cpp
#include "BattleSimulation.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "Tests/BattleSimTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSimulationAscensionSpec, "Ascendant.BattleCore.Simulation.Ascension", BATTLECORE_TEST_FLAGS)
	FBattleSimulation Sim;
END_DEFINE_SPEC(FBattleSimulationAscensionSpec)

void FBattleSimulationAscensionSpec::Define()
{
	using namespace BattleTestFixtures;
	using namespace BattleSimTestHelpers;

	BeforeEach([this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Stats.MaxHP = 5000;
		Sim = FBattleSimulation();
		Sim.Start(BattleSetup);
	});

	It(TEXT("refuses to Ascend without full Spirit"), [this]()
	{
		TestTrue(TEXT("not full"), Sim.Ascend() == ECommandResult::SpiritNotFull);
		TestTrue(TEXT("still awaiting"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
	});

	It(TEXT("Ascends with full Spirit and spends the turn"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.ConsumeEvents();
		TestTrue(TEXT("ascend ok"), Sim.Ascend() == ECommandResult::Ok);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const int32 AscendedIndex = FindFirst(Events, EBattleEventType::Ascended);
		TestTrue(TEXT("ascended for 3 turns"), AscendedIndex != INDEX_NONE && Events[AscendedIndex].Amount == 3);
		TestTrue(TEXT("spirit spent"), CountEvents(Events, EBattleEventType::SpiritChanged) == 1 && Sim.GetCombatant(0).Spirit == 0);
		TestTrue(TEXT("turn passed"), FindFirst(Events, EBattleEventType::TurnStarted, AscendedIndex) != INDEX_NONE);
		TestEqual(TEXT("turns remaining"), Sim.GetCombatant(0).AscendedTurnsRemaining, 3);
	});

	It(TEXT("rejects a second Ascension while Ascended"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.Ascend();
		TestTrue(TEXT("already"), Sim.Ascend() == ECommandResult::AlreadyAscended);
	});

	It(TEXT("replaces Attack with the Ascended Strike"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.Ascend();
		Sim.ConsumeEvents();
		TestTrue(TEXT("attack ok"), Sim.Attack(1) == ECommandResult::Ok);
		TestTrue(TEXT("dial phase"), Sim.GetPhase() == EBattlePhase::AscendedStrike);
		PressPerfectDial(Sim);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();

		const int32 BeganIndex = FindFirst(Events, EBattleEventType::AscendedStrikeBegan);
		TestTrue(TEXT("began with 5 presses"), BeganIndex != INDEX_NONE && Events[BeganIndex].Amount == 5);
		const TArray<FBattleEvent> Dials = FilterEvents(Events, EBattleEventType::DialJudged);
		TestEqual(TEXT("five dial judgements"), Dials.Num(), 5);
		for (const FBattleEvent& Dial : Dials)
		{
			TestTrue(TEXT("hit"), Dial.bFlag);
		}
		const TArray<FBattleEvent> Hits = Events.FilterByPredicate([](const FBattleEvent& Event)
		{
			return Event.Type == EBattleEventType::DamageDealt && Event.Source == 0;
		});
		TestEqual(TEXT("five hits"), Hits.Num(), 5);
		for (const FBattleEvent& Hit : Hits)
		{
			TestTrue(TEXT("ascended damage 28..34"), Hit.Amount >= 28 && Hit.Amount <= 34);
		}
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::AscendedStrikeEnded);
		TestTrue(TEXT("ended with 5 hits"), EndedIndex != INDEX_NONE && Events[EndedIndex].Amount == 5);
		TestEqual(TEXT("no Spirit while Ascended"), Sim.GetCombatant(0).Spirit, 0);
	});

	It(TEXT("ends the Ascended Strike on a miss"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.Ascend();
		Sim.ConsumeEvents();
		Sim.Attack(1);
		Sim.StrikePress(0.5);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const TArray<FBattleEvent> Dials = FilterEvents(Events, EBattleEventType::DialJudged);
		TestTrue(TEXT("one miss"), Dials.Num() == 1 && !Dials[0].bFlag);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::AscendedStrikeEnded);
		TestTrue(TEXT("zero hits"), EndedIndex != INDEX_NONE && Events[EndedIndex].Amount == 0);
	});

	It(TEXT("lasts three hero turns"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.Ascend();
		Sim.Defend();
		Sim.Defend();
		TestEqual(TEXT("one turn left"), Sim.GetCombatant(0).AscendedTurnsRemaining, 1);
		Sim.ConsumeEvents();
		Sim.Defend();
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::AscensionEnded);
		TestTrue(TEXT("ascension ended"), EndedIndex != INDEX_NONE && Events[EndedIndex].Source == 0);
		TestFalse(TEXT("back to normal"), Sim.GetCombatant(0).IsAscended());
	});

	It(TEXT("boosts Defense while Ascended"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.Ascend();
		TArray<FBattleEvent> Log = Sim.ConsumeEvents();
		for (int32 Guard = 0; Guard < 6 && Sim.GetCombatant(0).IsAscended(); ++Guard)
		{
			Sim.Attack(1);
			Sim.StrikePress(0.5);
			Log.Append(Sim.ConsumeEvents());
		}
		const int32 EndedIndex = FindFirst(Log, EBattleEventType::AscensionEnded);
		const int32 Limit = (EndedIndex == INDEX_NONE) ? Log.Num() : EndedIndex;
		int32 EnemyHits = 0;
		for (int32 Index = 0; Index < Limit; ++Index)
		{
			const FBattleEvent& Event = Log[Index];
			if (Event.Type == EBattleEventType::DamageDealt && Event.Source == 1 && Event.Target == 0)
			{
				++EnemyHits;
				TestTrue(TEXT("defense 15 -> 5..6 damage"), Event.Amount >= 5 && Event.Amount <= 6);
			}
		}
		TestTrue(TEXT("enemy attacked while Ascended"), EnemyHits >= 1);
	});
}

#endif
```

- [ ] **Step 2: Run to verify it fails**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.Simulation.Ascension`
Expected: build succeeds; tests FAIL (`ascend ok` false — `Ascend` is a stub).

- [ ] **Step 3: Replace the `Ascend` stub in `BattleSimulation.cpp`**

```cpp
ECommandResult FBattleSimulation::Ascend()
{
	if (Phase != EBattlePhase::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}
	FCombatantState& Hero = Combatants[Active];
	if (Hero.IsAscended())
	{
		return ECommandResult::AlreadyAscended;
	}
	if (Hero.Spirit < BattleRules::MaxSpirit)
	{
		return ECommandResult::SpiritNotFull;
	}

	Hero.Spirit = 0;
	Emit(EBattleEventType::SpiritChanged, Active, INDEX_NONE, 0);
	Hero.AscendedTurnsRemaining = BattleRules::AscensionTurns;
	Emit(EBattleEventType::Ascended, Active, INDEX_NONE, BattleRules::AscensionTurns);

	EndPartyTurn(false); // the transformation turn does not count toward the Ascended turns
	return ECommandResult::Ok;
}
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.Simulation`
Expected: `PASS: all 'Ascendant.BattleCore.Simulation' tests passed` (Flow + Chain + Ascension).

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore
git commit -m "feat(battle): add Ascension transformation and Ascended Strike integration"
```

---

### Task 13: Scripted full battle, determinism, performance budget, spec sync

**Files:**
- Test: `Source/BattleCore/Private/Tests/BattleScriptedBattleTests.cpp`
- Modify: `docs/superpowers/specs/2026-12-05-battle-system-design.md`

**Interfaces:**
- Consumes: full `FBattleSimulation` API; helpers `PressPerfectChain`, `PressPerfectDial`, `CountEvents`, `FilterEvents`.
- Produces: regression suite proving a complete 3v3 battle resolves to Victory deterministically within the 0.1 ms/command budget.

- [ ] **Step 1: Write the scripted battle tests**

`Source/BattleCore/Private/Tests/BattleScriptedBattleTests.cpp`:
```cpp
#include "BattleSimulation.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "Tests/BattleSimTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BattleScriptedTests
{
	FBattleSetup MakeScriptedSetup(int32 Seed)
	{
		using namespace BattleTestFixtures;
		FBattleSetup BattleSetup;
		BattleSetup.Settings.Seed = Seed;

		const TCHAR* HeroIds[] = { TEXT("Vanguard"), TEXT("Warden"), TEXT("Seer") };
		const int32 HeroSpeeds[] = { 12, 10, 8 };
		for (int32 HeroIndex = 0; HeroIndex < 3; ++HeroIndex)
		{
			FCombatantSetup Hero = MakeHero(FName(HeroIds[HeroIndex]), HeroSpeeds[HeroIndex]);
			Hero.Stats.MaxHP = 300;
			Hero.Stats.Defense = 12;
			BattleSetup.Combatants.Add(Hero);
		}

		FCombatantSetup Grunt = MakeEnemy(FName(TEXT("Grunt")));
		Grunt.Stats = FCombatantStats{ 600, 18, 5, 9 };
		Grunt.XPReward = 10;
		BattleSetup.Combatants.Add(Grunt);

		FCombatantSetup Brute = MakeEnemy(FName(TEXT("Brute")));
		Brute.Stats = FCombatantStats{ 900, 24, 8, 6 };
		Brute.Behavior.BasicWeight = 0.6f;
		Brute.Behavior.StrongWeight = 0.4f;
		Brute.XPReward = 20;
		BattleSetup.Combatants.Add(Brute);

		FCombatantSetup Trickster = MakeEnemy(FName(TEXT("Trickster")));
		Trickster.Stats = FCombatantStats{ 500, 16, 4, 11 };
		Trickster.Behavior.BasicWeight = 0.6f;
		Trickster.Behavior.BuffWeight = 0.4f;
		Trickster.Behavior.CounterChance = 0.25f;
		Trickster.XPReward = 15;
		BattleSetup.Combatants.Add(Trickster);

		return BattleSetup;
	}

	/** Policy: Ascend when Spirit is full, otherwise strike the first living enemy with perfect timing. */
	int32 RunScriptedBattle(int32 Seed, TArray<FBattleEvent>& OutEvents, EBattlePhase& OutPhase)
	{
		using namespace BattleSimTestHelpers;
		FBattleSimulation Sim;
		Sim.Start(MakeScriptedSetup(Seed));
		OutEvents = Sim.ConsumeEvents();
		int32 Calls = 1;

		for (int32 Guard = 0; Guard < 1000 && !Sim.IsOver(); ++Guard)
		{
			const FCombatantState& Hero = Sim.GetCombatant(Sim.GetActiveCombatant());
			if (!Hero.IsAscended() && Hero.Spirit >= BattleRules::MaxSpirit)
			{
				Sim.Ascend();
				++Calls;
			}
			else
			{
				int32 Target = INDEX_NONE;
				for (int32 Index = 0; Index < Sim.NumCombatants(); ++Index)
				{
					const FCombatantState& Candidate = Sim.GetCombatant(Index);
					if (Candidate.Setup.Side == EBattleSide::Enemy && Candidate.IsAlive())
					{
						Target = Index;
						break;
					}
				}
				Sim.Attack(Target);
				++Calls;
				if (Sim.GetPhase() == EBattlePhase::ChainStrike)
				{
					Calls += PressPerfectChain(Sim);
				}
				else if (Sim.GetPhase() == EBattlePhase::AscendedStrike)
				{
					Calls += PressPerfectDial(Sim);
				}
			}
			OutEvents.Append(Sim.ConsumeEvents());
		}
		OutPhase = Sim.GetPhase();
		return Calls;
	}

	bool SameEvent(const FBattleEvent& A, const FBattleEvent& B)
	{
		return A.Type == B.Type && A.Source == B.Source && A.Target == B.Target && A.Amount == B.Amount
			&& A.BeatResult == B.BeatResult && A.bFlag == B.bFlag && A.Index == B.Index;
	}
}

BEGIN_DEFINE_SPEC(FBattleScriptedBattleSpec, "Ascendant.BattleCore.ScriptedBattle", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleScriptedBattleSpec)

void FBattleScriptedBattleSpec::Define()
{
	using namespace BattleScriptedTests;
	using namespace BattleSimTestHelpers;

	It(TEXT("wins a full three-versus-three battle with perfect inputs"), [this]()
	{
		TArray<FBattleEvent> Events;
		EBattlePhase FinalPhase = EBattlePhase::NotStarted;
		RunScriptedBattle(2026, Events, FinalPhase);

		TestTrue(TEXT("victory"), FinalPhase == EBattlePhase::Victory);
		TestTrue(TEXT("at least one Ascension"), CountEvents(Events, EBattleEventType::Ascended) >= 1);
		const TArray<FBattleEvent> Wins = FilterEvents(Events, EBattleEventType::Victory);
		TestTrue(TEXT("total XP 45"), Wins.Num() == 1 && Wins[0].Amount == 45);
		for (int32 EnemyIndex = 3; EnemyIndex < 6; ++EnemyIndex)
		{
			const int32 Defeats = Events.FilterByPredicate([EnemyIndex](const FBattleEvent& Event)
			{
				return Event.Type == EBattleEventType::CombatantDefeated && Event.Target == EnemyIndex;
			}).Num();
			TestEqual(TEXT("each enemy defeated exactly once"), Defeats, 1);
		}
	});

	It(TEXT("is deterministic for a given seed"), [this]()
	{
		TArray<FBattleEvent> First;
		TArray<FBattleEvent> Second;
		EBattlePhase FirstPhase = EBattlePhase::NotStarted;
		EBattlePhase SecondPhase = EBattlePhase::NotStarted;
		RunScriptedBattle(7, First, FirstPhase);
		RunScriptedBattle(7, Second, SecondPhase);
		if (!TestEqual(TEXT("same event count"), First.Num(), Second.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < First.Num(); ++Index)
		{
			if (!SameEvent(First[Index], Second[Index]))
			{
				AddError(FString::Printf(TEXT("events diverge at index %d"), Index));
				return;
			}
		}
		TestTrue(TEXT("same outcome"), FirstPhase == SecondPhase);
	});

	It(TEXT("processes commands within the 0.1 ms budget"), [this]()
	{
		int32 TotalCalls = 0;
		const double StartSeconds = FPlatformTime::Seconds();
		for (int32 Seed = 0; Seed < 50; ++Seed)
		{
			TArray<FBattleEvent> Events;
			EBattlePhase FinalPhase = EBattlePhase::NotStarted;
			TotalCalls += RunScriptedBattle(Seed, Events, FinalPhase);
			if (FinalPhase != EBattlePhase::Victory && FinalPhase != EBattlePhase::Defeat)
			{
				AddError(FString::Printf(TEXT("seed %d did not finish"), Seed));
			}
		}
		const double ElapsedMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
		const double MsPerCall = ElapsedMs / static_cast<double>(FMath::Max(1, TotalCalls));
		AddInfo(FString::Printf(TEXT("%d calls, %.4f ms per call"), TotalCalls, MsPerCall));
		TestTrue(TEXT("under 0.1 ms per call"), MsPerCall < 0.1);
	});
}

#endif
```

- [ ] **Step 2: Run the scripted tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore.ScriptedBattle`
Expected: `PASS: all 'Ascendant.BattleCore.ScriptedBattle' tests passed`. (These tests exercise already-built behaviour; if any fails, debug with superpowers:systematic-debugging before changing rules.)

- [ ] **Step 3: Sync the spec with decisions made during planning**

In `docs/superpowers/specs/2026-12-05-battle-system-design.md`:

Replace:
```
- **Input:** commands (`SelectAttack(ChainStrikeId, Target)`, `Defend`, `Ascend`, `StrikePress(TimeSeconds)`, `PresentationFinished`).
```
with:
```
- **Input:** commands (`Attack(Target)`, `Defend`, `Ascend`, `StrikePress(TimeSeconds)`, `AdvanceTime(TimeSeconds)`). Enemy turns resolve instantly inside the core; the core never waits for presentation.
```

Replace:
```
- After each event's presentation completes, sends `PresentationFinished`. A safety timeout auto-advances if presentation never reports back.
```
with:
```
- Plays queued events one at a time; each event's presentation signals completion to the director (not the core). A safety timeout auto-advances if presentation never reports back. Strike time starts when the `ChainStrikeBegan`/`AscendedStrikeBegan` presentation starts.
```

Replace:
```
- Ascend consumes 100 Spirit; transformed for 3 of that hero's turns: +stat boost (ATK/DEF ×1.5), Attack becomes **Ascended Strike**.
```
with:
```
- Ascend consumes 100 Spirit and the hero's current turn; the hero is then transformed for their next 3 turns: +stat boost (ATK/DEF ×1.5), Attack becomes **Ascended Strike**.
```

Replace:
```
- Each combatant accumulates initiative by `Speed` per tick; acts upon reaching a threshold of 100 (then reduced by 100). Faster units may act twice before slower ones. Ties broken by higher Speed, then party before enemies, then slot index.
```
with:
```
- Each combatant accumulates initiative by `Speed` per tick; acts upon reaching a threshold of 100 (then reduced by 100). Faster units may act twice before slower ones. When several are ready: highest initiative first, then higher Speed, then party before enemies, then lower slot index.
```

Replace:
```
- **Unit tests** (UE Automation, run headless via command line) for BattleCore:
```
with:
```
- **Unit tests** (UE Automation Specs, run headless via `scripts/test.sh`, which launches `UnrealEditor-Cmd -game` because editor-mode headless runs crash in UE 5.8.4) for BattleCore:
```

- [ ] **Step 4: Run the whole suite**

Run: `scripts/build.sh && scripts/test.sh`
Expected: `PASS: all 'Ascendant' tests passed`

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore docs/superpowers/specs/2026-12-05-battle-system-design.md
git commit -m "test(battle): add scripted 3v3 battle, determinism and perf budget; sync spec"
```

---

## After This Plan

Plan 2 (presentation, milestones 4–6 of the spec) will be written once Plan 1 is merged: `ABattleDirector` event playback, grey-box arena and camera rig, UMG command menu / HP-SP bars / turn strip / ring and dial prompts, Enhanced Input wiring with input-latency calibration, and DataAsset-driven heroes/enemies converting to `FBattleSetup`.
