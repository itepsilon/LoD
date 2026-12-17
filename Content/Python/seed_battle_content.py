"""Idempotent headless generator for Ascendant's grey-box battle content."""

import hashlib
import json
import os
import sys
import unreal

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.append(SCRIPT_DIR)

import seed_seles_village
import synth_battle_arena
import synth_battle_audio
import synth_battle_skeletal
import synth_field_props


ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
ASSET_SUBSYSTEM = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)

CUE_NAME_TO_ENUM: dict[str, unreal.BattleAnimCue] = {
    "Idle": unreal.BattleAnimCue.IDLE,
    "AscendedIdle": unreal.BattleAnimCue.ASCENDED_IDLE,
    "RunForward": unreal.BattleAnimCue.RUN_FORWARD,
    "ReturnHome": unreal.BattleAnimCue.RETURN_HOME,
    "SlashA": unreal.BattleAnimCue.SLASH_A,
    "SlashB": unreal.BattleAnimCue.SLASH_B,
    "StrikeFinisher": unreal.BattleAnimCue.STRIKE_FINISHER,
    "DialSlash": unreal.BattleAnimCue.DIAL_SLASH,
    "WhiffRecoil": unreal.BattleAnimCue.WHIFF_RECOIL,
    "EnemyAttack": unreal.BattleAnimCue.ENEMY_ATTACK,
    "EnemyHeavyAttack": unreal.BattleAnimCue.ENEMY_HEAVY_ATTACK,
    "CounterAttack": unreal.BattleAnimCue.COUNTER_ATTACK,
    "EnemyBuff": unreal.BattleAnimCue.ENEMY_BUFF,
    "HitLight": unreal.BattleAnimCue.HIT_LIGHT,
    "HitHeavy": unreal.BattleAnimCue.HIT_HEAVY,
    "DefendLoop": unreal.BattleAnimCue.DEFEND_LOOP,
    "AscendTransform": unreal.BattleAnimCue.ASCEND_TRANSFORM,
    "VictoryLoop": unreal.BattleAnimCue.VICTORY_LOOP,
    "DefeatCollapse": unreal.BattleAnimCue.DEFEAT_COLLAPSE,
    "SlashSpin": unreal.BattleAnimCue.SLASH_SPIN,
    "SlashThrust": unreal.BattleAnimCue.SLASH_THRUST,
    "SlashUppercut": unreal.BattleAnimCue.SLASH_UPPERCUT,
    "SlashLeapSlam": unreal.BattleAnimCue.SLASH_LEAP_SLAM,
    "SlashKick": unreal.BattleAnimCue.SLASH_KICK,
}


def load_or_create_data_asset(package_path: str, asset_name: str, asset_type: type[unreal.DataAsset]) -> unreal.DataAsset:
    full_path = f"{package_path}/{asset_name}"
    if ASSET_SUBSYSTEM.does_asset_exist(full_path):
        asset = ASSET_SUBSYSTEM.load_asset(full_path)
        if asset is None or not isinstance(asset, asset_type):
            raise RuntimeError(f"Asset at {full_path} exists with unexpected class: {asset}")
        return asset

    uclass = asset_type.static_class()
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", uclass)
    asset = ASSET_TOOLS.create_asset(asset_name, package_path, uclass, factory)
    if asset is None:
        raise RuntimeError(f"Failed to create DataAsset {full_path}")
    return asset


def save_asset_checked(asset: unreal.Object, label: str) -> None:
    ASSET_SUBSYSTEM.set_dirty_flag(asset, True)
    if not ASSET_SUBSYSTEM.save_loaded_asset(asset, False):
        raise RuntimeError(f"Failed to save asset {label}")


def make_beat(
    target_time: float,
    perfect_window: float,
    good_window: float,
    damage_mult: float,
    spirit_gain: int,
    anim_cue_name: str | None = None,
) -> unreal.BeatSpec:
    beat = unreal.BeatSpec()
    beat.set_editor_property("target_time", target_time)
    beat.set_editor_property("perfect_window", perfect_window)
    beat.set_editor_property("good_window", good_window)
    beat.set_editor_property("damage_multiplier", damage_mult)
    beat.set_editor_property("spirit_gain", spirit_gain)
    if anim_cue_name is not None:
        if anim_cue_name not in CUE_NAME_TO_ENUM:
            raise ValueError(f"Unknown BeatSpec AnimCue name: {anim_cue_name}")
        beat.set_editor_property("anim_cue", CUE_NAME_TO_ENUM[anim_cue_name])
    else:
        beat.set_editor_property("anim_cue", unreal.BattleAnimCue.IDLE)
    return beat


def make_zone(start: float, end: float) -> unreal.DialZoneSpec:
    zone = unreal.DialZoneSpec()
    zone.set_editor_property("start", start)
    zone.set_editor_property("end", end)
    return zone


def make_dial(sweep_period: float, zones: list[tuple[float, float]], max_presses: int, move_mult: float) -> unreal.AscendedStrikeSpec:
    dial = unreal.AscendedStrikeSpec()
    dial.set_editor_property("sweep_period", sweep_period)
    dial.set_editor_property("zones", [make_zone(start, end) for start, end in zones])
    dial.set_editor_property("max_presses", max_presses)
    dial.set_editor_property("move_multiplier", move_mult)
    return dial


def make_visual(shape: unreal.GreyboxShape, tint_rgb: tuple[float, float, float], scale: float = 1.0) -> unreal.CombatantVisualSpec:
    visual = unreal.CombatantVisualSpec()
    visual.set_editor_property("shape", shape)
    visual.set_editor_property(
        "tint",
        unreal.LinearColor(r=tint_rgb[0], g=tint_rgb[1], b=tint_rgb[2], a=1.0),
    )
    visual.set_editor_property("scale", scale)
    return visual


def seed_greybox_material() -> unreal.Material:
    package_path = "/Game/Greybox"
    asset_name = "M_Greybox"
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
        raise RuntimeError(f"Failed to load or create {full_path}")

    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)

    base_color = mel.create_material_expression(
        mat, unreal.MaterialExpressionVectorParameter.static_class(), node_pos_x=-420, node_pos_y=-160
    )
    base_color.set_editor_property("parameter_name", unreal.Name("BaseColor"))
    base_color.set_editor_property("default_value", unreal.LinearColor(r=0.55, g=0.55, b=0.60, a=1.0))
    if not mel.connect_material_property(base_color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError("Failed to connect BaseColor to MP_BASE_COLOR")

    emissive_color = mel.create_material_expression(
        mat, unreal.MaterialExpressionVectorParameter.static_class(), node_pos_x=-620, node_pos_y=80
    )
    emissive_color.set_editor_property("parameter_name", unreal.Name("EmissiveColor"))
    emissive_color.set_editor_property("default_value", unreal.LinearColor(r=1.0, g=0.85, b=0.35, a=1.0))

    emissive_strength = mel.create_material_expression(
        mat, unreal.MaterialExpressionScalarParameter.static_class(), node_pos_x=-620, node_pos_y=280
    )
    emissive_strength.set_editor_property("parameter_name", unreal.Name("EmissiveStrength"))
    emissive_strength.set_editor_property("default_value", 0.0)

    emissive_mult = mel.create_material_expression(
        mat, unreal.MaterialExpressionMultiply.static_class(), node_pos_x=-320, node_pos_y=140
    )
    if not mel.connect_material_expressions(emissive_color, "RGB", emissive_mult, "A"):
        raise RuntimeError("Failed to connect EmissiveColor -> Multiply.A")
    if not mel.connect_material_expressions(emissive_strength, "", emissive_mult, "B"):
        raise RuntimeError("Failed to connect EmissiveStrength -> Multiply.B")
    if not mel.connect_material_property(emissive_mult, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Failed to connect Multiply -> MP_EMISSIVE_COLOR")

    roughness = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant.static_class(), node_pos_x=-420, node_pos_y=360
    )
    roughness.set_editor_property("r", 0.6)
    if not mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS):
        raise RuntimeError("Failed to connect Roughness -> MP_ROUGHNESS")

    compile_errors = list(mel.recompile_material(mat))
    if compile_errors:
        raise RuntimeError(f"M_Greybox shader compile errors: {compile_errors}")

    save_asset_checked(mat, full_path)
    return mat


def seed_chain_strike(
    asset_name: str,
    chain_id: str,
    display_name: str,
    beat_tuples: list[tuple[float, float, float, float, int] | tuple[float, float, float, float, int, str | None]],
) -> unreal.ChainStrikeDefinition:
    package_path = "/Game/Battle/ChainStrikes"
    asset = load_or_create_data_asset(package_path, asset_name, unreal.ChainStrikeDefinition)
    asset.set_editor_property("chain_id", unreal.Name(chain_id))
    asset.set_editor_property("display_name", unreal.Text(display_name))
    asset.set_editor_property("beats", [make_beat(*b) for b in beat_tuples])
    save_asset_checked(asset, f"{package_path}/{asset_name}")
    return asset


def seed_spell(
    asset_name: str,
    spell_id: str,
    display_name: str,
    description: str,
    element: unreal.BattleElementType,
    target: unreal.BattleSpellTargetType,
    mp_cost: int,
    damage_multiplier: float,
    heal_amount: int,
    inflict_status: unreal.BattleStatusType,
    status_turns: int = 2,
) -> unreal.BattleSpellDefinition:
    package_path = "/Game/Battle/Spells"
    asset = load_or_create_data_asset(package_path, asset_name, unreal.BattleSpellDefinition)
    asset.set_editor_property("spell_id", unreal.Name(spell_id))
    asset.set_editor_property("display_name", unreal.Text(display_name))
    asset.set_editor_property("description", unreal.Text(description))
    asset.set_editor_property("element", element)
    asset.set_editor_property("target", target)
    asset.set_editor_property("mp_cost", mp_cost)
    asset.set_editor_property("damage_multiplier", damage_multiplier)
    asset.set_editor_property("heal_amount", heal_amount)
    asset.set_editor_property("inflict_status", inflict_status)
    asset.set_editor_property("status_turns", status_turns)
    save_asset_checked(asset, f"{package_path}/{asset_name}")
    return asset


def seed_hero(
    asset_name: str,
    combatant_id: str,
    display_name: str,
    stats: tuple[int, int, int, int],
    chains: list[unreal.ChainStrikeDefinition],
    dial: unreal.AscendedStrikeSpec,
    visual: unreal.CombatantVisualSpec,
    max_mp: int,
    element: unreal.BattleElementType,
    spells: list[unreal.BattleSpellDefinition],
) -> unreal.CombatantDefinition:
    package_path = "/Game/Battle/Heroes"
    asset = load_or_create_data_asset(package_path, asset_name, unreal.CombatantDefinition)
    asset.set_editor_property("combatant_id", unreal.Name(combatant_id))
    asset.set_editor_property("display_name", unreal.Text(display_name))
    asset.set_editor_property("max_hp", stats[0])
    asset.set_editor_property("attack", stats[1])
    asset.set_editor_property("defense", stats[2])
    asset.set_editor_property("speed", stats[3])
    asset.set_editor_property("max_mp", max_mp)
    asset.set_editor_property("element", element)
    asset.set_editor_property("chain_strikes", chains)
    asset.set_editor_property("equipped_chain_strike", 0)
    asset.set_editor_property("ascended_strike", dial)
    asset.set_editor_property("spells", spells)
    asset.set_editor_property("visual", visual)
    save_asset_checked(asset, f"{package_path}/{asset_name}")
    return asset


def seed_enemy(
    asset_name: str,
    enemy_id: str,
    display_name: str,
    stats: tuple[int, int, int, int],
    weights: tuple[float, float, float, float],
    xp_reward: int,
    visual: unreal.CombatantVisualSpec,
    element: unreal.BattleElementType,
    strong_attack_status: unreal.BattleStatusType,
) -> unreal.EnemyDefinition:
    package_path = "/Game/Battle/Enemies"
    asset = load_or_create_data_asset(package_path, asset_name, unreal.EnemyDefinition)
    asset.set_editor_property("enemy_id", unreal.Name(enemy_id))
    asset.set_editor_property("display_name", unreal.Text(display_name))
    asset.set_editor_property("max_hp", stats[0])
    asset.set_editor_property("attack", stats[1])
    asset.set_editor_property("defense", stats[2])
    asset.set_editor_property("speed", stats[3])
    asset.set_editor_property("element", element)
    asset.set_editor_property("basic_weight", weights[0])
    asset.set_editor_property("strong_weight", weights[1])
    asset.set_editor_property("buff_weight", weights[2])
    asset.set_editor_property("counter_chance", weights[3])
    asset.set_editor_property("strong_attack_status", strong_attack_status)
    asset.set_editor_property("xp_reward", xp_reward)
    asset.set_editor_property("visual", visual)
    save_asset_checked(asset, f"{package_path}/{asset_name}")
    return asset


