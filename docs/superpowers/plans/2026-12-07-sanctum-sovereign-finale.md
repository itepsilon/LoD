# Sanctum Sovereign Boss Finale & Campaign Clear (Slice 5B) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Deliver **Ascendant**'s 3-phase elemental-shifting **Sanctum Sovereign** final boss encounter (`100% → 65% → 30%`, `Astral → Ember → Eclipse`, 1-turn telegraphed windup → party-wide elemental AoE `Sovereign Judgment`), stationary Inner Sanctum Dais apex staging (`Guardian_SanctumSovereign`), event-driven top-center `UBattleBossBannerWidget`, live 3D phase tint shifts, endgame trophy Relic (`DA_Gear_AstralCrown`), and Campaign Clear Triumph & pacified post-clear free-roam (`UAscendantSaveGame` v4 compatible).

**Architecture:** Pure-C++ `BattleCore` (`FBossPhaseSpec`, `FBossJudgmentSpec`, `BossPhaseShifted`/`BossJudgmentWindup`/`BossJudgmentUnleashed`, `EEnemyAction::JudgmentWindup`, `EvaluateBossPhaseShift`, `RunEnemyTurn` AoE Judgment state machine, and derived `FBattleProgression::IsCampaignCleared`) drives thin `AscendantGame` `UEnemyDefinition` boss authoring, event-driven `UBattleBossBannerWidget`/Audio/VFX/3D tint presentation, Campaign Clear UI (`UBattleResultsWidget`, `UBattleCampWidget`, `UFieldHUDWidget`), pacified post-clear field exploration, and headless Python asset seeding.

**Tech Stack:** Unreal Engine 5.8.4, C++20 (`bWarningsAsErrors = true`, `bUseUnity = false` in `BattleCore`), UMG/Slate programmatic widgets (zero Blueprint graphs, zero new plugins), Python EditorScripting headless asset seeding, UE Automation Spec (`bElevateLogWarningsToErrors = true`).

## Global Constraints

- **100% Original IP:** Zero names, attacks, phases, relics, or copy from *The Legend of Dragoon* or any existing game. Approved Slice 5B terms: `Sanctum Sovereign`, `Astral Ward`, `Solar Crucible`, `Eclipse Overdrive`, `Sovereign Judgment`, `Astral Crown`, `Sanctum Reclaimed`.
- **`BattleCore` Purity:** `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` dependencies. All new fields on `FCombatantSetup` (`BossPhases`, `BossJudgment`) default cleanly so all `138` existing `BattleCore` specs compile and pass unchanged.
- **Zero Blueprint Graphs & Zero New Plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` unchanged.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots, zero `-Wshadow`, zero `UE_DEPRECATED`).
- **Event-Driven Presentation Rule:** Because `FBattleFlow` resolves simulation turns synchronously before `FBattlePlayback` drips events, `UBattleHUDWidget`/`UBattleBossBannerWidget`, `ABattleDirector`, `FBattleAudioCuePlanner`, and `FBattleVfxCuePlanner` MUST track presented boss phase, element, HP, and windup state from paced `FBattleEvent`s rather than reading post-turn `InSim` state prematurely.
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, bound all simulation loops, delete test `.sav` files via RAII teardown, and isolate `UAscendantUserSettings` in-memory without calling `SaveSettings()` or touching `Saved/`.
- **Localization Parity:** 100% bidirectional 1:1 parity between `BattleText::AllKeys()` (`BattleText.cpp`) and `Content/Localization/StringTables/BattleUI.csv` (`Ascendant.Game.Text`).
- **Repository & LFS Hygiene:** Keep `Intermediate/`, `Saved/`, and `__pycache__/` untracked; all `.uasset`/`.umap` files tracked under Git LFS; preserve all Slice 3B `CTF_UseComplexAsSimple` collision flags on all 5 meshes and per-map `WorldSettings->DefaultGameMode` overrides during seeding, reverting timestamp-only churn on untouched binary assets.

## File Structure

| File | Action | Responsibility |
|---|---|---|
| `Source/BattleCore/Public/BattleTypes.h` | Modify | `FBossPhaseSpec`, `FBossJudgmentSpec`, `FCombatantSetup::BossPhases`/`BossJudgment`/`IsBoss()` |
| `Source/BattleCore/Public/BattleEvents.h` | Modify | `BossPhaseShifted`, `BossJudgmentWindup`, `BossJudgmentUnleashed` |
| `Source/BattleCore/Public/BattleEnemyBrain.h` | Modify | `EEnemyAction::JudgmentWindup`, `ChooseAction(..., float JudgmentWeight = 0.0f)` |
| `Source/BattleCore/Private/BattleEnemyBrain.cpp` | Modify | Roll `JudgmentWindup` alongside `Basic`/`Strong`/`Buff` |
| `Source/BattleCore/Private/BattleSetupValidator.cpp` | Modify | Validate `BossPhases` thresholds, weights, stats, and `BossJudgment` |
| `Source/BattleCore/Public/BattleSimulation.h` | Modify | `BossPhaseIndex`, `bJudgmentCharged`, `JudgmentCooldownTurns`, active getters, `EvaluateBossPhaseShift` |
| `Source/BattleCore/Private/BattleSimulation.cpp` | Modify | Phase shift on `ApplyDamage`, debuff purge, speed/attack/counter scaling, AoE Judgment windup/unleash |
| `Source/BattleCore/Public/BattleProgression.h` | Modify | `FVictorySummary::bCampaignCleared`, `FBattleProgression::IsCampaignCleared` |
| `Source/BattleCore/Private/BattleProgression.cpp` | Modify | Implement `FBattleProgression::IsCampaignCleared` |
| `Source/BattleCore/Private/Tests/BattleBossPhasesTests.cpp` | Create | `Ascendant.BattleCore.BossPhases` spec |
| `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp` | Modify | `IsCampaignCleared` unit tests |
| `Source/AscendantGame/Public/Data/BattleDefinitions.h` | Modify | `FBossPhaseSpecDef`, `UEnemyDefinition` boss authoring & Python helpers |
| `Source/AscendantGame/Private/Data/BattleDefinitions.cpp` | Modify | `FBossPhaseSpecDef::ToCore()`, `UEnemyDefinition` boss methods & `IsDataValid` |
| `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp` | Modify | Copy `BossPhases` and `BossJudgment` in `MakeEnemySetup` |
| `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` | Modify | `FAscendantSaveSlotSummary::bCampaignCleared`, `IsCampaignCleared()` |
| `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp` | Modify | Populate `bCampaignCleared` on `RecordBattleVictory` & `GetSlotSummary` |
| `Source/AscendantGame/Private/UI/BattleText.cpp` | Modify | Register 10 new Slice 5B localization keys (`180` total) |
| `Content/Localization/StringTables/BattleUI.csv` | Modify | Add 10 matching English strings (`180` total) |
| `Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp` | Modify | Test `UEnemyDefinition` boss phases, `IsCampaignCleared`, and Save Slot `bCampaignCleared` |
| `Source/AscendantGame/Public/UI/BattleHudViewModel.h` | Modify | `FBattleStatusRow` boss fields, `RomanNumeral(int32)` |
| `Source/AscendantGame/Private/UI/BattleHudViewModel.cpp` | Modify | Populate active boss element/phase/windup and implement `RomanNumeral` |
| `Source/AscendantGame/Public/UI/BattleBossBannerWidget.h` | Create | Top-center boss phase, HP, and windup warning widget |
| `Source/AscendantGame/Private/UI/BattleBossBannerWidget.cpp` | Create | Programmatic UMG construction and refresh logic for boss banner |
| `Source/AscendantGame/Public/UI/BattleHUDWidget.h` | Modify | Host `BossBannerWidget` and event-driven presented boss state |
| `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp` | Modify | Paced boss banner updates and boss floating popups |
| `Source/AscendantGame/Public/Arena/BattleCombatantActor.h` | Modify | `SetPhaseTintOverride(const FLinearColor& InBodyTint, const FLinearColor& InWeaponTint)` |
| `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp` | Modify | Live body & weapon tint update on boss phase transition |
| `Source/AscendantGame/Private/Battle/BattleDirector.cpp` | Modify | Handle `BossPhaseShifted`, `BossJudgmentWindup`, `BossJudgmentUnleashed` actor/camera cues |
| `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp` | Modify | Audio cues for `BossPhaseShifted`, `BossJudgmentWindup`, `BossJudgmentUnleashed` |
| `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp` | Modify | VFX bursts & windup aura for boss phase/judgment events |
| `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp` | Modify | Boss audio cue assertions |
| `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp` | Modify | Boss VFX cue & `PresentedAlive` AoE assertions |
| `Source/AscendantGame/Private/Tests/BattleHudViewModelTests.cpp` | Modify | `RomanNumeral` and active boss status row assertions |
| `Source/AscendantGame/Public/UI/BattleResultsWidget.h` | Modify | `GetTitleText()` accessor |
| `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp` | Modify | `SANCTUM RECLAIMED` Campaign Clear header & subtitle |
| `Source/AscendantGame/Public/UI/BattleCampWidget.h` | Modify | `GetTitleText()` accessor |
| `Source/AscendantGame/Private/UI/BattleCampWidget.cpp` | Modify | `★ SANCTUM CLEAR` header badge & `★ CLEAR` Save Slot badge |
| `Source/AscendantGame/Public/UI/FieldHUDWidget.h` | Modify | `RefreshThreat(..., bool bInCampaignCleared = false)` |
| `Source/AscendantGame/Private/UI/FieldHUDWidget.cpp` | Modify | Render `Sanctum Reclaimed ★` gold pacified badge |
| `Source/AscendantGame/Private/Game/FieldPlayerController.cpp` | Modify | Pacify roaming Threat across all zones when `IsCampaignCleared()` |
| `Source/AscendantGame/Public/Field/FieldSanctumLayout.h` | Modify | `FFieldGuardianSpec::IdleYawDegrees` |
| `Source/AscendantGame/Private/Field/FieldGuardianActor.cpp` | Modify | Stationary facing yaw & zero-radius non-aggro guards |
| `Source/AscendantGame/Private/Tests/BattleSovereignFinaleWorldTests.cpp` | Create | `Ascendant.Game.Battle.SovereignFinale` end-to-end world/UI spec |
| `Content/Python/seed_battle_content.py` | Modify | Seed `DA_Enemy_SanctumSovereign`, `DA_Encounter_SanctumSovereign`, `DA_Gear_AstralCrown`, wire `DA_Campaign_Sanctum` |
| `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp` | Modify | Add 4th guardian `Guardian_SanctumSovereign` at `(13150, 0, 480)` & Encounter→Guardian mapping |
| `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` | Modify | Validate 4 encounters, 14 gear assets, and Sovereign 3-phase DataAsset |
| `Source/AscendantGame/Private/Tests/FieldThreatAndLayoutTests.cpp` | Modify | Update milestone guardian count to 4 and check Sovereign apex coordinates |
| `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp` | Modify | Update guardian list to 4 including `Sanctum Sovereign` |
| `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp` | Modify | Update guardian count assertion to 4 |
| `README.md` | Modify | Document Slice 5B Multi-Phase Sanctum Sovereign & Campaign Clear |
| `docs/playtest/battle-prototype-checklist.md` | Modify | Add Section 18 Sanctum Sovereign & Campaign Clear checklist |

---

### Task 1: Pure-C++ `BattleCore` 3-Phase Boss Mechanics, Telegraphed AoE Judgment & `IsCampaignCleared`

**Files:**
- Modify: `Source/BattleCore/Public/BattleTypes.h`
- Modify: `Source/BattleCore/Public/BattleEvents.h`
- Modify: `Source/BattleCore/Public/BattleEnemyBrain.h`
- Modify: `Source/BattleCore/Private/BattleEnemyBrain.cpp`
- Modify: `Source/BattleCore/Private/BattleSetupValidator.cpp`
- Modify: `Source/BattleCore/Public/BattleSimulation.h`
- Modify: `Source/BattleCore/Private/BattleSimulation.cpp`
- Modify: `Source/BattleCore/Public/BattleProgression.h`
- Modify: `Source/BattleCore/Private/BattleProgression.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleBossPhasesTests.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`

**Interfaces:**
- Consumes: `EBattleElement`, `EBattleStatus`, `FCombatantPassives`, `FBattleSimulation`, `FBattleTurnTimeline`, `FBattleProgression` (`BattleCore`).
- Produces:
  - `struct FBossPhaseSpec`, `struct FBossJudgmentSpec`, `FCombatantSetup::BossPhases`, `FCombatantSetup::BossJudgment`, `FCombatantSetup::IsBoss()`
  - `EBattleEventType::BossPhaseShifted`, `BossJudgmentWindup`, `BossJudgmentUnleashed`
  - `EEnemyAction::JudgmentWindup`, `FBattleEnemyBrain::ChooseAction(const FEnemyBehavior& Behavior, FRandomStream& Stream, float JudgmentWeight = 0.0f)`
  - `FCombatantState::BossPhaseIndex`, `bJudgmentCharged`, `JudgmentCooldownTurns`, `GetActiveElement()`, `GetActiveBehavior()`, `GetActiveStrongAttackStatus()`
  - `FVictorySummary::bCampaignCleared`, `FBattleProgression::IsCampaignCleared(const FCampaignState& InState, const TArray<FEncounterCampaignSpec>& InEncounters)`

- [ ] **Step 1: Write failing `Ascendant.BattleCore.BossPhases` & `IsCampaignCleared` tests**

1. Create `Source/BattleCore/Private/Tests/BattleBossPhasesTests.cpp`:

```cpp
#include "Misc/AutomationTest.h"
#include "BattleCoreTestFlags.h"
#include "BattleEnemyBrain.h"
#include "BattleSetupValidator.h"
#include "BattleSimulation.h"
#include "BattleTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FBattleSetup MakeThreePhaseBossSetup(int32 Seed = 101)
	{
		FBattleSetup Setup;
		Setup.Settings.Seed = Seed;
		Setup.Settings.bAutoStrike = true;

		FCombatantSetup HeroA = BattleTestFixtures::MakeHero(TEXT("Rhen"), 800, 120, 22, 16);
		HeroA.Stats.MaxMP = 100;
		HeroA.Element = EBattleElement::Ember;
		HeroA.InitialSpirit = BattleRules::MaxSpirit;

		FBattleSpellSpec StoneBlast;
		StoneBlast.Id = TEXT("TestStone");
		StoneBlast.Element = EBattleElement::Stone;
		StoneBlast.Target = EBattleSpellTarget::SingleEnemy;
		StoneBlast.MPCost = 10;
		StoneBlast.DamageMultiplier = 1.6f;
		HeroA.Spells.Add(StoneBlast);

		FBattleSpellSpec AstralRay;
		AstralRay.Id = TEXT("TestAstral");
		AstralRay.Element = EBattleElement::Astral;
		AstralRay.Target = EBattleSpellTarget::SingleEnemy;
		AstralRay.MPCost = 10;
		AstralRay.DamageMultiplier = 1.6f;
		HeroA.Spells.Add(AstralRay);

		FCombatantSetup HeroB = BattleTestFixtures::MakeHero(TEXT("Iselle"), 700, 80, 18, 15);
		HeroB.Stats.MaxMP = 100;
		HeroB.Element = EBattleElement::Gale;

		FCombatantSetup Boss = BattleTestFixtures::MakeEnemy(TEXT("SanctumSovereign"), 1000, 70, 20, 12);
		Boss.Element = EBattleElement::Astral;
		Boss.BossJudgment.DamageMultiplier = 1.45f;
		Boss.BossJudgment.CooldownTurns = 2;

		FBossPhaseSpec Phase1;
		Phase1.MaxHPPercentThreshold = 1.0f;
		Phase1.Element = EBattleElement::Astral;
		Phase1.Behavior = { 0.5f, 0.5f, 0.0f, 0.25f };
		Phase1.JudgmentWeight = 0.0f;
		Phase1.StrongAttackStatus = EBattleStatus::Sunder;
		Phase1.BonusAttack = 0;
		Phase1.BonusSpeed = 0;

		FBossPhaseSpec Phase2;
		Phase2.MaxHPPercentThreshold = 0.65f;
		Phase2.Element = EBattleElement::Ember;
		Phase2.Behavior = { 0.0f, 0.0f, 0.0f, 0.35f };
		Phase2.JudgmentWeight = 1.0f;
		Phase2.StrongAttackStatus = EBattleStatus::Burn;
		Phase2.BonusAttack = 8;
		Phase2.BonusSpeed = 4;

		FBossPhaseSpec Phase3;
		Phase3.MaxHPPercentThreshold = 0.30f;
		Phase3.Element = EBattleElement::Eclipse;
		Phase3.Behavior = { 0.0f, 0.0f, 0.0f, 0.45f };
		Phase3.JudgmentWeight = 1.0f;
		Phase3.StrongAttackStatus = EBattleStatus::Sunder;
		Phase3.BonusAttack = 16;
		Phase3.BonusSpeed = 8;

		Boss.BossPhases = { Phase1, Phase2, Phase3 };
		Setup.Combatants = { HeroA, HeroB, Boss };
		return Setup;
	}
}

