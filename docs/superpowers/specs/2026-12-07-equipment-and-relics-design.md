# Ascendant — Sub-Project 5 (Slice 5A) Design Spec: Equipment, Relics & Armory

**Date:** 2026-12-07  
**Milestone:** Sub-Project 5 — Slice 5A (followed by Slice 5B: Multi-Phase Sanctum Sovereign Boss Finale & Campaign Clear)  
**Branch:** `feat/equipment-and-relics` (branched from `main` at `c1d19ee`)  
**Target Engine:** Unreal Engine 5.8.4 (C++20, Zero Blueprint Graphs, Zero New Plugins)

---

## 1. Purpose & Goals

Deepen **Ascendant**'s tactical RPG progression by adding hero equipment loadouts, a dedicated party **Armory**, four deterministic combat passives that directly counter Sub-Project 4's elemental and status threats, live 3D weapon tinting, and full save persistence — preparing the party directly for Slice 5B's multi-phase Sanctum Sovereign finale:

1. **3 Equipment Slots per Hero + Dedicated Armory:** Each hero equips a hero-restricted **Weapon**, a shared **Armor**, and an optional shared **Relic**, stored in a separate **Armory** (`Owned - Equipped` stock accounting) so gear never consumes any of the `32` consumable Pouch slots.
2. **Flat Stat Bonuses + 4 Deterministic `BattleCore` Passives:**
   - Flat bonuses (`+MaxHP`, `+MaxMP`, `+Attack`, `+Defense`, `+Speed`) layer cleanly over level-scaled hero stats.
   - **Elemental Ward** (`-35%` incoming damage from warded elements, composable across Armor & Relic via bitmask).
   - **Status Immunity** (blocks `Burn` / `Sunder`, emitting `EBattleEventType::StatusResisted` with `"BURN IMMUNE!"` / `"SUNDER IMMUNE!"` combat feedback).
   - **Spirit Surge** (`+%` Chain Strike beat Spirit gain to accelerate reaching `100 SP` Ascension).
   - **Spell Focus** (`+%` Ascended Spell damage & heal scaling).
3. **13-Piece Original Sanctum Gear Roster & Natural Discovery:** Starter Weapons & Armors grant `+0` baseline bonuses (preserving Lv 1 starting stats for existing tests), `1× Vanguard Crest` begins ready in the Armory, and 8 upgraded Weapons/Armors/Relics are earned from Sanctum Encounter first clears and Field Reliquaries (`Reliquary_Colonnade`, `Reliquary_Overlook`).
4. **Live 3D Weapon Tinting & SaveGame v4 (+ v1/v2/v3 → v4 Migration):** Upgraded weapons tint the 3D `weapon_r` mesh in both battle and 3D field exploration (`L_SanctumApproach`), while `UAscendantSaveGame` v4 persists loadouts & Armory and retroactively grants earned gear when migrating legacy v1, v2, or v3 saves.
5. **5-Tab Camp `Armory` UI:** Adds an **Armory** tab (`Party & Chains | Armory | Pouch & Rest | Encounters | Save & Load`) with 9 hero-slot rows and a live stat/passive delta preview before confirming swaps.

---

## 2. Hard Constraints & IP Discipline

- **100% Original IP:** Zero names, weapons, armor, relics, passives, or copy from *The Legend of Dragoon* or any existing game. Approved gear names: `Iron Broadblade`, `Sunforged Broadblade`, `Zephyr Foil`, `Aethergrace Lance`, `Quarry Maul`, `Monolith Warhammer`, `Wayfarer Brigandine`, `Stoneward Hauberk`, `Astral Aegis Plate`, `Vanguard Crest`, `Cinderward Talisman`, `Ironwill Anklet`, `Starweaver Charm`.
- **`BattleCore` Purity:** `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` dependencies. All new fields on `FCombatantSetup` (`Passives`) and `FBattleProgression` (`InGearCatalog = {}`) default cleanly so all `129` existing `BattleCore` tests compile and pass unchanged.
- **Zero Blueprint Graphs & Zero New Plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` unchanged.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots, zero `-Wshadow`, zero `UE_DEPRECATED`).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, and always delete test `.sav` files via RAII teardown.
- **Localization Parity:** 100% bidirectional 1:1 parity between `BattleText::AllKeys()` (`BattleText.cpp`) and `Content/Localization/StringTables/BattleUI.csv` (`Ascendant.Game.Text`).
- **Repository & LFS Hygiene:** Keep `Intermediate/` and `Saved/` untracked; all `.uasset`/`.umap` files tracked under Git LFS; preserve all Slice 3B `CTF_UseComplexAsSimple` collision flags on all 5 meshes and per-map `WorldSettings->DefaultGameMode` overrides during seeding, reverting timestamp-only churn on untouched binary assets.

---

## 3. Section 1 — Pure-C++ `BattleCore` Gear, Armory & 4 Combat Passives

### 3.1 Gear & Passive Types (`Source/BattleCore/Public/BattleGear.h`, `Private/BattleGear.cpp`)

```cpp
enum class EBattleGearSlot : uint8
{
	Weapon,
	Armor,
	Relic
};

