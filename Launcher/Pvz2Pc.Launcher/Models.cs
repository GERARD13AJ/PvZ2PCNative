using System.Text.Json.Serialization;

namespace Pvz2Pc.Launcher;

public sealed class LauncherState
{
    public int SchemaVersion { get; set; } = 3;
    // Kept only so schema-2 state files can be read. Launches never trust this legacy path.
    public string RuntimePath { get; set; } = "";
    public List<EngineRuntime> EngineRuntimes { get; set; } = [];
    public string ActiveProfileId { get; set; } = "";
    public List<PlayerProfile> Profiles { get; set; } = [];
    public List<GameBuild> Builds { get; set; } = [];
    /* M0.8.46: the Ajustes page. Missing in older state.json -> defaults. */
    public GameSettings Settings { get; set; } = new();
}

/* Written to the session config.ini every time a game is launched. Every
 * PC-only extra can be switched off here (user request: toggles for every
 * new feature). Keys map 1:1 to pvz2native's config.cpp. */
public sealed class GameSettings
{
    public bool Maximized { get; set; } = true;     /* [video] maximized */
    public bool Fullscreen { get; set; }             /* [video] fullscreen */
    public bool OwnCursor { get; set; } = true;     /* off -> [paths] cursor = system */
    public int FpsLimit { get; set; } = 60;          /* [video] fps_limit */
    public string Language { get; set; } = "es_ES"; /* [game] user_locale */
    public bool FastMode { get; set; } = true;      /* [cpu] fastmem */
    public bool DetailedLog { get; set; }            /* [log] verbose + input */
    /* M0.8.47: real window and render-surface controls. A non-zero width/height
     * becomes the internal render resolution; MaximizeAfterBoot fills the screen
     * afterwards, so the host scales the finished frame. */
    public bool VSync { get; set; } = true;          /* [video] vsync */
    public int WindowWidth { get; set; }             /* [video] width, 0 = auto */
    public int WindowHeight { get; set; }            /* [video] height, 0 = auto */
    public bool MaximizeAfterBoot { get; set; }       /* [video] maximize_after_boot */
    public string PerformanceProfile { get; set; } = "Alto";
    /* M0.8.46: folder name (under Mods) of the active data mod, "" = original
     * game. One at a time: a data mod replaces the whole game data file. */
    public string ActiveDataMod { get; set; } = "";
    /* M0.8.48: the two local exchanges between the game's own currencies
     * (launcher buttons). Defaults keep a 100 coins = 1 gem purchase rate and
     * sell gems at 80 coins each; buying and selling back always loses value,
     * so repeated conversions can never multiply resources. */
    public const long DefaultExchangeCoinCost = 1000;
    public const long DefaultExchangeGemGain = 10;
    public const long DefaultExchangeGemCost = 10;
    public const long DefaultExchangeCoinGain = 800;
    public long ExchangeCoinCost { get; set; } = DefaultExchangeCoinCost;
    public long ExchangeGemGain { get; set; } = DefaultExchangeGemGain;
    public long ExchangeGemCost { get; set; } = DefaultExchangeGemCost;
    public long ExchangeCoinGain { get; set; } = DefaultExchangeCoinGain;

    public static readonly int[] AllowedFps = [30, 60, 120, 144];
    public static readonly string[] AllowedProfiles = ["Ultra", "Alto", "Medio", "Bajo", "Muy bajo"];
    public const string CustomProfile = "Personalizado";
    public static readonly string[] AllowedLanguages = ["es_ES", "en_US"];

