"""Idempotent headless generator for Ascendant's grey-box battle content."""

import os
import sys
import unreal

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.append(SCRIPT_DIR)

import synth_battle_audio


ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
ASSET_SUBSYSTEM = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)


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


def make_beat(target_time: float, perfect_window: float, good_window: float, damage_mult: float, spirit_gain: int) -> unreal.BeatSpec:
    beat = unreal.BeatSpec()
    beat.set_editor_property("target_time", target_time)
    beat.set_editor_property("perfect_window", perfect_window)
    beat.set_editor_property("good_window", good_window)
    beat.set_editor_property("damage_multiplier", damage_mult)
    beat.set_editor_property("spirit_gain", spirit_gain)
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


def seed_chain_strike(asset_name: str, chain_id: str, display_name: str, beat_tuples: list[tuple[float, float, float, float, int]]) -> unreal.ChainStrikeDefinition:
    package_path = "/Game/Battle/ChainStrikes"
    asset = load_or_create_data_asset(package_path, asset_name, unreal.ChainStrikeDefinition)
    asset.set_editor_property("chain_id", unreal.Name(chain_id))
    asset.set_editor_property("display_name", unreal.Text(display_name))
    asset.set_editor_property("beats", [make_beat(*b) for b in beat_tuples])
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
) -> unreal.CombatantDefinition:
    package_path = "/Game/Battle/Heroes"
    asset = load_or_create_data_asset(package_path, asset_name, unreal.CombatantDefinition)
    asset.set_editor_property("combatant_id", unreal.Name(combatant_id))
    asset.set_editor_property("display_name", unreal.Text(display_name))
    asset.set_editor_property("max_hp", stats[0])
    asset.set_editor_property("attack", stats[1])
    asset.set_editor_property("defense", stats[2])
    asset.set_editor_property("speed", stats[3])
    asset.set_editor_property("chain_strikes", chains)
    asset.set_editor_property("equipped_chain_strike", 0)
    asset.set_editor_property("ascended_strike", dial)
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
) -> unreal.EnemyDefinition:
    package_path = "/Game/Battle/Enemies"
    asset = load_or_create_data_asset(package_path, asset_name, unreal.EnemyDefinition)
    asset.set_editor_property("enemy_id", unreal.Name(enemy_id))
    asset.set_editor_property("display_name", unreal.Text(display_name))
    asset.set_editor_property("max_hp", stats[0])
    asset.set_editor_property("attack", stats[1])
    asset.set_editor_property("defense", stats[2])
    asset.set_editor_property("speed", stats[3])
    asset.set_editor_property("basic_weight", weights[0])
    asset.set_editor_property("strong_weight", weights[1])
    asset.set_editor_property("buff_weight", weights[2])
    asset.set_editor_property("counter_chance", weights[3])
    asset.set_editor_property("xp_reward", xp_reward)
    asset.set_editor_property("visual", visual)
    save_asset_checked(asset, f"{package_path}/{asset_name}")
    return asset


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

    save_asset_checked(theme, f"{package_path}/{asset_name}")
    return theme


def seed_arena_map() -> None:
    map_path = "/Game/Maps/L_BattleArena"
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is None:
        raise RuntimeError("Failed to create blank map for L_BattleArena")
    # If L_BattleArena was previously saved (or loaded as EditorStartupMap before new_blank_map),
    # delete the old package now that the editor world points at the new untitled world.
    if ASSET_SUBSYSTEM.does_asset_exist(map_path):
        if not ASSET_SUBSYSTEM.delete_asset(map_path):
            raise RuntimeError(f"Failed to replace existing map {map_path}")
    if not unreal.EditorLoadingAndSavingUtils.save_map(world, map_path):
        raise RuntimeError(f"Failed to save map {map_path}")


