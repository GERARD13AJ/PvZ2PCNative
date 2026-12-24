using System.Globalization;
using System.Text;

namespace Pvz2Pc.Launcher;

/* M0.8.56: automatic play record for each launcher session.
 *
 * While the game runs, every file the game rewrites in the profile's userdata
 * (pp.dat, global_save_data, local_profiles, activequests, ...) is copied to
 * <session>/guardados/<UTC time with microseconds>_<relative path>, and each
 * copy is listed in <session>/guardados/indice.tsv. tools/worldkeys_save_diff.py
 * compares two copies field by field.
 *
 * When the game exits, all uniquely named event-log parts and matching crash
 * dumps are copied from the runtime folder into the session folder.
 *
 * Read-only towards the game: the recorder only copies files. */
internal sealed class PlaySessionRecorder : IDisposable
{
    private const int MaxSnapshots = 2000;
    private readonly string _userdata;
    private readonly string _snapshotDirectory;
    private readonly string _indexPath;
    private readonly object _lock = new();
    private readonly Dictionary<string, string> _lastCopy = new(StringComparer.OrdinalIgnoreCase);
    private System.Threading.Timer? _timer;
    private int _scanning;
    private int _snapshots;

    public PlaySessionRecorder(string userdata, string sessionDirectory)
    {
        _userdata = Path.GetFullPath(userdata);
        _snapshotDirectory = Path.Combine(sessionDirectory, "guardados");
        _indexPath = Path.Combine(_snapshotDirectory, "indice.tsv");
    }

    public void Start()
    {
        if (!Directory.Exists(_userdata))
            return;
        Directory.CreateDirectory(_snapshotDirectory);
        File.WriteAllText(_indexPath, "utc\tarchivo\tbytes\tcopia\n", new UTF8Encoding(false));
        /* Snapshot the starting state so the first change has something to diff against. */
        foreach (string file in Directory.EnumerateFiles(_userdata, "*", SearchOption.AllDirectories))
            Copy(file, "inicio");
        /* Polling, not FileSystemWatcher: change notifications were not delivered on
         * the exFAT USB drive that holds the saves (D:). userdata has ~10 files. */
        _timer = new System.Threading.Timer(_ => Scan(), null, 500, 500);
    }