    public void Normalize()
    {
        if (!AllowedFps.Contains(FpsLimit)) FpsLimit = 60;
        /* "Personalizado" is a real state: the saved values match no preset. It
         * must survive Normalize, or the next load shows a preset name that the
         * values do not match and selecting that preset does nothing. */
        if (!AllowedProfiles.Contains(PerformanceProfile) && PerformanceProfile != CustomProfile)
            PerformanceProfile = "Alto";
        if (!AllowedLanguages.Contains(Language)) Language = "es_ES";
        if (WindowWidth < 0) WindowWidth = 0;
        if (WindowHeight < 0) WindowHeight = 0;
        if ((WindowWidth == 0) != (WindowHeight == 0)) { WindowWidth = 0; WindowHeight = 0; }
        if (WindowWidth == 0) MaximizeAfterBoot = false;
        const long maxRate = 100_000_000;
        bool badExchange = ExchangeCoinCost <= 0 || ExchangeGemGain <= 0 ||
                           ExchangeGemCost <= 0 || ExchangeCoinGain <= 0 ||
                           ExchangeCoinCost > maxRate || ExchangeGemGain > maxRate ||
                           ExchangeGemCost > maxRate || ExchangeCoinGain > maxRate ||
                           ExchangeCoinCost * ExchangeGemCost < ExchangeCoinGain * ExchangeGemGain;
        if (badExchange)
        {
            ExchangeCoinCost = DefaultExchangeCoinCost;
            ExchangeGemGain = DefaultExchangeGemGain;
            ExchangeGemCost = DefaultExchangeGemCost;
            ExchangeCoinGain = DefaultExchangeCoinGain;
        }
    }

    /* One place for the five presets, so the UI and the saved state cannot
     * disagree. Only settings the engine really honours are changed: render
     * scale, FPS cap, vsync and window size. Effects and shader quality have no
     * verified engine hook in this version, so they are not faked here. */
    public void ApplyPerformanceProfile(string profile)
    {
        PerformanceProfile = profile;
        switch (profile)
        {
            /* Ultra and Alto used to hold identical values, so the label could
             * not tell them apart: every check reported Ultra and selecting
             * Alto changed nothing. Ultra now targets high-refresh displays
             * (the engine measured 119.9 FPS on the reference PC); a 60 Hz
             * monitor still caps it at 60 through VSync. */
            case "Ultra":
                FpsLimit = 120; VSync = true; Maximized = true; Fullscreen = false;
                WindowWidth = 0; WindowHeight = 0; MaximizeAfterBoot = false;
                break;
            case "Alto":
                FpsLimit = 60; VSync = true; Maximized = true; Fullscreen = false;
                WindowWidth = 0; WindowHeight = 0; MaximizeAfterBoot = false;
                break;
            case "Medio":
                FpsLimit = 60; VSync = true; Maximized = false; Fullscreen = false;
                WindowWidth = 1280; WindowHeight = 720; MaximizeAfterBoot = true;
                break;
            case "Bajo":
                FpsLimit = 30; VSync = true; Maximized = false; Fullscreen = false;
                WindowWidth = 1280; WindowHeight = 720; MaximizeAfterBoot = true;
                break;
            case "Muy bajo":
                FpsLimit = 30; VSync = false; Maximized = false; Fullscreen = false;
                WindowWidth = 1024; WindowHeight = 576; MaximizeAfterBoot = true;
                break;
        }
    }

    public string MatchingProfile()
    {
        foreach (string profile in AllowedProfiles)
        {
            var probe = new GameSettings { PerformanceProfile = profile };
            probe.ApplyPerformanceProfile(profile);
            if (probe.FpsLimit == FpsLimit && probe.VSync == VSync &&
                probe.Maximized == Maximized && probe.Fullscreen == Fullscreen &&
                probe.MaximizeAfterBoot == MaximizeAfterBoot &&
                probe.WindowWidth == WindowWidth && probe.WindowHeight == WindowHeight)
                return profile;
        }
        return CustomProfile;
    }
}

