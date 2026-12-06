# Combat Audio & VFX Juice (Slice 2A) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add rhythmic combat audio (pre-beat anticipation cues, Counter Beat warnings, rising-pitch combo impacts, calibration ticks), 3-stem dynamic battle music, Niagara burst/aura VFX, in-battle audio Options, and reproducible starter `.wav` + Niagara assets to the Ascendant battle prototype.

**Architecture:** Pure-C++ `UObject`-free planners (`FBattleAudioCuePlanner`, `FBattleVfxCuePlanner`) compute sound cues, combo pitch multipliers, 3-stem music targets/smoothing, world-space Niagara burst transforms, and combatant aura state transitions from `BattleCore` state and `FBattleFlow` real-time strike clocks. Thin `AscendantGame` runtime players (`UBattleAudioPlayer`, `UBattleVfxPlayer`) resolve soft asset slots from `UBattleJuiceTheme` (plus optional per-combatant `FCombatantJuiceOverrides`) while guarding `-nosound` and `-nullrhi` so headless automation tests remain 100% warning-free.

**Tech Stack:** Unreal Engine 5.8.4 (macOS Apple Silicon), C++20 (`AscendantGame` module + `Niagara` plugin), UMG/Slate C++, UE Automation Spec Framework, Python 3 (`wave`/`math`/`struct` + Unreal Editor Python API).

## Global Constraints

- **100% original IP:** All synthesized audio waveforms, melodies/harmonies, Niagara presets, and identifiers are original.
- **BattleCore untouched:** `BattleCore` remains `Core`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero audio or VFX concepts. Do not modify anything under `Source/BattleCore/`.
- **Module dependencies & warnings:** Enable the `Niagara` plugin and disable `"AndroidFileServer"` in `Ascendant.uproject`; add `"Niagara"` to `AscendantGame.Build.cs` with `bWarningsAsErrors = true` preserved across all modules.
- **Timing & hit-stop isolation:** Pre-beat anticipation and dial zone ticks read `FBattleFlow::GetStrikeElapsed(Director->GetNow())` (the undilated real-time strike clock). One-shot Niagara bursts spawn in world space (`ENCPoolMethod::AutoRelease`) so combatant `CustomTimeDilation` hit-stop never freezes particles or affects audio timing.
- **Headless / null-asset resilience:** Running with `-nosound -nullrhi` (`scripts/test.sh`) or with null slots on `UBattleJuiceTheme` produces zero crashes, zero log warnings (`bElevateLogWarningsToErrors = true` in UE 5.8), and zero per-frame `UObject` allocations.
- **Localization:** New Options row labels (`Options_MusicVolume`, `Options_SfxVolume`, `Options_AudioBeatGuide`, `Options_PercentValue`) live in `Content/Localization/StringTables/BattleUI.csv` and resolve via `BattleText` (numbers formatted via `FText::AsNumber`).
- **Epic C++ & Automation conventions:** Prefix constructor/setter params with `In` to avoid `-Wshadow`, never name locals `Slot` inside `UWidget` subclasses, guard `TActorIterator` early returns with `if (IsValid(*It))`, and never put dots (`.`) inside `Describe(...)` or `It(...)` test leaf names.

---

## File Structure

- **Modify:** `Ascendant.uproject` — enable `Niagara`, disable `AndroidFileServer`
- **Modify:** `Source/AscendantGame/AscendantGame.Build.cs` — add `"Niagara"` dependency
- **Modify:** `Content/Localization/StringTables/BattleUI.csv` — add 4 audio option string keys
- **Modify:** `Source/AscendantGame/Private/UI/BattleText.cpp` — register 4 new keys in `BattleText::AllKeys()`
- **Modify:** `Source/AscendantGame/Public/Settings/AscendantUserSettings.h` & `Private/Settings/AscendantUserSettings.cpp` — add `MusicVolumePercent`, `SfxVolumePercent`, `bAudioBeatGuide`, and `SetToDefaults()`
- **Create:** `Source/AscendantGame/Public/Data/BattleJuiceTheme.h` & `Private/Data/BattleJuiceTheme.cpp` — `EBattleSoundCue`, `EBattleVfxCue`, `FCombatantJuiceOverrides`, `UBattleJuiceTheme`
- **Modify:** `Source/AscendantGame/Public/Data/BattleDefinitions.h` & `Private/Data/BattleDefinitions.cpp` — add `JuiceOverrides` on hero/enemy definitions and `JuiceTheme` on `UBattleEncounterDefinition`
- **Create:** `Source/AscendantGame/Public/Audio/BattleAudioCuePlanner.h` & `Private/Audio/BattleAudioCuePlanner.cpp` — pure-C++ rhythmic cue, combo pitch, and 3-stem music planner
- **Create:** `Source/AscendantGame/Public/VFX/BattleVfxCuePlanner.h` & `Private/VFX/BattleVfxCuePlanner.cpp` — pure-C++ burst transform/scale/tint and persistent aura state planner
- **Create:** `Source/AscendantGame/Public/Audio/BattleAudioPlayer.h` & `Private/Audio/BattleAudioPlayer.cpp` — runtime SFX & 3-stem synchronized music player
- **Create:** `Source/AscendantGame/Public/VFX/BattleVfxPlayer.h` & `Private/VFX/BattleVfxPlayer.cpp` — runtime Niagara burst spawner & combatant aura router
- **Modify:** `Source/AscendantGame/Public/Arena/BattleCombatantActor.h` & `Private/Arena/BattleCombatantActor.cpp` — combatant `GetBaseTint()`, aura slot attachment/deactivation, and `EndPlay` cleanup
- **Modify:** `Source/AscendantGame/Public/Battle/BattleDirector.h` & `Private/Battle/BattleDirector.cpp` — own and drive `UBattleAudioPlayer` and `UBattleVfxPlayer`
- **Modify:** `Source/AscendantGame/Public/UI/BattleOptionsModel.h` & `Private/UI/BattleOptionsModel.cpp` — expand Options model from 5 to 8 rows
- **Modify:** `Source/AscendantGame/Public/UI/BattleOptionsWidget.h` & `Private/UI/BattleOptionsWidget.cpp` — render 8 localized option rows
- **Modify:** `Source/AscendantGame/Public/UI/BattleCalibrationWidget.h` & `Private/UI/BattleCalibrationWidget.cpp` — emit `OnPulseCrossed` once per calibration pulse
- **Modify:** `Source/AscendantGame/Public/Game/BattlePlayerController.h` & `Private/Game/BattlePlayerController.cpp` — UI SFX, live volume preview in Options, and calibration pulse audio routing
- **Create:** `Content/Python/synth_battle_audio.py` — deterministic pure-Python 48 kHz `.wav` synthesizer for 29 SFX + 3 × 16.0 s stereo music stems
- **Modify:** `Content/Python/seed_battle_content.py` — import `/Game/Audio/SW_*`, duplicate Niagara `/Game/VFX/NS_*`, build `/Game/Battle/Juice/DA_Juice_Default`, wire `DA_Encounter_Prologue`
- **Tests Created/Modified:**
  - Modify: `Source/AscendantGame/Private/Tests/BattleTextTests.cpp`
  - Modify: `Source/AscendantGame/Private/Tests/AscendantUserSettingsTests.cpp`
  - Create: `Source/AscendantGame/Private/Tests/BattleJuiceThemeTests.cpp`
  - Create: `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp`
  - Create: `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp`
  - Create: `Source/AscendantGame/Private/Tests/BattleJuiceWorldTests.cpp`
  - Modify: `Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp`
  - Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`
- **Docs Modified:** `README.md`, `docs/playtest/battle-prototype-checklist.md`

---

### Task 1: Niagara Plugin, String Table Keys & Audio User Settings

**Files:**
- Modify: `Ascendant.uproject`
- Modify: `Source/AscendantGame/AscendantGame.Build.cs`
- Modify: `Content/Localization/StringTables/BattleUI.csv`
- Modify: `Source/AscendantGame/Private/UI/BattleText.cpp`
- Modify: `Source/AscendantGame/Public/Settings/AscendantUserSettings.h`
- Modify: `Source/AscendantGame/Private/Settings/AscendantUserSettings.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleTextTests.cpp`
- Test: `Source/AscendantGame/Private/Tests/AscendantUserSettingsTests.cpp`

**Interfaces:**
- Consumes: `BattleText` (`Public/UI/BattleText.h`), `UGameUserSettings`
- Produces:
  - `Niagara` module linked into `AscendantGame`
  - String Table keys `Options_AudioBeatGuide`, `Options_MusicVolume`, `Options_SfxVolume`, `Options_PercentValue`
  - `UAscendantUserSettings`:
    - `static constexpr int32 DefaultMusicVolumePercent = 70;`
    - `static constexpr int32 DefaultSfxVolumePercent = 85;`
    - `virtual void SetToDefaults() override;`
    - `int32 GetMusicVolumePercent() const;` / `void SetMusicVolumePercent(int32 InPercent);` / `float GetMusicVolumeNormalized() const;`
    - `int32 GetSfxVolumePercent() const;` / `void SetSfxVolumePercent(int32 InPercent);` / `float GetSfxVolumeNormalized() const;`
    - `bool IsAudioBeatGuideEnabled() const;` / `void SetAudioBeatGuideEnabled(bool bInEnabled);`

- [ ] **Step 1: Write failing tests in `BattleTextTests.cpp` and `AscendantUserSettingsTests.cpp`**

Update `Source/AscendantGame/Private/Tests/BattleTextTests.cpp` so `Keys.Num() >= 50` and `Options_PercentValue` is tested:

```cpp
#include "UI/BattleText.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleTextSpec, "Ascendant.Game.Text", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleTextSpec)

void FBattleTextSpec::Define()
{
	It(TEXT("registers BattleUI idempotently and resolves every declared key"), [this]()
	{
		BattleText::RegisterStringTable();
		BattleText::RegisterStringTable();

		TestEqual(TEXT("table id"), BattleText::TableId(), FName(TEXT("BattleUI")));
		TestFalse(TEXT("missing key reports false"), BattleText::HasKey(TEXT("NonExistent_Key_For_Test")));

		const TArray<const TCHAR*>& Keys = BattleText::AllKeys();
		TestTrue(TEXT("has at least 50 keys"), Keys.Num() >= 50);
		for (const TCHAR* Key : Keys)
		{
			TestTrue(FString::Printf(TEXT("HasKey %s"), Key), BattleText::HasKey(Key));
			const FText Resolved = BattleText::Get(Key);
			TestFalse(FString::Printf(TEXT("non-empty %s"), Key), Resolved.IsEmpty());
			TestTrue(FString::Printf(TEXT("from string table %s"), Key), Resolved.IsFromStringTable());
		}
	});

	It(TEXT("formats parameterized strings with localized numbers"), [this]()
	{
		const FText Formatted = BattleText::Format(TEXT("Victory_XP"), { FText::AsNumber(120) });
		TestTrue(TEXT("contains 120"), Formatted.ToString().Contains(TEXT("120")));
		TestTrue(TEXT("contains XP"), Formatted.ToString().Contains(TEXT("XP")));

		const FText DialHits = BattleText::Format(TEXT("Label_DialHits"), { FText::AsNumber(3), FText::AsNumber(5) });
		TestTrue(TEXT("contains 3 and 5"), DialHits.ToString().Contains(TEXT("3")) && DialHits.ToString().Contains(TEXT("5")));

		const FText PercentText = BattleText::Format(TEXT("Options_PercentValue"), { FText::AsNumber(85) });
		TestEqual(TEXT("percent formatted"), PercentText.ToString(), FString(TEXT("85%")));
	});
}

#endif
```

Update `Source/AscendantGame/Private/Tests/AscendantUserSettingsTests.cpp` to test audio defaults (`70`, `85`, `true`), `0..100` clamping, normalized getters, and `SetToDefaults()`:

```cpp
#include "Settings/AscendantUserSettings.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FAscendantUserSettingsSpec, "Ascendant.Game.Settings.User", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantUserSettingsSpec)

void FAscendantUserSettingsSpec::Define()
{
	It(TEXT("constructs with clean defaults and registers as GEngine GameUserSettings"), [this]()
	{
		const UAscendantUserSettings* Settings = NewObject<UAscendantUserSettings>(GetTransientPackage());
		TestNotNull(TEXT("transient settings created"), Settings);
		TestEqual(TEXT("default latency 0 ms"), Settings->GetInputLatencyOffsetMs(), 0.0f);
		TestFalse(TEXT("default Timing Assist off"), Settings->IsTimingAssistEnabled());
		TestFalse(TEXT("default Auto-Strike off"), Settings->IsAutoStrikeEnabled());
		TestEqual(TEXT("default MusicVolumePercent 70"), Settings->GetMusicVolumePercent(), 70);
		TestEqual(TEXT("default SfxVolumePercent 85"), Settings->GetSfxVolumePercent(), 85);
		TestTrue(TEXT("default AudioBeatGuide on"), Settings->IsAudioBeatGuideEnabled());
		TestNearlyEqual(TEXT("default normalized music 0x70"), Settings->GetMusicVolumeNormalized(), 0.70f, 1e-4f);
		TestNearlyEqual(TEXT("default normalized sfx 0x85"), Settings->GetSfxVolumeNormalized(), 0.85f, 1e-4f);

		if (GEngine && GEngine->GetGameUserSettings())
		{
			TestNotNull(TEXT("GEngine uses UAscendantUserSettings"), UAscendantUserSettings::Get());
		}
	});

	It(TEXT("clamps latency offset to plus or minus 100 ms rounds to whole ms and guards non-finite values"), [this]()
	{
		UAscendantUserSettings* Settings = NewObject<UAscendantUserSettings>(GetTransientPackage());

		Settings->SetInputLatencyOffsetMs(34.6f);
		TestEqual(TEXT("rounded up to 35 ms"), Settings->GetInputLatencyOffsetMs(), 35.0f);

		Settings->SetInputLatencyOffsetMs(-22.4f);
		TestEqual(TEXT("rounded to -22 ms"), Settings->GetInputLatencyOffsetMs(), -22.0f);

		Settings->SetInputLatencyOffsetMs(250.0f);
		TestEqual(TEXT("clamped to +100 ms"), Settings->GetInputLatencyOffsetMs(), 100.0f);

		Settings->SetInputLatencyOffsetMs(-140.0f);
		TestEqual(TEXT("clamped to -100 ms"), Settings->GetInputLatencyOffsetMs(), -100.0f);

		Settings->SetInputLatencyOffsetMs(std::numeric_limits<float>::quiet_NaN());
		TestEqual(TEXT("NaN sanitized to 0 ms"), Settings->GetInputLatencyOffsetMs(), 0.0f);
	});

	It(TEXT("clamps music and sfx volume percents to 0 through 100 and resets all fields in SetToDefaults"), [this]()
	{
		UAscendantUserSettings* Settings = NewObject<UAscendantUserSettings>(GetTransientPackage());

		Settings->SetMusicVolumePercent(135);
		TestEqual(TEXT("music clamped at 100"), Settings->GetMusicVolumePercent(), 100);
		TestNearlyEqual(TEXT("music normalized 1"), Settings->GetMusicVolumeNormalized(), 1.0f, 1e-4f);

		Settings->SetMusicVolumePercent(-15);
		TestEqual(TEXT("music clamped at 0"), Settings->GetMusicVolumePercent(), 0);
		TestNearlyEqual(TEXT("music normalized 0"), Settings->GetMusicVolumeNormalized(), 0.0f, 1e-4f);

		Settings->SetSfxVolumePercent(140);
		TestEqual(TEXT("sfx clamped at 100"), Settings->GetSfxVolumePercent(), 100);

		Settings->SetSfxVolumePercent(-5);
		TestEqual(TEXT("sfx clamped at 0"), Settings->GetSfxVolumePercent(), 0);

		Settings->SetAudioBeatGuideEnabled(false);
		TestFalse(TEXT("AudioBeatGuide toggled off"), Settings->IsAudioBeatGuideEnabled());

		Settings->SetInputLatencyOffsetMs(40.0f);
		Settings->SetTimingAssistEnabled(true);
		Settings->SetAutoStrikeEnabled(true);

		Settings->SetToDefaults();
		TestEqual(TEXT("reset latency 0"), Settings->GetInputLatencyOffsetMs(), 0.0f);
		TestFalse(TEXT("reset TimingAssist false"), Settings->IsTimingAssistEnabled());
		TestFalse(TEXT("reset AutoStrike false"), Settings->IsAutoStrikeEnabled());
		TestEqual(TEXT("reset MusicVolumePercent 70"), Settings->GetMusicVolumePercent(), 70);
		TestEqual(TEXT("reset SfxVolumePercent 85"), Settings->GetSfxVolumePercent(), 85);
		TestTrue(TEXT("reset AudioBeatGuide true"), Settings->IsAudioBeatGuideEnabled());
	});

	It(TEXT("converts milliseconds to seconds and propagates flags and seed in MakeBattleSettings"), [this]()
	{
		UAscendantUserSettings* Settings = NewObject<UAscendantUserSettings>(GetTransientPackage());
		Settings->SetInputLatencyOffsetMs(45.0f);
		Settings->SetTimingAssistEnabled(true);
		Settings->SetAutoStrikeEnabled(true);

		const FBattleSettings Built = Settings->MakeBattleSettings(12345);
		TestEqual(TEXT("seed"), Built.Seed, 12345);
		TestNearlyEqual(TEXT("45 ms converted to seconds"), Built.InputLatencyOffset, 0.045, 1e-9);
		TestTrue(TEXT("timing assist"), Built.bTimingAssist);
		TestTrue(TEXT("auto strike"), Built.bAutoStrike);

		const FBattleSettings ClampedStatic = UAscendantUserSettings::MakeBattleSettingsFrom(-175.4f, false, true, 99);
		TestEqual(TEXT("static seed"), ClampedStatic.Seed, 99);
		TestNearlyEqual(TEXT("static clamped to -100 ms in seconds"), ClampedStatic.InputLatencyOffset, -0.100, 1e-9);
		TestFalse(TEXT("static timing assist"), ClampedStatic.bTimingAssist);
		TestTrue(TEXT("static auto strike"), ClampedStatic.bAutoStrike);
	});
}

#endif
```

- [ ] **Step 2: Run build to confirm failure**

Run: `scripts/build.sh`
Expected: FAIL — `GetMusicVolumePercent`, `GetSfxVolumePercent`, `IsAudioBeatGuideEnabled`, `GetMusicVolumeNormalized`, `GetSfxVolumeNormalized` not declared on `UAscendantUserSettings`.

- [ ] **Step 3: Update `Ascendant.uproject`, `AscendantGame.Build.cs`, `BattleUI.csv`, `BattleText.cpp`, and `UAscendantUserSettings`**

Update `Ascendant.uproject`:

```json
{
	"FileVersion": 3,
	"EngineAssociation": "5.8",
	"Category": "",
	"Description": "Ascendant - an original turn-based JRPG",
	"Modules": [
		{ "Name": "AscendantGame", "Type": "Runtime", "LoadingPhase": "Default" },
		{ "Name": "BattleCore", "Type": "Runtime", "LoadingPhase": "Default" }
	],
	"Plugins": [
		{ "Name": "EnhancedInput", "Enabled": true },
		{ "Name": "Niagara", "Enabled": true },
		{ "Name": "PythonScriptPlugin", "Enabled": true, "TargetAllowList": [ "Editor" ] },
		{ "Name": "AndroidFileServer", "Enabled": false }
	]
}
```

Update `Source/AscendantGame/AscendantGame.Build.cs` to add `"Niagara"`:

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
			"BattleCore"
		});
	}
}
```

Update `Content/Localization/StringTables/BattleUI.csv` (adding `Options_AudioBeatGuide`, `Options_MusicVolume`, `Options_SfxVolume`, `Options_PercentValue` under the `Options_*` block):

```csv
Key,SourceString
Cmd_Attack,"Attack"
Cmd_AscendedStrike,"Ascended Strike"
Cmd_Defend,"Defend"
Cmd_Ascend,"Ascend"
Prompt_ChooseCommand,"Choose a command"
Prompt_ChooseTarget,"Choose a target"
Prompt_Strike,"Strike!"
Result_Perfect,"Perfect!"
Result_Good,"Good"
Result_Miss,"Miss"
Result_Counter,"Counter!"
Result_Hit,"Hit"
Result_Heal,"+{0}"
Label_HP,"HP"
Label_SP,"SP"
Label_TurnOrder,"Turn Order"
Label_Ascended,"Ascended"
Label_Defending,"Defending"
Label_PowerUp,"Power Up"
Label_MasteryUp,"Mastery Lv {0}"
Label_DialHits,"{0} / {1}"
Victory_Title,"Victory"
Victory_XP,"{0} XP earned"
Victory_PlayAgain,"Play Again"
Defeat_Title,"Defeat"
Defeat_Retry,"Retry"
Options_Title,"Options"
Options_TimingAssist,"Timing Assist"
Options_AutoStrike,"Auto-Strike"
Options_AudioBeatGuide,"Audio Beat Guide"
Options_MusicVolume,"Music Volume"
Options_SfxVolume,"SFX Volume"
Options_PercentValue,"{0}%"
Options_Latency,"Input Latency Offset"
Options_LatencyValue,"{0} ms"
Options_Calibrate,"Calibrate Latency"
Options_Close,"Close"
Options_On,"On"
Options_Off,"Off"
Calib_Title,"Latency Calibration"
Calib_Instructions,"Press Strike each time the pulse reaches the center ring."
Calib_Result,"Suggested offset: {0} ms"
Calib_NeedMore,"Not enough presses. Try again."
Calib_Apply,"Apply"
Calib_Retry,"Try Again"
Hint_Confirm,"Confirm"
Hint_Back,"Back"
Hint_Strike,"Strike"
Hint_Options,"Options"
Hint_Navigate,"Select"
```

Update `BattleText::AllKeys()` in `Source/AscendantGame/Private/UI/BattleText.cpp` to include `TEXT("Options_AudioBeatGuide")`, `TEXT("Options_MusicVolume")`, `TEXT("Options_SfxVolume")`, and `TEXT("Options_PercentValue")`.

Update `Source/AscendantGame/Public/Settings/AscendantUserSettings.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "BattleTypes.h"
#include "AscendantUserSettings.generated.h"

UCLASS(Config=GameUserSettings, configdonotcheckdefaults)
class ASCENDANTGAME_API UAscendantUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static constexpr float MaxLatencyOffsetMs = 100.0f;
	static constexpr int32 DefaultMusicVolumePercent = 70;
	static constexpr int32 DefaultSfxVolumePercent = 85;

	/** GEngine's settings object cast to this class; nullptr if unavailable. */
	static UAscendantUserSettings* Get();

	virtual void SetToDefaults() override;

	float GetInputLatencyOffsetMs() const;
	void SetInputLatencyOffsetMs(float InMilliseconds); // clamps, rounds to whole ms
	bool IsTimingAssistEnabled() const;
	void SetTimingAssistEnabled(bool bInEnabled);
	bool IsAutoStrikeEnabled() const;
	void SetAutoStrikeEnabled(bool bInEnabled);

	int32 GetMusicVolumePercent() const;
	void SetMusicVolumePercent(int32 InPercent);
	float GetMusicVolumeNormalized() const;

	int32 GetSfxVolumePercent() const;
	void SetSfxVolumePercent(int32 InPercent);
	float GetSfxVolumeNormalized() const;

	bool IsAudioBeatGuideEnabled() const;
	void SetAudioBeatGuideEnabled(bool bInEnabled);

	FBattleSettings MakeBattleSettings(int32 InSeed) const;
	static FBattleSettings MakeBattleSettingsFrom(float InLatencyOffsetMs, bool bInTimingAssist, bool bInAutoStrike, int32 InSeed);

private:
	static float SanitizeLatencyOffsetMs(float InMilliseconds);
	static int32 SanitizeVolumePercent(int32 InPercent);

	UPROPERTY(Config) float InputLatencyOffsetMs = 0.0f;
	UPROPERTY(Config) bool bTimingAssist = false;
	UPROPERTY(Config) bool bAutoStrike = false;
	UPROPERTY(Config) int32 MusicVolumePercent = DefaultMusicVolumePercent;
	UPROPERTY(Config) int32 SfxVolumePercent = DefaultSfxVolumePercent;
	UPROPERTY(Config) bool bAudioBeatGuide = true;
};
```