def seed_item(
    asset_name: str,
    item_id: str,
    display_name: str,
    description: str,
    effect_enum: unreal.BattleConsumableEffect,
    potency: int,
) -> unreal.BattleItemDefinition:
    package_path = "/Game/Battle/Items"
    asset = load_or_create_data_asset(package_path, asset_name, unreal.BattleItemDefinition)
    asset.set_editor_property("item_id", unreal.Name(item_id))
    asset.set_editor_property("display_name", unreal.Text(display_name))
    asset.set_editor_property("description", unreal.Text(description))
    asset.set_editor_property("effect", effect_enum)
    asset.set_editor_property("potency", potency)
    save_asset_checked(asset, f"{package_path}/{asset_name}")
    return asset


def seed_gear(
    asset_name: str,
    gear_id: str,
    display_name: str,
    description: str,
    slot: unreal.BattleGearSlotType,
    restricted_hero: str = "",
    bonuses: tuple[int, int, int, int, int] = (0, 0, 0, 0, 0),
    ward_element: unreal.BattleElementType = unreal.BattleElementType.NONE,
    immune_status: unreal.BattleStatusType = unreal.BattleStatusType.NONE,
    spirit_gain_bonus: float = 0.0,
    spell_power_bonus: float = 0.0,
    weapon_tint: tuple[float, float, float] | None = None,
) -> unreal.BattleGearDefinition:
    pkg = "/Game/Battle/Gear"
    gear = load_or_create_data_asset(pkg, asset_name, unreal.BattleGearDefinition)
    gear.set_editor_property("gear_id", unreal.Name(gear_id))
    gear.set_editor_property("display_name", unreal.Text(display_name))
    gear.set_editor_property("description", unreal.Text(description))
    gear.set_editor_property("slot", slot)
    gear.set_editor_property("restricted_hero_id", unreal.Name(restricted_hero) if restricted_hero else unreal.Name("None"))
    gear.set_editor_property("bonus_max_hp", bonuses[0])
    gear.set_editor_property("bonus_attack", bonuses[1])
    gear.set_editor_property("bonus_defense", bonuses[2])
    gear.set_editor_property("bonus_speed", bonuses[3])
    gear.set_editor_property("bonus_max_mp", bonuses[4])
    gear.set_editor_property("ward_element", ward_element)
    gear.set_editor_property("immune_status", immune_status)
    gear.set_editor_property("spirit_gain_bonus", spirit_gain_bonus)
    gear.set_editor_property("spell_power_bonus", spell_power_bonus)
    if weapon_tint is not None:
        gear.set_editor_property("override_weapon_tint", True)
        gear.set_editor_property("weapon_tint", unreal.LinearColor(r=weapon_tint[0], g=weapon_tint[1], b=weapon_tint[2], a=1.0))
    else:
        gear.set_editor_property("override_weapon_tint", False)
    save_asset_checked(gear, f"{pkg}/{asset_name}")
    return gear


def seed_encounter(
    asset_name: str,
    party: list[unreal.CombatantDefinition],
    enemies: list[unreal.EnemyDefinition],
    juice_theme: unreal.BattleJuiceTheme,
    arena_theme: unreal.BattleArenaTheme,
) -> unreal.BattleEncounterDefinition:
    package_path = "/Game/Battle/Encounters"
    encounter = load_or_create_data_asset(package_path, asset_name, unreal.BattleEncounterDefinition)
    encounter.set_editor_property("party", party)
    encounter.set_editor_property("enemies", enemies)
    encounter.set_editor_property("randomize_seed", True)
    encounter.set_editor_property("seed", 0)
    encounter.set_juice_theme(juice_theme)
    encounter.set_arena_theme(arena_theme)
    save_asset_checked(encounter, f"{package_path}/{asset_name}")
    return encounter


def seed_audio_waves() -> dict[str, unreal.SoundWave]:
    wav_dir = os.path.join(unreal.Paths.project_intermediate_dir(), "AudioSeed")
    wav_paths = synth_battle_audio.generate_all(wav_dir)

    import_data = unreal.AutomatedAssetImportData()
    import_data.set_editor_property("destination_path", "/Game/Audio")
    import_data.set_editor_property("filenames", list(wav_paths.values()))
    import_data.set_editor_property("replace_existing", True)
    ASSET_TOOLS.import_assets_automated(import_data)

    waves: dict[str, unreal.SoundWave] = {}
    for name in wav_paths:
        full_path = f"/Game/Audio/{name}"
        wave_asset = ASSET_SUBSYSTEM.load_asset(full_path)
        if wave_asset is None or not isinstance(wave_asset, unreal.SoundWave):
            raise RuntimeError(f"Failed to import SoundWave {full_path}")
        is_music = name.startswith("SW_Music_")
        wave_asset.set_editor_property("looping", is_music)
        if is_music:
            wave_asset.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
        save_asset_checked(wave_asset, full_path)
        waves[name] = wave_asset
    return waves


def seed_vfx_systems() -> dict[str, unreal.NiagaraSystem]:
    asset_registry = unreal.AssetRegistryHelpers.get_asset_registry()
    asset_registry.scan_paths_synchronous(["/Niagara/DefaultAssets/Templates/Systems"], True)

    directional_burst = "/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight"
    radial_burst = "/Niagara/DefaultAssets/Templates/Systems/RadialBurst"
    fountain_aura = "/Niagara/DefaultAssets/Templates/Systems/FountainLightweight"

    templates = {
        "NS_PerfectHit": directional_burst,
        "NS_GoodHit": directional_burst,
        "NS_EnemyHit": directional_burst,
        "NS_CounterFlash": radial_burst,
        "NS_HeavyHit": radial_burst,
        "NS_HealShimmer": radial_burst,
        "NS_AscendExplosion": radial_burst,
        "NS_DefeatBurst": radial_burst,
        "NS_AscensionAura": fountain_aura,
        "NS_EnemyBuffAura": fountain_aura,
        "NS_DefendAura": fountain_aura,
    }

    systems: dict[str, unreal.NiagaraSystem] = {}
    for name, source_template in templates.items():
        dest_path = f"/Game/VFX/{name}"
        if ASSET_SUBSYSTEM.does_asset_exist(dest_path):
            ns_asset = ASSET_SUBSYSTEM.load_asset(dest_path)
        else:
            ns_asset = ASSET_SUBSYSTEM.duplicate_asset(source_template, dest_path)
        if ns_asset is None or not isinstance(ns_asset, unreal.NiagaraSystem):
            raise RuntimeError(f"Failed to seed NiagaraSystem {dest_path} from {source_template}")
        save_asset_checked(ns_asset, dest_path)
        systems[name] = ns_asset
    return systems


def seed_juice_theme(
    waves: dict[str, unreal.SoundWave],
    vfx: dict[str, unreal.NiagaraSystem],
    default_ascend_seq: unreal.LevelSequence,
) -> unreal.BattleJuiceTheme:
    package_path = "/Game/Battle/Juice"
    asset_name = "DA_Juice_Default"
    theme = load_or_create_data_asset(package_path, asset_name, unreal.BattleJuiceTheme)

    sound_map = [
        (unreal.BattleSoundCue.BATTLE_START, "SW_BattleStart"),
        (unreal.BattleSoundCue.TURN_READY, "SW_TurnReady"),
        (unreal.BattleSoundCue.BEAT_ANTICIPATION, "SW_BeatAnticipation"),
        (unreal.BattleSoundCue.COUNTER_WARNING, "SW_CounterWarning"),
        (unreal.BattleSoundCue.STRIKE_PERFECT, "SW_StrikePerfect"),
        (unreal.BattleSoundCue.STRIKE_GOOD, "SW_StrikeGood"),
        (unreal.BattleSoundCue.STRIKE_MISS, "SW_StrikeMiss"),
        (unreal.BattleSoundCue.COUNTER_ATTACK, "SW_CounterAttack"),
        (unreal.BattleSoundCue.CHAIN_COMPLETE, "SW_ChainComplete"),
        (unreal.BattleSoundCue.DIAL_ZONE_ENTER, "SW_DialZoneEnter"),
        (unreal.BattleSoundCue.DIAL_HIT, "SW_DialHit"),
        (unreal.BattleSoundCue.DIAL_MISS, "SW_DialMiss"),
        (unreal.BattleSoundCue.ENEMY_ATTACK, "SW_EnemyAttack"),
        (unreal.BattleSoundCue.ENEMY_HEAVY_ATTACK, "SW_EnemyHeavyAttack"),
        (unreal.BattleSoundCue.ENEMY_BUFF, "SW_EnemyBuff"),
        (unreal.BattleSoundCue.DAMAGE_LIGHT, "SW_DamageLight"),
        (unreal.BattleSoundCue.DAMAGE_HEAVY, "SW_DamageHeavy"),
        (unreal.BattleSoundCue.DEFEND, "SW_Defend"),
        (unreal.BattleSoundCue.HEAL, "SW_Heal"),
        (unreal.BattleSoundCue.ASCEND_TRANSFORM, "SW_AscendTransform"),
        (unreal.BattleSoundCue.ASCENSION_END, "SW_AscensionEnd"),
        (unreal.BattleSoundCue.MASTERY_UP, "SW_MasteryUp"),
        (unreal.BattleSoundCue.COMBATANT_DEFEATED, "SW_CombatantDefeated"),
        (unreal.BattleSoundCue.VICTORY_STINGER, "SW_VictoryStinger"),
        (unreal.BattleSoundCue.DEFEAT_STINGER, "SW_DefeatStinger"),
        (unreal.BattleSoundCue.MENU_NAVIGATE, "SW_MenuNavigate"),
        (unreal.BattleSoundCue.MENU_CONFIRM, "SW_MenuConfirm"),
        (unreal.BattleSoundCue.MENU_BACK, "SW_MenuBack"),
        (unreal.BattleSoundCue.CALIBRATION_PULSE, "SW_CalibrationPulse"),
    ]
    for cue, wave_name in sound_map:
        theme.set_sound(cue, waves[wave_name])

    theme.set_music_stems(
        waves["SW_Music_Base"],
        waves["SW_Music_Strike"],
        waves["SW_Music_Ascended"],
    )

    vfx_map = [
        (unreal.BattleVfxCue.PERFECT_HIT, "NS_PerfectHit"),
        (unreal.BattleVfxCue.GOOD_HIT, "NS_GoodHit"),
        (unreal.BattleVfxCue.COUNTER_FLASH, "NS_CounterFlash"),
        (unreal.BattleVfxCue.ENEMY_HIT, "NS_EnemyHit"),
        (unreal.BattleVfxCue.HEAVY_HIT, "NS_HeavyHit"),
        (unreal.BattleVfxCue.HEAL_SHIMMER, "NS_HealShimmer"),
        (unreal.BattleVfxCue.ASCEND_EXPLOSION, "NS_AscendExplosion"),
        (unreal.BattleVfxCue.DEFEAT_BURST, "NS_DefeatBurst"),
        (unreal.BattleVfxCue.ASCENSION_AURA, "NS_AscensionAura"),
        (unreal.BattleVfxCue.ENEMY_BUFF_AURA, "NS_EnemyBuffAura"),
        (unreal.BattleVfxCue.DEFEND_AURA, "NS_DefendAura"),
    ]
    for cue, vfx_name in vfx_map:
        theme.set_effect(cue, vfx[vfx_name])

    theme.set_default_ascend_sequence(default_ascend_seq)
    save_asset_checked(theme, f"{package_path}/{asset_name}")
    return theme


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


DART_TEXTURE_SLOTS: tuple[str, ...] = ("CrimsonArmor", "HairBlonde", "HeadbandRed", "Skin", "DarkCloth", "BrownLeather")
DART_TEXTURE_SOURCE_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "SourceArt", "Dart", "Textures"))
DART_TEXTURE_PACKAGE = "/Game/Characters/Dart/Textures"
BROADBLADE_TEXTURE_SOURCE_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "SourceArt", "Weapons", "Textures"))
BROADBLADE_TEXTURE_PACKAGE = "/Game/Weapons/Textures"


