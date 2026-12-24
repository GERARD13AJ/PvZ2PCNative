using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

/* The last world, "Los orígenes" (13.5.2 only). It is made on the player's PC by
 * herramientas/ConstructorMundo.exe out of the player's OWN two games: the PvZ 2
 * package the launcher installed and a PC copy of Plants vs. Zombies. Neither is
 * changed, nothing is downloaded and nothing of them is part of this project.
 *
 * Result, in <data>/Mundo/<game build>/:
 *   juego.obb        the game package with the world's pictures and cast (about 1 GB)
 *   mod_hotpackage/  its data; the engine takes this folder when it is beside the .obb
 *   mundo.json       written last: without it the world does not count as made */
public static class LastWorldMod
{
    public const string BuilderName = "ConstructorMundo.exe";
    public const string PackageFile = "juego.obb";
    public const string DataFolder = "mod_hotpackage";
    public const string DemoPage = "https://store.steampowered.com/app/3590/";
    public const string RecordFile = "mundo.json";
    public static readonly Version MinimumEngine = new(0, 9, 0);

    public sealed record WorldRecord(long GameLength, long BuilderLength, bool Music, DateTime MadeUtc);

    public static bool SupportsBuild(GameBuild? build) => MummyMemoryMod.SupportsBuild(build);

    public static bool SupportsEngine(string? engineVersion)
    {
        Match m = Regex.Match(engineVersion ?? "", @"\bM(\d+\.\d+\.\d+)");
        return m.Success && Version.TryParse(m.Groups[1].Value, out Version? v) && v >= MinimumEngine;
    }

    public static string FolderFor(string dataRoot, GameBuild build) => Path.Combine(dataRoot, "Mundo", build.Id);

    /* The record of a finished world made from this very package, or null. */
    public static WorldRecord? Ready(string folder, long gameLength)
    {
        try
        {
            string package = Path.Combine(folder, PackageFile);
            if (!File.Exists(package) || new FileInfo(package).Length < gameLength ||
                !File.Exists(Path.Combine(folder, DataFolder, "worldmaplist.rton")))
                return null;
            var record = JsonSerializer.Deserialize<WorldRecord>(File.ReadAllText(Path.Combine(folder, RecordFile)));
            return record?.GameLength == gameLength ? record : null;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException)
        {
            return null;
        }
    }

    public static string? FindBuilder(string baseDirectory)
    {
        DirectoryInfo? dir = new(baseDirectory.TrimEnd(Path.DirectorySeparatorChar));
        for (int depth = 0; depth < 3 && dir != null; ++depth, dir = dir.Parent)
        {
            string path = Path.Combine(dir.FullName, "herramientas", BuilderName);
            if (File.Exists(path))
                return path;
        }
        return null;
    }

    /* main.pak of the PC game: every byte is XORed with 0xF7, and begins C0 4A C0 BA. */
    public static bool IsGamePackage(string path)
    {
        try
        {
            using var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
            var head = new byte[4];
            return file.Length > 10_000_000 && file.ReadAtLeast(head, 4, false) == 4 &&
                   head.AsSpan().SequenceEqual(new byte[] { 0x37, 0xBD, 0x37, 0x4D });
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException or NotSupportedException)
        {
            return false;
        }
    }

    public enum FirstGameKind { None, Demo, Full, Other }

    /* Steam puts the demo (3592) and the whole game (3590) in the SAME folder with the same files, so only its own
     * records tell them apart. The demo also leaves a record of 3590, marked 64 ("shared files only"): not owned. */
    public static FirstGameKind KindOf(string? firstGame)
    {
        if (firstGame == null || !File.Exists(firstGame))
            return FirstGameKind.None;
        DirectoryInfo? folder = new FileInfo(firstGame).Directory;
        string? apps = folder?.Parent?.Parent?.FullName;
        if (apps == null || !string.Equals(folder!.Parent!.Name, "common", StringComparison.OrdinalIgnoreCase))
            return FirstGameKind.Other;
        bool Installed(int app)
        {
            try
            {
                string record = Path.Combine(apps, $"appmanifest_{app}.acf");
                if (!File.Exists(record))
                    return false;
                string text = File.ReadAllText(record);
                Match state = Regex.Match(text, "\"StateFlags\"\\s+\"(\\d+)\"");
                Match place = Regex.Match(text, "\"installdir\"\\s+\"([^\"]+)\"");
                return state.Success && place.Success && int.TryParse(state.Groups[1].Value, out int flags) && (flags & 4) != 0 && (flags & 64) == 0 &&
                       string.Equals(place.Groups[1].Value, folder.Name, StringComparison.OrdinalIgnoreCase);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                return false;
            }
        }
        return Installed(3590) ? FirstGameKind.Full : Installed(3592) ? FirstGameKind.Demo : FirstGameKind.Other;
    }

