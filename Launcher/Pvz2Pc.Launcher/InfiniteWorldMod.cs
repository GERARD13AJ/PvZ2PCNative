using System.IO;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

/* The infinite world (13.5.2 only). Made on the player's PC by the same builder as "Los orígenes", but out
 * of the player's own PvZ 2 package and nothing else: no first game, and no copy of the package either.
 *
 * Result, in <data>/Infinito/<game build>/:
 *   mod_hotpackage/  its data, about 15 MB
 *   infinito.json    written last: without it the world does not count as made
 *
 * "Los orígenes" brings it too, because the engine reads only one data folder: with that world on, its
 * folder is the one used, and the switch only says whether the infinite one is seen. */
public static class InfiniteWorldMod
{
    public const string RecordFile = "infinito.json";
    public static readonly string Notes = Path.Combine("textures", "infinite.txt");
    public static readonly Version MinimumEngine = new(0, 8, 95);

    public sealed record InfiniteRecord(long GameLength, long BuilderLength, DateTime MadeUtc);

    public static bool SupportsBuild(GameBuild? build) => MummyMemoryMod.SupportsBuild(build);

    public static bool SupportsEngine(string? engineVersion)
    {
        Match m = Regex.Match(engineVersion ?? "", @"\bM(\d+\.\d+\.\d+)");
        return m.Success && Version.TryParse(m.Groups[1].Value, out Version? v) && v >= MinimumEngine;
    }

    public static string FolderFor(string dataRoot, GameBuild build) => Path.Combine(dataRoot, "Infinito", build.Id);

    /* Whether a data folder, of this class or of "Los orígenes", brings the world. */
    public static bool IsIn(string dataFolder) => File.Exists(Path.Combine(dataFolder, Notes));

    public static InfiniteRecord? Ready(string folder, long gameLength)
    {
        try
        {
            string data = Path.Combine(folder, LastWorldMod.DataFolder);
            if (!IsIn(data) || !File.Exists(Path.Combine(data, "worldmaplist.rton")))
                return null;
            var record = JsonSerializer.Deserialize<InfiniteRecord>(File.ReadAllText(Path.Combine(folder, RecordFile)));
            return record?.GameLength == gameLength ? record : null;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException)
        {
            return null;
        }
    }

    /* Made with this very builder: a newer launcher makes it again by itself, for it takes seconds. */
    public static bool IsCurrent(string folder, long gameLength, string? builder) =>
        Ready(folder, gameLength) is InfiniteRecord made && (builder == null || made.BuilderLength == new FileInfo(builder).Length);

    /* Makes it in a folder of its own and puts it in place only when it is whole. */
    public static async Task<InfiniteRecord> BuildAsync(string builder, GameBuild build, string folder, CancellationToken cancel)
    {
        long gameLength = new FileInfo(build.ObbPath).Length;
        string partial = folder + ".partial";
        DeleteOwn(partial);
        Directory.CreateDirectory(partial);
        try
        {
            await LastWorldMod.RunBuilderAsync(builder, ["--infinite", build.ObbPath, Path.Combine(partial, LastWorldMod.DataFolder)],
                partial, folder + ".log", null, cancel);
            var record = new InfiniteRecord(gameLength, new FileInfo(builder).Length, DateTime.UtcNow);
            await File.WriteAllTextAsync(Path.Combine(partial, RecordFile), JsonSerializer.Serialize(record), CancellationToken.None);
            if (Ready(partial, gameLength) == null)
                throw new InvalidDataException("El constructor terminó, pero faltan archivos del mundo.");
            DeleteOwn(folder);
            Directory.Move(partial, folder);
            return record;
        }
        catch
        {
            DeleteOwn(partial);
            throw;
        }
    }

    /* Only ever a folder this class made: "Infinito/<build>" or its ".partial". */
    private static void DeleteOwn(string folder)
    {
        if (Directory.Exists(folder))
            Directory.Delete(folder, true);
    }
}