def _import_pbr_atlas_textures(
    source_dir: str,
    dest_package: str,
    prefix: str,
    stamp_subdir: str,
) -> dict[str, unreal.Texture2D]:
    """Imports a BC/N/ORM PBR texture trio with sha256 stamps so unchanged maps are not re-saved."""
    stamp_dir = os.path.join(unreal.Paths.project_intermediate_dir(), stamp_subdir)
    os.makedirs(stamp_dir, exist_ok=True)
    textures: dict[str, unreal.Texture2D] = {}
    pending: list[tuple[str, str, str, str]] = []
    for kind in ("BC", "N", "ORM"):
        name = f"{prefix}_{kind}"
        src = os.path.join(source_dir, f"{name}.png")
        if not os.path.isfile(src):
            raise RuntimeError(f"Missing PBR texture {src}")
        digest = sha256_file(src)
        if prefix == "T_Dart_Atlas":
            digest = f"{digest}:v2_4k_neverstream"
        stamp = os.path.join(stamp_dir, f"{name}.sha256")
        asset_path = f"{dest_package}/{name}"
        if os.path.isfile(stamp) and ASSET_SUBSYSTEM.does_asset_exist(asset_path):
            with open(stamp, "r", encoding="utf-8") as f:
                if f.read().strip() == digest:
                    existing = ASSET_SUBSYSTEM.load_asset(asset_path)
                    if isinstance(existing, unreal.Texture2D):
                        textures[kind] = existing
                        continue
        pending.append((kind, name, src, digest))

    if pending:
        tasks = []
        for _kind, name, src, _digest in pending:
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", src)
            task.set_editor_property("destination_path", dest_package)
            task.set_editor_property("destination_name", name)
            task.set_editor_property("automated", True)
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("save", False)
            tasks.append(task)
        ASSET_TOOLS.import_asset_tasks(tasks)
        for kind, name, _src, digest in pending:
            asset_path = f"{dest_package}/{name}"
            tex = ASSET_SUBSYSTEM.load_asset(asset_path)
            if not isinstance(tex, unreal.Texture2D):
                raise RuntimeError(f"Failed to import PBR texture {asset_path}")
            if kind == "N":
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                tex.set_editor_property("srgb", False)
                tex.set_editor_property("flip_green_channel", True)  # Blender bakes OpenGL (+Y) normals
            elif kind == "ORM":
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
                tex.set_editor_property("srgb", False)
            else:
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
                tex.set_editor_property("srgb", True)
                if prefix == "T_Dart_Atlas":
                    try:
                        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SHARPEN4)
                    except Exception:
                        pass
            if prefix == "T_Dart_Atlas":
                tex.set_editor_property("never_stream", True)
            if hasattr(tex, "post_edit_change"):
                tex.post_edit_change()
            save_asset_checked(tex, asset_path)
            with open(os.path.join(stamp_dir, f"{name}.sha256"), "w", encoding="utf-8") as f:
                f.write(digest)
            textures[kind] = tex
    return textures


def import_dart_textures() -> dict[str, unreal.Texture2D]:
    """Imports Dart's 2048² PBR atlas PNGs (BC/N/ORM), sha256-stamped so unchanged maps are not re-saved."""
    return _import_pbr_atlas_textures(DART_TEXTURE_SOURCE_DIR, DART_TEXTURE_PACKAGE, "T_Dart_Atlas", "DartTextureStamps")


def seed_broadblade_material() -> unreal.Material | None:
    """Seeds M_Weapon_Broadblade PBR material if authored Broadblade textures exist."""
    if not os.path.isfile(os.path.join(BROADBLADE_TEXTURE_SOURCE_DIR, "T_Broadblade_BC.png")):
        return None
    atlas = _import_pbr_atlas_textures(
        BROADBLADE_TEXTURE_SOURCE_DIR,
        BROADBLADE_TEXTURE_PACKAGE,
        "T_Broadblade",
        "BroadbladeTextureStamps",
    )
    return seed_character_pbr_material("/Game/Weapons/Materials", "M_Weapon_Broadblade", (1.0, 1.0, 1.0), 0.0, 0.5, atlas)


def seed_character_pbr_material(
    package_path: str,
    asset_name: str,
    base_rgb: tuple[float, float, float],
    metallic_val: float,
    roughness_val: float,
    textures: dict[str, unreal.Texture2D] | None = None,
) -> unreal.Material:
    """Lumen PBR character material. With textures {"BC","N","ORM"}, BaseColor tints the albedo map,
    ORM drives AO/Roughness/Metallic and N drives Normal; HitFlashAlpha and emissive params are kept."""
    mat = load_or_create_material(package_path, asset_name)
    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    base_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter.static_class(), -620, -200)
    base_col.set_editor_property("parameter_name", unreal.Name("BaseColor"))
    base_col.set_editor_property("default_value", unreal.LinearColor(r=base_rgb[0], g=base_rgb[1], b=base_rgb[2], a=1.0))

    white_col = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector.static_class(), -620, -40)
    white_col.set_editor_property("constant", unreal.LinearColor(r=1.0, g=1.0, b=1.0, a=1.0))

    flash_alpha = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), -620, 100)
    flash_alpha.set_editor_property("parameter_name", unreal.Name("HitFlashAlpha"))
    flash_alpha.set_editor_property("default_value", 0.0)

    def tex_param(param: str, tex: unreal.Texture2D, sampler: unreal.MaterialSamplerType, x: int, y: int):
        node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D.static_class(), x, y)
        node.set_editor_property("parameter_name", unreal.Name(param))
        node.set_editor_property("texture", tex)
        node.set_editor_property("sampler_type", sampler)
        return node

    base_lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate.static_class(), -280, -120)
    if textures:
        bc = tex_param("BaseColorTex", textures["BC"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -980, -320)
        tint = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply.static_class(), -420, -260)
        mel.connect_material_expressions(bc, "RGB", tint, "A")
        mel.connect_material_expressions(base_col, "RGB", tint, "B")
        mel.connect_material_expressions(tint, "", base_lerp, "A")

        orm = tex_param("ORMTex", textures["ORM"], unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -980, 160)
        mel.connect_material_property(orm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
        mel.connect_material_property(orm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
        mel.connect_material_property(orm, "B", unreal.MaterialProperty.MP_METALLIC)

        nrm = tex_param("NormalTex", textures["N"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -980, 420)
        mel.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    else:
        mel.connect_material_expressions(base_col, "RGB", base_lerp, "A")
        metal = mel.create_material_expression(mat, unreal.MaterialExpressionConstant.static_class(), -360, 120)
        metal.set_editor_property("r", metallic_val)
        mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
        rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant.static_class(), -360, 220)
        rough.set_editor_property("r", roughness_val)
        mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_expressions(white_col, "", base_lerp, "B")
    mel.connect_material_expressions(flash_alpha, "", base_lerp, "Alpha")
    mel.connect_material_property(base_lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)

    em_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter.static_class(), -620, 640)
    em_col.set_editor_property("parameter_name", unreal.Name("EmissiveColor"))
    em_col.set_editor_property("default_value", unreal.LinearColor(r=0.0, g=0.0, b=0.0, a=1.0))

    em_str = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), -620, 800)
    em_str.set_editor_property("parameter_name", unreal.Name("EmissiveStrength"))
    em_str.set_editor_property("default_value", 0.0)

    em_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply.static_class(), -280, 700)
    mel.connect_material_expressions(em_col, "RGB", em_mul, "A")
    mel.connect_material_expressions(em_str, "", em_mul, "B")
    mel.connect_material_property(em_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    errs = list(mel.recompile_material(mat))
    if errs:
        raise RuntimeError(f"{asset_name} compile errors: {errs}")
    save_asset_checked(mat, f"{package_path}/{asset_name}")
    return mat


DART_MAT_RECIPE_VERSION = "dart_mat_v6"

DART_MATERIAL_RECIPES: dict[str, dict[str, object]] = {
    "CrimsonArmor": {
        "shading_model": unreal.MaterialShadingModel.MSM_CLEAR_COAT,
        "base_color": (0.98, 0.94, 0.94),  # calibrated forged crimson-steel F0 in T_Dart_Atlas_BC (sRGB forged red steel + bright bevel wear)
        "roughness_scale": 1.0,
        "roughness_range": (0.12, 0.46),   # razor metallic bevel glints (0.12) to brushed steel crevices (0.46)
        "metallic_min": 0.84,              # TRUE forged metal plate armor (0.84..0.96 driven by baked ORM.B!)
        "specular": 0.92,
        "clear_coat": 0.68,                # forged lacquered steel sheen catches crisp highlights in BOTH Seles sun & Battle Arena!
        "clear_coat_roughness": 0.09,
    },
    "HairBlonde": {
        "shading_model": unreal.MaterialShadingModel.MSM_SUBSURFACE,
        "base_color": (0.76, 0.62, 0.46),  # consistent rich honey-gold blonde in both Seles sun & Battle Arena
        "roughness_range": (0.38, 0.62),
        "specular": 0.44,
        "subsurface_tint": (0.48, 0.30, 0.14),
        "subsurface_opacity": 0.88,
    },
    "HeadbandRed": {
        "shading_model": unreal.MaterialShadingModel.MSM_DEFAULT_LIT,
        "base_color": (0.62, 0.30, 0.32),  # deep woven dark-crimson cloth
        "roughness_range": (0.72, 0.90),
        "metallic_const": 0.0,
        "specular": 0.32,
    },
    "Skin": {
        "shading_model": unreal.MaterialShadingModel.MSM_SUBSURFACE,
        "base_color": (0.92, 0.88, 0.85),
        "roughness_range": None,  # Preserve eye glossiness from ORM.G
        "specular": 0.32,
        "subsurface_tint": (0.52, 0.22, 0.15),
        "subsurface_opacity": 0.88,
    },
    "DarkCloth": {
        "shading_model": unreal.MaterialShadingModel.MSM_DEFAULT_LIT,
        "base_color": (0.48, 0.48, 0.52),  # deep jet-charcoal turtleneck & cargo trousers
        "roughness_range": (0.78, 0.95),
        "metallic_const": 0.0,
        "specular": 0.28,
    },
    "BrownLeather": {
        "shading_model": unreal.MaterialShadingModel.MSM_DEFAULT_LIT,
        "base_color": (0.80, 0.72, 0.66),  # rich weathered dark-brown leather straps & boots
        "roughness_range": (0.44, 0.68),
        "specular": 0.48,
    },
}


def _mat_connect(
    mel: type[unreal.MaterialEditingLibrary],
    from_expr: unreal.MaterialExpression,
    from_pin: str,
    to_expr: unreal.MaterialExpression,
    to_pin: str,
) -> None:
    if not mel.connect_material_expressions(from_expr, from_pin, to_expr, to_pin):
        raise RuntimeError(
            f"Failed connecting {from_expr.get_class().get_name()}.{from_pin} -> "
            f"{to_expr.get_class().get_name()}.{to_pin}"
        )


def _mat_connect_prop(
    mel: type[unreal.MaterialEditingLibrary],
    from_expr: unreal.MaterialExpression,
    from_pin: str,
    prop: unreal.MaterialProperty,
) -> None:
    if not mel.connect_material_property(from_expr, from_pin, prop):
        raise RuntimeError(f"Failed connecting {from_expr.get_class().get_name()}.{from_pin} -> {prop}")


def _mat_const(mel: type[unreal.MaterialEditingLibrary], mat: unreal.Material, val: float, x: int, y: int) -> unreal.MaterialExpressionConstant:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant.static_class(), x, y)
    n.set_editor_property("r", float(val))
    return n


def _mat_const3(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    rgb: tuple[float, float, float],
    x: int,
    y: int,
) -> unreal.MaterialExpressionConstant3Vector:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector.static_class(), x, y)
    n.set_editor_property("constant", unreal.LinearColor(r=rgb[0], g=rgb[1], b=rgb[2], a=1.0))
    return n


def _mat_clamp(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    expr: unreal.MaterialExpression,
    pin: str,
    lo: float,
    hi: float,
    x: int,
    y: int,
) -> unreal.MaterialExpressionClamp:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionClamp.static_class(), x, y)
    n.set_editor_property("min_default", float(lo))
    n.set_editor_property("max_default", float(hi))
    _mat_connect(mel, expr, pin, n, "")
    return n