BEGIN_DEFINE_SPEC(FBattleBossPhasesSpec, "Ascendant.BattleCore.BossPhases", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleBossPhasesSpec)

void FBattleBossPhasesSpec::Define()
{
	Describe(TEXT("Boss phase validation"), [this]()
	{
		It(TEXT("rejects invalid boss thresholds party bosses and invalid judgment multipliers"), [this]()
		{
			TArray<FString> Errors;
			FBattleSetup Valid = MakeThreePhaseBossSetup();
			TestTrue(TEXT("Valid 3-phase boss accepted"), FBattleSetupValidator::Validate(Valid, Errors));

			FBattleSetup PartyBoss = MakeThreePhaseBossSetup();
			PartyBoss.Combatants[0].BossPhases = PartyBoss.Combatants[2].BossPhases;
			Errors.Reset();
			TestFalse(TEXT("Party combatant with BossPhases rejected"), FBattleSetupValidator::Validate(PartyBoss, Errors));

			FBattleSetup BadFirst = MakeThreePhaseBossSetup();
			BadFirst.Combatants[2].BossPhases[0].MaxHPPercentThreshold = 0.8f;
			Errors.Reset();
			TestFalse(TEXT("Phase 0 threshold != 1 rejected"), FBattleSetupValidator::Validate(BadFirst, Errors));

			FBattleSetup NonDescending = MakeThreePhaseBossSetup();
			NonDescending.Combatants[2].BossPhases[2].MaxHPPercentThreshold = 0.65f;
			Errors.Reset();
			TestFalse(TEXT("Non-descending phase thresholds rejected"), FBattleSetupValidator::Validate(NonDescending, Errors));

			FBattleSetup BadJudgment = MakeThreePhaseBossSetup();
			BadJudgment.Combatants[2].BossJudgment.DamageMultiplier = 0.0f;
			Errors.Reset();
			TestFalse(TEXT("Non-positive JudgmentDamageMultiplier rejected when JudgmentWeight > 0"), FBattleSetupValidator::Validate(BadJudgment, Errors));
		});
	});

	Describe(TEXT("HP-threshold phase shifts debuff purge and live element shift"), [this]()
	{
		It(TEXT("shifts Phase I to II to III purges Burn and updates speed and weakness"), [this]()
		{
			FBattleSetup Setup = MakeThreePhaseBossSetup(42);
			Setup.Combatants[0].Stats.Attack = 260;
			Setup.Combatants[0].ChainStrike.Beats[0].DamageMultiplier = 1.6f;

			// Give HeroA a Burn-inflicting spell so we verify Burn purge on phase shift
			FBattleSpellSpec BurnSpell;
			BurnSpell.Id = TEXT("TestBurn");
			BurnSpell.Element = EBattleElement::Eclipse;
			BurnSpell.Target = EBattleSpellTarget::SingleEnemy;
			BurnSpell.MPCost = 5;
			BurnSpell.DamageMultiplier = 0.2f;
			BurnSpell.InflictStatus = EBattleStatus::Burn;
			BurnSpell.StatusTurns = 3;
			Setup.Combatants[0].Spells.Add(BurnSpell);

			FBattleSimulation Sim;
			TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
			Sim.ConsumeEvents();
			TestEqual(TEXT("Starts in Phase 0"), Sim.GetCombatant(2).BossPhaseIndex, 0);
			TestEqual(TEXT("Phase 0 active element is Astral"), Sim.GetCombatant(2).GetActiveElement(), EBattleElement::Astral);
			TestEqual(TEXT("Phase 0 effective speed is 12"), Sim.EffectiveSpeed(2), 12);

			// Ascend and inflict Burn while still in Phase 0
			TestEqual(TEXT("Ascend ok"), Sim.Ascend(), ECommandResult::Ok);
			Sim.ConsumeEvents();
			// Skip Iselle turn if active
			for (int32 Guard = 0; Guard < 8 && Sim.GetActiveCombatant() != 0 && !Sim.IsOver(); ++Guard)
			{
				TestEqual(TEXT("Defend ok"), Sim.Defend(), ECommandResult::Ok);
				Sim.ConsumeEvents();
			}
			TestEqual(TEXT("Cast TestBurn ok"), Sim.CastSpell(2, 2), ECommandResult::Ok);
			Sim.ConsumeEvents();
			TestTrue(TEXT("Boss carries Burn before phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Burn));

			// Push boss below 65% HP into Phase II (Ember)
			bool bSawPhase2 = false;
			bool bSawBurnExpired = false;
			for (int32 Turn = 0; Turn < 12 && Sim.GetCombatant(2).BossPhaseIndex == 0 && !Sim.IsOver(); ++Turn)
			{
				if (Sim.GetActiveCombatant() == 0)
				{
					TestEqual(TEXT("Attack boss ok"), Sim.Attack(2), ECommandResult::Ok);
					TestEqual(TEXT("Advance strike ok"), Sim.AdvanceTime(10.0), ECommandResult::Ok);
				}
				else
				{
					TestEqual(TEXT("Defend ok"), Sim.Defend(), ECommandResult::Ok);
				}
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::BossPhaseShifted && Ev.Source == 2 && Ev.Amount == 2)
					{
						bSawPhase2 = true;
						TestEqual(TEXT("Phase 2 element is Ember"), Ev.Element, EBattleElement::Ember);
					}
					if (Ev.Type == EBattleEventType::StatusExpired && Ev.Target == 2
						&& static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Burn)
					{
						bSawBurnExpired = true;
					}
				}
			}

			TestTrue(TEXT("Emitted BossPhaseShifted to Phase 2"), bSawPhase2);
			TestTrue(TEXT("Purged Burn with StatusExpired on phase shift"), bSawBurnExpired);
			TestFalse(TEXT("Boss no longer has Burn after phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Burn));
			TestEqual(TEXT("BossPhaseIndex is 1"), Sim.GetCombatant(2).BossPhaseIndex, 1);
			TestEqual(TEXT("Active element shifted to Ember"), Sim.GetCombatant(2).GetActiveElement(), EBattleElement::Ember);
			TestEqual(TEXT("Phase 2 speed increased to 16"), Sim.EffectiveSpeed(2), 16);
		});

		It(TEXT("skips straight from Phase I to Phase III on burst damage below 30 percent"), [this]()
		{
			FBattleSetup Setup = MakeThreePhaseBossSetup(55);
			Setup.Combatants[0].Stats.Attack = 900;
			Setup.Combatants[0].ChainStrike.Beats[0].DamageMultiplier = 1.0f;

			FBattleSimulation Sim;
			TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
			Sim.ConsumeEvents();
			TestEqual(TEXT("Attack ok"), Sim.Attack(2), ECommandResult::Ok);
			TestEqual(TEXT("Advance ok"), Sim.AdvanceTime(10.0), ECommandResult::Ok);

			bool bSawPhase3 = false;
			for (const FBattleEvent& Ev : Sim.ConsumeEvents())
			{
				if (Ev.Type == EBattleEventType::BossPhaseShifted && Ev.Source == 2 && Ev.Amount == 3 && Ev.Element == EBattleElement::Eclipse)
				{
					bSawPhase3 = true;
				}
			}
			TestTrue(TEXT("Burst skipped directly to Phase 3 Eclipse"), bSawPhase3);
			TestEqual(TEXT("BossPhaseIndex is 2"), Sim.GetCombatant(2).BossPhaseIndex, 2);
			TestEqual(TEXT("Active element is Eclipse"), Sim.GetCombatant(2).GetActiveElement(), EBattleElement::Eclipse);
		});
	});

	Describe(TEXT("Telegraphed Judgment Windup and party-wide AoE Unleash"), [this]()
	{
		It(TEXT("telegraphs for one turn unleashes elemental AoE mitigated by Ward and Immunity and enforces cooldown"), [this]()
		{
			FBattleSetup Setup = MakeThreePhaseBossSetup(88);
			// Start boss already in Phase II behavior via 100% threshold so Windup rolls deterministically on turn 1
			Setup.Combatants[2].BossPhases[0].Element = EBattleElement::Ember;
			Setup.Combatants[2].BossPhases[0].Behavior = { 0.0f, 0.0f, 0.0f, 0.0f };
			Setup.Combatants[2].BossPhases[0].JudgmentWeight = 1.0f;
			Setup.Combatants[2].BossPhases[0].StrongAttackStatus = EBattleStatus::Burn;
			Setup.Combatants[2].Stats.Speed = 30;
			Setup.Combatants[2].BossJudgment.CooldownTurns = 2;

			// Give HeroA Ember Ward + Burn Immunity; HeroB has neither
			Setup.Combatants[0].Stats.Defense = 20;
			Setup.Combatants[0].Element = EBattleElement::Astral;
			Setup.Combatants[0].Passives.AddElementWard(EBattleElement::Ember);
			Setup.Combatants[0].Passives.AddStatusImmunity(EBattleStatus::Burn);

			Setup.Combatants[1].Stats.Defense = 20;
			Setup.Combatants[1].Element = EBattleElement::Astral;

			FBattleSimulation Sim;
			TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
			const TArray<FBattleEvent> OpeningEvents = Sim.ConsumeEvents();

			bool bSawWindup = false;
			for (const FBattleEvent& Ev : OpeningEvents)
			{
				if (Ev.Type == EBattleEventType::BossJudgmentWindup && Ev.Source == 2 && Ev.Element == EBattleElement::Ember)
				{
					bSawWindup = true;
				}
			}
			TestTrue(TEXT("Boss telegraphed BossJudgmentWindup on opening turn"), bSawWindup);
			TestTrue(TEXT("Boss bJudgmentCharged set during windup"), Sim.GetCombatant(2).bJudgmentCharged);

			// Both heroes Defend/wait until boss unleashes Judgment
			bool bSawUnleash = false;
			bool bHeroAResistedBurn = false;
			int32 HeroADmg = 0;
			int32 HeroBDmg = 0;
			for (int32 Step = 0; Step < 8 && !bSawUnleash && !Sim.IsOver(); ++Step)
			{
				TestEqual(TEXT("Hero defends"), Sim.Defend(), ECommandResult::Ok);
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::BossJudgmentUnleashed && Ev.Source == 2 && Ev.Element == EBattleElement::Ember)
					{
						bSawUnleash = true;
					}
					if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 2 && Ev.Target == 0)
					{
						HeroADmg = Ev.Amount;
					}
					if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 2 && Ev.Target == 1)
					{
						HeroBDmg = Ev.Amount;
					}
					if (Ev.Type == EBattleEventType::StatusResisted && Ev.Target == 0
						&& static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Burn)
					{
						bHeroAResistedBurn = true;
					}
				}
			}

			TestTrue(TEXT("Boss unleashed Sovereign Judgment"), bSawUnleash);
			TestFalse(TEXT("bJudgmentCharged cleared after unleash"), Sim.GetCombatant(2).bJudgmentCharged);
			TestEqual(TEXT("Cooldown set to 2 turns"), Sim.GetCombatant(2).JudgmentCooldownTurns, 2);
			TestTrue(TEXT("Both heroes hit by party-wide AoE"), HeroADmg > 0 && HeroBDmg > 0);
			TestTrue(TEXT("Warded HeroA took less Ember AoE damage than unwarded HeroB"), HeroADmg < HeroBDmg);
			TestTrue(TEXT("Immune HeroA emitted StatusResisted for Burn"), bHeroAResistedBurn);
			TestTrue(TEXT("Unprotected HeroB received Burn from Judgment"), Sim.GetCombatant(1).HasStatus(EBattleStatus::Burn));
		});
	});
}

