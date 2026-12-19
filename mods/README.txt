PVZ2 PC Native — offline mod workspace

Create one directory per mod:
  mods/<mod-id>/
    mod.json
    icon.png                 (optional image, or set "image" in mod.json)
    files/
      resources/
        example.rton

Manifest format (mod.json):
{
  "manifest_version": 1,
  "id": "example.mod",
  "name": "Example resource mod",
  "version": "1.0.0",
  "description": "Describe the change.",
  "priority": 100,
  "supported_game_versions": ["1.6.10"],
  "dependencies": [],
  "conflicts": [],
  "image": "icon.png",
  "files": [
    {
      "source": "files/resources/example.rton",
      "target": "resources/example.rton"
    }
  ]
}

Image field:
- Optional relative path inside the mod directory to a PNG, JPG/JPEG, BMP or GIF
  file of at most 4 MiB. Paths with "..", drive letters or links are rejected.
- If "image" is omitted, the Launcher and the mod manager look for icon.png,
  image.png, cover.png or preview.png in the mod root.
- The Launcher shows the image on the mod card in the Mods tab. If the image
  is invalid, the mod is rejected with a visible manifest error.

Built-in mods:
- "builtin": "mod_menu" marks the built-in Mod Menu mod (id "mod-menu"). It
  runs inside the engine and may omit "files" or leave the list empty.
- The canonical copy lives in mods/mod-menu/. The Launcher embeds its
  mod.json and icon.png and copies them to <data root>/Mods/mod-menu when
  missing. Its card in the Mods tab has the per-profile activation switch;
  the engine receives [mods] mod_menu = 1 only when that profile enables it.
- Unknown "builtin" values are rejected.

Rules:
- IDs use 2-64 lowercase characters from a-z, 0-9, dot, underscore, hyphen.
- source is a relative file inside the mod directory.
- target is a relative resource path inside the generated overlay.
- Optional SHA-256 is checked before a mod can be loaded.
- Higher numeric priority wins resource collisions. Equal-priority collisions are errors.
- Required dependencies load before the mod that uses them.
- Conflicts, dependency cycles and unsupported game versions are rejected.
- The tool never edits the original APK, OBB or extracted game files.

Commands from the project root:
  python tools\mod_manager.py init
  python tools\mod_manager.py list
  python tools\mod_manager.py validate example.mod
  python tools\mod_manager.py create-profile local-test --game-version 1.6.10
  python tools\mod_manager.py enable local-test example.mod
  python tools\mod_manager.py resolve local-test
  python tools\mod_manager.py build-overlay local-test

The generated folder is written to mod-overlays/<profile>/ and is never overwritten.
This is resource-overlay staging. In the Launcher's Mods tab, choose “Importar
overlay local” and select this generated folder. The Launcher checks the schema,
exact game version, safe resource paths and SHA-256 values, then copies only the
manifest-listed resources into a directory scoped to the selected user profile
and game build. Importing selects the overlay but leaves it disabled by default;
the activation switch enables it for that one profile/build. Disabling it keeps
the imported files in place.

The Launcher validates the manifest and every listed resource again immediately
before starting the engine. Only then does it write `[mods] resource_overlay = <path>`
to that session's `config.ini`. The native resolver maps matching game asset paths
under that read-only directory and falls back to the original OBB for missing paths.
The Launcher also requires the selected engine registration to declare
`SupportsResourceOverlay`; legacy runtimes default to unsupported. M0.8.46g predates
the resolver and must not be used for overlays. No gameplay or visual compatibility
claim is made until a registered supporting runtime is tested in-game.
This supports resource replacement only; it is not native code injection or a
complete scripting/gameplay mod API. The OBB and save data are not changed.
