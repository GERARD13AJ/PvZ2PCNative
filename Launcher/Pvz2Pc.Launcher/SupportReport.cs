using System.IO;
using System.IO.Compression;
using System.Text;
using Microsoft.Win32;

namespace Pvz2Pc.Launcher;

/* One .zip on the Desktop with the last sessions' records and what the PC is, for a player who has to
 * send them to somebody else. Nothing is sent from here. Saves, profiles and game files are not included. */
public static class SupportReport
{
    public const int Sessions = 3;
    private const long WholeUpTo = 32L * 1024 * 1024, Head = 8L * 1024 * 1024, Tail = 24L * 1024 * 1024;

    /* <sessions>/<profile>/<build>/runs/<run>: the newest first, of every version the profile has played. */
    public static IReadOnlyList<string> NewestRuns(string sessionsDirectory, string profileId)
    {
        string root = Path.Combine(sessionsDirectory, profileId);
        if (!Directory.Exists(root))
            return [];
        return Directory.GetDirectories(root)
            .Select(build => Path.Combine(build, "runs"))
            .Where(Directory.Exists)
            .SelectMany(Directory.GetDirectories)
            .Where(run => File.Exists(Path.Combine(run, "runtime.log")))
            .OrderByDescending(run => Path.GetFileName(run), StringComparer.Ordinal)
            .Take(Sessions)
            .ToList();
    }

    public static string Create(string sessionsDirectory, string profileId, string outputDirectory, DateTime now, string pc)
    {
        IReadOnlyList<string> runs = NewestRuns(sessionsDirectory, profileId);
        if (runs.Count == 0)
            throw new InvalidDataException("Todavía no hay ningún registro: juega una partida desde el launcher primero.");
        string target = Path.Combine(outputDirectory, $"Registro_PvZ2PC_{now:yyyyMMdd_HHmmss}.zip");
        string temp = target + ".tmp";
        try
        {
            using (var zip = new ZipArchive(new FileStream(temp, FileMode.Create, FileAccess.Write), ZipArchiveMode.Create))
            {
                using (var writer = new StreamWriter(zip.CreateEntry("PC.txt").Open(), new UTF8Encoding(false)))
                    writer.Write(pc);
                foreach (string run in runs)
                {
                    IEnumerable<string> files = Directory.GetFiles(run)
                        .Where(f => Path.GetExtension(f).ToLowerInvariant() is ".log" or ".jsonl" or ".json" or ".ini" or ".dmp");
                    foreach (string file in files)
                        Add(zip, file, Path.GetFileName(run) + "/" + Path.GetFileName(file));
                }
            }
            File.Move(temp, target, true);
            return target;
        }
        finally
        {
            if (File.Exists(temp))
                File.Delete(temp);
        }
    }

    /* Hours of play make a runtime.log of hundreds of MB: its start and its end tell what happened. */
    private static void Add(ZipArchive zip, string file, string name)
    {
        using var source = new FileStream(file, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
        using Stream entry = zip.CreateEntry(name, CompressionLevel.Fastest).Open();
        long length = source.Length;
        bool text = Path.GetExtension(file).ToLowerInvariant() is ".log" or ".jsonl";
        if (!text || length <= WholeUpTo)
        {
            source.CopyTo(entry);
            return;
        }
        Copy(source, entry, Head);
        entry.Write(Encoding.UTF8.GetBytes($"\n[... {length - Head - Tail} bytes quitados por el launcher ...]\n"));
        source.Seek(length - Tail, SeekOrigin.Begin);
        Copy(source, entry, Tail);
    }

    private static void Copy(Stream source, Stream target, long count)
    {
        var buffer = new byte[1 << 16];
        for (int n; count > 0 && (n = source.Read(buffer, 0, (int)Math.Min(buffer.Length, count))) > 0; count -= n)
            target.Write(buffer, 0, n);
    }

    public static string DescribePc()
    {
        var text = new StringBuilder();
        text.AppendLine("PvZ2 PC Native " + AppInfo.DisplayVersion);
        text.AppendLine("Windows: " + Environment.OSVersion.VersionString);
        text.AppendLine("Procesador: " + Registry.GetValue(@"HKEY_LOCAL_MACHINE\HARDWARE\DESCRIPTION\System\CentralProcessor\0", "ProcessorNameString", "?"));
        text.AppendLine("Hilos: " + Environment.ProcessorCount);
        text.AppendLine($"Memoria: {GC.GetGCMemoryInfo().TotalAvailableMemoryBytes / 1024.0 / 1024 / 1024:0.0} GB");
        for (int i = 0; i < 4; i++)
        {
            string key = $@"HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\Class\{{4d36e968-e325-11ce-bfc1-08002be10318}}\{i:0000}";
            if (Registry.GetValue(key, "DriverDesc", null) is string card)
                text.AppendLine($"Gráfica: {card} (controlador {Registry.GetValue(key, "DriverVersion", "?")})");
        }
        return text.ToString();
    }
}