Update `Source/AscendantGame/Private/Settings/AscendantUserSettings.cpp`:

```cpp
#include "Settings/AscendantUserSettings.h"
#include "Engine/Engine.h"

UAscendantUserSettings* UAscendantUserSettings::Get()
{
	return GEngine ? Cast<UAscendantUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UAscendantUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	InputLatencyOffsetMs = 0.0f;
	bTimingAssist = false;
	bAutoStrike = false;
	MusicVolumePercent = DefaultMusicVolumePercent;
	SfxVolumePercent = DefaultSfxVolumePercent;
	bAudioBeatGuide = true;
}

float UAscendantUserSettings::GetInputLatencyOffsetMs() const
{
	return InputLatencyOffsetMs;
}

void UAscendantUserSettings::SetInputLatencyOffsetMs(float InMilliseconds)
{
	InputLatencyOffsetMs = SanitizeLatencyOffsetMs(InMilliseconds);
}

bool UAscendantUserSettings::IsTimingAssistEnabled() const
{
	return bTimingAssist;
}

void UAscendantUserSettings::SetTimingAssistEnabled(bool bInEnabled)
{
	bTimingAssist = bInEnabled;
}

bool UAscendantUserSettings::IsAutoStrikeEnabled() const
{
	return bAutoStrike;
}

void UAscendantUserSettings::SetAutoStrikeEnabled(bool bInEnabled)
{
	bAutoStrike = bInEnabled;
}

int32 UAscendantUserSettings::GetMusicVolumePercent() const
{
	return SanitizeVolumePercent(MusicVolumePercent);
}

void UAscendantUserSettings::SetMusicVolumePercent(int32 InPercent)
{
	MusicVolumePercent = SanitizeVolumePercent(InPercent);
}

float UAscendantUserSettings::GetMusicVolumeNormalized() const
{
	return static_cast<float>(GetMusicVolumePercent()) / 100.0f;
}

int32 UAscendantUserSettings::GetSfxVolumePercent() const
{
	return SanitizeVolumePercent(SfxVolumePercent);
}

void UAscendantUserSettings::SetSfxVolumePercent(int32 InPercent)
{
	SfxVolumePercent = SanitizeVolumePercent(InPercent);
}

float UAscendantUserSettings::GetSfxVolumeNormalized() const
{
	return static_cast<float>(GetSfxVolumePercent()) / 100.0f;
}

bool UAscendantUserSettings::IsAudioBeatGuideEnabled() const
{
	return bAudioBeatGuide;
}

void UAscendantUserSettings::SetAudioBeatGuideEnabled(bool bInEnabled)
{
	bAudioBeatGuide = bInEnabled;
}

FBattleSettings UAscendantUserSettings::MakeBattleSettings(int32 InSeed) const
{
	return MakeBattleSettingsFrom(InputLatencyOffsetMs, bTimingAssist, bAutoStrike, InSeed);
}

FBattleSettings UAscendantUserSettings::MakeBattleSettingsFrom(float InLatencyOffsetMs, bool bInTimingAssist, bool bInAutoStrike, int32 InSeed)
{
	const float SanitizedMs = SanitizeLatencyOffsetMs(InLatencyOffsetMs);

	FBattleSettings Result;
	Result.Seed = InSeed;
	Result.InputLatencyOffset = FMath::Clamp(
		static_cast<double>(SanitizedMs) / 1000.0,
		-BattleRules::MaxInputLatencyOffset,
		BattleRules::MaxInputLatencyOffset);
	Result.bTimingAssist = bInTimingAssist;
	Result.bAutoStrike = bInAutoStrike;
	return Result;
}

float UAscendantUserSettings::SanitizeLatencyOffsetMs(float InMilliseconds)
{
	if (!FMath::IsFinite(InMilliseconds))
	{
		return 0.0f;
	}
	const float Clamped = FMath::Clamp(InMilliseconds, -MaxLatencyOffsetMs, MaxLatencyOffsetMs);
	const float Rounded = FMath::RoundToFloat(Clamped);
	return Rounded == 0.0f ? 0.0f : Rounded;
}

int32 UAscendantUserSettings::SanitizeVolumePercent(int32 InPercent)
{
	return FMath::Clamp(InPercent, 0, 100);
}
```

- [ ] **Step 4: Build and run targeted tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Text && scripts/test.sh Ascendant.Game.Settings`
Expected: `BUILD OK` (0 warnings) and `PASS` on both test filters.

- [ ] **Step 5: Commit**

```bash
git add Ascendant.uproject Source/AscendantGame/AscendantGame.Build.cs Content/Localization/StringTables/BattleUI.csv Source/AscendantGame/Private/UI/BattleText.cpp Source/AscendantGame/Public/Settings/AscendantUserSettings.h Source/AscendantGame/Private/Settings/AscendantUserSettings.cpp Source/AscendantGame/Private/Tests/BattleTextTests.cpp Source/AscendantGame/Private/Tests/AscendantUserSettingsTests.cpp
git commit -m "feat(settings): enable Niagara and add audio user settings and UI text keys"
```

---

### Task 2: `UBattleJuiceTheme` DataAsset & Combatant Juice Overrides

**Files:**
- Create: `Source/AscendantGame/Public/Data/BattleJuiceTheme.h`
- Create: `Source/AscendantGame/Private/Data/BattleJuiceTheme.cpp`
- Modify: `Source/AscendantGame/Public/Data/BattleDefinitions.h`
- Modify: `Source/AscendantGame/Private/Data/BattleDefinitions.cpp`
- Create: `Source/AscendantGame/Private/Tests/BattleJuiceThemeTests.cpp`

**Interfaces:**
- Consumes: `USoundBase` (`Sound/SoundBase.h`), `UNiagaraSystem` (`NiagaraSystem.h`), `UPrimaryDataAsset`
- Produces:
  - `EBattleSoundCue` (29 cues: 25 combat + 4 UI)
  - `EBattleVfxCue` (11 cues: 8 one-shot bursts + 3 persistent auras)
  - `FCombatantJuiceOverrides` (`AttackImpactSoundOverride` for attacker impacts, `HitVfxOverride` for victim hit bursts, plus `ResolveAttackImpactSound()` / `ResolveHitVfx()`)
  - `UBattleJuiceTheme` (`Sounds`, `MusicBase`, `MusicStrike`, `MusicAscended`, `Effects`, `SetSound`, `SetMusicStems`, `SetEffect`, `ResolveSound`, `ResolveMusicBase`, `ResolveMusicStrike`, `ResolveMusicAscended`, `ResolveEffect`, `PreloadAll`)
  - `UCombatantDefinition::JuiceOverrides`, `UEnemyDefinition::JuiceOverrides`, `UBattleEncounterDefinition::JuiceTheme`, `UBattleEncounterDefinition::SetJuiceTheme`, `UBattleEncounterDefinition::ResolveJuiceTheme`

- [ ] **Step 1: Write failing tests in `BattleJuiceThemeTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleJuiceThemeTests.cpp`:

```cpp
#include "Data/BattleJuiceTheme.h"
#include "Data/BattleDefinitions.h"
#include "NiagaraSystem.h"
#include "Sound/SoundWave.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleJuiceThemeSpec, "Ascendant.Game.Data.JuiceTheme", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleJuiceThemeSpec)

void FBattleJuiceThemeSpec::Define()
{
	It(TEXT("returns nullptr without warnings when theme or override soft pointers are unset"), [this]()
	{
		UBattleJuiceTheme* Theme = NewObject<UBattleJuiceTheme>(GetTransientPackage());
		TestNotNull(TEXT("Theme created"), Theme);
		TestNull(TEXT("Unset sound resolves nullptr"), Theme->ResolveSound(EBattleSoundCue::StrikePerfect));
		TestNull(TEXT("Unset music base resolves nullptr"), Theme->ResolveMusicBase());
		TestNull(TEXT("Unset music strike resolves nullptr"), Theme->ResolveMusicStrike());
		TestNull(TEXT("Unset music ascended resolves nullptr"), Theme->ResolveMusicAscended());
		TestNull(TEXT("Unset effect resolves nullptr"), Theme->ResolveEffect(EBattleVfxCue::PerfectHit));
		Theme->PreloadAll();

		FCombatantJuiceOverrides Overrides;
		TestNull(TEXT("Unset attack sound override resolves nullptr"), Overrides.ResolveAttackImpactSound());
		TestNull(TEXT("Unset hit vfx override resolves nullptr"), Overrides.ResolveHitVfx());
	});

	It(TEXT("stores and resolves sound cues music stems vfx cues and encounter theme links"), [this]()
	{
		UBattleJuiceTheme* Theme = NewObject<UBattleJuiceTheme>(GetTransientPackage());
		USoundWave* PerfectWave = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_TestPerfect"));
		USoundWave* BaseStem = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_TestBase"));
		USoundWave* StrikeStem = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_TestStrike"));
		USoundWave* AscendedStem = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_TestAscended"));
		UNiagaraSystem* HitSystem = NewObject<UNiagaraSystem>(GetTransientPackage(), TEXT("NS_TestPerfectHit"));

		Theme->SetSound(EBattleSoundCue::StrikePerfect, PerfectWave);
		Theme->SetMusicStems(BaseStem, StrikeStem, AscendedStem);
		Theme->SetEffect(EBattleVfxCue::PerfectHit, HitSystem);

		TestEqual(TEXT("Perfect cue resolves"), Theme->ResolveSound(EBattleSoundCue::StrikePerfect), static_cast<USoundBase*>(PerfectWave));
		TestNull(TEXT("Other cue stays nullptr"), Theme->ResolveSound(EBattleSoundCue::StrikeMiss));
		TestEqual(TEXT("MusicBase resolves"), Theme->ResolveMusicBase(), static_cast<USoundBase*>(BaseStem));
		TestEqual(TEXT("MusicStrike resolves"), Theme->ResolveMusicStrike(), static_cast<USoundBase*>(StrikeStem));
		TestEqual(TEXT("MusicAscended resolves"), Theme->ResolveMusicAscended(), static_cast<USoundBase*>(AscendedStem));
		TestEqual(TEXT("PerfectHit VFX resolves"), Theme->ResolveEffect(EBattleVfxCue::PerfectHit), HitSystem);

		// Clearing a slot with nullptr removes it cleanly
		Theme->SetSound(EBattleSoundCue::StrikePerfect, nullptr);
		TestNull(TEXT("Cleared cue resolves nullptr"), Theme->ResolveSound(EBattleSoundCue::StrikePerfect));

		// Encounter and combatant override wiring
		UBattleEncounterDefinition* Encounter = AscendantTestFixtures::MakeTransientEncounter(1, 1, 7);
		TestNull(TEXT("Default encounter JuiceTheme is nullptr"), Encounter->ResolveJuiceTheme());
		Encounter->SetJuiceTheme(Theme);
		TestEqual(TEXT("Encounter resolves assigned JuiceTheme"), Encounter->ResolveJuiceTheme(), Theme);

		USoundWave* HeroOverrideWave = NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_HeroImpact"));
		UNiagaraSystem* EnemyOverrideVfx = NewObject<UNiagaraSystem>(GetTransientPackage(), TEXT("NS_EnemySparks"));
		Encounter->Party[0]->JuiceOverrides.AttackImpactSoundOverride = HeroOverrideWave;
		Encounter->Enemies[0]->JuiceOverrides.HitVfxOverride = EnemyOverrideVfx;

		TestEqual(
			TEXT("Hero attack sound override resolves"),
			Encounter->Party[0]->JuiceOverrides.ResolveAttackImpactSound(),
			static_cast<USoundBase*>(HeroOverrideWave));
		TestEqual(
			TEXT("Enemy hit VFX override resolves"),
			Encounter->Enemies[0]->JuiceOverrides.ResolveHitVfx(),
			EnemyOverrideVfx);
	});
}

#endif
```

- [ ] **Step 2: Run build to confirm failure**

Run: `scripts/build.sh`
Expected: FAIL — `Data/BattleJuiceTheme.h` not found.

- [ ] **Step 3: Implement `BattleJuiceTheme.h/.cpp` and extend `BattleDefinitions.h/.cpp`**

Create `Source/AscendantGame/Public/Data/BattleJuiceTheme.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "UObject/SoftObjectPtr.h"
#include "BattleJuiceTheme.generated.h"

UENUM(BlueprintType)
enum class EBattleSoundCue : uint8
{
	// Combat cues
	BattleStart,
	TurnReady,
	BeatAnticipation,
	CounterWarning,
	StrikePerfect,
	StrikeGood,
	StrikeMiss,
	CounterAttack,
	ChainComplete,
	DialZoneEnter,
	DialHit,
	DialMiss,
	EnemyAttack,
	EnemyHeavyAttack,
	EnemyBuff,
	DamageLight,
	DamageHeavy,
	Defend,
	Heal,
	AscendTransform,
	AscensionEnd,
	MasteryUp,
	CombatantDefeated,
	VictoryStinger,
	DefeatStinger,

	// UI & calibration cues
	MenuNavigate,
	MenuConfirm,
	MenuBack,
	CalibrationPulse
};

UENUM(BlueprintType)
enum class EBattleVfxCue : uint8
{
	// One-shot world-space bursts
	PerfectHit,
	GoodHit,
	CounterFlash,
	EnemyHit,
	HeavyHit,
	HealShimmer,
	AscendExplosion,
	DefeatBurst,

	// Persistent combatant aura loops
	AscensionAura,
	EnemyBuffAura,
	DefendAura
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FCombatantJuiceOverrides
{
	GENERATED_BODY()

	/** Optional impact sound played when this combatant lands an attack; falls back to UBattleJuiceTheme when unset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Juice")
	TSoftObjectPtr<USoundBase> AttackImpactSoundOverride;

	/** Optional hit burst spawned on this combatant when struck; falls back to UBattleJuiceTheme when unset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Juice")
	TSoftObjectPtr<UNiagaraSystem> HitVfxOverride;

	USoundBase* ResolveAttackImpactSound() const;
	UNiagaraSystem* ResolveHitVfx() const;
	void Preload() const;
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UBattleJuiceTheme : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Audio")
	TMap<EBattleSoundCue, TSoftObjectPtr<USoundBase>> Sounds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
	TSoftObjectPtr<USoundBase> MusicBase;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
	TSoftObjectPtr<USoundBase> MusicStrike;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
	TSoftObjectPtr<USoundBase> MusicAscended;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX")
	TMap<EBattleVfxCue, TSoftObjectPtr<UNiagaraSystem>> Effects;

	UFUNCTION(BlueprintCallable, Category="Juice")
	void SetSound(EBattleSoundCue InCue, USoundBase* InSound);

	UFUNCTION(BlueprintCallable, Category="Juice")
	void SetMusicStems(USoundBase* InBase, USoundBase* InStrike, USoundBase* InAscended);

	UFUNCTION(BlueprintCallable, Category="Juice")
	void SetEffect(EBattleVfxCue InCue, UNiagaraSystem* InEffect);

	USoundBase* ResolveSound(EBattleSoundCue InCue) const;
	USoundBase* ResolveMusicBase() const;
	USoundBase* ResolveMusicStrike() const;
	USoundBase* ResolveMusicAscended() const;
	UNiagaraSystem* ResolveEffect(EBattleVfxCue InCue) const;

	/** Warms all non-null soft references into memory at battle startup so strike cues never stall on I/O. */
	void PreloadAll() const;
};
```

Create `Source/AscendantGame/Private/Data/BattleJuiceTheme.cpp`:

```cpp
#include "Data/BattleJuiceTheme.h"

namespace
{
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
		return SoftPtr.LoadSynchronous();
	}
}

USoundBase* FCombatantJuiceOverrides::ResolveAttackImpactSound() const
{
	return ResolveSoftAssetQuietly(AttackImpactSoundOverride);
}

UNiagaraSystem* FCombatantJuiceOverrides::ResolveHitVfx() const
{
	return ResolveSoftAssetQuietly(HitVfxOverride);
}

void FCombatantJuiceOverrides::Preload() const
{
	(void)ResolveAttackImpactSound();
	(void)ResolveHitVfx();
}

void UBattleJuiceTheme::SetSound(EBattleSoundCue InCue, USoundBase* InSound)
{
	if (InSound)
	{
		Sounds.Add(InCue, TSoftObjectPtr<USoundBase>(InSound));
	}
	else
	{
		Sounds.Remove(InCue);
	}
}

void UBattleJuiceTheme::SetMusicStems(USoundBase* InBase, USoundBase* InStrike, USoundBase* InAscended)
{
	MusicBase = TSoftObjectPtr<USoundBase>(InBase);
	MusicStrike = TSoftObjectPtr<USoundBase>(InStrike);
	MusicAscended = TSoftObjectPtr<USoundBase>(InAscended);
}

void UBattleJuiceTheme::SetEffect(EBattleVfxCue InCue, UNiagaraSystem* InEffect)
{
	if (InEffect)
	{
		Effects.Add(InCue, TSoftObjectPtr<UNiagaraSystem>(InEffect));
	}
	else
	{
		Effects.Remove(InCue);
	}
}

USoundBase* UBattleJuiceTheme::ResolveSound(EBattleSoundCue InCue) const
{
	const TSoftObjectPtr<USoundBase>* Found = Sounds.Find(InCue);
	return Found ? ResolveSoftAssetQuietly(*Found) : nullptr;
}

USoundBase* UBattleJuiceTheme::ResolveMusicBase() const
{
	return ResolveSoftAssetQuietly(MusicBase);
}

USoundBase* UBattleJuiceTheme::ResolveMusicStrike() const
{
	return ResolveSoftAssetQuietly(MusicStrike);
}

USoundBase* UBattleJuiceTheme::ResolveMusicAscended() const
{
	return ResolveSoftAssetQuietly(MusicAscended);
}

UNiagaraSystem* UBattleJuiceTheme::ResolveEffect(EBattleVfxCue InCue) const
{
	const TSoftObjectPtr<UNiagaraSystem>* Found = Effects.Find(InCue);
	return Found ? ResolveSoftAssetQuietly(*Found) : nullptr;
}

void UBattleJuiceTheme::PreloadAll() const
{
	for (const TPair<EBattleSoundCue, TSoftObjectPtr<USoundBase>>& Pair : Sounds)
	{
		(void)ResolveSoftAssetQuietly(Pair.Value);
	}
	(void)ResolveMusicBase();
	(void)ResolveMusicStrike();
	(void)ResolveMusicAscended();
	for (const TPair<EBattleVfxCue, TSoftObjectPtr<UNiagaraSystem>>& Pair : Effects)
	{
		(void)ResolveSoftAssetQuietly(Pair.Value);
	}
}
```

Update `Source/AscendantGame/Public/Data/BattleDefinitions.h`:
- Add `#include "Data/BattleJuiceTheme.h"` after `#include "UObject/SoftObjectPtr.h"`.
- On `UCombatantDefinition`, add under `Visual`:
  ```cpp
  	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Juice")
  	FCombatantJuiceOverrides JuiceOverrides;
  ```
- On `UEnemyDefinition`, add under `Visual`:
  ```cpp
  	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Juice")
  	FCombatantJuiceOverrides JuiceOverrides;
  ```
- On `UBattleEncounterDefinition`, add under `Seed`:
  ```cpp
  	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation")
  	TSoftObjectPtr<UBattleJuiceTheme> JuiceTheme;

  	UFUNCTION(BlueprintCallable, Category="Presentation")
  	void SetJuiceTheme(UBattleJuiceTheme* InTheme);

  	UBattleJuiceTheme* ResolveJuiceTheme() const;
  ```

Update `Source/AscendantGame/Private/Data/BattleDefinitions.cpp` (above `#if WITH_EDITOR`):

```cpp
void UBattleEncounterDefinition::SetJuiceTheme(UBattleJuiceTheme* InTheme)
{
	JuiceTheme = TSoftObjectPtr<UBattleJuiceTheme>(InTheme);
}

UBattleJuiceTheme* UBattleEncounterDefinition::ResolveJuiceTheme() const
{
	if (JuiceTheme.IsNull())
	{
		return nullptr;
	}
	if (UBattleJuiceTheme* Existing = JuiceTheme.Get())
	{
		return Existing;
	}
	return JuiceTheme.LoadSynchronous();
}
```

- [ ] **Step 4: Build and run targeted tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Data`
Expected: `BUILD OK` and `PASS` on `Ascendant.Game.Data.JuiceTheme` and `Ascendant.Game.Data.SetupBuilder`.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Data/BattleJuiceTheme.h Source/AscendantGame/Private/Data/BattleJuiceTheme.cpp Source/AscendantGame/Public/Data/BattleDefinitions.h Source/AscendantGame/Private/Data/BattleDefinitions.cpp Source/AscendantGame/Private/Tests/BattleJuiceThemeTests.cpp
git commit -m "feat(data): add UBattleJuiceTheme DataAsset and combatant juice overrides"
```

---

### Task 3: Pure-C++ `FBattleAudioCuePlanner` (Anticipation, Pitch & 3-Stem Music)

**Files:**
- Create: `Source/AscendantGame/Public/Audio/BattleAudioCuePlanner.h`
- Create: `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp`
- Create: `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp`

**Interfaces:**
- Consumes: `EBattleSoundCue` (`Data/BattleJuiceTheme.h`), `FBattleSimulation`, `FChainStrikeRun`, `FAscendedStrikeRun`, `FBattleBeatJudge`, `EEnemyAction` (`BattleEnemyBrain.h`), `EBattleFlowState` (`Battle/BattleFlow.h`)
- Produces:
  - `FBattleSoundRequest` (`Cue`, `VolumeMultiplier`, `PitchMultiplier`, `SourceCombatant`, `bAllowAttackOverride`, `bIsUISound`)
  - `FBattleMusicMix` (`Base`, `Strike`, `Ascended`)
  - `FBattleAudioCuePlanner`:
    - `static constexpr double NormalAnticipationLead = 0.18;`
    - `static constexpr double CounterAnticipationLead = 0.28;`
    - `static constexpr float AttackHalfLifeSeconds = 0.20f;`
    - `static constexpr float ReleaseHalfLifeSeconds = 0.45f;`
    - `static float ComboPitchForLandedIndex(int32 InLandedIndex);` (`2^(min(InLandedIndex * 2, 10) / 12.0f)`)
    - `static FBattleMusicMix ComputeTargetMusicMix(EBattleFlowState InFlowState, const FBattleSimulation& InSim);`
    - `static FBattleMusicMix StepMusicMix(const FBattleMusicMix& InCurrent, const FBattleMusicMix& InTarget, float InDeltaSeconds);`
    - `void Reset();`
    - `void PlanForEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim, TArray<FBattleSoundRequest>& OutRequests);`
    - `void TickChainStrike(const FChainStrikeRun& InRun, double InDisplayTime, bool bInAudioGuideEnabled, bool bInAutoStrike, TArray<FBattleSoundRequest>& OutRequests);`
    - `void TickDialStrike(const FAscendedStrikeRun& InRun, double InDisplayTime, bool bInAudioGuideEnabled, bool bInAutoStrike, TArray<FBattleSoundRequest>& OutRequests);`

