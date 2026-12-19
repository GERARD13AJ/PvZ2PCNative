from __future__ import annotations

import hashlib
import json
import tempfile
import unittest
from pathlib import Path

from tools.mod_manager import ModManager, ModManagerError


class ModManagerTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.manager = ModManager(self.root)
        self.manager.initialise()

    def tearDown(self) -> None:
        self.temp.cleanup()

    def create_mod(
        self,
        mod_id: str,
        *,
        priority: int = 100,
        dependencies: list[str] | None = None,
        conflicts: list[str] | None = None,
        versions: list[str] | None = None,
        files: dict[str, tuple[str, str]] | None = None,
        with_hash: bool = False,
    ) -> None:
        mod_dir = self.manager.mods_dir / mod_id
        mod_dir.mkdir(parents=True, exist_ok=True)
        declarations = []
        files = files or {"files/data.txt": (f"resources/{mod_id}.txt", f"data from {mod_id}")}
        for source, (target, contents) in files.items():
            source_path = mod_dir / source
            source_path.parent.mkdir(parents=True, exist_ok=True)
            source_path.write_text(contents, encoding="utf-8")
            entry = {"source": source, "target": target}
            if with_hash:
                entry["sha256"] = hashlib.sha256(contents.encode("utf-8")).hexdigest()
            declarations.append(entry)
        manifest = {
            "manifest_version": 1,
            "id": mod_id,
            "name": f"Mod {mod_id}",
            "version": "1.0.0",
            "description": "Synthetic fixture used by unit tests.",
            "priority": priority,
            "supported_game_versions": versions or [],
            "dependencies": dependencies or [],
            "conflicts": conflicts or [],
            "files": declarations,
        }
        (mod_dir / "mod.json").write_text(
            json.dumps(manifest, indent=2), encoding="utf-8"
        )

    def create_profile(self, name: str = "test_profile", game_version: str = "1.6.10") -> None:
        self.manager.create_profile(name, game_version)

    def test_enable_adds_dependency_before_requested_mod(self) -> None:
        self.create_mod("required.core")
        self.create_mod("feature.mod", dependencies=["required.core"])
        self.create_profile()

        added = self.manager.enable_mod("test_profile", "feature.mod")
        profile = self.manager.load_profile("test_profile")
        self.assertEqual(set(profile["enabled_mods"]), {"required.core", "feature.mod"})
        self.assertIn("required.core", added)
        resolved = self.manager.resolve_profile("test_profile")
        self.assertLess(
            resolved["load_order"].index("required.core"),
            resolved["load_order"].index("feature.mod"),
        )

    def test_dependency_cycle_is_rejected(self) -> None:
        self.create_mod("alpha.mod", dependencies=["beta.mod"])
        self.create_mod("beta.mod", dependencies=["alpha.mod"])
        self.create_profile()
        with self.assertRaisesRegex(ModManagerError, "Ciclo de dependencias"):
            self.manager.enable_mod("test_profile", "alpha.mod")

    def test_conflicting_mods_cannot_be_enabled_together(self) -> None:
        self.create_mod("alpha.mod", conflicts=["beta.mod"])
        self.create_mod("beta.mod")
        self.create_profile()
        self.manager.enable_mod("test_profile", "alpha.mod")
        with self.assertRaisesRegex(ModManagerError, "Conflicto"):
            self.manager.enable_mod("test_profile", "beta.mod")

    def test_game_version_is_enforced(self) -> None:
        self.create_mod("new.mod", versions=["2.0.0"])
        self.create_profile(game_version="1.6.10")
        with self.assertRaisesRegex(ModManagerError, "no admite la versión"):
            self.manager.enable_mod("test_profile", "new.mod")

    def test_source_path_traversal_is_rejected(self) -> None:
        self.create_mod("bad.mod", files={"../outside.txt": ("resources/outside.txt", "x")})
        with self.assertRaisesRegex(ModManagerError, "source no segura"):
            self.manager.load_mod("bad.mod")

    def test_target_path_traversal_is_rejected(self) -> None:
        self.create_mod("bad.mod", files={"files/data.txt": ("../outside.txt", "x")})
        with self.assertRaisesRegex(ModManagerError, "destino no segura"):
            self.manager.load_mod("bad.mod")

    def test_declared_hash_is_checked(self) -> None:
        self.create_mod("hash.mod", with_hash=True)
        mod = self.manager.load_mod("hash.mod")
        self.assertEqual(mod.mod_id, "hash.mod")
        source = self.manager.mods_dir / "hash.mod" / "files" / "data.txt"
        source.write_text("changed after manifest", encoding="utf-8")
        with self.assertRaisesRegex(ModManagerError, "hash SHA-256 no coincide"):
            self.manager.load_mod("hash.mod")

    def test_overlay_metadata_path_is_reserved(self) -> None:
        self.create_mod(
            "bad.mod",
            files={"files/data.txt": ("overlay-manifest.json", "not metadata")},
        )
        with self.assertRaisesRegex(ModManagerError, "está reservado"):
            self.manager.load_mod("bad.mod")

    def test_higher_priority_wins_and_overlay_is_staged_separately(self) -> None:
        self.create_mod(
            "base.mod",
            priority=10,
            files={"files/base.txt": ("resources/shared.rton", "base")},
        )
        self.create_mod(
            "override.mod",
            priority=50,
            files={"files/override.txt": ("resources/shared.rton", "override")},
        )
        self.create_profile()
        self.manager.enable_mod("test_profile", "base.mod")
        self.manager.enable_mod("test_profile", "override.mod")

        resolved = self.manager.resolve_profile("test_profile")
        self.assertEqual(resolved["owners"]["resources/shared.rton"][0], "override.mod")
        self.assertEqual(len(resolved["overrides"]), 1)

        output = self.manager.build_overlay("test_profile", "profile-build")
        self.assertEqual(
            (output / "resources" / "shared.rton").read_text(encoding="utf-8"),
            "override",
        )
        metadata = json.loads((output / "overlay-manifest.json").read_text(encoding="utf-8"))
        self.assertFalse(metadata["runtime_mounted"])
        self.assertEqual(metadata["files"][0]["source_mod"], "override.mod")

        with self.assertRaisesRegex(ModManagerError, "no se sobrescribe"):
            self.manager.build_overlay("test_profile", "profile-build")

    def test_same_priority_resource_collision_is_rejected(self) -> None:
        self.create_mod(
            "alpha.mod", priority=10,
            files={"files/alpha.txt": ("resources/collision.rton", "alpha")},
        )
        self.create_mod(
            "beta.mod", priority=10,
            files={"files/beta.txt": ("resources/collision.rton", "beta")},
        )
        self.create_profile()
        self.manager.enable_mod("test_profile", "alpha.mod")
        self.manager.enable_mod("test_profile", "beta.mod")
        with self.assertRaisesRegex(ModManagerError, "misma prioridad"):
            self.manager.resolve_profile("test_profile")

    def test_disable_requires_cascade_when_dependents_exist(self) -> None:
        self.create_mod("core.mod")
        self.create_mod("addon.mod", dependencies=["core.mod"])
        self.create_profile()
        self.manager.enable_mod("test_profile", "addon.mod")
        with self.assertRaisesRegex(ModManagerError, "depende de él"):
            self.manager.disable_mod("test_profile", "core.mod")
        removed = self.manager.disable_mod("test_profile", "core.mod", cascade=True)
        self.assertEqual(set(removed), {"core.mod", "addon.mod"})
        self.assertEqual(self.manager.load_profile("test_profile")["enabled_mods"], [])

    def test_resolve_rejects_missing_enabled_dependency(self) -> None:
        self.create_mod("feature.mod", dependencies=["required.core"])
        self.create_profile()
        profile = self.manager.load_profile("test_profile")
        profile["enabled_mods"] = ["feature.mod"]
        self.manager._save_profile("test_profile", profile)
        with self.assertRaisesRegex(ModManagerError, "Falta la dependencia"):
            self.manager.resolve_profile("test_profile")

    def test_builtin_mod_menu_manifest_without_files_and_with_image(self) -> None:
        mod_dir = self.manager.mods_dir / "mod-menu"
        mod_dir.mkdir(parents=True, exist_ok=True)
        (mod_dir / "icon.png").write_bytes(b"\x89PNG\r\n\x1a\nfake")
        manifest = {
            "manifest_version": 1,
            "id": "mod-menu",
            "name": "PVZ2 Mod Menu",
            "version": "1.0.0",
            "description": "Mod integrado.",
            "builtin": "mod_menu",
            "image": "icon.png",
            "files": [],
        }
        (mod_dir / "mod.json").write_text(json.dumps(manifest), encoding="utf-8")
        mod = self.manager.load_mod("mod-menu")
        self.assertEqual(mod.builtin, "mod_menu")
        self.assertEqual(mod.image, "icon.png")
        self.assertEqual(mod.files, ())

    def test_external_mod_accepts_declared_image(self) -> None:
        self.create_mod("pict.mod")
        mod_dir = self.manager.mods_dir / "pict.mod"
        (mod_dir / "art").mkdir()
        (mod_dir / "art" / "cover.jpg").write_bytes(b"jpgdata")
        manifest_path = mod_dir / "mod.json"
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        manifest["image"] = "art/cover.jpg"
        manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
        self.assertEqual(self.manager.load_mod("pict.mod").image, "art/cover.jpg")

    def test_image_traversal_missing_and_bad_extension_are_rejected(self) -> None:
        for index, (image, pattern) in enumerate(
            [
                ("../outside.png", "no segura"),
                ("missing.png", "Falta la imagen"),
                ("files/data.txt", "Formato de imagen"),
            ]
        ):
            mod_id = f"img{index}.mod"
            self.create_mod(mod_id)
            manifest_path = self.manager.mods_dir / mod_id / "mod.json"
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            manifest["image"] = image
            manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
            with self.assertRaisesRegex(ModManagerError, pattern):
                self.manager.load_mod(mod_id)

    def test_unknown_builtin_and_wrong_builtin_id_are_rejected(self) -> None:
        mod_dir = self.manager.mods_dir / "other.mod"
        mod_dir.mkdir(parents=True)
        manifest = {
            "manifest_version": 1,
            "id": "other.mod",
            "name": "Other",
            "version": "1.0.0",
            "builtin": "mod_menu",
            "files": [],
        }
        (mod_dir / "mod.json").write_text(json.dumps(manifest), encoding="utf-8")
        with self.assertRaisesRegex(ModManagerError, "mod-menu"):
            self.manager.load_mod("other.mod")
        manifest["id"] = "other.mod"
        manifest["builtin"] = "unknown"
        (mod_dir / "mod.json").write_text(json.dumps(manifest), encoding="utf-8")
        with self.assertRaisesRegex(ModManagerError, "builtin no reconocido"):
            self.manager.load_mod("other.mod")


if __name__ == "__main__":
    unittest.main()
