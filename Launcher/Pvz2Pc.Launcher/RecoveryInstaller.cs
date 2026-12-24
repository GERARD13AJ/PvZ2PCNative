using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.IO;

namespace Pvz2Pc.Launcher;

public sealed record RecoveryInstallResult(bool Installed, string Message);

/// <summary>One-time, hash-pinned import of the user's preserved M0.8.46g recovery copy.</summary>
public static class RecoveryInstaller
{
    private const string RuntimeId = "m0846g-2b05ed43";
    private const string ExecutableHash = "2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981";
    private const string ZlibHash = "9B84A9ED2A063E2F97F3A4064573A67A7335AEAE98FBC83186520503724C6ACD";
    private const string SoHash = "D76027827C303063A7A704C3BDFD97A2C9169DC2E4AD003EF43861B6F6A280AF";
    private const string CxxHash = "AF383654DAF4CF0829615460419A180F84EDD9D8BF51AA0F81ED0DB811BF8491";
    private const string NimbleHash = "25E971A1D9CC283284B24ED35EF4CC2151592E92E1399A0EE1A679E125F08586";
    private const string ObbHash = "7EF2889B9A56BC208405304DB2AAF238EE532F858A7BCBE73F98AD8966AA589B";
    private const string PackageName = "com.ea.game.pvz2_row";
    private const uint VersionCode = 1064;
    private const string GameVersion = "13.5.2";

    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNameCaseInsensitive = true
    };

    public static RecoveryInstallResult TryInstall(
        LauncherStore store,
        LauncherState state,
        string applicationBaseDirectory)
    {
        state.EngineRuntimes ??= [];
        /* Once means once: with any engine here it must not come back at every start and undo what the player chose
         * (2026-12-24: it kept adding a second 13.5.2 and setting one profile to M0.8.46). */
        if (state.EngineRuntimes.Count > 0)
            return new(false, "");
        EngineRuntime? alreadyRegistered = state.EngineRuntimes.FirstOrDefault(x =>
            string.Equals(x.Id, RuntimeId, StringComparison.Ordinal));
        GameBuild? registeredBuild = alreadyRegistered?.SupportedBuildIds
            .Select(id => state.Builds.FirstOrDefault(b => string.Equals(b.Id, id, StringComparison.Ordinal)))
            .FirstOrDefault(x => x != null);
        if (alreadyRegistered != null && registeredBuild != null)
        {
            PlayerProfile? existingTestProfile = state.Profiles.FirstOrDefault(x =>
                string.Equals(x.Name, "Prueba M0.8.46g", StringComparison.Ordinal) && !x.Archived);
            if (existingTestProfile == null)
            {
                existingTestProfile = new PlayerProfile { Name = "Prueba M0.8.46g" };
                state.Profiles.Add(existingTestProfile);
            }
            existingTestProfile.PreferredBuildId = registeredBuild.Id;
            existingTestProfile.PreferredEngineRuntimeId = RuntimeId;
            // Preserve the user's active profile. The runtime is globally registered;
            // each profile still receives its own save and preferences directories.
            alreadyRegistered.IsolatedProfileId = "";
            if (state.Profiles.FirstOrDefault(x =>
                    string.Equals(x.Id, state.ActiveProfileId, StringComparison.Ordinal) && !x.Archived) == null)
                state.ActiveProfileId = existingTestProfile.Id;
            state.RuntimePath = "";
            state.SchemaVersion = 3;
            return new(false, "M0.8.46g ya está registrado; sus hashes se volverán a verificar al pulsar JUGAR.");
        }
        string? recoveryRoot = FindRecoveryRoot(applicationBaseDirectory);
        if (recoveryRoot == null)
            return new(false, "No se encontró la recuperación local de M0.8.46g.");

        try
        {
            InstallVerifiedRecovery(store, state, recoveryRoot);
            return new(true, "M0.8.46g se registró como motor experimental con archivos verificados.");
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException or JsonException or ArgumentException)
        {
            return new(false, "No se pudo registrar M0.8.46g: " + ex.Message);
        }
    }

    private static void InstallVerifiedRecovery(LauncherStore store, LauncherState state, string root)
    {
        string manifestPath = Path.Combine(root, "manifest.json");
        if (!File.Exists(manifestPath))
            throw new FileNotFoundException("Falta el manifiesto de recuperación.", manifestPath);

        RecoveryManifest manifest = JsonSerializer.Deserialize<RecoveryManifest>(File.ReadAllText(manifestPath), JsonOptions)
            ?? throw new InvalidDataException("El manifiesto de recuperación está vacío.");

        string sourceExe = Path.Combine(root, "pvz2native.exe");
        string sourceZlib = Path.Combine(root, "z.dll");
        string sourceVersion = Path.Combine(root, "M0.8.46g-VERSION.txt");
        string sourceGame = Path.Combine(root, "GameVersion");
        string sourceSo = Path.Combine(sourceGame, "libPVZ2.so");
        string sourceCxx = Path.Combine(sourceGame, "libc++_shared.so");
        string sourceNimble = Path.Combine(sourceGame, "libNimble.so");
        string sourceObb = Path.Combine(sourceGame, "main.1064.com.ea.game.pvz2_row.obb");

        VerifyManifestFile(manifest, "pvz2native.exe", sourceExe, ExecutableHash);
        VerifyManifestFile(manifest, "z.dll", sourceZlib, ZlibHash);
        VerifyManifestFile(manifest, "libPVZ2.so", sourceSo, SoHash);
        VerifyManifestFile(manifest, "libc++_shared.so", sourceCxx, CxxHash);
        VerifyManifestFile(manifest, "libNimble.so", sourceNimble, NimbleHash);
        VerifyManifestFile(manifest, "main.1064.com.ea.game.pvz2_row.obb", sourceObb, ObbHash);
        VerifyManifestFile(manifest, "M0.8.46g-VERSION.txt", sourceVersion,
            "E3A287A4DA6688E2FFD10A91EE17698906B923CBA69C66351FA512DD3C183F71");

        var sourceDependencies = new Dictionary<string, string>(StringComparer.Ordinal)
        {
            ["libc++_shared.so"] = CxxHash,
            ["libNimble.so"] = NimbleHash
        };
        ElfDependencyReport dependencyReport = ElfDependencyInspector
            .ResolveClosureAsync(sourceSo, sourceDependencies).GetAwaiter().GetResult();
        if (dependencyReport.Architecture != "ARM32" || dependencyReport.PackagedLibraries.Count != 2)
            throw new InvalidDataException("Las dependencias ELF de la recuperación no coinciden con el perfil ARM32 esperado.");

        GameBuild? previousBuild = state.Builds.FirstOrDefault(x =>
            string.Equals(x.PackageName, PackageName, StringComparison.Ordinal) &&
            x.VersionCode == VersionCode &&
            string.Equals(x.SoSha256, SoHash, StringComparison.OrdinalIgnoreCase) &&
            string.Equals(x.ObbSha256, ObbHash, StringComparison.OrdinalIgnoreCase));

        string obbPath = previousBuild?.ObbPath ?? sourceObb;
        if (!File.Exists(obbPath) || HashFile(obbPath) != ObbHash)
            throw new InvalidDataException("El OBB 13.5.2 registrado no coincide con el hash del manifiesto.");

        string buildIdentity = string.Join("\n", PackageName, VersionCode, GameVersion, "ARM32", SoHash, ObbHash,
            string.Join("\n", dependencyReport.PackagedLibraries.Select(x => x.Name + ":" + x.Sha256)));
        string buildId = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(buildIdentity))).ToLowerInvariant();
        string gameVersionDirectory = Path.Combine(store.GameVersionsDirectory, buildId);
        string nativeDirectory = Path.Combine(gameVersionDirectory, "native");
        InstallNativeDirectory(nativeDirectory, sourceSo, sourceDependencies);

        string runtimeDirectory = Path.Combine(store.EngineRuntimesDirectory, RuntimeId);
        InstallRuntimeDirectory(runtimeDirectory, sourceExe, sourceZlib, sourceVersion);

        string soPath = Path.Combine(nativeDirectory, "libPVZ2.so");
        var installedSo = new FileInfo(soPath);
        var installedObb = new FileInfo(obbPath);
        GameBuild build = state.Builds.FirstOrDefault(x => x.Id == buildId) ?? new GameBuild
        {
            Id = buildId,
            DisplayName = GameVersion,
            SoPath = soPath,
            ObbPath = obbPath,
            Architecture = "ARM32",
            PackageName = PackageName,
            VersionName = GameVersion,
            VersionCode = VersionCode,
            PackageSha256 = previousBuild?.PackageSha256 ?? "",
            SourceLabel = previousBuild?.SourceLabel ?? "Archivos de juego aportados localmente; origen no verificado.",
            SoSha256 = SoHash,
            ObbSha256 = ObbHash,
            NativeLibraries = dependencyReport.PackagedLibraries.ToList(),
            SoLength = installedSo.Length,
            ObbLength = installedObb.Length,
            SoLastWriteUtcTicks = installedSo.LastWriteTimeUtc.Ticks,
            ObbLastWriteUtcTicks = installedObb.LastWriteTimeUtc.Ticks,
            RegisteredUtc = DateTime.UtcNow,
            Provenance = "Instalación aislada M0.8.46g; libPVZ2.so y dependencias verificadas contra RECUPERACION_M0846_TEST/manifest.json. OBB existente reutilizado sin modificar."
        };
        if (!state.Builds.Any(x => x.Id == build.Id))
            state.Builds.Add(build);
        else
            ValidateRegisteredBuild(
                state.Builds.First(x => x.Id == build.Id),
                sourceDependencies,
                dependencyReport.PackagedLibraries);

        var existingRuntime = state.EngineRuntimes.FirstOrDefault(x =>
            string.Equals(x.Id, RuntimeId, StringComparison.Ordinal));
        var runtime = existingRuntime ?? new EngineRuntime
        {
            Id = RuntimeId,
            DisplayName = "M0.8.46g",
            Version = "M0.8.46 (build m0846g)",
            ExecutablePath = Path.Combine(runtimeDirectory, "pvz2native.exe"),
            ExecutableSha256 = ExecutableHash,
            Status = "Experimental",
            SourceLabel = "Copia aislada M0.8.46g, verificada por SHA-256; plantación manual y estabilidad prolongada pendientes.",
            RequiredFiles =
            [
                new EngineRuntimeFile { Name = "z.dll", Sha256 = ZlibHash, Length = new FileInfo(Path.Combine(runtimeDirectory, "z.dll")).Length },
                new EngineRuntimeFile { Name = "VERSION.txt", Sha256 = "E3A287A4DA6688E2FFD10A91EE17698906B923CBA69C66351FA512DD3C183F71", Length = new FileInfo(Path.Combine(runtimeDirectory, "VERSION.txt")).Length }
            ],
            SupportedBuildIds = [buildId],
            RegisteredUtc = DateTime.UtcNow
        };
        if (existingRuntime == null)
            state.EngineRuntimes.Add(runtime);
        else
        {
            ValidateRegisteredRuntime(existingRuntime);
            if (!existingRuntime.SupportedBuildIds.Contains(buildId, StringComparer.Ordinal))
                existingRuntime.SupportedBuildIds.Add(buildId);
        }

        PlayerProfile? testProfile = state.Profiles.FirstOrDefault(x =>
            string.Equals(x.Name, "Prueba M0.8.46g", StringComparison.Ordinal) && !x.Archived);
        if (testProfile == null)
        {
            testProfile = new PlayerProfile { Name = "Prueba M0.8.46g" };
            state.Profiles.Add(testProfile);
        }
        testProfile.PreferredBuildId = buildId;
        testProfile.PreferredEngineRuntimeId = RuntimeId;
        runtime.IsolatedProfileId = "";
        if (state.Profiles.FirstOrDefault(x =>
                string.Equals(x.Id, state.ActiveProfileId, StringComparison.Ordinal) && !x.Archived) == null)
            state.ActiveProfileId = testProfile.Id;
        state.RuntimePath = ""; // discard the stale development path; it is never used for launching.
        state.SchemaVersion = 3;
    }

    private static void ValidateRegisteredBuild(
        GameBuild build,
        IReadOnlyDictionary<string, string> expectedDependencies,
        IReadOnlyList<ElfDependencyFile> expectedDependencyFiles)
    {
        if (build.SoPath.Length == 0 || !File.Exists(build.SoPath) || HashFile(build.SoPath) != SoHash ||
            build.ObbPath.Length == 0 || !File.Exists(build.ObbPath) || HashFile(build.ObbPath) != ObbHash)
            throw new InvalidDataException("Ya existe una instalación con el mismo ID, pero sus archivos no coinciden. No se ha sobrescrito.");

        ElfDependencyReport existing = ElfDependencyInspector
            .ResolveClosureAsync(build.SoPath, expectedDependencies).GetAwaiter().GetResult();
        if (existing.PackagedLibraries.Count != expectedDependencyFiles.Count ||
            existing.PackagedLibraries.Any(x => !expectedDependencyFiles.Any(y =>
                string.Equals(x.Name, y.Name, StringComparison.Ordinal) &&
                string.Equals(x.Sha256, y.Sha256, StringComparison.OrdinalIgnoreCase))))
            throw new InvalidDataException("La instalación registrada no tiene la clausura ELF esperada; no se ha sobrescrito.");
    }

    private static void ValidateRegisteredRuntime(EngineRuntime runtime)
    {
        if (!File.Exists(runtime.ExecutablePath) || HashFile(runtime.ExecutablePath) != ExecutableHash)
            throw new InvalidDataException("El motor M0.8.46g ya registrado no coincide con su SHA-256; no se ha sobrescrito.");
        foreach (EngineRuntimeFile required in runtime.RequiredFiles ?? [])
        {
            string path = Path.Combine(Path.GetDirectoryName(runtime.ExecutablePath)!, required.Name);
            if (!File.Exists(path) || HashFile(path) != required.Sha256)
                throw new InvalidDataException("Falta un archivo validado del motor M0.8.46g: " + required.Name);
        }
    }

    private static void InstallNativeDirectory(
        string destination,
        string sourceSo,
        IReadOnlyDictionary<string, string> expectedDependencies)
    {
        string parent = Path.GetDirectoryName(destination)!;
        Directory.CreateDirectory(parent);
        if (Directory.Exists(destination))
        {
            var expectedNames = expectedDependencies.Keys.Append("libPVZ2.so").ToHashSet(StringComparer.Ordinal);
            string[] actualLibraries = Directory.GetFiles(destination, "*.so", SearchOption.TopDirectoryOnly)
                .Select(Path.GetFileName).Where(x => x != null).Cast<string>().ToArray();
            if (actualLibraries.Any(x => !expectedNames.Contains(x)) || expectedNames.Any(x => !actualLibraries.Contains(x, StringComparer.Ordinal)))
                throw new InvalidDataException("La instalación nativa existente contiene dependencias ausentes o adicionales; no se ha sobrescrito.");
            foreach (var dependency in expectedDependencies)
            {
                string path = Path.Combine(destination, dependency.Key);
                if (!File.Exists(path) || HashFile(path) != dependency.Value)
                    throw new InvalidDataException("Ya existe una instalación nativa incompleta; no se ha sobrescrito: " + path);
            }
            string existingSo = Path.Combine(destination, "libPVZ2.so");
            if (!File.Exists(existingSo) || HashFile(existingSo) != SoHash)
                throw new InvalidDataException("Ya existe una biblioteca principal distinta; no se ha sobrescrito.");
            return;
        }

        string staging = Path.Combine(parent, ".native-install-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(staging);
        try
        {
            CopyVerified(sourceSo, Path.Combine(staging, "libPVZ2.so"), SoHash);
            foreach (var dependency in expectedDependencies)
                CopyVerified(Path.Combine(Path.GetDirectoryName(sourceSo)!, dependency.Key),
                    Path.Combine(staging, dependency.Key), dependency.Value);
            Directory.Move(staging, destination);
        }
        catch
        {
            try { if (Directory.Exists(staging)) Directory.Delete(staging, true); } catch { }
            throw;
        }
    }

    private static void InstallRuntimeDirectory(string destination, string sourceExe, string sourceZlib, string sourceVersion)
    {
        string parent = Path.GetDirectoryName(destination)!;
        Directory.CreateDirectory(parent);
        if (Directory.Exists(destination))
        {
            foreach (var expected in new[]
                     {
                         ("pvz2native.exe", ExecutableHash), ("z.dll", ZlibHash), ("VERSION.txt", "E3A287A4DA6688E2FFD10A91EE17698906B923CBA69C66351FA512DD3C183F71")
                     })
            {
                string path = Path.Combine(destination, expected.Item1);
                if (!File.Exists(path) || HashFile(path) != expected.Item2)
                    throw new InvalidDataException("Ya existe un motor M0.8.46g con archivos distintos; no se ha sobrescrito.");
            }
            return;
        }

        string staging = Path.Combine(parent, ".runtime-install-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(staging);
        try
        {
            CopyVerified(sourceExe, Path.Combine(staging, "pvz2native.exe"), ExecutableHash);
            CopyVerified(sourceZlib, Path.Combine(staging, "z.dll"), ZlibHash);
            CopyVerified(sourceVersion, Path.Combine(staging, "VERSION.txt"),
                "E3A287A4DA6688E2FFD10A91EE17698906B923CBA69C66351FA512DD3C183F71");
            Directory.Move(staging, destination);
        }
        catch
        {
            try { if (Directory.Exists(staging)) Directory.Delete(staging, true); } catch { }
            throw;
        }
    }

    private static void VerifyManifestFile(RecoveryManifest manifest, string name, string path, string expectedHash)
    {
        RecoveryManifestFile? entry = manifest.Files.FirstOrDefault(x =>
            string.Equals(Path.GetFileName(x.Destination), name, StringComparison.OrdinalIgnoreCase));
        if (entry == null || !string.Equals(entry.Verification, "PASS", StringComparison.OrdinalIgnoreCase) ||
            !string.Equals(entry.ExpectedSha256, expectedHash, StringComparison.OrdinalIgnoreCase) ||
            !string.Equals(entry.SourceSha256, expectedHash, StringComparison.OrdinalIgnoreCase) ||
            !string.Equals(entry.DestinationSha256, expectedHash, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("El manifiesto no acredita el hash esperado de «" + name + "».");
        if (!File.Exists(path))
            throw new FileNotFoundException("Falta el archivo de recuperación «" + name + "».", path);
        var info = new FileInfo(path);
        if (info.Length != entry.SizeBytes || !string.Equals(HashFile(path), expectedHash, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("Tamaño o SHA-256 incorrecto en el archivo de recuperación «" + name + "».");
    }

    private static void CopyVerified(string source, string destination, string expectedHash)
    {
        if (!string.Equals(HashFile(source), expectedHash, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("El origen cambió antes de instalarlo: " + source);
        File.Copy(source, destination, overwrite: false);
        if (!string.Equals(HashFile(destination), expectedHash, StringComparison.OrdinalIgnoreCase))
            throw new IOException("Falló la verificación de la copia: " + destination);
    }

    private static string HashFile(string path)
    {
        using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024);
        return Convert.ToHexString(SHA256.HashData(stream));
    }

    private static string? FindRecoveryRoot(string baseDirectory)
    {
        var directories = new List<string>();
        DirectoryInfo? current = new(baseDirectory);
        while (current != null)
        {
            directories.Add(current.FullName);
            directories.Add(Path.Combine(current.FullName, "PVZ2PC"));
            /* 2026-12-16: development folders were grouped under DESARROLLO. */
            directories.Add(Path.Combine(current.FullName, "DESARROLLO"));
            directories.Add(Path.Combine(current.FullName, "PVZ2PC", "DESARROLLO"));
            current = current.Parent;
        }
        directories.Add(@"D:\PVZ2PC"); // known user-selected recovery location; only used if it exists.
        directories.Add(@"D:\PVZ2PC\DESARROLLO");

        foreach (string directory in directories.Distinct(StringComparer.OrdinalIgnoreCase))
        {
            string candidate = Path.Combine(directory, "RECUPERACION_M0846_TEST");
            if (File.Exists(Path.Combine(candidate, "manifest.json")) &&
                File.Exists(Path.Combine(candidate, "pvz2native.exe")))
                return candidate;
        }
        return null;
    }

    private sealed class RecoveryManifest
    {
        public List<RecoveryManifestFile> Files { get; set; } = [];
    }

    private sealed class RecoveryManifestFile
    {
        [JsonPropertyName("destination")]
        public string Destination { get; set; } = "";

        [JsonPropertyName("source_sha256")]
        public string SourceSha256 { get; set; } = "";

        [JsonPropertyName("size_bytes")]
        public long SizeBytes { get; set; }

        [JsonPropertyName("destination_sha256")]
        public string DestinationSha256 { get; set; } = "";

        [JsonPropertyName("expected_sha256")]
        public string ExpectedSha256 { get; set; } = "";

        [JsonPropertyName("verification")]
        public string Verification { get; set; } = "";
    }
}
