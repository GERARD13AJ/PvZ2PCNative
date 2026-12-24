using System.Globalization;
using System.Text;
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
/* M0.8.65 / 0.3.6: per-profile local exchange rates plus the shared parser
 * and the cycle analysis shown in the Launcher UI. */
public sealed class ExchangeRates
{
    public long CoinCost { get; set; } = GameSettings.DefaultExchangeCoinCost;
    public long GemGain { get; set; } = GameSettings.DefaultExchangeGemGain;
    public long GemCost { get; set; } = GameSettings.DefaultExchangeGemCost;
    public long CoinGain { get; set; } = GameSettings.DefaultExchangeCoinGain;

    public void Normalize()
    {
        CoinCost = GameSettings.NormalizeRate(CoinCost, GameSettings.DefaultExchangeCoinCost);
        GemGain = GameSettings.NormalizeRate(GemGain, GameSettings.DefaultExchangeGemGain);
        GemCost = GameSettings.NormalizeRate(GemCost, GameSettings.DefaultExchangeGemCost);
        CoinGain = GameSettings.NormalizeRate(CoinGain, GameSettings.DefaultExchangeCoinGain);
    }

    public ExchangeRates Clone() => new()
    {
        CoinCost = CoinCost, GemGain = GemGain, GemCost = GemCost, CoinGain = CoinGain
    };

    /* Strict parser for the four rate fields: whole numbers from 1 to
     * 2,147,483,647 only. Empty text, signs, decimals, commas, letters and
     * values above the game's signed 32-bit limit are rejected. */
    public static bool TryParseAmount(string? text, out long value)
    {
        value = 0;
        if (string.IsNullOrWhiteSpace(text))
            return false;
        if (!long.TryParse(text.Trim(), NumberStyles.None, CultureInfo.InvariantCulture, out long parsed))
            return false;
        if (parsed <= 0 || parsed > SaveExchange.MaxBalance)
            return false;
        value = parsed;
        return true;
    }

    /* Consequence of using both configured directions one after the other.
     * The balances are capped at int32 max, so a profitable cycle cannot grow
     * without limit, but repeating it raises the balance up to the cap.
     * decimal prevents overflow when all four rates are at the maximum. */
    public ExchangeCycleInfo AnalyzeCycle()
    {
        Normalize();
        decimal cost = (decimal)CoinCost * GemCost;
        decimal gain = (decimal)GemGain * CoinGain;
        decimal factor = cost == 0m ? 0m : gain / cost;
        long fullCycles = GemGain / GemCost;
        decimal coinsAfterCycle = (decimal)fullCycles * CoinGain;
        long leftoverGems = GemGain % GemCost;
        string example = $"{CoinCost:N0} monedas → {GemGain:N0} gemas → {coinsAfterCycle:N0} monedas" +
            (leftoverGems > 0 ? $" y {leftoverGems:N0} gemas" : "");
        bool profitable = gain > cost;
        string summary = profitable
            ? $"CICLO RENTABLE: {example}. Cada ronda completa multiplica las monedas por {factor.ToString("0.####", CultureInfo.InvariantCulture)}; el saldo sube hasta el máximo de {SaveExchange.MaxBalance:N0}."
            : gain == cost
                ? $"Ciclo neutro: {example}. No gana ni pierde monedas."
                : $"Ciclo sin ganancia: {example}. Pierdes monedas al completar la ronda.";
        return new ExchangeCycleInfo(profitable, factor, summary, example);
    }
}

public sealed record ExchangeCycleInfo(bool IsProfitable, decimal Factor, string Summary, string Example);