    /* The folders the shops use. "steam" is Steam's own folder, if there is one. */
    public static string? FindFirstGame(string? steam, IEnumerable<string> shops)
    {
        var parents = new List<string>();
        if (!string.IsNullOrWhiteSpace(steam))
        {
            parents.Add(Path.Combine(steam, "steamapps", "common"));
            try
            {
                string list = Path.Combine(steam, "steamapps", "libraryfolders.vdf");
                if (File.Exists(list))
                    foreach (Match m in Regex.Matches(File.ReadAllText(list), "\"path\"\\s+\"([^\"]+)\""))
                        parents.Add(Path.Combine(m.Groups[1].Value.Replace(@"\\", @"\"), "steamapps", "common"));
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException)
            {
            }
        }
        parents.AddRange(shops);
        foreach (string parent in parents.Distinct(StringComparer.OrdinalIgnoreCase))
        {
            try
            {
                if (!Directory.Exists(parent))
                    continue;
                foreach (string folder in Directory.EnumerateDirectories(parent, "Plants*"))
                {
                    string pak = Path.Combine(folder, "main.pak");
                    if (IsGamePackage(pak))
                        return pak;
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
            }
        }
        return null;
    }

    public static IEnumerable<string> ShopFolders()
    {
        foreach (var special in new[] { Environment.SpecialFolder.ProgramFilesX86, Environment.SpecialFolder.ProgramFiles })
        {
            string root = Environment.GetFolderPath(special);
            if (root.Length == 0)
                continue;
            yield return root;
            foreach (string shop in new[] { "PopCap Games", "Origin Games", "EA Games", "Electronic Arts" })
                yield return Path.Combine(root, shop);
        }
    }

    /* Makes the world in a folder of its own and puts it in place only when it is whole. */
    public static async Task<WorldRecord> BuildAsync(string builder, GameBuild build, string firstGame, string folder,
        IProgress<double> progress, CancellationToken cancel)
    {
        if (!IsGamePackage(firstGame))
            throw new InvalidDataException("Ese archivo no es el main.pak de Plants vs. Zombies para PC.");
        long gameLength = new FileInfo(build.ObbPath).Length;
        string partial = folder + ".partial";
        DeleteOwn(partial);
        Directory.CreateDirectory(partial);
        long need = gameLength + gameLength / 4;
        long free = new DriveInfo(Path.GetPathRoot(Path.GetFullPath(folder))!).AvailableFreeSpace;
        if (free < need)
        {
            DeleteOwn(partial);
            throw new IOException($"Hacen falta {need / 1e9:0.0} GB libres en el disco y solo quedan {free / 1e9:0.0} GB.");
        }

        string text;
        try
        {
            string package = Path.Combine(partial, PackageFile);
            text = await RunBuilderAsync(builder, [build.ObbPath, firstGame, Path.Combine(partial, DataFolder), package], partial, folder + ".log", () =>
            {
                /* Nearly all the time goes in the package: what is written of it is the progress. */
                var info = new FileInfo(package);
                progress.Report(info.Exists ? Math.Min(0.98, 0.15 + 0.8 * info.Length / (gameLength * 1.137)) : 0.05);
            }, cancel);
        }
        catch
        {
            DeleteOwn(partial);
            throw;
        }
        var record = new WorldRecord(gameLength, new FileInfo(builder).Length, !text.Contains("without the first game's music"), DateTime.UtcNow);
        await File.WriteAllTextAsync(Path.Combine(partial, RecordFile), JsonSerializer.Serialize(record), CancellationToken.None);
        if (Ready(partial, gameLength) == null)
        {
            DeleteOwn(partial);
            throw new InvalidDataException("El constructor terminó, pero faltan archivos del mundo.");
        }
        DeleteOwn(folder);
        Directory.Move(partial, folder);
        progress.Report(1);
        return record;
    }

    /* Runs the builder and returns what it said, which is also kept in "log". An error of its own is an exception. */
    internal static async Task<string> RunBuilderAsync(string builder, string[] arguments, string directory, string log, Action? waiting, CancellationToken cancel)
    {
        var output = new StringBuilder();
        var start = new ProcessStartInfo(builder)
        {
            UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true,
            WorkingDirectory = directory, StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8
        };
        start.Environment["PYTHONIOENCODING"] = "utf-8";
        foreach (string argument in arguments)
            start.ArgumentList.Add(argument);
        using var process = new Process { StartInfo = start };
        void Keep(object _, DataReceivedEventArgs e) { if (e.Data != null) lock (output) output.AppendLine(e.Data); }
        process.OutputDataReceived += Keep;
        process.ErrorDataReceived += Keep;
        try
        {
            process.Start();
            process.PriorityClass = ProcessPriorityClass.BelowNormal;
            process.BeginOutputReadLine();
            process.BeginErrorReadLine();
            while (!process.HasExited)
            {
                await Task.Delay(500, cancel);
                waiting?.Invoke();
            }
            await process.WaitForExitAsync(cancel);
        }
        catch (OperationCanceledException)
        {
            try { process.Kill(true); process.WaitForExit(10_000); } catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception) { }
            throw;
        }
        string text;
        lock (output) text = output.ToString();
        Directory.CreateDirectory(Path.GetDirectoryName(log)!);
        await File.WriteAllTextAsync(log, text, CancellationToken.None);
        if (process.ExitCode != 0)
        {
            string last = text.Split('\n').Select(l => l.Trim()).LastOrDefault(l => l.Length > 0) ?? "sin mensaje";
            throw new InvalidDataException("El constructor terminó con error " + process.ExitCode + ": " + last);
        }
        return text;
    }

    /* Mummy Memory's three levels live in the same data folder, because the engine reads only one. */
    public static void SetMummyMemory(string folder, string obbPath, bool on)
    {
        string data = Path.Combine(folder, DataFolder);
        string[] days = ["egypt7", "egypt16", "egypt23"];
        if (on)
            MummyMemoryMod.Build(obbPath, data);
        else
            foreach (string day in days)
                File.Delete(Path.Combine(data, "levels", day + ".rton"));
    }

    /* Only ever a folder this class made: "Mundo/<build>" or its ".partial". */
    private static void DeleteOwn(string folder)
    {
        if (Directory.Exists(folder))
            Directory.Delete(folder, true);
    }
}
