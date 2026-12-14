"""Unit tests for Dart material recipe cache stamping in seed_battle_content."""
from __future__ import annotations

import copy
import importlib.util
import os
import sys
import tempfile
import types
import unittest
from unittest import mock

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)


class _FakeEnumValue:
    def __init__(self, path: str) -> None:
        self._path = path
        self.name = path.rsplit(".", 1)[-1]

    def __eq__(self, other: object) -> bool:
        return isinstance(other, _FakeEnumValue) and self._path == other._path

    def __hash__(self) -> int:
        return hash(self._path)

    def __repr__(self) -> str:
        # Intentionally varies by object id if repr() were ever used instead of .name
        return f"<FakeEnum {self._path} at {hex(id(self))}>"


class _FakeUnrealAttr:
    def __init__(self, path: str) -> None:
        self._path = path

    def __getattr__(self, item: str) -> "_FakeUnrealAttr":
        if item.startswith("__") and item.endswith("__"):
            raise AttributeError(item)
        if self._path in ("unreal.MaterialShadingModel", "unreal.BattleAnimCue"):
            return _FakeEnumValue(f"{self._path}.{item}")  # type: ignore[return-value]
        return _FakeUnrealAttr(f"{self._path}.{item}")

    def __call__(self, *args: object, **kwargs: object) -> "_FakeUnrealAttr":
        return self

    def __or__(self, other: object) -> object:
        return object

    def __ror__(self, other: object) -> object:
        return object


class _FakeUnrealModule(types.ModuleType):
    def __getattr__(self, item: str) -> object:
        if item.startswith("__") and item.endswith("__"):
            raise AttributeError(item)
        return _FakeUnrealAttr(f"unreal.{item}")


def _load_seed_battle_content() -> types.ModuleType:
    saved = {
        name: sys.modules.get(name)
        for name in ("unreal", "seed_seles_village", "seed_battle_content")
    }
    try:
        sys.modules["unreal"] = _FakeUnrealModule("unreal")
        sys.modules.pop("seed_seles_village", None)
        sys.modules.pop("seed_battle_content", None)
        spec = importlib.util.spec_from_file_location(
            "seed_battle_content_under_test",
            os.path.join(SCRIPT_DIR, "seed_battle_content.py"),
        )
        assert spec is not None and spec.loader is not None
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        return module
    finally:
        for name, prev in saved.items():
            if prev is None:
                sys.modules.pop(name, None)
            else:
                sys.modules[name] = prev