def _mat_bin_op(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    cls: type,
    a: unreal.MaterialExpression,
    a_pin: str,
    b: unreal.MaterialExpression | float,
    b_pin: str,
    x: int,
    y: int,
) -> unreal.MaterialExpression:
    n = mel.create_material_expression(mat, cls.static_class(), x, y)
    _mat_connect(mel, a, a_pin, n, "A")
    if isinstance(b, (int, float)):
        n.set_editor_property("const_b", float(b))
    else:
        _mat_connect(mel, b, b_pin, n, "B")
    return n


def _json_recipe_default(obj: object) -> str:
    """Serializes Unreal enum entries (e.g. MaterialShadingModel) deterministically for recipe digests."""
    if hasattr(obj, "name"):
        return str(obj.name)
    raise TypeError(f"Object of type {type(obj).__name__} is not JSON serializable in Dart material recipe")


def compute_dart_recipe_digest(version: str, recipe: dict[str, object]) -> str:
    """Computes a deterministic SHA256 digest of (version, recipe) so any parameter change busts cache."""
    canonical = json.dumps(
        (version, recipe),
        sort_keys=True,
        separators=(",", ":"),
        default=_json_recipe_default,
    )
    return hashlib.sha256(canonical.encode("utf-8")).hexdigest()


def build_dart_material_stamp(
    version: str,
    slot: str,
    recipe: dict[str, object],
    tex_key: str,
) -> str:
    """Builds the cache stamp string for M_Dart_<slot> including the full recipe JSON/SHA256 digest."""
    shading_model = recipe["shading_model"]
    shading_name = getattr(shading_model, "name", str(shading_model))
    recipe_digest = compute_dart_recipe_digest(version, recipe)
    return f"{version}|{slot}|{shading_name}|{recipe_digest}|{tex_key}"


def seed_dart_slot_material(
    package_path: str,
    slot: str,
    textures: dict[str, unreal.Texture2D],
    recipe: dict[str, object],
) -> unreal.Material:
    """Builds a bespoke UE5 shader for one M_Dart_* slot while preserving runtime PBR/flash/emissive parameters."""
    asset_name = f"M_Dart_{slot}"
    full_path = f"{package_path}/{asset_name}"
    shading_model: unreal.MaterialShadingModel = recipe["shading_model"]  # type: ignore[assignment]

    stamp_dir = os.path.join(unreal.Paths.project_intermediate_dir(), "DartMaterialStamps")
    os.makedirs(stamp_dir, exist_ok=True)
    stamp_path = os.path.join(stamp_dir, f"{asset_name}.stamp")
    tex_key = "|".join(f"{k}:{textures[k].get_path_name()}" for k in ("BC", "N", "ORM"))
    stamp_value = build_dart_material_stamp(DART_MAT_RECIPE_VERSION, slot, recipe, tex_key)

    if os.path.isfile(stamp_path) and ASSET_SUBSYSTEM.does_asset_exist(full_path):
        with open(stamp_path, "r", encoding="utf-8") as f:
            if f.read().strip() == stamp_value:
                existing = ASSET_SUBSYSTEM.load_asset(full_path)
                if (
                    isinstance(existing, unreal.Material)
                    and existing.get_editor_property("shading_model") == shading_model
                ):
                    return existing

    mat = load_or_create_material(package_path, asset_name)
    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    mat.set_editor_property("shading_model", shading_model)
    mat.set_editor_property("use_material_attributes", True)

    attrs = mel.create_material_expression(
        mat, unreal.MaterialExpressionMakeMaterialAttributes.static_class(), 120, 80
    )

    def tex_param(param: str, tex: unreal.Texture2D, sampler: unreal.MaterialSamplerType, x: int, y: int):
        node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D.static_class(), x, y)
        node.set_editor_property("parameter_name", unreal.Name(param))
        node.set_editor_property("texture", tex)
        node.set_editor_property("sampler_type", sampler)
        return node

    def vec_param(param: str, rgb: tuple[float, float, float], x: int, y: int):
        node = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter.static_class(), x, y)
        node.set_editor_property("parameter_name", unreal.Name(param))
        node.set_editor_property("default_value", unreal.LinearColor(r=rgb[0], g=rgb[1], b=rgb[2], a=1.0))
        return node

    def scalar_param(param: str, val: float, x: int, y: int):
        node = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), x, y)
        node.set_editor_property("parameter_name", unreal.Name(param))
        node.set_editor_property("default_value", float(val))
        return node

    bc = tex_param("BaseColorTex", textures["BC"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -1120, -340)
    orm = tex_param("ORMTex", textures["ORM"], unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -1120, 140)
    nrm = tex_param("NormalTex", textures["N"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -1120, 520)

    base_rgb: tuple[float, float, float] = recipe.get("base_color", (1.0, 1.0, 1.0))  # type: ignore[assignment]
    base_col = vec_param("BaseColor", base_rgb, -880, -340)
    base_tint = vec_param("BaseColorTint", (1.0, 1.0, 1.0), -880, -180)
    tint_mul = _mat_bin_op(mel, mat, unreal.MaterialExpressionMultiply, base_col, "RGB", base_tint, "RGB", -640, -280)
    bc_tinted = _mat_bin_op(mel, mat, unreal.MaterialExpressionMultiply, bc, "RGB", tint_mul, "", -440, -300)

    white_col = _mat_const3(mel, mat, (1.0, 1.0, 1.0), -640, -100)
    flash_alpha = scalar_param("HitFlashAlpha", 0.0, -640, 20)
    base_lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate.static_class(), -220, -220)
    _mat_connect(mel, bc_tinted, "", base_lerp, "A")
    _mat_connect(mel, white_col, "", base_lerp, "B")
    _mat_connect(mel, flash_alpha, "", base_lerp, "Alpha")
    _mat_connect(mel, base_lerp, "", attrs, "BaseColor")

    # Ambient Occlusion & Normal
    _mat_connect(mel, orm, "R", attrs, "AmbientOcclusion")
    _mat_connect(mel, nrm, "RGB", attrs, "Normal")

    # Roughness
    rough_expr: unreal.MaterialExpression = orm
    rough_pin = "G"
    rough_scale = recipe.get("roughness_scale")
    if isinstance(rough_scale, (int, float)):
        rough_expr = _mat_bin_op(
            mel, mat, unreal.MaterialExpressionMultiply, rough_expr, rough_pin, float(rough_scale), "", -720, 180
        )
        rough_pin = ""
    rough_range = recipe.get("roughness_range")
    if rough_range is not None:
        lo, hi = rough_range  # type: ignore[misc]
        rough_expr = _mat_clamp(mel, mat, rough_expr, rough_pin, float(lo), float(hi), -460, 180)
        rough_pin = ""
    _mat_connect(mel, rough_expr, rough_pin, attrs, "Roughness")

    # Metallic
    if "metallic_const" in recipe:
        metal_expr = _mat_const(mel, mat, float(recipe["metallic_const"]), -460, 320)  # type: ignore[arg-type]
        metal_pin = ""
    elif "metallic_min" in recipe:
        metal_expr = _mat_bin_op(
            mel, mat, unreal.MaterialExpressionMax, orm, "B", float(recipe["metallic_min"]), "", -460, 320  # type: ignore[arg-type]
        )
        metal_pin = ""
    else:
        metal_expr = orm
        metal_pin = "B"
    _mat_connect(mel, metal_expr, metal_pin, attrs, "Metallic")

    # Specular
    specular_val = float(recipe["specular"])  # type: ignore[arg-type]
    _mat_connect(mel, _mat_const(mel, mat, specular_val, -460, 420), "", attrs, "Specular")

    # Shading-model specific channels
    if shading_model == unreal.MaterialShadingModel.MSM_CLEAR_COAT:
        _mat_connect(
            mel,
            _mat_const(mel, mat, float(recipe["clear_coat"]), -460, 520),  # type: ignore[arg-type]
            "",
            attrs,
            "ClearCoat",
        )
        _mat_connect(
            mel,
            _mat_const(mel, mat, float(recipe["clear_coat_roughness"]), -460, 620),  # type: ignore[arg-type]
            "",
            attrs,
            "ClearCoatRoughness",
        )
    elif shading_model == unreal.MaterialShadingModel.MSM_SUBSURFACE:
        sss_rgb = recipe["subsurface_tint"]  # type: ignore[assignment]
        sss_col = _mat_bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            bc_tinted,
            "",
            _mat_const3(mel, mat, sss_rgb, -460, -480),  # type: ignore[arg-type]
            "",
            -220,
            -460,
        )
        _mat_connect(mel, sss_col, "", attrs, "SubsurfaceColor")
        _mat_connect(
            mel,
            _mat_const(mel, mat, float(recipe["subsurface_opacity"]), -220, -340),  # type: ignore[arg-type]
            "",
            attrs,
            "Opacity",
        )

    # Emissive
    em_col = vec_param("EmissiveColor", (0.0, 0.0, 0.0), -640, 720)
    em_str = scalar_param("EmissiveStrength", 0.0, -640, 880)
    em_mul = _mat_bin_op(mel, mat, unreal.MaterialExpressionMultiply, em_col, "RGB", em_str, "", -280, 780)
    _mat_connect(mel, em_mul, "", attrs, "EmissiveColor")

    _mat_connect_prop(mel, attrs, "", unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES)

    errs = list(mel.recompile_material(mat))
    if errs:
        raise RuntimeError(f"{asset_name} compile errors: {errs}")
    save_asset_checked(mat, full_path)
    with open(stamp_path, "w", encoding="utf-8") as f:
        f.write(stamp_value)
    return mat


def seed_dart_materials() -> list[unreal.Material]:
    pkg = "/Game/Characters/Dart/Materials"
    atlas = import_dart_textures()
    materials = [
        seed_dart_slot_material(pkg, slot, atlas, DART_MATERIAL_RECIPES[slot])
        for slot in DART_TEXTURE_SLOTS
    ]
    # Retire legacy per-slot textures now that all 6 M_Dart_* materials reference T_Dart_Atlas_*.
    for slot in DART_TEXTURE_SLOTS:
        for kind in ("BC", "N", "ORM"):
            legacy_path = f"{DART_TEXTURE_PACKAGE}/T_Dart_{slot}_{kind}"
            if ASSET_SUBSYSTEM.does_asset_exist(legacy_path):
                ASSET_SUBSYSTEM.delete_asset(legacy_path)
    return materials


def sha256_file(file_path: str) -> str:
    h = hashlib.sha256()
    with open(file_path, "rb") as f:
        while chunk := f.read(65536):
            h.update(chunk)
    return h.hexdigest()


def make_interchange_import_params(
    use_source_name: bool,
    build_nanite: bool = False,
    import_materials: bool = False,
) -> tuple[unreal.ImportAssetParameters, unreal.InterchangeGenericAssetsPipeline]:
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.set_editor_property("use_source_name_for_asset", use_source_name)
    mesh_pipeline = pipeline.get_editor_property("mesh_pipeline")
    mesh_pipeline.set_editor_property("create_physics_asset", False)
    mesh_pipeline.set_editor_property("build_nanite", build_nanite)
    mesh_pipeline.set_editor_property("collision", False)
    mat_pipeline = pipeline.get_editor_property("material_pipeline")
    mat_pipeline.set_editor_property("import_materials", import_materials)

    params = unreal.ImportAssetParameters()
    params.set_editor_property("is_automated", True)
    params.set_editor_property("replace_existing", True)
    params.set_editor_property("override_pipelines", [unreal.SoftObjectPath(pipeline.get_path_name())])
    return params, pipeline