struct FGearStatBonus
{
	int32 MaxHP = 0;
	int32 Attack = 0;
	int32 Defense = 0;
	int32 Speed = 0;
	int32 MaxMP = 0;
};

struct FBattleGearSpec
{
	FName Id;
	EBattleGearSlot Slot = EBattleGearSlot::Weapon;
	FName RestrictedHeroId = NAME_None; // NAME_None = shared; hero ID for signature weapons
	FGearStatBonus StatBonus;
	EBattleElement WardElement = EBattleElement::None;
	EBattleStatus ImmuneStatus = EBattleStatus::None;
	float SpiritGainBonus = 0.0f; // e.g. 0.25f = +25% Chain Strike Spirit gain
	float SpellPowerBonus = 0.0f; // e.g. 0.20f = +20% Ascended Spell damage & heal
};

struct FHeroGearLoadout
{
	FName WeaponId;
	FName ArmorId;
	FName RelicId;

	FName GetSlot(EBattleGearSlot InSlot) const;
	void SetSlot(EBattleGearSlot InSlot, FName InGearId);
};

struct FBattleArmorySlot
{
	FName GearId;
	int32 Quantity = 0;
};

struct BATTLECORE_API FCombatantPassives
{
	uint8 WardElementMask = 0;
	uint8 ImmuneStatusMask = 0;
	float SpiritGainMultiplier = 1.0f;
	float SpellPowerMultiplier = 1.0f;

