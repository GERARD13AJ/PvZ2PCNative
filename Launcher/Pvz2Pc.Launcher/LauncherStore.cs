using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json;

namespace Pvz2Pc.Launcher;

public sealed class LauncherStore
{
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        WriteIndented = true,
        PropertyNameCaseInsensitive = true
    };

    public string RootDirectory { get; }

    public LauncherStore(string? rootDirectory = null)
    {
        /* M0.8.59: PVZ2PC_DATA_ROOT chooses another data folder (portable use, or a
         * clean "first run on a friend's PC" test that leaves the real data alone). */
        string? envRoot = Environment.GetEnvironmentVariable("PVZ2PC_DATA_ROOT");
        RootDirectory = rootDirectory ??
                        (!string.IsNullOrWhiteSpace(envRoot) ? Path.GetFullPath(envRoot) : null) ??
                        PublicPackage.Current?.DataDirectory ??
                        InstalledDataRoot() ?? Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "PVZ2PCNative");
    }

    /* M0.8.52: a launcher installed as <root>\Launcher\App keeps its data in
     * <root> (D:\PVZ2PC\PVZ2PCNative on this PC) instead of %LOCALAPPDATA%,
     * which lives on the nearly full C: drive and may be virtualised. Only used
     * when <root>\Launcher\state.json already exists. */
    private static string? InstalledDataRoot()
    {
        try
        {
            var app = new DirectoryInfo(AppContext.BaseDirectory.TrimEnd(Path.DirectorySeparatorChar));
            if (!string.Equals(app.Name, "App", StringComparison.OrdinalIgnoreCase)) return null;
            DirectoryInfo? launcher = app.Parent;
            DirectoryInfo? root = launcher?.Parent;
            if (launcher == null || root == null ||
                !string.Equals(launcher.Name, "Launcher", StringComparison.OrdinalIgnoreCase)) return null;
            return File.Exists(Path.Combine(launcher.FullName, "state.json")) ? root.FullName : null;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException)
        {
            return null;
        }
    }

    public string LauncherDirectory => Path.Combine(RootDirectory, "Launcher");
    public string StatePath => Path.Combine(LauncherDirectory, "state.json");
    public string ModsDirectory => Path.Combine(RootDirectory, "Mods");
    public string ProfilesDirectory => Path.Combine(RootDirectory, "Profiles");
    public string SessionsDirectory => Path.Combine(RootDirectory, "Sessions");
    public string GameVersionsDirectory => Path.Combine(RootDirectory, "GameVersions");
    public string EngineRuntimesDirectory => Path.Combine(RootDirectory, "Runtimes");

    public LauncherState Load()
    {
        Directory.CreateDirectory(LauncherDirectory);
        Directory.CreateDirectory(ModsDirectory);
        Directory.CreateDirectory(ProfilesDirectory);
        Directory.CreateDirectory(SessionsDirectory);
        Directory.CreateDirectory(GameVersionsDirectory);
        Directory.CreateDirectory(EngineRuntimesDirectory);

        LauncherState? state = null;
        if (File.Exists(StatePath))
        {
            try
            {
                state = JsonSerializer.Deserialize<LauncherState>(File.ReadAllText(StatePath), JsonOptions);
            }
            catch (Exception ex) when (ex is IOException or JsonException or UnauthorizedAccessException)
            {
                string preserved = StatePath + ".corrupt-" + DateTime.UtcNow.ToString("yyyyMMdd-HHmmss");
                File.Move(StatePath, preserved, false);
                System.Windows.MessageBox.Show(
                    "El índice del launcher estaba dañado. Lo he conservado en:\n" + preserved +
                    "\n\nSe creará un índice nuevo. Los archivos del juego y perfiles no se han borrado.",
                    "PVZ2 PC Native", System.Windows.MessageBoxButton.OK, System.Windows.MessageBoxImage.Warning);
            }
        }

        state ??= new LauncherState();
        state.Profiles ??= [];
        state.Builds ??= [];
        state.EngineRuntimes ??= [];
        state.Settings ??= new GameSettings();
        foreach (PlayerProfile profile in state.Profiles)
        {
            profile.Name ??= "Jugador";
            profile.PreferredBuildId ??= "";
            profile.PreferredEngineRuntimeId ??= "";
            profile.ResourceOverlayIdsByBuild ??= [];
            profile.EnabledResourceOverlayBuildIds ??= [];
            profile.EnabledModIds ??= [];
            profile.Exchange?.Normalize();
            if (profile.SandboxToolkitEnabled)
                profile.EnabledModIds.Add(BuiltInMods.ModMenuId);
        }
        foreach (GameBuild build in state.Builds)
            build.NativeLibraries ??= [];
        foreach (EngineRuntime runtime in state.EngineRuntimes)
        {
            runtime.Id ??= "";
            runtime.DisplayName ??= "Motor sin nombre";
            runtime.Version ??= "Versión no declarada";
            runtime.ExecutablePath ??= "";
            runtime.ExecutableSha256 ??= "";
            runtime.Status ??= "Incomplete";
            runtime.IsolatedProfileId ??= "";
            runtime.SourceLabel ??= "";
            runtime.RequiredFiles ??= [];
            runtime.SupportedBuildIds ??= [];
        }
        state.SchemaVersion = 3;
        state.RuntimePath = "";

        if (state.Profiles.Count == 0)
        {
            var profile = new PlayerProfile { Name = "Jugador 1" };
            state.Profiles.Add(profile);
            state.ActiveProfileId = profile.Id;
        }

        /* Never strand the user if all profiles were archived by an older build
         * or after manual state editing. Reactivate the most recently created. */
        if (!state.Profiles.Any(p => !p.Archived))
        {
            var latest = state.Profiles.OrderByDescending(p => p.CreatedUtc).First();
            latest.Archived = false;
            state.ActiveProfileId = latest.Id;
        }

        if (!state.Profiles.Any(p => p.Id == state.ActiveProfileId && !p.Archived))
            state.ActiveProfileId = state.Profiles.First(p => !p.Archived).Id;

        Save(state);
        return state;
    }

    public void Save(LauncherState state)
    {
        Directory.CreateDirectory(LauncherDirectory);

        // Each process/save gets its own temporary file. A fixed state.json.tmp
        // lets two launcher instances collide and can produce Access Denied.
        string temp = $"{StatePath}.{Environment.ProcessId}.{Guid.NewGuid():N}.tmp";
        byte[] data = Encoding.UTF8.GetBytes(JsonSerializer.Serialize(state, JsonOptions));

        try
        {
            using (var stream = new FileStream(
                temp,
                FileMode.CreateNew,
                FileAccess.Write,
                FileShare.None,
                bufferSize: 4096,
                options: FileOptions.WriteThrough))
            {
                stream.Write(data, 0, data.Length);
                stream.Flush(flushToDisk: true);
            }

            // Rename on the same volume so readers never see a partially-written JSON file.
            File.Move(temp, StatePath, overwrite: true);
        }
        finally
        {
            try
            {
                if (File.Exists(temp))
                    File.Delete(temp);
            }
            catch (IOException)
            {
                // Keep the original state intact if cleanup is temporarily blocked.
            }
            catch (UnauthorizedAccessException)
            {
                // Cleanup failure must not hide the original save exception.
            }
        }
    }

    public string GetProfilePreferencesDirectory(PlayerProfile profile, GameBuild build) =>
        Path.Combine(ProfilesDirectory, profile.Id, "Preferences", build.Id);

    public string GetProfileGameDataDirectory(PlayerProfile profile, GameBuild build) =>
        Path.Combine(ProfilesDirectory, profile.Id, "GameData", build.Id, "userdata");

    public string GetProfileModOverlayRoot(PlayerProfile profile, GameBuild build) =>
        Path.Combine(ProfilesDirectory, SafePathSegment(profile.Id, "profile ID"), "Mods",
            SafePathSegment(build.Id, "game build ID"), "Overlays");

    public string GetProfileModOverlayDirectory(PlayerProfile profile, GameBuild build, string overlayId)
    {
        if (overlayId.Length != 24 || !overlayId.All(Uri.IsHexDigit))
            throw new InvalidDataException("El identificador guardado del overlay no es válido.");
        return Path.Combine(GetProfileModOverlayRoot(profile, build), overlayId.ToLowerInvariant());
    }

    private static string SafePathSegment(string value, string label)
    {
        if (string.IsNullOrWhiteSpace(value) || value is "." or ".." || value.Length > 128 ||
            value.Any(ch => ch < 32 || "<>:\"/\\|?*".Contains(ch)) ||
            value.EndsWith(' ') || value.EndsWith('.'))
            throw new InvalidDataException("El " + label + " guardado contiene una ruta no válida.");
        return value;
    }

    public string GetSessionConfigPath(PlayerProfile profile, GameBuild build) =>
        Path.Combine(SessionsDirectory, profile.Id, build.Id, "config.ini");

    public string CreateSessionDirectory(PlayerProfile profile, GameBuild build, out string sessionId)
    {
        sessionId = DateTime.UtcNow.ToString("yyyyMMddTHHmmssfffZ") + "-" + Guid.NewGuid().ToString("N")[..8];
        string directory = Path.Combine(SessionsDirectory, profile.Id, build.Id, "runs", sessionId);
        Directory.CreateDirectory(directory);
        return directory;
    }

    /* The engine's event log archived next to runtime.log (console output). The
     * structured .jsonl is preferred, then the text log; runtime.log is what is
     * left when the engine never got to write one. */
    private static string PreferEventLog(string runtimeLog)
    {
        string directory = Path.GetDirectoryName(runtimeLog)!;
        foreach (string pattern in new[] { "log_*.jsonl", "log_*.log" })
        {
            string? eventLog = Directory.GetFiles(directory, pattern)
                .Where(path => !Path.GetFileName(path).Contains(".part-", StringComparison.OrdinalIgnoreCase))
                .OrderByDescending(File.GetLastWriteTimeUtc)
                .FirstOrDefault();
            if (eventLog != null)
                return eventLog;
        }
        return runtimeLog;
    }

    public string? GetMostRecentSessionLog(PlayerProfile profile, GameBuild build)
    {
        string runs = Path.Combine(SessionsDirectory, profile.Id, build.Id, "runs");
        if (Directory.Exists(runs))
        {
            string? latest = Directory.GetDirectories(runs)
                .Select(directory => Path.Combine(directory, "runtime.log"))
                .Where(File.Exists)
                .OrderByDescending(path => File.GetLastWriteTimeUtc(path))
                .FirstOrDefault();
            if (latest != null)
                return PreferEventLog(latest);
        }

        string legacy = Path.Combine(SessionsDirectory, profile.Id, build.Id, "runtime.log");
        return File.Exists(legacy) ? legacy : null;
    }
}
