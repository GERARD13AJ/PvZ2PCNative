using System.IO;

namespace Pvz2Pc.Launcher;

/* Recovery helpers for a staged installer update (see GitHubUpdater.BuildInstallerUpdateScript).
 *
 * The updater .cmd writes update_result.txt in the package root (OK or FAIL),
 * removes update_in_progress.txt only when the attempt ends, and keeps
 * Launcher.bak / JUGAR.bak only while the install is running. If the launcher
 * starts and a marker or a backup folder is still there, the updater never
 * finished (for example, the PC was switched off in the middle). The launcher
 * is running, so the leftovers are stale: they are removed and the player gets
 * a clear message. A marker younger than StaleMarkerAge means the updater may
 * still be working: nothing is touched then. */
public static class UpdateRecovery
{
    public const string ResultFileName = "update_result.txt";
    public const string InProgressFileName = "update_in_progress.txt";
    public const string OkToken = "OK";
    public const string FailToken = "FAIL";
    public static readonly TimeSpan StaleMarkerAge = TimeSpan.FromMinutes(15);

    private static readonly string[] BackupNames = ["Launcher.bak", "JUGAR.bak", "Launcher.bak.tmp", "JUGAR.bak.tmp"];

    public static string? RecoverOnStartup(string packageRoot, DateTime utcNow)
    {
        try
        {
            string marker = Path.Combine(packageRoot, InProgressFileName);
            bool markerExists = File.Exists(marker);
            if (markerExists &&
                utcNow - File.GetLastWriteTimeUtc(marker) < StaleMarkerAge)
            {
                return null; // an update may still be running; leave everything alone
            }

            bool interrupted = markerExists;
            if (markerExists)
                TryDeleteFile(marker);
            foreach (string name in BackupNames)
            {
                string dir = Path.Combine(packageRoot, name);
                if (Directory.Exists(dir))
                    TryDeleteDirectory(dir);
            }

            string? resultMessage = ConsumeResultMessage(packageRoot);
            if (!string.IsNullOrWhiteSpace(resultMessage))
                return resultMessage;
            if (interrupted)
            {
                return "La actualización anterior quedó interrumpida. El Launcher funciona, pero si algo falla " +
                       "vuelve a instalar la versión actual con su instalador; tus partidas y perfiles no se han tocado.";
            }
            return null;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            return null;
        }
    }

    public static string? ConsumeResultMessage(string packageRoot)
    {
        string path = Path.Combine(packageRoot, ResultFileName);
        if (!File.Exists(path))
            return null;
        string text;
        try
        {
            text = File.ReadAllText(path).Trim();
            File.Delete(path);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            return null;
        }
        if (text.StartsWith(FailToken, StringComparison.OrdinalIgnoreCase))
            return "La actualización no se pudo aplicar. Se restauró la versión anterior y tus datos no se han tocado.";
        if (text.StartsWith(OkToken, StringComparison.OrdinalIgnoreCase))
            return "Actualización completada. Ahora tienes la versión " + AppInfo.DisplayVersion + ".";
        return null;
    }

    private static void TryDeleteFile(string path)
    {
        try { File.Delete(path); }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException) { }
    }

    private static void TryDeleteDirectory(string path)
    {
        try { Directory.Delete(path, recursive: true); }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException) { }
    }
}