	bool HasElementWard(EBattleElement InElement) const;
	void AddElementWard(EBattleElement InElement);
	bool IsImmuneToStatus(EBattleStatus InStatus) const;
	void AddStatusImmunity(EBattleStatus InStatus);
};
```

- **Composable Passives:** `WardElementMask` sets bit `(1u << static_cast<uint8>(InElement))` for `InElement != EBattleElement::None`; `ImmuneStatusMask` sets bit `(1u << static_cast<uint8>(InStatus))` for `InStatus != EBattleStatus::None`. Wearing an Armor with `Stone` Ward alongside a Relic with `Ember` Ward + `Burn` Immunity grants both wards and immunity cleanly without overwriting.
- **Rule Constant (`BattleTypes.h`):** `BattleRules::ElementWardDamageMultiplier = 0.65f` (`-35%` incoming elemental damage).
- **Setup & Validation (`BattleTypes.h`, `BattleSetupValidator.cpp`):**
  - `FCombatantSetup` adds `FCombatantPassives Passives;` (defaults: masks `0`, multipliers `1.0f`).
  - `FBattleSetupValidator::Validate` verifies `FMath::IsFinite(Passives.SpiritGainMultiplier) && Passives.SpiritGainMultiplier >= 1.0f` and `FMath::IsFinite(Passives.SpellPowerMultiplier) && Passives.SpellPowerMultiplier >= 1.0f`.

### 3.2 Combat Integration (`BattleEvents.h`, `BattleSimulation.cpp`)

- **New Event (`BattleEvents.h`):**
  - `EBattleEventType::StatusResisted` (`Source = applier, Target = immune target, Amount = 0, Index = static_cast<int32>(EBattleStatus)`).
- **4 Deterministic Passive Hooks (`BattleSimulation.cpp`):**
  1. **Elemental Ward (`ApplyDamage`):** When `Element != EBattleElement::None && Victim.Setup.Passives.HasElementWard(Element)`, multiplies incoming damage by `BattleRules::ElementWardDamageMultiplier` (`0.65f`), clamped `>= 1`, stacking cleanly with `bDefending` (`0.50f`) and `Barrier` (`0.65f`).
  2. **Status Immunity (`ApplyStatus`):** Before applying/refreshing `InStatus` on a living `Target`, if `Target.Setup.Passives.IsImmuneToStatus(InStatus)`, does NOT apply the status and instead emits `EBattleEventType::StatusResisted(SourceIndex, TargetIndex, 0)` with `.Index = static_cast<int32>(InStatus)`.
  3. **Spirit Surge (`ProcessChainJudgements`):** Computes `const int32 BaseSpirit = FBattleMastery::SpiritForBeat(Beat.SpiritGain, Judgement.Result, Level);` and when `BaseSpirit > 0`, scales via `FMath::Max(1, FMath::RoundToInt(static_cast<float>(BaseSpirit) * Attacker.Setup.Passives.SpiritGainMultiplier))`.
  4. **Spell Focus (`CastSpell`):** Scales offensive spell `DamageMultiplier` by `Hero.Setup.Passives.SpellPowerMultiplier` and scales healing `HealAmount` by `FMath::Max(1, FMath::RoundToInt(static_cast<float>(Spell.HealAmount) * Hero.Setup.Passives.SpellPowerMultiplier))` when `Spell.HealAmount > 0`.

### 3.3 `FBattleProgression` Armory, Loadouts & Stat Aggregation (`BattleProgression.h/.cpp`)

- **Struct Extensions:**
  - `FHeroCampaignSpec` adds `FHeroGearLoadout StarterGear;`.
  - `FHeroProgressState` adds `FHeroGearLoadout EquippedGear;`.
  - `FCampaignState` adds `TArray<FBattleArmorySlot> Armory;`.
  - `FEncounterCampaignSpec` adds `TArray<FName> FirstClearGearDrops;`.
  - `FVictorySummary` adds `TArray<FName> GrantedGearIds;`.
- **Stat & Passive Aggregation:**
  - `ComputeEffectiveStats(const FCombatantStats& InBaseStats, int32 InLevel, const FHeroGearLoadout& InLoadout, const TArray<FBattleGearSpec>& InGearCatalog)`: starts from `ComputeScaledStats(InBaseStats, InLevel)`, adds `StatBonus` from all 3 equipped slots (`Weapon`, `Armor`, `Relic`), and clamps `MaxHP >= 1`, `Speed >= 1`, `Attack >= 0`, `Defense >= 0`, `MaxMP >= 0`.
  - `ComputeEffectivePassives(const FHeroGearLoadout& InLoadout, const TArray<FBattleGearSpec>& InGearCatalog)`: aggregates `WardElement` and `ImmuneStatus` into bitmasks, sums `SpiritGainBonus` onto `1.0f` and `SpellPowerBonus` onto `1.0f` (each clamped `>= 1.0f`).
- **Armory Stock Accounting (`Owned - Equipped`):**
  - `AddGearToArmory(TArray<FBattleArmorySlot>& InOutArmory, FName InGearId, int32 InQuantity = 1)` (unbounded; separate from `MaxPouchItems = 32`).
  - `GetOwnedGearCount(const TArray<FBattleArmorySlot>& InArmory, FName InGearId)`.
  - `GetEquippedGearCount(const FCampaignState& InState, FName InGearId, int32 ExcludeHeroIndex = INDEX_NONE)`.
  - `GetAvailableGearCount(const FCampaignState& InState, FName InGearId, int32 ForHeroIndex = INDEX_NONE)`: `Max(0, Owned - EquippedByOthers)`.
  - `CanEquipGear(const FCampaignState& InState, const TArray<FHeroCampaignSpec>& InSpecs, const TArray<FBattleGearSpec>& InGearCatalog, int32 InHeroIndex, EBattleGearSlot InSlot, FName InGearId)`:
    - Rejects out-of-range `InHeroIndex`.
    - When `InGearId.IsNone()`: allowed ONLY when `InSlot == EBattleGearSlot::Relic` (unequip).
    - When non-`None`: requires `Spec` in `InGearCatalog` with `Spec->Slot == InSlot`, `(Spec->RestrictedHeroId.IsNone() || Spec->RestrictedHeroId == HeroSpec.HeroId)`, and `GetAvailableGearCount(InState, InGearId, InHeroIndex) > 0`.
  - `EquipGear(...)`: validates `CanEquipGear`, captures old effective `MaxHP`/`MaxMP`, updates `HeroState.EquippedGear.SetSlot(InSlot, InGearId)`, computes new effective `MaxHP`/`MaxMP`, preserves full HP/MP if hero was at previous max (`WasFullHP -> NewMaxHP`, `WasFullMP -> NewMaxMP`), and clamps `CurrentHP` to `[1, NewMaxHP]` and `CurrentMP` to `[0, NewMaxMP]`.
- **Backward-Compatible Progression Overloads:**
  - `MakeInitialState`, `ApplyBattleVictory`, `CanUseCampItem`, `UseCampItem`, `RestAtCamp`, and `SanitizeLoadedState` accept an optional `const TArray<FBattleGearSpec>& InGearCatalog = {}` (plus `InStartingArmory = {}` on `MakeInitialState` and `InFirstClearGearDrops = {}` on `ApplyBattleVictory`).
  - When `InGearCatalog` is empty, `ComputeEffectiveStats` returns `ComputeScaledStats` identically, guaranteeing all `129` existing `BattleCore` tests compile and pass untouched.
  - On `MakeInitialState`: copies `InStartingArmory`, ensures every hero's `StarterGear` pieces exist in `Armory` with sufficient stock, equips `StarterGear`, and initializes `CurrentHP`/`CurrentMP` to effective Lv 1 maxes.
  - On `ApplyBattleVictory`: when `OutSummary.bFirstClearOfEncounter` is true, adds each valid `GearId` in `InFirstClearGearDrops` to `InOutState.Armory` and appends it to `OutSummary.GrantedGearIds`.
  - On `SanitizeLoadedState`: validates `Armory` entries against `InGearCatalog` (discarding unknown or `<= 0` entries), ensures each hero's `StarterGear` has stock, validates each equipped slot (`Weapon`/`Armor` fall back to `StarterGear` if invalid or over-allocated; `Relic` falls back to `NAME_None`), and clamps `CurrentHP`/`CurrentMP` against gear-effective maxes.

---

## 4. Section 2 — `AscendantGame` DataAssets, 13-Piece Sanctum Roster, 3D Weapon Tinting & SaveGame v4

### 4.1 DataAssets (`BattleCampaignDefinitions.h/.cpp`, `BattleSetupBuilder.cpp`)

- `UENUM(BlueprintType) enum class EBattleGearSlotType : uint8 { Weapon, Armor, Relic };`
- `UCLASS(BlueprintType) class ASCENDANTGAME_API UBattleGearDefinition : public UPrimaryDataAsset`:
  - `GearId`, `DisplayName`, `Description`, `Slot` (`EBattleGearSlotType`), `RestrictedHeroId`
  - `BonusMaxHP`, `BonusAttack`, `BonusDefense`, `BonusSpeed`, `BonusMaxMP`
  - `WardElement` (`EBattleElementType`), `ImmuneStatus` (`EBattleStatusType`), `SpiritGainBonus`, `SpellPowerBonus`
  - `bOverrideWeaponTint = false`, `WeaponTint = FLinearColor(0.95f, 0.78f, 0.28f, 1.0f)`
  - `EffectiveId()`, `ToCore()`, `#if WITH_EDITOR IsDataValid` (checks non-empty `DisplayName`, finite non-negative passive bonuses, non-negative `BonusMaxHP`/`BonusMaxMP`).