def assign_materials_to_skeletal_mesh(
    skel_mesh: unreal.SkeletalMesh,
    slot_materials: list[unreal.Material],
    expected_slot_names: tuple[str, ...] = (),
) -> None:
    mats = list(skel_mesh.get_editor_property("materials"))
    if len(slot_materials) == 1:
        if not mats:
            slot = unreal.SkeletalMaterial()
            slot.set_editor_property("material_interface", slot_materials[0])
            slot.set_editor_property("material_slot_name", unreal.Name("Greybox"))
            mats = [slot]
        else:
            for slot in mats:
                slot.set_editor_property("material_interface", slot_materials[0])
    else:
        if len(mats) != len(slot_materials):
            raise RuntimeError(
                f"{skel_mesh.get_name()} imported {len(mats)} material slots, expected {len(slot_materials)}"
            )
        if expected_slot_names and len(expected_slot_names) != len(slot_materials):
            raise RuntimeError(
                f"{skel_mesh.get_name()} expected_slot_names count {len(expected_slot_names)} "
                f"does not match slot_materials count {len(slot_materials)}"
            )
        slot_name_to_mat = {
            slot_name: mat for slot_name, mat in zip(expected_slot_names, slot_materials)
        }
        assigned_summary = []
        assigned_mat_paths: set[str] = set()
        for idx, slot in enumerate(mats):
            raw_name = str(slot.get_editor_property("material_slot_name"))
            imported_name = str(slot.get_editor_property("imported_material_slot_name"))
            matched_mat = None
            for candidate_name in (raw_name, imported_name):
                if candidate_name in slot_name_to_mat:
                    matched_mat = slot_name_to_mat[candidate_name]
                    break
                for expected_name, mat in slot_name_to_mat.items():
                    if expected_name in candidate_name:
                        matched_mat = mat
                        break
                if matched_mat is not None:
                    break
            if matched_mat is None:
                matched_mat = slot_materials[idx]
            slot.set_editor_property("material_interface", matched_mat)
            assigned_mat_paths.add(matched_mat.get_path_name())
            assigned_summary.append(f"[{idx}] {raw_name} ({imported_name}) -> {matched_mat.get_name()}")
        if len(assigned_mat_paths) != len(slot_materials):
            raise RuntimeError(
                f"{skel_mesh.get_name()} assigned {len(assigned_mat_paths)} distinct materials, "
                f"expected {len(slot_materials)}: {'; '.join(assigned_summary)}"
            )
        unreal.log(f"{skel_mesh.get_name()} material slot mapping: " + "; ".join(assigned_summary))

    skel_mesh.set_editor_property("materials", mats)
    save_asset_checked(skel_mesh, skel_mesh.get_path_name())


def collect_character_assets(dest_dir: str, expected_mesh_name: str, expected_cues: list[str]) -> tuple[unreal.SkeletalMesh | None, dict[str, unreal.AnimSequence]]:
    asset_paths = ASSET_SUBSYSTEM.list_assets(dest_dir, recursive=False, include_folder=False)
    found_mesh: unreal.SkeletalMesh | None = None
    found_anims: dict[str, unreal.AnimSequence] = {}
    for asset_path in asset_paths:
        obj = ASSET_SUBSYSTEM.load_asset(asset_path)
        if isinstance(obj, unreal.SkeletalMesh):
            if obj.get_name() == expected_mesh_name or found_mesh is None:
                found_mesh = obj
        elif isinstance(obj, unreal.AnimSequence):
            name = obj.get_name()
            for cue in expected_cues:
                if name == f"Anim_{cue}" or name.endswith(f"_Anim_{cue}"):
                    found_anims[cue] = obj
    return found_mesh, found_anims


def _delete_top_level_assets(dest_dir: str) -> None:
    if not ASSET_SUBSYSTEM.does_directory_exist(dest_dir):
        return
    for asset_path in ASSET_SUBSYSTEM.list_assets(dest_dir, recursive=False, include_folder=False):
        ASSET_SUBSYSTEM.delete_asset(asset_path)


def _delete_top_level_materials(dest_dir: str) -> None:
    if not ASSET_SUBSYSTEM.does_directory_exist(dest_dir):
        return
    for asset_path in ASSET_SUBSYSTEM.list_assets(dest_dir, recursive=False, include_folder=False):
        obj = ASSET_SUBSYSTEM.load_asset(asset_path)
        if isinstance(obj, unreal.MaterialInterface):
            ASSET_SUBSYSTEM.delete_asset(asset_path)


def import_character_pack(
    archetype: str,
    glb_path: str,
    expected_cues: list[str],
    slot_materials: list[unreal.Material],
    expected_slot_names: tuple[str, ...] = (),
    optional_cues: tuple[str, ...] = (),
    recipe_version: str = "",
) -> tuple[unreal.SkeletalMesh, dict[str, unreal.AnimSequence]]:
    dest_dir = f"/Game/Characters/{archetype}"
    expected_mesh_name = f"SKM_{archetype}"
    stamp_dir = os.path.join(unreal.Paths.project_intermediate_dir(), "SkeletalSeed")
    os.makedirs(stamp_dir, exist_ok=True)
    stamp_path = os.path.join(stamp_dir, f"{archetype}.pack.sha256")
    legacy_content_stamp = f"{glb_path}.sha256"
    if glb_path.startswith(os.path.normpath(os.path.join(SCRIPT_DIR, ".."))) and os.path.isfile(legacy_content_stamp):
        os.remove(legacy_content_stamp)
    digest = sha256_file(glb_path)
    slot_names = ",".join(m.get_name() for m in slot_materials)
    cue_tag = ",".join(expected_cues)
    opt_tag = ",".join(optional_cues)
    stamp_value = "|".join(
        part for part in (digest, slot_names, cue_tag, opt_tag, recipe_version) if part
    )
    all_scan_cues = list(expected_cues) + list(optional_cues)

    cached_ok = False
    if os.path.isfile(stamp_path):
        with open(stamp_path, "r", encoding="utf-8") as f:
            if f.read().strip() == stamp_value:
                cached_mesh, cached_anims = collect_character_assets(dest_dir, expected_mesh_name, all_scan_cues)
                if (
                    cached_mesh is not None
                    and cached_mesh.get_name() == expected_mesh_name
                    and all(c in cached_anims for c in expected_cues)
                ):
                    cached_ok = True
                    return cached_mesh, cached_anims

    if not cached_ok and ASSET_SUBSYSTEM.does_directory_exist(dest_dir):
        _delete_top_level_assets(dest_dir)

    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    source_data = unreal.InterchangeManager.create_source_data(glb_path)
    params, _keep_pipeline_alive = make_interchange_import_params(use_source_name=False, import_materials=False)
    imported_objects = manager.import_asset(dest_dir, source_data, params)
    if not imported_objects:
        raise RuntimeError(f"Interchange failed importing character {glb_path} into {dest_dir}")

    skel_mesh, anims = collect_character_assets(dest_dir, expected_mesh_name, all_scan_cues)
    if skel_mesh is None:
        raise RuntimeError(f"No SkeletalMesh imported for {archetype} in {dest_dir}")

    # Fallback: if Interchange with import_materials=False collapses multi-slot SkeletalMesh materials,
    # re-import with import_materials=True so all skeletal material slots are preserved, then remove temp materials.
    imported_temp_materials = False
    if len(slot_materials) > 1 and len(list(skel_mesh.get_editor_property("materials"))) < len(slot_materials):
        unreal.log(
            f"{archetype} import_materials=False produced "
            f"{len(list(skel_mesh.get_editor_property('materials')))} slots (< {len(slot_materials)}); "
            f"re-importing with import_materials=True"
        )
        _delete_top_level_assets(dest_dir)
        params, _keep_pipeline_alive = make_interchange_import_params(use_source_name=False, import_materials=True)
        imported_objects = manager.import_asset(dest_dir, source_data, params)
        if not imported_objects:
            raise RuntimeError(f"Interchange failed re-importing multi-slot character {glb_path} into {dest_dir}")
        imported_temp_materials = True
        skel_mesh, anims = collect_character_assets(dest_dir, expected_mesh_name, all_scan_cues)
        if skel_mesh is None:
            raise RuntimeError(f"No SkeletalMesh re-imported for {archetype} in {dest_dir}")

    for obj in imported_objects:
        if obj is not None and not isinstance(obj, unreal.MaterialInterface):
            save_asset_checked(obj, obj.get_path_name())

    desired_mesh_path = f"{dest_dir}/{expected_mesh_name}"
    if skel_mesh.get_name() != expected_mesh_name:
        current_path = skel_mesh.get_path_name().split(".")[0]
        if not ASSET_SUBSYSTEM.rename_asset(current_path, desired_mesh_path):
            raise RuntimeError(f"Failed renaming {current_path} -> {desired_mesh_path}")
        skel_mesh = ASSET_SUBSYSTEM.load_asset(desired_mesh_path)

    assign_materials_to_skeletal_mesh(skel_mesh, slot_materials, expected_slot_names)
    if imported_temp_materials:
        _delete_top_level_materials(dest_dir)

    missing = [c for c in expected_cues if c not in anims]
    if missing:
        raise RuntimeError(f"Missing imported clips for {archetype}: {missing}")

    with open(stamp_path, "w", encoding="utf-8") as f:
        f.write(stamp_value)
    return skel_mesh, anims


def import_weapon_mesh(weapon_name: str, glb_path: str, weapon_mat: unreal.Material) -> unreal.StaticMesh:
    dest_dir = "/Game/Weapons"
    full_path = f"{dest_dir}/{weapon_name}"
    stamp_path = f"{glb_path}.sha256"
    digest = f"{sha256_file(glb_path)}|{weapon_mat.get_path_name()}"

    if os.path.isfile(stamp_path) and ASSET_SUBSYSTEM.does_asset_exist(full_path):
        with open(stamp_path, "r", encoding="utf-8") as f:
            if f.read().strip() == digest:
                existing = ASSET_SUBSYSTEM.load_asset(full_path)
                if isinstance(existing, unreal.StaticMesh):
                    return existing

    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    source_data = unreal.InterchangeManager.create_source_data(glb_path)
    params, _keep_pipeline_alive = make_interchange_import_params(use_source_name=True)
    imported_objects = manager.import_asset(dest_dir, source_data, params)
    if not imported_objects:
        raise RuntimeError(f"Interchange failed importing weapon {glb_path}")

    weapon_mesh = None
    for obj in imported_objects:
        if isinstance(obj, unreal.StaticMesh):
            weapon_mesh = obj
            break
    if weapon_mesh is None:
        raise RuntimeError(f"No StaticMesh imported for {weapon_name}")

    weapon_mesh.set_material(0, weapon_mat)
    save_asset_checked(weapon_mesh, full_path)
    with open(stamp_path, "w", encoding="utf-8") as f:
        f.write(digest)
    return weapon_mesh


def seed_anim_sets_and_weapons(
    greybox_mat: unreal.Material,
    dart_materials: list[unreal.Material],
    broadblade_mat: unreal.Material | None = None,
) -> tuple[dict[str, unreal.CombatantAnimSet], dict[str, unreal.StaticMesh]]:
    seed_dir = os.path.join(unreal.Paths.project_intermediate_dir(), "SkeletalSeed")
    glb_paths = synth_battle_skeletal.generate_all(seed_dir)
    dart_ue5_glb = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "SourceArt", "Dart", "Dart_UE5.glb"))
    if os.path.isfile(dart_ue5_glb):
        unreal.log(f"Using native Rodin 90-bone UE5 Manny pack for Dart: {dart_ue5_glb}")
        glb_paths["Dart"] = dart_ue5_glb

    dart_field_cues = tuple(synth_battle_skeletal.DART_FIELD_CUES)
    archetype_specs: list[tuple[str, list[str], list[unreal.Material], tuple[str, ...], tuple[str, ...], str]] = [
        ("Humanoid", synth_battle_skeletal.HUMANOID_CUES, [greybox_mat], (), (), ""),
        ("Dart", synth_battle_skeletal.DART_BATTLE_CUES, dart_materials, synth_battle_skeletal.DART_MATERIAL_SLOTS, dart_field_cues, DART_MAT_RECIPE_VERSION),
        ("Brute", synth_battle_skeletal.BRUTE_CUES, [greybox_mat], (), (), ""),
        ("Wisp", synth_battle_skeletal.WISP_CUES, [greybox_mat], (), (), ""),
    ]
    anim_sets: dict[str, unreal.CombatantAnimSet] = {}
    for archetype, cues, slot_mats, slot_names, opt_cues, recipe_ver in archetype_specs:
        skel_mesh, clips = import_character_pack(
            archetype,
            glb_paths[archetype],
            cues,
            slot_mats,
            slot_names,
            opt_cues,
            recipe_ver,
        )
        anim_set = load_or_create_data_asset(
            "/Game/Battle/AnimSets",
            f"DA_AnimSet_{archetype}",
            unreal.CombatantAnimSet,
        )
        anim_set.set_skeletal_mesh(skel_mesh)
        for cue_name, clip in clips.items():
            if cue_name not in CUE_NAME_TO_ENUM:
                continue
            impact = synth_battle_skeletal.IMPACT_NORMALIZED_TIMES.get(cue_name, 0.45)
            anim_set.set_clip(CUE_NAME_TO_ENUM[cue_name], clip, impact)
        if opt_cues and any(c in clips for c in opt_cues):
            anim_set.set_field_clips(
                clips.get("FieldIdle"),
                clips.get("FieldWalk"),
                clips.get("FieldRun"),
                clips.get("FieldIdleFidget"),
            )
            unreal.log(
                f"{archetype} wired Field exploration clips: "
                f"idle={clips.get('FieldIdle') is not None}, "
                f"fidget={clips.get('FieldIdleFidget') is not None}, "
                f"walk={clips.get('FieldWalk') is not None}, "
                f"run={clips.get('FieldRun') is not None}"
            )
        save_asset_checked(anim_set, f"/Game/Battle/AnimSets/DA_AnimSet_{archetype}")
        anim_sets[archetype] = anim_set

    weapons: dict[str, unreal.StaticMesh] = {}
    for weapon_name in ("SM_Weapon_Broadblade", "SM_Weapon_RapierLance", "SM_Weapon_Warhammer"):
        mat = broadblade_mat if (weapon_name == "SM_Weapon_Broadblade" and broadblade_mat is not None) else greybox_mat
        weapons[weapon_name] = import_weapon_mesh(weapon_name, glb_paths[weapon_name], mat)

    return anim_sets, weapons