    private void Scan()
    {
        if (Interlocked.Exchange(ref _scanning, 1) == 1)
            return;
        try
        {
            foreach (string file in Directory.EnumerateFiles(_userdata, "*", SearchOption.AllDirectories))
            {
                if (file.EndsWith(".tmp", StringComparison.OrdinalIgnoreCase))
                    continue; /* the game writes x.tmp and renames it to x; x is recorded */
                Copy(file, "cambio");
            }
        }
        catch (IOException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
        finally
        {
            Volatile.Write(ref _scanning, 0);
        }
    }

    private void Copy(string path, string reason)
    {
        try
        {
            if (!File.Exists(path))
                return;
            /* Compare by content: on the exFAT save drive the write time did not change
             * reliably between two quick saves. Save files are a few KB. */
            byte[] data;
            using (var source = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            using (var buffer = new MemoryStream())
            {
                source.CopyTo(buffer);
                data = buffer.ToArray();
            }
            string hash = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(data));
            lock (_lock)
            {
                if (_snapshots >= MaxSnapshots)
                    return;
                if (_lastCopy.TryGetValue(path, out string? last) && last == hash)
                    return;
                _lastCopy[path] = hash;
                DateTime now = DateTime.UtcNow;
                string relative = Path.GetRelativePath(_userdata, path);
                string stamp = now.ToString("yyyyMMdd'T'HHmmss.ffffff", CultureInfo.InvariantCulture);
                string name = stamp + "_" + reason + "_" + relative.Replace('\\', '_').Replace('/', '_');
                string target = Path.Combine(_snapshotDirectory, name);
                File.WriteAllBytes(target, data);
                File.AppendAllText(_indexPath,
                    now.ToString("yyyy-MM-dd'T'HH:mm:ss.ffffff'Z'", CultureInfo.InvariantCulture) + "\t" +
                    relative + "\t" + data.Length + "\t" + name + "\n", new UTF8Encoding(false));
                ++_snapshots;
            }
        }
        catch (IOException)
        {
            /* The game still has the file open; the next change event copies it. */
        }
        catch (UnauthorizedAccessException)
        {
        }
    }

    private static bool IsEventLogName(string name) =>
        name.Equals("log.log", StringComparison.OrdinalIgnoreCase) ||
        name.Equals("log.prev.log", StringComparison.OrdinalIgnoreCase) ||
        (name.StartsWith("log_", StringComparison.OrdinalIgnoreCase) &&
         Path.GetExtension(name).Equals(".log", StringComparison.OrdinalIgnoreCase));

    /* log_<session>.jsonl and its rotated parts: same events, structured. Archived
     * with the text log, but never read by the diary (it would repeat every line). */
    private static bool IsStructuredLogName(string name) =>
        name.StartsWith("log_", StringComparison.OrdinalIgnoreCase) &&
        Path.GetExtension(name).Equals(".jsonl", StringComparison.OrdinalIgnoreCase);

    private static string[] EventLogFiles(string directory, bool includeStructured = false)
    {
        var files = new List<string>();
        foreach (string path in Directory.EnumerateFiles(directory))
            if (IsEventLogName(Path.GetFileName(path)) ||
                (includeStructured && IsStructuredLogName(Path.GetFileName(path))))
                files.Add(path);
        files.Sort(StringComparer.OrdinalIgnoreCase);
        return files.ToArray();
    }

    /* Two games can share the engine folder: the log of this one is the first that was
     * created between its start and its end. Null when it left none of its own. */
    private static string? OwnLogId(string[] files, DateTime startUtc, DateTime? endUtc) => files
        .Select(f => (name: Path.GetFileName(f), made: File.GetCreationTimeUtc(f)))
        .Where(f => f.name.StartsWith("log_", StringComparison.OrdinalIgnoreCase) && f.name.Length >= 12 &&
                    f.made >= startUtc.AddSeconds(-1) && (endUtc is not DateTime end || f.made <= end.AddSeconds(1)))
        .OrderBy(f => f.made).Select(f => f.name.Substring(4, 8)).FirstOrDefault();

    /* Archives every part for this run without replacing an earlier copy. */
    public static string? ArchiveEventLog(string runtimeDirectory, string sessionDirectory, DateTime sessionStartUtc, DateTime? sessionEndUtc = null)
    {
        string? own = OwnLogId(EventLogFiles(runtimeDirectory, includeStructured: true), sessionStartUtc, sessionEndUtc);
        string? copied = null;
        var sessionIds = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (string source in EventLogFiles(runtimeDirectory, includeStructured: true))
        {
            try
            {
                if (!File.Exists(source) || File.GetLastWriteTimeUtc(source) < sessionStartUtc)
                    continue;
                string name = Path.GetFileName(source);
                if (name.StartsWith("log_", StringComparison.OrdinalIgnoreCase) &&
                    (own == null || !name.StartsWith("log_" + own, StringComparison.OrdinalIgnoreCase)))
                    continue;
                string target = Path.Combine(sessionDirectory, name);
                if (!File.Exists(target))
                    File.Copy(source, target, overwrite: false);
                if (IsEventLogName(name))
                    copied ??= target;
                if (name.StartsWith("log_", StringComparison.OrdinalIgnoreCase) && name.Length >= 12)
                    sessionIds.Add(name.Substring(4, 8));
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
        }

        foreach (string sessionId in sessionIds)
        {
            foreach (string source in Directory.EnumerateFiles(runtimeDirectory, $"crash_{sessionId}_*.dmp"))
            {
                try
                {
                    if (File.GetLastWriteTimeUtc(source) < sessionStartUtc)
                        continue;
                    string target = Path.Combine(sessionDirectory, Path.GetFileName(source));
                    if (!File.Exists(target))
                        File.Copy(source, target, overwrite: false);
                }
                catch (IOException)
                {
                }
                catch (UnauthorizedAccessException)
                {
                }
            }
        }
        return copied;
    }

    /* M0.8.57: diario_partida.log = only what happened in the game (GAME sound
     * events with the original names and the object that made them), the
     * player's input, saves, World Keys, store, progress and errors, taken from
     * the archived session log parts. The full logs stay next to it. */
    private static readonly HashSet<string> DiaryCategories = new(StringComparer.Ordinal)
    {
        "SESSION", "GAME", "INPUT", "SAVE", "WORLDKEYS", "PROGRESS", "SCREEN", "STORE",
        "MOD", "CRASH", "ERROR", "PERF", "VERIFY"
    };

    public static string? WriteGameDiary(string sessionDirectory)
    {
        try
        {
            string target = Path.Combine(sessionDirectory, "diario_partida.log");
            using var writer = new StreamWriter(target, false, new UTF8Encoding(false));
            writer.WriteLine("# Diario de partida: acciones reales del juego (GAME = evento de sonido original" +
                             " y objeto que lo produce), toques (INPUT), guardados (SAVE), World Keys, tienda y errores.");
            writer.WriteLine("# Columnas: hora UTC (ns) | segundos | fotograma | hilo | CATEGORIA | evento : detalles");
            int kept = 0;
            foreach (string source in EventLogFiles(sessionDirectory))
            {
                foreach (string line in File.ReadLines(source))
                {
                    if (line.StartsWith("#", StringComparison.Ordinal))
                    {
                        if (line.StartsWith("# end:", StringComparison.Ordinal) ||
                            line.StartsWith("# identity:", StringComparison.Ordinal))
                            writer.WriteLine(line);
                        continue;
                    }
                    string[] parts = line.Split(' ', 6, StringSplitOptions.RemoveEmptyEntries);
                    if (parts.Length >= 5 && DiaryCategories.Contains(parts[4]))
                    {
                        writer.WriteLine(line);
                        ++kept;
                    }
                }
            }
            writer.WriteLine("# lineas: " + kept);
            return target;
        }
        catch (IOException)
        {
            return null;
        }
        catch (UnauthorizedAccessException)
        {
            return null;
        }
    }

    public void Dispose()
    {
        _timer?.Dispose();
        _timer = null;
        if (Directory.Exists(_userdata) && Directory.Exists(_snapshotDirectory))
            Scan(); /* catch the save written while the game was closing */
    }
}