#endif
```

2. In `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`, add an `It` test for `FBattleProgression::IsCampaignCleared`:

```cpp
		It(TEXT("derives IsCampaignCleared when all campaign encounters are cleared"), [this]()
		{
			const TArray<FEncounterCampaignSpec> Encounters = {
				{ TEXT("OuterSteps"), 1, {}, {} },
				{ TEXT("SanctumSovereign"), 5, {}, {} }
			};
			FCampaignState State;
			TestFalse(TEXT("Empty encounter list never cleared"), FBattleProgression::IsCampaignCleared(State, {}));
			TestFalse(TEXT("Unclear campaign returns false"), FBattleProgression::IsCampaignCleared(State, Encounters));
			State.ClearedEncounters.Add(TEXT("OuterSteps"));
			TestFalse(TEXT("Partial clears return false"), FBattleProgression::IsCampaignCleared(State, Encounters));
			State.ClearedEncounters.Add(TEXT("SanctumSovereign"));
			TestTrue(TEXT("All encounters cleared returns true"), FBattleProgression::IsCampaignCleared(State, Encounters));
		});
```

- [ ] **Step 2: Run build to confirm RED failure**

Run: `scripts/build.sh`
Expected: FAIL (`FBossPhaseSpec`, `BossPhases`, `BossPhaseShifted`, `IsCampaignCleared` undefined).

- [ ] **Step 3: Implement `BattleCore` boss types, events, AI, validator, simulation hooks, and `IsCampaignCleared`**

1. In `Source/BattleCore/Public/BattleTypes.h`:
   - Add right after `FEnemyBehavior`:
```cpp
struct FBossPhaseSpec
{
	float MaxHPPercentThreshold = 1.0f;
	EBattleElement Element = EBattleElement::None;
	FEnemyBehavior Behavior;
	float JudgmentWeight = 0.0f;
	EBattleStatus StrongAttackStatus = EBattleStatus::None;
	int32 BonusAttack = 0;
	int32 BonusSpeed = 0;
};

struct FBossJudgmentSpec
{
	float DamageMultiplier = 1.45f;
	int32 CooldownTurns = 2;
};
```
   - Inside `FCombatantSetup` (under `// Enemy only`):
```cpp
	TArray<FBossPhaseSpec> BossPhases;
	FBossJudgmentSpec BossJudgment;
	bool IsBoss() const { return Side == EBattleSide::Enemy && !BossPhases.IsEmpty(); }
```

2. In `Source/BattleCore/Public/BattleEvents.h`:
   - Document and add `BossPhaseShifted`, `BossJudgmentWindup`, and `BossJudgmentUnleashed` to `enum class EBattleEventType : uint8`.

