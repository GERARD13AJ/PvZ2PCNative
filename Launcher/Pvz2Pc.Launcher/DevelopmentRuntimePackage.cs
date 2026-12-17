using System.Security.Cryptography;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace Pvz2Pc.Launcher;

public sealed record DevelopmentRuntimeImportResult(
    EngineRuntime Runtime,
    string ManifestSha256,
    bool AlreadyRegistered);

/// <summary>
/// Imports a hash-pinned, local development runtime into the shared runtime store.
/// Game files and profile data are never copied or changed by this operation.
/// </summary>
public static class DevelopmentRuntimePackage
{
    public const string ManifestFileName = "runtime-manifest.json";
    public const string ResourceOverlayCapability = "resource-overlay-v1";

    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNameCaseInsensitive = true
    };

    public static DevelopmentRuntimeImportResult Import(
        string executablePath,
        LauncherStore store,
        LauncherState state)
    {
        ArgumentNullException.ThrowIfNull(store);
        ArgumentNullException.ThrowIfNull(state);

        RuntimePackage package = Validate(executablePath, state);
        state.EngineRuntimes ??= [];
        state.Profiles ??= [];
        state.Builds ??= [];

        string runtimeId = "dev-" + package.ManifestSha256[..20].ToLowerInvariant();
        string runtimeDirectory = Path.Combine(store.EngineRuntimesDirectory, runtimeId);
        InstallPackageWithoutOverwrite(package, runtimeDirectory, store.EngineRuntimesDirectory);

        EngineRuntime runtime = new()
        {
            Id = runtimeId,
            DisplayName = package.Manifest.DisplayName.Trim(),
            Version = package.Manifest.Version.Trim(),
            ExecutablePath = Path.Combine(runtimeDirectory, package.Manifest.ExecutableName),
            ExecutableSha256 = package.Executable.Sha256,
            Status = "Development",
            DeclaredCapabilities = package.Manifest.Capabilities
                .Distinct(StringComparer.Ordinal)
                .OrderBy(x => x, StringComparer.Ordinal)
                .ToList(),
            SupportsResourceOverlay = package.Manifest.Capabilities.Contains(
                ResourceOverlayCapability, StringComparer.Ordinal),
            SourceLabel = "Paquete local verificado; manifiesto SHA-256 " + package.ManifestSha256 +
                          ". Las capacidades son declaraciones del paquete y requieren validación en juego.",
            RequiredFiles = package.Files
                .Where(x => !string.Equals(x.Name, package.Manifest.ExecutableName, StringComparison.OrdinalIgnoreCase))
                .Select(x => new EngineRuntimeFile { Name = x.Name, Sha256 = x.Sha256, Length = x.Length })
                .Append(new EngineRuntimeFile
                {
                    Name = ManifestFileName,
                    Sha256 = package.ManifestSha256,
                    Length = package.ManifestLength
                })
                .ToList(),
            SupportedBuildIds = package.Manifest.SupportedBuildIds.Distinct(StringComparer.Ordinal).ToList(),
            RegisteredUtc = DateTime.UtcNow
        };

        EngineRuntime? existing = state.EngineRuntimes.FirstOrDefault(x =>
            string.Equals(x.Id, runtimeId, StringComparison.Ordinal));
        if (existing != null)
        {
            if (!string.Equals(Path.GetFullPath(existing.ExecutablePath),
                    Path.GetFullPath(runtime.ExecutablePath), StringComparison.OrdinalIgnoreCase) ||
                !string.Equals(existing.ExecutableSha256, runtime.ExecutableSha256, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("El ID de runtime ya existe con otra ruta o hash. No se ha modificado el registro.");
            ValidateInstalledPackage(runtimeDirectory, package);
            return new(existing, package.ManifestSha256, true);
        }

        string isolatedBuildId = package.Manifest.SupportedBuildIds.FirstOrDefault(id =>
            state.Profiles.Any(profile =>
                string.Equals(profile.PreferredBuildId, id, StringComparison.Ordinal) &&
                !profile.Archived)) ?? package.Manifest.SupportedBuildIds[0];
        PlayerProfile isolatedProfile = new()
        {
            Name = "Prueba Dev " + package.ManifestSha256[..8].ToLowerInvariant(),
            PreferredBuildId = isolatedBuildId,
            PreferredEngineRuntimeId = runtimeId
        };
        runtime.IsolatedProfileId = isolatedProfile.Id;
        state.Profiles ??= [];
        state.Profiles.Add(isolatedProfile);
        state.EngineRuntimes.Add(runtime);
        return new(runtime, package.ManifestSha256, false);
    }

    private static RuntimePackage Validate(string executablePath, LauncherState state)
    {
        if (string.IsNullOrWhiteSpace(executablePath))
            throw new ArgumentException("Selecciona el ejecutable del runtime.", nameof(executablePath));

        string fullExecutablePath = Path.GetFullPath(executablePath);
        string sourceDirectory = Path.GetDirectoryName(fullExecutablePath)
            ?? throw new InvalidDataException("No se pudo determinar la carpeta del ejecutable.");
        RejectReparsePoint(sourceDirectory, "La carpeta del paquete no puede ser un enlace.");
        if (!File.Exists(fullExecutablePath))
            throw new FileNotFoundException("No se encontró el ejecutable seleccionado.", fullExecutablePath);
        RejectReparsePoint(fullExecutablePath, "El ejecutable no puede ser un enlace.");

        string manifestPath = Path.Combine(sourceDirectory, ManifestFileName);
        if (!File.Exists(manifestPath))
            throw new FileNotFoundException(
                "Falta runtime-manifest.json junto al ejecutable. El Launcher no registrará motores solo por el nombre de su carpeta.",
                manifestPath);
        RejectReparsePoint(manifestPath, "El manifiesto no puede ser un enlace.");

        RuntimePackageManifest manifest = JsonSerializer.Deserialize<RuntimePackageManifest>(
                File.ReadAllText(manifestPath), JsonOptions)
            ?? throw new InvalidDataException("El manifiesto de runtime está vacío.");
        if (manifest.SchemaVersion != 1)
            throw new InvalidDataException("Versión de esquema de runtime-manifest.json no compatible.");
        if (string.IsNullOrWhiteSpace(manifest.DisplayName) || manifest.DisplayName.Length > 96 ||
            string.IsNullOrWhiteSpace(manifest.Version) || manifest.Version.Length > 96)
            throw new InvalidDataException("El nombre o la versión del runtime no son válidos.");

        ValidatePackageFileName(manifest.ExecutableName, "ejecutable");
        if (!string.Equals(Path.GetFileName(fullExecutablePath), manifest.ExecutableName, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("El ejecutable seleccionado no coincide con executable_name del manifiesto.");

        if (manifest.Files == null || manifest.Files.Count == 0)
            throw new InvalidDataException("El manifiesto no declara los archivos del runtime.");
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var verifiedFiles = new List<VerifiedPackageFile>();
        foreach (RuntimePackageFile entry in manifest.Files)
        {
            ValidatePackageFileName(entry.Name, "archivo");
            if (string.Equals(entry.Name, ManifestFileName, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("runtime-manifest.json es metadato y no puede declararse como dependencia del runtime.");
            if (!names.Add(entry.Name))
                throw new InvalidDataException("El manifiesto contiene un nombre de archivo duplicado: " + entry.Name);
            if (!IsSha256(entry.Sha256) || entry.Length <= 0)
                throw new InvalidDataException("Hash o tamaño inválido para «" + entry.Name + "».");

            string path = Path.Combine(sourceDirectory, entry.Name);
            if (!File.Exists(path))
                throw new FileNotFoundException("Falta un archivo declarado por el runtime: " + entry.Name, path);
            RejectReparsePoint(path, "Los archivos del paquete no pueden ser enlaces: " + entry.Name);
            var info = new FileInfo(path);
            string actualHash = HashFile(path);
            if (info.Length != entry.Length || !string.Equals(actualHash, entry.Sha256, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("Tamaño o SHA-256 incorrecto para «" + entry.Name + "».");
            verifiedFiles.Add(new(entry.Name, actualHash, info.Length, path));
        }

        if (!names.Contains(manifest.ExecutableName))
            throw new InvalidDataException("El ejecutable debe aparecer en files con su tamaño y SHA-256.");

        if (manifest.SupportedBuildIds == null || manifest.SupportedBuildIds.Count == 0)
            throw new InvalidDataException("El manifiesto no declara ninguna instalación de juego compatible.");
        var knownBuildIds = state.Builds.Select(x => x.Id).ToHashSet(StringComparer.Ordinal);
        foreach (string buildId in manifest.SupportedBuildIds)
        {
            if (!IsBuildId(buildId) || !knownBuildIds.Contains(buildId))
                throw new InvalidDataException("El manifiesto declara un build ID que no está registrado en este Launcher: " + buildId);
        }

        if (manifest.Capabilities == null)
            throw new InvalidDataException("La lista capabilities del manifiesto no es válida.");
        if (manifest.Capabilities.Any(x => !string.Equals(x, ResourceOverlayCapability, StringComparison.Ordinal)))
            throw new InvalidDataException("El manifiesto declara una capacidad desconocida. No se registró el runtime.");
        if (manifest.Capabilities.Count != manifest.Capabilities.Distinct(StringComparer.Ordinal).Count())
            throw new InvalidDataException("El manifiesto contiene capacidades duplicadas.");

        string manifestHash = HashFile(manifestPath);
        long manifestLength = new FileInfo(manifestPath).Length;
        return new RuntimePackage(sourceDirectory, manifestPath, manifest, verifiedFiles, manifestHash, manifestLength);
    }

    private static void InstallPackageWithoutOverwrite(
        RuntimePackage package,
        string destinationDirectory,
        string runtimesRoot)
    {
        Directory.CreateDirectory(runtimesRoot);
        if (Directory.Exists(destinationDirectory))
        {
            ValidateInstalledPackage(destinationDirectory, package);
            return;
        }

        string staging = Path.Combine(runtimesRoot, ".install-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(staging);
        try
        {
            foreach (VerifiedPackageFile file in package.Files)
                CopyVerified(file.Path, Path.Combine(staging, file.Name), file.Sha256, file.Length);
            CopyVerified(package.ManifestPath, Path.Combine(staging, ManifestFileName),
                package.ManifestSha256, package.ManifestLength);

            try
            {
                Directory.Move(staging, destinationDirectory);
            }
            catch (IOException) when (Directory.Exists(destinationDirectory))
            {
                ValidateInstalledPackage(destinationDirectory, package);
                Directory.Delete(staging, recursive: true);
            }
        }
        catch
        {
            if (Directory.Exists(staging))
                Directory.Delete(staging, recursive: true);
            throw;
        }
    }

    private static void ValidateInstalledPackage(string directory, RuntimePackage package)
    {
        RejectReparsePoint(directory, "La carpeta de runtime registrada no puede ser un enlace.");
        foreach (VerifiedPackageFile file in package.Files)
            ValidateInstalledFile(directory, file.Name, file.Sha256, file.Length);
        ValidateInstalledFile(directory, ManifestFileName, package.ManifestSha256, package.ManifestLength);
    }

    private static void ValidateInstalledFile(string directory, string name, string expectedHash, long expectedLength)
    {
        string path = Path.Combine(directory, name);
        if (!File.Exists(path))
            throw new InvalidDataException("Ya existe una carpeta de runtime incompleta; no se ha sobrescrito: " + path);
        RejectReparsePoint(path, "Un archivo instalado no puede ser un enlace: " + name);
        var info = new FileInfo(path);
        if (info.Length != expectedLength || !string.Equals(HashFile(path), expectedHash, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("Ya existe un runtime con archivos distintos; no se ha sobrescrito: " + name);
    }

    private static void CopyVerified(string source, string destination, string expectedHash, long expectedLength)
    {
        using (var input = new FileStream(source, FileMode.Open, FileAccess.Read, FileShare.Read))
        using (var output = new FileStream(destination, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            input.CopyTo(output);
        var copied = new FileInfo(destination);
        if (copied.Length != expectedLength || !string.Equals(HashFile(destination), expectedHash, StringComparison.OrdinalIgnoreCase))
            throw new IOException("Falló la verificación de una copia del runtime: " + destination);
    }

    private static string HashFile(string path)
    {
        using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024);
        return Convert.ToHexString(SHA256.HashData(stream));
    }

    private static void RejectReparsePoint(string path, string message)
    {
        if ((File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0)
            throw new InvalidDataException(message);
    }

    private static void ValidatePackageFileName(string name, string label)
    {
        if (string.IsNullOrWhiteSpace(name) || name is "." or ".." ||
            !string.Equals(name, Path.GetFileName(name), StringComparison.Ordinal) ||
            name.Any(ch => ch < 32 || "<>:\"/\\|?*".Contains(ch)) ||
            name.EndsWith(' ') || name.EndsWith('.'))
            throw new InvalidDataException("Nombre de " + label + " no válido en el manifiesto: " + name);
    }

    private static bool IsSha256(string value) => value.Length == 64 && value.All(Uri.IsHexDigit);
    private static bool IsBuildId(string value) => value.Length == 64 && value.All(Uri.IsHexDigit);

    private sealed record VerifiedPackageFile(string Name, string Sha256, long Length, string Path);

    private sealed record RuntimePackage(
        string SourceDirectory,
        string ManifestPath,
        RuntimePackageManifest Manifest,
        List<VerifiedPackageFile> Files,
        string ManifestSha256,
        long ManifestLength)
    {
        public VerifiedPackageFile Executable => Files.Single(x =>
            string.Equals(x.Name, Manifest.ExecutableName, StringComparison.OrdinalIgnoreCase));
    }
}

public sealed class RuntimePackageManifest
{
    [JsonPropertyName("schema_version")]
    public int SchemaVersion { get; set; }

    [JsonPropertyName("display_name")]
    public string DisplayName { get; set; } = "";

    [JsonPropertyName("version")]
    public string Version { get; set; } = "";

    [JsonPropertyName("executable_name")]
    public string ExecutableName { get; set; } = "";

    [JsonPropertyName("supported_build_ids")]
    public List<string> SupportedBuildIds { get; set; } = [];

    [JsonPropertyName("capabilities")]
    public List<string> Capabilities { get; set; } = [];

    [JsonPropertyName("files")]
    public List<RuntimePackageFile> Files { get; set; } = [];
}

public sealed class RuntimePackageFile
{
    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("sha256")]
    public string Sha256 { get; set; } = "";

    [JsonPropertyName("length")]
    public long Length { get; set; }
}
