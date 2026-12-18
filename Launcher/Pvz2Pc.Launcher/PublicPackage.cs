using System.Text.Json;

namespace Pvz2Pc.Launcher;

/* M0.8.59: the shareable package (D:\PVZ2PC\PUBLICAR\<name>\) has a paquete.json
 * next to its Launcher and JUGAR folders:
 *   { "version": "0.3.1", "channel": "Alfa", "engine": "M0.8.59", "dataFolder": "Datos",
 *     "updateManifestUrl": "" }
 * When the launcher runs from such a package it is in public mode: development
 * helpers (the M0.8.46g recovery copy and its "Prueba" profile) are not used.
 * updateManifestUrl is where the update check looks for newer versions; empty
 * means "no update source configured yet".
 * dataFolder (M0.8.59): everything the launcher stores (downloaded game,
 * profiles, saves, logs) goes to <package>\<dataFolder>, never to AppData, so
 * an installed or unzipped copy keeps all its files in the folder the player chose. */
public sealed class PublicPackage
{
    public string Version { get; set; } = "";
    public string Channel { get; set; } = "";
    public string Engine { get; set; } = "";
    public string UpdateManifestUrl { get; set; } = "";
    public string DataFolder { get; set; } = "";

    public string? DataDirectory =>
        string.IsNullOrWhiteSpace(DataFolder) || DataFolder.Contains("..")
            ? null
            : Path.Combine(RootDirectory, DataFolder);
    public string RootDirectory { get; set; } = "";

    private static PublicPackage? _current;
    private static bool _loaded;

    public static PublicPackage? Current
    {
        get
        {
            if (!_loaded)
            {
                _loaded = true;
                _current = Find(AppContext.BaseDirectory);
            }
            return _current;
        }
    }

    public static PublicPackage? Find(string baseDirectory)
    {
        try
        {
            DirectoryInfo? dir = new(baseDirectory.TrimEnd(Path.DirectorySeparatorChar));
            for (int depth = 0; depth < 3 && dir != null; ++depth, dir = dir.Parent)
            {
                string manifest = Path.Combine(dir.FullName, "paquete.json");
                if (!File.Exists(manifest))
                    continue;
                var package = JsonSerializer.Deserialize<PublicPackage>(File.ReadAllText(manifest),
                    new JsonSerializerOptions { PropertyNameCaseInsensitive = true });
                if (package == null)
                    return null;
                package.RootDirectory = dir.FullName;
                return package;
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException)
        {
        }
        return null;
    }
}