- `FCampaignGearStackDef { TObjectPtr<UBattleGearDefinition> Gear; int32 Quantity = 1; }`.
- `FHeroCampaignEntry` adds `TObjectPtr<UBattleGearDefinition> StarterWeapon;`, `TObjectPtr<UBattleGearDefinition> StarterArmor;`, `TObjectPtr<UBattleGearDefinition> StarterRelic;`.
- `FCampaignEncounterEntry` adds `TArray<TObjectPtr<UBattleGearDefinition>> FirstClearGearDrops;`.
- `UCampaignDefinition` adds:
  - `TArray<TObjectPtr<UBattleGearDefinition>> GearCatalog;`
  - `TArray<FCampaignGearStackDef> StartingArmory;`
  - `UFUNCTION(BlueprintCallable)` helpers: `AddGear`, `AddStartingGear`, `SetHeroStarterGear`, `SetEncounterFirstClearGear`.
  - `const UBattleGearDefinition* FindGearDefinition(FName InGearId) const;`
  - Extended `BuildCoreSpecs(..., TArray<FBattleGearSpec>& OutGearCatalog, TArray<FBattleArmorySlot>& OutStartingArmory) const` (keeping the 4-argument overload forwarding cleanly so zero existing callers break).
- `FBattleSetupBuilder::BuildForCampaign`: calls `FBattleProgression::ComputeEffectiveStats` and `ComputeEffectivePassives` using the campaign's `GearCatalog` and each hero's `EquippedGear`, populating `Combatant.Stats`, `Combatant.Passives`, and clamping `InitialHP`/`InitialMP` to effective maxes.