def main() -> None:
    seed_greybox_material()

    # Rhen Chain Strikes (3, 4, 5 beats)
    ember_rush = seed_chain_strike(
        "DA_Chain_EmberRush",
        "EmberRush",
        "Ember Rush",
        [
            (0.85, 0.05, 0.12, 0.85, 8),
            (1.40, 0.05, 0.12, 0.95, 8),
            (1.95, 0.05, 0.11, 1.15, 10),
        ],
    )
    twin_fang = seed_chain_strike(
        "DA_Chain_TwinFang",
        "TwinFang",
        "Twin Fang",
        [
            (0.85, 0.05, 0.11, 0.75, 7),
            (1.35, 0.05, 0.11, 0.80, 7),
            (1.85, 0.045, 0.10, 0.90, 8),
            (2.40, 0.045, 0.10, 1.05, 9),
        ],
    )
    skyfall_edge = seed_chain_strike(
        "DA_Chain_SkyfallEdge",
        "SkyfallEdge",
        "Skyfall Edge",
        [
            (0.80, 0.045, 0.11, 0.70, 6),
            (1.25, 0.045, 0.10, 0.75, 7),
            (1.70, 0.045, 0.10, 0.80, 7),
            (2.15, 0.04, 0.10, 0.90, 8),
            (2.65, 0.04, 0.10, 1.05, 9),
        ],
    )

    # Iselle Chain Strikes (4, 5 quick beats)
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

    # Brannoc Chain Strikes (2, 3 heavy beats with wide windows)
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

    # Heroes: Rhen (warm red), Iselle (teal), Brannoc (ochre)
    rhen = seed_hero(
        "DA_Hero_Rhen",
        "Rhen",
        "Rhen",
        (420, 46, 18, 11),
        [ember_rush, twin_fang, skyfall_edge],
        make_dial(1.2, [(0.20, 0.30), (0.65, 0.75)], 5, 0.85),
        make_visual(unreal.GreyboxShape.HUMANOID, (0.82, 0.25, 0.20), 1.0),
    )
    iselle = seed_hero(
        "DA_Hero_Iselle",
        "Iselle",
        "Iselle",
        (330, 38, 12, 15),
        [needle_dance, gale_thread],
        make_dial(1.0, [(0.15, 0.24), (0.48, 0.57), (0.80, 0.89)], 6, 0.80),
        make_visual(unreal.GreyboxShape.HUMANOID, (0.16, 0.68, 0.66), 0.96),
    )
    brannoc = seed_hero(
        "DA_Hero_Brannoc",
        "Brannoc",
        "Brannoc",
        (520, 58, 24, 7),
        [anvil_drop, quarry_breaker],
        make_dial(1.4, [(0.22, 0.34), (0.68, 0.80)], 4, 0.95),
        make_visual(unreal.GreyboxShape.HUMANOID, (0.80, 0.58, 0.20), 1.12),
    )

    # Enemies: Husk Sentry (dull green), Ironhide Brute (rust), Mirror Wisp (violet)
    husk_sentry = seed_enemy(
        "DA_Enemy_HuskSentry",
        "HuskSentry",
        "Husk Sentry",
        (380, 34, 10, 9),
        (1.0, 0.0, 0.0, 0.0),
        40,
        make_visual(unreal.GreyboxShape.HUMANOID, (0.36, 0.48, 0.34), 1.0),
    )
    ironhide_brute = seed_enemy(
        "DA_Enemy_IronhideBrute",
        "IronhideBrute",
        "Ironhide Brute",
        (720, 52, 22, 5),
        (0.50, 0.35, 0.15, 0.0),
        90,
        make_visual(unreal.GreyboxShape.BRUTE, (0.62, 0.30, 0.18), 1.18),
    )
    mirror_wisp = seed_enemy(
        "DA_Enemy_MirrorWisp",
        "MirrorWisp",
        "Mirror Wisp",
        (300, 40, 8, 13),
        (0.80, 0.0, 0.20, 0.25),
        70,
        make_visual(unreal.GreyboxShape.WISP, (0.58, 0.28, 0.82), 1.0),
    )

    # Audio, Niagara VFX & Juice Theme
    waves = seed_audio_waves()
    vfx = seed_vfx_systems()
    juice_theme = seed_juice_theme(waves, vfx)

    # Prologue Encounter
    encounter_package = "/Game/Battle/Encounters"
    encounter_name = "DA_Encounter_Prologue"
    encounter = load_or_create_data_asset(
        encounter_package,
        encounter_name,
        unreal.BattleEncounterDefinition,
    )
    encounter.set_editor_property("party", [rhen, iselle, brannoc])
    encounter.set_editor_property("enemies", [husk_sentry, ironhide_brute, mirror_wisp])
    encounter.set_editor_property("randomize_seed", True)
    encounter.set_editor_property("seed", 0)
    encounter.set_juice_theme(juice_theme)
    save_asset_checked(encounter, f"{encounter_package}/{encounter_name}")

    seed_arena_map()
    unreal.log_warning("SEED OK")


if __name__ == "__main__":
    main()