public sealed class GameSettings
{
    public bool Maximized { get; set; } = true;     /* [video] maximized */
    public bool Fullscreen { get; set; }             /* [video] fullscreen */
    public bool OwnCursor { get; set; } = true;     /* off -> [paths] cursor = system */
    public int FpsLimit { get; set; } = 60;          /* [video] fps_limit */
    public string Language { get; set; } = "es_ES"; /* [game] user_locale */
    public bool FastMode { get; set; } = true;      /* [cpu] fastmem */
    public bool DetailedLog { get; set; }            /* [log] verbose + input */
    /* Update channel: "beta" includes pre-releases (e.g. 0.3.6-alfa), "estable" excludes them. */
    public string UpdateChannel { get; set; } = "beta";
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
     * sell gems at 80 coins each. M0.8.61: the four rates are free: any
     * positive whole amount is accepted in both directions. */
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
        if (!string.Equals(UpdateChannel, "estable", StringComparison.OrdinalIgnoreCase) &&
            !string.Equals(UpdateChannel, "beta", StringComparison.OrdinalIgnoreCase))
            UpdateChannel = "beta";
        else
            UpdateChannel = UpdateChannel.ToLowerInvariant();
        if (WindowWidth < 0) WindowWidth = 0;
        if (WindowHeight < 0) WindowHeight = 0;
        if ((WindowWidth == 0) != (WindowHeight == 0)) { WindowWidth = 0; WindowHeight = 0; }
        if (WindowWidth == 0) MaximizeAfterBoot = false;
        /* M0.8.61: any positive whole amount is valid in either direction. Only a
         * zero or negative value falls back to the default for that field, so a
         * bad field never discards the other three. Values above the game's
         * signed 32-bit balance limit are clamped to that limit so an exchange
         * cannot wrap the balance to a negative number. SaveExchange checks the
         * balances and overflow when the player actually presses the button. */
        ExchangeCoinCost = NormalizeRate(ExchangeCoinCost, DefaultExchangeCoinCost);
        ExchangeGemGain = NormalizeRate(ExchangeGemGain, DefaultExchangeGemGain);
        ExchangeGemCost = NormalizeRate(ExchangeGemCost, DefaultExchangeGemCost);
        ExchangeCoinGain = NormalizeRate(ExchangeCoinGain, DefaultExchangeCoinGain);
    }

    /* M0.8.65 / 0.3.6: one place for the rate limit shared by the global
     * settings and the per-profile rates. A zero or negative value falls back
     * to its default; anything above int32 max is clamped so an exchange can
     * never overflow the game's signed 32-bit balances. */
    public static long NormalizeRate(long value, long fallback) =>
        value <= 0 ? fallback : value > SaveExchange.MaxBalance ? SaveExchange.MaxBalance : value;

    /* One place for the five graphics presets, so the UI and the saved state
     * cannot disagree. The FPS limit is NOT part of a preset: it is an
     * independent setting (see FpsLimit), so changing it never changes the
     * profile and "Ultra + 144 FPS" stays Ultra. Only settings the engine
     * really honours are changed: render resolution, window mode and vsync.
     * Effects and shader quality have no verified engine hook in this version,
     * so they are not faked here. Each preset has distinct graphics values so
     * every one of the five names round-trips through MatchingProfile(). */
    public void ApplyPerformanceProfile(string profile)
    {
        PerformanceProfile = profile;
        switch (profile)
        {
            /* Ultra: the display's own resolution, window maximized at boot. */
            case "Ultra":
                VSync = true; Maximized = true; Fullscreen = false;
                WindowWidth = 0; WindowHeight = 0; MaximizeAfterBoot = false;
                break;
            /* Alto: render surface fixed at 1920x1080, window filled after boot. */
            case "Alto":
                VSync = true; Maximized = false; Fullscreen = false;
                WindowWidth = 1920; WindowHeight = 1080; MaximizeAfterBoot = true;
                break;
            case "Medio":
                VSync = true; Maximized = false; Fullscreen = false;
                WindowWidth = 1280; WindowHeight = 720; MaximizeAfterBoot = true;
                break;
            /* Bajo: 1024x576 with vsync (no tearing). */
            case "Bajo":
                VSync = true; Maximized = false; Fullscreen = false;
                WindowWidth = 1024; WindowHeight = 576; MaximizeAfterBoot = true;
                break;
            /* Muy bajo: 1024x576 without vsync, for the weakest GPUs. */
            case "Muy bajo":
                VSync = false; Maximized = false; Fullscreen = false;
                WindowWidth = 1024; WindowHeight = 576; MaximizeAfterBoot = true;
                break;
        }
    }

    /* Compares only the graphics fields. The FPS cap is independent and must
     * never turn a chosen profile into "Personalizado". */
    public string MatchingProfile()
    {
        foreach (string profile in AllowedProfiles)
        {
            var probe = new GameSettings { PerformanceProfile = profile };
            probe.ApplyPerformanceProfile(profile);
            if (probe.VSync == VSync && probe.Maximized == Maximized && probe.Fullscreen == Fullscreen &&
                probe.MaximizeAfterBoot == MaximizeAfterBoot &&
                probe.WindowWidth == WindowWidth && probe.WindowHeight == WindowHeight)
                return profile;
        }
        return CustomProfile;
    }

    /* Short description of the current render surface for the settings page. */
    public string GraphicsDescription()
    {
        string render;
        if (WindowWidth > 0 && WindowHeight > 0)
            render = $"Render {WindowWidth}×{WindowHeight}" +
                     (MaximizeAfterBoot ? " (la ventana se maximiza al arrancar)" : "");
        else if (Fullscreen)
            render = "Pantalla completa a resolución de la pantalla";
        else
            render = Maximized
                ? "Resolución de la pantalla, ventana maximizada al arrancar"
                : "Resolución de la pantalla, ventana sin maximizar";
        return render + (VSync ? " · VSync activado" : " · VSync desactivado");
    }

    /* Writes the settings sections of the session config.ini. Kept here so the
     * exact keys the engine reads can be checked by the test harness.
     * safeResourceOverlay is the already-sanitised path, or null. */
    public void AppendEngineSettings(StringBuilder config, bool modMenuEnabled, bool worldKeysEnabled,
        string? safeResourceOverlay = null, string? safeHotpackageOverlay = null, bool infiniteWorld = false)
    {
        config.AppendLine();
        config.AppendLine("[video]");
        config.AppendLine("mode = auto");
        config.AppendLine("vsync = " + (VSync ? "1" : "0"));
        if (WindowWidth > 0 && WindowHeight > 0)
        {
            config.AppendLine("width = " + WindowWidth);
            config.AppendLine("height = " + WindowHeight);
        }
        config.AppendLine("maximize_after_boot = " + (MaximizeAfterBoot ? "1" : "0"));
        config.AppendLine("fps_limit = " + FpsLimit);
        config.AppendLine("fullscreen = " + (Fullscreen ? "1" : "0"));
        /* M0.8.45: the window opens maximized so the game starts at the
         * size it is played at (its picture size is fixed after boot). */
        config.AppendLine("maximized = " + (Maximized ? "1" : "0"));
        config.AppendLine();
        config.AppendLine("[game]");
        config.AppendLine("user_locale = " + Language);
        config.AppendLine("persist_saves = 1");
        config.AppendLine("network = none");
        config.AppendLine();
        config.AppendLine("[mods]");
        /* M0.8.64: the built-in Mod Menu is a mod enabled per profile from
         * the Mods tab; [mods] sandbox_toolkit is still accepted as an alias. */
        config.AppendLine("mod_menu = " + (modMenuEnabled ? "1" : "0"));
        /* M0.8.47: World Keys (Keysplosion 5.3.1), per profile. */
        config.AppendLine("keysplosion = " + (worldKeysEnabled ? "1" : "0"));
        if (safeResourceOverlay != null)
            config.AppendLine("resource_overlay = " + safeResourceOverlay);
        if (safeHotpackageOverlay != null)
            config.AppendLine("hotpackage_overlay = " + safeHotpackageOverlay);
        /* M0.8.95: "Los orígenes" brings the infinite world in its folder, seen or not. */
        config.AppendLine("infinite_world = " + (infiniteWorld ? "1" : "0"));
        config.AppendLine();
        config.AppendLine("[log]");
        config.AppendLine("verbose = " + (DetailedLog ? "1" : "0"));
        config.AppendLine("input = " + (DetailedLog ? "1" : "0"));
        /* M0.8.59: log.log always on. normal = game actions, input, saves, PC/FPS,
         * the game's own messages; detailed adds every Java/native call (heavy on
         * slow CPUs and HDDs, ~3 MB per minute). */
        config.AppendLine("event_log = 1");
        config.AppendLine("event_log_mode = " + (DetailedLog ? "detailed" : "normal"));
        config.AppendLine();
        config.AppendLine("[cpu]");
        config.AppendLine("accuracy = safe");
        config.AppendLine("fastmem = " + (FastMode ? "1" : "0"));
    }
}