### 4.2 13-Piece Original Seeded Gear Roster (`Content/Python/seed_battle_content.py`)

All 13 assets seeded under `/Game/Battle/Gear/DA_Gear_*`. Starter Weapons & Armors carry `+0` bonuses so Lv 1 starting stats remain identical to prior slices (`Rhen 420 HP / 60 MP`, `Iselle 330 HP / 80 MP`, `Brannoc 520 HP / 55 MP`), while `1× Vanguard Crest` begins in `StartingArmory` ready to equip immediately:

| Asset (`GearId`) | Display Name | Slot & Hero | Flat Bonuses | Passives & 3D Weapon Tint | Source |
|---|---|---|---|---|---|
| `DA_Gear_IronBroadblade` (`IronBroadblade`) | Iron Broadblade | Weapon (`Rhen`) | `+0` | Starter Broadblade (default tint) | Equipped on Rhen at start (×1) |
| `DA_Gear_ZephyrFoil` (`ZephyrFoil`) | Zephyr Foil | Weapon (`Iselle`) | `+0` | Starter Rapier-Lance (default tint) | Equipped on Iselle at start (×1) |
| `DA_Gear_QuarryMaul` (`QuarryMaul`) | Quarry Maul | Weapon (`Brannoc`) | `+0` | Starter Warhammer (default tint) | Equipped on Brannoc at start (×1) |
| `DA_Gear_WayfarerBrigandine` (`WayfarerBrigandine`) | Wayfarer Brigandine | Armor (Shared) | `+0` | Starter Armor | Equipped on all 3 heroes at start (×3) |
| `DA_Gear_VanguardCrest` (`VanguardCrest`) | Vanguard Crest | Relic (Shared) | `+2 SPD` | `+25%` Spirit Surge | `StartingArmory` (×1) |
| `DA_Gear_CinderwardTalisman` (`CinderwardTalisman`) | Cinderward Talisman | Relic (Shared) | `+4 DEF` | `Ember` Ward (`-35%`) + `Burn` Immunity | `OuterSteps` first clear |
| `DA_Gear_IronwillAnklet` (`IronwillAnklet`) | Ironwill Anklet | Relic (Shared) | `+6 DEF, +40 MaxHP` | `Sunder` Immunity | `OuterSteps` first clear |
| `DA_Gear_StonewardHauberk` (`StonewardHauberk`) | Stoneward Hauberk | Armor (Shared) | `+8 DEF, +50 MaxHP` | `Stone` Ward (`-35%`) | `Reliquary_Colonnade` (`L_SanctumApproach`) |
| `DA_Gear_SunforgedBroadblade` (`SunforgedBroadblade`) | Sunforged Broadblade | Weapon (`Rhen`) | `+14 ATK, +40 MaxHP` | `+10%` Spirit Surge; tint `(1.00, 0.72, 0.22)` | `ColonnadeWardens` first clear |
| `DA_Gear_AethergraceLance` (`AethergraceLance`) | Aethergrace Lance | Weapon (`Iselle`) | `+11 ATK, +3 SPD, +20 MaxMP` | tint `(0.26, 0.96, 0.84)` | `ColonnadeWardens` first clear |
| `DA_Gear_StarweaverCharm` (`StarweaverCharm`) | Starweaver Charm | Relic (Shared) | `+25 MaxMP` | `+25%` Spell Focus | `Reliquary_Overlook` (`L_SanctumApproach`) |
| `DA_Gear_MonolithWarhammer` (`MonolithWarhammer`) | Monolith Warhammer | Weapon (`Brannoc`) | `+18 ATK, +6 DEF, +60 MaxHP` | tint `(0.96, 0.58, 0.18)` | `ShatteredDaisVanguard` first clear |
| `DA_Gear_AstralAegisPlate` (`AstralAegisPlate`) | Astral Aegis Plate | Armor (Shared) | `+12 DEF, +80 MaxHP, +15 MaxMP` | `Astral` Ward (`-35%`) | `ShatteredDaisVanguard` first clear |