public sealed class PlayerProfile
{
    public string Id { get; set; } = Guid.NewGuid().ToString("N");
    public string Name { get; set; } = "Jugador 1";
    public bool Archived { get; set; }
    public string PreferredBuildId { get; set; } = "";
    public string PreferredEngineRuntimeId { get; set; } = "";
    /* Local host-side sandbox panel; stored per profile and off by default. */
    public bool SandboxToolkitEnabled { get; set; }
    /* M0.8.47: World Keys (Keysplosion 5.3.1) -> [mods] keysplosion. On by
     * default (user request); off = original game. Switching it off never
     * closes worlds already opened: they live in the game's own save. */
    public bool WorldKeysEnabled { get; set; } = true;
    /* Resource overlays are independently selected and enabled per profile and game build. */
    public Dictionary<string, string> ResourceOverlayIdsByBuild { get; set; } = [];
    public HashSet<string> EnabledResourceOverlayBuildIds { get; set; } = [];
    public DateTime CreatedUtc { get; set; } = DateTime.UtcNow;

    [JsonIgnore]
    public string DisplayName => Archived ? Name + " (archivado)" : Name;

    public override string ToString() => DisplayName;
}

/* M0.8.46: one folder under Mods. Phase 1 understands "data mods": the folder
 * carries its own game data file (an .obb that is an RSB archive, magic
 * "1bsr") which replaces the original one while the mod is switched on. The
 * original files are never touched. Optional mod.json: {"name", "description",
 * "version", "for_game"}. */
public sealed class ModEntry
{
    public string Name { get; init; } = "";        /* folder name = id */
    public string Folder { get; init; } = "";
    public string Title { get; init; } = "";
    public string Description { get; init; } = "";
    public string ObbPath { get; init; } = "";
    public bool HasValidObb { get; init; }
    public string Status { get; init; } = "";
    public bool Enabled { get; set; }
}

public sealed class GameBuild
{
    public string Id { get; set; } = Guid.NewGuid().ToString("N");
    public string DisplayName { get; set; } = "";
    public string SoPath { get; set; } = "";
    public string ObbPath { get; set; } = "";
    public string Architecture { get; set; } = "";
    public string PackageName { get; set; } = "";
    public string VersionName { get; set; } = "";
    public uint VersionCode { get; set; }
    public uint? VersionCodeMajor { get; set; }
    public string PackageSha256 { get; set; } = "";
    public string SourceLabel { get; set; } = "Importación local; origen no auditado.";
    public string SoSha256 { get; set; } = "";
    public string ObbSha256 { get; set; } = "";
    public List<ElfDependencyFile> NativeLibraries { get; set; } = [];
    public long SoLength { get; set; }
    public long ObbLength { get; set; }
    public long SoLastWriteUtcTicks { get; set; }
    public long ObbLastWriteUtcTicks { get; set; }
    public DateTime RegisteredUtc { get; set; } = DateTime.UtcNow;
    public string Provenance { get; set; } = "Archivos locales aportados por el usuario; origen no auditado por el launcher.";

    [JsonIgnore]
    public string Summary => Architecture == "ARM64"
        ? DisplayName + " · ARM64 · Experimental"
        : DisplayName + " · ARM32";

    public override string ToString() => Summary;
}

public sealed class EngineRuntime
{
    public string Id { get; set; } = "";
    public string DisplayName { get; set; } = "";
    public string Version { get; set; } = "";
    public string ExecutablePath { get; set; } = "";
    public string ExecutableSha256 { get; set; } = "";
    public string Status { get; set; } = "Experimental";
    /* Explicit capability flag; legacy engines default to false. */
    public bool SupportsResourceOverlay { get; set; }
    /* Capabilities claimed by a hash-pinned development package manifest. */
    public List<string> DeclaredCapabilities { get; set; } = [];
    public string IsolatedProfileId { get; set; } = "";
    public string SourceLabel { get; set; } = "";
    public List<EngineRuntimeFile> RequiredFiles { get; set; } = [];
    public List<string> SupportedBuildIds { get; set; } = [];
    public DateTime RegisteredUtc { get; set; } = DateTime.UtcNow;

    [JsonIgnore]
    public string Summary => $"{DisplayName} · {Status}";

    public override string ToString() => Summary;
}

public sealed class EngineRuntimeFile
{
    public string Name { get; set; } = "";
    public string Sha256 { get; set; } = "";
    public long Length { get; set; }
}