3. In `Source/BattleCore/Public/BattleEnemyBrain.h` & `Private/BattleEnemyBrain.cpp`:
   - Add `JudgmentWindup` to `enum class EEnemyAction : uint8`.
   - Update `ChooseAction`:
```cpp
EEnemyAction FBattleEnemyBrain::ChooseAction(const FEnemyBehavior& Behavior, FRandomStream& Stream, float JudgmentWeight)
{
	const float SafeJudgment = FMath::Max(0.0f, JudgmentWeight);
	const float Total = Behavior.BasicWeight + Behavior.StrongWeight + Behavior.BuffWeight + SafeJudgment;
	if (Total <= 0.0f)
	{
		return EEnemyAction::BasicAttack;
	}
	const float Roll = Stream.GetFraction() * Total;
	if (Roll < Behavior.BasicWeight)
	{
		return EEnemyAction::BasicAttack;
	}
	if (Roll < Behavior.BasicWeight + Behavior.StrongWeight)
	{
		return EEnemyAction::StrongAttack;
	}
	if (Roll < Behavior.BasicWeight + Behavior.StrongWeight + Behavior.BuffWeight)
	{
		return EEnemyAction::Buff;
	}
	return (SafeJudgment > 0.0f) ? EEnemyAction::JudgmentWindup : EEnemyAction::Buff;
}
```

4. In `Source/BattleCore/Private/BattleSetupValidator.cpp`:
   - Inside the combatant loop in `Validate`:
```cpp
		if (!Combatant.BossPhases.IsEmpty())
		{
			if (Combatant.Side != EBattleSide::Enemy)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: only Enemy combatants may define BossPhases"), *Tag));
			}
			bool bAnyJudgmentWeight = false;
			float PrevThreshold = 2.0f;
			for (int32 PhaseIdx = 0; PhaseIdx < Combatant.BossPhases.Num(); ++PhaseIdx)
			{
				const FBossPhaseSpec& PhaseSpec = Combatant.BossPhases[PhaseIdx];
				if (!FMath::IsFinite(PhaseSpec.MaxHPPercentThreshold))
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d].MaxHPPercentThreshold must be finite"), *Tag, PhaseIdx));
				}
				else if (PhaseIdx == 0)
				{
					if (!FMath::IsNearlyEqual(PhaseSpec.MaxHPPercentThreshold, 1.0f, 1e-4f))
					{
						OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[0].MaxHPPercentThreshold must be 1.0"), *Tag));
					}
				}
				else if (PhaseSpec.MaxHPPercentThreshold <= 0.0f || PhaseSpec.MaxHPPercentThreshold >= PrevThreshold)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d].MaxHPPercentThreshold must be strictly descending in (0, 1)"), *Tag, PhaseIdx));
				}
				PrevThreshold = PhaseSpec.MaxHPPercentThreshold;

				const FEnemyBehavior& B = PhaseSpec.Behavior;
				if (!FMath::IsFinite(B.BasicWeight) || !FMath::IsFinite(B.StrongWeight) || !FMath::IsFinite(B.BuffWeight)
					|| !FMath::IsFinite(PhaseSpec.JudgmentWeight)
					|| B.BasicWeight < 0.0f || B.StrongWeight < 0.0f || B.BuffWeight < 0.0f || PhaseSpec.JudgmentWeight < 0.0f)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d] weights must be finite and >= 0"), *Tag, PhaseIdx));
				}
				else if ((B.BasicWeight + B.StrongWeight + B.BuffWeight + PhaseSpec.JudgmentWeight) <= 0.0f)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d] total action weight must be > 0"), *Tag, PhaseIdx));
				}
				if (!FMath::IsFinite(B.CounterChance) || B.CounterChance < 0.0f || B.CounterChance > 1.0f)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d].CounterChance must be in [0, 1]"), *Tag, PhaseIdx));
				}
				if (PhaseSpec.BonusAttack < 0 || PhaseSpec.BonusSpeed < 0)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossPhases[%d] BonusAttack and BonusSpeed must be >= 0"), *Tag, PhaseIdx));
				}
				if (PhaseSpec.JudgmentWeight > 0.0f)
				{
					bAnyJudgmentWeight = true;
				}
			}
			if (bAnyJudgmentWeight)
			{
				if (!FMath::IsFinite(Combatant.BossJudgment.DamageMultiplier) || Combatant.BossJudgment.DamageMultiplier <= 0.0f)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossJudgment.DamageMultiplier must be finite and > 0"), *Tag));
				}
				if (Combatant.BossJudgment.CooldownTurns < 0)
				{
					OutErrors.Add(FString::Printf(TEXT("%s: BossJudgment.CooldownTurns must be >= 0"), *Tag));
				}
			}
		}
```
   - Note: for an enemy with `BossPhases`, allow `Combatant.Behavior` to have `BasicWeight + StrongWeight + BuffWeight == 0` ONLY if `!Combatant.BossPhases.IsEmpty()`, or keep `Setup.Behavior` synced with `BossPhases[0].Behavior` in tests/builder — checking `Combatant.BossPhases.IsEmpty()` on the existing enemy-behavior weight check prevents false rejections when a boss defines its weights purely in `BossPhases`!

5. In `Source/BattleCore/Public/BattleSimulation.h` & `Private/BattleSimulation.cpp`:
   - Add `BossPhaseIndex = 0`, `bJudgmentCharged = false`, `JudgmentCooldownTurns = 0`, `GetActiveElement()`, `GetActiveBehavior()`, `GetActiveStrongAttackStatus()` to `FCombatantState`, and declare `void EvaluateBossPhaseShift(int32 TargetIndex);` on `FBattleSimulation`.
   - Update `EffectiveAttack`, `EffectiveSpeed`, `ComputeDamage`, `Attack` (`RollCounter`), `BeginNextTurn` (`Burn` affinity), `ApplyDamage` (call `EvaluateBossPhaseShift(Target)` while `Victim.IsAlive() && Victim.Setup.IsBoss()`, and reset `bJudgmentCharged`/`JudgmentCooldownTurns` on defeat), and `RunEnemyTurn` (implementing the 2-branch windup/unleash + cooldown machine per spec §3.4).

6. In `Source/BattleCore/Public/BattleProgression.h` & `Private/BattleProgression.cpp`:
   - Add `bool bCampaignCleared = false;` to `FVictorySummary`.
   - Implement `FBattleProgression::IsCampaignCleared`:
```cpp
bool FBattleProgression::IsCampaignCleared(
	const FCampaignState& InState,
	const TArray<FEncounterCampaignSpec>& InEncounters)
{
	if (InEncounters.IsEmpty())
	{
		return false;
	}
	bool bCheckedAny = false;
	for (const FEncounterCampaignSpec& Enc : InEncounters)
	{
		if (Enc.EncounterId.IsNone())
		{
			continue;
		}
		bCheckedAny = true;
		if (!InState.ClearedEncounters.Contains(Enc.EncounterId))
		{
			return false;
		}
	}
	return bCheckedAny;
}
```

- [ ] **Step 4: Build and run `Ascendant.BattleCore` tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore`
Expected: `0` warnings; all `138` existing + new `Ascendant.BattleCore.BossPhases` & `IsCampaignCleared` tests PASS.

- [ ] **Step 5: Commit Task 1**

```bash
git add Source/BattleCore/Public/BattleTypes.h \
        Source/BattleCore/Public/BattleEvents.h \
        Source/BattleCore/Public/BattleEnemyBrain.h \
        Source/BattleCore/Private/BattleEnemyBrain.cpp \
        Source/BattleCore/Private/BattleSetupValidator.cpp \
        Source/BattleCore/Public/BattleSimulation.h \
        Source/BattleCore/Private/BattleSimulation.cpp \
        Source/BattleCore/Public/BattleProgression.h \
        Source/BattleCore/Private/BattleProgression.cpp \
        Source/BattleCore/Private/Tests/BattleBossPhasesTests.cpp \
        Source/BattleCore/Private/Tests/BattleProgressionTests.cpp
git commit -m "feat(core): add multi-phase boss mechanics, telegraphed AoE Judgment, and IsCampaignCleared"
```

---

### Task 2: `AscendantGame` `UEnemyDefinition` Boss Authoring, `FBattleSetupBuilder`, Campaign Clear Subsystem & 10 Localization Keys

**Files:**
- Modify: `Source/AscendantGame/Public/Data/BattleDefinitions.h`
- Modify: `Source/AscendantGame/Private/Data/BattleDefinitions.cpp`
- Modify: `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp`
- Modify: `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h`
- Modify: `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp`
- Modify: `Source/AscendantGame/Private/UI/BattleText.cpp`
- Modify: `Content/Localization/StringTables/BattleUI.csv`
- Test: `Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp`

**Interfaces:**
- Consumes: `FBossPhaseSpec`, `FBossJudgmentSpec`, `FVictorySummary::bCampaignCleared`, `FBattleProgression::IsCampaignCleared` from Task 1.
- Produces:
  - `FBossPhaseSpecDef`, `UEnemyDefinition::BossPhases`, `JudgmentDamageMultiplier`, `JudgmentCooldownTurns`, `ClearBossPhases()`, `AddBossPhase(...)`, `SetBossJudgment(float, int32)`
  - `FAscendantSaveSlotSummary::bCampaignCleared`, `UAscendantCampaignSubsystem::IsCampaignCleared() const`
  - 10 Slice 5B localization keys (`180/180` parity between `BattleText.cpp` and `BattleUI.csv`)

- [ ] **Step 1: Add failing boss DataAsset, Campaign Clear & Save Slot `bCampaignCleared` tests in `AscendantSaveV4AndGearTests.cpp`**

Append an `It(TEXT("authorizes multi-phase boss definitions propagates to setup and persists Campaign Clear in Save v4 slots"), ...)` test to `Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp`:

```cpp
	It(TEXT("authors multi-phase boss definitions propagates to setup and persists Campaign Clear in Save v4 slots"), [this]()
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

		const FString Prefix = TEXT("AscendantTest_BossSaveV4_");
		{
			FScopedSaveV4SlotCleanup SlotCleanup(Sub, Prefix);
			UCampaignDefinition* Campaign = MakeSaveV4TestCampaign();
			UEnemyDefinition* BossDef = Campaign->Encounters[0].Encounter->Enemies[0];
			BossDef->ClearBossPhases();
			BossDef->AddBossPhase(1.0f, EBattleElementType::Astral, 0.45f, 0.35f, 0.20f, 0.0f, 0.25f, EBattleStatusType::Sunder, 0, 0);
			BossDef->AddBossPhase(0.65f, EBattleElementType::Ember, 0.25f, 0.35f, 0.10f, 0.30f, 0.35f, EBattleStatusType::Burn, 6, 2);
			BossDef->AddBossPhase(0.30f, EBattleElementType::Eclipse, 0.15f, 0.35f, 0.10f, 0.40f, 0.45f, EBattleStatusType::Sunder, 12, 4);
			BossDef->SetBossJudgment(1.45f, 2);

			Sub->InitializeWithDefinition(Campaign);
			TestFalse(TEXT("Fresh campaign not cleared"), Sub->IsCampaignCleared());

			FBattleSetup Setup;
			TArray<FString> Errors;
			TestTrue(TEXT("Boss setup builds cleanly"), Sub->BuildActiveBattleSetup(FBattleSettings(), Setup, Errors));
			TestTrue(TEXT("Enemy combatant marked IsBoss"), Setup.Combatants[2].IsBoss());
			TestEqual(TEXT("Boss has 3 phases"), Setup.Combatants[2].BossPhases.Num(), 3);
			TestNearlyEqual(TEXT("Boss judgment multiplier 1x45"), Setup.Combatants[2].BossJudgment.DamageMultiplier, 1.45f, 1e-4f);
			TestEqual(TEXT("Boss judgment cooldown 2"), Setup.Combatants[2].BossJudgment.CooldownTurns, 2);

			FBattleSimulation DummySim;
			FVictorySummary Summary;
			Sub->RecordBattleVictory(DummySim, 900, Summary);
			TestTrue(TEXT("VictorySummary marks bCampaignCleared"), Summary.bCampaignCleared);
			TestTrue(TEXT("Subsystem IsCampaignCleared true"), Sub->IsCampaignCleared());

			TestTrue(TEXT("SaveToSlot 0 succeeds"), Sub->SaveToSlot(0));
			TestTrue(TEXT("Slot 0 summary reports bCampaignCleared"), Sub->GetSlotSummary(0).bCampaignCleared);

			Sub->StartNewCampaign();
			TestFalse(TEXT("NewCampaign clears bCampaignCleared"), Sub->IsCampaignCleared());
			TestTrue(TEXT("LoadFromSlot 0 restores Campaign Clear"), Sub->LoadFromSlot(0));
			TestTrue(TEXT("Restored campaign reports IsCampaignCleared"), Sub->IsCampaignCleared());
		}

		GI->Shutdown();
	});