- **Field Reliquary Preservation:** `FFieldReliquarySpec` adds `TArray<FName> GearItems;`. `Reliquary_Forecourt` stays unchanged (`{ { SunleafTonic, 2 } }`, `GearItems = {}`) to keep existing `FieldWorldAndTransitionTests` exact-count assertions passing. `Reliquary_Colonnade` adds `{ TEXT("StonewardHauberk") }` and `Reliquary_Overlook` adds `{ TEXT("StarweaverCharm") }`.

### 4.3 Live 3D Weapon Tinting

- **Battle (`ABattleDirector::SpawnCombatantActors`):** When `bUseCampaignState` is active, before calling `Actor->InitializeCombatant(...)`, copies `HeroDef->Visual` and if the hero's equipped weapon `UBattleGearDefinition` has `bOverrideWeaponTint == true`, overrides `EffectiveVisual.WeaponTint = WeaponDef->WeaponTint`.
- **3D Field (`AFieldHeroCharacter` & `AFieldPlayerController`):** Adds `void SetWeaponTint(const FLinearColor& InTint)` on `AFieldHeroCharacter` (updating the `BaseColor` dynamic material parameter on `WeaponMeshComp`). `AFieldPlayerController` refreshes Rhen's weapon tint from `UAscendantCampaignSubsystem` on BeginPlay and whenever Camp equips gear, loads a save slot, or starts a new campaign.

### 4.4 `UAscendantSaveGame` v4 (+ Seamless v1 / v2 / v3 → v4 Migration)

- Bump `UAscendantSaveGame::CurrentSaveVersion = 4`.
- Add `USTRUCT() struct FAscendantSavedGearSlot { FName GearId; int32 Quantity = 0; };`.
- Add `UPROPERTY() FName EquippedWeaponId;`, `UPROPERTY() FName EquippedArmorId;`, `UPROPERTY() FName EquippedRelicId;` to `FAscendantSavedHeroState`, and `UPROPERTY() TArray<FAscendantSavedGearSlot> Armory;` to `UAscendantSaveGame`.
- `LoadFromSlot` & `GetSlotSummary` accept `SaveVersion` in `[1, 4]` and reject `< 1` or `> 4` without mutating live state.
- **v1 / v2 / v3 → v4 Migration (`ConvertSaveGameToState` + `LoadFromSlot`):**
  - When `Loaded->SaveVersion < 4`:
    1. Seeds `CandidateState.Armory` from `StartingArmory` and assigns each hero's `StarterGear` loadout.
    2. Retroactively grants `FirstClearGearDrops` for every encounter already present in `CandidateState.ClearedEncounters`.
    3. Retroactively grants `FFieldReliquarySpec::GearItems` for every reliquary already present in `CandidateFieldState.OpenedReliquaries` (checking `FFieldSanctumLayout::BuildSanctumApproach()`).
    4. Runs `FBattleProgression::SanitizeLoadedState` with `GearCatalog` so all effective HP/MP caps and stock counts are valid.

---

## 5. Section 3 — 5-Tab Camp `Armory` UI, `IMMUNE` Combat Feedback, Notifications & Localization

### 5.1 5-Tab Camp `Armory` UI (`FBattleCampModel`, `UBattleCampWidget`, Controllers)

