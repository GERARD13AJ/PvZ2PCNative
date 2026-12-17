using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text.Json;
using System.Threading.Tasks;
using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

internal sealed record ResourceOverlayFile(string Target, string Sha256, long Length);

internal sealed record ResourceOverlayValidation(
    string OverlayId,
    string RootDirectory,
    string GameVersion,
    int FileCount,
    long TotalBytes,
    string ManifestSha256,
    IReadOnlyList<ResourceOverlayFile> Files);

internal static class ResourceOverlayPackage
{
    private const int SupportedSchema = 1;
    private const int MaximumManifestBytes = 4 * 1024 * 1024;
    private const int MaximumFiles = 50_000;
    private const long MaximumTotalBytes = 16L * 1024 * 1024 * 1024;
    private static readonly Regex IdPattern = new("^[a-z0-9][a-z0-9._-]{1,63}$", RegexOptions.CultureInvariant);
    private static readonly HashSet<string> AllowedFields = new(StringComparer.Ordinal)
    {
        "schema_version", "profile", "game_version", "load_order", "overrides", "files",
        "runtime_mounted", "note"
    };

    public static async Task<ResourceOverlayValidation> ValidateAsync(string overlayDirectory, GameBuild build)
    {
        string root = Path.GetFullPath(overlayDirectory);
        if (!Directory.Exists(root))
            throw new DirectoryNotFoundException("No existe la carpeta del overlay: " + root);
        RejectReparsePoint(root, "La carpeta raíz del overlay no puede ser un enlace.");

        string manifestPath = Path.Combine(root, "overlay-manifest.json");
        if (!File.Exists(manifestPath))
            throw new FileNotFoundException("Falta overlay-manifest.json.", manifestPath);
        RejectReparsePoint(manifestPath, "overlay-manifest.json no puede ser un enlace.");
        var manifestInfo = new FileInfo(manifestPath);
        if (manifestInfo.Length <= 0 || manifestInfo.Length > MaximumManifestBytes)
            throw new InvalidDataException("overlay-manifest.json debe tener entre 1 byte y 4 MiB.");

        byte[] manifestBytes = await File.ReadAllBytesAsync(manifestPath);
        using JsonDocument document = JsonDocument.Parse(manifestBytes, new JsonDocumentOptions { MaxDepth = 32 });
        JsonElement manifest = document.RootElement;
        if (manifest.ValueKind != JsonValueKind.Object)
            throw new InvalidDataException("La raíz de overlay-manifest.json debe ser un objeto JSON.");
        var rootProperties = new HashSet<string>(StringComparer.Ordinal);
        foreach (JsonProperty property in manifest.EnumerateObject())
        {
            if (!rootProperties.Add(property.Name))
                throw new InvalidDataException("overlay-manifest.json repite el campo " + property.Name + ".");
            if (!AllowedFields.Contains(property.Name))
                throw new InvalidDataException("Campo no reconocido en overlay-manifest.json: " + property.Name);
        }

        if (!manifest.TryGetProperty("schema_version", out JsonElement schema) ||
            !schema.TryGetInt32(out int schemaVersion) || schemaVersion != SupportedSchema)
            throw new InvalidDataException("schema_version debe ser 1.");
        RequireNonEmptyString(manifest, "profile");
        string gameVersion = RequireNonEmptyString(manifest, "game_version");
        string expectedGameVersion = !string.IsNullOrWhiteSpace(build.VersionName)
            ? build.VersionName.Trim()
            : throw new InvalidDataException("La instalación no declara VersionName; no se puede asociar el overlay a una versión exacta.");
        if (!string.Equals(gameVersion, expectedGameVersion, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException($"El overlay es para PvZ2 {gameVersion}, pero la instalación seleccionada es {expectedGameVersion}.");

        HashSet<string> loadOrder = ValidateIdList(manifest, "load_order");
        if (manifest.TryGetProperty("overrides", out JsonElement overrides) && overrides.ValueKind != JsonValueKind.Array)
            throw new InvalidDataException("overrides debe ser una lista.");
        if (manifest.TryGetProperty("runtime_mounted", out JsonElement mounted) &&
            mounted.ValueKind is not (JsonValueKind.True or JsonValueKind.False))
            throw new InvalidDataException("runtime_mounted debe ser booleano.");
        if (manifest.TryGetProperty("note", out JsonElement note) && note.ValueKind != JsonValueKind.String)
            throw new InvalidDataException("note debe ser texto.");

        if (!manifest.TryGetProperty("files", out JsonElement entries) ||
            entries.ValueKind != JsonValueKind.Array || entries.GetArrayLength() is 0 or > MaximumFiles)
            throw new InvalidDataException($"files debe contener entre 1 y {MaximumFiles} recursos.");

        var targets = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var files = new List<ResourceOverlayFile>(entries.GetArrayLength());
        long totalBytes = 0;
        foreach (JsonElement entry in entries.EnumerateArray())
        {
            if (entry.ValueKind != JsonValueKind.Object)
                throw new InvalidDataException("Cada elemento de files debe ser un objeto.");
            var fileProperties = new HashSet<string>(StringComparer.Ordinal);
            foreach (JsonProperty property in entry.EnumerateObject())
            {
                if (!fileProperties.Add(property.Name))
                    throw new InvalidDataException("Una entrada de files repite el campo " + property.Name + ".");
                if (property.Name is not ("target" or "source_mod" or "source_file" or "sha256"))
                    throw new InvalidDataException("Campo de archivo no reconocido: " + property.Name);
            }

            string target = RequireNonEmptyString(entry, "target");
            ValidateRelativeTarget(target);
            if (!targets.Add(target))
                throw new InvalidDataException("El manifiesto repite un destino sin distinguir mayúsculas: " + target);
            string sourceMod = RequireNonEmptyString(entry, "source_mod");
            if (!IdPattern.IsMatch(sourceMod) || !loadOrder.Contains(sourceMod))
                throw new InvalidDataException("source_mod contiene un identificador no válido.");
            string sourceFile = RequireNonEmptyString(entry, "source_file");
            ValidateRelativeTarget(sourceFile);
            string expectedHash = RequireNonEmptyString(entry, "sha256");
            if (expectedHash.Length != 64 || !expectedHash.All(Uri.IsHexDigit))
                throw new InvalidDataException("Cada recurso debe declarar un SHA-256 hexadecimal de 64 caracteres.");

            string path = ResolveContainedPath(root, target);
            if (!File.Exists(path))
                throw new FileNotFoundException("Falta un recurso declarado por el manifiesto: " + target, path);
            RejectReparsePath(root, target);
            var info = new FileInfo(path);
            if (info.Length < 0 || info.Length > MaximumTotalBytes - totalBytes)
                throw new InvalidDataException("El tamaño agregado del overlay supera el límite de seguridad de 16 GiB.");
            totalBytes += info.Length;
            string actualHash = await HashFileAsync(path);
            if (!string.Equals(actualHash, expectedHash, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("El SHA-256 del recurso no coincide con overlay-manifest.json: " + target);
            files.Add(new ResourceOverlayFile(target, actualHash, info.Length));
        }

        string manifestHash = Convert.ToHexString(SHA256.HashData(manifestBytes));
        return new ResourceOverlayValidation(
            manifestHash[..24].ToLowerInvariant(), root, gameVersion, files.Count, totalBytes, manifestHash, files);
    }

    public static async Task<ResourceOverlayValidation> ImportAsync(
        string sourceDirectory, string destinationRoot, GameBuild build)
    {
        ResourceOverlayValidation source = await ValidateAsync(sourceDirectory, build);
        string root = Path.GetFullPath(destinationRoot);
        Directory.CreateDirectory(root);
        RejectReparsePoint(root, "La carpeta administrada de overlays no puede ser un enlace.");
        string destination = Path.Combine(root, source.OverlayId);
        if (Directory.Exists(destination))
        {
            ResourceOverlayValidation existing = await ValidateAsync(destination, build);
            if (!string.Equals(existing.ManifestSha256, source.ManifestSha256, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("Ya existe un overlay con este identificador y contenido distinto. No se sobrescribió.");
            return existing;
        }

        string staging = Path.Combine(root, ".import-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(staging);
        try
        {
            foreach (ResourceOverlayFile file in source.Files)
            {
                string from = ResolveContainedPath(source.RootDirectory, file.Target);
                RejectReparsePath(source.RootDirectory, file.Target);
                string to = ResolveContainedPath(staging, file.Target);
                Directory.CreateDirectory(Path.GetDirectoryName(to)!);
                await CopyFileCreateNewAsync(from, to);
            }
            await CopyFileCreateNewAsync(
                Path.Combine(source.RootDirectory, "overlay-manifest.json"),
                Path.Combine(staging, "overlay-manifest.json"));

            ResourceOverlayValidation copied = await ValidateAsync(staging, build);
            if (!string.Equals(copied.ManifestSha256, source.ManifestSha256, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("El manifiesto cambió durante la importación.");
            Directory.Move(staging, destination);
            return await ValidateAsync(destination, build);
        }
        catch
        {
            if (Directory.Exists(staging))
            {
                string fullStaging = Path.GetFullPath(staging);
                if (fullStaging.StartsWith(root + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
                    Directory.Delete(fullStaging, recursive: true);
            }
            throw;
        }
    }

    private static HashSet<string> ValidateIdList(JsonElement root, string propertyName)
    {
        if (!root.TryGetProperty(propertyName, out JsonElement values) || values.ValueKind != JsonValueKind.Array)
            throw new InvalidDataException(propertyName + " debe ser una lista.");
        var seen = new HashSet<string>(StringComparer.Ordinal);
        foreach (JsonElement value in values.EnumerateArray())
        {
            if (value.ValueKind != JsonValueKind.String || value.GetString() is not string id ||
                !IdPattern.IsMatch(id) || !seen.Add(id))
                throw new InvalidDataException(propertyName + " contiene un ID inválido o duplicado.");
        }
        return seen;
    }

    private static string RequireNonEmptyString(JsonElement root, string name)
    {
        if (!root.TryGetProperty(name, out JsonElement value) || value.ValueKind != JsonValueKind.String ||
            string.IsNullOrWhiteSpace(value.GetString()))
            throw new InvalidDataException(name + " debe ser texto no vacío.");
        string text = value.GetString()!;
        if (!string.Equals(text, text.Trim(), StringComparison.Ordinal))
            throw new InvalidDataException(name + " no puede tener espacios al principio o al final.");
        return text;
    }

    private static void ValidateRelativeTarget(string value)
    {
        if (string.IsNullOrWhiteSpace(value) || value.Contains('\\') || value.Contains(':') ||
            value.StartsWith('/') || value.Equals("overlay-manifest.json", StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("Ruta de recurso no permitida: " + value);

        string[] components = value.Split('/');
        for (int i = 0; i < components.Length; i++)
        {
            string component = components[i];
            if (component.Length == 0 || component is "." or ".." ||
                component.EndsWith(' ') || component.EndsWith('.') ||
                component.Any(ch => ch < 32 || "<>:\"|?*".Contains(ch)))
                throw new InvalidDataException("Componente de ruta no seguro: " + component);
            string stem = component.Split('.')[0];
            if ((i == 0 && stem.Equals("No_Backup", StringComparison.OrdinalIgnoreCase)) ||
                stem.Equals("CON", StringComparison.OrdinalIgnoreCase) ||
                stem.Equals("PRN", StringComparison.OrdinalIgnoreCase) ||
                stem.Equals("AUX", StringComparison.OrdinalIgnoreCase) ||
                stem.Equals("NUL", StringComparison.OrdinalIgnoreCase) ||
                Regex.IsMatch(stem, "^(COM|LPT)[1-9]$", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant))
                throw new InvalidDataException("Nombre de recurso protegido o reservado: " + component);
        }
        string basename = components[^1];
        if (basename.Equals("main.rsb", StringComparison.OrdinalIgnoreCase) ||
            basename.EndsWith(".obb", StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("No se permite reemplazar el archivo de recursos completo: " + value);
    }

    private static string ResolveContainedPath(string root, string relative)
    {
        string fullRoot = Path.GetFullPath(root).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
        string full = Path.GetFullPath(Path.Combine(fullRoot, relative.Replace('/', Path.DirectorySeparatorChar)));
        if (!full.StartsWith(fullRoot + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("La ruta del recurso sale de su carpeta raíz: " + relative);
        return full;
    }

    private static void RejectReparsePath(string root, string relative)
    {
        string current = Path.GetFullPath(root);
        foreach (string component in relative.Split('/'))
        {
            current = Path.Combine(current, component);
            RejectReparsePoint(current, "No se permiten enlaces dentro del overlay: " + relative);
        }
    }

    private static void RejectReparsePoint(string path, string message)
    {
        if ((File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0)
            throw new InvalidDataException(message);
    }

    private static async Task<string> HashFileAsync(string path)
    {
        await using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read,
            1024 * 1024, FileOptions.Asynchronous | FileOptions.SequentialScan);
        byte[] digest = await SHA256.HashDataAsync(stream);
        return Convert.ToHexString(digest);
    }

    private static async Task CopyFileCreateNewAsync(string source, string destination)
    {
        await using var input = new FileStream(source, FileMode.Open, FileAccess.Read, FileShare.Read,
            1024 * 1024, FileOptions.Asynchronous | FileOptions.SequentialScan);
        await using var output = new FileStream(destination, FileMode.CreateNew, FileAccess.Write, FileShare.None,
            1024 * 1024, FileOptions.Asynchronous | FileOptions.SequentialScan);
        await input.CopyToAsync(output);
        await output.FlushAsync();
    }
}