```

- [ ] **Step 2: Run build to confirm RED failure**

Run: `scripts/build.sh`
Expected: FAIL (`ClearBossPhases`, `AddBossPhase`, `SetBossJudgment`, `IsCampaignCleared`, `bCampaignCleared` undefined).

- [ ] **Step 3: Implement `UEnemyDefinition` boss authoring, `FBattleSetupBuilder`, `UAscendantCampaignSubsystem` & 10 localization keys**

1. In `Source/AscendantGame/Public/Data/BattleDefinitions.h` & `Private/Data/BattleDefinitions.cpp`:
   - Add `FBossPhaseSpecDef` (`MaxHPPercentThreshold`, `Element`, `BasicWeight`, `StrongWeight`, `BuffWeight`, `JudgmentWeight`, `CounterChance`, `StrongAttackStatus`, `BonusAttack`, `BonusSpeed`, `FBossPhaseSpec ToCore() const;`).
   - Add `TArray<FBossPhaseSpecDef> BossPhases;`, `float JudgmentDamageMultiplier = 1.45f;`, `int32 JudgmentCooldownTurns = 2;`, plus `UFUNCTION(BlueprintCallable)` `ClearBossPhases()`, `AddBossPhase(float InMaxHPPercentThreshold, EBattleElementType InElement, float InBasicWeight, float InStrongWeight, float InBuffWeight, float InJudgmentWeight, float InCounterChance, EBattleStatusType InStrongAttackStatus, int32 InBonusAttack, int32 InBonusSpeed)`, and `SetBossJudgment(float InDamageMultiplier, int32 InCooldownTurns)`.
   - Validate `BossPhases` & `JudgmentDamageMultiplier`/`JudgmentCooldownTurns` in `UEnemyDefinition::IsDataValid`.

2. In `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp` (`MakeEnemySetup`):
```cpp
	Setup.BossPhases.Reserve(Enemy.BossPhases.Num());
	for (const FBossPhaseSpecDef& PhaseDef : Enemy.BossPhases)
	{
		Setup.BossPhases.Add(PhaseDef.ToCore());
	}
	Setup.BossJudgment.DamageMultiplier = Enemy.JudgmentDamageMultiplier;
	Setup.BossJudgment.CooldownTurns = Enemy.JudgmentCooldownTurns;
```

3. In `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` & `Private/Campaign/AscendantCampaignSubsystem.cpp`:
   - Add `bool bCampaignCleared = false;` to `FAscendantSaveSlotSummary`.
   - Add `bool IsCampaignCleared() const;` returning `ActiveCampaignDef != nullptr && FBattleProgression::IsCampaignCleared(State, EncounterSpecs)`.
   - In `RecordBattleVictory`: set `OutSummary.bCampaignCleared = IsCampaignCleared();` right after `FBattleProgression::ApplyBattleVictory(...)`.
   - In `GetSlotSummary`: set `Summary.bCampaignCleared = FBattleProgression::IsCampaignCleared(CandidateState, EncounterSpecs);` inside `if (ActiveCampaignDef)`.

4. Append the 10 new Slice 5B keys to `BattleText::AllKeys()` in `Source/AscendantGame/Private/UI/BattleText.cpp` AND exact matching rows to `Content/Localization/StringTables/BattleUI.csv`:
```csv
Boss_PhaseLabel,"PHASE {0} • {1}"
Boss_JudgmentWarning,"SOVEREIGN JUDGMENT IMMINENT — DEFEND OR WARD!"
Popup_BossPhaseShift,"PHASE {0} — {1}!"
Popup_BossWindup,"GATHERING RADIANCE!"
Popup_BossJudgment,"SOVEREIGN JUDGMENT!"
Victory_CampaignClearTitle,"SANCTUM RECLAIMED"
Victory_CampaignClearSubtitle,"Campaign Clear — The Astral Sanctum stands restored!"
Camp_CampaignClearBadge,"★ SANCTUM CLEAR"
Camp_SlotClearedTag,"★ CLEAR"
Field_Threat_Pacified,"Sanctum Reclaimed ★"
```

- [ ] **Step 4: Build and run Text & Campaign tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Text && scripts/test.sh Ascendant.Game.Campaign`
Expected: `0` warnings; `Ascendant.Game.Text` (`180/180` parity) and `Ascendant.Game.Campaign` PASS.

- [ ] **Step 5: Commit Task 2**

```bash
git add Source/AscendantGame/Public/Data/BattleDefinitions.h \
        Source/AscendantGame/Private/Data/BattleDefinitions.cpp \
        Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp \
        Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h \
        Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp \
        Source/AscendantGame/Private/UI/BattleText.cpp \
        Content/Localization/StringTables/BattleUI.csv \
        Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp
git commit -m "feat(campaign): add UEnemyDefinition boss phases, Campaign Clear persistence, and 10 finale localization keys"
```

---

### Task 3: Event-Driven `UBattleBossBannerWidget`, Live 3D Boss Phase Tint & Boss Audio/VFX/Popup Feedback

**Files:**
- Modify: `Source/AscendantGame/Public/UI/BattleHudViewModel.h`
- Modify: `Source/AscendantGame/Private/UI/BattleHudViewModel.cpp`
- Create: `Source/AscendantGame/Public/UI/BattleBossBannerWidget.h`
- Create: `Source/AscendantGame/Private/UI/BattleBossBannerWidget.cpp`
- Modify: `Source/AscendantGame/Public/UI/BattleHUDWidget.h`
- Modify: `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp`
- Modify: `Source/AscendantGame/Public/Arena/BattleCombatantActor.h`
- Modify: `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp`
- Modify: `Source/AscendantGame/Private/Battle/BattleDirector.cpp`
- Modify: `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp`
- Modify: `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleHudViewModelTests.cpp`

**Interfaces:**
- Consumes: `BossPhaseShifted`, `BossJudgmentWindup`, `BossJudgmentUnleashed`, `FCombatantState::GetActiveElement()` (Task 1), and the 10 localization keys (Task 2).
- Produces:
  - `FBattleHudViewModel::RomanNumeral(int32)`, `FBattleStatusRow::{bIsBoss, BossPhaseNumber, bJudgmentCharged}`
  - `UBattleBossBannerWidget` (`RefreshBossBanner`, `GetBossNameText`, `GetPhaseBadgeText`, `GetHPText`, `IsWarningVisible`, `GetWarningText`), `UBattleHUDWidget::GetBossBannerWidget()`
  - `ABattleCombatantActor::SetPhaseTintOverride(const FLinearColor& InBodyTint, const FLinearColor& InWeaponTint)`

- [ ] **Step 1: Add failing unit tests for boss Audio, VFX, and HudViewModel**

1. In `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp`, add an `It(TEXT("plans stingers for BossPhaseShifted BossJudgmentWindup and BossJudgmentUnleashed"), ...)` test checking `AscendTransform` (`1.0f`, `0.92f`), `CounterWarning` (`0.95f`, `0.85f`), and `EnemyHeavyAttack` (`1.0f`, `0.88f`).
2. In `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp`, add an `It(TEXT("plans phase burst windup aura and party-wide judgment hits using PresentedAlive"), ...)` test verifying `BossJudgmentWindup` attaches `EnemyBuffAura` (`1.20f`), `BossPhaseShifted` detaches `EnemyBuffAura` and spawns `AscendExplosion` (`1.25f`), and `BossJudgmentUnleashed` detaches `EnemyBuffAura` and spawns `HeavyHit` (`1.10f`) across all living party heroes (even if one dies during synchronous resolution!).
3. In `Source/AscendantGame/Private/Tests/BattleHudViewModelTests.cpp`, add an `It(TEXT("formats RomanNumeral and exposes active boss phase and element on status rows"), ...)` test asserting `RomanNumeral(1/2/3)` → `"I"`/`"II"`/`"III"` and `Row.bIsBoss`/`Row.BossPhaseNumber`/`Row.Element`.

- [ ] **Step 2: Run build to confirm RED failure**

Run: `scripts/build.sh`
Expected: FAIL (`RomanNumeral`, `bIsBoss`, `BossPhaseNumber` undefined).