- **Tab Layout (`NumTabs = 5`, `CardSize` width `840.0f`):**
  - `enum class EBattleCampTab : uint8 { PartyChains, Armory, PouchRest, Encounters, SaveLoad };`
  - Keeping `SaveLoad` as the last tab guarantees `SwitchTab(-1)` from `PartyChains` wraps directly to `SaveLoad`. Forward tab-step counts in `BattleCampAndCampaignLoopTests.cpp` and `FieldWorldAndTransitionTests.cpp` will be updated to match `NumTabs = 5`.
- **`Armory` Rows (`9` rows = `Party.Num() * 3`):**
  - Row `HeroIdx * 3 + SlotIdx`: formatted via `Camp_ArmoryRow` (`"{0} — {1}"`, e.g. `"Rhen — Weapon"`), with the right badge showing the equipped gear's `DisplayName` or `Camp_GearEmpty` (`"(Empty)"`).
- **Sub-Action Bar & Live Stat/Passive Delta Preview:**
  - Selecting a row populates `SubActionsBox` (`Left/Right` or click) with all compatible owned Armory pieces for `(HeroIdx, Slot)`:
    - For `Relic`, sub-option `0` is `Camp_GearUnequip` (`"Unequip"`), enabled whenever a Relic is currently equipped.
    - Each owned gear piece shows `Camp_Equipped` if currently worn by this hero, or `Camp_GearInUse` (`"In Use"`, disabled) when `GetAvailableGearCount == 0` (all owned copies worn by other allies).
  - `DetailText` renders the focused candidate's description, active passive tags (`Stone Ward (-35%)`, `Burn Immune`, `+25% Spirit Surge`, `+25% Spell Focus`), AND live hero stat comparison (`Camp_ArmoryPreview`: showing `HP`, `MP`, `ATK`, `DEF`, `SPD` before → after with `(+N)` / `(-N)` deltas).
  - Confirming emits `EBattleCampActionType::EquipGear { PrimaryIndex = HeroIdx, SecondaryIndex = static_cast<int32>(Slot), TargetId = GearId }`. Both `ABattlePlayerController` and `AFieldPlayerController` execute `UAscendantCampaignSubsystem::EquipHeroGear(...)`, play `MenuConfirm`, set `bCampStateMutatedWhileOpen = true`, refresh Camp + Field HUD + Rhen's 3D weapon tint, and display `Camp_EquippedGear` or `Camp_UnequippedGear`.
- **`Party & Chains`, `Pouch & Rest` & `FieldHUDWidget` Alignment:**
  - All HP/MP bars and numeric stats in `Party & Chains`, `Pouch & Rest`, and `UFieldHUDWidget::RefreshPartyStrip` compute effective stats via `FBattleProgression::ComputeEffectiveStats` so equipping `+MaxHP` / `+MaxMP` gear reflects immediately across every screen.

### 5.2 Combat `StatusResisted` Feedback & Gear Notifications

- **`UBattleHUDWidget::SpawnPopupForEvent`:**
  - `EBattleEventType::StatusResisted`: formats `Popup_StatusImmune` (`"{0} IMMUNE!"`, e.g., `"BURN IMMUNE!"` or `"SUNDER IMMUNE!"`) using `FBattleHudViewModel::StatusPlainName(InStatus)` (returning the localized status name without trailing `'!'`) in `EBattlePopupStyle::Resist` above `Event.Target`.
- **`FBattleAudioCuePlanner::PlanForEvent`:**
  - `StatusResisted` → `EBattleSoundCue::Defend` (`Volume = 0.85f`, `Pitch = 1.18f`).
- **`FBattleVfxCuePlanner::PlanForEvent`:**
  - `StatusResisted` → `EBattleVfxCue::GoodHit` tinted `ShieldAuraTint` (`Scale = 0.90f`) on `TargetAnchor.FocusLocation`.
- **`UBattleResultsWidget::ShowCampaignVictory` & Camp `Encounters` Tab:**
  - Victory screen appends `Victory_GearDrop` (`"Acquired {0}!"`) for each `GearId` in `InSummary.GrantedGearIds`.
  - Camp `Encounters` detail line lists uncollected `FirstClearGearDrops` alongside item drops.
