using System.Diagnostics;
using System.IO;
using System.Text.Json;

namespace Pvz2Pc.Launcher;

/* Several games may be open at once (0.3.15), but never two on the same save:
 * both would rewrite pp.dat. A save belongs to one profile and one game version,
 * so the running sessions of that pair are the only ones that matter. They are
 * read from session.json, which also covers a launcher opened after the game. */
public static class RunningGames
{
    public readonly record struct Running(int ProcessId, DateTime? StartedUtc);

    public static List<Running> Current()
    {
        var found = new List<Running>();
        foreach (Process process in Process.GetProcessesByName("pvz2native"))
        {
            using (process)
            {
                try
                {
                    /* 2026-12-23: Windows can keep the entry of a finished game (no threads,
                     * access denied) until the next restart; it is not a running game. */
                    if (process.Threads.Count == 0 || process.HasExited)
                        continue;
                    found.Add(new Running(process.Id, process.StartTime.ToUniversalTime()));
                }
                catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception or NotSupportedException)
                {
                    found.Add(new Running(process.Id, null));
                }
            }
        }
        return found;
    }

    /* The process that is using this save, or null when it is free. */
    public static int? UsingSave(string sessionsDirectory, string profileId, string buildId, IReadOnlyCollection<Running> running)
    {
        string runs = Path.Combine(sessionsDirectory, profileId, buildId, "runs");
        if (running.Count == 0 || !Directory.Exists(runs))
            return null;
        foreach (string run in Directory.EnumerateDirectories(runs))
        {
            try
            {
                using JsonDocument record = JsonDocument.Parse(File.ReadAllBytes(Path.Combine(run, "session.json")));
                JsonElement root = record.RootElement;
                if (root.GetProperty("status").GetString() != "running")
                    continue;
                int id = root.GetProperty("processId").GetInt32();
                DateTime started = root.GetProperty("startedUtc").GetDateTime().ToUniversalTime();
                /* Windows reuses process numbers: the start time tells them apart. */
                if (running.Any(r => r.ProcessId == id &&
                        (r.StartedUtc is not DateTime at || Math.Abs((at - started).TotalSeconds) < 30)))
                    return id;
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException or
                                       KeyNotFoundException or InvalidOperationException or FormatException)
            {
            }
        }
        return null;
    }
}