- [ ] **Step 1: Write failing tests in `BattleAudioCuePlannerTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp`:

```cpp
#include "Audio/BattleAudioCuePlanner.h"
#include "BattleEnemyBrain.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleAudioCuePlannerSpec, "Ascendant.Game.Audio.Planner", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAudioCuePlannerSpec)

void FBattleAudioCuePlannerSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("emits pre-beat anticipation once per beat at exact lead times and respects guide and auto-strike suppression"), [this]()
	{
		const FChainStrikeDefinition Chain = MakeThreeBeatChain(); // beats at 0.8, 1.4, 2.0
		FTimingSettings Timing;
		FChainStrikeRun Run(Chain, Timing, false, /*CounterBeatIndex=*/1);

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		// Beat 0 TargetTime = 0.80 -> NormalAnticipationLead = 0.18 -> threshold = 0.62
		Planner.TickChainStrike(Run, 0.61, true, false, Requests);
		TestEqual(TEXT("No cue before 0x62s"), Requests.Num(), 0);

		Planner.TickChainStrike(Run, 0.625, true, false, Requests);
		if (TestEqual(TEXT("Beat 0 anticipation emitted once"), Requests.Num(), 1))
		{
			TestEqual(TEXT("Beat 0 uses BeatAnticipation"), Requests[0].Cue, EBattleSoundCue::BeatAnticipation);
		}

		Requests.Reset();
		Planner.TickChainStrike(Run, 0.70, true, false, Requests);
		TestEqual(TEXT("Beat 0 does not repeat on subsequent ticks"), Requests.Num(), 0);

		// Land Beat 0; Beat 1 is Counter Beat at 1.40 -> CounterAnticipationLead = 0.28 -> threshold = 1.12
		Run.Press(0.80);
		Requests.Reset();
		Planner.TickChainStrike(Run, 1.10, true, false, Requests);
		TestEqual(TEXT("Counter beat silent before 1x12s"), Requests.Num(), 0);

		Planner.TickChainStrike(Run, 1.13, true, false, Requests);
		if (TestEqual(TEXT("Counter warning emitted at 1x13s"), Requests.Num(), 1))
		{
			TestEqual(TEXT("Counter beat uses CounterWarning"), Requests[0].Cue, EBattleSoundCue::CounterWarning);
		}

		// Guide disabled suppresses cues
		FBattleAudioCuePlanner DisabledPlanner;
		FChainStrikeRun RunGuideOff(Chain, Timing, false, INDEX_NONE);
		Requests.Reset();
		DisabledPlanner.TickChainStrike(RunGuideOff, 0.75, /*bInAudioGuideEnabled=*/false, false, Requests);
		TestEqual(TEXT("Suppressed when AudioBeatGuide is false"), Requests.Num(), 0);

		// Auto-Strike suppresses cues
		FBattleAudioCuePlanner AutoPlanner;
		FChainStrikeRun RunAuto(Chain, Timing, true, INDEX_NONE);
		Requests.Reset();
		AutoPlanner.TickChainStrike(RunAuto, 0.75, true, /*bInAutoStrike=*/true, Requests);
		TestEqual(TEXT("Suppressed when AutoStrike is true"), Requests.Num(), 0);
	});

	It(TEXT("emits DialZoneEnter only on false to true zone entry edges"), [this]()
	{
		const FAscendedStrikeDefinition Dial = MakeDial(); // SweepPeriod 1.0, zones [0.2, 0.3], [0.7, 0.8]
		FTimingSettings Timing;
		FAscendedStrikeRun Run(Dial, Timing, false);

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		Planner.TickDialStrike(Run, 0.10, true, false, Requests);
		TestEqual(TEXT("Outside zone produces no cue"), Requests.Num(), 0);

		Planner.TickDialStrike(Run, 0.22, true, false, Requests);
		if (TestEqual(TEXT("Entering zone 1 emits DialZoneEnter"), Requests.Num(), 1))
		{
			TestEqual(TEXT("Cue is DialZoneEnter"), Requests[0].Cue, EBattleSoundCue::DialZoneEnter);
		}

		Requests.Reset();
		Planner.TickDialStrike(Run, 0.27, true, false, Requests);
		TestEqual(TEXT("Staying inside zone 1 does not repeat"), Requests.Num(), 0);

		Planner.TickDialStrike(Run, 0.50, true, false, Requests);
		TestEqual(TEXT("Leaving zone 1 emits nothing"), Requests.Num(), 0);

		Planner.TickDialStrike(Run, 0.72, true, false, Requests);
		TestEqual(TEXT("Entering zone 2 emits DialZoneEnter again"), Requests.Num(), 1);
	});

	It(TEXT("scales combo pitch by 2 semitones per landed hit capped at 10 semitones and resets on new strike"), [this]()
	{
		TestNearlyEqual(TEXT("Hit 0 is 1x0"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(0), 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Hit 1 is +2 semitones"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(1), FMath::Pow(2.0f, 2.0f / 12.0f), 1e-4f);
		TestNearlyEqual(TEXT("Hit 3 is +6 semitones"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(3), FMath::Pow(2.0f, 6.0f / 12.0f), 1e-4f);
		TestNearlyEqual(TEXT("Hit 5 is +10 semitones"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(5), FMath::Pow(2.0f, 10.0f / 12.0f), 1e-4f);
		TestNearlyEqual(TEXT("Hit 8 caps at +10 semitones"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(8), FMath::Pow(2.0f, 10.0f / 12.0f), 1e-4f);

		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		FBattleEvent BeginEvt;
		BeginEvt.Type = EBattleEventType::ChainStrikeBegan;
		BeginEvt.Source = 0;
		BeginEvt.Target = 1;
		Planner.PlanForEvent(BeginEvt, Sim, Requests);

		for (int32 HitIdx = 0; HitIdx < 3; ++HitIdx)
		{
			Requests.Reset();
			FBattleEvent BeatEvt;
			BeatEvt.Type = EBattleEventType::BeatJudged;
			BeatEvt.Source = 0;
			BeatEvt.Target = 1;
			BeatEvt.Index = HitIdx;
			BeatEvt.BeatResult = (HitIdx == 1) ? EBeatResult::Good : EBeatResult::Perfect;
			Planner.PlanForEvent(BeatEvt, Sim, Requests);

			if (TestEqual(TEXT("One hit cue emitted"), Requests.Num(), 1))
			{
				TestEqual(
					TEXT("Perfect vs Good cue"),
					Requests[0].Cue,
					(HitIdx == 1) ? EBattleSoundCue::StrikeGood : EBattleSoundCue::StrikePerfect);
				TestNearlyEqual(
					TEXT("Combo pitch matches landed index"),
					Requests[0].PitchMultiplier,
					FBattleAudioCuePlanner::ComboPitchForLandedIndex(HitIdx),
					1e-4f);
				TestTrue(TEXT("Hero hit allows AttackImpactSoundOverride"), Requests[0].bAllowAttackOverride);
			}
		}

		// Full completion emits ChainComplete at pitch 1.0; incomplete chain emits nothing
		Requests.Reset();
		FBattleEvent EndComplete;
		EndComplete.Type = EBattleEventType::ChainStrikeEnded;
		EndComplete.Source = 0;
		EndComplete.Target = 1;
		EndComplete.bFlag = true;
		Planner.PlanForEvent(EndComplete, Sim, Requests);
		if (TestEqual(TEXT("Complete chain emits ChainComplete"), Requests.Num(), 1))
		{
			TestEqual(TEXT("ChainComplete cue"), Requests[0].Cue, EBattleSoundCue::ChainComplete);
			TestNearlyEqual(TEXT("ChainComplete pitch 1x0"), Requests[0].PitchMultiplier, 1.0f, 1e-4f);
		}

		Requests.Reset();
		FBattleEvent EndIncomplete = EndComplete;
		EndIncomplete.bFlag = false;
		Planner.PlanForEvent(EndIncomplete, Sim, Requests);
		TestEqual(TEXT("Incomplete chain emits no ChainComplete"), Requests.Num(), 0);

		// Starting a new strike resets combo pitch back to 1.0
		Planner.PlanForEvent(BeginEvt, Sim, Requests);
		Requests.Reset();
		FBattleEvent NextStrikeFirstBeat;
		NextStrikeFirstBeat.Type = EBattleEventType::BeatJudged;
		NextStrikeFirstBeat.Source = 0;
		NextStrikeFirstBeat.Target = 1;
		NextStrikeFirstBeat.BeatResult = EBeatResult::Perfect;
		Planner.PlanForEvent(NextStrikeFirstBeat, Sim, Requests);
		if (TestEqual(TEXT("First beat of next strike emitted"), Requests.Num(), 1))
		{
			TestNearlyEqual(TEXT("Pitch reset to 1x0"), Requests[0].PitchMultiplier, 1.0f, 1e-4f);
		}
	});

	It(TEXT("maps missed counter retaliation enemy actions damage defend heal ascend and terminal stingers"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42)); // Combatant 0 = Hero (MaxHP 300), Combatant 1 = Enemy
		(void)Sim.ConsumeEvents();

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		// Missed Counter Beat followed by enemy retaliation DamageDealt -> CounterAttack + DamageLight
		FBattleEvent MissedCounter;
		MissedCounter.Type = EBattleEventType::BeatJudged;
		MissedCounter.Source = 0;
		MissedCounter.Target = 1;
		MissedCounter.BeatResult = EBeatResult::Miss;
		MissedCounter.bFlag = true;
		Planner.PlanForEvent(MissedCounter, Sim, Requests);
		if (TestEqual(TEXT("Missed counter emits StrikeMiss"), Requests.Num(), 1))
		{
			TestEqual(TEXT("StrikeMiss cue"), Requests[0].Cue, EBattleSoundCue::StrikeMiss);
		}

		Requests.Reset();
		FBattleEvent RetaliationDamage;
		RetaliationDamage.Type = EBattleEventType::DamageDealt;
		RetaliationDamage.Source = 1;
		RetaliationDamage.Target = 0;
		RetaliationDamage.Amount = 25; // < 20% of 300 -> light
		Planner.PlanForEvent(RetaliationDamage, Sim, Requests);
		if (TestEqual(TEXT("Retaliation emits CounterAttack and DamageLight"), Requests.Num(), 2))
		{
			TestEqual(TEXT("First cue CounterAttack"), Requests[0].Cue, EBattleSoundCue::CounterAttack);
			TestEqual(TEXT("Second cue DamageLight"), Requests[1].Cue, EBattleSoundCue::DamageLight);
		}

		// Heavy enemy attack (>= 20% of 300 = 60)
		Requests.Reset();
		FBattleEvent StrongChosen;
		StrongChosen.Type = EBattleEventType::EnemyActionChosen;
		StrongChosen.Source = 1;
		StrongChosen.Target = 0;
		StrongChosen.Index = static_cast<int32>(EEnemyAction::StrongAttack);
		Planner.PlanForEvent(StrongChosen, Sim, Requests);
		if (TestEqual(TEXT("StrongAttack emits EnemyHeavyAttack"), Requests.Num(), 1))
		{
			TestEqual(TEXT("EnemyHeavyAttack cue"), Requests[0].Cue, EBattleSoundCue::EnemyHeavyAttack);
		}

		Requests.Reset();
		FBattleEvent HeavyDamage = RetaliationDamage;
		HeavyDamage.Amount = 60;
		Planner.PlanForEvent(HeavyDamage, Sim, Requests);
		if (TestEqual(TEXT("60 damage on 300 MaxHP emits DamageHeavy"), Requests.Num(), 1))
		{
			TestEqual(TEXT("DamageHeavy cue"), Requests[0].Cue, EBattleSoundCue::DamageHeavy);
		}

		// Victory & Defeat stingers
		Requests.Reset();
		FBattleEvent VictoryEvt;
		VictoryEvt.Type = EBattleEventType::Victory;
		Planner.PlanForEvent(VictoryEvt, Sim, Requests);
		if (TestEqual(TEXT("Victory emits stinger"), Requests.Num(), 1))
		{
			TestEqual(TEXT("VictoryStinger cue"), Requests[0].Cue, EBattleSoundCue::VictoryStinger);
		}
	});

	It(TEXT("computes 3-stem dynamic music targets and asymmetric attack and release smoothing"), [this]()
	{
		FBattleSetup Setup = MakeOneVsOne(42);
		FBattleSimulation Sim;
		Sim.Start(Setup);
		(void)Sim.ConsumeEvents();

		const FBattleMusicMix IdleMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::Idle, Sim);
		TestNearlyEqual(TEXT("Idle Base 0"), IdleMix.Base, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Idle Strike 0"), IdleMix.Strike, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Idle Ascended 0"), IdleMix.Ascended, 0.0f, 1e-4f);

		const FBattleMusicMix CmdMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::AwaitingCommand, Sim);
		TestNearlyEqual(TEXT("Command Base 1"), CmdMix.Base, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Command Strike 0"), CmdMix.Strike, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Command Ascended 0"), CmdMix.Ascended, 0.0f, 1e-4f);

		const FBattleMusicMix StrikeMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::Striking, Sim);
		TestNearlyEqual(TEXT("Striking Base 1"), StrikeMix.Base, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Striking Strike 1"), StrikeMix.Strike, 1.0f, 1e-4f);

		const FBattleMusicMix FinishedMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::Finished, Sim);
		TestNearlyEqual(TEXT("Finished fades Base to 0"), FinishedMix.Base, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Finished fades Strike to 0"), FinishedMix.Strike, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Finished fades Ascended to 0"), FinishedMix.Ascended, 0.0f, 1e-4f);

		// One attack half-life (0.20s) moves 0 -> 0.5; one release half-life (0.45s) moves 1 -> 0.5
		const FBattleMusicMix Swelled = FBattleAudioCuePlanner::StepMusicMix(IdleMix, StrikeMix, 0.20f);
		TestNearlyEqual(TEXT("Attack half-life reaches 0x5 at 0x20s"), Swelled.Strike, 0.5f, 1e-3f);

		const FBattleMusicMix Released = FBattleAudioCuePlanner::StepMusicMix(StrikeMix, CmdMix, 0.45f);
		TestNearlyEqual(TEXT("Release half-life reaches 0x5 at 0x45s"), Released.Strike, 0.5f, 1e-3f);
	});
}

#endif
```

- [ ] **Step 2: Run build to confirm failure**

Run: `scripts/build.sh`
Expected: FAIL — `Audio/BattleAudioCuePlanner.h` not found.

- [ ] **Step 3: Implement `BattleAudioCuePlanner.h` and `BattleAudioCuePlanner.cpp`**

Create `Source/AscendantGame/Public/Audio/BattleAudioCuePlanner.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Battle/BattleFlow.h"
#include "Data/BattleJuiceTheme.h"

struct ASCENDANTGAME_API FBattleSoundRequest
{
	EBattleSoundCue Cue = EBattleSoundCue::BattleStart;
	float VolumeMultiplier = 1.0f;
	float PitchMultiplier = 1.0f;
	int32 SourceCombatant = INDEX_NONE;
	bool bAllowAttackOverride = false;
	bool bIsUISound = false;
};

struct ASCENDANTGAME_API FBattleMusicMix
{
	float Base = 0.0f;
	float Strike = 0.0f;
	float Ascended = 0.0f;
};

/**
 * Pure-C++ UObject-free planner for rhythmic combat cues, combo pitch progression, and 3-stem dynamic battle music.
 */
class ASCENDANTGAME_API FBattleAudioCuePlanner
{
public:
	static constexpr double NormalAnticipationLead = 0.18;
	static constexpr double CounterAnticipationLead = 0.28;
	static constexpr float AttackHalfLifeSeconds = 0.20f;
	static constexpr float ReleaseHalfLifeSeconds = 0.45f;

	static float ComboPitchForLandedIndex(int32 InLandedIndex);
	static FBattleMusicMix ComputeTargetMusicMix(EBattleFlowState InFlowState, const FBattleSimulation& InSim);
	static FBattleMusicMix StepMusicMix(const FBattleMusicMix& InCurrent, const FBattleMusicMix& InTarget, float InDeltaSeconds);

	void Reset();
	void PlanForEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim, TArray<FBattleSoundRequest>& OutRequests);
	void TickChainStrike(
		const FChainStrikeRun& InRun,
		double InDisplayTime,
		bool bInAudioGuideEnabled,
		bool bInAutoStrike,
		TArray<FBattleSoundRequest>& OutRequests);
	void TickDialStrike(
		const FAscendedStrikeRun& InRun,
		double InDisplayTime,
		bool bInAudioGuideEnabled,
		bool bInAutoStrike,
		TArray<FBattleSoundRequest>& OutRequests);

private:
	static float StepChannel(float Current, float Target, float DeltaSeconds);

	uint64 AnticipatedBeatMask = 0;
	int32 LandedInCurrentStrike = 0;
	bool bWasNeedleInZone = false;
	bool bPendingCounterRetaliation = false;
};
```

Create `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp`:

```cpp
#include "Audio/BattleAudioCuePlanner.h"
#include "BattleBeatJudge.h"
#include "BattleEnemyBrain.h"

namespace
{
	FBattleSoundRequest MakeCue(
		EBattleSoundCue InCue,
		float InVolume = 1.0f,
		float InPitch = 1.0f,
		int32 InSource = INDEX_NONE,
		bool bInAllowOverride = false)
	{
		FBattleSoundRequest Req;
		Req.Cue = InCue;
		Req.VolumeMultiplier = InVolume;
		Req.PitchMultiplier = InPitch;
		Req.SourceCombatant = InSource;
		Req.bAllowAttackOverride = bInAllowOverride;
		Req.bIsUISound = false;
		return Req;
	}
}

float FBattleAudioCuePlanner::ComboPitchForLandedIndex(int32 InLandedIndex)
{
	const int32 ClampedIndex = FMath::Max(0, InLandedIndex);
	const int32 Semitones = FMath::Min(ClampedIndex * 2, 10);
	return FMath::Pow(2.0f, static_cast<float>(Semitones) / 12.0f);
}

FBattleMusicMix FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState InFlowState, const FBattleSimulation& InSim)
{
	FBattleMusicMix Target;
	if (InFlowState == EBattleFlowState::Idle || InFlowState == EBattleFlowState::Finished || InSim.IsOver())
	{
		return Target;
	}

	Target.Base = 1.0f;
	Target.Strike = (InFlowState == EBattleFlowState::Striking) ? 1.0f : 0.0f;

	for (int32 Idx = 0; Idx < InSim.NumCombatants(); ++Idx)
	{
		const FCombatantState& Combatant = InSim.GetCombatant(Idx);
		if (Combatant.Setup.Side == EBattleSide::Party && Combatant.IsAlive() && Combatant.IsAscended())
		{
			Target.Ascended = 1.0f;
			break;
		}
	}
	return Target;
}

float FBattleAudioCuePlanner::StepChannel(float Current, float Target, float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f || FMath::IsNearlyEqual(Current, Target, 1e-5f))
	{
		return FMath::IsNearlyEqual(Current, Target, 1e-5f) ? Target : Current;
	}

	const float HalfLife = (Target > Current) ? AttackHalfLifeSeconds : ReleaseHalfLifeSeconds;
	if (HalfLife <= 0.0f)
	{
		return Target;
	}
	const float Alpha = 1.0f - FMath::Pow(0.5f, DeltaSeconds / HalfLife);
	return FMath::Lerp(Current, Target, FMath::Clamp(Alpha, 0.0f, 1.0f));
}

FBattleMusicMix FBattleAudioCuePlanner::StepMusicMix(
	const FBattleMusicMix& InCurrent,
	const FBattleMusicMix& InTarget,
	float InDeltaSeconds)
{
	FBattleMusicMix Next;
	Next.Base = StepChannel(InCurrent.Base, InTarget.Base, InDeltaSeconds);
	Next.Strike = StepChannel(InCurrent.Strike, InTarget.Strike, InDeltaSeconds);
	Next.Ascended = StepChannel(InCurrent.Ascended, InTarget.Ascended, InDeltaSeconds);
	return Next;
}

void FBattleAudioCuePlanner::Reset()
{
	AnticipatedBeatMask = 0;
	LandedInCurrentStrike = 0;
	bWasNeedleInZone = false;
	bPendingCounterRetaliation = false;
}

void FBattleAudioCuePlanner::PlanForEvent(
	const FBattleEvent& InEvent,
	const FBattleSimulation& InSim,
	TArray<FBattleSoundRequest>& OutRequests)
{
	switch (InEvent.Type)
	{
	case EBattleEventType::BattleStarted:
		Reset();
		OutRequests.Add(MakeCue(EBattleSoundCue::BattleStart));
		break;

	case EBattleEventType::TurnStarted:
		if (InEvent.Source >= 0
			&& InEvent.Source < InSim.NumCombatants()
			&& InSim.GetCombatant(InEvent.Source).Setup.Side == EBattleSide::Party)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::TurnReady, 0.80f));
		}
		break;

	case EBattleEventType::ChainStrikeBegan:
		AnticipatedBeatMask = 0;
		LandedInCurrentStrike = 0;
		bPendingCounterRetaliation = false;
		break;

	case EBattleEventType::AscendedStrikeBegan:
		LandedInCurrentStrike = 0;
		bWasNeedleInZone = false;
		bPendingCounterRetaliation = false;
		break;

	case EBattleEventType::BeatJudged:
		if (InEvent.BeatResult == EBeatResult::Perfect || InEvent.BeatResult == EBeatResult::Good)
		{
			const float Pitch = ComboPitchForLandedIndex(LandedInCurrentStrike);
			++LandedInCurrentStrike;
			const bool bPerfect = (InEvent.BeatResult == EBeatResult::Perfect);
			OutRequests.Add(MakeCue(
				bPerfect ? EBattleSoundCue::StrikePerfect : EBattleSoundCue::StrikeGood,
				bPerfect ? 1.0f : 0.88f,
				Pitch,
				InEvent.Source,
				/*bInAllowOverride=*/true));
		}
		else
		{
			bPendingCounterRetaliation = InEvent.bFlag;
			OutRequests.Add(MakeCue(EBattleSoundCue::StrikeMiss, 0.92f));
		}
		break;

	case EBattleEventType::ChainStrikeEnded:
		AnticipatedBeatMask = 0;
		LandedInCurrentStrike = 0;
		bPendingCounterRetaliation = false;
		if (InEvent.bFlag)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::ChainComplete, 1.0f, 1.0f));
		}
		break;

	case EBattleEventType::DialJudged:
		if (InEvent.bFlag)
		{
			const float Pitch = ComboPitchForLandedIndex(LandedInCurrentStrike);
			++LandedInCurrentStrike;
			OutRequests.Add(MakeCue(EBattleSoundCue::DialHit, 0.95f, Pitch, InEvent.Source, /*bInAllowOverride=*/true));
		}
		else
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::DialMiss, 0.90f));
		}
		break;

	case EBattleEventType::AscendedStrikeEnded:
		LandedInCurrentStrike = 0;
		bWasNeedleInZone = false;
		break;

	case EBattleEventType::EnemyActionChosen:
	{
		const EEnemyAction Action = static_cast<EEnemyAction>(InEvent.Index);
		if (Action == EEnemyAction::StrongAttack)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::EnemyHeavyAttack, 1.0f, 1.0f, InEvent.Source, true));
		}
		else if (Action == EEnemyAction::BasicAttack)
		{
			OutRequests.Add(MakeCue(EBattleSoundCue::EnemyAttack, 0.92f, 1.0f, InEvent.Source, true));
		}
		break;
	}

	case EBattleEventType::EnemyBuffed:
		OutRequests.Add(MakeCue(EBattleSoundCue::EnemyBuff, 0.95f));
		break;

	case EBattleEventType::DamageDealt:
	{
		const bool bEnemyAttacker = (InEvent.Source >= 0
			&& InEvent.Source < InSim.NumCombatants()
			&& InSim.GetCombatant(InEvent.Source).Setup.Side == EBattleSide::Enemy);
		if (bEnemyAttacker)
		{
			if (bPendingCounterRetaliation)
			{
				bPendingCounterRetaliation = false;
				OutRequests.Add(MakeCue(EBattleSoundCue::CounterAttack, 1.0f));
			}

			bool bHeavy = false;
			if (InEvent.Target >= 0 && InEvent.Target < InSim.NumCombatants())
			{
				const int32 VictimMaxHP = InSim.GetCombatant(InEvent.Target).Setup.Stats.MaxHP;
				bHeavy = (VictimMaxHP > 0) && (InEvent.Amount * 5 >= VictimMaxHP);
			}
			OutRequests.Add(MakeCue(bHeavy ? EBattleSoundCue::DamageHeavy : EBattleSoundCue::DamageLight, bHeavy ? 1.0f : 0.90f));
		}
		break;
	}

	case EBattleEventType::Defended:
		OutRequests.Add(MakeCue(EBattleSoundCue::Defend, 0.92f));
		break;

	case EBattleEventType::Healed:
		OutRequests.Add(MakeCue(EBattleSoundCue::Heal, 0.90f));
		break;

	case EBattleEventType::Ascended:
		OutRequests.Add(MakeCue(EBattleSoundCue::AscendTransform, 1.0f));
		break;

	case EBattleEventType::AscensionEnded:
		OutRequests.Add(MakeCue(EBattleSoundCue::AscensionEnd, 0.88f));
		break;

	case EBattleEventType::MasteryLevelUp:
		OutRequests.Add(MakeCue(EBattleSoundCue::MasteryUp, 1.0f));
		break;

	case EBattleEventType::CombatantDefeated:
		OutRequests.Add(MakeCue(EBattleSoundCue::CombatantDefeated, 1.0f));
		break;

	case EBattleEventType::Victory:
		OutRequests.Add(MakeCue(EBattleSoundCue::VictoryStinger, 1.0f));
		break;

	case EBattleEventType::Defeat:
		OutRequests.Add(MakeCue(EBattleSoundCue::DefeatStinger, 1.0f));
		break;

	default:
		break;
	}
}

void FBattleAudioCuePlanner::TickChainStrike(
	const FChainStrikeRun& InRun,
	double InDisplayTime,
	bool bInAudioGuideEnabled,
	bool bInAutoStrike,
	TArray<FBattleSoundRequest>& OutRequests)
{
	if (!bInAudioGuideEnabled || bInAutoStrike || InRun.IsFinished())
	{
		return;
	}

	const FChainStrikeDefinition& Def = InRun.GetDefinition();
	const double WindowMult = FBattleBeatJudge::WindowMultiplier(InRun.GetTiming());
	const int32 CounterBeatIdx = InRun.GetCounterBeatIndex();
	const int32 MaxTrackableBeats = FMath::Min(Def.Beats.Num(), 64);

	for (int32 BeatIndex = FMath::Max(0, InRun.GetCurrentBeat()); BeatIndex < MaxTrackableBeats; ++BeatIndex)
	{
		const uint64 Bit = (1ull << static_cast<uint32>(BeatIndex));
		if ((AnticipatedBeatMask & Bit) != 0)
		{
			continue;
		}

		const FBeatDefinition& Beat = Def.Beats[BeatIndex];
		const bool bIsCounter = (BeatIndex == CounterBeatIdx);
		const double LeadSeconds = bIsCounter ? CounterAnticipationLead : NormalAnticipationLead;
		const double GoodWindowScaled = Beat.GoodWindow * WindowMult;
		const double DeltaToBeat = Beat.TargetTime - InDisplayTime;

		if (DeltaToBeat <= LeadSeconds && DeltaToBeat >= -GoodWindowScaled)
		{
			AnticipatedBeatMask |= Bit;
			OutRequests.Add(MakeCue(
				bIsCounter ? EBattleSoundCue::CounterWarning : EBattleSoundCue::BeatAnticipation,
				bIsCounter ? 0.96f : 0.72f));
		}
	}
}

void FBattleAudioCuePlanner::TickDialStrike(
	const FAscendedStrikeRun& InRun,
	double InDisplayTime,
	bool bInAudioGuideEnabled,
	bool bInAutoStrike,
	TArray<FBattleSoundRequest>& OutRequests)
{
	if (InRun.IsFinished())
	{
		bWasNeedleInZone = false;
		return;
	}

	const bool bInZoneNow = InRun.IsInZone(InRun.NeedlePosition(InDisplayTime));
	if (bInAudioGuideEnabled && !bInAutoStrike && bInZoneNow && !bWasNeedleInZone)
	{
		OutRequests.Add(MakeCue(EBattleSoundCue::DialZoneEnter, 0.75f));
	}
	bWasNeedleInZone = bInZoneNow;
}
```

- [ ] **Step 4: Build and run targeted tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Audio.Planner`
Expected: `BUILD OK` and `PASS` on all 5 `Ascendant.Game.Audio.Planner` specs.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Audio/BattleAudioCuePlanner.h Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp
git commit -m "feat(audio): add pure-C++ FBattleAudioCuePlanner for rhythmic cues and music stems"
```

---

### Task 4: Pure-C++ `FBattleVfxCuePlanner` (World Bursts & Combatant Auras)

**Files:**
- Create: `Source/AscendantGame/Public/VFX/BattleVfxCuePlanner.h`
- Create: `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp`
- Create: `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp`

**Interfaces:**
- Consumes: `EBattleVfxCue` (`Data/BattleJuiceTheme.h`), `FBattleSimulation`, `FBattleEvent`
- Produces:
  - `FBattleVfxCombatantAnchor` (`BaseLocation`, `FocusLocation`, `BaseTint`)
  - `FBattleVfxSpawnRequest` (`Cue`, `Location`, `Rotation`, `Scale`, `Tint`, `TargetCombatant`, `bAllowHitVfxOverride`)
  - `FBattleAuraChange` (`CombatantIndex`, `AuraCue`, `bActive`, `Tint`)
  - `FBattleVfxCuePlanner`:
    - `void Reset(int32 InNumCombatants = 0);`
    - `void PlanForEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim, TConstArrayView<FBattleVfxCombatantAnchor> InAnchors, TArray<FBattleVfxSpawnRequest>& OutBursts, TArray<FBattleAuraChange>& OutAuraChanges);`
    - `bool IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const;`

- [ ] **Step 1: Write failing tests in `BattleVfxCuePlannerTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp`:

```cpp
#include "VFX/BattleVfxCuePlanner.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleVfxCuePlannerSpec, "Ascendant.Game.VFX.Planner", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleVfxCuePlannerSpec)

void FBattleVfxCuePlannerSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("plans Perfect and Good bursts with attacker-to-target orientation and 1x35 vs 1x0 scale"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		TArray<FBattleVfxCombatantAnchor> Anchors;
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 0.0, 0.0), FVector(-300.0, 0.0, 135.0), FLinearColor(0.8f, 0.2f, 0.2f) });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 135.0), FLinearColor(0.3f, 0.5f, 0.3f) });

		FBattleVfxCuePlanner Planner;
		Planner.Reset(2);

		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;

		FBattleEvent PerfectBeat;
		PerfectBeat.Type = EBattleEventType::BeatJudged;
		PerfectBeat.Source = 0;
		PerfectBeat.Target = 1;
		PerfectBeat.BeatResult = EBeatResult::Perfect;
		Planner.PlanForEvent(PerfectBeat, Sim, Anchors, Bursts, AuraChanges);

		if (TestEqual(TEXT("Perfect beat spawns one burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Cue is PerfectHit"), Bursts[0].Cue, EBattleVfxCue::PerfectHit);
			TestTrue(TEXT("Spawned at target focus"), Bursts[0].Location.Equals(Anchors[1].FocusLocation, 1e-3));
			TestNearlyEqual(TEXT("Oriented +X from hero to enemy"), static_cast<float>(Bursts[0].Rotation.Yaw), 0.0f, 1e-2f);
			TestNearlyEqual(TEXT("Perfect scale is 1x35"), Bursts[0].Scale, 1.35f, 1e-4f);
			TestEqual(TEXT("TargetCombatant is enemy 1"), Bursts[0].TargetCombatant, 1);
			TestTrue(TEXT("Allows HitVfxOverride"), Bursts[0].bAllowHitVfxOverride);
		}

		Bursts.Reset();
		FBattleEvent GoodBeat = PerfectBeat;
		GoodBeat.BeatResult = EBeatResult::Good;
		Planner.PlanForEvent(GoodBeat, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Good beat spawns one burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Cue is GoodHit"), Bursts[0].Cue, EBattleVfxCue::GoodHit);
			TestNearlyEqual(TEXT("Good scale is 1x0"), Bursts[0].Scale, 1.0f, 1e-4f);
		}
	});

	It(TEXT("plans CounterFlash and selects HeavyHit at 20 percent MaxHP threshold on enemy damage"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42)); // Hero 0 MaxHP = 300, Enemy 1 MaxHP = 120
		(void)Sim.ConsumeEvents();

		TArray<FBattleVfxCombatantAnchor> Anchors;
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 0.0, 0.0), FVector(-300.0, 0.0, 135.0), FLinearColor::Red });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 135.0), FLinearColor::Blue });

		FBattleVfxCuePlanner Planner;
		Planner.Reset(2);

		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;

		// Scheduled counter flashes at enemy focus
		FBattleEvent Scheduled;
		Scheduled.Type = EBattleEventType::CounterBeatScheduled;
		Scheduled.Source = 1;
		Scheduled.Target = 0;
		Scheduled.Index = 2;
		Planner.PlanForEvent(Scheduled, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("CounterBeatScheduled spawns CounterFlash"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Cue CounterFlash"), Bursts[0].Cue, EBattleVfxCue::CounterFlash);
			TestNearlyEqual(TEXT("CounterFlash scale 1x2"), Bursts[0].Scale, 1.2f, 1e-4f);
			TestTrue(TEXT("At enemy focus"), Bursts[0].Location.Equals(Anchors[1].FocusLocation, 1e-3));
		}

		// Missed counter beat primes retaliation CounterFlash + EnemyHit/HeavyHit
		Bursts.Reset();
		FBattleEvent MissedCounter;
		MissedCounter.Type = EBattleEventType::BeatJudged;
		MissedCounter.Source = 0;
		MissedCounter.Target = 1;
		MissedCounter.BeatResult = EBeatResult::Miss;
		MissedCounter.bFlag = true;
		Planner.PlanForEvent(MissedCounter, Sim, Anchors, Bursts, AuraChanges);
		TestEqual(TEXT("Miss alone spawns no burst"), Bursts.Num(), 0);

		FBattleEvent LightCounterHit;
		LightCounterHit.Type = EBattleEventType::DamageDealt;
		LightCounterHit.Source = 1;
		LightCounterHit.Target = 0;
		LightCounterHit.Amount = 59; // < 20% of 300 -> EnemyHit
		Planner.PlanForEvent(LightCounterHit, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Missed counter retaliation spawns CounterFlash and EnemyHit"), Bursts.Num(), 2))
		{
			TestEqual(TEXT("First burst CounterFlash"), Bursts[0].Cue, EBattleVfxCue::CounterFlash);
			TestEqual(TEXT("Second burst EnemyHit"), Bursts[1].Cue, EBattleVfxCue::EnemyHit);
			TestNearlyEqual(TEXT("EnemyHit scale 0x95"), Bursts[1].Scale, 0.95f, 1e-4f);
		}

		// 60 damage == 20% of 300 MaxHP -> HeavyHit (1.3x)
		Bursts.Reset();
		FBattleEvent HeavyEnemyHit = LightCounterHit;
		HeavyEnemyHit.Amount = 60;
		Planner.PlanForEvent(HeavyEnemyHit, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Normal heavy enemy hit spawns one burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("HeavyHit at >= 20 percent MaxHP"), Bursts[0].Cue, EBattleVfxCue::HeavyHit);
			TestNearlyEqual(TEXT("HeavyHit scale 1x3"), Bursts[0].Scale, 1.3f, 1e-4f);
		}
	});

	It(TEXT("tracks persistent aura transitions across Ascended EnemyBuffed Defended TurnStarted and CombatantDefeated"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		TArray<FBattleVfxCombatantAnchor> Anchors;
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 0.0, 0.0), FVector(-300.0, 0.0, 135.0), FLinearColor::Red });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 135.0), FLinearColor::Blue });

		FBattleVfxCuePlanner Planner;
		Planner.Reset(2);

		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;

		// Defend activates DefendAura; hero's next TurnStarted clears it
		FBattleEvent DefendEvt;
		DefendEvt.Type = EBattleEventType::Defended;
		DefendEvt.Source = 0;
		Planner.PlanForEvent(DefendEvt, Sim, Anchors, Bursts, AuraChanges);
		TestTrue(TEXT("DefendAura active on hero"), Planner.IsAuraActive(0, EBattleVfxCue::DefendAura));
		TestEqual(TEXT("One aura activation emitted"), AuraChanges.Num(), 1);

		AuraChanges.Reset();
		FBattleEvent HeroTurnEvt;
		HeroTurnEvt.Type = EBattleEventType::TurnStarted;
		HeroTurnEvt.Source = 0;
		Planner.PlanForEvent(HeroTurnEvt, Sim, Anchors, Bursts, AuraChanges);
		TestFalse(TEXT("DefendAura cleared on hero next TurnStarted"), Planner.IsAuraActive(0, EBattleVfxCue::DefendAura));
		TestEqual(TEXT("One aura deactivation emitted"), AuraChanges.Num(), 1);

		// Ascend spawns AscendExplosion (1.5x) + activates AscensionAura; AscensionEnded clears it
		Bursts.Reset();
		AuraChanges.Reset();
		FBattleEvent AscendEvt;
		AscendEvt.Type = EBattleEventType::Ascended;
		AscendEvt.Source = 0;
		Planner.PlanForEvent(AscendEvt, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Ascend spawns AscendExplosion"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("AscendExplosion cue"), Bursts[0].Cue, EBattleVfxCue::AscendExplosion);
			TestNearlyEqual(TEXT("AscendExplosion scale 1x5"), Bursts[0].Scale, 1.5f, 1e-4f);
		}
		TestTrue(TEXT("AscensionAura active"), Planner.IsAuraActive(0, EBattleVfxCue::AscensionAura));

		// EnemyBuffed activates EnemyBuffAura once (refreshing does not emit duplicate) and CombatantDefeated clears all auras + spawns DefeatBurst
		Bursts.Reset();
		AuraChanges.Reset();
		FBattleEvent BuffEvt;
		BuffEvt.Type = EBattleEventType::EnemyBuffed;
		BuffEvt.Source = 1;
		Planner.PlanForEvent(BuffEvt, Sim, Anchors, Bursts, AuraChanges);
		TestTrue(TEXT("EnemyBuffAura active on enemy"), Planner.IsAuraActive(1, EBattleVfxCue::EnemyBuffAura));
		TestEqual(TEXT("First buff emits 1 aura change"), AuraChanges.Num(), 1);

		AuraChanges.Reset();
		Planner.PlanForEvent(BuffEvt, Sim, Anchors, Bursts, AuraChanges);
		TestEqual(TEXT("Re-buff while active emits 0 duplicate changes"), AuraChanges.Num(), 0);

		Bursts.Reset();
		AuraChanges.Reset();
		FBattleEvent DefeatEvt;
		DefeatEvt.Type = EBattleEventType::CombatantDefeated;
		DefeatEvt.Source = 0;
		DefeatEvt.Target = 1;
		Planner.PlanForEvent(DefeatEvt, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("CombatantDefeated spawns DefeatBurst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("DefeatBurst cue"), Bursts[0].Cue, EBattleVfxCue::DefeatBurst);
		}
		TestFalse(TEXT("EnemyBuffAura cleared on defeat"), Planner.IsAuraActive(1, EBattleVfxCue::EnemyBuffAura));
		TestEqual(TEXT("Defeat emitted deactivation for active EnemyBuffAura"), AuraChanges.Num(), 1);
	});
}

#endif
```

- [ ] **Step 2: Run build to confirm failure**

Run: `scripts/build.sh`
Expected: FAIL — `VFX/BattleVfxCuePlanner.h` not found.

- [ ] **Step 3: Implement `BattleVfxCuePlanner.h` and `BattleVfxCuePlanner.cpp`**

Create `Source/AscendantGame/Public/VFX/BattleVfxCuePlanner.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "BattleSimulation.h"
#include "Containers/ArrayView.h"
#include "Data/BattleJuiceTheme.h"

struct ASCENDANTGAME_API FBattleVfxCombatantAnchor
{
	FVector BaseLocation = FVector::ZeroVector;
	FVector FocusLocation = FVector::ZeroVector;
	FLinearColor BaseTint = FLinearColor::White;
};

struct ASCENDANTGAME_API FBattleVfxSpawnRequest
{
	EBattleVfxCue Cue = EBattleVfxCue::GoodHit;
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float Scale = 1.0f;
	FLinearColor Tint = FLinearColor::White;
	int32 TargetCombatant = INDEX_NONE;
	bool bAllowHitVfxOverride = false;
};

struct ASCENDANTGAME_API FBattleAuraChange
{
	int32 CombatantIndex = INDEX_NONE;
	EBattleVfxCue AuraCue = EBattleVfxCue::AscensionAura;
	bool bActive = false;
	FLinearColor Tint = FLinearColor::White;
};

/**
 * Pure-C++ UObject-free planner for one-shot world-space Niagara bursts and persistent combatant aura loops.
 */
class ASCENDANTGAME_API FBattleVfxCuePlanner
{
public:
	void Reset(int32 InNumCombatants = 0);

	void PlanForEvent(
		const FBattleEvent& InEvent,
		const FBattleSimulation& InSim,
		TConstArrayView<FBattleVfxCombatantAnchor> InAnchors,
		TArray<FBattleVfxSpawnRequest>& OutBursts,
		TArray<FBattleAuraChange>& OutAuraChanges);

	bool IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const;

private:
	static uint8 AuraBit(EBattleVfxCue InAuraCue);
	static FRotator OrientationFromTo(const FVector& From, const FVector& To);
	static FBattleVfxCombatantAnchor SafeAnchor(TConstArrayView<FBattleVfxCombatantAnchor> InAnchors, int32 InIndex);

	void EnsureCapacity(int32 InCombatantIndex);
	void SetAuraState(
		int32 InCombatantIndex,
		EBattleVfxCue InAuraCue,
		bool bInActive,
		const FLinearColor& InTint,
		TArray<FBattleAuraChange>& OutAuraChanges);
	void ClearAllAurasForCombatant(int32 InCombatantIndex, TArray<FBattleAuraChange>& OutAuraChanges);

	TArray<uint8> ActiveAuraMasks;
	bool bPendingCounterRetaliation = false;
};
```

Create `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp`:

```cpp
#include "VFX/BattleVfxCuePlanner.h"

namespace
{
	constexpr FLinearColor GoldTint(1.0f, 0.85f, 0.30f);
	constexpr FLinearColor VioletCounterTint(0.68f, 0.30f, 0.95f);
	constexpr FLinearColor EmeraldHealTint(0.22f, 0.92f, 0.52f);
	constexpr FLinearColor HeavyImpactTint(1.0f, 0.38f, 0.22f);
	constexpr FLinearColor ShieldAuraTint(0.35f, 0.68f, 0.98f);
	constexpr FLinearColor EnemyBuffTint(0.95f, 0.42f, 0.20f);
}

void FBattleVfxCuePlanner::Reset(int32 InNumCombatants)
{
	ActiveAuraMasks.Reset();
	if (InNumCombatants > 0)
	{
		ActiveAuraMasks.SetNumZeroed(InNumCombatants);
	}
	bPendingCounterRetaliation = false;
}

uint8 FBattleVfxCuePlanner::AuraBit(EBattleVfxCue InAuraCue)
{
	switch (InAuraCue)
	{
	case EBattleVfxCue::AscensionAura:
		return 1u << 0;
	case EBattleVfxCue::EnemyBuffAura:
		return 1u << 1;
	case EBattleVfxCue::DefendAura:
		return 1u << 2;
	default:
		return 0u;
	}
}

FRotator FBattleVfxCuePlanner::OrientationFromTo(const FVector& From, const FVector& To)
{
	const FVector Delta = To - From;
	return Delta.IsNearlyZero() ? FRotator::ZeroRotator : Delta.Rotation();
}

FBattleVfxCombatantAnchor FBattleVfxCuePlanner::SafeAnchor(
	TConstArrayView<FBattleVfxCombatantAnchor> InAnchors,
	int32 InIndex)
{
	return InAnchors.IsValidIndex(InIndex) ? InAnchors[InIndex] : FBattleVfxCombatantAnchor();
}

void FBattleVfxCuePlanner::EnsureCapacity(int32 InCombatantIndex)
{
	if (InCombatantIndex >= ActiveAuraMasks.Num())
	{
		ActiveAuraMasks.SetNumZeroed(InCombatantIndex + 1);
	}
}

bool FBattleVfxCuePlanner::IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const
{
	const uint8 Bit = AuraBit(InAuraCue);
	if (Bit == 0u || !ActiveAuraMasks.IsValidIndex(InCombatantIndex))
	{
		return false;
	}
	return (ActiveAuraMasks[InCombatantIndex] & Bit) != 0u;
}

void FBattleVfxCuePlanner::SetAuraState(
	int32 InCombatantIndex,
	EBattleVfxCue InAuraCue,
	bool bInActive,
	const FLinearColor& InTint,
	TArray<FBattleAuraChange>& OutAuraChanges)
{
	const uint8 Bit = AuraBit(InAuraCue);
	if (InCombatantIndex < 0 || Bit == 0u)
	{
		return;
	}

	EnsureCapacity(InCombatantIndex);
	const bool bCurrentlyActive = (ActiveAuraMasks[InCombatantIndex] & Bit) != 0u;
	if (bCurrentlyActive == bInActive)
	{
		return;
	}

	if (bInActive)
	{
		ActiveAuraMasks[InCombatantIndex] |= Bit;
	}
	else
	{
		ActiveAuraMasks[InCombatantIndex] &= static_cast<uint8>(~Bit);
	}

	FBattleAuraChange Change;
	Change.CombatantIndex = InCombatantIndex;
	Change.AuraCue = InAuraCue;
	Change.bActive = bInActive;
	Change.Tint = InTint;
	OutAuraChanges.Add(Change);
}

void FBattleVfxCuePlanner::ClearAllAurasForCombatant(
	int32 InCombatantIndex,
	TArray<FBattleAuraChange>& OutAuraChanges)
{
	SetAuraState(InCombatantIndex, EBattleVfxCue::AscensionAura, false, FLinearColor::White, OutAuraChanges);
	SetAuraState(InCombatantIndex, EBattleVfxCue::EnemyBuffAura, false, FLinearColor::White, OutAuraChanges);
	SetAuraState(InCombatantIndex, EBattleVfxCue::DefendAura, false, FLinearColor::White, OutAuraChanges);
}

void FBattleVfxCuePlanner::PlanForEvent(
	const FBattleEvent& InEvent,
	const FBattleSimulation& InSim,
	TConstArrayView<FBattleVfxCombatantAnchor> InAnchors,
	TArray<FBattleVfxSpawnRequest>& OutBursts,
	TArray<FBattleAuraChange>& OutAuraChanges)
{
	const FBattleVfxCombatantAnchor SourceAnchor = SafeAnchor(InAnchors, InEvent.Source);
	const FBattleVfxCombatantAnchor TargetAnchor = SafeAnchor(InAnchors, InEvent.Target);

	switch (InEvent.Type)
	{
	case EBattleEventType::BattleStarted:
		Reset(InSim.NumCombatants());
		break;

	case EBattleEventType::TurnStarted:
		SetAuraState(InEvent.Source, EBattleVfxCue::DefendAura, false, ShieldAuraTint, OutAuraChanges);
		break;

	case EBattleEventType::ChainStrikeBegan:
	case EBattleEventType::ChainStrikeEnded:
		bPendingCounterRetaliation = false;
		break;

	case EBattleEventType::CounterBeatScheduled:
	{
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::CounterFlash;
		Burst.Location = SourceAnchor.FocusLocation;
		Burst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
		Burst.Scale = 1.2f;
		Burst.Tint = VioletCounterTint;
		OutBursts.Add(Burst);
		break;
	}

	case EBattleEventType::BeatJudged:
		if (InEvent.BeatResult == EBeatResult::Perfect || InEvent.BeatResult == EBeatResult::Good)
		{
			const bool bPerfect = (InEvent.BeatResult == EBeatResult::Perfect);
			FBattleVfxSpawnRequest Burst;
			Burst.Cue = bPerfect ? EBattleVfxCue::PerfectHit : EBattleVfxCue::GoodHit;
			Burst.Location = TargetAnchor.FocusLocation;
			Burst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
			Burst.Scale = bPerfect ? 1.35f : 1.0f;
			Burst.Tint = bPerfect
				? FLinearColor::LerpUsingHSV(SourceAnchor.BaseTint, GoldTint, 0.55f)
				: SourceAnchor.BaseTint;
			Burst.TargetCombatant = InEvent.Target;
			Burst.bAllowHitVfxOverride = true;
			OutBursts.Add(Burst);
		}
		else if (InEvent.bFlag)
		{
			bPendingCounterRetaliation = true;
		}
		break;

	case EBattleEventType::DialJudged:
		if (InEvent.bFlag)
		{
			FBattleVfxSpawnRequest Burst;
			Burst.Cue = EBattleVfxCue::GoodHit;
			Burst.Location = TargetAnchor.FocusLocation;
			Burst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
			Burst.Scale = 1.0f;
			Burst.Tint = FLinearColor::LerpUsingHSV(SourceAnchor.BaseTint, GoldTint, 0.35f);
			Burst.TargetCombatant = InEvent.Target;
			Burst.bAllowHitVfxOverride = true;
			OutBursts.Add(Burst);
		}
		break;

	case EBattleEventType::DamageDealt:
	{
		const bool bEnemyAttacker = (InEvent.Source >= 0
			&& InEvent.Source < InSim.NumCombatants()
			&& InSim.GetCombatant(InEvent.Source).Setup.Side == EBattleSide::Enemy);
		if (bEnemyAttacker)
		{
			if (bPendingCounterRetaliation)
			{
				bPendingCounterRetaliation = false;
				FBattleVfxSpawnRequest CounterBurst;
				CounterBurst.Cue = EBattleVfxCue::CounterFlash;
				CounterBurst.Location = TargetAnchor.FocusLocation;
				CounterBurst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
				CounterBurst.Scale = 1.2f;
				CounterBurst.Tint = VioletCounterTint;
				OutBursts.Add(CounterBurst);
			}

			bool bHeavy = false;
			if (InEvent.Target >= 0 && InEvent.Target < InSim.NumCombatants())
			{
				const int32 VictimMaxHP = InSim.GetCombatant(InEvent.Target).Setup.Stats.MaxHP;
				bHeavy = (VictimMaxHP > 0) && (InEvent.Amount * 5 >= VictimMaxHP);
			}

			FBattleVfxSpawnRequest HitBurst;
			HitBurst.Cue = bHeavy ? EBattleVfxCue::HeavyHit : EBattleVfxCue::EnemyHit;
			HitBurst.Location = TargetAnchor.FocusLocation;
			HitBurst.Rotation = OrientationFromTo(SourceAnchor.FocusLocation, TargetAnchor.FocusLocation);
			HitBurst.Scale = bHeavy ? 1.3f : 0.95f;
			HitBurst.Tint = bHeavy ? HeavyImpactTint : SourceAnchor.BaseTint;
			HitBurst.TargetCombatant = InEvent.Target;
			HitBurst.bAllowHitVfxOverride = true;
			OutBursts.Add(HitBurst);
		}
		break;
	}

	case EBattleEventType::Healed:
	{
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::HealShimmer;
		Burst.Location = TargetAnchor.FocusLocation;
		Burst.Rotation = FRotator::ZeroRotator;
		Burst.Scale = 1.0f;
		Burst.Tint = EmeraldHealTint;
		OutBursts.Add(Burst);
		break;
	}

	case EBattleEventType::Defended:
		SetAuraState(InEvent.Source, EBattleVfxCue::DefendAura, true, ShieldAuraTint, OutAuraChanges);
		break;

	case EBattleEventType::Ascended:
	{
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::AscendExplosion;
		Burst.Location = SourceAnchor.FocusLocation;
		Burst.Rotation = FRotator::ZeroRotator;
		Burst.Scale = 1.5f;
		Burst.Tint = GoldTint;
		OutBursts.Add(Burst);

		const FLinearColor AscendAuraTint = FLinearColor::LerpUsingHSV(SourceAnchor.BaseTint, GoldTint, 0.6f);
		SetAuraState(InEvent.Source, EBattleVfxCue::AscensionAura, true, AscendAuraTint, OutAuraChanges);
		break;
	}

	case EBattleEventType::AscensionEnded:
		SetAuraState(InEvent.Source, EBattleVfxCue::AscensionAura, false, GoldTint, OutAuraChanges);
		break;

	case EBattleEventType::EnemyBuffed:
		SetAuraState(InEvent.Source, EBattleVfxCue::EnemyBuffAura, true, EnemyBuffTint, OutAuraChanges);
		break;

	case EBattleEventType::EnemyBuffEnded:
		SetAuraState(InEvent.Source, EBattleVfxCue::EnemyBuffAura, false, EnemyBuffTint, OutAuraChanges);
		break;

	case EBattleEventType::CombatantDefeated:
	{
		FBattleVfxSpawnRequest Burst;
		Burst.Cue = EBattleVfxCue::DefeatBurst;
		Burst.Location = TargetAnchor.FocusLocation;
		Burst.Rotation = FRotator::ZeroRotator;
		Burst.Scale = 1.25f;
		Burst.Tint = TargetAnchor.BaseTint;
		OutBursts.Add(Burst);

		ClearAllAurasForCombatant(InEvent.Target, OutAuraChanges);
		break;
	}

	default:
		break;
	}
}
```

- [ ] **Step 4: Build and run targeted tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.VFX.Planner`
Expected: `BUILD OK` and `PASS` on all 3 `Ascendant.Game.VFX.Planner` specs.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/VFX/BattleVfxCuePlanner.h Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp
git commit -m "feat(vfx): add pure-C++ FBattleVfxCuePlanner for world bursts and combatant auras"
```

---

### Task 5: Runtime `UBattleAudioPlayer` & `UBattleVfxPlayer` + Director & Combatant Integration

**Files:**
- Create: `Source/AscendantGame/Public/Audio/BattleAudioPlayer.h`
- Create: `Source/AscendantGame/Private/Audio/BattleAudioPlayer.cpp`
- Create: `Source/AscendantGame/Public/VFX/BattleVfxPlayer.h`
- Create: `Source/AscendantGame/Private/VFX/BattleVfxPlayer.cpp`
- Modify: `Source/AscendantGame/Public/Arena/BattleCombatantActor.h`
- Modify: `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp`
- Modify: `Source/AscendantGame/Public/Battle/BattleDirector.h`
- Modify: `Source/AscendantGame/Private/Battle/BattleDirector.cpp`
- Create: `Source/AscendantGame/Private/Tests/BattleJuiceWorldTests.cpp`

**Interfaces:**
- Consumes: `FBattleAudioCuePlanner`, `FBattleVfxCuePlanner`, `UBattleJuiceTheme`, `FCombatantJuiceOverrides`, `UAscendantUserSettings`
- Produces:
  - `UBattleAudioPlayer`:
    - `void InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter);`
    - `void Shutdown();`
    - `void SetUserAudioSettings(int32 InMusicVolumePercent, int32 InSfxVolumePercent, bool bInAudioBeatGuide);`
    - `void RefreshFromUserSettings();`
    - `void HandleBattleEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim);`
    - `void TickStrikeAudio(const FBattleFlow& InFlow, double InNowSeconds);`
    - `void TickMusic(float InDeltaSeconds, EBattleFlowState InFlowState, const FBattleSimulation& InSim);`
    - `void PlayUICue(EBattleSoundCue InCue);`
    - Diagnostics for headless tests: `int32 GetTriggeredCueCount(EBattleSoundCue InCue) const;`, `float GetLastPitchMultiplier() const;`, `FBattleMusicMix GetCurrentMusicMix() const;`, `int32 GetMusicVolumePercent() const;`, `int32 GetSfxVolumePercent() const;`, `bool IsAudioBeatGuideEnabled() const;`
  - `UBattleVfxPlayer`:
    - `void InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter);`
    - `void Shutdown(TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors);`
    - `void HandleBattleEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim, TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors);`
    - Diagnostics for headless tests: `int32 GetTriggeredBurstCount(EBattleVfxCue InCue) const;`, `bool IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const;`
  - `ABattleCombatantActor`:
    - `FLinearColor GetBaseTint() const;`
    - `void SetAuraEffect(EBattleVfxCue InAuraCue, UNiagaraSystem* InSystem, const FLinearColor& InTint);`
    - `void ClearAuraEffect(EBattleVfxCue InAuraCue);`
    - `void ClearAllAuraEffects();`
    - `bool HasLogicalAura(EBattleVfxCue InAuraCue) const;`
  - `ABattleDirector`:
    - `UBattleAudioPlayer* GetAudioPlayer() const;`
    - `UBattleVfxPlayer* GetVfxPlayer() const;`
    - `void RefreshAudioSettings();`

- [ ] **Step 1: Write failing tests in `BattleJuiceWorldTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleJuiceWorldTests.cpp`:

```cpp
#include "Audio/BattleAudioPlayer.h"
#include "VFX/BattleVfxPlayer.h"
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Data/BattleJuiceTheme.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "NiagaraSystem.h"
#include "Sound/SoundWave.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedJuiceTestWorld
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

		~FScopedJuiceTestWorld()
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

BEGIN_DEFINE_SPEC(FBattleJuiceWorldSpec, "Ascendant.Game.Battle.JuiceWorld", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleJuiceWorldSpec)

void FBattleJuiceWorldSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("drives audio cues combo pitch music mix bursts and combatant auras headlessly with zero warnings"), [this]()
	{
		FScopedJuiceTestWorld TestWorld;
		if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
		{
			return;
		}

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		if (!TestNotNull(TEXT("Director spawned"), Director))
		{
			return;
		}

		UBattleJuiceTheme* Theme = NewObject<UBattleJuiceTheme>(GetTransientPackage());
		Theme->SetSound(EBattleSoundCue::BattleStart, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceStart")));
		Theme->SetSound(EBattleSoundCue::BeatAnticipation, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceAnticipation")));
		Theme->SetSound(EBattleSoundCue::StrikePerfect, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuicePerfect")));
		Theme->SetSound(EBattleSoundCue::ChainComplete, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceChainComplete")));
		Theme->SetSound(EBattleSoundCue::Defend, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceDefend")));
		Theme->SetSound(EBattleSoundCue::MenuConfirm, NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceMenuConfirm")));
		Theme->SetMusicStems(
			NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceMusicBase")),
			NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceMusicStrike")),
			NewObject<USoundWave>(GetTransientPackage(), TEXT("SW_JuiceMusicAscended")));
		Theme->SetEffect(EBattleVfxCue::PerfectHit, NewObject<UNiagaraSystem>(GetTransientPackage(), TEXT("NS_JuicePerfect")));
		Theme->SetEffect(EBattleVfxCue::DefendAura, NewObject<UNiagaraSystem>(GetTransientPackage(), TEXT("NS_JuiceDefendAura")));

		UBattleEncounterDefinition* Encounter = MakeTransientEncounter(1, 1, 42);
		Encounter->Enemies[0]->MaxHP = 900;
		Encounter->SetJuiceTheme(Theme);

		double FakeNow = 50.0;
		Director->Encounter = Encounter;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->bAutoPlay = false;
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		UBattleAudioPlayer* Audio = Director->GetAudioPlayer();
		UBattleVfxPlayer* Vfx = Director->GetVfxPlayer();
		if (!TestNotNull(TEXT("AudioPlayer created"), Audio) || !TestNotNull(TEXT("VfxPlayer created"), Vfx))
		{
			return;
		}

		Audio->SetUserAudioSettings(75, 80, true);
		TestEqual(TEXT("Music volume 75"), Audio->GetMusicVolumePercent(), 75);
		TestEqual(TEXT("SFX volume 80"), Audio->GetSfxVolumePercent(), 80);

		FakeNow += 0.05;
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("BattleStart sound triggered"), Audio->GetTriggeredCueCount(EBattleSoundCue::BattleStart), 1);
		TestEqual(TEXT("Reached AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		TestTrue(TEXT("Music Base stem ramped above zero"), Audio->GetCurrentMusicMix().Base > 0.0f);

		// Defend activates DefendAura on hero 0, and next hero TurnStarted clears it
		TestEqual(TEXT("Submit Defend"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
		ABattleCombatantActor* HeroActor = Director->GetCombatantActor(0);
		if (!TestNotNull(TEXT("Hero actor valid"), HeroActor))
		{
			return;
		}

		// With Instant pacing, Defended + enemy turn + next hero TurnStarted present on next tick; hold on Defended first to inspect aura
		Director->RestartBattle();
		Audio->SetUserAudioSettings(75, 80, true);
		HeroActor = Director->GetCombatantActor(0);
		FakeNow += 0.05;
		TestWorld.Tick(0.05f);

		int32 HoldOnDefend = INDEX_NONE;
		Director->OnPresentEvent.AddLambda([Director, &HoldOnDefend](const FBattleEvent& Evt, bool)
		{
			if (Evt.Type == EBattleEventType::Defended && HoldOnDefend == INDEX_NONE)
			{
				HoldOnDefend = Director->AcquirePresentationHold();
			}
		});
		Director->SubmitCommand(EBattleCommand::Defend);
		FakeNow += 0.02;
		TestWorld.Tick(0.02f);
		TestTrue(TEXT("DefendAura active while defending"), HeroActor->HasLogicalAura(EBattleVfxCue::DefendAura));

		Director->ReleasePresentationHold(HoldOnDefend);
		FakeNow += 0.05;
		TestWorld.Tick(0.05f);
		TestFalse(TEXT("DefendAura cleared on hero next turn"), HeroActor->HasLogicalAura(EBattleVfxCue::DefendAura));

		// Start Chain Strike, tick into Beat 0 anticipation window, then land 3 Perfect beats
		TestEqual(TEXT("Submit Attack"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		FakeNow = 300.0;
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("Entered Striking"), Director->GetFlowState(), EBattleFlowState::Striking);

		// Beat 0 TargetTime = 0.8 -> anticipation at >= 0.62
		FakeNow = 300.65;
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("BeatAnticipation fired once"), Audio->GetTriggeredCueCount(EBattleSoundCue::BeatAnticipation), 1);
		TestTrue(TEXT("Music Strike stem ramped above zero"), Audio->GetCurrentMusicMix().Strike > 0.0f);

		Director->StrikePressedAt(300.8);
		Director->StrikePressedAt(301.4);
		Director->StrikePressedAt(302.0);
		TestEqual(TEXT("Three StrikePerfect cues triggered"), Audio->GetTriggeredCueCount(EBattleSoundCue::StrikePerfect), 3);
		TestNearlyEqual(
			TEXT("Third beat pitch was +4 semitones"),
			Audio->GetLastPitchMultiplier(),
			FBattleAudioCuePlanner::ComboPitchForLandedIndex(2),
			1e-4f);
		TestEqual(TEXT("Three PerfectHit bursts triggered"), Vfx->GetTriggeredBurstCount(EBattleVfxCue::PerfectHit), 3);

		FakeNow += 0.05;
		TestWorld.Tick(0.05f);
		TestEqual(TEXT("ChainComplete triggered on full chain"), Audio->GetTriggeredCueCount(EBattleSoundCue::ChainComplete), 1);

		Audio->PlayUICue(EBattleSoundCue::MenuConfirm);
		TestEqual(TEXT("PlayUICue increments MenuConfirm"), Audio->GetTriggeredCueCount(EBattleSoundCue::MenuConfirm), 1);
	});
}

#endif
```

- [ ] **Step 2: Run build to confirm failure**

Run: `scripts/build.sh`
Expected: FAIL — `Audio/BattleAudioPlayer.h` and `VFX/BattleVfxPlayer.h` not found.

- [ ] **Step 3: Implement `UBattleAudioPlayer`, `UBattleVfxPlayer`, `ABattleCombatantActor` aura slots, and `ABattleDirector` wiring**

Create `Source/AscendantGame/Public/Audio/BattleAudioPlayer.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Audio/BattleAudioCuePlanner.h"
#include "BattleAudioPlayer.generated.h"

class UAudioComponent;
class UBattleEncounterDefinition;
class UWorld;

UCLASS()
class ASCENDANTGAME_API UBattleAudioPlayer : public UObject
{
	GENERATED_BODY()

public:
	void InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter);
	void Shutdown();

	void SetUserAudioSettings(int32 InMusicVolumePercent, int32 InSfxVolumePercent, bool bInAudioBeatGuide);
	void RefreshFromUserSettings();

	void HandleBattleEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim);
	void TickStrikeAudio(const FBattleFlow& InFlow, double InNowSeconds);
	void TickMusic(float InDeltaSeconds, EBattleFlowState InFlowState, const FBattleSimulation& InSim);
	void PlayUICue(EBattleSoundCue InCue);

	int32 GetTriggeredCueCount(EBattleSoundCue InCue) const;
	float GetLastPitchMultiplier() const { return LastPitchMultiplier; }
	FBattleMusicMix GetCurrentMusicMix() const { return CurrentMusicMix; }
	int32 GetMusicVolumePercent() const { return MusicVolumePercent; }
	int32 GetSfxVolumePercent() const { return SfxVolumePercent; }
	bool IsAudioBeatGuideEnabled() const { return bAudioBeatGuide; }

private:
	bool CanPlayHardwareAudio() const;
	USoundBase* ResolveSoundForRequest(const FBattleSoundRequest& InRequest) const;
	void DispatchRequests(const TArray<FBattleSoundRequest>& InRequests);
	void StartMusicStemsIfAvailable();
	void StopMusicStems();
	void ApplyMusicStemVolumes();

	TWeakObjectPtr<UWorld> CachedWorld;

	UPROPERTY(Transient)
	TObjectPtr<UBattleJuiceTheme> ActiveTheme;

	TArray<FCombatantJuiceOverrides> CombatantOverrides;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BaseStemComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StrikeStemComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AscendedStemComp;

	FBattleAudioCuePlanner Planner;
	FBattleMusicMix CurrentMusicMix;
	TArray<FBattleSoundRequest> ScratchRequests;
	TMap<EBattleSoundCue, int32> TriggeredCueCounts;

	int32 MusicVolumePercent = 70;
	int32 SfxVolumePercent = 85;
	bool bAudioBeatGuide = true;
	float LastPitchMultiplier = 1.0f;
};
```

Create `Source/AscendantGame/Private/Audio/BattleAudioPlayer.cpp`:

```cpp
#include "Audio/BattleAudioPlayer.h"
#include "Components/AudioComponent.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Settings/AscendantUserSettings.h"

void UBattleAudioPlayer::InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter)
{
	Shutdown();
	CachedWorld = InWorld;
	Planner.Reset();
	CurrentMusicMix = FBattleMusicMix();
	TriggeredCueCounts.Reset();
	LastPitchMultiplier = 1.0f;
	CombatantOverrides.Reset();

	RefreshFromUserSettings();

	if (InEncounter)
	{
		ActiveTheme = InEncounter->ResolveJuiceTheme();
		if (ActiveTheme)
		{
			ActiveTheme->PreloadAll();
		}

		for (const UCombatantDefinition* HeroDef : InEncounter->Party)
		{
			if (HeroDef)
			{
				HeroDef->JuiceOverrides.Preload();
				CombatantOverrides.Add(HeroDef->JuiceOverrides);
			}
		}
		for (const UEnemyDefinition* EnemyDef : InEncounter->Enemies)
		{
			if (EnemyDef)
			{
				EnemyDef->JuiceOverrides.Preload();
				CombatantOverrides.Add(EnemyDef->JuiceOverrides);
			}
		}
	}

	StartMusicStemsIfAvailable();
}

void UBattleAudioPlayer::Shutdown()
{
	StopMusicStems();
	ActiveTheme = nullptr;
	CombatantOverrides.Reset();
	Planner.Reset();
	CurrentMusicMix = FBattleMusicMix();
}

void UBattleAudioPlayer::SetUserAudioSettings(int32 InMusicVolumePercent, int32 InSfxVolumePercent, bool bInAudioBeatGuide)
{
	MusicVolumePercent = FMath::Clamp(InMusicVolumePercent, 0, 100);
	SfxVolumePercent = FMath::Clamp(InSfxVolumePercent, 0, 100);
	bAudioBeatGuide = bInAudioBeatGuide;
	ApplyMusicStemVolumes();
}

void UBattleAudioPlayer::RefreshFromUserSettings()
{
	if (const UAscendantUserSettings* Settings = UAscendantUserSettings::Get())
	{
		SetUserAudioSettings(
			Settings->GetMusicVolumePercent(),
			Settings->GetSfxVolumePercent(),
			Settings->IsAudioBeatGuideEnabled());
	}
}

bool UBattleAudioPlayer::CanPlayHardwareAudio() const
{
	const UWorld* World = CachedWorld.Get();
	return FApp::CanEverRenderAudio()
		&& GEngine != nullptr
		&& GEngine->UseSound()
		&& World != nullptr
		&& World->GetAudioDeviceRaw() != nullptr;
}

USoundBase* UBattleAudioPlayer::ResolveSoundForRequest(const FBattleSoundRequest& InRequest) const
{
	if (InRequest.bAllowAttackOverride && CombatantOverrides.IsValidIndex(InRequest.SourceCombatant))
	{
		if (USoundBase* OverrideSound = CombatantOverrides[InRequest.SourceCombatant].ResolveAttackImpactSound())
		{
			return OverrideSound;
		}
	}
	return ActiveTheme ? ActiveTheme->ResolveSound(InRequest.Cue) : nullptr;
}

void UBattleAudioPlayer::DispatchRequests(const TArray<FBattleSoundRequest>& InRequests)
{
	const float UserSfxGain = static_cast<float>(SfxVolumePercent) / 100.0f;
	UWorld* World = CachedWorld.Get();
	const bool bCanPlay = CanPlayHardwareAudio();

	for (const FBattleSoundRequest& Request : InRequests)
	{
		TriggeredCueCounts.FindOrAdd(Request.Cue) += 1;
		LastPitchMultiplier = Request.PitchMultiplier;

		if (!bCanPlay || UserSfxGain <= 0.0f)
		{
			continue;
		}

		USoundBase* Sound = ResolveSoundForRequest(Request);
		if (!Sound)
		{
			continue;
		}

		const float FinalVolume = FMath::Max(0.01f, Request.VolumeMultiplier * UserSfxGain);
		UGameplayStatics::PlaySound2D(
			World,
			Sound,
			FinalVolume,
			FMath::Max(0.1f, Request.PitchMultiplier),
			0.0f,
			nullptr,
			nullptr,
			Request.bIsUISound);
	}
}

void UBattleAudioPlayer::HandleBattleEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim)
{
	ScratchRequests.Reset();
	Planner.PlanForEvent(InEvent, InSim, ScratchRequests);
	DispatchRequests(ScratchRequests);
}

void UBattleAudioPlayer::TickStrikeAudio(const FBattleFlow& InFlow, double InNowSeconds)
{
	if (InFlow.GetState() != EBattleFlowState::Striking)
	{
		return;
	}

	const FBattleSimulation& Sim = InFlow.GetSimulation();
	const double DisplayTime = InFlow.GetStrikeElapsed(InNowSeconds);
	const bool bAutoStrike = Sim.GetSettings().bAutoStrike;

	ScratchRequests.Reset();
	if (const FChainStrikeRun* ChainRun = Sim.GetActiveChainRun())
	{
		Planner.TickChainStrike(*ChainRun, DisplayTime, bAudioBeatGuide, bAutoStrike, ScratchRequests);
	}
	else if (const FAscendedStrikeRun* DialRun = Sim.GetActiveDialRun())
	{
		Planner.TickDialStrike(*DialRun, DisplayTime, bAudioBeatGuide, bAutoStrike, ScratchRequests);
	}
	DispatchRequests(ScratchRequests);
}

void UBattleAudioPlayer::TickMusic(float InDeltaSeconds, EBattleFlowState InFlowState, const FBattleSimulation& InSim)
{
	const FBattleMusicMix TargetMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(InFlowState, InSim);
	CurrentMusicMix = FBattleAudioCuePlanner::StepMusicMix(CurrentMusicMix, TargetMix, InDeltaSeconds);
	ApplyMusicStemVolumes();
}

void UBattleAudioPlayer::PlayUICue(EBattleSoundCue InCue)
{
	FBattleSoundRequest Req;
	Req.Cue = InCue;
	Req.VolumeMultiplier = 0.85f;
	Req.PitchMultiplier = 1.0f;
	Req.bIsUISound = true;

	ScratchRequests.Reset();
	ScratchRequests.Add(Req);
	DispatchRequests(ScratchRequests);
}

int32 UBattleAudioPlayer::GetTriggeredCueCount(EBattleSoundCue InCue) const
{
	const int32* Found = TriggeredCueCounts.Find(InCue);
	return Found ? *Found : 0;
}

void UBattleAudioPlayer::StartMusicStemsIfAvailable()
{
	if (!CanPlayHardwareAudio() || !ActiveTheme)
	{
		return;
	}

	UWorld* World = CachedWorld.Get();
	auto CreateStem = [World](USoundBase* StemSound) -> UAudioComponent*
	{
		if (!StemSound || !World)
		{
			return nullptr;
		}
		UAudioComponent* Comp = UGameplayStatics::CreateSound2D(World, StemSound, 1.0f, 1.0f, 0.0f, nullptr, false, false);
		if (Comp)
		{
			Comp->bAllowSpatialization = false;
			Comp->bAutoDestroy = false;
			Comp->SetVolumeMultiplier(0.0f);
		}
		return Comp;
	};

	BaseStemComp = CreateStem(ActiveTheme->ResolveMusicBase());
	StrikeStemComp = CreateStem(ActiveTheme->ResolveMusicStrike());
	AscendedStemComp = CreateStem(ActiveTheme->ResolveMusicAscended());

	// Start all created stems back-to-back at sample 0 so bars stay phase-locked.
	if (BaseStemComp)
	{
		BaseStemComp->Play(0.0f);
	}
	if (StrikeStemComp)
	{
		StrikeStemComp->Play(0.0f);
	}
	if (AscendedStemComp)
	{
		AscendedStemComp->Play(0.0f);
	}
	ApplyMusicStemVolumes();
}

void UBattleAudioPlayer::StopMusicStems()
{
	auto StopAndClear = [](TObjectPtr<UAudioComponent>& Comp)
	{
		if (IsValid(Comp))
		{
			Comp->Stop();
			Comp->DestroyComponent();
		}
		Comp = nullptr;
	};

	StopAndClear(BaseStemComp);
	StopAndClear(StrikeStemComp);
	StopAndClear(AscendedStemComp);
}

void UBattleAudioPlayer::ApplyMusicStemVolumes()
{
	const float UserMusicGain = static_cast<float>(MusicVolumePercent) / 100.0f;
	if (IsValid(BaseStemComp))
	{
		BaseStemComp->SetVolumeMultiplier(CurrentMusicMix.Base * UserMusicGain);
	}
	if (IsValid(StrikeStemComp))
	{
		StrikeStemComp->SetVolumeMultiplier(CurrentMusicMix.Strike * UserMusicGain);
	}
	if (IsValid(AscendedStemComp))
	{
		AscendedStemComp->SetVolumeMultiplier(CurrentMusicMix.Ascended * UserMusicGain);
	}
}
```

Create `Source/AscendantGame/Public/VFX/BattleVfxPlayer.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "VFX/BattleVfxCuePlanner.h"
#include "BattleVfxPlayer.generated.h"

class ABattleCombatantActor;
class UBattleEncounterDefinition;
class UWorld;

UCLASS()
class ASCENDANTGAME_API UBattleVfxPlayer : public UObject
{
	GENERATED_BODY()

public:
	void InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter);
	void Shutdown(TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors);

	void HandleBattleEvent(
		const FBattleEvent& InEvent,
		const FBattleSimulation& InSim,
		TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors);

	int32 GetTriggeredBurstCount(EBattleVfxCue InCue) const;
	bool IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const;

	static void ApplyTintIfSupported(class UNiagaraComponent* InComponent, const FLinearColor& InTint);

private:
	bool CanSpawnNiagara() const;
	UNiagaraSystem* ResolveSystemForBurst(const FBattleVfxSpawnRequest& InRequest) const;

	TWeakObjectPtr<UWorld> CachedWorld;

	UPROPERTY(Transient)
	TObjectPtr<UBattleJuiceTheme> ActiveTheme;

	TArray<FCombatantJuiceOverrides> CombatantOverrides;
	FBattleVfxCuePlanner Planner;
	TArray<FBattleVfxCombatantAnchor> ScratchAnchors;
	TArray<FBattleVfxSpawnRequest> ScratchBursts;
	TArray<FBattleAuraChange> ScratchAuraChanges;
	TMap<EBattleVfxCue, int32> TriggeredBurstCounts;
};
```

Create `Source/AscendantGame/Private/VFX/BattleVfxPlayer.cpp`:

```cpp
#include "VFX/BattleVfxPlayer.h"
#include "Arena/BattleCombatantActor.h"
#include "Data/BattleDefinitions.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraTypes.h"

void UBattleVfxPlayer::InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter)
{
	CachedWorld = InWorld;
	CombatantOverrides.Reset();
	TriggeredBurstCounts.Reset();

	int32 TotalCombatants = 0;
	if (InEncounter)
	{
		ActiveTheme = InEncounter->ResolveJuiceTheme();
		if (ActiveTheme)
		{
			ActiveTheme->PreloadAll();
		}

		for (const UCombatantDefinition* HeroDef : InEncounter->Party)
		{
			if (HeroDef)
			{
				HeroDef->JuiceOverrides.Preload();
				CombatantOverrides.Add(HeroDef->JuiceOverrides);
				++TotalCombatants;
			}
		}
		for (const UEnemyDefinition* EnemyDef : InEncounter->Enemies)
		{
			if (EnemyDef)
			{
				EnemyDef->JuiceOverrides.Preload();
				CombatantOverrides.Add(EnemyDef->JuiceOverrides);
				++TotalCombatants;
			}
		}
	}
	else
	{
		ActiveTheme = nullptr;
	}

	Planner.Reset(TotalCombatants);
}

void UBattleVfxPlayer::Shutdown(TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors)
{
	for (const TObjectPtr<ABattleCombatantActor>& Actor : InCombatantActors)
	{
		if (IsValid(Actor))
		{
			Actor->ClearAllAuraEffects();
		}
	}
	ActiveTheme = nullptr;
	CombatantOverrides.Reset();
	Planner.Reset();
}

bool UBattleVfxPlayer::CanSpawnNiagara() const
{
	return FApp::CanEverRender() && CachedWorld.IsValid();
}

UNiagaraSystem* UBattleVfxPlayer::ResolveSystemForBurst(const FBattleVfxSpawnRequest& InRequest) const
{
	if (InRequest.bAllowHitVfxOverride && CombatantOverrides.IsValidIndex(InRequest.TargetCombatant))
	{
		if (UNiagaraSystem* OverrideVfx = CombatantOverrides[InRequest.TargetCombatant].ResolveHitVfx())
		{
			return OverrideVfx;
		}
	}
	return ActiveTheme ? ActiveTheme->ResolveEffect(InRequest.Cue) : nullptr;
}

void UBattleVfxPlayer::ApplyTintIfSupported(UNiagaraComponent* InComponent, const FLinearColor& InTint)
{
	if (!InComponent)
	{
		return;
	}
	static const FName UserTintParam(TEXT("User.Tint"));
	const FNiagaraVariableBase TintVar(FNiagaraTypeDefinition::GetColorDef(), UserTintParam);
	if (InComponent->GetOverrideParameters().FindParameterOffset(TintVar) != nullptr)
	{
		InComponent->SetVariableLinearColor(UserTintParam, InTint);
	}
}

void UBattleVfxPlayer::HandleBattleEvent(
	const FBattleEvent& InEvent,
	const FBattleSimulation& InSim,
	TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors)
{
	ScratchAnchors.SetNum(InCombatantActors.Num());
	for (int32 Idx = 0; Idx < InCombatantActors.Num(); ++Idx)
	{
		if (const ABattleCombatantActor* Actor = InCombatantActors[Idx].Get())
		{
			ScratchAnchors[Idx].BaseLocation = Actor->GetActorLocation();
			ScratchAnchors[Idx].FocusLocation = Actor->GetFocusLocation();
			ScratchAnchors[Idx].BaseTint = Actor->GetBaseTint();
		}
		else
		{
			ScratchAnchors[Idx] = FBattleVfxCombatantAnchor();
		}
	}

	ScratchBursts.Reset();
	ScratchAuraChanges.Reset();
	Planner.PlanForEvent(InEvent, InSim, ScratchAnchors, ScratchBursts, ScratchAuraChanges);

	UWorld* World = CachedWorld.Get();
	const bool bCanSpawn = CanSpawnNiagara();

	for (const FBattleVfxSpawnRequest& Burst : ScratchBursts)
	{
		TriggeredBurstCounts.FindOrAdd(Burst.Cue) += 1;
		if (!bCanSpawn)
		{
			continue;
		}
		UNiagaraSystem* System = ResolveSystemForBurst(Burst);
		if (!System)
		{
			continue;
		}

		UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			System,
			Burst.Location,
			Burst.Rotation,
			FVector(Burst.Scale),
			/*bAutoDestroy=*/true,
			/*bAutoActivate=*/true,
			ENCPoolMethod::AutoRelease,
			/*bPreCullCheck=*/true);
		ApplyTintIfSupported(Comp, Burst.Tint);
	}

	for (const FBattleAuraChange& Aura : ScratchAuraChanges)
	{
		if (!InCombatantActors.IsValidIndex(Aura.CombatantIndex))
		{
			continue;
		}
		ABattleCombatantActor* Actor = InCombatantActors[Aura.CombatantIndex].Get();
		if (!IsValid(Actor))
		{
			continue;
		}

		if (Aura.bActive)
		{
			UNiagaraSystem* AuraSystem = ActiveTheme ? ActiveTheme->ResolveEffect(Aura.AuraCue) : nullptr;
			Actor->SetAuraEffect(Aura.AuraCue, AuraSystem, Aura.Tint);
		}
		else
		{
			Actor->ClearAuraEffect(Aura.AuraCue);
		}
	}
}

int32 UBattleVfxPlayer::GetTriggeredBurstCount(EBattleVfxCue InCue) const
{
	const int32* Found = TriggeredBurstCounts.Find(InCue);
	return Found ? *Found : 0;
}

bool UBattleVfxPlayer::IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const
{
	return Planner.IsAuraActive(InCombatantIndex, InAuraCue);
}
```

Update `Source/AscendantGame/Public/Arena/BattleCombatantActor.h`:
- Forward-declare `class UNiagaraComponent;` and `class UNiagaraSystem;`.
- Add public methods:
  ```cpp
  	FLinearColor GetBaseTint() const { return BaseTint; }
  	void SetAuraEffect(EBattleVfxCue InAuraCue, UNiagaraSystem* InSystem, const FLinearColor& InTint);
  	void ClearAuraEffect(EBattleVfxCue InAuraCue);
  	void ClearAllAuraEffects();
  	bool HasLogicalAura(EBattleVfxCue InAuraCue) const;
  ```
- Override `virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;` under `protected:`.
- Add private members:
  ```cpp
  	UPROPERTY(Transient)
  	TMap<EBattleVfxCue, TObjectPtr<UNiagaraComponent>> ActiveAuraComponents;

  	TSet<EBattleVfxCue> LogicalActiveAuras;
  ```

Update `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp`:
- Include `"Misc/App.h"`, `"NiagaraComponent.h"`, `"NiagaraFunctionLibrary.h"`, and `"VFX/BattleVfxPlayer.h"`.
- In `InitializeCombatant(...)`, call `ClearAllAuraEffects();` before rebuilding geometry.
- Implement `EndPlay` and aura methods:
  ```cpp
  void ABattleCombatantActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
  {
  	ClearAllAuraEffects();
  	Super::EndPlay(EndPlayReason);
  }

  void ABattleCombatantActor::SetAuraEffect(EBattleVfxCue InAuraCue, UNiagaraSystem* InSystem, const FLinearColor& InTint)
  {
  	ClearAuraEffect(InAuraCue);
  	LogicalActiveAuras.Add(InAuraCue);

  	if (!FApp::CanEverRender() || !InSystem || !VisualRoot || !GetWorld())
  	{
  		return;
  	}

  	UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(
  		InSystem,
  		VisualRoot,
  		NAME_None,
  		FVector(0.0, 0.0, 20.0),
  		FRotator::ZeroRotator,
  		EAttachLocation::KeepRelativeOffset,
  		/*bAutoDestroy=*/false,
  		/*bAutoActivate=*/true,
  		ENCPoolMethod::None,
  		/*bPreCullCheck=*/true);
  	if (Comp)
  	{
  		UBattleVfxPlayer::ApplyTintIfSupported(Comp, InTint);
  		ActiveAuraComponents.Add(InAuraCue, Comp);
  	}
  }

  void ABattleCombatantActor::ClearAuraEffect(EBattleVfxCue InAuraCue)
  {
  	LogicalActiveAuras.Remove(InAuraCue);
  	if (TObjectPtr<UNiagaraComponent>* Found = ActiveAuraComponents.Find(InAuraCue))
  	{
  		if (IsValid(*Found))
  		{
  			(*Found)->Deactivate();
  			(*Found)->DestroyComponent();
  		}
  		ActiveAuraComponents.Remove(InAuraCue);
  	}
  }

  void ABattleCombatantActor::ClearAllAuraEffects()
  {
  	LogicalActiveAuras.Reset();
  	for (TPair<EBattleVfxCue, TObjectPtr<UNiagaraComponent>>& Pair : ActiveAuraComponents)
  	{
  		if (IsValid(Pair.Value))
  		{
  			Pair.Value->DeactivateImmediate();
  			Pair.Value->DestroyComponent();
  		}
  	}
  	ActiveAuraComponents.Reset();
  }

  bool ABattleCombatantActor::HasLogicalAura(EBattleVfxCue InAuraCue) const
  {
  	return LogicalActiveAuras.Contains(InAuraCue);
  }
  ```

Update `Source/AscendantGame/Public/Battle/BattleDirector.h`:
- Forward-declare `class UBattleAudioPlayer;` and `class UBattleVfxPlayer;`.
- Add public accessors:
  ```cpp
  	UBattleAudioPlayer* GetAudioPlayer() const { return AudioPlayer; }
  	UBattleVfxPlayer* GetVfxPlayer() const { return VfxPlayer; }
  	void RefreshAudioSettings();
  ```
- Add private `UPROPERTY(Transient)` members:
  ```cpp
  	UPROPERTY(Transient)
  	TObjectPtr<UBattleAudioPlayer> AudioPlayer;

  	UPROPERTY(Transient)
  	TObjectPtr<UBattleVfxPlayer> VfxPlayer;
  ```

Update `Source/AscendantGame/Private/Battle/BattleDirector.cpp`:
- Include `"Audio/BattleAudioPlayer.h"` and `"VFX/BattleVfxPlayer.h"`.
- In `StartBattleInternal(bool bForceFreshSeed)`:
  - Before `SpawnCombatantActors()`, clean up prior VFX/Audio state if restarting:
    ```cpp
    	if (!AudioPlayer)
    	{
    		AudioPlayer = NewObject<UBattleAudioPlayer>(this);
    	}
    	if (!VfxPlayer)
    	{
    		VfxPlayer = NewObject<UBattleVfxPlayer>(this);
    	}
    	VfxPlayer->Shutdown(CombatantActors);
    ```
  - Right after `SpawnCombatantActors();` and before `Flow.Begin(Setup, &StartErrors)`:
    ```cpp
    	AudioPlayer->InitializeForEncounter(World, Encounter);
    	VfxPlayer->InitializeForEncounter(World, Encounter);
    ```
    (And if `Flow.Begin` fails, call `AudioPlayer->Shutdown(); VfxPlayer->Shutdown(CombatantActors);` before returning `false`.)
- Implement `RefreshAudioSettings()`:
  ```cpp
  void ABattleDirector::RefreshAudioSettings()
  {
  	if (AudioPlayer)
  	{
  		AudioPlayer->RefreshFromUserSettings();
  	}
  }
  ```
- In `Tick(float DeltaSeconds)`:
  ```cpp
  	const double NowSeconds = GetNow();
  	Flow.Tick(static_cast<double>(DeltaSeconds), NowSeconds);

  	if (AudioPlayer)
  	{
  		AudioPlayer->TickStrikeAudio(Flow, NowSeconds);
  		AudioPlayer->TickMusic(DeltaSeconds, Flow.GetState(), Flow.GetSimulation());
  	}
  ```
- In `EndPlay`:
  ```cpp
  	if (AudioPlayer)
  	{
  		AudioPlayer->Shutdown();
  	}
  	if (VfxPlayer)
  	{
  		VfxPlayer->Shutdown(CombatantActors);
  	}
  ```
- In `HandleFlowEvent(const FBattleEvent& Event, bool bLive)` right before `OnPresentEvent.Broadcast(Event, bLive);`:
  ```cpp
  	if (AudioPlayer)
  	{
  		AudioPlayer->HandleBattleEvent(Event, GetSimulation());
  	}
  	if (VfxPlayer)
  	{
  		VfxPlayer->HandleBattleEvent(Event, GetSimulation(), CombatantActors);
  	}
  ```

- [ ] **Step 4: Build and run targeted tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Battle`
Expected: `BUILD OK` and `PASS` on `Ascendant.Game.Battle.JuiceWorld`, `Ascendant.Game.Battle.DirectorWorld`, `Ascendant.Game.Battle.Flow`, and `Ascendant.Game.Battle.EventPlayback`.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Audio/BattleAudioPlayer.h Source/AscendantGame/Private/Audio/BattleAudioPlayer.cpp Source/AscendantGame/Public/VFX/BattleVfxPlayer.h Source/AscendantGame/Private/VFX/BattleVfxPlayer.cpp Source/AscendantGame/Public/Arena/BattleCombatantActor.h Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp Source/AscendantGame/Public/Battle/BattleDirector.h Source/AscendantGame/Private/Battle/BattleDirector.cpp Source/AscendantGame/Private/Tests/BattleJuiceWorldTests.cpp
git commit -m "feat(runtime): integrate UBattleAudioPlayer and UBattleVfxPlayer with director and combatants"
```

---

### Task 6: Options UI (8 Rows), Live Volume Preview, UI SFX & Calibration Pulse Audio

**Files:**
- Modify: `Source/AscendantGame/Public/UI/BattleOptionsModel.h`
- Modify: `Source/AscendantGame/Private/UI/BattleOptionsModel.cpp`
- Modify: `Source/AscendantGame/Public/UI/BattleOptionsWidget.h`
- Modify: `Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp`
- Modify: `Source/AscendantGame/Public/UI/BattleCalibrationWidget.h`
- Modify: `Source/AscendantGame/Private/UI/BattleCalibrationWidget.cpp`
- Modify: `Source/AscendantGame/Public/Game/BattlePlayerController.h`
- Modify: `Source/AscendantGame/Private/Game/BattlePlayerController.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp`