- **Field Reliquary Gear Grant (`UAscendantCampaignSubsystem::GrantFieldReliquaryLoot` & `AFieldPlayerController`):**
  - Accepts optional `const TArray<FName>& InGearIds = {}` (keeping existing 3-argument callers backward-compatible). Adds valid catalog gear directly to `State.Armory` (never consuming Pouch slots) when the reliquary opens, and appends gear names to `Field_Toast_ReliquaryOpened`.

### 5.3 Localization Keys (`BattleText.cpp` ↔ `Content/Localization/StringTables/BattleUI.csv`)

17 new keys added in strict 1:1 parity:
- `Camp_Tab_Armory` (`"Armory"`)
- `Gear_Slot_Weapon` (`"Weapon"`)
- `Gear_Slot_Armor` (`"Armor"`)
- `Gear_Slot_Relic` (`"Relic"`)
- `Camp_ArmoryRow` (`"{0} — {1}"`)
- `Camp_GearEmpty` (`"(Empty)"`)
- `Camp_GearUnequip` (`"Unequip"`)
- `Camp_GearInUse` (`"In Use"`)
- `Camp_EquippedGear` (`"Equipped {0}"`)
- `Camp_UnequippedGear` (`"Unequipped Relic"`)
- `Camp_ArmoryPreview` (`"HP {0}  |  MP {1}  |  ATK {2}  DEF {3}  SPD {4}"`)
- `Passive_ElemWard` (`"{0} Ward (-35%)"`)
- `Passive_StatusImmune` (`"{0} Immune"`)
- `Passive_SpiritSurge` (`"+{0}% Spirit Gain"`)
- `Passive_SpellFocus` (`"+{0}% Spell Power"`)
- `Popup_StatusImmune` (`"{0} IMMUNE!"`)
- `Victory_GearDrop` (`"Acquired {0}!"`)

---

## 6. Verification & Acceptance Criteria

Before Slice 5A is complete, fresh execution must pass ALL of the following with **0 failures** and **0 warnings**:

1. **Build & Purity:** `scripts/build.sh` exits `0` (`bWarningsAsErrors = true`); `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`).
2. **`BattleCore` Specs (`scripts/test.sh Ascendant.BattleCore`):**
   - New `Ascendant.BattleCore.GearAndPassives` verifies `FCombatantPassives` bitmask composition, Elemental Ward (`-35%` stacking with `Barrier`), Status Immunity (`StatusResisted` emitted, status blocked), Spirit Surge (`+%` beat Spirit), Spell Focus (`+%` spell dmg & heal), Armory `Owned - Equipped` stock enforcement, hero weapon restrictions, `Relic` unequip, HP/MP max clamping on equip, first-clear gear drops (granted once, not repeated on replay), and `SanitizeLoadedState` gear recovery.
   - All `129` existing `BattleCore` tests pass unchanged.
3. **`AscendantGame` Specs (`scripts/test.sh` & `scripts/test.sh ArenaE2E`):**
   - `Ascendant.Game.Campaign.SaveV4`: v4 loadout & Armory round-trip, v1/v2/v3 → v4 migration with retroactive cleared-encounter & opened-reliquary gear grants, invalid version rejection (`0`, `5`), and `Reliquary_Colonnade`/`Reliquary_Overlook` gear pickup.
   - `Ascendant.Game.Battle.GearAndArmory`: end-to-end battle & Camp Armory test covering 5-tab navigation, live stat/passive delta preview, `EquipGear` stat & 3D weapon tint update in battle & field, `StatusResisted` `"BURN IMMUNE!"` popup + audio/VFX cues, Elemental Ward `-35%`, Spirit Surge, Spell Focus, and Victory `Victory_GearDrop` line.
   - `Ascendant.Game.Text`: 100% `BattleText.cpp` ↔ `BattleUI.csv` parity.
   - `Ascendant.Game.Content`: All 13 `DA_Gear_*` assets, starting Armory, starter loadouts, and encounter first-clear gear drops valid through Lv 10.
   - `scripts/test.sh ArenaE2E`: PASS (`0` warnings).
4. **Seeding, Python & Git LFS:** 2× `scripts/seed-content.sh` (`SEED OK` both runs), 5/5 Python unit tests (`arena`, `skeletal`, `field_props`), clean `git status --short`, empty `Saved/SaveGames/`, all 13 new `DA_Gear_*.uasset` files tracked in Git LFS.
