using System.IO;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

internal sealed record ModInventorySnapshot(
    IReadOnlyList<string> DisplayLines,
    int ReadableManifests,
    int MissingManifests,
    int InvalidManifests,
    int SkippedLinks);

internal static class ModManifestInventory
{
    private const int SupportedManifestVersion = 1;
    private const int MaximumManifestBytes = 1024 * 1024;
    private static readonly Regex IdentifierPattern = new("^[a-z0-9][a-z0-9._-]{1,63}$", RegexOptions.CultureInvariant);
    private static readonly HashSet<string> AllowedFields = new(StringComparer.Ordinal)
    {
        "manifest_version", "id", "name", "version", "description", "priority",
        "supported_game_versions", "dependencies", "conflicts", "files"
    };

    public static ModInventorySnapshot Scan(string modsDirectory)
    {
        if (!Directory.Exists(modsDirectory))
            return new([], 0, 0, 0, 0);

        string[] directories;
        try
        {
            directories = Directory.GetDirectories(modsDirectory)
                .OrderBy(Path.GetFileName, StringComparer.OrdinalIgnoreCase)
                .ToArray();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            return new([$"No se puede leer Mods: {ex.Message}"], 0, 0, 1, 0);
        }

        var lines = new List<string>(directories.Length);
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
                    lines.Add($"{folder.Name} — ENLACE OMITIDO");
                    skipped++;
                    continue;
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                lines.Add($"{folder.Name} — NO SE PUDO INSPECCIONAR: {ex.Message}");
                invalid++;
                continue;
            }

            string manifestPath = Path.Combine(directory, "mod.json");
            if (!File.Exists(manifestPath))
            {
                lines.Add($"{folder.Name} — SIN mod.json");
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
                JsonElement root = document.RootElement;
                ValidateManifest(folder.Name, root, out string id, out string name, out string version);
                lines.Add($"{name} ({id}@{version}) — MANIFIESTO PARSEADO; rutas, hashes, dependencias y runtime sin validar");
                readable++;
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
                                       JsonException or InvalidDataException or ArgumentException)
            {
                lines.Add($"{folder.Name} — ERROR en mod.json: {ex.Message}");
                invalid++;
            }
        }

        return new(lines, readable, missing, invalid, skipped);
    }

    private static void ValidateManifest(string directoryName, JsonElement root,
                                         out string id, out string name, out string version)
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

        id = RequiredString(root, "id");
        if (!IdentifierPattern.IsMatch(id) || !string.Equals(id, directoryName, StringComparison.Ordinal))
            throw new InvalidDataException("id debe usar [a-z0-9._-] y coincidir con el nombre de la carpeta.");
        name = RequiredString(root, "name");
        version = RequiredString(root, "version");
        if (root.TryGetProperty("description", out JsonElement description) &&
            description.ValueKind != JsonValueKind.String)
            throw new InvalidDataException("description debe ser texto.");
        if (root.TryGetProperty("priority", out JsonElement priority) &&
            (priority.ValueKind != JsonValueKind.Number || !priority.TryGetInt32(out _)))
            throw new InvalidDataException("priority debe ser un entero.");

        if (!root.TryGetProperty("files", out JsonElement files) ||
            files.ValueKind != JsonValueKind.Array || files.GetArrayLength() == 0)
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

        ValidateStringList(root, "supported_game_versions", identifiersOnly: false);
        ValidateStringList(root, "dependencies", identifiersOnly: true);
        ValidateStringList(root, "conflicts", identifiersOnly: true);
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