**Interfaces:**
- Consumes: `UAscendantUserSettings`, `UBattleAudioPlayer` (`ABattleDirector::GetAudioPlayer()`), `EBattleSoundCue` (`MenuNavigate`, `MenuConfirm`, `MenuBack`, `CalibrationPulse`)
- Produces:
  - `EBattleOptionRow` (8 rows): `TimingAssist`, `AutoStrike`, `AudioBeatGuide`, `MusicVolume`, `SfxVolume`, `LatencyOffset`, `Calibrate`, `Close`
  - `FBattleOptionsModel`:
    - `static constexpr int32 VolumeStepPercent = 5;`
    - `void Open(float InLatencyOffsetMs, bool bInTimingAssist, bool bInAutoStrike, bool bInAudioBeatGuide = true, int32 InMusicVolumePercent = 70, int32 InSfxVolumePercent = 85);`
    - `bool IsAudioBeatGuideEnabled() const;`, `int32 GetMusicVolumePercent() const;`, `int32 GetSfxVolumePercent() const;`
  - `UBattleCalibrationWidget::OnPulseCrossed` (`FOnCalibrationPulseCrossed` multicast delegate broadcasting `int32 PulseIndex` once per pulse crossing)
  - Live volume preview + UI SFX + calibration pulse sound routing in `ABattlePlayerController`

- [ ] **Step 1: Update and expand failing tests in `BattleOptionsModelTests.cpp`**

Update `Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp`:
1. In `FScopedUserSettingsRestore`, also save/restore `MusicVolumePercent`, `SfxVolumePercent`, and `bAudioBeatGuide` (resetting to `70`, `85`, `true` on test entry).
2. Update `FBattleOptionsModelSpec` for the 8-row layout (`Close` at index `7`, `Calibrate` at index `6`, `LatencyOffset` at index `5`) and add tests for:
   - `AudioBeatGuide` toggle via `Adjust` and `Confirm`
   - `MusicVolume` and `SfxVolume` `5%` stepping (`Adjust(1)` / `Adjust(-1)`), `0..100` clamping, `Confirm()` returning `EBattleOptionsAction::None`, and `IsDirty()` tracking across all 6 settings
3. In `Modal widgets HUD hosting and controller routing`:
   - Verify `UBattleCalibrationWidget::OnPulseCrossed` fires exactly once for each of the 8 pulses (`0..7`) as `SetClock` advances across `PulseTime(0..7)`, does not fire before `FirstPulseTime`, and resets cleanly on `StartCalibration`.
   - Update controller navigation to `Calibrate` from `PC->OnNavigate(0, 3)` to `PC->OnNavigate(0, 6)` (lines where Options navigates down from row 0 to `Calibrate`).
   - Add assertions verifying that adjusting `MusicVolume` and `SfxVolume` in Options updates `Director->GetAudioPlayer()->GetMusicVolumePercent()` and `GetSfxVolumePercent()` live before closing Options, triggers `MenuNavigate` / `MenuConfirm` / `CalibrationPulse` cues on `Director->GetAudioPlayer()`, and persists to `UAscendantUserSettings` on close.

Concretely, add this test inside `Describe(TEXT("Modal widgets HUD hosting and controller routing"), ...)` in `BattleOptionsModelTests.cpp`:

```cpp
		It(TEXT("emits OnPulseCrossed once per calibration pulse and previews audio settings live in controller"), [this]()
		{
			FScopedUserSettingsRestore GuardedUserSettings;
			FScopedModalTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			UBattleCalibrationWidget* StandaloneCalib = CreateWidget<UBattleCalibrationWidget>(TestWorld.World, UBattleCalibrationWidget::StaticClass());
			if (!TestNotNull(TEXT("Standalone calibration widget created"), StandaloneCalib))
			{
				return;
			}

			TArray<int32> EmittedPulses;
			StandaloneCalib->OnPulseCrossed.AddLambda([&EmittedPulses](int32 PulseIdx) { EmittedPulses.Add(PulseIdx); });
			StandaloneCalib->StartCalibration(10.0);
			StandaloneCalib->SetClock(11.4); // < 10.0 + 1.5
			TestEqual(TEXT("No pulse before FirstPulseTime"), EmittedPulses.Num(), 0);

			for (int32 StepIdx = 0; StepIdx < 40; ++StepIdx)
			{
				StandaloneCalib->SetClock(10.0 + 0.25 * static_cast<double>(StepIdx + 1));
			}
			TestEqual(TEXT("All 8 pulses emitted exactly once"), EmittedPulses.Num(), 8);
			for (int32 PulseIdx = 0; PulseIdx < 8; ++PulseIdx)
			{
				TestEqual(TEXT("Pulse index in order"), EmittedPulses[PulseIdx], PulseIdx);
			}

			EmittedPulses.Reset();
			StandaloneCalib->StartCalibration(50.0);
			StandaloneCalib->SetClock(51.6);
			TestEqual(TEXT("Restarting calibration resets pulse watermark"), EmittedPulses.Num(), 1);

			// Live volume preview & UI cues through ABattlePlayerController -> UBattleAudioPlayer
			ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
			if (!TestNotNull(TEXT("Director spawned"), Director))
			{
				return;
			}

			double FakeNow = 100.0;
			Director->Encounter = AscendantTestFixtures::MakeTransientEncounter(1, 1, 23);
			Director->Pacing = FBattleEventPacing::Instant();
			Director->bAutoPlay = false;
			Director->SetTimeSource([&FakeNow]() { return FakeNow; });
			TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

			constexpr float Dt = 1.0f / 30.0f;
			for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
			{
				FakeNow += Dt;
				TestWorld.Tick(Dt);
			}

			ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
			UBattleAudioPlayer* Audio = Director->GetAudioPlayer();
			if (!TestNotNull(TEXT("PC spawned"), PC) || !TestNotNull(TEXT("AudioPlayer valid"), Audio))
			{
				return;
			}

			PC->OnOptions();
			// Navigate down 3 rows -> MusicVolume (index 3)
			PC->OnNavigate(0, 3);
			TestEqual(TEXT("Selected row is MusicVolume"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::MusicVolume);
			PC->OnNavigate(-1, 0); // 70 -> 65 live
			TestEqual(TEXT("Live MusicVolume updated on AudioPlayer before close"), Audio->GetMusicVolumePercent(), 65);
			TestTrue(TEXT("MenuNavigate cue fired"), Audio->GetTriggeredCueCount(EBattleSoundCue::MenuNavigate) >= 2);

			// Navigate down 1 row -> SfxVolume (index 4)
			PC->OnNavigate(0, 1);
			TestEqual(TEXT("Selected row is SfxVolume"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::SfxVolume);
			PC->OnNavigate(1, 0); // 85 -> 90 live
			TestEqual(TEXT("Live SfxVolume updated on AudioPlayer before close"), Audio->GetSfxVolumePercent(), 90);

			// Navigate to Calibrate (index 6) -> Confirm -> advance past pulse 0 -> verify CalibrationPulse cue
			PC->OnNavigate(0, 2);
			TestEqual(TEXT("Selected row is Calibrate"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::Calibrate);
			const double CalibStart = FakeNow;
			PC->HandleConfirm();
			FakeNow = CalibStart + 1.6;
			TestWorld.Tick(Dt);
			TestEqual(TEXT("CalibrationPulse cue routed to AudioPlayer"), Audio->GetTriggeredCueCount(EBattleSoundCue::CalibrationPulse), 1);

			// Back out to Options, then Back out to close and persist
			PC->HandleBack();
			TestTrue(TEXT("MenuBack cue fired"), Audio->GetTriggeredCueCount(EBattleSoundCue::MenuBack) >= 1);
			PC->HandleBack();
			if (const UAscendantUserSettings* Saved = UAscendantUserSettings::Get())
			{
				TestEqual(TEXT("Saved MusicVolumePercent 65"), Saved->GetMusicVolumePercent(), 65);
				TestEqual(TEXT("Saved SfxVolumePercent 90"), Saved->GetSfxVolumePercent(), 90);
			}
		});
```

- [ ] **Step 2: Run build to confirm failure**

Run: `scripts/build.sh`
Expected: FAIL — `EBattleOptionRow::MusicVolume`, `SfxVolume`, `AudioBeatGuide`, and `UBattleCalibrationWidget::OnPulseCrossed` not yet defined.

- [ ] **Step 3: Implement 8-row `FBattleOptionsModel`, `UBattleOptionsWidget`, `UBattleCalibrationWidget` pulse delegate, and `ABattlePlayerController` audio routing**

Update `Source/AscendantGame/Public/UI/BattleOptionsModel.h`:

```cpp
#pragma once

#include "CoreMinimal.h"

enum class EBattleOptionRow : uint8
{
	TimingAssist,
	AutoStrike,
	AudioBeatGuide,
	MusicVolume,
	SfxVolume,
	LatencyOffset,
	Calibrate,
	Close
};

enum class EBattleOptionsAction : uint8
{
	None,
	OpenCalibration,
	Close
};

class ASCENDANTGAME_API FBattleOptionsModel
{
public:
	static constexpr float LatencyStepMs = 5.0f;
	static constexpr int32 VolumeStepPercent = 5;

	void Open(
		float InLatencyOffsetMs,
		bool bInTimingAssist,
		bool bInAutoStrike,
		bool bInAudioBeatGuide = true,
		int32 InMusicVolumePercent = 70,
		int32 InSfxVolumePercent = 85);
	void MoveSelection(int32 Delta);
	void Adjust(int32 Direction);
	EBattleOptionsAction Confirm();
	void SetLatencyOffsetMs(float InMilliseconds);
	void SetMusicVolumePercent(int32 InPercent);
	void SetSfxVolumePercent(int32 InPercent);

	EBattleOptionRow GetSelectedRow() const;
	int32 GetSelectedIndex() const { return SelectedIndex; }
	float GetLatencyOffsetMs() const { return LatencyOffsetMs; }
	bool IsTimingAssistEnabled() const { return bTimingAssist; }
	bool IsAutoStrikeEnabled() const { return bAutoStrike; }
	bool IsAudioBeatGuideEnabled() const { return bAudioBeatGuide; }
	int32 GetMusicVolumePercent() const { return MusicVolumePercent; }
	int32 GetSfxVolumePercent() const { return SfxVolumePercent; }
	bool IsDirty() const;

private:
	static constexpr int32 NumRows = 8;
	static float SanitizeLatencyMs(float InMilliseconds);
	static int32 SanitizeVolumePercent(int32 InPercent);

	int32 SelectedIndex = 0;
	float LatencyOffsetMs = 0.0f;
	bool bTimingAssist = false;
	bool bAutoStrike = false;
	bool bAudioBeatGuide = true;
	int32 MusicVolumePercent = 70;
	int32 SfxVolumePercent = 85;

	float InitialLatencyOffsetMs = 0.0f;
	bool bInitialTimingAssist = false;
	bool bInitialAutoStrike = false;
	bool bInitialAudioBeatGuide = true;
	int32 InitialMusicVolumePercent = 70;
	int32 InitialSfxVolumePercent = 85;
};
```

Update `Source/AscendantGame/Private/UI/BattleOptionsModel.cpp`:

```cpp
#include "UI/BattleOptionsModel.h"
#include "Settings/AscendantUserSettings.h"

float FBattleOptionsModel::SanitizeLatencyMs(float InMilliseconds)
{
	if (!FMath::IsFinite(InMilliseconds))
	{
		return 0.0f;
	}
	float Result = FMath::RoundToFloat(
		FMath::Clamp(InMilliseconds, -UAscendantUserSettings::MaxLatencyOffsetMs, UAscendantUserSettings::MaxLatencyOffsetMs));
	if (Result == 0.0f)
	{
		Result = 0.0f;
	}
	return Result;
}

int32 FBattleOptionsModel::SanitizeVolumePercent(int32 InPercent)
{
	return FMath::Clamp(InPercent, 0, 100);
}

void FBattleOptionsModel::Open(
	float InLatencyOffsetMs,
	bool bInTimingAssist,
	bool bInAutoStrike,
	bool bInAudioBeatGuide,
	int32 InMusicVolumePercent,
	int32 InSfxVolumePercent)
{
	SelectedIndex = 0;
	LatencyOffsetMs = SanitizeLatencyMs(InLatencyOffsetMs);
	bTimingAssist = bInTimingAssist;
	bAutoStrike = bInAutoStrike;
	bAudioBeatGuide = bInAudioBeatGuide;
	MusicVolumePercent = SanitizeVolumePercent(InMusicVolumePercent);
	SfxVolumePercent = SanitizeVolumePercent(InSfxVolumePercent);

	InitialLatencyOffsetMs = LatencyOffsetMs;
	bInitialTimingAssist = bTimingAssist;
	bInitialAutoStrike = bAutoStrike;
	bInitialAudioBeatGuide = bAudioBeatGuide;
	InitialMusicVolumePercent = MusicVolumePercent;
	InitialSfxVolumePercent = SfxVolumePercent;
}

void FBattleOptionsModel::MoveSelection(int32 Delta)
{
	if (Delta == 0)
	{
		return;
	}
	SelectedIndex = ((SelectedIndex + (Delta % NumRows)) + NumRows) % NumRows;
}

void FBattleOptionsModel::Adjust(int32 Direction)
{
	if (Direction == 0)
	{
		return;
	}

	const int32 StepSign = (Direction > 0) ? 1 : -1;
	switch (GetSelectedRow())
	{
	case EBattleOptionRow::TimingAssist:
		bTimingAssist = !bTimingAssist;
		break;
	case EBattleOptionRow::AutoStrike:
		bAutoStrike = !bAutoStrike;
		break;
	case EBattleOptionRow::AudioBeatGuide:
		bAudioBeatGuide = !bAudioBeatGuide;
		break;
	case EBattleOptionRow::MusicVolume:
		SetMusicVolumePercent(MusicVolumePercent + StepSign * VolumeStepPercent);
		break;
	case EBattleOptionRow::SfxVolume:
		SetSfxVolumePercent(SfxVolumePercent + StepSign * VolumeStepPercent);
		break;
	case EBattleOptionRow::LatencyOffset:
		SetLatencyOffsetMs(LatencyOffsetMs + static_cast<float>(StepSign) * LatencyStepMs);
		break;
	case EBattleOptionRow::Calibrate:
	case EBattleOptionRow::Close:
		break;
	}
}

EBattleOptionsAction FBattleOptionsModel::Confirm()
{
	switch (GetSelectedRow())
	{
	case EBattleOptionRow::TimingAssist:
		bTimingAssist = !bTimingAssist;
		return EBattleOptionsAction::None;
	case EBattleOptionRow::AutoStrike:
		bAutoStrike = !bAutoStrike;
		return EBattleOptionsAction::None;
	case EBattleOptionRow::AudioBeatGuide:
		bAudioBeatGuide = !bAudioBeatGuide;
		return EBattleOptionsAction::None;
	case EBattleOptionRow::MusicVolume:
	case EBattleOptionRow::SfxVolume:
	case EBattleOptionRow::LatencyOffset:
		return EBattleOptionsAction::None;
	case EBattleOptionRow::Calibrate:
		return EBattleOptionsAction::OpenCalibration;
	case EBattleOptionRow::Close:
		return EBattleOptionsAction::Close;
	}
	return EBattleOptionsAction::None;
}

void FBattleOptionsModel::SetLatencyOffsetMs(float InMilliseconds)
{
	LatencyOffsetMs = SanitizeLatencyMs(InMilliseconds);
}

void FBattleOptionsModel::SetMusicVolumePercent(int32 InPercent)
{
	MusicVolumePercent = SanitizeVolumePercent(InPercent);
}

void FBattleOptionsModel::SetSfxVolumePercent(int32 InPercent)
{
	SfxVolumePercent = SanitizeVolumePercent(InPercent);
}

EBattleOptionRow FBattleOptionsModel::GetSelectedRow() const
{
	return static_cast<EBattleOptionRow>(FMath::Clamp(SelectedIndex, 0, NumRows - 1));
}

bool FBattleOptionsModel::IsDirty() const
{
	return !FMath::IsNearlyEqual(LatencyOffsetMs, InitialLatencyOffsetMs, 1e-3f)
		|| bTimingAssist != bInitialTimingAssist
		|| bAutoStrike != bInitialAutoStrike
		|| bAudioBeatGuide != bInitialAudioBeatGuide
		|| MusicVolumePercent != InitialMusicVolumePercent
		|| SfxVolumePercent != InitialSfxVolumePercent;
}
```

Update `Source/AscendantGame/Public/UI/BattleOptionsWidget.h`:
- Set `static constexpr int32 NumOptionRows = 8;`.

Update `Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp`:
- Set `CardSize->SetWidthOverride(440.0f);`
- In `ShowModel`:
  ```cpp
  	const TCHAR* RowKeys[NumOptionRows] = {
  		TEXT("Options_TimingAssist"),
  		TEXT("Options_AutoStrike"),
  		TEXT("Options_AudioBeatGuide"),
  		TEXT("Options_MusicVolume"),
  		TEXT("Options_SfxVolume"),
  		TEXT("Options_Latency"),
  		TEXT("Options_Calibrate"),
  		TEXT("Options_Close")
  	};

  	const FText Values[NumOptionRows] = {
  		BattleText::Get(Model.IsTimingAssistEnabled() ? TEXT("Options_On") : TEXT("Options_Off")),
  		BattleText::Get(Model.IsAutoStrikeEnabled() ? TEXT("Options_On") : TEXT("Options_Off")),
  		BattleText::Get(Model.IsAudioBeatGuideEnabled() ? TEXT("Options_On") : TEXT("Options_Off")),
  		BattleText::Format(TEXT("Options_PercentValue"), { FText::AsNumber(Model.GetMusicVolumePercent()) }),
  		BattleText::Format(TEXT("Options_PercentValue"), { FText::AsNumber(Model.GetSfxVolumePercent()) }),
  		BattleText::Format(TEXT("Options_LatencyValue"), { FText::AsNumber(FMath::RoundToInt(Model.GetLatencyOffsetMs())) }),
  		FText::GetEmpty(),
  		FText::GetEmpty()
  	};
  ```

Update `Source/AscendantGame/Public/UI/BattleCalibrationWidget.h`:
- Declare `DECLARE_MULTICAST_DELEGATE_OneParam(FOnCalibrationPulseCrossed, int32 /*PulseIndex*/);`
- Add public `FOnCalibrationPulseCrossed OnPulseCrossed;`
- Add private `uint8 EmittedPulseMask = 0;`

Update `Source/AscendantGame/Private/UI/BattleCalibrationWidget.cpp`:
- In `StartCalibration(double NowSeconds)`: reset `EmittedPulseMask = 0;`
- In `SetClock(double NowSeconds)` right after `CurrentElapsed = FMath::Max(0.0, NowSeconds - StartTimeSeconds);`:
  ```cpp
  	for (int32 PulseIndex = 0; PulseIndex < FLatencyCalibration::NumPulses; ++PulseIndex)
  	{
  		const uint8 Bit = static_cast<uint8>(1u << PulseIndex);
  		if ((EmittedPulseMask & Bit) == 0u && CurrentElapsed >= Calibration.PulseTime(PulseIndex))
  		{
  			EmittedPulseMask |= Bit;
  			OnPulseCrossed.Broadcast(PulseIndex);
  		}
  	}
  ```

Update `Source/AscendantGame/Public/Game/BattlePlayerController.h` and `Private/Game/BattlePlayerController.cpp`:
- Include `"Audio/BattleAudioPlayer.h"` and `"Data/BattleJuiceTheme.h"` in `BattlePlayerController.cpp`.
- Add private helpers on `ABattlePlayerController`:
  - `void PlayUISound(EBattleSoundCue InCue);`
  - `void SyncLiveAudioOptions();`
  - `void HandleCalibrationPulseCrossed(int32 InPulseIndex);`
- In `EnsureHUD()`, bind `HUDWidget->GetCalibrationWidget()->OnPulseCrossed.AddUObject(this, &ABattlePlayerController::HandleCalibrationPulseCrossed);`
- In `OpenOptionsModal()`:
  - Read `MusicVolumePercent`, `SfxVolumePercent`, and `bAudioBeatGuide` from `UAscendantUserSettings::Get()` (defaulting to `70`, `85`, `true`), pass all 6 arguments to `OptionsModel.Open(...)`, and call `PlayUISound(EBattleSoundCue::MenuConfirm);`.
- In `CloseOptionsAndApply()`:
  - Save `MusicVolumePercent`, `SfxVolumePercent`, and `bAudioBeatGuide` into `UAscendantUserSettings` alongside latency/assist/auto-strike, call `SaveSettings()` when `OptionsModel.IsDirty()`, and call `ActiveDirector->RefreshAudioSettings()`.
- Call `SyncLiveAudioOptions()` whenever `OptionsModel` mutates in `Options` (`Confirm()` or `Adjust(DeltaX)`) BEFORE playing `MenuConfirm` / `MenuNavigate` so SFX volume changes are heard immediately on that UI sound.
- Play `MenuNavigate` when selection or slider value changes in command/target/options/calibration menus, `MenuConfirm` on valid menu/modal confirmations, `MenuBack` when backing out of target selection, calibration, or options, and `CalibrationPulse` in `HandleCalibrationPulseCrossed`.

- [ ] **Step 4: Build and run targeted tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.UI.OptionsModel`
Expected: `BUILD OK` and `PASS` on all `Ascendant.Game.UI.OptionsModel` specs.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/UI/BattleOptionsModel.h Source/AscendantGame/Private/UI/BattleOptionsModel.cpp Source/AscendantGame/Public/UI/BattleOptionsWidget.h Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp Source/AscendantGame/Public/UI/BattleCalibrationWidget.h Source/AscendantGame/Private/UI/BattleCalibrationWidget.cpp Source/AscendantGame/Public/Game/BattlePlayerController.h Source/AscendantGame/Private/Game/BattlePlayerController.cpp Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp
git commit -m "feat(ui): expand Options to 8 audio rows and wire UI and calibration audio cues"
```

---

### Task 7: Reproducible Audio Synthesis, Niagara Content Seed, Content Tests & Docs

**Files:**
- Create: `Content/Python/synth_battle_audio.py`
- Modify: `Content/Python/seed_battle_content.py`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`
- Modify: `README.md`
- Modify: `docs/playtest/battle-prototype-checklist.md`

**Interfaces:**
- Consumes: `UBattleJuiceTheme`, `EBattleSoundCue`, `EBattleVfxCue`, `UBattleEncounterDefinition::SetJuiceTheme`, `UAutomatedAssetImportData`, `unreal.EditorAssetSubsystem.duplicate_asset`
- Produces:
  - `Content/Python/synth_battle_audio.py` (`generate_all(output_dir: str) -> dict[str, str]`, runnable standalone via `python3 Content/Python/synth_battle_audio.py` and imported by `seed_battle_content.py`)
  - Imported `USoundWave` assets `/Game/Audio/SW_*` (29 SFX + `SW_Music_Base`, `SW_Music_Strike`, `SW_Music_Ascended` with `bLooping == true`)
  - Duplicated `UNiagaraSystem` assets `/Game/VFX/NS_*` (8 bursts from `DirectionalBurstLightweight` / `RadialBurst` + 3 looping auras from `FountainLightweight`)
  - `/Game/Battle/Juice/DA_Juice_Default` (`UBattleJuiceTheme`) populated and assigned onto `/Game/Battle/Encounters/DA_Encounter_Prologue`

- [ ] **Step 1: Expand `BattleContentTests.cpp` with failing content assertions**

Update `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` to assert that `DA_Juice_Default`, all 29 sound cues, all 3 looping music stems (`USoundWave::bLooping`), all 11 Niagara effects, and `DA_Encounter_Prologue->ResolveJuiceTheme()` exist and resolve cleanly:

```cpp
#include "Data/BattleDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "Data/BattleSetupBuilder.h"
#include "NiagaraSystem.h"
#include "Sound/SoundWave.h"
#include "Misc/AutomationTest.h"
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
				FString::Printf(TEXT("Hero %d has two or three chain strikes"), HeroIndex),
				Hero->ChainStrikes.Num() >= 2 && Hero->ChainStrikes.Num() <= 3);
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
}

