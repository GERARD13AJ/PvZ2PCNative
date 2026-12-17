# PVZ2 PC Native Launcher — alpha 0.2

## Build

From the project root:

```powershell
dotnet build .\Launcher\Pvz2Pc.Launcher\Pvz2Pc.Launcher.csproj -c Release
dotnet run --project .\Launcher\Pvz2Pc.Launcher\Pvz2Pc.Launcher.csproj
```

Output:
`Launcher\Pvz2Pc.Launcher\bin\Release\net10.0-windows\PVZ2 PC Native Launcher.dll`

## Storage layout

The launcher stores state and the shared version library under:

`%LOCALAPPDATA%\PVZ2PCNative`

- `Launcher\state.json` — profile/build index and runtime path.
- `GameVersions\<content key>\libPVZ2.so` and the matching `.obb` — one shared copy per unique package/version/library/OBB content.
- `Mods\` — integrated folder (runtime overlay mounting is not implemented yet).
- `Profiles\<profile UUID>\Preferences\<build ID>\` — native `prefs.dat` store for that local profile and version.
- `Profiles\<profile UUID>\GameData\<build ID>\userdata\` — native `No_Backup` data for that local profile and version.
- `Sessions\<profile UUID>\<build ID>\config.ini` — runtime configuration generated for each profile/version pair.

A profile stores its preferred build ID. Two profiles can use the same build without duplicating its game files; each profile points to its own preference and userdata folders. This is a path-level design and has not yet been proven through real gameplay file I/O.

## Catalog and package import

The Catalog tab contains an initial hand-checked list of international (ROW) and North America (NA) releases. Sources are archive pages, not EA distribution APIs.

- The source button opens the release page in the browser.
- The launcher watches the standard Windows Downloads folder and attempts to import an APK/XAPK/APKM/ZIP after the download finishes.
- If the browser saves to a different location, use **Import downloaded file**.
- The importer reads nested APKs without extracting the complete archive, parses AndroidManifest.xml, checks package name and versionCode, finds `libPVZ2.so`, checks the ELF machine/architecture, and requires the OBB filename to match the package/versionCode.
- ARM32 is selected when both ARM32 and ARM64 variants are present.
- The launcher stores only the runtime `.so` and OBB in the shared `GameVersions` directory; it does not store or redistribute the original APK archive.
- Identical runtime assets are deduplicated by content-derived key. Existing stored files are re-hashed before reuse.
- For the catalogued 13.5.2 bundle, the launcher checks the published APKMirror bundle SHA-256 before registering the files.

**Download limitation:** APKMirror does not provide a supported public direct-download API for this workflow and can block automated download managers. The launcher therefore opens the provider's page rather than scraping/bypassing its download flow. The user still has to press the provider's own download control. Import after the download is automatic when the file lands in the standard Downloads folder; a manual file picker is available otherwise.

**Trust limitation:** an archive source's review label is not a guarantee that a file is virus-free. The launcher currently calculates SHA-256, and checks the pinned 13.5.2 bundle hash when available, but it does not yet verify the Android signing certificate or run an antivirus scan. The page selected in the catalog is not proof of the actual origin of a file discovered in Downloads.

## Current capabilities

- Create, rename, archive and reactivate local player profiles in the launcher.
- Store one shared copy of each game version for all profiles.
- Assign each profile its own preferred game version.
- Separate profile/version save and userdata paths.
- Browse the initial catalogue and automatically import completed downloads from the standard Downloads folder.
- Import APK, XAPK, APKM and ZIP bundles with package/version/ELF/OBB validation.
- Verify a published whole-bundle SHA-256 where the catalogue has a pinned value.
- Recheck local `.so` and OBB SHA-256 hashes before launch.
- Generate profile/build-specific runtime configuration and launch the Windows x64 native runtime.

## Compatibility notes

The native version table documents ARM32 fingerprints for 1.6.10 (NA, OBB version code 7) and 4.5.2 (ROW, OBB version code 147). The local runtime has not yet been launched with either original package in this environment. A fingerprint match is not a substitute for testing the complete game.

The catalogued stock ROW 9.6.1 is **not** the same package as the Reflourished 9.6.1 fingerprint in the current engine table. Do not assume they are interchangeable.

ARM64 is experimental; guest thread creation/join is not complete. Unknown game builds are expected to be rejected by the native fingerprint detector.

## Known limitations

- The provider's own download button is still a user action; there is no direct automated APKMirror downloader.
- Android APK signing-certificate verification and antivirus scanning are not yet integrated.
- The in-game account/profile selector has not been implemented. Current profiles are local launcher profiles; they are not EA accounts or online logins.
- The native configuration currently sets `network = none`; online account services are not implemented.
- Per-profile save isolation is not verified until the real game has been run and every file read/write path traced.
- Mods are detected, but the native VFS does not mount overlays yet.
- No original PvZ2 package has been supplied in this workspace; real game boot, menus, levels, graphics, audio and controls remain untested.
- ARM64 remains experimental.

Never add proprietary APK/OBB/ELF/assets to Git or this launcher project.