- [ ] **Step 3: Implement `UBattleBossBannerWidget`, `UBattleHUDWidget`, `ABattleCombatantActor`, `ABattleDirector`, Audio & VFX planners**

1. In `Source/AscendantGame/Public/UI/BattleHudViewModel.h` & `Private/UI/BattleHudViewModel.cpp`:
   - Add `bool bIsBoss = false;`, `int32 BossPhaseNumber = 1;`, `bool bJudgmentCharged = false;` to `FBattleStatusRow`.
   - In `BuildStatusRows`: set `Row.Element = State.GetActiveElement();`, `Row.bIsBoss = State.Setup.IsBoss();`, `Row.BossPhaseNumber = State.BossPhaseIndex + 1;`, `Row.bJudgmentCharged = State.bJudgmentCharged;`.
   - Implement `FBattleHudViewModel::RomanNumeral(int32 InNumber)`: `1 -> "I"`, `2 -> "II"`, `3 -> "III"`, default `FText::AsNumber(InNumber)`.

2. Create `Source/AscendantGame/Public/UI/BattleBossBannerWidget.h` & `Private/UI/BattleBossBannerWidget.cpp`:
   - Pure C++ UMG card (`Width = 560.0f`, `PanelColor` border, `Padding(16, 10)`):
     - Header `UHorizontalBox`: `BossNameText` (`FontSizeHeading`, bold, `PerfectColor`) + `PhaseBadgeText` (`FontSizeBody`, bold, element color).
     - HP bar (`USizeBox` height `14.0f` + `UProgressBar` tinted to active element color) + `HPValueText` (`"2400 / 2400 HP"`).
     - Warning strip `UBorder` (`WarningBorder`, collapsed when `!bInWindupActive`) containing `WarningText` (`Boss_JudgmentWarning`, bold crimson/amber).
   - Implement `RefreshBossBanner(const FText& InBossName, int32 InPhaseNumber, EBattleElement InElement, int32 InHP, int32 InMaxHP, bool bInWindupActive)` and getters `GetBossNameText()`, `GetPhaseBadgeText()`, `GetHPText()`, `IsWarningVisible()`, `GetWarningText()`.

3. In `Source/AscendantGame/Public/UI/BattleHUDWidget.h` & `Private/UI/BattleHUDWidget.cpp`:
   - Construct `BossBannerWidget` anchored top-center `(0.0f, 76.0f)`, `ZOrder = 22`, collapsed by default; expose `UBattleBossBannerWidget* GetBossBannerWidget() const { return BossBannerWidget.Get(); }`.
   - Add event-driven presented boss fields (`PresentedBossIndex`, `PresentedBossPhase`, `PresentedBossElement`, `PresentedBossHP`, `PresentedBossMaxHP`, `bPresentedBossWindup`) + helper `SyncInitialBossPresentation(bool bUseLiveState)` and `RefreshBossBannerPresentation()`:
     - On `BattleStarted`: call `SyncInitialBossPresentation(false)` (initializes from `Setup` at Phase 1 / initial element / full HP / `bWindup = false`).
     - In `HandlePresentEvent`: update `PresentedBossHP` on `DamageDealt`/`Healed`/`CombatantDefeated`; update `PresentedBossPhase`/`PresentedBossElement` and clear `bPresentedBossWindup = false` on `BossPhaseShifted`; set `bPresentedBossWindup = true` on `BossJudgmentWindup`; clear `bPresentedBossWindup = false` on `BossJudgmentUnleashed`.
   - In `SpawnPopupForEvent`:
     - `BossPhaseShifted`: `PopupLayerWidget->AddPopup(BattleText::Format(TEXT("Popup_BossPhaseShift"), { FBattleHudViewModel::RomanNumeral(Event.Amount), FBattleHudViewModel::ElementDisplayName(Event.Element) }), CombatantFocusLocation(Event.Source, 56.0), EBattlePopupStyle::Weak);`
     - `BossJudgmentWindup`: `PopupLayerWidget->AddPopup(BattleText::Get(TEXT("Popup_BossWindup")), CombatantFocusLocation(Event.Source, 56.0), EBattlePopupStyle::Weak);`
     - `BossJudgmentUnleashed`: `PopupLayerWidget->AddPopup(BattleText::Get(TEXT("Popup_BossJudgment")), CombatantFocusLocation(Event.Source, 56.0), EBattlePopupStyle::Weak);`

4. In `Source/AscendantGame/Public/Arena/BattleCombatantActor.h` & `Private/Arena/BattleCombatantActor.cpp`:
   - Add `void SetPhaseTintOverride(const FLinearColor& InBodyTint, const FLinearColor& InWeaponTint);`:
```cpp
void ABattleCombatantActor::SetPhaseTintOverride(const FLinearColor& InBodyTint, const FLinearColor& InWeaponTint)
{
	BaseTint = InBodyTint;
	WeaponTint = InWeaponTint;
	RefreshMaterialParameters();
}
```

5. In `Source/AscendantGame/Private/Battle/BattleDirector.cpp` (`HandleFlowEvent`):
```cpp
	case EBattleEventType::BossPhaseShifted:
		if (SourceActor)
		{
			FLinearColor BodyTint(0.92f, 0.78f, 0.34f, 1.0f);
			FLinearColor WepTint(0.98f, 0.82f, 0.34f, 1.0f);
			if (Event.Element == EBattleElement::Ember)
			{
				BodyTint = FLinearColor(0.96f, 0.36f, 0.14f, 1.0f);
				WepTint = FLinearColor(1.00f, 0.68f, 0.18f, 1.0f);
			}
			else if (Event.Element == EBattleElement::Eclipse)
			{
				BodyTint = FLinearColor(0.48f, 0.20f, 0.78f, 1.0f);
				WepTint = FLinearColor(0.76f, 0.42f, 0.98f, 1.0f);
			}
			SourceActor->SetPhaseTintOverride(BodyTint, WepTint);
			SourceActor->NotifyEnemyBuff();
		}
		if (CameraRig)
		{
			CameraRig->AddShake(ShakeHeavy, 0.32f);
		}
		break;

	case EBattleEventType::BossJudgmentWindup:
		if (SourceActor)
		{
			SourceActor->NotifyEnemyBuff();
			if (CameraRig)
			{
				CameraRig->SetShot(
					EBattleShot::ActorFocus,
					SourceActor->GetFocusLocation(),
					GetOpposingSideCenterLocation(EBattleSide::Enemy));
			}
		}
		break;

	case EBattleEventType::BossJudgmentUnleashed:
		if (CameraRig)
		{
			CameraRig->AddShake(ShakeHeavy, 0.35f);
		}
		break;
```

6. In `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp` & `Private/VFX/BattleVfxCuePlanner.cpp`:
   - Audio: `BossPhaseShifted` → `MakeCue(EBattleSoundCue::AscendTransform, 1.0f, 0.92f)`, `BossJudgmentWindup` → `MakeCue(EBattleSoundCue::CounterWarning, 0.95f, 0.85f)`, `BossJudgmentUnleashed` → `MakeCue(EBattleSoundCue::EnemyHeavyAttack, 1.0f, 0.88f)`.
   - VFX:
     - `BossPhaseShifted`: detach `EnemyBuffAura` on `InEvent.Source` and spawn `AscendExplosion` tinted to `ResolveElementTint(InEvent.Element, InTheme)` (`Scale = 1.25f`) on `InAnchors[InEvent.Source].FocusLocation`.
     - `BossJudgmentWindup`: attach `EnemyBuffAura` tinted to `ResolveElementTint(InEvent.Element, InTheme)` (`Scale = 1.20f`) on `InEvent.Source`.
     - `BossJudgmentUnleashed`: detach `EnemyBuffAura` on `InEvent.Source` and spawn `HeavyHit` tinted to `ResolveElementTint(InEvent.Element, InTheme)` (`Scale = 1.10f`) on every `EBattleSide::Party` combatant whose `PresentedAlive` (falling back to `State.IsAlive()`) is true.

- [ ] **Step 4: Build and run Audio, VFX, and HudViewModel tests**

Run:
```bash
scripts/build.sh && \
scripts/test.sh Ascendant.Game.Audio.Planner && \
scripts/test.sh Ascendant.Game.VFX.Planner && \
scripts/test.sh Ascendant.Game.UI.HudViewModel
```
Expected: `0` warnings; all 3 suites PASS.

- [ ] **Step 5: Commit Task 3**

```bash
git add Source/AscendantGame/Public/UI/BattleHudViewModel.h \
        Source/AscendantGame/Private/UI/BattleHudViewModel.cpp \
        Source/AscendantGame/Public/UI/BattleBossBannerWidget.h \
        Source/AscendantGame/Private/UI/BattleBossBannerWidget.cpp \
        Source/AscendantGame/Public/UI/BattleHUDWidget.h \
        Source/AscendantGame/Private/UI/BattleHUDWidget.cpp \
        Source/AscendantGame/Public/Arena/BattleCombatantActor.h \
        Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp \
        Source/AscendantGame/Private/Battle/BattleDirector.cpp \
        Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp \
        Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp \
        Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp \
        Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp \
        Source/AscendantGame/Private/Tests/BattleHudViewModelTests.cpp
git commit -m "feat(presentation): add top-center Boss Banner, live phase tint override, and boss audio/VFX/popup cues"
```

---

### Task 4: Campaign Clear Triumph UI, Pacified Field Free-Roam, Stationary Apex Guardian Support & `SovereignFinale` World Tests

**Files:**
- Modify: `Source/AscendantGame/Public/UI/BattleResultsWidget.h`
- Modify: `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp`
- Modify: `Source/AscendantGame/Public/UI/BattleCampWidget.h`
- Modify: `Source/AscendantGame/Private/UI/BattleCampWidget.cpp`
- Modify: `Source/AscendantGame/Public/UI/FieldHUDWidget.h`
- Modify: `Source/AscendantGame/Private/UI/FieldHUDWidget.cpp`
- Modify: `Source/AscendantGame/Private/Game/FieldPlayerController.cpp`
- Modify: `Source/AscendantGame/Public/Field/FieldSanctumLayout.h`
- Modify: `Source/AscendantGame/Private/Field/FieldGuardianActor.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleSovereignFinaleWorldTests.cpp`

**Interfaces:**
- Consumes: `UAscendantCampaignSubsystem::IsCampaignCleared()`, `FAscendantSaveSlotSummary::bCampaignCleared` (Task 2), `UBattleBossBannerWidget`, `ABattleCombatantActor::SetPhaseTintOverride` (Task 3).
- Produces:
  - `UBattleResultsWidget::GetTitleText() const`, Campaign Clear Triumph card
  - `UBattleCampWidget::GetTitleText() const`, `★ SANCTUM CLEAR` header & `★ CLEAR` Save Slot badge
  - `UFieldHUDWidget::RefreshThreat(EFieldThreatTier, float, bool bInCampaignCleared = false)`
  - `FFieldGuardianSpec::IdleYawDegrees`, zero-aggro stationary apex guardian behavior in `AFieldGuardianActor`

- [ ] **Step 1: Write the failing `Ascendant.Game.Battle.SovereignFinale` end-to-end world/UI spec**

Create `Source/AscendantGame/Private/Tests/BattleSovereignFinaleWorldTests.cpp` (`BEGIN_DEFINE_SPEC(FBattleSovereignFinaleWorldSpec, "Ascendant.Game.Battle.SovereignFinale", ASCENDANT_GAME_TEST_FLAGS)`, with RAII `FScopedSovereignUserSettingsIsolation` and `FScopedSovereignSaveCleanup`, zero dots in `Describe`/`It` leaf names, bounded loops):

- Test 1 (`It(TEXT("hides BossBanner in non-boss battles and drives 3-phase Sovereign banner tint windup popups and Campaign Clear"), ...)`):
  - Spawns a non-boss battle first -> asserts `BossBannerWidget->GetVisibility() == ESlateVisibility::Collapsed`.
  - Spawns a 3-phase Sanctum Sovereign campaign encounter (`Astral -> Ember -> Eclipse` with `AstralCrown` first-clear drop) with `ABattlePlayerController` bound before `Director->StartBattle()`:
    - Asserts `BossBannerWidget` is visible with `"Sanctum Sovereign"` and `"PHASE I • Astral"` (or uppercase check).
    - Attacks to cross `65% HP` -> verifies `BossBannerWidget` updates to Phase II `Ember`, `ABattleCombatantActor::GetBaseTint()` updates to Ember crimson-gold `(0.96, 0.36, 0.14)`, and `PopupLayerWidget` receives `"PHASE II — Ember!"`.
    - Defends through Sovereign's Windup turn -> verifies `BossBannerWidget->IsWarningVisible() == true` and `"GATHERING RADIANCE!"` popup.
    - Defends through Sovereign's Unleash turn -> verifies `BossBannerWidget->IsWarningVisible() == false`, `"SOVEREIGN JUDGMENT!"` popup, and party AoE damage hits living heroes.
    - Pushes past `30% HP` into Phase III (`Eclipse` royal-violet tint `(0.48, 0.20, 0.78)`) and defeats Sovereign -> verifies `UBattleResultsWidget::GetTitleText()` == `"SANCTUM RECLAIMED"`, `GetDetailsText()` contains `"Campaign Clear"` and `"Acquired Astral Crown!"`, and `Sub->IsCampaignCleared() == true`.
    - Opens Camp -> verifies `CampWidget->GetTitleText()` contains `"★ SANCTUM CLEAR"`, saves to slot 0 -> verifies `SaveLoad` row badge contains `"★ CLEAR"`, and launches a Sovereign Rematch from Camp `Encounters` cleanly!
- Test 2 (`It(TEXT("keeps stationary apex Sovereign guardian non-aggro and pacifies field Threat after Campaign Clear"), ...)`):
  - Spawns a stationary `AFieldGuardianActor` (`PatrolStart == PatrolEnd == (13150, 0, 480)`, `PatrolSpeed = 0`, `SightRadius = 0`, `EngageRadius = 0`, `IdleYawDegrees = 180`) -> asserts yaw `~= 180.0`, `UpdateAlertAndPatrol` at `Dist == 0` never sets `OutTriggeredEngage = true`, and `CanInteract()` is `true`.
  - Marks campaign cleared -> walks `AFieldHeroCharacter` `3000 cm` in `OuterSteps` (`AFieldPlayerController::AdvanceFieldSimulationForTesting`) -> asserts `ThreatModel.GetThreatMeter() == 0.0f`, no roaming battle triggers, and `UFieldHUDWidget::GetThreatTierText()` == `"Sanctum Reclaimed ★"`.

- [ ] **Step 2: Run build to confirm RED failure**

Run: `scripts/build.sh`
Expected: FAIL (`GetTitleText`, `IdleYawDegrees`, 3-arg `RefreshThreat` undefined).

- [ ] **Step 3: Implement Campaign Clear UI, pacified field Threat, and stationary apex guardian guards**

1. In `Source/AscendantGame/Public/UI/BattleResultsWidget.h` & `Private/UI/BattleResultsWidget.cpp`:
   - Add `FText GetTitleText() const;` (`return TitleLabel ? TitleLabel->GetText() : FText::GetEmpty();`).
   - In `ShowCampaignVictory`:
```cpp
	if (TitleLabel)
	{
		TitleLabel->SetText(BattleText::Get(
			InSummary.bCampaignCleared ? TEXT("Victory_CampaignClearTitle") : TEXT("Victory_Title")));
		TitleLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	}
```
     And right before building `HeroDeltas` lines:
```cpp
	if (InSummary.bCampaignCleared)
	{
		Lines.Add(BattleText::Get(TEXT("Victory_CampaignClearSubtitle")).ToString());
	}
```

2. In `Source/AscendantGame/Public/UI/BattleCampWidget.h` & `Private/UI/BattleCampWidget.cpp`:
   - Add `FText GetTitleText() const;` (`return TitleLabel ? TitleLabel->GetText() : FText::GetEmpty();`).
   - In `ShowCamp`:
```cpp
	if (TitleLabel)
	{
		const FText BaseTitle = BattleText::Get(TEXT("Camp_Title"));
		if (Subsystem.IsCampaignCleared())
		{
			TitleLabel->SetText(FText::FromString(FString::Printf(
				TEXT("%s  —  %s"),
				*BaseTitle.ToString(),
				*BattleText::Get(TEXT("Camp_CampaignClearBadge")).ToString())));
		}
		else
		{
			TitleLabel->SetText(BaseTitle);
		}
	}
```
   - On `EBattleCampTab::SaveLoad`: when `Summary.bOccupied && Summary.bCampaignCleared`, append `"  " + BattleText::Get(TEXT("Camp_SlotClearedTag")).ToString()` to `SlotRow.Badge`.

3. In `Source/AscendantGame/Public/UI/FieldHUDWidget.h` & `Private/UI/FieldHUDWidget.cpp`:
   - Update `void RefreshThreat(EFieldThreatTier InTier, float InNormalizedThreat, bool bInCampaignCleared = false);`:
     - When `bInCampaignCleared`: set `CurrentThreatPercent = 0.0f`, `ThreatMarkerWidget->SetMarker(EBattleMarkerShape::Diamond, BattleUIStyle::PerfectColor(), 14.0f)`, `ThreatTierText->SetText(BattleText::Get(TEXT("Field_Threat_Pacified")))` in `BattleUIStyle::PerfectColor()`, and `ThreatProgressBar->SetPercent(0.0f)`.

4. In `Source/AscendantGame/Private/Game/FieldPlayerController.cpp`:
   - Add helper `const bool bPacified = (Sub != nullptr && Sub->IsCampaignCleared());` inside `SyncFieldHudAndHeroState`, `StepFieldWorld`, `HandleShrineInteract`, and `ExecuteCampAction` (`RestAtCamp`/`LoadSlot`/`StartNewCampaign`):
     - Whenever `bPacified`: pass `bHostile = false`, `TriggerDistance = 0.0f` to `ThreatModel.SetZone(ZoneIdx, false, 0.0f)`, keep `ThreatModel.Reset(0.0f, 0.0f)`, and call `HUDWidget->RefreshThreat(EFieldThreatTier::Safe, 0.0f, true)`.

5. In `Source/AscendantGame/Public/Field/FieldSanctumLayout.h` & `Private/Field/FieldGuardianActor.cpp`:
   - Add `float IdleYawDegrees = 90.0f;` to `FFieldGuardianSpec`.
   - In `AFieldGuardianActor::InitializeGuardian`: when `PatrolDir2D.IsNearlyZero()`, call `SetActorRotation(FRotator(0.0, Spec.IdleYawDegrees, 0.0));`.
   - In `AFieldGuardianActor::UpdateAlertAndPatrol`: guard `Spec.EngageRadius > 0.0f && DistToHero2D <= static_cast<double>(Spec.EngageRadius)` AND `Spec.SightRadius > 0.0f && DistToHero2D <= static_cast<double>(Spec.SightRadius)`, and when `Spec.PatrolSpeed <= 0.0f || Spec.PatrolStart.Equals(Spec.PatrolEnd, 1.0)`, hold `FRotator(0.0, Spec.IdleYawDegrees, 0.0)` without patrolling.

- [ ] **Step 4: Build and run SovereignFinale, Camp, and Field tests**

Run:
```bash
scripts/build.sh && \
scripts/test.sh Ascendant.Game.Battle.SovereignFinale && \
scripts/test.sh Ascendant.Game.Battle.Camp && \
scripts/test.sh Ascendant.Game.Field
```
Expected: `0` warnings; all 3 suites PASS.

- [ ] **Step 5: Commit Task 4**

```bash
git add Source/AscendantGame/Public/UI/BattleResultsWidget.h \
        Source/AscendantGame/Private/UI/BattleResultsWidget.cpp \
        Source/AscendantGame/Public/UI/BattleCampWidget.h \
        Source/AscendantGame/Private/UI/BattleCampWidget.cpp \
        Source/AscendantGame/Public/UI/FieldHUDWidget.h \
        Source/AscendantGame/Private/UI/FieldHUDWidget.cpp \
        Source/AscendantGame/Private/Game/FieldPlayerController.cpp \
        Source/AscendantGame/Public/Field/FieldSanctumLayout.h \
        Source/AscendantGame/Private/Field/FieldGuardianActor.cpp \
        Source/AscendantGame/Private/Tests/BattleSovereignFinaleWorldTests.cpp
git commit -m "feat(ui): add Campaign Clear Triumph UI, pacified post-clear field exploration, stationary apex guardian, and world tests"
```

---

### Task 5: Seed `DA_Enemy_SanctumSovereign`, `DA_Encounter_SanctumSovereign` & `DA_Gear_AstralCrown`, Inner Dais Field Apex Guardian, Content/Field Tests & Docs