def import_arena_mesh(
    mesh_name: str,
    glb_path: str,
    slot_materials: list[unreal.Material],
    use_complex_as_simple: bool = False,
) -> unreal.StaticMesh:
    dest_dir = "/Game/Environment/AstralSanctum"
    full_path = f"{dest_dir}/{mesh_name}"
    stamp_path = f"{glb_path}.sha256"
    digest = sha256_file(glb_path)
    slot_names = ",".join(m.get_name() for m in slot_materials)
    stamp_value = f"{digest}:{slot_names}:complex" if use_complex_as_simple else f"{digest}:{slot_names}"

    if os.path.isfile(stamp_path) and ASSET_SUBSYSTEM.does_asset_exist(full_path):
        with open(stamp_path, "r", encoding="utf-8") as f:
            if f.read().strip() == stamp_value:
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

    if use_complex_as_simple:
        body_setup = arena_mesh.get_editor_property("body_setup")
        if body_setup is None:
            raise RuntimeError(f"{mesh_name} has no body_setup for CTF_USE_COMPLEX_AS_SIMPLE")
        body_setup.set_editor_property(
            "collision_trace_flag",
            unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE,
        )

    save_asset_checked(arena_mesh, full_path)
    with open(stamp_path, "w", encoding="utf-8") as f:
        f.write(stamp_value)
    return arena_mesh


def seed_arena_environment(arena_mats: dict[str, unreal.Material] | None = None) -> unreal.BattleArenaTheme:
    if arena_mats is None:
        arena_mats = seed_arena_materials()
    seed_dir = os.path.join(unreal.Paths.project_intermediate_dir(), "ArenaSeed")
    glb_paths = synth_battle_arena.generate_all(seed_dir)

    stone = arena_mats["M_Arena_Stone"]
    trim = arena_mats["M_Arena_TrimGold"]
    rune = arena_mats["M_Arena_RuneEmissive"]

    slot_recipes: dict[str, tuple[list[unreal.Material], bool]] = {
        "SM_Arena_Dais": ([stone], True),
        "SM_Arena_RuneRing": ([rune], False),
        "SM_Arena_Column": ([stone], False),
        "SM_Arena_BrokenArch": ([trim], False),
        "SM_Arena_Balustrade": ([stone], True),
        "SM_Arena_Brazier": ([stone, rune], False),
        "SM_Arena_Monolith": ([stone, rune], False),
    }
    meshes: dict[str, unreal.StaticMesh] = {}
    for key in synth_battle_arena.ARENA_MESH_KEYS:
        slot_mats, use_complex = slot_recipes[key]
        meshes[key] = import_arena_mesh(
            key,
            glb_paths[key],
            slot_mats,
            use_complex_as_simple=use_complex,
        )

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


def seed_field_props(arena_mats: dict[str, unreal.Material]) -> dict[str, unreal.StaticMesh]:
    seed_dir = os.path.join(unreal.Paths.project_intermediate_dir(), "FieldSeed")
    glb_paths = synth_field_props.generate_all(seed_dir)

    stone = arena_mats["M_Arena_Stone"]
    trim = arena_mats["M_Arena_TrimGold"]
    rune = arena_mats["M_Arena_RuneEmissive"]

    slot_recipes: dict[str, tuple[list[unreal.Material], bool]] = {
        "SM_Field_Walkway": ([stone, trim], True),
        "SM_Field_Staircase": ([stone, trim], True),
        "SM_Field_Reliquary": ([stone, rune], True),
        "SM_Field_ThreatSigil": ([rune], False),
    }
    meshes: dict[str, unreal.StaticMesh] = {}
    for key in synth_field_props.FIELD_MESH_KEYS:
        slot_mats, use_complex = slot_recipes[key]
        meshes[key] = import_arena_mesh(
            key,
            glb_paths[key],
            slot_mats,
            use_complex_as_simple=use_complex,
        )
    return meshes


