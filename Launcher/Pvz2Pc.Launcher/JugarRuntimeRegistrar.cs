namespace Pvz2Pc.Launcher;

/* M0.8.47: the tested engine lives in D:\PVZ2PC\JUGAR (with its VERSION.txt).
 * The launcher only starts REGISTERED runtimes (hash-verified copies under
 * Runtimes\), so at start-up it registers that engine through the same
 * LocalEngineRuntime.Import path the "Registrar motor (EXE)" button uses --
 * copy + SHA-256, nothing is executed -- and makes it the preferred engine of
 * every profile that has none, or whose preferred engine was an earlier
 * JUGAR one. A runtime the player picked by hand is never replaced. */
public static class JugarRuntimeRegistrar
{
    public const string NamePrefix = "JUGAR · ";

    public static string? FindJugarExecutable(string baseDirectory)
    {
        DirectoryInfo? current = new(baseDirectory);
        while (current != null)
        {
            string candidate = Path.Combine(current.FullName, "JUGAR", "pvz2native.exe");
            if (File.Exists(candidate))
                return candidate;
            current = current.Parent;
        }
        const string known = @"D:\PVZ2PC\JUGAR\pvz2native.exe"; /* this PC's play folder */
        return File.Exists(known) ? known : null;
    }

    /* Returns a status line for the launcher, or null when there was nothing
     * to do. Never throws for an ordinary failure: the launcher keeps working
     * with whatever runtimes it already had. */
    public static string? TryRegister(LauncherStore store, LauncherState state, string baseDirectory)
    {
        string? exe = FindJugarExecutable(baseDirectory);
        if (exe == null || state.Builds == null || state.Builds.Count == 0)
            return null;
        try
        {
            string version = "";
            string versionFile = Path.Combine(Path.GetDirectoryName(exe)!, "VERSION.txt");
            if (File.Exists(versionFile))
            {
                string first = File.ReadLines(versionFile).FirstOrDefault() ?? "";
                if (first.StartsWith("Version:", StringComparison.OrdinalIgnoreCase))
                    version = first["Version:".Length..].Trim().Split(' ', 2)[0];
            }
            string name = NamePrefix + (version.Length > 0 ? version : "motor de JUGAR");
            LocalEngineImportResult result = LocalEngineRuntime.Import(exe, name, store, state);
            EngineRuntime runtime = result.Runtime;

            int switched = 0;
            foreach (PlayerProfile profile in state.Profiles)
            {
                EngineRuntime? current = state.EngineRuntimes.FirstOrDefault(r => r.Id == profile.PreferredEngineRuntimeId);
                bool replaceable = current == null ||
                                   current.DisplayName.StartsWith(NamePrefix, StringComparison.Ordinal);
                if (replaceable && profile.PreferredEngineRuntimeId != runtime.Id)
                {
                    profile.PreferredEngineRuntimeId = runtime.Id;
                    ++switched;
                }
            }
            return (result.AlreadyRegistered ? "Motor de JUGAR ya registrado: " : "Motor de JUGAR registrado: ") +
                   runtime.DisplayName + (switched > 0 ? " (elegido en " + switched + " perfil/es)." : ".");
        }
        catch (Exception ex) when (ex is IOException or InvalidDataException or UnauthorizedAccessException
                                       or ArgumentException)
        {
            return "No se pudo registrar el motor de JUGAR: " + ex.Message;
        }
    }
}