#endif
```

- [ ] **Step 2: Build and run `Ascendant.Game.Content` to confirm failure before seeding**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Content`
Expected: `BUILD OK`, and `Ascendant.Game.Content` FAILS because `/Game/Battle/Juice/DA_Juice_Default` does not exist yet.

- [ ] **Step 3: Create `Content/Python/synth_battle_audio.py` and update `Content/Python/seed_battle_content.py`, `README.md`, and `docs/playtest/battle-prototype-checklist.md`**

Create `Content/Python/synth_battle_audio.py`:
- Pure Python 3 (`array`, `math`, `os`, `wave`) with `SAMPLE_RATE = 48000`:
  - `write_mono_wav(path, samples)` and `write_stereo_wav(path, left, right)` writing 16-bit signed PCM (`sampwidth = 2`) with peak safety clamping (`[-32767, 32767]`).
  - Synthesize all 29 mono SFX `.wav` files into `output_dir`:
    `SW_BattleStart`, `SW_TurnReady`, `SW_BeatAnticipation`, `SW_CounterWarning`, `SW_StrikePerfect`, `SW_StrikeGood`, `SW_StrikeMiss`, `SW_CounterAttack`, `SW_ChainComplete`, `SW_DialZoneEnter`, `SW_DialHit`, `SW_DialMiss`, `SW_EnemyAttack`, `SW_EnemyHeavyAttack`, `SW_EnemyBuff`, `SW_DamageLight`, `SW_DamageHeavy`, `SW_Defend`, `SW_Heal`, `SW_AscendTransform`, `SW_AscensionEnd`, `SW_MasteryUp`, `SW_CombatantDefeated`, `SW_VictoryStinger`, `SW_DefeatStinger`, `SW_MenuNavigate`, `SW_MenuConfirm`, `SW_MenuBack`, and `SW_CalibrationPulse` (with immediate `< 0.5 ms` transient onset at frame `0` for accurate latency calibration).
  - Synthesize 3 seamlessly looping `16.0 s` (`768,000` frames at `48,000 Hz`, `120 BPM`, 8 bars of 4/4 in original D Dorian `Dm9 - Bbmaj7 - Gm7 - Asus4` repeated ×2 via precomputed 2.0 s bar buffers so synthesis finishes in `< 1.0 s`) stereo stems:
    - `SW_Music_Base.wav`: driving eighth-note octave bass + warm stereo Dorian pad (all sustained partial frequencies quantized to integer multiples of `0.5 Hz` so `2.0 s` / `16.0 s` bar boundaries have zero phase discontinuity).
    - `SW_Music_Strike.wav`: syncopated 16th-note percussion (kick/tom/hat) + rhythmic arpeggio pulse locked to the `120 BPM` grid.
    - `SW_Music_Ascended.wav`: soaring fifth/octave harmonic choir-lead counter-melody.
  - Return `dict[str, str]` mapping asset name (`"SW_*"`) to absolute `.wav` file path.

```python
"""Deterministic pure-Python 48 kHz WAV synthesizer for Ascendant starter SFX and 3-stem music."""

from __future__ import annotations

from array import array
import math
import os
import wave

SAMPLE_RATE = 48000
TWO_PI = 2.0 * math.pi


def _clamp_i16(val: float) -> int:
    scaled = int(round(max(-0.96, min(0.96, val)) * 32767.0))
    return max(-32767, min(32767, scaled))


def _write_mono(path: str, samples: list[float], fade_in_s: float = 0.002, fade_out_s: float = 0.006) -> str:
    n = len(samples)
    fi = max(0, int(SAMPLE_RATE * fade_in_s))
    fo = max(1, int(SAMPLE_RATE * fade_out_s))
    pcm = array("h", [0] * n)
    for i, s in enumerate(samples):
        env = 1.0
        if fi > 0 and i < fi:
            env *= i / fi
        if i >= n - fo:
            env *= max(0.0, (n - 1 - i) / fo)
        pcm[i] = _clamp_i16(s * env)
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(pcm.tobytes())
    return path


def _write_stereo_pcm(path: str, interleaved: array) -> str:
    with wave.open(path, "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(interleaved.tobytes())
    return path


def _hash_noise(index: int) -> float:
    x = (index * 1103515245 + 12345) & 0x7FFFFFFF
    return (x / 1073741823.5) - 1.0


def _sweep_burst(
    duration: float,
    f_start: float,
    f_end: float,
    decay: float,
    overtone_ratio: float = 1.5,
    overtone_gain: float = 0.35,
    noise_gain: float = 0.0,
    gain: float = 0.75,
) -> list[float]:
    n = int(SAMPLE_RATE * duration)
    out = [0.0] * n
    phase = 0.0
    phase2 = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        frac = i / max(1, n - 1)
        freq = f_start + (f_end - f_start) * (frac ** 0.65)
        phase += TWO_PI * freq / SAMPLE_RATE
        phase2 += TWO_PI * (freq * overtone_ratio) / SAMPLE_RATE
        amp = math.exp(-decay * t)
        transient = _hash_noise(i) * math.exp(-55.0 * t) * noise_gain
        out[i] = gain * ((math.sin(phase) + overtone_gain * math.sin(phase2)) * amp + transient)
    return out


def _arpeggio(notes_hz: list[float], note_len: float, tail: float, gain: float = 0.68) -> list[float]:
    total_s = len(notes_hz) * note_len + tail
    n = int(SAMPLE_RATE * total_s)
    out = [0.0] * n
    for idx, freq in enumerate(notes_hz):
        start_i = int(idx * note_len * SAMPLE_RATE)
        dur_n = n - start_i
        for j in range(dur_n):
            t = j / SAMPLE_RATE
            env = min(1.0, t / 0.004) * math.exp(-4.8 * t)
            s = math.sin(TWO_PI * freq * t) + 0.4 * math.sin(TWO_PI * freq * 2.0 * t)
            out[start_i + j] += gain * 0.55 * s * env
    return out


def _quantize_bar_freq(freq: float, bar_seconds: float = 2.0) -> float:
    step = 1.0 / bar_seconds
    return max(step, round(freq / step) * step)


def _generate_music_stems(output_dir: str) -> dict[str, str]:
    # 8 bars at 120 BPM (2.0s per 4/4 bar -> 16.0s = 768,000 stereo frames).
    # Synthesize 4 distinct 2.0s chord bars in D Dorian (Dm9, Bbmaj7, Gm7, Asus4) and repeat twice for 8 bars.
    bar_frames = SAMPLE_RATE * 2
    chord_prog = [
        (73.42, [293.66, 349.23, 440.00, 659.25], [587.33, 659.25, 880.00, 783.99]),
        (58.27, [233.08, 293.66, 349.23, 440.00], [587.33, 523.25, 698.46, 659.25]),
        (49.00, [196.00, 293.66, 349.23, 587.33], [783.99, 698.46, 587.33, 523.25]),
        (55.00, [220.00, 293.66, 329.63, 440.00], [659.25, 587.33, 659.25, 880.00]),
    ]

    base_bars: list[array] = []
    strike_bars: list[array] = []
    ascend_bars: list[array] = []

    eighth_frames = SAMPLE_RATE // 4      # 0.25s
    sixteenth_frames = SAMPLE_RATE // 8   # 0.125s
    beat_frames = SAMPLE_RATE // 2        # 0.50s

    for bass_hz, pad_chord, lead_notes in chord_prog:
        q_bass = _quantize_bar_freq(bass_hz)
        q_bass_oct = _quantize_bar_freq(bass_hz * 2.0)
        q_pads = [_quantize_bar_freq(f) for f in pad_chord]
        q_leads = [_quantize_bar_freq(f) for f in lead_notes]

        base_buf = array("h", [0] * (bar_frames * 2))
        strike_buf = array("h", [0] * (bar_frames * 2))
        ascend_buf = array("h", [0] * (bar_frames * 2))

        for i in range(bar_frames):
            t = i / SAMPLE_RATE
            eighth_pos = (i % eighth_frames) / SAMPLE_RATE
            eighth_idx = i // eighth_frames
            sixteenth_pos = (i % sixteenth_frames) / SAMPLE_RATE
            sixteenth_idx = i // sixteenth_frames
            beat_idx = i // beat_frames
            beat_pos = (i % beat_frames) / SAMPLE_RATE

            # Stem 1: Base (driving eighth-note bass + stereo Dorian pad)
            bass_freq = q_bass if (eighth_idx % 2 == 0) else q_bass_oct
            bass_env = min(1.0, eighth_pos / 0.005) * math.exp(-7.5 * eighth_pos)
            bass = 0.34 * bass_env * (math.sin(TWO_PI * bass_freq * t) + 0.35 * math.sin(TWO_PI * bass_freq * 2.0 * t))

            pad_l = 0.0
            pad_r = 0.0
            for p_idx, pf in enumerate(q_pads):
                s = math.sin(TWO_PI * pf * t)
                pan_l = 0.68 if (p_idx % 2 == 0) else 0.38
                pan_r = 0.38 if (p_idx % 2 == 0) else 0.68
                pad_l += s * pan_l
                pad_r += s * pan_r
            base_l = bass + 0.11 * pad_l
            base_r = bass + 0.11 * pad_r
            base_buf[2 * i] = _clamp_i16(base_l)
            base_buf[2 * i + 1] = _clamp_i16(base_r)

            # Stem 2: Strike (syncopated 120 BPM drums + crisp 16th pulse)
            kick = 0.0
            if sixteenth_idx in (0, 4, 6, 8, 12, 14):
                k_freq = 125.0 * math.exp(-28.0 * sixteenth_pos) + 46.0
                kick = 0.42 * math.sin(TWO_PI * k_freq * sixteenth_pos) * math.exp(-16.0 * sixteenth_pos)
            snare = 0.0
            if sixteenth_idx in (4, 12):
                snare = 0.28 * _hash_noise(i) * math.exp(-26.0 * sixteenth_pos)
            hat_decay = 38.0 if (sixteenth_idx % 2 == 1) else 55.0
            hat = 0.12 * _hash_noise(i + 7919) * math.exp(-hat_decay * sixteenth_pos)
            arp_f = q_pads[sixteenth_idx % len(q_pads)] * 2.0
            arp = 0.14 * math.sin(TWO_PI * arp_f * t) * math.exp(-18.0 * sixteenth_pos)
            st_l = kick + snare + hat * 0.85 + arp * (0.8 if (sixteenth_idx % 2 == 0) else 0.4)
            st_r = kick + snare + hat * 1.15 + arp * (0.4 if (sixteenth_idx % 2 == 0) else 0.8)
            strike_buf[2 * i] = _clamp_i16(st_l)
            strike_buf[2 * i + 1] = _clamp_i16(st_r)

            # Stem 3: Ascended (soaring harmonic lead + fifth shimmer)
            lead_f = q_leads[min(3, beat_idx)]
            lead_env = min(1.0, beat_pos / 0.018) * (0.65 + 0.35 * math.exp(-3.2 * beat_pos))
            vibrato = 1.0 + 0.0025 * math.sin(TWO_PI * 5.0 * t)
            lead = 0.22 * lead_env * (
                math.sin(TWO_PI * lead_f * vibrato * t)
                + 0.45 * math.sin(TWO_PI * (lead_f * 1.5) * t)
                + 0.25 * math.sin(TWO_PI * (lead_f * 2.0) * t)
            )
            shimmer_l = lead + 0.08 * math.sin(TWO_PI * (q_pads[0] * 4.0) * t)
            shimmer_r = lead + 0.08 * math.sin(TWO_PI * (q_pads[-1] * 2.0) * t)
            ascend_buf[2 * i] = _clamp_i16(shimmer_l)
            ascend_buf[2 * i + 1] = _clamp_i16(shimmer_r)

        base_bars.append(base_buf)
        strike_bars.append(strike_buf)
        ascend_bars.append(ascend_buf)

    full_base = array("h")
    full_strike = array("h")
    full_ascend = array("h")
    for _repeat in range(2):
        for b_idx in range(4):
            full_base.extend(base_bars[b_idx])
            full_strike.extend(strike_bars[b_idx])
            full_ascend.extend(ascend_bars[b_idx])

    return {
        "SW_Music_Base": _write_stereo_pcm(os.path.join(output_dir, "SW_Music_Base.wav"), full_base),
        "SW_Music_Strike": _write_stereo_pcm(os.path.join(output_dir, "SW_Music_Strike.wav"), full_strike),
        "SW_Music_Ascended": _write_stereo_pcm(os.path.join(output_dir, "SW_Music_Ascended.wav"), full_ascend),
    }


def generate_all(output_dir: str) -> dict[str, str]:
    os.makedirs(output_dir, exist_ok=True)
    files: dict[str, str] = {}

    def add_sfx(name: str, samples: list[float], fade_in_s: float = 0.002) -> None:
        files[name] = _write_mono(os.path.join(output_dir, f"{name}.wav"), samples, fade_in_s=fade_in_s)

    add_sfx("SW_BattleStart", _arpeggio([293.66, 440.00, 587.33], 0.09, 0.35, 0.78))
    add_sfx("SW_TurnReady", _arpeggio([587.33, 880.00], 0.055, 0.14, 0.55))
    add_sfx("SW_BeatAnticipation", _sweep_burst(0.13, 310.0, 740.0, 11.0, 2.0, 0.20, 0.12, 0.45), fade_in_s=0.012)
    add_sfx("SW_CounterWarning", _arpeggio([1174.66, 1661.22], 0.065, 0.12, 0.82), fade_in_s=0.001)
    add_sfx("SW_StrikePerfect", _sweep_burst(0.24, 660.0, 587.33, 12.0, 1.5, 0.55, 0.35, 0.85), fade_in_s=0.0005)
    add_sfx("SW_StrikeGood", _sweep_burst(0.18, 360.0, 220.0, 15.0, 1.5, 0.30, 0.25, 0.76), fade_in_s=0.0005)
    add_sfx("SW_StrikeMiss", _sweep_burst(0.18, 195.0, 72.0, 14.0, 1.25, 0.25, 0.10, 0.68))
    add_sfx("SW_CounterAttack", _sweep_burst(0.28, 920.0, 140.0, 10.5, 1.41, 0.50, 0.45, 0.86), fade_in_s=0.0005)
    add_sfx("SW_ChainComplete", _arpeggio([587.33, 739.99, 880.00, 1174.66], 0.065, 0.26, 0.80))
    add_sfx("SW_DialZoneEnter", _sweep_burst(0.05, 1318.5, 1174.66, 42.0, 2.0, 0.25, 0.05, 0.52), fade_in_s=0.0005)
    add_sfx("SW_DialHit", _sweep_burst(0.21, 784.0, 523.25, 13.0, 1.5, 0.48, 0.30, 0.82), fade_in_s=0.0005)
    add_sfx("SW_DialMiss", _sweep_burst(0.17, 240.0, 88.0, 15.0, 1.33, 0.30, 0.08, 0.66))
    add_sfx("SW_EnemyAttack", _sweep_burst(0.22, 260.0, 95.0, 12.0, 1.5, 0.30, 0.22, 0.72))
    add_sfx("SW_EnemyHeavyAttack", _sweep_burst(0.34, 180.0, 52.0, 8.5, 1.5, 0.45, 0.35, 0.88))
    add_sfx("SW_EnemyBuff", _sweep_burst(0.42, 220.0, 587.33, 5.5, 1.5, 0.45, 0.06, 0.72))
    add_sfx("SW_DamageLight", _sweep_burst(0.19, 240.0, 75.0, 15.0, 1.4, 0.28, 0.32, 0.76), fade_in_s=0.0005)
    add_sfx("SW_DamageHeavy", _sweep_burst(0.32, 165.0, 44.0, 9.0, 1.5, 0.42, 0.45, 0.90), fade_in_s=0.0005)
    add_sfx("SW_Defend", _arpeggio([440.00, 659.25], 0.06, 0.20, 0.68))
    add_sfx("SW_Heal", _arpeggio([523.25, 659.25, 783.99, 1046.50], 0.07, 0.28, 0.68))
    add_sfx("SW_AscendTransform", _arpeggio([293.66, 440.00, 587.33, 880.00, 1174.66], 0.11, 0.48, 0.86))
    add_sfx("SW_AscensionEnd", _arpeggio([880.00, 587.33, 440.00, 293.66], 0.08, 0.22, 0.64))
    add_sfx("SW_MasteryUp", _arpeggio([587.33, 880.00, 1174.66, 1479.98], 0.08, 0.35, 0.82))
    add_sfx("SW_CombatantDefeated", _sweep_burst(0.48, 280.0, 46.0, 6.2, 1.2, 0.35, 0.28, 0.82))
    add_sfx("SW_VictoryStinger", _arpeggio([587.33, 739.99, 880.00, 1174.66, 1479.98], 0.14, 0.95, 0.85))
    add_sfx("SW_DefeatStinger", _arpeggio([440.00, 392.00, 349.23, 293.66], 0.24, 0.75, 0.76))
    add_sfx("SW_MenuNavigate", _sweep_burst(0.038, 987.77, 880.00, 55.0, 2.0, 0.18, 0.0, 0.46), fade_in_s=0.0005)
    add_sfx("SW_MenuConfirm", _arpeggio([659.25, 987.77], 0.042, 0.09, 0.60), fade_in_s=0.0005)
    add_sfx("SW_MenuBack", _arpeggio([659.25, 493.88], 0.045, 0.09, 0.56), fade_in_s=0.0005)
    # Zero-fade immediate transient click at sample 0 for sub-ms latency calibration accuracy
    add_sfx("SW_CalibrationPulse", _sweep_burst(0.055, 1567.98, 783.99, 48.0, 2.0, 0.35, 0.25, 0.85), fade_in_s=0.0)

    files.update(_generate_music_stems(output_dir))
    return files


if __name__ == "__main__":
    repo_root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
    out_path = os.path.join(repo_root, "Intermediate", "AudioSeed")
    generated = generate_all(out_path)
    print(f"Generated {len(generated)} WAV files in {out_path}")
```

Update `Content/Python/seed_battle_content.py`:
- Add `import os` and `import sys`; append `os.path.dirname(__file__)` to `sys.path` and `import synth_battle_audio`.
- Add `seed_audio_waves() -> dict[str, unreal.SoundWave]`:
  - Generates `.wav` files into `os.path.join(unreal.Paths.project_intermediate_dir(), "AudioSeed")` via `synth_battle_audio.generate_all(...)`.
  - Imports all `.wav` files into `"/Game/Audio"` via `unreal.AutomatedAssetImportData` (`destination_path = "/Game/Audio"`, `filenames = list(wav_paths.values())`, `replace_existing = True`).
  - Loads each `/Game/Audio/<Name>`, sets `wave_asset.set_editor_property("looping", name.startswith("SW_Music_"))`, and calls `save_asset_checked(wave_asset, f"/Game/Audio/{name}")`.
- Add `seed_vfx_systems() -> dict[str, unreal.NiagaraSystem]`:
  - Duplicates UE 5.8's built-in Niagara templates idempotently (if `/Game/VFX/<Name>` already exists, loads it; else calls `ASSET_SUBSYSTEM.duplicate_asset(source_template, f"/Game/VFX/{name}")`) and saves each package:
    - `NS_PerfectHit`, `NS_GoodHit`, `NS_EnemyHit` <- `"/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight"`
    - `NS_CounterFlash`, `NS_HeavyHit`, `NS_HealShimmer`, `NS_AscendExplosion`, `NS_DefeatBurst` <- `"/Niagara/DefaultAssets/Templates/Systems/RadialBurst"`
    - `NS_AscensionAura`, `NS_EnemyBuffAura`, `NS_DefendAura` <- `"/Niagara/DefaultAssets/Templates/Systems/FountainLightweight"`
- Add `seed_juice_theme(waves, vfx) -> unreal.BattleJuiceTheme`:
  - Loads or creates `/Game/Battle/Juice/DA_Juice_Default` (`unreal.BattleJuiceTheme`), calls `theme.set_sound(...)` for all 29 `unreal.BattleSoundCue` values, `theme.set_music_stems(waves["SW_Music_Base"], waves["SW_Music_Strike"], waves["SW_Music_Ascended"])`, and `theme.set_effect(...)` for all 11 `unreal.BattleVfxCue` values, then saves `/Game/Battle/Juice/DA_Juice_Default`.
- In `main()`:
  - Run `waves = seed_audio_waves()`, `vfx = seed_vfx_systems()`, `juice_theme = seed_juice_theme(waves, vfx)`, and wire `encounter.set_juice_theme(juice_theme)` before saving `DA_Encounter_Prologue`.

Update `README.md` and `docs/playtest/battle-prototype-checklist.md`:
- Document the `open -a "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app" --args "$PWD/Ascendant.uproject"` Editor launch command, the rhythmic audio + 3-stem music + Niagara VFX architecture, `DA_Juice_Default` / `FCombatantJuiceOverrides` drop-in asset swapping, and the 3 new Options settings (`Audio Beat Guide`, `Music Volume`, `SFX Volume`).
- Add Section 11 (**Audio & Niagara VFX Feel**) to `docs/playtest/battle-prototype-checklist.md` covering pre-beat anticipation & Counter warning clarity, `+2` semitone combo pitch progression, seamless 3-stem music swells across Strikes & Ascension, world-space Niagara bursts unaffected by hit-stop, persistent combatant auras, calibration audio ticks, and live Music/SFX volume sliders.

- [ ] **Step 4: Run Python synthesis check, content seed, and full test suites**

Run:
```bash
python3 Content/Python/synth_battle_audio.py
scripts/seed-content.sh
scripts/test.sh Ascendant.Game.Content
scripts/test.sh
scripts/test.sh ArenaE2E
```
Expected:
- `Generated 32 WAV files`
- `SEED OK`
- `PASS` on `Ascendant.Game.Content`
- `PASS` on all `Ascendant` specs (`scripts/test.sh`)
- `PASS` on `ArenaE2E.AutoPlay.FullBattle` (`scripts/test.sh ArenaE2E`)

- [ ] **Step 5: Commit code, docs, and Git LFS seeded assets**

Verify `Intermediate/` is untracked and `.uasset` files in `Content/Audio/`, `Content/VFX/`, and `Content/Battle/Juice/` are tracked via Git LFS (`git lfs status`), then commit:

```bash
git add Content/Python/synth_battle_audio.py Content/Python/seed_battle_content.py Source/AscendantGame/Private/Tests/BattleContentTests.cpp README.md docs/playtest/battle-prototype-checklist.md Content/Audio Content/VFX Content/Battle Content/Greybox Content/Maps
git commit -m "feat(content): seed procedural 48kHz audio stems Niagara VFX and DA_Juice_Default"
```
