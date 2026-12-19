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
            var supportedCodes = new HashSet<uint>();
            var supportedNames = new HashSet<string>(StringComparer.Ordinal);
            string versionFile = Path.Combine(Path.GetDirectoryName(exe)!, "VERSION.txt");
            if (File.Exists(versionFile))
            {
                string first = File.ReadLines(versionFile).FirstOrDefault() ?? "";
                if (first.StartsWith("Version:", StringComparison.OrdinalIgnoreCase))
                    version = first["Version:".Length..].Trim().Split(' ', 2)[0];
                /* M0.8.52: "Soporta versionCode: 1064, 563" names the game builds this
                 * engine was tested with; only installed ARM32 builds with those
                 * versionCodes are added to the runtime. */
                const string key = "Soporta versionCode:";
                string? line = File.ReadLines(versionFile)
                    .FirstOrDefault(l => l.StartsWith(key, StringComparison.OrdinalIgnoreCase));
                if (line != null)
                    foreach (string part in line[key.Length..].Split(',', StringSplitOptions.TrimEntries))
                        if (uint.TryParse(part, out uint code))
                            supportedCodes.Add(code);
                /* 0.3.6 VERSION.txt: "Versiones de juego compatibles probadas: 8.8.1
                 * (versionCode 563, ARM32), 13.5.2 (ARM32)" and "Motor: M0.8.67 ...".
                 * Without this the engine only covered the build installed first. */
                const string newKey = "Versiones de juego compatibles probadas:";
                string? newLine = File.ReadLines(versionFile)
                    .FirstOrDefault(l => l.StartsWith(newKey, StringComparison.OrdinalIgnoreCase));
                if (newLine != null)
                {
                    foreach (System.Text.RegularExpressions.Match m in
                             System.Text.RegularExpressions.Regex.Matches(newLine, @"versionCode\s+(\d+)"))
                        supportedCodes.Add(uint.Parse(m.Groups[1].Value));
                    foreach (System.Text.RegularExpressions.Match m in
                             System.Text.RegularExpressions.Regex.Matches(newLine[newKey.Length..], @"\b(\d+\.\d+\.\d+)\b"))
                        supportedNames.Add(m.Groups[1].Value);
                }
                if (version.Length == 0)
                {
                    string? motor = File.ReadLines(versionFile)
                        .FirstOrDefault(l => l.StartsWith("Motor:", StringComparison.OrdinalIgnoreCase));
                    if (motor != null)
                        version = motor["Motor:".Length..].Trim().Split(' ', 2)[0];
                }
            }
            string name = NamePrefix + (version.Length > 0 ? version : "motor de JUGAR");
            LocalEngineImportResult result = LocalEngineRuntime.Import(exe, name, store, state);
            EngineRuntime runtime = result.Runtime;
            /* 0.3.2: a package can bring DLLs the registered copy lacks (the MSVC
             * runtime was missing on PCs without the VC++ redistributable). Copy any
             * new DLL next to the registered engine and pin it by SHA-256. */
            if (result.AlreadyRegistered)
            {
                string sourceDir = Path.GetDirectoryName(exe)!;
                string runtimeDir = Path.GetDirectoryName(runtime.ExecutablePath)!;
                foreach (string dll in Directory.EnumerateFiles(sourceDir, "*.dll", SearchOption.TopDirectoryOnly))
                {
                    string dllName = Path.GetFileName(dll);
                    if (runtime.RequiredFiles.Any(f => string.Equals(f.Name, dllName, StringComparison.OrdinalIgnoreCase)) ||
                        File.Exists(Path.Combine(runtimeDir, dllName)))
                        continue;
                    File.Copy(dll, Path.Combine(runtimeDir, dllName));
                    using var stream = File.OpenRead(Path.Combine(runtimeDir, dllName));
                    runtime.RequiredFiles.Add(new EngineRuntimeFile
                    {
                        Name = dllName,
                        Sha256 = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(stream)),
                        Length = stream.Length
                    });
                }
            }
            int added = 0;
            foreach (GameBuild build in state.Builds)
            {
                if ((supportedCodes.Contains(build.VersionCode) ||
                     supportedNames.Contains(build.VersionName ?? "")) &&
                    string.Equals(build.Architecture, "ARM32", StringComparison.Ordinal) &&
                    !string.IsNullOrWhiteSpace(build.Id) &&
                    !runtime.SupportedBuildIds.Contains(build.Id, StringComparer.Ordinal))
                {
                    runtime.SupportedBuildIds.Add(build.Id);
                    ++added;
                }
            }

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
                   runtime.DisplayName + (switched > 0 ? " (elegido en " + switched + " perfil/es)" : "") +
                   (added > 0 ? " · +" + added + " versión/es del juego admitidas." : ".");
        }
        catch (Exception ex) when (ex is IOException or InvalidDataException or UnauthorizedAccessException
                                       or ArgumentException)
        {
            return "No se pudo registrar el motor de JUGAR: " + ex.Message;
        }
    }
}