public sealed class PlayerProfile
{
    public string Id { get; set; } = Guid.NewGuid().ToString("N");
    public string Name { get; set; } = "Jugador 1";
    public bool Archived { get; set; }
    public string PreferredBuildId { get; set; } = "";
    public string PreferredEngineRuntimeId { get; set; } = "";
    /* M0.8.65 / 0.3.6: exchange rates stored per profile. Null means this
     * profile still uses the legacy global Settings rates. */
    public ExchangeRates? Exchange { get; set; }
    /* Legacy switch kept for schema compatibility with older state.json files.
     * New builds migrate it into EnabledModIds ("mod-menu") on load. */
    public bool SandboxToolkitEnabled { get; set; }
    /* Mods activated for this profile. The Mod Menu uses BuiltInMods.ModMenuId;
     * unknown or stale IDs are harmless and never toggle an engine feature. */
    public HashSet<string> EnabledModIds { get; set; } = [];
    /* M0.8.47: World Keys (Keysplosion 5.3.1) -> [mods] keysplosion. On by
     * default (user request); off = original game. Switching it off never
     * closes worlds already opened: they live in the game's own save. */
    public bool WorldKeysEnabled { get; set; } = true;
    /* Mummy Memory on Ancient Egypt Day 7, 16 and 23 (13.5.2). Off by default:
     * it replaces those three levels while it is on. */
    public bool MummyMemoryEnabled { get; set; }
    /* The last world (13.5.2), once it has been made on this PC. Off until then. */
    public bool LastWorldEnabled { get; set; }
    /* The infinite world (13.5.2): made by itself the first time it is switched on. */
    public bool InfiniteWorldEnabled { get; set; }
    /* One click for the original game: nothing of ours is used while it is on, and what the
     * player had chosen comes back when it is off. Read the Uses... values, not the switches. */
    public bool PlayOriginal { get; set; }
    /* The two buttons of the start page that change coins and gems. */
    public bool ExchangeButtons { get; set; } = true;
    [System.Text.Json.Serialization.JsonIgnore] public bool UsesModMenu => !PlayOriginal && EnabledModIds?.Contains(BuiltInMods.ModMenuId) == true;
    [System.Text.Json.Serialization.JsonIgnore] public bool UsesWorldKeys => !PlayOriginal && WorldKeysEnabled;
    [System.Text.Json.Serialization.JsonIgnore] public bool UsesMummyMemory => !PlayOriginal && MummyMemoryEnabled;
    [System.Text.Json.Serialization.JsonIgnore] public bool UsesLastWorld => !PlayOriginal && LastWorldEnabled;
    [System.Text.Json.Serialization.JsonIgnore] public bool UsesInfiniteWorld => !PlayOriginal && InfiniteWorldEnabled;
    [System.Text.Json.Serialization.JsonIgnore] public bool UsesExchange => !PlayOriginal && ExchangeButtons;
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