def seed_ascend_sequences() -> dict[str, unreal.LevelSequence]:
    pkg = "/Game/Cinematics"
    specs = [
        ("LS_Ascend_Default", unreal.BattleAscendCameraProfile.DEFAULT),
        ("LS_Ascend_Dart", unreal.BattleAscendCameraProfile.DART),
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


def seed_arena_map() -> None:
    map_path = "/Game/Maps/L_BattleArena"
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is None:
        raise RuntimeError("Failed to create blank map for L_BattleArena")
    world.get_world_settings().set_editor_property(
        "default_game_mode",
        unreal.AscendantBattleGameMode.static_class(),
    )
    # If L_BattleArena was previously saved (or loaded as EditorStartupMap before new_blank_map),
    # delete the old package now that the editor world points at the new untitled world.
    if ASSET_SUBSYSTEM.does_asset_exist(map_path):
        if not ASSET_SUBSYSTEM.delete_asset(map_path):
            raise RuntimeError(f"Failed to replace existing map {map_path}")
    if not unreal.EditorLoadingAndSavingUtils.save_map(world, map_path):
        raise RuntimeError(f"Failed to save map {map_path}")


def seed_field_map() -> None:
    map_path = "/Game/Maps/L_SanctumApproach"
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is None:
        raise RuntimeError("Failed to create blank map for L_SanctumApproach")
    world.get_world_settings().set_editor_property(
        "default_game_mode",
        unreal.AscendantFieldGameMode.static_class(),
    )
    if ASSET_SUBSYSTEM.does_asset_exist(map_path):
        if not ASSET_SUBSYSTEM.delete_asset(map_path):
            raise RuntimeError(f"Failed to replace existing map {map_path}")
    if not unreal.EditorLoadingAndSavingUtils.save_map(world, map_path):
        raise RuntimeError(f"Failed to save map {map_path}")


def main() -> None:
    greybox_mat = seed_greybox_material()
    dart_materials = seed_dart_materials()
    broadblade_mat = seed_broadblade_material()
    anim_sets, weapons = seed_anim_sets_and_weapons(greybox_mat, dart_materials, broadblade_mat)

    # Dart's 7 Canonical Legend of Dragoon Additions (Lv 1, 2, 4, 6, 8, 9, 10)
    double_slash = seed_chain_strike(
        "DA_Chain_DoubleSlash",
        "DoubleSlash",
        "Double Slash",
        [
            (0.85, 0.055, 0.130, 0.90, 15, "SlashA"),
            (1.45, 0.055, 0.130, 1.12, 20, "StrikeFinisher"),
        ],
    )
    volcano = seed_chain_strike(
        "DA_Chain_Volcano",
        "Volcano",
        "Volcano",
        [
            (0.82, 0.050, 0.115, 0.55, 8, "SlashA"),
            (1.32, 0.050, 0.115, 0.60, 8, "SlashUppercut"),
            (1.84, 0.045, 0.110, 0.65, 9, "SlashSpin"),
            (2.40, 0.045, 0.110, 0.70, 11, "SlashLeapSlam"),
        ],
    )
    burning_rush = seed_chain_strike(
        "DA_Chain_BurningRush",
        "BurningRush",
        "Burning Rush",
        [
            (0.80, 0.045, 0.105, 0.75, 14, "SlashThrust"),
            (1.26, 0.045, 0.105, 0.80, 16, "SlashB"),
            (1.76, 0.045, 0.105, 0.85, 18, "SlashThrust"),
        ],
    )
    crush_dance = seed_chain_strike(
        "DA_Chain_CrushDance",
        "CrushDance",
        "Crush Dance",
        [
            (0.80, 0.045, 0.105, 0.45, 15, "SlashA"),
            (1.26, 0.045, 0.100, 0.50, 16, "SlashKick"),
            (1.72, 0.042, 0.100, 0.52, 16, "SlashSpin"),
            (2.20, 0.042, 0.100, 0.54, 18, "SlashB"),
            (2.72, 0.040, 0.100, 0.64, 20, "SlashLeapSlam"),
        ],
    )
    madness_hero = seed_chain_strike(
        "DA_Chain_MadnessHero",
        "MadnessHero",
        "Madness Hero",
        [
            (0.78, 0.042, 0.095, 0.28, 20, "SlashThrust"),
            (1.18, 0.042, 0.095, 0.30, 22, "SlashA"),
            (1.58, 0.040, 0.095, 0.30, 22, "SlashB"),
            (1.98, 0.040, 0.095, 0.32, 24, "SlashThrust"),
            (2.40, 0.040, 0.095, 0.34, 25, "SlashUppercut"),
            (2.86, 0.038, 0.095, 0.36, 27, "StrikeFinisher"),
        ],
    )
    moon_strike = seed_chain_strike(
        "DA_Chain_MoonStrike",
        "MoonStrike",
        "Moon Strike",
        [
            (0.76, 0.040, 0.092, 0.44, 4, "SlashA"),
            (1.15, 0.040, 0.092, 0.46, 4, "SlashB"),
            (1.54, 0.040, 0.092, 0.48, 5, "SlashUppercut"),
            (1.94, 0.038, 0.090, 0.50, 5, "SlashSpin"),
            (2.36, 0.038, 0.090, 0.52, 5, "SlashLeapSlam"),
            (2.78, 0.038, 0.090, 0.54, 6, "SlashKick"),
            (3.24, 0.036, 0.090, 0.56, 6, "StrikeFinisher"),
        ],
    )
    blazing_dynamo = seed_chain_strike(
        "DA_Chain_BlazingDynamo",
        "BlazingDynamo",
        "Blazing Dynamo",
        [
            (0.75, 0.038, 0.088, 0.48, 12, "SlashA"),
            (1.12, 0.038, 0.088, 0.50, 12, "SlashThrust"),
            (1.49, 0.038, 0.088, 0.52, 13, "SlashB"),
            (1.86, 0.036, 0.086, 0.54, 14, "SlashUppercut"),
            (2.24, 0.036, 0.086, 0.56, 15, "SlashSpin"),
            (2.62, 0.036, 0.086, 0.58, 16, "SlashKick"),
            (3.02, 0.035, 0.086, 0.62, 18, "SlashSpin"),
            (3.46, 0.035, 0.086, 0.70, 20, "SlashLeapSlam"),
        ],
    )
    dart_additions = [
        double_slash,
        volcano,
        burning_rush,
        crush_dance,
        madness_hero,
        moon_strike,
        blazing_dynamo,
    ]

    # Iselle Chain Strikes (4, 5, 6 quick beats)
    needle_dance = seed_chain_strike(
        "DA_Chain_NeedleDance",
        "NeedleDance",
        "Needle Dance",
        [
            (0.80, 0.045, 0.10, 0.75, 6),
            (1.22, 0.045, 0.10, 0.80, 6),
            (1.64, 0.045, 0.10, 0.85, 6),
            (2.08, 0.04, 0.10, 1.00, 8),
        ],
    )
    gale_thread = seed_chain_strike(
        "DA_Chain_GaleThread",
        "GaleThread",
        "Gale Thread",
        [
            (0.80, 0.045, 0.10, 0.70, 6),
            (1.22, 0.045, 0.10, 0.75, 6),
            (1.64, 0.04, 0.10, 0.80, 6),
            (2.06, 0.04, 0.10, 0.85, 7),
            (2.52, 0.04, 0.10, 1.05, 8),
        ],
    )
    aether_spiral = seed_chain_strike(
        "DA_Chain_AetherSpiral",
        "AetherSpiral",
        "Aether Spiral",
        [
            (0.78, 0.045, 0.10, 0.68, 5),
            (1.16, 0.045, 0.10, 0.72, 5),
            (1.54, 0.040, 0.10, 0.76, 6),
            (1.92, 0.040, 0.095, 0.82, 6),
            (2.30, 0.040, 0.095, 0.90, 7),
            (2.72, 0.040, 0.095, 1.12, 9),
        ],
    )

    # Brannoc Chain Strikes (2, 3, 4 heavy beats with wide windows)
    anvil_drop = seed_chain_strike(
        "DA_Chain_AnvilDrop",
        "AnvilDrop",
        "Anvil Drop",
        [
            (0.95, 0.06, 0.13, 1.15, 12),
            (1.65, 0.055, 0.13, 1.40, 14),
        ],
    )
    quarry_breaker = seed_chain_strike(
        "DA_Chain_QuarryBreaker",
        "QuarryBreaker",
        "Quarry Breaker",
        [
            (0.95, 0.06, 0.14, 0.95, 10),
            (1.60, 0.06, 0.14, 1.05, 10),
            (2.30, 0.055, 0.13, 1.30, 12),
        ],
    )
    titan_sunder = seed_chain_strike(
        "DA_Chain_TitanSunder",
        "TitanSunder",
        "Titan Sunder",
        [
            (0.92, 0.055, 0.13, 0.90, 9),
            (1.52, 0.055, 0.13, 1.00, 9),
            (2.12, 0.050, 0.12, 1.15, 10),
            (2.76, 0.050, 0.12, 1.45, 12),
        ],
    )

    # Ascended Spells (2 per hero: Lv 1 & Lv 3)
    cinder_flare = seed_spell(
        "DA_Spell_CinderFlare",
        "CinderFlare",
        "Cinder Flare",
        "Sears one foe with Ember fire and inflicts Burn for 2 turns.",
        unreal.BattleElementType.EMBER,
        unreal.BattleSpellTargetType.SINGLE_ENEMY,
        20,
        1.85,
        0,
        unreal.BattleStatusType.BURN,
        2,
    )
    solar_tempest = seed_spell(
        "DA_Spell_SolarTempest",
        "SolarTempest",
        "Solar Tempest",
        "Engulfs all foes in a blazing Ember storm.",
        unreal.BattleElementType.EMBER,
        unreal.BattleSpellTargetType.ALL_ENEMIES,
        35,
        1.55,
        0,
        unreal.BattleStatusType.NONE,
        2,
    )
    zephyr_mend = seed_spell(
        "DA_Spell_ZephyrMend",
        "ZephyrMend",
        "Zephyr Mend",
        "Restores 170 HP to all allies and grants Haste for 2 turns.",
        unreal.BattleElementType.GALE,
        unreal.BattleSpellTargetType.ALL_ALLIES,
        20,
        0.0,
        170,
        unreal.BattleStatusType.HASTE,
        2,
    )
    tempest_lance = seed_spell(
        "DA_Spell_TempestLance",
        "TempestLance",
        "Tempest Lance",
        "Pierces one foe with a Gale spear and inflicts Sunder for 2 turns.",
        unreal.BattleElementType.GALE,
        unreal.BattleSpellTargetType.SINGLE_ENEMY,
        35,
        2.00,
        0,
        unreal.BattleStatusType.SUNDER,
        2,
    )
    earthen_aegis = seed_spell(
        "DA_Spell_EarthenAegis",
        "EarthenAegis",
        "Earthen Aegis",
        "Restores 90 HP to all allies and raises Barrier for 2 turns.",
        unreal.BattleElementType.STONE,
        unreal.BattleSpellTargetType.ALL_ALLIES,
        20,
        0.0,
        90,
        unreal.BattleStatusType.BARRIER,
        2,
    )
    tectonic_shatter = seed_spell(
        "DA_Spell_TectonicShatter",
        "TectonicShatter",
        "Tectonic Shatter",
        "Crushes all foes beneath Stone tremors and inflicts Sunder for 2 turns.",
        unreal.BattleElementType.STONE,
        unreal.BattleSpellTargetType.ALL_ENEMIES,
        35,
        1.65,
        0,
        unreal.BattleStatusType.SUNDER,
        2,
    )

    # Heroes: Dart (6-slot Lumen PBR, Ember), Iselle (teal, Gale), Brannoc (ochre, Stone)
    dart = seed_hero(
        "DA_Hero_Dart",
        "Dart",
        "Dart",
        (420, 46, 18, 11),
        dart_additions,
        make_dial(1.2, [(0.20, 0.30), (0.65, 0.75)], 5, 0.85),
        make_visual(unreal.GreyboxShape.HUMANOID, (0.82, 0.25, 0.20), 1.0),
        60,
        unreal.BattleElementType.EMBER,
        [cinder_flare, solar_tempest],
    )
    iselle = seed_hero(
        "DA_Hero_Iselle",
        "Iselle",
        "Iselle",
        (330, 38, 12, 15),
        [needle_dance, gale_thread, aether_spiral],
        make_dial(1.0, [(0.15, 0.24), (0.48, 0.57), (0.80, 0.89)], 6, 0.80),
        make_visual(unreal.GreyboxShape.HUMANOID, (0.16, 0.68, 0.66), 0.96),
        80,
        unreal.BattleElementType.GALE,
        [zephyr_mend, tempest_lance],
    )
    brannoc = seed_hero(
        "DA_Hero_Brannoc",
        "Brannoc",
        "Brannoc",
        (520, 58, 24, 7),
        [anvil_drop, quarry_breaker, titan_sunder],
        make_dial(1.4, [(0.22, 0.34), (0.68, 0.80)], 4, 0.95),
        make_visual(unreal.GreyboxShape.HUMANOID, (0.80, 0.58, 0.20), 1.12),
        55,
        unreal.BattleElementType.STONE,
        [earthen_aegis, tectonic_shatter],
    )

    # Enemies: Prologue (Tier 1)
    husk_sentry = seed_enemy(
        "DA_Enemy_HuskSentry",
        "HuskSentry",
        "Husk Sentry",
        (380, 34, 10, 9),
        (1.0, 0.0, 0.0, 0.0),
        40,
        make_visual(unreal.GreyboxShape.HUMANOID, (0.36, 0.48, 0.34), 1.0),
        unreal.BattleElementType.GALE,
        unreal.BattleStatusType.NONE,
    )
    ironhide_brute = seed_enemy(
        "DA_Enemy_IronhideBrute",
        "IronhideBrute",
        "Ironhide Brute",
        (720, 52, 22, 5),
        (0.50, 0.35, 0.15, 0.0),
        90,
        make_visual(unreal.GreyboxShape.BRUTE, (0.62, 0.30, 0.18), 1.18),
        unreal.BattleElementType.STONE,
        unreal.BattleStatusType.NONE,
    )
    mirror_wisp = seed_enemy(
        "DA_Enemy_MirrorWisp",
        "MirrorWisp",
        "Mirror Wisp",
        (300, 40, 8, 13),
        (0.80, 0.0, 0.20, 0.25),
        70,
        make_visual(unreal.GreyboxShape.WISP, (0.58, 0.28, 0.82), 1.0),
        unreal.BattleElementType.ASTRAL,
        unreal.BattleStatusType.NONE,
    )

    # Enemies: Escalating Sanctum Variants (Tier 2 & Tier 3)
    ashen_halberdier = seed_enemy(
        "DA_Enemy_AshenHalberdier",
        "AshenHalberdier",
        "Ashen Halberdier",
        (460, 42, 15, 11),
        (0.70, 0.30, 0.0, 0.15),
        95,
        make_visual(unreal.GreyboxShape.HUMANOID, (0.48, 0.50, 0.58), 1.04),
        unreal.BattleElementType.EMBER,
        unreal.BattleStatusType.BURN,
    )
    obsidian_juggernaut = seed_enemy(
        "DA_Enemy_ObsidianJuggernaut",
        "ObsidianJuggernaut",
        "Obsidian Juggernaut",
        (960, 62, 28, 6),
        (0.40, 0.45, 0.15, 0.0),
        130,
        make_visual(unreal.GreyboxShape.BRUTE, (0.24, 0.22, 0.30), 1.24),
        unreal.BattleElementType.STONE,
        unreal.BattleStatusType.SUNDER,
    )
    astral_archon = seed_enemy(
        "DA_Enemy_AstralArchon",
        "AstralArchon",
        "Astral Archon",
        (780, 68, 22, 14),
        (0.45, 0.35, 0.20, 0.30),
        260,
        make_visual(unreal.GreyboxShape.WISP, (0.92, 0.72, 0.28), 1.18),
        unreal.BattleElementType.ASTRAL,
        unreal.BattleStatusType.SUNDER,
    )
    eclipse_wisp = seed_enemy(
        "DA_Enemy_EclipseWisp",
        "EclipseWisp",
        "Eclipse Wisp",
        (440, 52, 14, 16),
        (0.65, 0.15, 0.20, 0.25),
        130,
        make_visual(unreal.GreyboxShape.WISP, (0.32, 0.18, 0.56), 1.06),
        unreal.BattleElementType.ECLIPSE,
        unreal.BattleStatusType.BURN,
    )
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

    ascend_seqs = seed_ascend_sequences()
    arena_mats = seed_arena_materials()
    arena_theme = seed_arena_environment(arena_mats)
    seed_field_props(arena_mats)

    weapon_socket = unreal.Name("weapon_r")
    weapon_transform = unreal.Transform()
    dart.set_visual_anim_set(anim_sets["Dart"])
    dart.set_visual_use_authored_mesh_materials(True)
    dart.set_visual_weapon(
        weapons["SM_Weapon_Broadblade"],
        weapon_socket,
        weapon_transform,
        unreal.LinearColor(r=0.86, g=0.88, b=0.94, a=1.0),
    )
    dart.set_ascend_sequence_override(ascend_seqs["LS_Ascend_Dart"])
    save_asset_checked(dart, "/Game/Battle/Heroes/DA_Hero_Dart")

    iselle.set_visual_anim_set(anim_sets["Humanoid"])
    iselle.set_visual_weapon(
        weapons["SM_Weapon_RapierLance"],
        weapon_socket,
        weapon_transform,
        unreal.LinearColor(r=0.76, g=0.92, b=0.94, a=1.0),
    )
    iselle.set_ascend_sequence_override(ascend_seqs["LS_Ascend_Iselle"])
    save_asset_checked(iselle, "/Game/Battle/Heroes/DA_Hero_Iselle")

    brannoc.set_visual_anim_set(anim_sets["Humanoid"])
    brannoc.set_visual_weapon(
        weapons["SM_Weapon_Warhammer"],
        weapon_socket,
        weapon_transform,
        unreal.LinearColor(r=0.78, g=0.72, b=0.58, a=1.0),
    )
    brannoc.set_ascend_sequence_override(ascend_seqs["LS_Ascend_Brannoc"])
    save_asset_checked(brannoc, "/Game/Battle/Heroes/DA_Hero_Brannoc")

    husk_sentry.set_visual_anim_set(anim_sets["Humanoid"])
    save_asset_checked(husk_sentry, "/Game/Battle/Enemies/DA_Enemy_HuskSentry")

    ironhide_brute.set_visual_anim_set(anim_sets["Brute"])
    save_asset_checked(ironhide_brute, "/Game/Battle/Enemies/DA_Enemy_IronhideBrute")

    mirror_wisp.set_visual_anim_set(anim_sets["Wisp"])
    save_asset_checked(mirror_wisp, "/Game/Battle/Enemies/DA_Enemy_MirrorWisp")

    ashen_halberdier.set_visual_anim_set(anim_sets["Humanoid"])
    ashen_halberdier.set_visual_weapon(
        weapons["SM_Weapon_RapierLance"],
        weapon_socket,
        weapon_transform,
        unreal.LinearColor(r=0.70, g=0.74, b=0.82, a=1.0),
    )
    save_asset_checked(ashen_halberdier, "/Game/Battle/Enemies/DA_Enemy_AshenHalberdier")

    obsidian_juggernaut.set_visual_anim_set(anim_sets["Brute"])
    save_asset_checked(obsidian_juggernaut, "/Game/Battle/Enemies/DA_Enemy_ObsidianJuggernaut")

    astral_archon.set_visual_anim_set(anim_sets["Wisp"])
    save_asset_checked(astral_archon, "/Game/Battle/Enemies/DA_Enemy_AstralArchon")

    eclipse_wisp.set_visual_anim_set(anim_sets["Wisp"])
    save_asset_checked(eclipse_wisp, "/Game/Battle/Enemies/DA_Enemy_EclipseWisp")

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

    # Audio, Niagara VFX & Juice Theme
    waves = seed_audio_waves()
    vfx = seed_vfx_systems()
    juice_theme = seed_juice_theme(waves, vfx, ascend_seqs["LS_Ascend_Default"])

    # Escalating Sanctum Encounters (200 XP / 320 XP / 520 XP / 900 XP Boss Finale)
    encounter = seed_encounter(
        "DA_Encounter_Prologue",
        [dart, iselle, brannoc],
        [husk_sentry, ironhide_brute, mirror_wisp],
        juice_theme,
        arena_theme,
    )
    encounter_wardens = seed_encounter(
        "DA_Encounter_SanctumWardens",
        [dart, iselle, brannoc],
        [ashen_halberdier, obsidian_juggernaut, ashen_halberdier],
        juice_theme,
        arena_theme,
    )
    encounter_vanguard = seed_encounter(
        "DA_Encounter_AstralVanguard",
        [dart, iselle, brannoc],
        [obsidian_juggernaut, astral_archon, eclipse_wisp],
        juice_theme,
        arena_theme,
    )
    encounter_sovereign = seed_encounter(
        "DA_Encounter_SanctumSovereign",
        [dart, iselle, brannoc],
        [sanctum_sovereign],
        juice_theme,
        arena_theme,
    )

    # Consumable Items (6 total)
    sunleaf_tonic = seed_item(
        "DA_Item_SunleafTonic",
        "SunleafTonic",
        "Sunleaf Tonic",
        "Restores 180 HP to one ally.",
        unreal.BattleConsumableEffect.HEAL_HP,
        180,
    )
    starwell_elixir = seed_item(
        "DA_Item_StarwellElixir",
        "StarwellElixir",
        "Starwell Elixir",
        "Restores 420 HP to one ally.",
        unreal.BattleConsumableEffect.HEAL_HP,
        420,
    )
    cinder_draught = seed_item(
        "DA_Item_CinderDraught",
        "CinderDraught",
        "Cinder Draught",
        "Restores 50 Spirit to one ally.",
        unreal.BattleConsumableEffect.RESTORE_SPIRIT,
        50,
    )
    dawnspark_balm = seed_item(
        "DA_Item_DawnsparkBalm",
        "DawnsparkBalm",
        "Dawnspark Balm",
        "Revives a fallen ally with 50% HP.",
        unreal.BattleConsumableEffect.REVIVE_ALLY,
        50,
    )
    sanctum_mist = seed_item(
        "DA_Item_SanctumMist",
        "SanctumMist",
        "Sanctum Mist",
        "Restores 160 HP to all living allies.",
        unreal.BattleConsumableEffect.PARTY_HEAL_HP,
        160,
    )
    moondew_phial = seed_item(
        "DA_Item_MoondewPhial",
        "MoondewPhial",
        "Moondew Phial",
        "Restores 40 MP to one ally.",
        unreal.BattleConsumableEffect.RESTORE_MP,
        40,
    )

    # Equipment & Relics (14 total)
    iron_broadblade = seed_gear(
        "DA_Gear_IronBroadblade", "IronBroadblade", "Iron Broadblade",
        "Balanced Sanctum vanguard steel issued to sworn bladebearers.",
        unreal.BattleGearSlotType.WEAPON, "Dart",
    )
    zephyr_foil = seed_gear(
        "DA_Gear_ZephyrFoil", "ZephyrFoil", "Zephyr Foil",
        "Featherweight lance-blade tuned for swift gale thrusts.",
        unreal.BattleGearSlotType.WEAPON, "Iselle",
    )
    quarry_maul = seed_gear(
        "DA_Gear_QuarryMaul", "QuarryMaul", "Quarry Maul",
        "Stone-carved warhammer built to shatter wardened armor.",
        unreal.BattleGearSlotType.WEAPON, "Brannoc",
    )
    wayfarer_brigandine = seed_gear(
        "DA_Gear_WayfarerBrigandine", "WayfarerBrigandine", "Wayfarer Brigandine",
        "Riveted travel coat offering dependable protection across the Outer Steps.",
        unreal.BattleGearSlotType.ARMOR,
    )
    vanguard_crest = seed_gear(
        "DA_Gear_VanguardCrest", "VanguardCrest", "Vanguard Crest",
        "Sun-etched clasp that hastens footsteps and kindles Chain Strike Spirit.",
        unreal.BattleGearSlotType.RELIC, "", (0, 0, 0, 2, 0),
        spirit_gain_bonus=0.25,
    )
    cinderward_talisman = seed_gear(
        "DA_Gear_CinderwardTalisman", "CinderwardTalisman", "Cinderward Talisman",
        "Obsidian-rimmed charm that quenches Ember strikes and wards off Burn.",
        unreal.BattleGearSlotType.RELIC, "", (0, 0, 4, 0, 0),
        ward_element=unreal.BattleElementType.EMBER,
        immune_status=unreal.BattleStatusType.BURN,
    )
    ironwill_anklet = seed_gear(
        "DA_Gear_IronwillAnklet", "IronwillAnklet", "Ironwill Anklet",
        "Runed iron band that fortifies stance and prevents Sunder.",
        unreal.BattleGearSlotType.RELIC, "", (40, 0, 6, 0, 0),
        immune_status=unreal.BattleStatusType.SUNDER,
    )
    stoneward_hauberk = seed_gear(
        "DA_Gear_StonewardHauberk", "StonewardHauberk", "Stoneward Hauberk",
        "Layered basalt mail forged to blunt Stone impacts.",
        unreal.BattleGearSlotType.ARMOR, "", (50, 0, 8, 0, 0),
        ward_element=unreal.BattleElementType.STONE,
    )
    sunforged_broadblade = seed_gear(
        "DA_Gear_SunforgedBroadblade", "SunforgedBroadblade", "Sunforged Broadblade",
        "Solar-tempered greatsword that surges with golden heat on every beat.",
        unreal.BattleGearSlotType.WEAPON, "Dart", (40, 14, 0, 0, 0),
        spirit_gain_bonus=0.10, weapon_tint=(1.00, 0.72, 0.22),
    )
    aethergrace_lance = seed_gear(
        "DA_Gear_AethergraceLance", "AethergraceLance", "Aethergrace Lance",
        "Crystalline wind-lance channeling swift strikes and deeper MP reserves.",
        unreal.BattleGearSlotType.WEAPON, "Iselle", (0, 11, 0, 3, 20),
        weapon_tint=(0.26, 0.96, 0.84),
    )
    starweaver_charm = seed_gear(
        "DA_Gear_StarweaverCharm", "StarweaverCharm", "Starweaver Charm",
        "Astral filament pendant that amplifies Ascended Spells and heals.",
        unreal.BattleGearSlotType.RELIC, "", (0, 0, 0, 0, 25),
        spell_power_bonus=0.25,
    )
    monolith_warhammer = seed_gear(
        "DA_Gear_MonolithWarhammer", "MonolithWarhammer", "Monolith Warhammer",
        "Colossal Sanctum pillar-maul gilded in ancient bronze.",
        unreal.BattleGearSlotType.WEAPON, "Brannoc", (60, 18, 6, 0, 0),
        weapon_tint=(0.96, 0.58, 0.18),
    )
    astral_aegis_plate = seed_gear(
        "DA_Gear_AstralAegisPlate", "AstralAegisPlate", "Astral Aegis Plate",
        "Starlit sanctuary armor tempering incoming Astral assaults.",
        unreal.BattleGearSlotType.ARMOR, "", (80, 0, 12, 0, 15),
        ward_element=unreal.BattleElementType.ASTRAL,
    )
    astral_crown = seed_gear(
        "DA_Gear_AstralCrown", "AstralCrown", "Astral Crown",
        "Sovereign diadem woven from astral light, elevating every strike and spell.",
        unreal.BattleGearSlotType.RELIC, "", (50, 6, 6, 2, 20),
        spirit_gain_bonus=0.25, spell_power_bonus=0.25,
    )

    # Campaign Definition (DA_Campaign_Sanctum)
    campaign = load_or_create_data_asset(
        "/Game/Battle/Campaign",
        "DA_Campaign_Sanctum",
        unreal.CampaignDefinition,
    )
    campaign.clear_all()
    for item in (sunleaf_tonic, starwell_elixir, cinder_draught, dawnspark_balm, sanctum_mist, moondew_phial):
        campaign.add_item(item)

    campaign.add_starting_item(sunleaf_tonic, 4)
    campaign.add_starting_item(cinder_draught, 2)
    campaign.add_starting_item(dawnspark_balm, 2)
    campaign.add_starting_item(sanctum_mist, 1)
    campaign.add_starting_item(moondew_phial, 2)

    for gear in (
        iron_broadblade, zephyr_foil, quarry_maul, wayfarer_brigandine,
        vanguard_crest, cinderward_talisman, ironwill_anklet, stoneward_hauberk,
        sunforged_broadblade, aethergrace_lance, starweaver_charm,
        monolith_warhammer, astral_aegis_plate, astral_crown,
    ):
        campaign.add_gear(gear)

    campaign.add_starting_gear(vanguard_crest, 1)

    campaign.add_hero_entry(dart, dart_additions, [1, 2, 4, 6, 8, 9, 10])
    campaign.add_hero_entry(iselle, [needle_dance, gale_thread, aether_spiral], [1, 2, 4])
    campaign.add_hero_entry(brannoc, [anvil_drop, quarry_breaker, titan_sunder], [1, 2, 4])

    campaign.set_hero_spell_unlocks(0, [cinder_flare, solar_tempest], [1, 3])
    campaign.set_hero_spell_unlocks(1, [zephyr_mend, tempest_lance], [1, 3])
    campaign.set_hero_spell_unlocks(2, [earthen_aegis, tectonic_shatter], [1, 3])

    campaign.set_hero_starter_gear(0, iron_broadblade, wayfarer_brigandine, None)
    campaign.set_hero_starter_gear(1, zephyr_foil, wayfarer_brigandine, None)
    campaign.set_hero_starter_gear(2, quarry_maul, wayfarer_brigandine, None)

    campaign.add_encounter_entry(
        unreal.Name("OuterSteps"),
        unreal.Text("Outer Steps"),
        1,
        encounter,
        [sunleaf_tonic, cinder_draught],
        [2, 1],
    )
    campaign.add_encounter_entry(
        unreal.Name("ColonnadeWardens"),
        unreal.Text("Colonnade Wardens"),
        2,
        encounter_wardens,
        [starwell_elixir, dawnspark_balm, moondew_phial],
        [1, 1, 1],
    )
    campaign.add_encounter_entry(
        unreal.Name("ShatteredDaisVanguard"),
        unreal.Text("Shattered Dais Vanguard"),
        4,
        encounter_vanguard,
        [sanctum_mist, starwell_elixir],
        [1, 1],
    )
    campaign.add_encounter_entry(
        unreal.Name("SanctumSovereign"),
        unreal.Text("Sanctum Sovereign"),
        5,
        encounter_sovereign,
        [starwell_elixir, dawnspark_balm, moondew_phial],
        [2, 1, 1],
    )
    campaign.set_encounter_first_clear_gear(0, [cinderward_talisman, ironwill_anklet])
    campaign.set_encounter_first_clear_gear(1, [sunforged_broadblade, aethergrace_lance])
    campaign.set_encounter_first_clear_gear(2, [monolith_warhammer, astral_aegis_plate])
    campaign.set_encounter_first_clear_gear(3, [astral_crown])
    save_asset_checked(campaign, "/Game/Battle/Campaign/DA_Campaign_Sanctum")

    # Retire legacy Rhen and placeholder Dart Chain Strike assets now that all 7 canonical Additions are saved.
    for retired_path in (
        "/Game/Battle/Heroes/DA_Hero_Rhen",
        "/Game/Cinematics/LS_Ascend_Rhen",
        "/Game/Battle/ChainStrikes/DA_Chain_EmberRush",
        "/Game/Battle/ChainStrikes/DA_Chain_TwinFang",
        "/Game/Battle/ChainStrikes/DA_Chain_SkyfallEdge",
    ):
        if ASSET_SUBSYSTEM.does_asset_exist(retired_path):
            if not ASSET_SUBSYSTEM.delete_asset(retired_path):
                raise RuntimeError(f"Failed deleting retired asset {retired_path}")

    seed_arena_map()
    seed_field_map()
    seed_seles_village.seed_all()
    unreal.log_warning("SEED OK")


if __name__ == "__main__":
    main()
