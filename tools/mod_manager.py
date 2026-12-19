#!/usr/bin/env python3
"""Offline resource-mod profile and overlay manager for PVZ2 PC Native.

The tool never edits the APK, OBB, extracted game libraries, or original game
resources. It validates a mod set and assembles a separate resource overlay.
The runtime does not yet mount this generated overlay; that integration is a
separate milestone.
"""
from __future__ import annotations

import argparse
import hashlib
import heapq
import json
import re
import shutil
import sys
from dataclasses import dataclass
from pathlib import Path, PurePosixPath
from typing import Any

SCHEMA_VERSION = 1
IDENTIFIER_RE = re.compile(r"^[a-z0-9][a-z0-9._-]{1,63}$")
SHA256_RE = re.compile(r"^[a-fA-F0-9]{64}$")
MANIFEST_NAME = "mod.json"


class ModManagerError(Exception):
    """Raised when a mod or profile is invalid or cannot be safely assembled."""


@dataclass(frozen=True)
class ModFile:
    source: str
    target: str
    sha256: str | None
    source_path: Path


@dataclass(frozen=True)
class Mod:
    mod_id: str
    name: str
    version: str
    description: str
    priority: int
    supported_game_versions: tuple[str, ...]
    dependencies: tuple[str, ...]
    conflicts: tuple[str, ...]
    root: Path
    files: tuple[ModFile, ...]
    image: str | None = None
    builtin: str | None = None