**Files:**
- Modify: `Content/Python/seed_battle_content.py`
- Modify: `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/FieldThreatAndLayoutTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp`
- Modify: `README.md`
- Modify: `docs/playtest/battle-prototype-checklist.md`
- Create/Modify (Seeded LFS Assets):
  - `Content/Battle/Enemies/DA_Enemy_SanctumSovereign.uasset`
  - `Content/Battle/Encounters/DA_Encounter_SanctumSovereign.uasset`
  - `Content/Battle/Gear/DA_Gear_AstralCrown.uasset`
  - `Content/Battle/Campaign/DA_Campaign_Sanctum.uasset`

**Interfaces:**
- Consumes: `UEnemyDefinition::ClearBossPhases`/`AddBossPhase`/`SetBossJudgment` (Task 2), `FFieldGuardianSpec::IdleYawDegrees` (Task 4).
- Produces: 3 new persisted Git LFS `.uasset` files + updated `DA_Campaign_Sanctum.uasset`, 4th Inner Dais apex guardian `Guardian_SanctumSovereign`, full content & field validation tests, and Slice 5B documentation.

- [ ] **Step 1: Update `BattleContentTests.cpp`, `FieldThreatAndLayoutTests.cpp`, `FieldActorsTests.cpp`, and `FieldWorldAndTransitionTests.cpp` (RED)**

1. `BattleContentTests.cpp`:
   - Update `Campaign->Encounters.Num()` from `3` to `4` (lines 504 & 910) and `GearCatalog.Num()` from `13` to `14` (lines 860 & 937).
   - Add `DA_Gear_AstralCrown` to the expected gear table (`+50 HP, +6 ATK, +6 DEF, +2 SPD, +20 MP`, `+0.25` Spirit Surge, `+0.25` Spell Focus) and assert Encounter 3 (`SanctumSovereign`) has `1` first-clear drop `AstralCrown`.
   - Add a dedicated `It(TEXT("loads DA_Enemy_SanctumSovereign 3 phases DA_Encounter_SanctumSovereign and validates geared Lv 5 to Lv 10 finale"), ...)` test checking `DA_Enemy_SanctumSovereign` stats (`2400/74/26/13`, `900 XP`), `BossPhases.Num() == 3` (`1.00 Astral`, `0.65 Ember`, `0.30 Eclipse`), `JudgmentDamageMultiplier == 1.45f`, `JudgmentCooldownTurns == 2`, `IsDataValid`, and `FBattleSetupBuilder::BuildForCampaign` cleanly validating Encounter 3 with `AstralCrown` equipped.
2. `FieldThreatAndLayoutTests.cpp`: update `Placement.Guardians.Num()` from `3` to `4` and assert `Placement.Guardians[3]` is `Guardian_SanctumSovereign` at `(13150, 0, 480)` with `SightRadius == 0`, `EngageRadius == 0`, `PatrolSpeed == 0`, `IdleYawDegrees == 180`, and `FindGuardianIdForEncounterId("SanctumSovereign") == "Guardian_SanctumSovereign"`.
3. `FieldActorsTests.cpp`: update `Placement.Guardians.Num()` from `3` to `4`, add `TEXT("Sanctum Sovereign")` to `ExpectedGuardianNames[4]`, and verify `Guardian_SanctumSovereign` resolves its `Humanoid` skeletal rig and never triggers proximity aggro.
4. `FieldWorldAndTransitionTests.cpp`: update `FieldGM->GetGuardians().Num() == 4`.

- [ ] **Step 2: Run build & `Ascendant.Game.Content` to confirm RED failure (assets not seeded yet)**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Content`
Expected: FAIL because `DA_Enemy_SanctumSovereign`, `DA_Encounter_SanctumSovereign`, and `DA_Gear_AstralCrown` are not yet seeded.

- [ ] **Step 3: Add `Guardian_SanctumSovereign` in `FieldSanctumLayout.cpp` and seed Sovereign finale assets in `seed_battle_content.py`**

1. In `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp`:
   - Append the 4th guardian entry to `Out.Guardians`:
```cpp
		{
			TEXT("Guardian_SanctumSovereign"),
			TEXT("SanctumSovereign"),
			3,
			TEXT("/Game/Battle/Enemies/DA_Enemy_SanctumSovereign.DA_Enemy_SanctumSovereign"),
			FVector(13150.0, 0.0, 480.0),
			FVector(13150.0, 0.0, 480.0),
			0.0f,
			0.0f,
			0.0f,
			180.0f
		}
```
   - In `FindGuardianIdForEncounterId`:
```cpp
	if (InEncounterId == TEXT("SanctumSovereign"))
	{
		return TEXT("Guardian_SanctumSovereign");
	}
```

2. In `Content/Python/seed_battle_content.py`:
   - Seed `sanctum_sovereign`:
```python
    sanctum_sovereign = seed_enemy(
        "DA_Enemy_SanctumSovereign",
        "SanctumSovereign",
        "Sanctum Sovereign",
        (2400, 74, 26, 13),
        (0.45, 0.35, 0.20, 0.25),
        900,
        make_visual(unreal.GreyboxShape.HUMANOID, (0.92, 0.78, 0.34), 1.28),
        unreal.BattleElementType.ASTRAL,
        unreal.BattleStatusType.SUNDER,
    )
    sanctum_sovereign.set_visual_anim_set(anim_sets["Humanoid"])
    sanctum_sovereign.set_visual_weapon(
        weapons["SM_Weapon_Broadblade"],
        weapon_socket,
        weapon_transform,
        unreal.LinearColor(r=0.98, g=0.82, b=0.34, a=1.0),
    )
    sanctum_sovereign.clear_boss_phases()
    sanctum_sovereign.add_boss_phase(1.00, unreal.BattleElementType.ASTRAL,  0.45, 0.35, 0.20, 0.00, 0.25, unreal.BattleStatusType.SUNDER, 0,  0)
    sanctum_sovereign.add_boss_phase(0.65, unreal.BattleElementType.EMBER,   0.25, 0.35, 0.10, 0.30, 0.35, unreal.BattleStatusType.BURN,   6,  2)
    sanctum_sovereign.add_boss_phase(0.30, unreal.BattleElementType.ECLIPSE, 0.15, 0.35, 0.10, 0.40, 0.45, unreal.BattleStatusType.SUNDER, 12, 4)
    sanctum_sovereign.set_boss_judgment(1.45, 2)
    save_asset_checked(sanctum_sovereign, "/Game/Battle/Enemies/DA_Enemy_SanctumSovereign")
```
   - Seed `encounter_sovereign` (`/Game/Battle/Encounters/DA_Encounter_SanctumSovereign`) with `[rhen, iselle, brannoc]` vs `[sanctum_sovereign]`.
   - Seed `astral_crown` (`/Game/Battle/Gear/DA_Gear_AstralCrown`):
```python
    astral_crown = seed_gear(
        "DA_Gear_AstralCrown", "AstralCrown", "Astral Crown",
        "Sovereign diadem woven from astral light, elevating every strike and spell.",
        unreal.BattleGearSlotType.RELIC, "", (50, 6, 6, 2, 20),
        spirit_gain_bonus=0.25, spell_power_bonus=0.25,
    )
```
   - Add `astral_crown` to `campaign.add_gear(...)` (`14` gear pieces total), register Encounter 3:
```python
    campaign.add_encounter_entry(
        unreal.Name("SanctumSovereign"),
        unreal.Text("Sanctum Sovereign"),
        5,
        encounter_sovereign,
        [starwell_elixir, dawnspark_balm, moondew_phial],
        [2, 1, 1],
    )
    campaign.set_encounter_first_clear_gear(3, [astral_crown])
```

- [ ] **Step 4: Run headless seeding twice, revert untouched binary churn, and update docs**

1. Run `scripts/seed-content.sh && scripts/seed-content.sh` (`SEED OK` on both runs).
2. Revert timestamp-only churn on untouched binary assets (`git checkout --` on unchanged `.uasset`/`.umap` files while keeping ONLY `DA_Enemy_SanctumSovereign.uasset`, `DA_Encounter_SanctumSovereign.uasset`, `DA_Gear_AstralCrown.uasset`, and `DA_Campaign_Sanctum.uasset`).
3. Update `README.md` with Slice 5B Multi-Phase Sanctum Sovereign Boss Finale & Campaign Clear, and add Section 18 (`## 18. Multi-Phase Sanctum Sovereign Boss Finale & Campaign Clear (Slice 5B)`) to `docs/playtest/battle-prototype-checklist.md`.

- [ ] **Step 5: Run full verification suite**

Run:
```bash
scripts/build.sh && \
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s Content/Python -p "test_*.py" -v && \
scripts/test.sh Ascendant.BattleCore && \
scripts/test.sh Ascendant.Game.Content && \
scripts/test.sh Ascendant.Game.Text && \
scripts/test.sh Ascendant.Game.Campaign && \
scripts/test.sh Ascendant.Game.Audio.Planner && \
scripts/test.sh Ascendant.Game.VFX.Planner && \
scripts/test.sh Ascendant.Game.UI.HudViewModel && \
scripts/test.sh Ascendant.Game.UI.CampModel && \
scripts/test.sh Ascendant.Game.Battle.Camp && \
scripts/test.sh Ascendant.Game.Battle.GearAndArmory && \
scripts/test.sh Ascendant.Game.Battle.SovereignFinale && \
scripts/test.sh Ascendant.Game.Field && \
scripts/test.sh ArenaE2E && \
git lfs ls-files | wc -l
```
Expected: Every build, Python test (5/5), Automation Spec suite, and `ArenaE2E` PASSES with `0` warnings; `169` Git LFS files tracked.

- [ ] **Step 6: Commit Task 5**

```bash
git add Content/Python/seed_battle_content.py \
        Content/Battle/Enemies/DA_Enemy_SanctumSovereign.uasset \
        Content/Battle/Encounters/DA_Encounter_SanctumSovereign.uasset \
        Content/Battle/Gear/DA_Gear_AstralCrown.uasset \
        Content/Battle/Campaign/DA_Campaign_Sanctum.uasset \
        Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp \
        Source/AscendantGame/Private/Tests/BattleContentTests.cpp \
        Source/AscendantGame/Private/Tests/FieldThreatAndLayoutTests.cpp \
        Source/AscendantGame/Private/Tests/FieldActorsTests.cpp \
        Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp \
        README.md \
        docs/playtest/battle-prototype-checklist.md
git commit -m "feat(content): seed Sanctum Sovereign boss finale, Astral Crown, Inner Dais apex guardian, and docs"
```
