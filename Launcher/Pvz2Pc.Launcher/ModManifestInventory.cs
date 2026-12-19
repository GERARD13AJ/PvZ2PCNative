using System.IO;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

/* One mod shown in the Mods tab. The manifest fields are read-only; the last
 * group is filled by MainWindow for the active profile (activation switch and
 * decoded preview image). */
public sealed class ModCard
{
    public string FolderName { get; init; } = "";
    public string Id { get; init; } = "";
    public string Name { get; init; } = "";
    public string Version { get; init; } = "";
    public string Description { get; init; } = "";
    public string ImagePath { get; init; } = "";
    public string ImageError { get; set; } = "";
    public string Builtin { get; init; } = "";
    public int FileCount { get; init; }

    public bool IsBuiltIn => Builtin.Length > 0;
    public string KindText => Builtin == "mod_menu" ? "MOD DEL MOTOR" : "MOD DE RECURSOS";
    public string DetailText => IsBuiltIn
        ? "ID " + Id
        : "ID " + Id + " · " + FileCount + (FileCount == 1 ? " archivo" : " archivos");
    public bool IsEnabled { get; set; }
    public bool CanToggle { get; set; }
    public object? PreviewImage { get; set; }
    public bool HasImage => PreviewImage != null;
    public bool HasImagePath => ImagePath.Length > 0;
}

public sealed record ModInventorySnapshot(
    IReadOnlyList<ModCard> Mods,
    IReadOnlyList<string> Issues,
    int ReadableManifests,
    int MissingManifests,
    int InvalidManifests,
    int SkippedLinks);

/* Reads Mods/<folder>/mod.json (manifest_version 1). This is only the
 * inventory shown by the Launcher: it validates the manifest, the optional
 * image and the declared fields. Resource mounting is a separate overlay step
 * handled by ResourceOverlayPackage and the native resolver. */
public static class ModManifestInventory
{
    private const int SupportedManifestVersion = 1;
    private const int MaximumManifestBytes = 1024 * 1024;
    private const long MaximumImageBytes = 4 * 1024 * 1024;
    private static readonly string[] ImageFallbackNames = ["icon.png", "image.png", "cover.png", "preview.png"];
    private static readonly HashSet<string> AllowedImageExtensions = new(StringComparer.OrdinalIgnoreCase)
    {
        ".png", ".jpg", ".jpeg", ".bmp", ".gif"
    };
    private static readonly HashSet<string> AllowedBuiltins = new(StringComparer.Ordinal) { "mod_menu" };
    private static readonly Regex IdentifierPattern = new("^[a-z0-9][a-z0-9._-]{1,63}$", RegexOptions.CultureInvariant);
    private static readonly HashSet<string> AllowedFields = new(StringComparer.Ordinal)
    {
        "manifest_version", "id", "name", "version", "description", "priority",
        "supported_game_versions", "dependencies", "conflicts", "files", "image", "builtin"
    };