class ModManager:
    def __init__(self, project_root: Path):
        self.root = project_root.resolve()
        self.mods_dir = self.root / "mods"
        self.profiles_dir = self.root / "profiles"
        self.overlays_dir = self.root / "mod-overlays"

    @staticmethod
    def _identifier(value: Any, label: str) -> str:
        if not isinstance(value, str) or not IDENTIFIER_RE.fullmatch(value):
            raise ModManagerError(f"{label} no es válido: usa 2-64 caracteres [a-z0-9._-].")
        return value

    @staticmethod
    def _string(value: Any, label: str, *, allow_empty: bool = False) -> str:
        if not isinstance(value, str):
            raise ModManagerError(f"{label} debe ser texto.")
        value = value.strip()
        if not allow_empty and not value:
            raise ModManagerError(f"{label} no puede estar vacío.")
        return value

    @staticmethod
    def _string_list(value: Any, label: str) -> tuple[str, ...]:
        if value is None:
            return ()
        if not isinstance(value, list):
            raise ModManagerError(f"{label} debe ser una lista.")
        result: list[str] = []
        seen: set[str] = set()
        for item in value:
            name = ModManager._identifier(item, label)
            if name not in seen:
                result.append(name)
                seen.add(name)
        return tuple(result)

    def initialise(self) -> None:
        self.mods_dir.mkdir(parents=True, exist_ok=True)
        self.profiles_dir.mkdir(parents=True, exist_ok=True)
        self.overlays_dir.mkdir(parents=True, exist_ok=True)
        readme = self.mods_dir / "README.txt"
        if not readme.exists():
            readme.write_text(
                "Each mod lives in its own directory and contains mod.json plus its resource files.\n"
                "See README.md in the project root for the manifest schema and mod manager commands.\n"
                "Do not put APK, OBB, libPVZ2.so or other proprietary game files in this folder.\n",
                encoding="utf-8",
            )

    def _mod_directory(self, mod_id: str) -> Path:
        mod_id = self._identifier(mod_id, "ID del mod")
        candidate = (self.mods_dir / mod_id).resolve()
        if candidate.parent != self.mods_dir.resolve():
            raise ModManagerError("La ruta del mod sale de la carpeta mods.")
        if not candidate.is_dir():
            raise ModManagerError(f"No existe el mod '{mod_id}' en {self.mods_dir}.")
        return candidate

    @staticmethod
    def _safe_target(value: Any) -> str:
        target = ModManager._string(value, "target")
        if "\\" in target or ":" in target or target.startswith("/"):
            raise ModManagerError(f"Ruta de destino no permitida: {target}")
        pure = PurePosixPath(target)
        if any(part in ("", ".", "..") for part in pure.parts):
            raise ModManagerError(f"Ruta de destino no segura: {target}")
        if not pure.parts:
            raise ModManagerError("La ruta de destino está vacía.")
        normalized = pure.as_posix()
        if normalized.casefold() == "overlay-manifest.json":
            raise ModManagerError("overlay-manifest.json está reservado para los metadatos del gestor.")
        return normalized

    def load_mod(self, mod_id: str) -> Mod:
        mod_root = self._mod_directory(mod_id)
        manifest_path = mod_root / MANIFEST_NAME
        if not manifest_path.is_file():
            raise ModManagerError(f"Falta {manifest_path}.")
        try:
            raw = json.loads(manifest_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            raise ModManagerError(f"No se puede leer {manifest_path}: {exc}") from exc
        if not isinstance(raw, dict):
            raise ModManagerError(f"{manifest_path} debe contener un objeto JSON.")

        allowed = {
            "manifest_version", "id", "name", "version", "description", "priority",
            "supported_game_versions", "dependencies", "conflicts", "files", "image", "builtin",
        }
        unknown = set(raw) - allowed
        missing = {"manifest_version", "id", "name", "version"} - set(raw)
        if "files" not in raw and "builtin" not in raw:
            missing.add("files")
        if missing:
            raise ModManagerError(f"Faltan campos obligatorios en {manifest_path}: {', '.join(sorted(missing))}")
        if unknown:
            raise ModManagerError(f"Campos desconocidos en {manifest_path}: {', '.join(sorted(unknown))}")
        if raw["manifest_version"] != SCHEMA_VERSION:
            raise ModManagerError(f"Versión de manifiesto no admitida en {manifest_path}.")

        actual_id = self._identifier(raw["id"], "ID del manifiesto")
        if actual_id != mod_id:
            raise ModManagerError(f"El ID del manifiesto ({actual_id}) no coincide con la carpeta ({mod_id}).")
        name = self._string(raw["name"], "name")
        version = self._string(raw["version"], "version")
        description = self._string(raw.get("description", ""), "description", allow_empty=True)

        priority = raw.get("priority", 100)
        if isinstance(priority, bool) or not isinstance(priority, int) or not -1_000_000 <= priority <= 1_000_000:
            raise ModManagerError(f"priority no es un entero válido en el mod {mod_id}.")

        game_versions_raw = raw.get("supported_game_versions", [])
        if not isinstance(game_versions_raw, list) or any(
            not isinstance(v, str) or not v.strip() for v in game_versions_raw
        ):
            raise ModManagerError(f"supported_game_versions no es una lista de versiones en {mod_id}.")
        game_versions = tuple(dict.fromkeys(v.strip() for v in game_versions_raw))

        dependencies = self._string_list(raw.get("dependencies", []), "dependencies")
        conflicts = self._string_list(raw.get("conflicts", []), "conflicts")
        if mod_id in dependencies or mod_id in conflicts:
            raise ModManagerError(f"El mod {mod_id} no puede depender de sí mismo ni entrar en conflicto consigo mismo.")

        builtin = raw.get("builtin")
        if builtin is not None:
            if builtin not in ("mod_menu",):
                raise ModManagerError(f"builtin no reconocido en {mod_id}: {builtin}")
            if builtin == "mod_menu" and actual_id != "mod-menu":
                raise ModManagerError("builtin mod_menu requiere que el id del mod sea mod-menu.")

        image = raw.get("image")
        if image is not None:
            image = self._string(image, "image")
            if "\\" in image or ":" in image or image.startswith("/"):
                raise ModManagerError(f"Ruta image no permitida en {mod_id}: {image}")
            pure_image = PurePosixPath(image)
            if any(part in ("", ".", "..") for part in pure_image.parts):
                raise ModManagerError(f"Ruta image no segura en {mod_id}: {image}")
            image_path = (mod_root / Path(*pure_image.parts)).resolve()
            try:
                image_path.relative_to(mod_root.resolve())
            except ValueError as exc:
                raise ModManagerError(f"La imagen sale de la carpeta del mod: {image}") from exc
            if not image_path.is_file() or image_path.is_symlink():
                raise ModManagerError(f"Falta la imagen del mod o no es un archivo normal: {image}")
            if image_path.suffix.lower() not in (".png", ".jpg", ".jpeg", ".bmp", ".gif"):
                raise ModManagerError(f"Formato de imagen no admitido en {mod_id}: {image}")
            size = image_path.stat().st_size
            if size <= 0 or size > 4 * 1024 * 1024:
                raise ModManagerError(f"La imagen de {mod_id} debe medir entre 1 byte y 4 MiB.")
            image = pure_image.as_posix()

        files_raw = raw.get("files", [])
        if builtin is None:
            if "files" not in raw or not isinstance(files_raw, list) or not files_raw:
                raise ModManagerError(f"El mod {mod_id} debe declarar al menos un archivo en files.")
        elif not isinstance(files_raw, list):
            raise ModManagerError(f"files debe ser una lista en {mod_id}.")

        files: list[ModFile] = []
        seen_targets: set[str] = set()
        for index, item in enumerate(files_raw):
            if not isinstance(item, dict) or set(item) - {"source", "target", "sha256"}:
                raise ModManagerError(f"Entrada files[{index}] no válida en {mod_id}.")
            if "source" not in item or "target" not in item:
                raise ModManagerError(f"files[{index}] necesita source y target en {mod_id}.")
            source = self._string(item["source"], f"files[{index}].source")
            source_pure = PurePosixPath(source)
            if "\\" in source or source_pure.is_absolute() or any(part in ("", ".", "..") for part in source_pure.parts):
                raise ModManagerError(f"Ruta source no segura en {mod_id}: {source}")
            source_path = (mod_root / Path(*source_pure.parts)).resolve()
            try:
                source_path.relative_to(mod_root.resolve())
            except ValueError as exc:
                raise ModManagerError(f"El archivo source sale de la carpeta del mod: {source}") from exc
            if not source_path.is_file() or source_path.is_symlink():
                raise ModManagerError(f"Falta el archivo del mod o no es un archivo normal: {source}")

            target = self._safe_target(item["target"])
            if target.casefold() in seen_targets:
                raise ModManagerError(f"El mod {mod_id} declara dos veces el destino {target}.")
            seen_targets.add(target.casefold())

            checksum = item.get("sha256")
            if checksum is not None:
                if not isinstance(checksum, str) or not SHA256_RE.fullmatch(checksum):
                    raise ModManagerError(f"SHA-256 no válido para {mod_id}:{source}.")
                actual = self._sha256(source_path)
                if actual.casefold() != checksum.casefold():
                    raise ModManagerError(f"El hash SHA-256 no coincide para {mod_id}:{source}.")
                checksum = checksum.lower()
            files.append(ModFile(source, target, checksum, source_path))

        return Mod(
            mod_id=mod_id,
            name=name,
            version=version,
            description=description,
            priority=priority,
            supported_game_versions=game_versions,
            dependencies=dependencies,
            conflicts=conflicts,
            root=mod_root,
            files=tuple(files),
            image=image,
            builtin=builtin,
        )

    @staticmethod
    def _sha256(path: Path) -> str:
        digest = hashlib.sha256()
        try:
            with path.open("rb") as stream:
                for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                    digest.update(chunk)
        except OSError as exc:
            raise ModManagerError(f"No se puede leer {path}: {exc}") from exc
        return digest.hexdigest()

    def list_mods(self) -> list[Mod]:
        if not self.mods_dir.exists():
            return []
        mods: list[Mod] = []
        for child in sorted(self.mods_dir.iterdir(), key=lambda p: p.name.casefold()):
            if child.is_dir() and (child / MANIFEST_NAME).exists():
                mods.append(self.load_mod(child.name))
        return mods

    def profile_path(self, profile_name: str) -> Path:
        profile_name = self._identifier(profile_name, "Nombre del perfil")
        return self.profiles_dir / f"{profile_name}.json"

    def create_profile(self, profile_name: str, game_version: str) -> Path:
        self.initialise()
        path = self.profile_path(profile_name)
        if path.exists():
            raise ModManagerError(f"El perfil ya existe: {path}")
        game_version = self._string(game_version, "game_version")
        data = {
            "schema_version": SCHEMA_VERSION,
            "name": profile_name,
            "game_version": game_version,
            "enabled_mods": [],
        }
        path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        return path

    def load_profile(self, profile_name: str) -> dict[str, Any]:
        path = self.profile_path(profile_name)
        if not path.is_file():
            raise ModManagerError(f"No existe el perfil '{profile_name}'.")
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            raise ModManagerError(f"No se puede leer el perfil {path}: {exc}") from exc
        if not isinstance(data, dict) or data.get("schema_version") != SCHEMA_VERSION:
            raise ModManagerError(f"Esquema de perfil no válido: {path}")
        if data.get("name") != profile_name or not isinstance(data.get("game_version"), str):
            raise ModManagerError(f"Metadatos de perfil no válidos: {path}")
        enabled = data.get("enabled_mods")
        if not isinstance(enabled, list):
            raise ModManagerError(f"enabled_mods debe ser una lista en {path}.")
        data["enabled_mods"] = [self._identifier(x, "ID de mod activado") for x in enabled]
        if len(set(data["enabled_mods"])) != len(data["enabled_mods"]):
            raise ModManagerError(f"El perfil contiene IDs de mod duplicados: {path}")
        return data

    def _save_profile(self, profile_name: str, data: dict[str, Any]) -> None:
        path = self.profile_path(profile_name)
        tmp = path.with_suffix(".json.tmp")
        tmp.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        tmp.replace(path)

    def enable_mod(self, profile_name: str, mod_id: str) -> list[str]:
        profile = self.load_profile(profile_name)
        enabled = set(profile["enabled_mods"])
        visiting: set[str] = set()
        added: list[str] = []
        loaded: dict[str, Mod] = {}

        def add(current_id: str) -> None:
            if current_id in enabled:
                return
            if current_id in visiting:
                cycle = " -> ".join((*visiting, current_id))
                raise ModManagerError(f"Ciclo de dependencias detectado: {cycle}")
            visiting.add(current_id)
            mod = loaded.get(current_id) or self.load_mod(current_id)
            loaded[current_id] = mod
            if mod.supported_game_versions and profile["game_version"] not in mod.supported_game_versions:
                raise ModManagerError(
                    f"El mod {current_id} no admite la versión del juego {profile['game_version']}."
                )
            for dependency in mod.dependencies:
                add(dependency)
            for other_id in enabled | set(added):
                other = loaded.get(other_id) or self.load_mod(other_id)
                if other_id in mod.conflicts or current_id in other.conflicts:
                    raise ModManagerError(f"Conflicto entre los mods {current_id} y {other_id}.")
            visiting.remove(current_id)
            enabled.add(current_id)
            added.append(current_id)

        add(self._identifier(mod_id, "ID del mod"))
        profile["enabled_mods"] = sorted(enabled)
        self._save_profile(profile_name, profile)
        return added

    def disable_mod(self, profile_name: str, mod_id: str, cascade: bool = False) -> list[str]:
        profile = self.load_profile(profile_name)
        enabled = set(profile["enabled_mods"])
        mod_id = self._identifier(mod_id, "ID del mod")
        if mod_id not in enabled:
            raise ModManagerError(f"El mod {mod_id} no está activado en {profile_name}.")

        reverse_dependencies: dict[str, set[str]] = {item: set() for item in enabled}
        for item in enabled:
            mod = self.load_mod(item)
            for dependency in mod.dependencies:
                if dependency in enabled:
                    reverse_dependencies[dependency].add(item)

        removal = {mod_id}
        queue = [mod_id]
        while queue:
            current = queue.pop()
            for dependent in reverse_dependencies[current]:
                if dependent not in removal:
                    removal.add(dependent)
                    queue.append(dependent)
        if len(removal) > 1 and not cascade:
            dependents = ", ".join(sorted(removal - {mod_id}))
            raise ModManagerError(
                f"No se puede desactivar {mod_id}: depende de él {dependents}. Usa --cascade para retirarlos también."
            )
        profile["enabled_mods"] = sorted(enabled - removal)
        self._save_profile(profile_name, profile)
        return sorted(removal)

    def resolve_profile(self, profile_name: str) -> dict[str, Any]:
        profile = self.load_profile(profile_name)
        mods = {mod_id: self.load_mod(mod_id) for mod_id in profile["enabled_mods"]}
        game_version = profile["game_version"]

        for mod in mods.values():
            if mod.supported_game_versions and game_version not in mod.supported_game_versions:
                raise ModManagerError(
                    f"El mod {mod.mod_id} no admite la versión del juego {game_version}."
                )
            for dependency in mod.dependencies:
                if dependency not in mods:
                    raise ModManagerError(
                        f"Falta la dependencia {dependency} requerida por {mod.mod_id}."
                    )
            for conflict in mod.conflicts:
                if conflict in mods:
                    raise ModManagerError(f"Conflicto declarado entre {mod.mod_id} y {conflict}.")

        indegree = {mod_id: 0 for mod_id in mods}
        dependents: dict[str, list[str]] = {mod_id: [] for mod_id in mods}
        for mod in mods.values():
            for dependency in mod.dependencies:
                indegree[mod.mod_id] += 1
                dependents[dependency].append(mod.mod_id)

        ready: list[tuple[int, str]] = []
        for mod_id, degree in indegree.items():
            if degree == 0:
                heapq.heappush(ready, (mods[mod_id].priority, mod_id))
        load_order: list[str] = []
        while ready:
            _, mod_id = heapq.heappop(ready)
            load_order.append(mod_id)
            for dependent in dependents[mod_id]:
                indegree[dependent] -= 1
                if indegree[dependent] == 0:
                    heapq.heappush(ready, (mods[dependent].priority, dependent))
        if len(load_order) != len(mods):
            raise ModManagerError("Ciclo de dependencias entre los mods activados.")

        owners: dict[str, tuple[str, ModFile]] = {}
        overrides: list[dict[str, Any]] = []
        for mod_id in load_order:
            mod = mods[mod_id]
            for file in mod.files:
                key = file.target.casefold()
                previous = owners.get(key)
                if previous is not None:
                    previous_mod, previous_file = previous
                    previous_priority = mods[previous_mod].priority
                    if previous_priority == mod.priority:
                        raise ModManagerError(
                            f"Conflicto de recursos: {previous_mod} y {mod_id} usan {file.target} con la misma prioridad."
                        )
                    if previous_priority > mod.priority:
                        overrides.append({
                            "target": file.target,
                            "kept_mod": previous_mod,
                            "ignored_mod": mod_id,
                            "reason": "El mod con prioridad numérica más alta prevalece.",
                        })
                        continue
                    overrides.append({
                        "target": file.target,
                        "kept_mod": mod_id,
                        "replaced_mod": previous_mod,
                        "reason": "El mod con prioridad numérica más alta prevalece.",
                    })
                owners[key] = (mod_id, file)

        return {
            "profile": profile,
            "load_order": load_order,
            "mods": mods,
            "owners": owners,
            "overrides": overrides,
        }

    def build_overlay(self, profile_name: str, output_name: str | None = None) -> Path:
        resolution = self.resolve_profile(profile_name)
        output_name = output_name or profile_name
        output_name = self._identifier(output_name, "Nombre de la carpeta overlay")
        self.overlays_dir.mkdir(parents=True, exist_ok=True)
        output_dir = (self.overlays_dir / output_name).resolve()
        try:
            output_dir.relative_to(self.overlays_dir.resolve())
        except ValueError as exc:
            raise ModManagerError("La ruta de salida sale de mod-overlays.") from exc
        if output_dir.exists():
            raise ModManagerError(f"La carpeta overlay ya existe; no se sobrescribe: {output_dir}")

        output_dir.mkdir(parents=False)
        try:
            files_report: list[dict[str, Any]] = []
            for mod_id, file in sorted(
                resolution["owners"].values(), key=lambda item: item[1].target.casefold()
            ):
                mod = resolution["mods"][mod_id]
                destination = output_dir.joinpath(*PurePosixPath(file.target).parts)
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(file.source_path, destination)
                digest = self._sha256(destination)
                files_report.append({
                    "target": file.target,
                    "source_mod": mod_id,
                    "source_file": file.source,
                    "sha256": digest,
                })

            manifest = {
                "schema_version": 1,
                "profile": resolution["profile"]["name"],
                "game_version": resolution["profile"]["game_version"],
                "load_order": resolution["load_order"],
                "overrides": resolution["overrides"],
                "files": files_report,
                "runtime_mounted": False,
                "note": "Este overlay es una carpeta de staging; el runtime aún no lo monta automáticamente.",
            }
            (output_dir / "overlay-manifest.json").write_text(
                json.dumps(manifest, indent=2, ensure_ascii=False) + "\n",
                encoding="utf-8",
            )
        except Exception:
            shutil.rmtree(output_dir)
            raise
        return output_dir


def _print_json(value: Any) -> None:
    def default(item: Any) -> Any:
        if isinstance(item, Path):
            return str(item)
        return str(item)
    print(json.dumps(value, indent=2, ensure_ascii=False, default=default))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Valida mods offline, perfiles y carpetas overlay sin editar los archivos originales del juego."
    )
    parser.add_argument("--project-root", type=Path, default=Path(__file__).resolve().parents[1])
    commands = parser.add_subparsers(dest="command", required=True)

    commands.add_parser("init", help="Crea mods/, profiles/ y mod-overlays/.")

    commands.add_parser("list", help="Valida y enumera los manifiestos de mods instalados.")

    validate = commands.add_parser("validate", help="Valida un mod por su ID.")
    validate.add_argument("mod_id")

    create = commands.add_parser("create-profile", help="Crea un perfil vacío.")
    create.add_argument("name")
    create.add_argument("--game-version", required=True)

    enable = commands.add_parser("enable", help="Activa un mod y añade sus dependencias.")
    enable.add_argument("profile")
    enable.add_argument("mod_id")

    disable = commands.add_parser("disable", help="Desactiva un mod.")
    disable.add_argument("profile")
    disable.add_argument("mod_id")
    disable.add_argument("--cascade", action="store_true")

    resolve = commands.add_parser("resolve", help="Comprueba dependencias, conflictos y prioridad.")
    resolve.add_argument("profile")

    build = commands.add_parser("build-overlay", help="Crea una carpeta overlay independiente.")
    build.add_argument("profile")
    build.add_argument("--name")

    args = parser.parse_args(argv)
    manager = ModManager(args.project_root)

    try:
        if args.command == "init":
            manager.initialise()
            print(f"Estructura de mods inicializada en {manager.root}.")
        elif args.command == "list":
            manager.initialise()
            _print_json([
                {
                    "id": mod.mod_id,
                    "name": mod.name,
                    "version": mod.version,
                    "priority": mod.priority,
                    "files": len(mod.files),
                    "image": mod.image,
                    "builtin": mod.builtin,
                }
                for mod in manager.list_mods()
            ])
        elif args.command == "validate":
            mod = manager.load_mod(args.mod_id)
            _print_json({
                "id": mod.mod_id,
                "name": mod.name,
                "version": mod.version,
                "priority": mod.priority,
                "files": len(mod.files),
                "image": mod.image,
                "builtin": mod.builtin,
                "dependencies": mod.dependencies,
                "conflicts": mod.conflicts,
            })
        elif args.command == "create-profile":
            path = manager.create_profile(args.name, args.game_version)
            print(f"Perfil creado: {path}")
        elif args.command == "enable":
            added = manager.enable_mod(args.profile, args.mod_id)
            print("Activados: " + ", ".join(added))
        elif args.command == "disable":
            removed = manager.disable_mod(args.profile, args.mod_id, args.cascade)
            print("Desactivados: " + ", ".join(removed))
        elif args.command == "resolve":
            result = manager.resolve_profile(args.profile)
            _print_json({
                "profile": result["profile"],
                "load_order": result["load_order"],
                "overrides": result["overrides"],
                "resource_files": len(result["owners"]),
                "runtime_mounted": False,
            })
        elif args.command == "build-overlay":
            output = manager.build_overlay(args.profile, args.name)
            print(f"Overlay creado sin modificar el juego: {output}")
        else:
            raise ModManagerError(f"Comando no reconocido: {args.command}")
        return 0
    except (ModManagerError, OSError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