class TestSeedBattleContentMaterialStamp(unittest.TestCase):
    def test_recipe_digest_is_deterministic_and_invalidates_on_any_recipe_change(self) -> None:
        sbc = _load_seed_battle_content()

        tex_key = "BC:/Game/Characters/Dart/Textures/T_Dart_Atlas_BC|N:/Game/Characters/Dart/Textures/T_Dart_Atlas_N|ORM:/Game/Characters/Dart/Textures/T_Dart_Atlas_ORM"
        base_stamps = {
            slot: sbc.build_dart_material_stamp(sbc.DART_MAT_RECIPE_VERSION, slot, recipe, tex_key)
            for slot, recipe in sbc.DART_MATERIAL_RECIPES.items()
        }
        self.assertEqual(len(base_stamps), 6)

        # Deterministic across repeated calls and equivalent dicts with different key order
        armor_recipe = sbc.DART_MATERIAL_RECIPES["CrimsonArmor"]
        reversed_armor = dict(reversed(list(armor_recipe.items())))
        self.assertEqual(
            sbc.build_dart_material_stamp(sbc.DART_MAT_RECIPE_VERSION, "CrimsonArmor", armor_recipe, tex_key),
            sbc.build_dart_material_stamp(sbc.DART_MAT_RECIPE_VERSION, "CrimsonArmor", reversed_armor, tex_key),
        )
        self.assertEqual(
            sbc.compute_dart_recipe_digest(sbc.DART_MAT_RECIPE_VERSION, armor_recipe),
            sbc.compute_dart_recipe_digest(sbc.DART_MAT_RECIPE_VERSION, reversed_armor),
        )

        # Changing any scalar, tuple, None, or shading_model value invalidates only that slot's stamp
        mutated_armor = copy.deepcopy(armor_recipe)
        mutated_armor["specular"] = float(armor_recipe["specular"]) + 0.03
        self.assertNotEqual(
            sbc.build_dart_material_stamp(sbc.DART_MAT_RECIPE_VERSION, "CrimsonArmor", mutated_armor, tex_key),
            base_stamps["CrimsonArmor"],
        )

        mutated_skin = copy.deepcopy(sbc.DART_MATERIAL_RECIPES["Skin"])
        mutated_skin["subsurface_tint"] = (0.58, 0.20, 0.14)
        self.assertNotEqual(
            sbc.build_dart_material_stamp(sbc.DART_MAT_RECIPE_VERSION, "Skin", mutated_skin, tex_key),
            base_stamps["Skin"],
        )

        mutated_enum = copy.deepcopy(sbc.DART_MATERIAL_RECIPES["HeadbandRed"])
        mutated_enum["shading_model"] = _FakeEnumValue("unreal.MaterialShadingModel.MSM_SUBSURFACE")
        self.assertNotEqual(
            sbc.build_dart_material_stamp(sbc.DART_MAT_RECIPE_VERSION, "HeadbandRed", mutated_enum, tex_key),
            base_stamps["HeadbandRed"],
        )

        # Version bump invalidates too
        self.assertNotEqual(
            sbc.build_dart_material_stamp("dart_mat_v99", "CrimsonArmor", armor_recipe, tex_key),
            base_stamps["CrimsonArmor"],
        )

    def test_seed_dart_slot_material_cache_hits_and_invalidates_on_recipe_constant_change(self) -> None:
        sbc = _load_seed_battle_content()

        class _FakeMaterial:
            def __init__(self, shading_model: object) -> None:
                self._shading_model = shading_model

            def get_editor_property(self, prop: str) -> object:
                if prop == "shading_model":
                    return self._shading_model
                raise KeyError(prop)

        class _FakeTex:
            def __init__(self, path: str) -> None:
                self._path = path

            def get_path_name(self) -> str:
                return self._path

        class _CacheMissSentinel(RuntimeError):
            pass

        recipe = copy.deepcopy(sbc.DART_MATERIAL_RECIPES["CrimsonArmor"])
        cached_mat = _FakeMaterial(recipe["shading_model"])
        textures = {
            k: _FakeTex(f"/Game/Characters/Dart/Textures/T_Dart_Atlas_{k}")
            for k in ("BC", "N", "ORM")
        }

        with tempfile.TemporaryDirectory() as tmp_dir:
            fake_unreal = types.SimpleNamespace(
                Material=_FakeMaterial,
                Paths=types.SimpleNamespace(project_intermediate_dir=lambda: tmp_dir),
            )
            fake_subsys = types.SimpleNamespace(
                does_asset_exist=lambda _path: True,
                load_asset=lambda _path: cached_mat,
            )
            stamp_dir = os.path.join(tmp_dir, "DartMaterialStamps")
            os.makedirs(stamp_dir, exist_ok=True)
            tex_key = "|".join(f"{k}:{textures[k].get_path_name()}" for k in ("BC", "N", "ORM"))
            stamp_path = os.path.join(stamp_dir, "M_Dart_CrimsonArmor.stamp")
            with open(stamp_path, "w", encoding="utf-8") as f:
                f.write(sbc.build_dart_material_stamp(sbc.DART_MAT_RECIPE_VERSION, "CrimsonArmor", recipe, tex_key))

            with (
                mock.patch.object(sbc, "unreal", fake_unreal),
                mock.patch.object(sbc, "ASSET_SUBSYSTEM", fake_subsys),
                mock.patch.object(sbc, "load_or_create_material", side_effect=_CacheMissSentinel("rebuilt")),
            ):
                # 1. Exact matching recipe hits cache without rebuilding
                res = sbc.seed_dart_slot_material("/Game/Characters/Dart/Materials", "CrimsonArmor", textures, recipe)
                self.assertIs(res, cached_mat)

                # 2. Mutating a recipe constant (same version, same shading_model) invalidates cache
                changed_recipe = copy.deepcopy(recipe)
                changed_recipe["clear_coat"] = 0.72
                with self.assertRaises(_CacheMissSentinel):
                    sbc.seed_dart_slot_material("/Game/Characters/Dart/Materials", "CrimsonArmor", textures, changed_recipe)


if __name__ == "__main__":
    unittest.main()