    public static ModInventorySnapshot Scan(string modsDirectory)
    {
        if (!Directory.Exists(modsDirectory))
            return new([], [], 0, 0, 0, 0);

        string[] directories;
        try
        {
            directories = Directory.GetDirectories(modsDirectory)
                .OrderBy(Path.GetFileName, StringComparer.OrdinalIgnoreCase)
                .ToArray();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            return new([], ["No se puede leer Mods: " + ex.Message], 0, 0, 1, 0);
        }

        var mods = new List<ModCard>(directories.Length);
        var issues = new List<string>();
        int readable = 0;
        int missing = 0;
        int invalid = 0;
        int skipped = 0;

        foreach (string directory in directories)
        {
            var folder = new DirectoryInfo(directory);
            try
            {
                if ((folder.Attributes & FileAttributes.ReparsePoint) != 0)
                {
                    issues.Add(folder.Name + " — ENLACE OMITIDO");
                    skipped++;
                    continue;
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                issues.Add(folder.Name + " — NO SE PUDO INSPECCIONAR: " + ex.Message);
                invalid++;
                continue;
            }

            string manifestPath = Path.Combine(directory, "mod.json");
            if (!File.Exists(manifestPath))
            {
                issues.Add(folder.Name + " — SIN mod.json");
                missing++;
                continue;
            }

            try
            {
                var manifestFile = new FileInfo(manifestPath);
                if ((manifestFile.Attributes & FileAttributes.ReparsePoint) != 0)
                    throw new InvalidDataException("mod.json no puede ser un enlace.");
                if (manifestFile.Length <= 0 || manifestFile.Length > MaximumManifestBytes)
                    throw new InvalidDataException("mod.json debe tener entre 1 byte y 1 MiB.");

                using JsonDocument document = JsonDocument.Parse(
                    File.ReadAllBytes(manifestPath), new JsonDocumentOptions { MaxDepth = 16 });
                ManifestData manifest = ValidateManifest(folder.Name, directory, document.RootElement);
                mods.Add(new ModCard
                {
                    FolderName = folder.Name,
                    Id = manifest.Id,
                    Name = manifest.Name,
                    Version = manifest.Version,
                    Description = manifest.Description,
                    ImagePath = manifest.ImagePath,
                    ImageError = manifest.ImageError,
                    Builtin = manifest.Builtin,
                    FileCount = manifest.FileCount
                });
                readable++;
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
                                       JsonException or InvalidDataException or ArgumentException)
            {
                issues.Add(folder.Name + " — ERROR en mod.json: " + ex.Message);
                invalid++;
            }
        }

        return new(mods, issues, readable, missing, invalid, skipped);
    }

    private sealed record ManifestData(
        string Id, string Name, string Version, string Description, string Builtin,
        string ImagePath, string ImageError, int FileCount);

    private static ManifestData ValidateManifest(string directoryName, string modRoot, JsonElement root)
    {
        if (root.ValueKind != JsonValueKind.Object)
            throw new InvalidDataException("la raiz debe ser un objeto JSON.");

        foreach (JsonProperty property in root.EnumerateObject())
        {
            if (!AllowedFields.Contains(property.Name))
                throw new InvalidDataException($"campo no reconocido: {property.Name}.");
        }

        if (!root.TryGetProperty("manifest_version", out JsonElement schema) ||
            !schema.TryGetInt32(out int schemaVersion) || schemaVersion != SupportedManifestVersion)
            throw new InvalidDataException("manifest_version debe ser 1.");

        string id = RequiredString(root, "id");
        if (!IdentifierPattern.IsMatch(id) || !string.Equals(id, directoryName, StringComparison.Ordinal))
            throw new InvalidDataException("id debe usar [a-z0-9._-] y coincidir con el nombre de la carpeta.");
        string name = RequiredString(root, "name");
        string version = RequiredString(root, "version");
        string description = "";
        if (root.TryGetProperty("description", out JsonElement descriptionValue))
        {
            if (descriptionValue.ValueKind != JsonValueKind.String)
                throw new InvalidDataException("description debe ser texto.");
            description = descriptionValue.GetString()!.Trim();
        }
        if (root.TryGetProperty("priority", out JsonElement priority) &&
            (priority.ValueKind != JsonValueKind.Number || !priority.TryGetInt32(out _)))
            throw new InvalidDataException("priority debe ser un entero.");

        string builtin = "";
        if (root.TryGetProperty("builtin", out JsonElement builtinValue))
        {
            if (builtinValue.ValueKind != JsonValueKind.String ||
                string.IsNullOrWhiteSpace(builtinValue.GetString()))
                throw new InvalidDataException("builtin debe ser un identificador de texto.");
            builtin = builtinValue.GetString()!.Trim();
            if (!AllowedBuiltins.Contains(builtin))
                throw new InvalidDataException("builtin no reconocido: " + builtin + ".");
            if (builtin == "mod_menu" && id != "mod-menu")
                throw new InvalidDataException("builtin mod_menu requiere id mod-menu.");
        }

        string declaredImage = "";
        if (root.TryGetProperty("image", out JsonElement imageValue))
        {
            if (imageValue.ValueKind != JsonValueKind.String ||
                string.IsNullOrWhiteSpace(imageValue.GetString()))
                throw new InvalidDataException("image debe ser una ruta relativa de texto.");
            declaredImage = imageValue.GetString()!.Trim();
            if (!IsSafeRelativeManifestPath(declaredImage))
                throw new InvalidDataException("image no es una ruta relativa segura: " + declaredImage + ".");
        }

        int fileCount = 0;
        bool hasFiles = root.TryGetProperty("files", out JsonElement files);
        if (hasFiles && files.ValueKind != JsonValueKind.Array)
            throw new InvalidDataException("files debe ser una lista.");
        if (!hasFiles)
        {
            if (builtin.Length == 0)
                throw new InvalidDataException("files debe ser una lista no vacia.");
        }
        else
        {
            fileCount = files.GetArrayLength();
            if (fileCount == 0 && builtin.Length == 0)
                throw new InvalidDataException("files debe ser una lista no vacia.");
            foreach (JsonElement file in files.EnumerateArray())
            {
                if (file.ValueKind != JsonValueKind.Object ||
                    !HasNonEmptyString(file, "source") || !HasNonEmptyString(file, "target"))
                    throw new InvalidDataException("cada entrada de files necesita source y target de texto.");
                foreach (JsonProperty property in file.EnumerateObject())
                {
                    if (property.Name is not ("source" or "target" or "sha256"))
                        throw new InvalidDataException($"campo no reconocido en files: {property.Name}.");
                }
                if (file.TryGetProperty("sha256", out JsonElement hash) && hash.ValueKind != JsonValueKind.Null &&
                    (hash.ValueKind != JsonValueKind.String || hash.GetString() is not string value ||
                     value.Length != 64 || value.Any(ch => !Uri.IsHexDigit(ch))))
                    throw new InvalidDataException("sha256 debe tener 64 caracteres hexadecimales.");
            }
        }

        ValidateStringList(root, "supported_game_versions", identifiersOnly: false);
        ValidateStringList(root, "dependencies", identifiersOnly: true);
        ValidateStringList(root, "conflicts", identifiersOnly: true);

        string imagePath = "";
        string imageError = "";
        if (declaredImage.Length > 0)
        {
            if (!TryResolveImage(modRoot, declaredImage, out imagePath, out imageError))
                throw new InvalidDataException("image no valida: " + imageError + ".");
        }
        else
        {
            foreach (string candidate in ImageFallbackNames)
            {
                string probe = Path.Combine(modRoot, candidate);
                if (!File.Exists(probe))
                    continue;
                if (TryResolveImage(modRoot, candidate, out imagePath, out string fallbackError))
                {
                    imageError = "";
                }
                else
                {
                    imagePath = "";
                    imageError = "imagen " + candidate + ": " + fallbackError;
                }
                break;
            }
        }

        return new ManifestData(id, name, version, description, builtin, imagePath, imageError, fileCount);
    }

    private static bool IsSafeRelativeManifestPath(string value)
    {
        if (value.Contains('\\') || value.Contains(':') || value.StartsWith('/'))
            return false;
        string[] parts = value.Split('/');
        return parts.Length > 0 && parts.All(part => part.Length > 0 && part != "." && part != "..");
    }

    private static bool TryResolveImage(string modRoot, string relative, out string fullPath, out string error)
    {
        fullPath = "";
        error = "";
        if (!IsSafeRelativeManifestPath(relative))
        {
            error = "ruta no segura.";
            return false;
        }

        string root = Path.GetFullPath(modRoot);
        string current = root;
        string[] parts = relative.Split('/');
        for (int i = 0; i < parts.Length; i++)
        {
            current = Path.Combine(current, parts[i]);
            FileSystemInfo info = i == parts.Length - 1 ? new FileInfo(current) : new DirectoryInfo(current);
            if (!info.Exists)
            {
                error = "no existe " + relative + ".";
                return false;
            }
            if ((info.Attributes & FileAttributes.ReparsePoint) != 0)
            {
                error = "la ruta contiene un enlace: " + relative + ".";
                return false;
            }
        }

        string resolved = Path.GetFullPath(current);
        string prefix = root.EndsWith(Path.DirectorySeparatorChar) ? root : root + Path.DirectorySeparatorChar;
        if (!resolved.StartsWith(prefix, StringComparison.OrdinalIgnoreCase))
        {
            error = "la ruta sale de la carpeta del mod.";
            return false;
        }
        var file = new FileInfo(resolved);
        if (!AllowedImageExtensions.Contains(file.Extension))
        {
            error = "formato no admitido (usa PNG, JPG, BMP o GIF).";
            return false;
        }
        if (file.Length <= 0 || file.Length > MaximumImageBytes)
        {
            error = "debe medir entre 1 byte y 4 MiB.";
            return false;
        }
        fullPath = resolved;
        return true;
    }

    private static string RequiredString(JsonElement root, string propertyName)
    {
        if (!root.TryGetProperty(propertyName, out JsonElement value) ||
            value.ValueKind != JsonValueKind.String || string.IsNullOrWhiteSpace(value.GetString()))
            throw new InvalidDataException($"{propertyName} debe ser texto no vacio.");
        return value.GetString()!.Trim();
    }

    private static bool HasNonEmptyString(JsonElement root, string propertyName) =>
        root.TryGetProperty(propertyName, out JsonElement value) &&
        value.ValueKind == JsonValueKind.String && !string.IsNullOrWhiteSpace(value.GetString());

    private static void ValidateStringList(JsonElement root, string propertyName, bool identifiersOnly)
    {
        if (!root.TryGetProperty(propertyName, out JsonElement values)) return;
        if (values.ValueKind != JsonValueKind.Array)
            throw new InvalidDataException($"{propertyName} debe ser una lista de texto.");
        foreach (JsonElement value in values.EnumerateArray())
        {
            if (value.ValueKind != JsonValueKind.String || string.IsNullOrWhiteSpace(value.GetString()))
                throw new InvalidDataException($"{propertyName} contiene un valor no valido.");
            if (identifiersOnly && !IdentifierPattern.IsMatch(value.GetString()!))
                throw new InvalidDataException($"{propertyName} contiene un identificador no valido.");
        }
    }
}
