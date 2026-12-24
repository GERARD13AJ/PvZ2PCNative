using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using Pvz2Pc.Launcher;

/* Checks for the performance-preset logic only: it decides which value reaches
 * config.ini, so a wrong label means a setting the player cannot undo. No game
 * files are read and no window opens. */
static void Check(string name, bool ok, string detail)
{
    Console.WriteLine((ok ? "PASS " : "FAIL ") + name + " -- " + detail);
    if (!ok) Environment.ExitCode = 1;
}

/* Dev helper for the updater-script integration test: prints the exact script the
 * launcher writes, for the given package root, installer path and process id. */
if (args.Length >= 4 && args[0] == "--dump-installer-script")
{
    Console.Write(GitHubUpdater.BuildInstallerUpdateScript(args[1], args[2], int.Parse(args[3])));
    return;
}

/* Read-only: what the launcher checks when JUGAR is pressed, for every game of a state.json. */
if (args.Length >= 2 && args[0] == "--check-builds")
{
    var saved = System.Text.Json.JsonSerializer.Deserialize<LauncherState>(File.ReadAllText(args[1]))!;
    foreach (GameBuild b in saved.Builds)
    {
        try { PackageProbe.ValidateBuildAsync(b).GetAwaiter().GetResult(); Check("playable " + b.DisplayName, PackageProbe.IsUnchanged(b), b.Id[..5]); }
        catch (Exception ex) { Check("playable " + b.DisplayName, false, ex.Message); }
    }
    foreach (PlayerProfile p in saved.Profiles)
    {
        EngineRuntime? e = saved.EngineRuntimes.FirstOrDefault(x => x.Id == p.PreferredEngineRuntimeId);
        Check("engine of " + p.Name, e != null && File.Exists(e.ExecutablePath) && e.SupportedBuildIds.Contains(p.PreferredBuildId ?? ""), e?.Version ?? "none");
    }
    return;
}

/* 1. FASE 3: the graphics profile and the FPS limit are independent. Applying
 * a profile never changes FpsLimit and every preset round-trips by graphics. */
foreach (string p in GameSettings.AllowedProfiles)
{
    var probe = new GameSettings { FpsLimit = 144 };
    probe.ApplyPerformanceProfile(p);
    probe.Normalize();
    Check("profile " + p + " keeps 144 FPS and its label",
          probe.FpsLimit == 144 && probe.MatchingProfile() == p,
          "fps=" + probe.FpsLimit + " matching=" + probe.MatchingProfile());
}

/* 2. The exact combinations requested by the user. */
foreach (var (profile, fps) in new[] { ("Ultra", 60), ("Ultra", 120), ("Ultra", 144),
    ("Alto", 144), ("Medio", 120), ("Bajo", 60), ("Muy bajo", 144) })
{
    var combo = new GameSettings();
    combo.ApplyPerformanceProfile(profile);
    combo.FpsLimit = fps;
    combo.Normalize();
    combo.PerformanceProfile = combo.MatchingProfile();
    combo.Normalize();
    Check(profile + " + " + fps + " FPS stays " + profile,
          combo.PerformanceProfile == profile && combo.MatchingProfile() == profile && combo.FpsLimit == fps,
          "profile=" + combo.PerformanceProfile + " fps=" + combo.FpsLimit);
}

/* 3. Changing FPS after choosing a profile never gives Personalizado. */
var liveFps = new GameSettings();
liveFps.ApplyPerformanceProfile("Ultra");
foreach (int fps in new[] { 30, 60, 120, 144 })
{
    liveFps.FpsLimit = fps;
    liveFps.Normalize();
    liveFps.PerformanceProfile = liveFps.MatchingProfile();
    Check("changing to " + fps + " FPS keeps the Ultra profile",
          liveFps.PerformanceProfile == "Ultra" && liveFps.FpsLimit == fps,
          "profile=" + liveFps.PerformanceProfile + " fps=" + liveFps.FpsLimit);
}

/* 4. Only graphics values pick the profile name: a custom graphics state is
 * Personalizado, survives Normalize, and choosing a preset changes only graphics. */
var custom = new GameSettings { FpsLimit = 144 };
custom.ApplyPerformanceProfile("Ultra");
custom.Maximized = false;
custom.Normalize();
Check("changing a graphics value gives Personalizado without touching FPS",
      custom.MatchingProfile() == GameSettings.CustomProfile && custom.FpsLimit == 144,
      "matching=" + custom.MatchingProfile() + " fps=" + custom.FpsLimit);
custom.PerformanceProfile = custom.MatchingProfile();
custom.Normalize();
Check("Personalizado survives Normalize",
      custom.PerformanceProfile == GameSettings.CustomProfile, "PerformanceProfile=" + custom.PerformanceProfile);
custom.ApplyPerformanceProfile("Alto");
Check("choosing Alto restores its graphics and keeps 144 FPS",
      custom.MatchingProfile() == "Alto" && custom.WindowWidth == 1920 && custom.WindowHeight == 1080 &&
      custom.FpsLimit == 144,
      "matching=" + custom.MatchingProfile() + " fps=" + custom.FpsLimit + " size=" + custom.WindowWidth + "x" + custom.WindowHeight);

/* 5. The five profiles have distinct graphics values (no duplicate choice). */
var signatures = new HashSet<string>();
foreach (string p in GameSettings.AllowedProfiles)
{
    var probe = new GameSettings();
    probe.ApplyPerformanceProfile(p);
    signatures.Add($"{probe.VSync}|{probe.Maximized}|{probe.Fullscreen}|{probe.MaximizeAfterBoot}|{probe.WindowWidth}x{probe.WindowHeight}");
}
Check("the five profiles have distinct graphics values",
      signatures.Count == GameSettings.AllowedProfiles.Length, "distinct=" + signatures.Count);

/* Runtime diagnostic separation: a guest HTTP 408 is not a fatal crash. */
var diagnostics = new RuntimeDiagnostics();
diagnostics.Record("pvz2: [guest D] PCSP: ERROR: MarketingComponent::LoadAd(): Received HTTP 408 response from server.");
Check("HTTP 408 remains non-fatal",
      diagnostics.FatalException == null &&
      diagnostics.LastNonFatalDiagnostic != null &&
      diagnostics.LastDiagnosticUtc.HasValue,
      "fatal=" + (diagnostics.FatalException ?? "null"));

/* Crash lines expose code, address and thread independently. */
diagnostics.Record("pvz2: [CRASH] host exception 0xc0000005 at 00007ffabcde1234 on thread 5124");
Check("fatal exception fields are separated",
      diagnostics.FatalExceptionCode == "0xc0000005" &&
      diagnostics.FatalExceptionAddress == "00007ffabcde1234" &&
      diagnostics.FatalExceptionThread == "5124",
      "code=" + diagnostics.FatalExceptionCode + " address=" + diagnostics.FatalExceptionAddress +
      " thread=" + diagnostics.FatalExceptionThread);

/* 6. An unsupported fps falls back to 60; 144 is an accepted engine limit. */
var bad = new GameSettings { FpsLimit = 999 };
bad.Normalize();
Check("invalid fps falls back to 60", bad.FpsLimit == 60, "fps=" + bad.FpsLimit);
Check("offered FPS limits are 30, 60, 120 and 144",
      GameSettings.AllowedFps.SequenceEqual(new[] { 30, 60, 120, 144 }),
      string.Join(",", GameSettings.AllowedFps));

/* 7. Half a window size is rejected as a pair. */
var half = new GameSettings { WindowWidth = 1280, WindowHeight = 0 };
half.Normalize();
Check("half a window size is dropped", half.WindowWidth == 0 && half.WindowHeight == 0,
      half.WindowWidth + "x" + half.WindowHeight);

/* 8. Legacy state.json shapes load without losing graphics values or FPS. */
var legacyAlto = new GameSettings
{
    FpsLimit = 120, VSync = true, Maximized = true, Fullscreen = false,
    WindowWidth = 0, WindowHeight = 0, MaximizeAfterBoot = false, PerformanceProfile = "Alto"
};
legacyAlto.Normalize();
legacyAlto.PerformanceProfile = legacyAlto.MatchingProfile();
Check("legacy Alto (full resolution, 120 FPS) loads as Ultra with 120 FPS kept",
      legacyAlto.PerformanceProfile == "Ultra" && legacyAlto.FpsLimit == 120 &&
      legacyAlto.VSync && legacyAlto.Maximized && legacyAlto.WindowWidth == 0,
      "profile=" + legacyAlto.PerformanceProfile + " fps=" + legacyAlto.FpsLimit);

var legacyUltra = new GameSettings
{
    FpsLimit = 120, VSync = true, Maximized = true, Fullscreen = false,
    WindowWidth = 0, WindowHeight = 0, MaximizeAfterBoot = false, PerformanceProfile = "Ultra"
};
legacyUltra.Normalize();
legacyUltra.PerformanceProfile = legacyUltra.MatchingProfile();
Check("legacy Ultra (120 FPS) stays Ultra with 120 FPS",
      legacyUltra.PerformanceProfile == "Ultra" && legacyUltra.FpsLimit == 120,
      "profile=" + legacyUltra.PerformanceProfile + " fps=" + legacyUltra.FpsLimit);

var legacyBajo = new GameSettings
{
    FpsLimit = 30, VSync = true, Maximized = false, Fullscreen = false,
    WindowWidth = 1280, WindowHeight = 720, MaximizeAfterBoot = true, PerformanceProfile = "Bajo"
};
legacyBajo.Normalize();
legacyBajo.PerformanceProfile = legacyBajo.MatchingProfile();
Check("legacy Bajo (1280x720, 30 FPS) keeps its graphics as Medio and its 30 FPS",
      legacyBajo.PerformanceProfile == "Medio" && legacyBajo.FpsLimit == 30 &&
      legacyBajo.WindowWidth == 1280 && legacyBajo.WindowHeight == 720 && legacyBajo.VSync,
      "profile=" + legacyBajo.PerformanceProfile + " fps=" + legacyBajo.FpsLimit +
      " size=" + legacyBajo.WindowWidth + "x" + legacyBajo.WindowHeight);

var legacyMuyBajo = new GameSettings
{
    FpsLimit = 30, VSync = false, Maximized = false, Fullscreen = false,
    WindowWidth = 1024, WindowHeight = 576, MaximizeAfterBoot = true, PerformanceProfile = "Muy bajo"
};
legacyMuyBajo.Normalize();
legacyMuyBajo.PerformanceProfile = legacyMuyBajo.MatchingProfile();
Check("legacy Muy bajo still matches Muy bajo (1024x576, no VSync, 30 FPS)",
      legacyMuyBajo.PerformanceProfile == "Muy bajo" && legacyMuyBajo.FpsLimit == 30 && !legacyMuyBajo.VSync,
      "profile=" + legacyMuyBajo.PerformanceProfile + " fps=" + legacyMuyBajo.FpsLimit);

/* 9. Settings JSON round-trip keeps both the profile and the FPS limit. */
var savedSettings = new GameSettings();
savedSettings.ApplyPerformanceProfile("Ultra");
savedSettings.FpsLimit = 144;
savedSettings.Normalize();
string savedJson = System.Text.Json.JsonSerializer.Serialize(savedSettings);
var reloadedSettings = System.Text.Json.JsonSerializer.Deserialize<GameSettings>(savedJson)!;
reloadedSettings.Normalize();
Check("settings JSON round-trip keeps Ultra + 144 FPS",
      reloadedSettings.PerformanceProfile == "Ultra" && reloadedSettings.MatchingProfile() == "Ultra" &&
      reloadedSettings.FpsLimit == 144,
      "profile=" + reloadedSettings.PerformanceProfile + " fps=" + reloadedSettings.FpsLimit);

/* 10. The generated config.ini carries the exact values to the engine. */
var cfgUltra = new GameSettings();
cfgUltra.ApplyPerformanceProfile("Ultra");
cfgUltra.FpsLimit = 144;
var cfgUltraText = new StringBuilder();
cfgUltra.AppendEngineSettings(cfgUltraText, true, true);
string ultraConfig = cfgUltraText.ToString();
Check("config.ini sends fps_limit=144 with Ultra graphics",
      ultraConfig.Contains("fps_limit = 144") && ultraConfig.Contains("vsync = 1") &&
      ultraConfig.Contains("maximized = 1") && ultraConfig.Contains("maximize_after_boot = 0") &&
      ultraConfig.Contains("fullscreen = 0") && !ultraConfig.Contains("width =") &&
      !ultraConfig.Contains("height =") && ultraConfig.Contains("mod_menu = 1") &&
      ultraConfig.Contains("keysplosion = 1"), "ultra config");

var cfgAlto = new GameSettings();
cfgAlto.ApplyPerformanceProfile("Alto");
cfgAlto.FpsLimit = 144;
cfgAlto.DetailedLog = true;
cfgAlto.FastMode = false;
var cfgAltoText = new StringBuilder();
cfgAlto.AppendEngineSettings(cfgAltoText, false, false, "/overlays/x");
string altoConfig = cfgAltoText.ToString();
Check("config.ini sends Alto 1920x1080 with independent 144 FPS",
      altoConfig.Contains("width = 1920") && altoConfig.Contains("height = 1080") &&
      altoConfig.Contains("maximize_after_boot = 1") && altoConfig.Contains("maximized = 0") &&
      altoConfig.Contains("fps_limit = 144") && altoConfig.Contains("vsync = 1") &&
      altoConfig.Contains("resource_overlay = /overlays/x") &&
      altoConfig.Contains("event_log_mode = detailed") && altoConfig.Contains("fastmem = 0"),
      "alto config");

/* 9. M0.8.48: the two local exchanges with the game's own currencies. */
string exchangeDir = Path.Combine(Path.GetTempPath(), "pvz2pc-exchange-test-" + Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(exchangeDir);
try
{
    string pp = Path.Combine(exchangeDir, "pp.dat");
    File.WriteAllBytes(pp, MakePpDat(13710, 0));
    var buy = SaveExchange.Exchange(pp, 1000, 10);
    Check("exchange coins -> gems", buy.Coins == 12710 && buy.Gems == 10,
          "coins=" + buy.Coins + " gems=" + buy.Gems);
    Check("exchange backup created",
          Directory.GetFiles(exchangeDir, "pp.dat.bak-exchange-*").Length == 1,
          "backups=" + Directory.GetFiles(exchangeDir, "pp.dat.bak-exchange-*").Length);
    var sell = SaveExchange.ExchangeGemsForCoins(pp, 10, 800);
    Check("exchange gems -> coins", sell.Coins == 13510 && sell.Gems == 0,
          "coins=" + sell.Coins + " gems=" + sell.Gems);
    Check("both backups kept with different names",
          Directory.GetFiles(exchangeDir, "pp.dat.bak-exchange-*").Length == 2,
          "backups=" + Directory.GetFiles(exchangeDir, "pp.dat.bak-exchange-*").Length);
    var again = SaveExchange.Exchange(pp, 1000, 10);
    Check("exchange balances persist in pp.dat", again.Coins == 12510 && again.Gems == 10,
          "coins=" + again.Coins + " gems=" + again.Gems);

    string poor = Path.Combine(exchangeDir, "poor.dat");
    File.WriteAllBytes(poor, MakePpDat(500, 5));
    byte[] poorBefore = File.ReadAllBytes(poor);
    bool noCoins = false;
    try { SaveExchange.Exchange(poor, 1000, 10); }
    catch (InvalidOperationException) { noCoins = true; }
    Check("not enough coins rejected without changes",
          noCoins && File.ReadAllBytes(poor).SequenceEqual(poorBefore), "threw=" + noCoins);
    bool noGems = false;
    try { SaveExchange.ExchangeGemsForCoins(poor, 10, 800); }
    catch (InvalidOperationException) { noGems = true; }
    Check("not enough gems rejected without changes",
          noGems && File.ReadAllBytes(poor).SequenceEqual(poorBefore), "threw=" + noGems);

    string round = Path.Combine(exchangeDir, "round.dat");
    File.WriteAllBytes(round, MakePpDat(1000, 0));
    var roundBuy = SaveExchange.Exchange(round, 1000, 10);
    var roundSell = SaveExchange.ExchangeGemsForCoins(round, 10, 800);
    Check("round trip loses value (no infinite multiplication)",
          roundBuy.Gems == 10 && roundSell.Coins == 800 && roundSell.Gems == 0 && roundSell.Coins < 1000,
          "final coins=" + roundSell.Coins + " gems=" + roundSell.Gems);

    /* M0.8.61: the player can set any positive rate, including values where
     * buying and selling back gives more coins. */
    string free = Path.Combine(exchangeDir, "free.dat");
    File.WriteAllBytes(free, MakePpDat(1000, 0));
    var freeBuy = SaveExchange.Exchange(free, 500, 100);
    var freeSell = SaveExchange.ExchangeGemsForCoins(free, 10, 900);
    Check("exchange accepts arbitrary positive rates",
          freeBuy.Coins == 500 && freeBuy.Gems == 100 && freeSell.Coins == 1400 && freeSell.Gems == 90,
          "coins=" + freeSell.Coins + " gems=" + freeSell.Gems);

    /* The game writes large balances as RTON int32 (tag 0x20). The exchange
     * must read that tag and must never wrap a balance above int32 max. */
    string int32Pp = Path.Combine(exchangeDir, "int32.dat");
    File.WriteAllBytes(int32Pp, MakePpDatInt32(1_345_477_139, 99_999_999));
    var int32Buy = SaveExchange.Exchange(int32Pp, 1000, 10);
    Check("exchange reads int32 balances written by the game",
          int32Buy.Coins == 1_345_476_139 && int32Buy.Gems == 100_000_009,
          "coins=" + int32Buy.Coins + " gems=" + int32Buy.Gems);

    string overflowPp = Path.Combine(exchangeDir, "overflow.dat");
    File.WriteAllBytes(overflowPp, MakePpDatInt32(1000, 2_147_483_640));
    byte[] overflowBefore = File.ReadAllBytes(overflowPp);
    bool overflowRejected = false;
    try { SaveExchange.Exchange(overflowPp, 1000, 10); }
    catch (InvalidOperationException) { overflowRejected = true; }
    Check("exchange rejects a result above int32 max without changes",
          overflowRejected && File.ReadAllBytes(overflowPp).SequenceEqual(overflowBefore),
          "threw=" + overflowRejected);

    string negativePp = Path.Combine(exchangeDir, "negative.dat");
    File.WriteAllBytes(negativePp, MakePpDatInt32(1_345_477_139, -1_539_387_569));
    byte[] negativeBefore = File.ReadAllBytes(negativePp);
    bool negativeRejected = false;
    try { SaveExchange.Exchange(negativePp, 1000, 10); }
    catch (InvalidOperationException) { negativeRejected = true; }
    Check("exchange rejects a negative balance without changes",
          negativeRejected && File.ReadAllBytes(negativePp).SequenceEqual(negativeBefore),
          "threw=" + negativeRejected);
}
finally
{
    Directory.Delete(exchangeDir, true);
}

/* 10. M0.8.48: exchange rates are configurable and validated. */
var defaults = new GameSettings();
Check("default exchange rates 1000->10 / 10->800",
      defaults.ExchangeCoinCost == 1000 && defaults.ExchangeGemGain == 10 &&
      defaults.ExchangeGemCost == 10 && defaults.ExchangeCoinGain == 800, "rates");
var profitable = new GameSettings { ExchangeCoinCost = 10, ExchangeGemGain = 10, ExchangeGemCost = 1, ExchangeCoinGain = 100 };
profitable.Normalize();
Check("M0.8.61 profitable round trip is kept",
      profitable.ExchangeCoinCost == 10 && profitable.ExchangeGemGain == 10 &&
      profitable.ExchangeGemCost == 1 && profitable.ExchangeCoinGain == 100, "rates kept");
var bigRate = new GameSettings { ExchangeCoinCost = 9_000_000_000, ExchangeGemGain = 123_456_789, ExchangeGemCost = 7, ExchangeCoinGain = 500_000_000 };
bigRate.Normalize();
Check("M0.8.61 large positive rates are clamped to int32 max",
      bigRate.ExchangeCoinCost == SaveExchange.MaxBalance && bigRate.ExchangeGemGain == 123_456_789 &&
      bigRate.ExchangeGemCost == 7 && bigRate.ExchangeCoinGain == 500_000_000, "rates kept");
var zeroRate = new GameSettings { ExchangeCoinCost = 500, ExchangeGemCost = 0 };
zeroRate.Normalize();
Check("M0.8.61 zero rate resets only that field",
      zeroRate.ExchangeCoinCost == 500 && zeroRate.ExchangeGemCost == 10, "coinCost=" + zeroRate.ExchangeCoinCost + " gemCost=" + zeroRate.ExchangeGemCost);
var customRates = new GameSettings { ExchangeCoinCost = 500, ExchangeGemGain = 5, ExchangeGemCost = 5, ExchangeCoinGain = 400 };
customRates.Normalize();
Check("valid custom exchange rates are kept",
      customRates.ExchangeCoinCost == 500 && customRates.ExchangeGemCost == 5 && customRates.ExchangeCoinGain == 400,
      "rates kept");

/* 11. M0.8.48c: honest multi-version catalogue for the four historical targets. */
var catalog = VersionCatalog.Versions;
Check("catalog keeps 13.5.2 first", catalog.Count > 0 && catalog[0].Version == "13.5.2", "first=" + (catalog.Count > 0 ? catalog[0].Version : "none"));
/* M0.8.52: 8.8.1 is engine-supported and content-pinned; the other three stay import-only. */
{
    var v881 = catalog.Where(v => v.Version == "8.8.1").ToList();
    Check("catalog lists 8.8.1 once, versionCode 563, priority", v881.Count == 1 && v881[0].PriorityVersion && v881[0].VersionCode == 563,
          "hits=" + v881.Count);
    if (v881.Count == 1)
    {
        var v = v881[0];
        Check("8.8.1 direct download is pinned by size + libPVZ2.so/OBB SHA-256",
              v.SupportsDirectDownload && v.PinsContent && v.ExpectedArchiveBytes == 698643944 &&
              v.ExpectedSoSha256.Length == 64 && v.ExpectedObbSha256.Length == 64 &&
              v.DirectDownloadUrl == "https://d.apkpure.net/b/XAPK/com.ea.game.pvz2_row?versionCode=563",
              v.DirectDownloadUrl);
    }
}
foreach (string target in new[] { "5.2.1", "5.3.1", "7.1.1" })
{
    var hits = catalog.Where(v => v.Version == target).ToList();
    Check("catalog lists " + target + " once as a priority historical target",
          hits.Count == 1 && hits[0].PriorityVersion && hits[0].VersionCode == 0, "hits=" + hits.Count);
    if (hits.Count == 1)
    {
        var v = hits[0];
        Check(target + " is not offered as compatible or directly downloadable",
              !v.SupportsDirectDownload && v.Compatibility.StartsWith("Sin motor adaptado") &&
              !v.Compatibility.Contains("Motor experimental disponible"),
              "compat=" + v.Compatibility);
        Check(target + " source is an archive page (HTTPS, not an invented direct link)",
              Uri.TryCreate(v.SourceUrl, UriKind.Absolute, out var uri) && uri.Scheme == "https" &&
              string.IsNullOrEmpty(v.DirectDownloadUrl), "source=" + v.SourceUrl);
    }
}
var wk521 = catalog.FirstOrDefault(v => v.Version == "5.2.1");
var wk531 = catalog.FirstOrDefault(v => v.Version == "5.3.1");
var wk711 = catalog.FirstOrDefault(v => v.Version == "7.1.1");
var wk881 = catalog.FirstOrDefault(v => v.Version == "8.8.1");
Check("5.2.1 is stage A classic keys (not Keysplosion)",
      wk521 != null && wk521.WorldKeysStage.Contains("Etapa A") && wk521.WorldKeysStage.Contains("clásicas") && !wk521.WorldKeysStage.Contains("Keysplosion"),
      wk521?.WorldKeysStage ?? "missing");
Check("5.3.1 is stage B Keysplosion with Day 8 milestone",
      wk531 != null && wk531.WorldKeysStage.Contains("Etapa B") && wk531.WorldKeysStage.Contains("Día 8"),
      wk531?.WorldKeysStage ?? "missing");
Check("7.1.1 and 8.8.1 are stage C with Day 6 milestone",
      wk711 != null && wk881 != null && wk711.WorldKeysStage.Contains("Etapa C") && wk711.WorldKeysStage.Contains("Día 6") &&
      wk881.WorldKeysStage.Contains("Etapa C") && wk881.WorldKeysStage.Contains("Día 6"),
      (wk711?.WorldKeysStage ?? "missing") + " | " + (wk881?.WorldKeysStage ?? "missing"));
Check("catalog versions are unique and sources are absolute https",
      catalog.Select(v => v.Version).Distinct().Count() == catalog.Count &&
      catalog.All(v => Uri.TryCreate(v.SourceUrl, UriKind.Absolute, out var u) && u.Scheme == "https"),
      "count=" + catalog.Count);

/* The play recorder snapshots saves and archives every uniquely named log part. */
{
    string root = Path.Combine(Path.GetTempPath(), "pvz2-recorder-" + Guid.NewGuid().ToString("N"));
    string userdata = Path.Combine(root, "userdata"), session = Path.Combine(root, "session"), runtimeDir = Path.Combine(root, "runtime");
    Directory.CreateDirectory(userdata); Directory.CreateDirectory(session); Directory.CreateDirectory(runtimeDir);
    File.WriteAllText(Path.Combine(userdata, "pp.dat"), "v1");
    DateTime start = DateTime.UtcNow.AddSeconds(-1);
    using (var rec = new PlaySessionRecorder(userdata, session))
    {
        rec.Start();
        System.Threading.Thread.Sleep(300);
        File.WriteAllText(Path.Combine(userdata, "pp.dat"), "v2-longer");
        System.Threading.Thread.Sleep(1200);
    }
    File.WriteAllText(Path.Combine(runtimeDir, "log.log"), "event");
    File.WriteAllText(Path.Combine(runtimeDir, "log_abcdef01.log"), "session event");
    File.WriteAllText(Path.Combine(runtimeDir, "log_abcdef01.part-001.log"), "rotated event");
    File.WriteAllText(Path.Combine(runtimeDir, "log_abcdef01.jsonl"), "{\"event\":\"structured\"}");
    File.WriteAllText(Path.Combine(runtimeDir, "log_abcdef01.part-001.jsonl"), "{\"event\":\"structured part\"}");
    File.WriteAllText(Path.Combine(runtimeDir, "crash_abcdef01_20261219_214900_5124.dmp"), "dump");
    string? archived = PlaySessionRecorder.ArchiveEventLog(runtimeDir, session, start);
    string[] copies = Directory.GetFiles(Path.Combine(session, "guardados"), "*_pp.dat");
    bool hasStart = copies.Any(c => File.ReadAllText(c) == "v1");
    bool hasChange = copies.Any(c => File.ReadAllText(c) == "v2-longer");
    Check("recorder snapshots the start and each rewrite of pp.dat", hasStart && hasChange, "copies=" + copies.Length);
    Check("recorder archives legacy log.log", archived != null && File.Exists(Path.Combine(session, "log.log")), archived ?? "null");
    Check("recorder archives session parts and matching crash dump",
          File.Exists(Path.Combine(session, "log_abcdef01.log")) &&
          File.Exists(Path.Combine(session, "log_abcdef01.part-001.log")) &&
          File.Exists(Path.Combine(session, "crash_abcdef01_20261219_214900_5124.dmp")),
          "all parts and the session-matched dump are present");
    Check("recorder archives the structured JSONL parts and still reports the text log",
          File.Exists(Path.Combine(session, "log_abcdef01.jsonl")) &&
          File.Exists(Path.Combine(session, "log_abcdef01.part-001.jsonl")) &&
          archived != null && archived.EndsWith(".log", StringComparison.OrdinalIgnoreCase),
          archived ?? "null");
    {
        var viewerStore = new LauncherStore(Path.Combine(root, "Datos"));
        var viewerProfile = new PlayerProfile { Id = "p1" };
        var viewerBuild = new GameBuild { Id = "b1" };
        string run = Path.Combine(viewerStore.SessionsDirectory, "p1", "b1", "runs", "r1");
        Directory.CreateDirectory(run);
        File.WriteAllText(Path.Combine(run, "runtime.log"), "console");
        string? onlyConsole = viewerStore.GetMostRecentSessionLog(viewerProfile, viewerBuild);
        File.WriteAllText(Path.Combine(run, "log_abcdef01.log"), "text");
        string? textLog = viewerStore.GetMostRecentSessionLog(viewerProfile, viewerBuild);
        File.WriteAllText(Path.Combine(run, "log_abcdef01.jsonl"), "{}");
        File.WriteAllText(Path.Combine(run, "log_abcdef01.part-001.jsonl"), "{}");
        string? structured = viewerStore.GetMostRecentSessionLog(viewerProfile, viewerBuild);
        Check("viewer opens the event log of the last game, not the console output",
              Path.GetFileName(onlyConsole) == "runtime.log" &&
              Path.GetFileName(textLog) == "log_abcdef01.log" &&
              Path.GetFileName(structured) == "log_abcdef01.jsonl",
              onlyConsole + " | " + textLog + " | " + structured);
    }
    File.WriteAllText(Path.Combine(runtimeDir, "log_abcdef01.log"), "changed source");
    PlaySessionRecorder.ArchiveEventLog(runtimeDir, session, start);
    Check("recorder never overwrites an earlier archived part",
          File.ReadAllText(Path.Combine(session, "log_abcdef01.log")) == "session event",
          "the original archived content remains unchanged");
    File.WriteAllText(Path.Combine(session, "log.log"),
        "# identity: x\n" +
        "2026-12-18T08:47:26.752431400Z +184.714320000s f=9140 t=1 GAME object_sound : seq=1 name=\"Play_Plant\" object=Plant\n" +
        "2026-12-18T08:47:26.752431400Z +184.714320000s f=9140 t=1 JAVA call : seq=2 noise\n" +
        "2026-12-18T08:47:26.752431400Z +184.714320000s f=9140 t=1 INPUT deliver : seq=3 x=1 y=2\n");
    string? diary = PlaySessionRecorder.WriteGameDiary(session);
    string diaryText = diary != null ? File.ReadAllText(diary) : "";
    Check("game diary keeps GAME and INPUT and drops engine noise",
          diaryText.Contains("Play_Plant") && diaryText.Contains("INPUT deliver") && !diaryText.Contains("noise") &&
          !diaryText.Contains("structured"),
          diary ?? "null");
    try { Directory.Delete(root, true); } catch (IOException) { }
}

/* 12. M0.8.64: Mods tab reads manifests with images and the built-in Mod Menu. */
{
    string root = Path.Combine(Path.GetTempPath(), "pvz2pc-mods-test-" + Guid.NewGuid().ToString("N"));
    string mods = Path.Combine(root, "Mods");
    Directory.CreateDirectory(mods);
    try
    {
        byte[] fakePng = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00 };
        string menuDir = Path.Combine(mods, "mod-menu");
        Directory.CreateDirectory(menuDir);
        File.WriteAllText(Path.Combine(menuDir, "mod.json"),
            "{\"manifest_version\":1,\"id\":\"mod-menu\",\"name\":\"Mod Menu\",\"version\":\"1.0.0\"," +
            "\"description\":\"Mod integrado\",\"builtin\":\"mod_menu\",\"image\":\"icon.png\",\"files\":[]}");
        File.WriteAllBytes(Path.Combine(menuDir, "icon.png"), fakePng);

        string extDir = Path.Combine(mods, "cool-mod");
        Directory.CreateDirectory(Path.Combine(extDir, "files"));
        File.WriteAllText(Path.Combine(extDir, "files", "data.txt"), "x");
        File.WriteAllBytes(Path.Combine(extDir, "icon.png"), fakePng);
        File.WriteAllText(Path.Combine(extDir, "mod.json"),
            "{\"manifest_version\":1,\"id\":\"cool-mod\",\"name\":\"Cool\",\"version\":\"1.0\"," +
            "\"files\":[{\"source\":\"files/data.txt\",\"target\":\"resources/cool.rton\"}]}");

        string badDir = Path.Combine(mods, "bad-mod");
        Directory.CreateDirectory(badDir);
        File.WriteAllBytes(Path.Combine(root, "outside.png"), fakePng);
        File.WriteAllText(Path.Combine(badDir, "mod.json"),
            "{\"manifest_version\":1,\"id\":\"bad-mod\",\"name\":\"Bad\",\"version\":\"1.0\"," +
            "\"image\":\"../outside.png\",\"files\":[{\"source\":\"x\",\"target\":\"y\"}]}");

        string badBuiltin = Path.Combine(mods, "other-mod");
        Directory.CreateDirectory(badBuiltin);
        File.WriteAllText(Path.Combine(badBuiltin, "mod.json"),
            "{\"manifest_version\":1,\"id\":\"other-mod\",\"name\":\"Other\",\"version\":\"1.0\",\"builtin\":\"mod_menu\",\"files\":[]}");

        ModInventorySnapshot inventory = ModManifestInventory.Scan(mods);
        var menu = inventory.Mods.FirstOrDefault(m => m.Id == "mod-menu");
        var cool = inventory.Mods.FirstOrDefault(m => m.Id == "cool-mod");
        Check("Mod Menu is a valid built-in card with image",
              menu != null && menu.Builtin == "mod_menu" && menu.HasImagePath && menu.ImagePath.EndsWith("icon.png") && menu.FileCount == 0,
              menu == null ? "missing" : menu.ImagePath);
        Check("external mod falls back to icon.png",
              cool != null && cool.ImagePath.EndsWith("icon.png") && cool.FileCount == 1,
              cool == null ? "missing" : cool.ImagePath);
        Check("image traversal and wrong builtin id are rejected",
              inventory.InvalidManifests == 2 && inventory.MissingManifests == 0 && inventory.Issues.Count == 2,
              "invalid=" + inventory.InvalidManifests + " issues=" + string.Join(" | ", inventory.Issues));
    }
    finally
    {
        try { Directory.Delete(root, true); } catch (IOException) { }
    }
}

/* 13. Phase 2 (0.3.6): strict rate validation, per-profile rates and cycles. */
{
    bool parsedOne = ExchangeRates.TryParseAmount("1", out long oneValue);
    bool parsedMax = ExchangeRates.TryParseAmount(" 2147483647 ", out long maxValue);
    Check("strict rate parser accepts 1 and int32 max",
          parsedOne && oneValue == 1 && parsedMax && maxValue == SaveExchange.MaxBalance,
          "one=" + oneValue + " max=" + maxValue);
    foreach (string badText in new[] { "", "   ", "0", "-1", "+5", "1.5", "1,5", "abc", "2147483648", "99999999999999999999", "1e3" })
        Check("strict rate parser rejects '" + badText + "'", !ExchangeRates.TryParseAmount(badText, out _), "rejected");

    var p1 = new PlayerProfile { Name = "A" };
    var p2 = new PlayerProfile { Name = "B" };
    Check("profiles start without their own rates (legacy fallback)", p1.Exchange == null && p2.Exchange == null, "null");
    p1.Exchange = new ExchangeRates { CoinCost = 100, GemGain = 2, GemCost = 3, CoinGain = 400 };
    p2.Exchange = new ExchangeRates { CoinCost = 5, GemGain = 1, GemCost = 1, CoinGain = 5 };
    Check("per-profile rates stay separate", p1.Exchange.CoinCost == 100 && p2.Exchange.CoinCost == 5, "A=" + p1.Exchange.CoinCost + " B=" + p2.Exchange.CoinCost);
    ExchangeRates clone = p1.Exchange.Clone();
    clone.CoinCost = 999;
    Check("cloned rates do not mutate the stored profile rates", p1.Exchange.CoinCost == 100, "A=" + p1.Exchange.CoinCost);
    var normalizedRates = new ExchangeRates { CoinCost = 0, GemGain = -5, GemCost = 9_000_000_000, CoinGain = 42 };
    normalizedRates.Normalize();
    Check("per-profile rates normalize zero/negative/huge",
          normalizedRates.CoinCost == 1000 && normalizedRates.GemGain == 10 &&
          normalizedRates.GemCost == SaveExchange.MaxBalance && normalizedRates.CoinGain == 42,
          "rates=" + normalizedRates.CoinCost + "/" + normalizedRates.GemGain + "/" + normalizedRates.GemCost + "/" + normalizedRates.CoinGain);

    ExchangeCycleInfo loseCycle = new ExchangeRates().AnalyzeCycle();
    Check("default rates are a losing cycle (1000 -> 10 -> 800)",
          !loseCycle.IsProfitable && loseCycle.Factor == 0.8m, "factor=" + loseCycle.Factor);
    ExchangeCycleInfo neutralCycle = new ExchangeRates { CoinCost = 10, GemGain = 10, GemCost = 10, CoinGain = 10 }.AnalyzeCycle();
    Check("10/10 both ways is a neutral cycle",
          !neutralCycle.IsProfitable && neutralCycle.Factor == 1m && neutralCycle.Summary.Contains("neutro"), neutralCycle.Summary);
    ExchangeCycleInfo liveCycle = new ExchangeRates { CoinCost = 1, GemGain = 9999, GemCost = 1, CoinGain = 9999 }.AnalyzeCycle();
    Check("live profitable rates are detected with their consequence",
          liveCycle.IsProfitable && liveCycle.Factor == 99_980_001m &&
          liveCycle.Summary.Contains("RENTABLE") && liveCycle.Summary.Contains("2.147.483.647"), liveCycle.Summary);
    ExchangeCycleInfo hugeCycle = new ExchangeRates { CoinCost = SaveExchange.MaxBalance, GemGain = SaveExchange.MaxBalance, GemCost = 1, CoinGain = SaveExchange.MaxBalance }.AnalyzeCycle();
    Check("cycle analysis does not overflow with max rates", hugeCycle.IsProfitable, "factor=" + hugeCycle.Factor);
}

/* 14. Phase 2 (0.3.6): SaveExchange limits, tags and verification. */
{
    string dir = Path.Combine(Path.GetTempPath(), "pvz2pc-exchange2-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(dir);
    try
    {
        string pp = Path.Combine(dir, "pp.dat");
        File.WriteAllBytes(pp, MakePpDat(1000, 5));
        byte[] before = File.ReadAllBytes(pp);
        bool zeroSpend = false, zeroGain = false, negativeAmount = false, hugeAmount = false;
        try { SaveExchange.Exchange(pp, 0, 10); } catch (ArgumentOutOfRangeException) { zeroSpend = true; }
        try { SaveExchange.Exchange(pp, 10, 0); } catch (ArgumentOutOfRangeException) { zeroGain = true; }
        try { SaveExchange.Exchange(pp, -5, 10); } catch (ArgumentOutOfRangeException) { negativeAmount = true; }
        try { SaveExchange.Exchange(pp, SaveExchange.MaxBalance + 1, 10); } catch (ArgumentOutOfRangeException) { hugeAmount = true; }
        bool longMax = false;
        try { SaveExchange.ExchangeGemsForCoins(pp, 1, long.MaxValue); } catch (ArgumentOutOfRangeException) { longMax = true; }
        Check("zero, negative and huge exchange amounts are rejected",
              zeroSpend && zeroGain && negativeAmount && hugeAmount && longMax && File.ReadAllBytes(pp).SequenceEqual(before) &&
              Directory.GetFiles(dir, "*.bak-exchange-*").Length == 0,
              "zeroSpend=" + zeroSpend + " zeroGain=" + zeroGain + " neg=" + negativeAmount + " huge=" + hugeAmount + " longMax=" + longMax);

        ExchangeResult drained = SaveExchange.ExchangeWithDetails(pp, 1000, 10);
        Check("exchange can drain a balance to zero and reports old/new values",
              drained.OldCoins == 1000 && drained.OldGems == 5 && drained.Coins == 0 && drained.Gems == 15 &&
              File.Exists(drained.BackupPath) && File.ReadAllBytes(drained.BackupPath).SequenceEqual(before),
              "coins=" + drained.Coins + " gems=" + drained.Gems);
        bool emptyRejected = false;
        try { SaveExchange.Exchange(pp, 1, 1); } catch (InvalidOperationException) { emptyRejected = true; }
        Check("a zero balance cannot be spent", emptyRejected, "threw=" + emptyRejected);
        var back = SaveExchange.ExchangeGemsForCoins(pp, 15, 300);
        Check("selling all gems returns exactly 300 coins", back.Coins == 300 && back.Gems == 0, "coins=" + back.Coins + " gems=" + back.Gems);

        string maxPp = Path.Combine(dir, "max.dat");
        File.WriteAllBytes(maxPp, MakePpDatInt32(SaveExchange.MaxBalance, 0));
        var maxBuy = SaveExchange.Exchange(maxPp, 1000, 10);
        Check("exchange from int32 max stays valid", maxBuy.Coins == SaveExchange.MaxBalance - 1000 && maxBuy.Gems == 10,
              "coins=" + maxBuy.Coins + " gems=" + maxBuy.Gems);
        byte[] maxBefore = File.ReadAllBytes(maxPp);
        bool maxRejected = false;
        try { SaveExchange.ExchangeGemsForCoins(maxPp, 10, 2_147_483_000); } catch (InvalidOperationException) { maxRejected = true; }
        Check("exchange above int32 max is rejected without touching the file", maxRejected && File.ReadAllBytes(maxPp).SequenceEqual(maxBefore), "threw=" + maxRejected);
        var maxBack = SaveExchange.ExchangeGemsForCoins(maxPp, 10, 1000);
        Check("exchange reaching exactly int32 max is accepted", maxBack.Coins == SaveExchange.MaxBalance && maxBack.Gems == 0,
              "coins=" + maxBack.Coins + " gems=" + maxBack.Gems);

        string dup = Path.Combine(dir, "dup.dat");
        byte[] dupBytes = MakePpDat(100, 0).Concat(new byte[] { 0x90, 0x01, (byte)'c', 0x21 }).ToArray();
        File.WriteAllBytes(dup, dupBytes);
        bool dupRejected = false;
        try { SaveExchange.Exchange(dup, 10, 1); } catch (InvalidDataException) { dupRejected = true; }
        Check("duplicate balance key is rejected", dupRejected && File.ReadAllBytes(dup).SequenceEqual(dupBytes), "threw=" + dupRejected);

        string floatPp = Path.Combine(dir, "float.dat");
        byte[] floatBytes = MakePpDatRaw(new byte[] { 0x22, 0, 0, 0, 0 }, new byte[] { 0x21 });
        File.WriteAllBytes(floatPp, floatBytes);
        bool floatRejected = false;
        try { SaveExchange.Exchange(floatPp, 10, 1); } catch (InvalidDataException) { floatRejected = true; }
        Check("non-integer balance tag 0x22 is rejected", floatRejected && File.ReadAllBytes(floatPp).SequenceEqual(floatBytes), "threw=" + floatRejected);

        string uintPp = Path.Combine(dir, "uint.dat");
        byte[] uintBytes = MakePpDatRaw(new byte[] { 0x26 }.Concat(BitConverter.GetBytes(5000u)).ToArray(), new byte[] { 0x21 });
        File.WriteAllBytes(uintPp, uintBytes);
        var uintBuy = SaveExchange.Exchange(uintPp, 1000, 10);
        Check("uint32 tag 0x26 is read correctly", uintBuy.Coins == 4000 && uintBuy.Gems == 10, "coins=" + uintBuy.Coins + " gems=" + uintBuy.Gems);

        string markerPp = Path.Combine(dir, "marker.dat");
        byte[] markerBytes = MakePpDat(2000, 20).Concat(Encoding.ASCII.GetBytes("MARKER-END")).ToArray();
        File.WriteAllBytes(markerPp, markerBytes);
        ExchangeResult marked = SaveExchange.ExchangeWithDetails(markerPp, 500, 5);
        byte[] markedAfter = File.ReadAllBytes(markerPp);
        Check("exchange preserves unrelated trailing data", markedAfter.EndsWith(Encoding.ASCII.GetBytes("MARKER-END")),
              "len=" + markedAfter.Length);
        Check("exchange leaves no temporary files", Directory.GetFiles(dir, "*.tmp-exchange-*").Length == 0,
              "tmp=" + Directory.GetFiles(dir, "*.tmp-exchange-*").Length);
        File.WriteAllBytes(pp, MakePpDat(1_000_000, 1_000_000));
        var both = SaveExchange.Exchange(pp, 999_999, 500_000);
        Check("large exchange keeps both balances in range", both.Coins == 1 && both.Gems == 1_500_000, "coins=" + both.Coins + " gems=" + both.Gems);
    }
    finally
    {
        try { Directory.Delete(dir, true); } catch (IOException) { }
    }
}

static byte[] MakePpDatInt32(long coins, long gems)
{
    static byte[] Value(long v)
    {
        if (v == 0) return new byte[] { 0x21 };
        var r = new List<byte> { 0x20 };
        r.AddRange(BitConverter.GetBytes((int)v));
        return r.ToArray();
    }
    var d = new List<byte>();
    d.AddRange(Encoding.ASCII.GetBytes("RTON"));
    d.AddRange(new byte[] { 1, 0, 0, 0 });
    void Key(char k) { d.AddRange(new byte[] { 0x90, 0x01, (byte)k }); }
    Key('c'); d.AddRange(Value(coins));
    Key('s'); d.Add(0x21);
    Key('g'); d.AddRange(Value(gems));
    Key('t'); d.Add(0x21);
    d.Add(0xFF);
    return d.ToArray();
}

static byte[] MakePpDatRaw(byte[] coinValue, byte[] gemValue)
{
    var d = new List<byte>();
    d.AddRange(Encoding.ASCII.GetBytes("RTON"));
    d.AddRange(new byte[] { 1, 0, 0, 0 });
    void Key(char k) { d.AddRange(new byte[] { 0x90, 0x01, (byte)k }); }
    Key('c'); d.AddRange(coinValue);
    Key('g'); d.AddRange(gemValue);
    d.Add(0xFF);
    return d.ToArray();
}

static byte[] MakePpDat(long coins, long gems)
{
    static byte[] Varint(long v)
    {
        var r = new List<byte>();
        do
        {
            byte b = (byte)(v & 0x7F);
            v >>= 7;
            if (v != 0) b |= 0x80;
            r.Add(b);
        } while (v != 0);
        return r.ToArray();
    }
    static byte[] Value(long v)
    {
        if (v == 0) return new byte[] { 0x21 };
        var r = new List<byte> { 0x24 };
        r.AddRange(Varint(v));
        return r.ToArray();
    }
    var d = new List<byte>();
    d.AddRange(Encoding.ASCII.GetBytes("RTON"));
    d.AddRange(new byte[] { 1, 0, 0, 0 });
    void Key(char k) { d.AddRange(new byte[] { 0x90, 0x01, (byte)k }); }
    Key('c'); d.AddRange(Value(coins));
    Key('s'); d.Add(0x21);
    Key('g'); d.AddRange(Value(gems));
    Key('t'); d.Add(0x21);
    d.Add(0xFF);
    return d.ToArray();
}

/* 15. Launcher self-update: validation and script generation. */
{
    string dir = Path.Combine(Path.GetTempPath(), "pvz2pc-update-test-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(dir);
    try
    {
        string badFile = Path.Combine(dir, "not-a-launcher.txt");
        File.WriteAllText(badFile, "hello");
        bool rejected = !LauncherSelfUpdate.IsCompatibleCandidate(badFile, "x.exe", out string reason1);
        Check("self-update rejects a non-exe file", rejected, reason1);

        // A PE-like file with wrong identity must also be rejected.
        string fakeExe = Path.Combine(dir, "fake.exe");
        File.WriteAllBytes(fakeExe, new byte[] { 0x4D, 0x5A, 0x90, 0x00 });
        bool rejected2 = !LauncherSelfUpdate.IsCompatibleCandidate(fakeExe, "x.exe", out string reason2);
        Check("self-update rejects an unknown executable", rejected2, reason2);

        // Hash round-trips and detects changes.
        string sample = Path.Combine(dir, "sample.bin");
        File.WriteAllText(sample, "abc");
        string h1 = LauncherSelfUpdate.ComputeSha256(sample);
        File.AppendAllText(sample, "d");
        string h2 = LauncherSelfUpdate.ComputeSha256(sample);
        Check("self-update hash changes with content", h1 != h2, "h1=" + h1);

        // The updater script must wait for the old process, back up, retry and restart.
        string script = LauncherSelfUpdate.BuildUpdaterScript(@"C:\Program Files\A B\launcher.exe", @"C:\staging\update.exe", 12345, @"C:\staging\apply_update.cmd");
        Check("self-update script waits for the exact process id", script.Contains("PID=12345") && script.Contains("\"%SystemRoot%\\System32\\tasklist.exe\"") && script.Contains("\"%SystemRoot%\\System32\\find.exe\" \" %PID% \"") && script.Contains("ping.exe") && !script.Contains("timeout /t"), "pid");
        Check("self-update script backs up the current exe", script.Contains(".bak") && script.Contains("copy /Y"), "backup");
        Check("self-update script retries the copy", script.Contains("copyloop") && script.Contains("tries"), "retry");
        Check("self-update script restarts the launcher", script.Contains("start \"\""), "start");
        Check("self-update script keeps quoted paths with spaces", script.Contains(@"C:\Program Files\A B\launcher.exe"), "path");
    }
    finally
    {
        try { Directory.Delete(dir, true); } catch (IOException) { }
    }
}

/* 16. GitHub updater: SemVer, channels, asset selection, SHA-256 integrity, URL allowlist, installer script. */
{
    bool p1 = SemanticVersion.TryParse("v0.3.6-alfa", out var v1);
    bool p2 = SemanticVersion.TryParse("0.3.6 Alfa", out var v2);
    Check("semver parses v0.3.6-alfa and 0.3.6 Alfa equally",
        p1 && p2 && v1.CompareTo(v2) == 0, $"{v1} vs {v2}");

    SemanticVersion.TryParse("0.3.6-alfa", out var vAlfa);
    SemanticVersion.TryParse("0.3.6-beta", out var vBeta);
    SemanticVersion.TryParse("0.3.6", out var vStable);
    SemanticVersion.TryParse("0.3.10", out var vTen);
    Check("semver ordering is numeric and pre-release aware",
        vAlfa.CompareTo(vBeta) < 0 && vBeta.CompareTo(vStable) < 0 && vStable.CompareTo(vTen) < 0,
        $"{vAlfa} < {vBeta} < {vStable} < {vTen}");

    Check("url allowlist accepts official GitHub HTTPS URLs only",
        GitHubUpdater.IsAllowedOfficialUrl("https://api.github.com/repos/GERARD13AJ/PvZ2PCNative/releases?per_page=100", out _) &&
        GitHubUpdater.IsAllowedOfficialUrl("https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.3.6-alfa/Instalar_PvZ2PCNative_0.3.6-alfa.exe", out _, true) &&
        !GitHubUpdater.IsAllowedOfficialUrl("http://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.3.6-alfa/Instalar_PvZ2PCNative_0.3.6-alfa.exe", out _, true) &&
        !GitHubUpdater.IsAllowedOfficialUrl("https://github.com/evil/repo/releases/download/v1.0.0/Instalar_PvZ2PCNative_1.0.0.exe", out _, true) &&
        !GitHubUpdater.IsAllowedOfficialUrl("https://evil.example.com/Instalar_PvZ2PCNative_1.0.0.exe", out _, true),
        "allowlist");

    const string goodHash = "1111111111111111111111111111111111111111111111111111111111111111";
    const string otherHash = "2222222222222222222222222222222222222222222222222222222222222222";
    string sampleJson = $$"""
    [
      {
        "tag_name": "v0.3.7-alfa",
        "name": "PvZ2 PC Native 0.3.7-alfa",
        "body": "SHA-256: {{goodHash}}",
        "draft": false,
        "prerelease": true,
        "html_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/tag/v0.3.7-alfa",
        "assets": [
          { "name": "source.zip", "browser_download_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.3.7-alfa/source.zip", "size": 100 },
          { "name": "Instalar_PvZ2PCNative_0.3.7-alfa.exe", "browser_download_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.3.7-alfa/Instalar_PvZ2PCNative_0.3.7-alfa.exe", "size": 120000000, "digest": "sha256:{{goodHash}}" }
        ]
      },
      {
        "tag_name": "v0.4.0",
        "name": "PvZ2 PC Native 0.4.0",
        "body": "Draft release",
        "draft": true,
        "prerelease": false,
        "assets": [
          { "name": "Instalar_PvZ2PCNative_0.4.0.exe", "browser_download_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.4.0/Instalar_PvZ2PCNative_0.4.0.exe", "size": 120000000, "digest": "sha256:{{goodHash}}" }
        ]
      }
    ]
    """;

    var betaRes = GitHubUpdater.SelectBestUpdateFromJson(sampleJson, vAlfa, UpdateChannel.Beta);
    Check("beta channel detects pre-release installer and ignores draft/zip",
        betaRes.Succeeded && betaRes.UpdateAvailable && betaRes.Candidate?.TagName == "v0.3.7-alfa" &&
        betaRes.Candidate.AssetName == "Instalar_PvZ2PCNative_0.3.7-alfa.exe" &&
        betaRes.Candidate.ExpectedSha256 == goodHash,
        betaRes.Message);

    var stableRes = GitHubUpdater.SelectBestUpdateFromJson(sampleJson, vAlfa, UpdateChannel.Estable);
    Check("stable channel excludes pre-releases and drafts",
        stableRes.Succeeded && !stableRes.UpdateAvailable,
        stableRes.Message);

    string conflictJson = $$"""
    [{
      "tag_name": "v0.3.7-alfa",
      "body": "SHA-256: {{otherHash}}",
      "draft": false, "prerelease": true,
      "assets": [{
        "name": "Instalar_PvZ2PCNative_0.3.7-alfa.exe",
        "browser_download_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.3.7-alfa/Instalar_PvZ2PCNative_0.3.7-alfa.exe",
        "size": 120000000,
        "digest": "sha256:{{goodHash}}"
      }]
    }]
    """;
    var conflictRes = GitHubUpdater.SelectBestUpdateFromJson(conflictJson, vAlfa, UpdateChannel.Beta);
    Check("digest vs release-body SHA-256 conflict is rejected",
        !conflictRes.Succeeded && !conflictRes.UpdateAvailable,
        conflictRes.Message);

    string noHashJson = """
    [{
      "tag_name": "v0.3.7-alfa",
      "body": "Sin hash",
      "draft": false, "prerelease": true,
      "assets": [{
        "name": "Instalar_PvZ2PCNative_0.3.7-alfa.exe",
        "browser_download_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.3.7-alfa/Instalar_PvZ2PCNative_0.3.7-alfa.exe",
        "size": 120000000
      }]
    }]
    """;
    var noHashRes = GitHubUpdater.SelectBestUpdateFromJson(noHashJson, vAlfa, UpdateChannel.Beta);
    Check("release without SHA-256 is rejected for automatic update",
        !noHashRes.Succeeded && !noHashRes.UpdateAvailable,
        noHashRes.Message);

    var badJsonRes = GitHubUpdater.SelectBestUpdateFromJson("{not valid json", vAlfa, UpdateChannel.Beta);
    Check("malformed GitHub JSON fails cleanly", !badJsonRes.Succeeded, badJsonRes.Message);

    string instScript = GitHubUpdater.BuildInstallerUpdateScript(@"D:\PvZ2 PC Native", @"D:\staging\Instalar_PvZ2PCNative_0.3.7-alfa.exe", 4242);
    Check("installer update script backs up Launcher, waits exact PID, reinstalls, reopens the launcher itself and rolls back on error",
        instScript.Contains("PID=4242") && instScript.Contains("\"%SystemRoot%\\System32\\find.exe\" \" %PID% \"") && instScript.Contains("ping.exe") && !instScript.Contains("timeout /t") &&
        instScript.Contains("Launcher.bak") && instScript.Contains("\"%INST%\" --instalar-en \"%PKG%\"") && !instScript.Contains("--abrir") &&
        instScript.Contains(":try_install") && instScript.Contains("goto try_install") &&
        instScript.Contains("start \"\" \"%LAUNCHER%\"") &&
        instScript.Contains(":rollback"),
        "instScript");

    var settings = new GameSettings { UpdateChannel = "INVALID" };
    settings.Normalize();
    Check("UpdateChannel normalizes invalid value to beta", settings.UpdateChannel == "beta", settings.UpdateChannel);
    settings.UpdateChannel = "Estable";
    settings.Normalize();
    Check("UpdateChannel normalizes Estable to lowercase estable", settings.UpdateChannel == "estable", settings.UpdateChannel);

    string fakeInstDir = Path.Combine(Path.GetTempPath(), "pvz2pc-ghupd-test-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(fakeInstDir);
    try
    {
        string fakeInst = Path.Combine(fakeInstDir, "Instalar_PvZ2PCNative_0.3.7-alfa.exe");
        byte[] buf = new byte[1_100_000];
        buf[0] = (byte)'M'; buf[1] = (byte)'Z';
        File.WriteAllBytes(fakeInst, buf);
        bool ok = GitHubUpdater.VerifyInstallerFile(fakeInst, otherHash, out string badReason);
        Check("VerifyInstallerFile rejects wrong SHA-256", !ok && badReason.Contains("SHA-256"), badReason);
    }
    finally
    {
        try { Directory.Delete(fakeInstDir, true); } catch (IOException) { }
    }
}

/* Engine auto-registration covers every installed game version, whatever order they
 * were installed in (PC: 8.8.1 first; laptop: 13.5.2 first), for both VERSION.txt formats. */
static string MakeJugarRoot(string versionText)
{
    string root = Path.Combine(Path.GetTempPath(), "pvz2reg_" + Guid.NewGuid().ToString("N"));
    string jugar = Path.Combine(root, "JUGAR");
    Directory.CreateDirectory(jugar);
    Directory.CreateDirectory(Path.Combine(root, "Launcher"));
    var pe = new byte[1024];
    pe[0] = (byte)'M'; pe[1] = (byte)'Z'; pe[0x3C] = 0x40;
    pe[0x40] = (byte)'P'; pe[0x41] = (byte)'E'; pe[0x44] = 0x64; pe[0x45] = 0x86;
    pe[100] = (byte)root.Length;
    File.WriteAllBytes(Path.Combine(jugar, "pvz2native.exe"), pe);
    File.WriteAllText(Path.Combine(jugar, "VERSION.txt"), versionText);
    return root;
}
static GameBuild RegBuild(string id, string name, uint code) =>
    new() { Id = id, VersionName = name, DisplayName = name, VersionCode = code, Architecture = "ARM32" };

const string newFormat =
    "PvZ2 PC Native — Motor nativo Windows x64\nVersion del producto: 0.3.6 Alfa\nMotor: M0.8.67 (build m0867)\n" +
    "Versiones de juego compatibles probadas: 8.8.1 (versionCode 563, ARM32), 13.5.2 (ARM32)\n";
const string oldFormat = "Version: M0.8.64 (build m0864)\nSoporta versionCode: 1064, 563\n";

foreach (var (label, text, first, second) in new[]
{
    ("PC order 8.8.1 then 13.5.2, 0.3.6 format", newFormat, RegBuild("b881", "8.8.1", 563), RegBuild("b1352", "13.5.2", 1064)),
    ("laptop order 13.5.2 then 8.8.1, 0.3.6 format", newFormat, RegBuild("b1352", "13.5.2", 1064), RegBuild("b881", "8.8.1", 563)),
    ("PC order, old format", oldFormat, RegBuild("b881", "8.8.1", 563), RegBuild("b1352", "13.5.2", 1064)),
})
{
    string root = MakeJugarRoot(text);
    try
    {
        var store = new LauncherStore(Path.Combine(root, "Datos"));
        var state = new LauncherState();
        state.Profiles.Add(new PlayerProfile { Name = "Jugador 1" });
        state.Builds.Add(first);
        JugarRuntimeRegistrar.TryRegister(store, state, Path.Combine(root, "Launcher"));
        state.Builds.Add(second);
        string? status = JugarRuntimeRegistrar.TryRegister(store, state, Path.Combine(root, "Launcher"));
        EngineRuntime? rt = state.EngineRuntimes.SingleOrDefault();
        Check("engine covers both versions: " + label,
              rt != null && rt.SupportedBuildIds.Contains("b881") && rt.SupportedBuildIds.Contains("b1352") &&
              rt.Version.Contains("M0.8.6") && state.Profiles[0].PreferredEngineRuntimeId == rt.Id,
              "status=" + status + " ids=" + (rt == null ? "none" : string.Join(",", rt.SupportedBuildIds)));
    }
    finally { try { Directory.Delete(root, true); } catch (IOException) { } }
}

{
    string root = MakeJugarRoot(newFormat);
    try
    {
        var store = new LauncherStore(Path.Combine(root, "Datos"));
        var state = new LauncherState();
        state.EngineRuntimes.Add(new EngineRuntime { Id = "manual-1", DisplayName = "Motor de un amigo" });
        state.Profiles.Add(new PlayerProfile { Name = "Jugador 1", PreferredEngineRuntimeId = "manual-1" });
        state.Builds.Add(RegBuild("b881", "8.8.1", 563));
        state.Builds.Add(RegBuild("b1352", "13.5.2", 1064));
        JugarRuntimeRegistrar.TryRegister(store, state, Path.Combine(root, "Launcher"));
        Check("hand-picked engine is kept", state.Profiles[0].PreferredEngineRuntimeId == "manual-1",
              "preferred=" + state.Profiles[0].PreferredEngineRuntimeId);
    }
    finally { try { Directory.Delete(root, true); } catch (IOException) { } }
}

/* 17. Update payload separation and trusted installer verification. */
{
    bool c37 = OfficialInstallerTrustCatalog.TryFind("0.3.7-alfa", out TrustedInstallerRelease? catalog37);
    bool c38 = OfficialInstallerTrustCatalog.TryFind("0.3.8-alfa", out TrustedInstallerRelease? catalog38);
    Check("trusted catalog pins installer 0.3.7 and 0.3.8 hashes and sizes",
        c37 && catalog37?.Sha256 == "5ac0e26bfb9faecd159769020e4a9bf9f504629cd94b405c8376e3284e508c3c" &&
        catalog37.Size == 203_744_392 &&
        c38 && catalog38?.Sha256 == "8600df5f3f5f76ae5a988c5780b9a4a9c7468cdacbeed463cd2e2d0f091f28d2" &&
        catalog38.Size == 201_737_352,
        "catalog");

    var sem38 = new SemanticVersion(0, 3, 8, "alfa");
    var info38 = new UpdatePayloadInfo(
        UpdatePayloadKind.Installer, 201_737_352, "PvZ2 PC Native", "Instalar PvZ2 PC Native",
        "Instalar PvZ2 PC Native.dll", "0.3.8.0", "0.3.8-alfa+test", new Version(0, 3, 8), sem38, "0.3.8-alfa");
    const string hash38 = "8600df5f3f5f76ae5a988c5780b9a4a9c7468cdacbeed463cd2e2d0f091f28d2";
    var verified38 = OfficialInstallerVerifier.VerifyAgainstTrust(info38, hash38, catalog38!);
    Check("trusted catalog accepts official installer 0.3.8",
        verified38.Verified && verified38.Status == InstallerTrustStatus.Verified, verified38.Message);
    var modified38 = OfficialInstallerVerifier.VerifyAgainstTrust(info38, new string('0', 64), catalog38!);
    Check("trusted catalog rejects modified installer hash",
        !modified38.Verified && modified38.Status == InstallerTrustStatus.HashMismatch, modified38.Message);
    var wrongSize38 = OfficialInstallerVerifier.VerifyAgainstTrust(info38 with { Size = 201_737_353 }, hash38, catalog38!);
    Check("trusted catalog rejects wrong installer size",
        !wrongSize38.Verified && wrongSize38.Status == InstallerTrustStatus.HashMismatch, wrongSize38.Message);

    var sem37 = new SemanticVersion(0, 3, 7, "alfa");
    var info37 = new UpdatePayloadInfo(
        UpdatePayloadKind.Installer, 203_744_392, "PvZ2 PC Native", "Instalar PvZ2 PC Native",
        "Instalar PvZ2 PC Native.dll", "0.3.7.0", "0.3.7-alfa+test", new Version(0, 3, 7), sem37, "0.3.7-alfa");
    const string hash37 = "5ac0e26bfb9faecd159769020e4a9bf9f504629cd94b405c8376e3284e508c3c";
    string releasesJson = $$"""
    [
      {
        "tag_name": "v0.3.7-alfa",
        "name": "PvZ2 PC Native 0.3.7-alfa",
        "body": "",
        "draft": false,
        "prerelease": true,
        "html_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/tag/v0.3.7-alfa",
        "assets": [
          {
            "name": "Instalar_PvZ2PCNative_0.3.7-alfa.exe",
            "browser_download_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.3.7-alfa/Instalar_PvZ2PCNative_0.3.7-alfa.exe",
            "size": 203744392,
            "digest": "sha256:{{hash37}}"
          }
        ]
      }
    ]
    """;
    var ghVerified = OfficialInstallerVerifier.MatchOfficialReleasesJson(releasesJson, info37, hash37);
    Check("GitHub Release digest verifies official installer 0.3.7",
        ghVerified.Verified && ghVerified.Trust?.Source == "GitHub Release v0.3.7-alfa · GitHub API digest",
        ghVerified.Message);
    var ghModified = OfficialInstallerVerifier.MatchOfficialReleasesJson(releasesJson, info37, new string('1', 64));
    Check("GitHub Release digest rejects modified installer",
        !ghModified.Verified && ghModified.Status == InstallerTrustStatus.HashMismatch, ghModified.Message);
    string wrongNameJson = releasesJson.Replace("Instalar_PvZ2PCNative_0.3.7-alfa.exe", "Instalar_PvZ2PCNative_0.3.7-beta.exe");
    var ghWrongName = OfficialInstallerVerifier.MatchOfficialReleasesJson(wrongNameJson, info37, hash37);
    Check("GitHub Release lookup requires the expected official asset name",
        !ghWrongName.Verified && ghWrongName.Status == InstallerTrustStatus.Unverified, ghWrongName.Message);
    var infoWrongVersion = info37 with { Version = sem38, VersionText = "0.3.8-alfa" };
    var ghWrongVersion = OfficialInstallerVerifier.MatchOfficialReleasesJson(releasesJson, infoWrongVersion, hash37);
    Check("GitHub Release lookup rejects a version mismatch",
        !ghWrongVersion.Verified && ghWrongVersion.Status == InstallerTrustStatus.Unverified, ghWrongVersion.Message);

    var wrongAsset = new GitHubReleaseDto
    {
        TagName = "v0.3.7-alfa",
        Assets =
        [
            new GitHubAssetDto
            {
                Name = "Instalar_PvZ2PCNative_0.3.7-beta.exe",
                BrowserDownloadUrl = "https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.3.7-alfa/Instalar_PvZ2PCNative_0.3.7-beta.exe",
                Size = 203_744_392,
                Digest = "sha256:" + hash37
            }
        ]
    };
    bool selectedWrongAsset = GitHubUpdater.TrySelectInstallerAsset(wrongAsset, out _, out string wrongAssetError);
    Check("asset selection rejects an unexpected installer asset name",
        !selectedWrongAsset && wrongAssetError.Contains("asset oficial esperado"), wrongAssetError);
    Check("expected official asset name matches version",
        GitHubUpdater.ExpectedInstallerAssetName(sem37) == "Instalar_PvZ2PCNative_0.3.7-alfa.exe",
        GitHubUpdater.ExpectedInstallerAssetName(sem37));

    // Launcher self-update still rejects a PE that is not a valid x64 executable.
    string dir = Path.Combine(Path.GetTempPath(), "pvz2pc-payload-test-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(dir);
    try
    {
        string badPe = Path.Combine(dir, "badpe.exe");
        byte[] fake = new byte[200_000];
        fake[0] = (byte)'M'; fake[1] = (byte)'Z';
        fake[0x3C] = 0x80;
        File.WriteAllBytes(badPe, fake);
        bool rejected = !LauncherSelfUpdate.IsCompatibleCandidate(badPe, "x.exe", out string badPeReason);
        Check("self-update rejects a non-PE63+ executable", rejected && badPeReason.Contains("PE"), badPeReason);
    }
    finally
    {
        try { Directory.Delete(dir, true); } catch (IOException) { }
    }
}

/* Universal log compatibility detection. */
{
    string root = Path.Combine(Path.GetTempPath(), "pvz2pc-logcompat-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(root);
    try
    {
        string known = Path.Combine(root, "known.log");
        File.WriteAllText(known,
            "# PvZ2 PC Native event log (log.log)" + "\n" +
            "# columns: UTC wall clock (ns) | seconds since open | frame | thread id | CATEGORY | event : details" + "\n" +
            "# session: id=11112222 format=3 mode=detailed max_bytes=1048576 started=2026-12-17T20:00:00.000000000Z pid=100" + "\n" +
            "# identity: at=2026-12-17T20:00:00.000000000Z engine=M0.8.55 exe=x version=13.5.2-row-arm32 so=y" + "\n");
        Check("log compat detects known version",
              UniversalLogCompatibility.Detect(known) == UniversalLogCompatibility.StateCompatibleVerified,
              UniversalLogCompatibility.Detect(known));

        string unknown = Path.Combine(root, "unknown.log");
        File.WriteAllText(unknown,
            "# PvZ2 PC Native event log (log.log)" + "\n" +
            "# columns: UTC wall clock (ns) | seconds since open | frame | thread id | CATEGORY | event : details" + "\n" +
            "# session: id=22223333 format=3 mode=detailed max_bytes=1048576 started=2026-12-17T20:00:00.000000000Z pid=100" + "\n" +
            "# identity: at=2026-12-17T20:00:00.000000000Z engine=X exe=x version=99.9.9-unknown so=y" + "\n");
        Check("log compat detects unknown version",
              UniversalLogCompatibility.Detect(unknown) == UniversalLogCompatibility.StateUnknownVersion,
              UniversalLogCompatibility.Detect(unknown));

        string generic = Path.Combine(root, "generic.log");
        File.WriteAllText(generic,
            "# PvZ2 PC Native event log (log.log)" + "\n" +
            "# columns: UTC wall clock (ns) | seconds since open | frame | thread id | CATEGORY | event : details" + "\n" +
            "2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 SESSION open : seq=1 mode=detailed" + "\n");
        Check("log compat detects generic-only",
              UniversalLogCompatibility.Detect(generic) == UniversalLogCompatibility.StateGenericOnly,
              UniversalLogCompatibility.Detect(generic));

        string missing = Path.Combine(root, "nope.log");
        Check("log compat rejects missing file",
              UniversalLogCompatibility.Detect(missing) == UniversalLogCompatibility.StateIncompatibleFormat,
              UniversalLogCompatibility.Detect(missing));
    }
    finally
    {
        try { Directory.Delete(root, true); } catch (IOException) { }
    }
}

/* 18. Update system audit (2026-12-21): multi-hash release notes, pinned 0.3.9
 * installer, downgrade rejection, safer updater scripts, interrupted-update
 * recovery. */
{
    bool c39 = OfficialInstallerTrustCatalog.TryFind("0.3.9-alfa", out TrustedInstallerRelease? catalog39);
    Check("trusted catalog pins installer 0.3.9 hash and size",
        c39 && catalog39?.Sha256 == "20191df231c1b84ddc05d36e2c0dbbf3bb218717aa8337177196e9ef14c71563" &&
        catalog39.Size == 201_548_936, "catalog 0.3.9");

    const string zipHash = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    const string instHash = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
    const string otherHash = "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc";
    string notes = "## Archivos\n- `PvZ2PCNative_0.4.0-alfa.zip`: " + zipHash + "\n" +
                   "- `Instalar_PvZ2PCNative_0.4.0-alfa.exe`: " + instHash + "\n";
    Check("body hash uses the line that names the installer asset",
        GitHubUpdater.ExtractSha256FromBody(notes, "Instalar_PvZ2PCNative_0.4.0-alfa.exe") == instHash,
        "asset-specific");
    Check("ambiguous body hash without asset name returns null",
        GitHubUpdater.ExtractSha256FromBody("SHA-256: " + zipHash + "\nSHA-256: " + instHash + "\n") == null,
        "ambiguous");

    SemanticVersion.TryParse("0.3.9-alfa", out SemanticVersion v39);
    string twoHashesJson = $$"""
    [{
      "tag_name": "v0.4.0-alfa",
      "name": "PvZ2 PC Native 0.4.0-alfa",
      "body": "SHA-256:\n- zip: {{zipHash}}\n- Instalar_PvZ2PCNative_0.4.0-alfa.exe: {{instHash}}",
      "draft": false, "prerelease": true,
      "html_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/tag/v0.4.0-alfa",
      "assets": [{
        "name": "Instalar_PvZ2PCNative_0.4.0-alfa.exe",
        "browser_download_url": "https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.4.0-alfa/Instalar_PvZ2PCNative_0.4.0-alfa.exe",
        "size": 200000000,
        "digest": "sha256:{{instHash}}"
      }]
    }]
    """;
    var multi = GitHubUpdater.SelectBestUpdateFromJson(twoHashesJson, v39, UpdateChannel.Beta);
    Check("release notes with zip + installer hashes select the installer hash",
        multi.Succeeded && multi.UpdateAvailable && multi.Candidate?.ExpectedSha256 == instHash,
        multi.Message);

    string conflictDigestJson = twoHashesJson.Replace("sha256:" + instHash, "sha256:" + otherHash);
    var digestConflict = GitHubUpdater.SelectBestUpdateFromJson(conflictDigestJson, v39, UpdateChannel.Beta);
    Check("digest that differs from the installer hash in the notes is refused",
        !digestConflict.Succeeded && digestConflict.Message.Contains("Conflicto"), digestConflict.Message);

    Check("downgrade installer is rejected",
        GitHubUpdater.IsOlderThanInstalled(new SemanticVersion(0, 3, 9, "alfa"), out string dm1) &&
        dm1.Contains("anterior"), dm1);
    Check("same or newer version is not a downgrade",
        SemanticVersion.TryParse(AppInfo.Version + "-alfa", out var installed) &&
        !GitHubUpdater.IsOlderThanInstalled(installed, out _) &&
        !GitHubUpdater.IsOlderThanInstalled(new SemanticVersion(0, 4, 0, "alfa"), out _), "versions");

    string script = GitHubUpdater.BuildInstallerUpdateScript(@"C:\PvZ 2 PC",
        @"C:\PvZ 2 PC\Datos\Launcher\PendingUpdate\Instalar_PvZ2PCNative_0.4.0-alfa.exe", 4321);
    Check("installer script backs up Launcher and JUGAR completely",
        script.Contains("Launcher.bak") && script.Contains("JUGAR.bak") && script.Contains(".tmp") &&
        script.Contains("xcopy /E /I /Y /Q"), "backup");
    Check("installer script aborts before installing when a backup fails",
        script.IndexOf("if errorlevel 1 goto rollback", StringComparison.Ordinal) > 0 &&
        script.IndexOf("if errorlevel 1 goto rollback", StringComparison.Ordinal) <
        script.IndexOf(":try_install", StringComparison.Ordinal), "backup gate");
    Check("installer script writes OK only after the new launcher exists",
        script.IndexOf("if not exist \"%LAUNCHER%\" goto rollback", StringComparison.Ordinal) > 0 &&
        script.IndexOf("if not exist \"%LAUNCHER%\" goto rollback", StringComparison.Ordinal) <
        script.IndexOf("echo OK>", StringComparison.Ordinal) &&
        script.IndexOf("echo OK>", StringComparison.Ordinal) < script.IndexOf(":rollback", StringComparison.Ordinal), "ok gate");
    Check("installer script restores backups, reports FAIL and reopens the launcher",
        script.Contains(":rollback") && script.Contains("update_result.txt") &&
        script.Contains("echo FAIL>") && script.Contains("start \"\" \"%LAUNCHER%\""), "rollback");
    Check("installer script deletes the staged installer and itself after success",
        script.Contains("Instalar_*.exe") && script.Contains("%~f0"), "cleanup");
    Check("installer script escapes percent signs in paths",
        GitHubUpdater.BuildInstallerUpdateScript(@"C:\100%ok", @"C:\100%ok\inst.exe", 7).Contains(@"C:\100%%ok"),
        "percent");

    string self = LauncherSelfUpdate.BuildUpdaterScript(@"C:\Program Files\A B\launcher.exe",
        @"C:\staging\update.exe", 99, @"C:\staging\apply_update.cmd");
    Check("self-update verifies the copied exe byte by byte",
        self.Contains("fc.exe") && self.Contains("/b") && self.Contains(":retry"), "fc verify");
    Check("self-update restarts the restored launcher after a failed copy",
        self.LastIndexOf("copy /Y \"%BACKUP%\"", StringComparison.Ordinal) > 0 &&
        self.LastIndexOf("start \"\" \"%CURRENT%\"", StringComparison.Ordinal) >
        self.LastIndexOf("copy /Y \"%BACKUP%\"", StringComparison.Ordinal), "rollback restart");
    Check("self-update reopens the current launcher if the backup fails",
        self.Contains("echo backup_failed & start \"\" \"%CURRENT%\""), "backup restart");

    string root = Path.Combine(Path.GetTempPath(), "pvz2pc-recovery-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(root);
    try
    {
        DateTime now = DateTime.UtcNow;
        File.WriteAllText(Path.Combine(root, UpdateRecovery.InProgressFileName), "now");
        Directory.CreateDirectory(Path.Combine(root, "Launcher.bak"));
        Check("fresh update marker leaves backups alone",
            UpdateRecovery.RecoverOnStartup(root, now) == null &&
            Directory.Exists(Path.Combine(root, "Launcher.bak")), "fresh");

        File.SetLastWriteTimeUtc(Path.Combine(root, UpdateRecovery.InProgressFileName), now - TimeSpan.FromHours(1));
        string? interrupted = UpdateRecovery.RecoverOnStartup(root, now);
        Check("interrupted update is reported and stale backup removed",
            interrupted != null && interrupted.Contains("interrumpida") &&
            !Directory.Exists(Path.Combine(root, "Launcher.bak")) &&
            !File.Exists(Path.Combine(root, UpdateRecovery.InProgressFileName)), interrupted ?? "null");

        File.WriteAllText(Path.Combine(root, UpdateRecovery.ResultFileName), "OK\r\n");
        string? ok = UpdateRecovery.RecoverOnStartup(root, now);
        Check("successful update result is shown once",
            ok != null && ok.Contains("Actualización completada") &&
            !File.Exists(Path.Combine(root, UpdateRecovery.ResultFileName)) &&
            UpdateRecovery.RecoverOnStartup(root, now) == null, ok ?? "null");

        File.WriteAllText(Path.Combine(root, UpdateRecovery.ResultFileName), "FAIL\r\n");
        string? fail = UpdateRecovery.RecoverOnStartup(root, now);
        Check("failed update result reports the restore",
            fail != null && fail.Contains("restauró") && fail.Contains("datos"), fail ?? "null");
    }
    finally { try { Directory.Delete(root, true); } catch (IOException) { } }

    string newerLauncher = Environment.GetEnvironmentVariable("PVZ2_TEST_CURRENT_LAUNCHER") ??
        $@"D:\PVZ2PC\PUBLICAR\PvZ2PCNative_{AppInfo.Version}-alfa\Launcher\PVZ2 PC Native Launcher.exe";
    string olderLauncher = @"D:\PVZ2PC\PUBLICAR\PvZ2PCNative_0.3.9-alfa\Launcher\PVZ2 PC Native Launcher.exe";
    if (File.Exists(newerLauncher))
        Check("current launcher is accepted as self-update",
            LauncherSelfUpdate.IsCompatibleCandidate(newerLauncher, newerLauncher, out string sameReason), sameReason);
    if (File.Exists(olderLauncher))
        Check("older 0.3.9 launcher is rejected as a downgrade",
            !LauncherSelfUpdate.IsCompatibleCandidate(olderLauncher, newerLauncher, out string oldReason) &&
            oldReason.Contains("anterior"), oldReason);
}

/* 19. FASE 2: settings catalogue covers every GameSettings value and the
 * search box finds every setting by title and by common keywords. */
{
    var covered = new HashSet<string>(SettingsCatalog.Entries.SelectMany(e => e.Properties), StringComparer.Ordinal);
    var properties = typeof(GameSettings)
        .GetProperties(System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.Instance)
        .Where(p => p.CanRead && p.CanWrite)
        .Select(p => p.Name)
        .ToList();
    /* ActiveDataMod is a legacy stored field kept for old state.json files: the
     * Mods tab uses per-profile EnabledModIds, no engine key or UI reads it. */
    string[] legacyOnly = ["ActiveDataMod"];
    var missing = properties.Where(p => !covered.Contains(p) && !legacyOnly.Contains(p)).ToList();
    Check("settings catalogue covers every user-facing GameSettings property",
          missing.Count == 0 && covered.Contains("PerformanceProfile") && covered.Contains("FpsLimit"),
          "missing=" + string.Join(",", missing));
    Check("catalogue categories and ids are valid and unique",
          SettingsCatalog.Entries.All(e => SettingsCatalog.Categories.Any(c => c.Id == e.CategoryId)) &&
          SettingsCatalog.Entries.Select(e => e.Id).Distinct().Count() == SettingsCatalog.Entries.Length &&
          SettingsCatalog.Categories.Select(c => c.Id).Distinct().Count() == SettingsCatalog.Categories.Length,
          "entries=" + SettingsCatalog.Entries.Length + " categories=" + SettingsCatalog.Categories.Length);
    int foundByTitle = SettingsCatalog.Entries.Count(e => SettingsCatalog.Search(e.Title).Any(r => r.Id == e.Id));
    Check("search finds every setting by its title", foundByTitle == SettingsCatalog.Entries.Length,
          foundByTitle + "/" + SettingsCatalog.Entries.Length);
    foreach (var (query, id) in new[]
    {
        ("fps 144", "fps"), ("monedas", "exchange"), ("cursor", "cursor"), ("perfil", "profile"),
        ("vsync", "vsync"), ("maximizada", "maximized"), ("pantalla completa", "fullscreen"),
        ("fastmem", "fastmem"), ("idioma", "language"), ("registro detallado", "detailedlog"),
        ("canal beta", "updatechannel"), ("motor registrado", "engine"), ("carpeta datos", "datapath")
    })
    {
        var results = SettingsCatalog.Search(query);
        Check("search '" + query + "' finds " + id, results.Any(e => e.Id == id),
              string.Join(",", results.Select(e => e.Id)));
    }
    Check("search ignores accents and case",
          SettingsCatalog.Search("GRAFICOS").Any(e => e.Id == "profile") &&
          SettingsCatalog.Search("rapido").Any(e => e.Id == "fastmem"), "folded");
    Check("unknown search returns no results", SettingsCatalog.Search("zzzz-no-existe").Count == 0, "empty");
    Check("blank search returns no filtered list", SettingsCatalog.Search("   ").Count == 0, "empty");
}

/* 20. FASE 1.5: a cancelled download removes its .part and leaves no installer. */
{
    string dir = Path.Combine(Path.GetTempPath(), "pvz2pc-cancel-test-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(dir);
    try
    {
        var candidate = new UpdateCandidate(
            "v0.4.0-alfa", new SemanticVersion(0, 4, 0, "alfa"), "PvZ2 PC Native 0.4.0-alfa", "", true,
            "https://github.com/GERARD13AJ/PvZ2PCNative/releases/tag/v0.4.0-alfa",
            "Instalar_PvZ2PCNative_0.4.0-alfa.exe",
            "https://github.com/GERARD13AJ/PvZ2PCNative/releases/download/v0.4.0-alfa/Instalar_PvZ2PCNative_0.4.0-alfa.exe",
            2_000_000, new string('a', 64), "test");
        using var handler = new InterruptedDownloadHandler(new InterruptedDownloadStream(100_000));
        using var client = new HttpClient(handler);
        bool interrupted = false;
        try
        {
            await GitHubUpdater.DownloadAndVerifyInstallerAsync(candidate, dir, null, CancellationToken.None, client);
        }
        catch (Exception) { interrupted = true; }
        Check("cancelled download leaves no .part and no final installer",
              interrupted && Directory.GetFiles(dir).Length == 0,
              "interrupted=" + interrupted + " files=" + Directory.GetFiles(dir).Length);
    }
    finally { try { Directory.Delete(dir, true); } catch (IOException) { } }
}

/* 22. Several games at once: only the same profile AND version is refused, and each keeps its own log. */
{
    string root = Path.Combine(Path.GetTempPath(), "pvz2pc-two-games-" + Guid.NewGuid().ToString("N"));
    try
    {
        DateTime at = DateTime.UtcNow.AddMinutes(-5);
        void Session(string profile, string build, string status, int pid)
        {
            string dir = Path.Combine(root, "Sessions", profile, build, "runs", Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(dir);
            File.WriteAllText(Path.Combine(dir, "session.json"), System.Text.Json.JsonSerializer.Serialize(new { status, processId = pid, startedUtc = at }));
        }
        Session("p1", "v881", "running", 100);
        Session("p1", "v1352", "exited", 100);
        Directory.CreateDirectory(Path.Combine(root, "Sessions", "p1", "v881", "runs", "broken"));
        string sessions = Path.Combine(root, "Sessions");
        RunningGames.Running[] alive = [new(100, at.AddSeconds(-1)), new(200, at)];
        Check("the same save cannot be opened twice", RunningGames.UsingSave(sessions, "p1", "v881", alive) == 100, "same profile and version");
        Check("another version can be opened at the same time", RunningGames.UsingSave(sessions, "p1", "v1352", alive) == null, "13.5.2 beside 8.8.1");
        Check("another profile can be opened at the same time", RunningGames.UsingSave(sessions, "p2", "v881", alive) == null, "p2");
        Check("a closed game frees its save", RunningGames.UsingSave(sessions, "p1", "v881", [new(200, at)]) == null, "no such process");
        Check("a reused process number does not block", RunningGames.UsingSave(sessions, "p1", "v881", [new(100, at.AddHours(1))]) == null, "started later");
        Check("an unreadable process keeps the save safe", RunningGames.UsingSave(sessions, "p1", "v881", [new(100, null)]) == 100, "no start time");

        string engine = Path.Combine(root, "engine");
        Directory.CreateDirectory(engine);
        DateTime first = DateTime.UtcNow.AddMinutes(-10), second = first.AddMinutes(3);
        foreach ((string id, DateTime made) in new[] { ("aaaaaaaa", first.AddSeconds(1)), ("bbbbbbbb", second.AddSeconds(1)) })
            foreach (string name in new[] { "log_" + id + ".log", "log_" + id + ".jsonl", "crash_" + id + "_1.dmp" })
            {
                File.WriteAllText(Path.Combine(engine, name), id);
                File.SetCreationTimeUtc(Path.Combine(engine, name), made);
            }
        string Archived(string name, DateTime start, DateTime end)
        {
            string dir = Path.Combine(root, name);
            Directory.CreateDirectory(dir);
            PlaySessionRecorder.ArchiveEventLog(engine, dir, start, end);
            return string.Join(",", Directory.GetFiles(dir).Select(Path.GetFileName).OrderBy(x => x, StringComparer.Ordinal));
        }
        string one = Archived("one", first, DateTime.UtcNow), two = Archived("two", second, DateTime.UtcNow);
        Check("two open games keep separate logs", one == "crash_aaaaaaaa_1.dmp,log_aaaaaaaa.jsonl,log_aaaaaaaa.log" &&
              two == "crash_bbbbbbbb_1.dmp,log_bbbbbbbb.jsonl,log_bbbbbbbb.log", one + " | " + two);
        string none = Archived("none", first.AddMinutes(1), first.AddMinutes(2));
        Check("a game that left no log does not take another's", none == "", none);
    }
    finally { try { Directory.Delete(root, true); } catch (IOException) { } }
}

/* 23. The last world: finding the first game, and never taking a half-made world for a finished one. */
{
    string root = Path.Combine(Path.GetTempPath(), "pvz2pc-world-" + Guid.NewGuid().ToString("N"));
    try
    {
        void Pak(string path, bool good)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            using var f = File.Create(path);
            f.Write(good ? [0x37, 0xBD, 0x37, 0x4D] : [1, 2, 3, 4]);
            f.SetLength(11_000_000);
        }
        string steam = Path.Combine(root, "Steam"), library = Path.Combine(root, "Juegos"), shop = Path.Combine(root, "Shop");
        Directory.CreateDirectory(Path.Combine(steam, "steamapps"));
        File.WriteAllText(Path.Combine(steam, "steamapps", "libraryfolders.vdf"), "\"0\" { \"path\"\t\t\"" + library.Replace(@"\", @"\\") + "\" }");
        Check("no first game is reported when there is none", LastWorldMod.FindFirstGame(steam, [shop]) == null, "empty folders");
        Pak(Path.Combine(shop, "Plants vs. Zombies", "main.pak"), false);
        Check("another file called main.pak is not the first game", LastWorldMod.FindFirstGame(steam, [shop]) == null, "wrong header");
        Pak(Path.Combine(shop, "Plants vs. Zombies", "main.pak"), true);
        Check("the first game is found in a shop's folder", LastWorldMod.FindFirstGame(null, [shop])?.StartsWith(shop) == true, "no Steam");
        Pak(Path.Combine(library, "steamapps", "common", "Plants Vs Zombies", "main.pak"), true);
        Check("the first game is found in another Steam library", LastWorldMod.FindFirstGame(steam, [shop])?.StartsWith(library) == true, "libraryfolders.vdf");

        string world = Path.Combine(root, "Mundo", "b");
        Directory.CreateDirectory(Path.Combine(world, LastWorldMod.DataFolder));
        File.WriteAllBytes(Path.Combine(world, LastWorldMod.PackageFile), new byte[120]);
        File.WriteAllText(Path.Combine(world, LastWorldMod.DataFolder, "worldmaplist.rton"), "x");
        Check("a world without its record is not finished", LastWorldMod.Ready(world, 100) == null, "stopped half way");
        File.WriteAllText(Path.Combine(world, LastWorldMod.RecordFile), System.Text.Json.JsonSerializer.Serialize(new LastWorldMod.WorldRecord(100, 5, true, DateTime.UtcNow)));
        Check("a finished world is accepted", LastWorldMod.Ready(world, 100) is { Music: true }, "record and files");
        Check("a world made from another package is refused", LastWorldMod.Ready(world, 101) == null, "other length");

        var game = new GameBuild { Id = "b", ObbPath = Path.Combine(root, "game.obb") };
        File.WriteAllBytes(game.ObbPath, new byte[100]);
        string pak = Path.Combine(shop, "Plants vs. Zombies", "main.pak"), failed = "";
        string broken = Path.Combine(Environment.SystemDirectory, "where.exe"); /* a program that is not the builder: it ends with an error */
        try { LastWorldMod.BuildAsync(broken, game, pak, world, new Progress<double>(), default).GetAwaiter().GetResult(); }
        catch (InvalidDataException ex) { failed = ex.Message; }
        Check("a failed build keeps the world there was", failed.Length > 0 && LastWorldMod.Ready(world, 100) != null && !Directory.Exists(world + ".partial"), failed);
        Check("the last world needs engine M0.9.0 and is off by default", LastWorldMod.SupportsEngine("M0.9.0 (build m0900)") &&
              !LastWorldMod.SupportsEngine("M0.8.97") && !new PlayerProfile().LastWorldEnabled, "gate");
    }
    finally { try { Directory.Delete(root, true); } catch (IOException) { } }
}

/* 23b. The infinite world: what counts as made, and what its switch writes. */
{
    string root = Path.Combine(Path.GetTempPath(), "pvz2pc-infinite-" + Guid.NewGuid().ToString("N"));
    try
    {
        var game = new GameBuild { Id = "b", ObbPath = Path.Combine(root, "game.obb"), Architecture = "ARM32", PackageName = MummyMemoryMod.PackageName, VersionCode = 1064 };
        string folder = InfiniteWorldMod.FolderFor(root, game), data = Path.Combine(folder, LastWorldMod.DataFolder);
        Directory.CreateDirectory(Path.Combine(data, "textures"));
        File.WriteAllBytes(game.ObbPath, new byte[100]);
        File.WriteAllText(Path.Combine(data, "worldmaplist.rton"), "x");
        File.WriteAllText(Path.Combine(data, InfiniteWorldMod.Notes), "x");
        Check("an infinite world without its record is not finished", InfiniteWorldMod.Ready(folder, 100) == null && InfiniteWorldMod.IsIn(data), "stopped half way");
        string builder = Path.Combine(root, "b.exe");
        File.WriteAllBytes(builder, new byte[7]);
        File.WriteAllText(Path.Combine(folder, InfiniteWorldMod.RecordFile), System.Text.Json.JsonSerializer.Serialize(new InfiniteWorldMod.InfiniteRecord(100, 7, DateTime.UtcNow)));
        Check("a finished infinite world is accepted, one of another package is not", InfiniteWorldMod.Ready(folder, 100) != null && InfiniteWorldMod.Ready(folder, 101) == null, "record");
        bool current = InfiniteWorldMod.IsCurrent(folder, 100, builder);
        File.WriteAllBytes(builder, new byte[8]);
        Check("a newer launcher makes the infinite world again", current && !InfiniteWorldMod.IsCurrent(folder, 100, builder) && InfiniteWorldMod.IsCurrent(folder, 100, null), "builder's length");
        string failed = "";
        try { InfiniteWorldMod.BuildAsync(Path.Combine(Environment.SystemDirectory, "where.exe"), game, folder, default).GetAwaiter().GetResult(); }
        catch (InvalidDataException ex) { failed = ex.Message; }
        Check("a failed build keeps the infinite world there was", failed.Length > 0 && InfiniteWorldMod.Ready(folder, 100) != null && !Directory.Exists(folder + ".partial"), failed);
        string steamApps = Path.Combine(Path.GetTempPath(), "pvz2pc-kind-" + Guid.NewGuid().ToString("N"), "steamapps");
        string kindPak = Path.Combine(steamApps, "common", "Plants Vs Zombies", "main.pak");
        Directory.CreateDirectory(Path.GetDirectoryName(kindPak)!); File.WriteAllText(kindPak, "x");
        void Manifest(int app, int flags) => File.WriteAllText(Path.Combine(steamApps, $"appmanifest_{app}.acf"), $"\"StateFlags\"\t\t\"{flags}\"\n\"installdir\"\t\t\"Plants Vs Zombies\"");
        Check("first game: no file", LastWorldMod.KindOf(null) == LastWorldMod.FirstGameKind.None, "kind");
        Check("first game: a folder with no Steam record", LastWorldMod.KindOf(kindPak) == LastWorldMod.FirstGameKind.Other, "kind");
        Manifest(3592, 4); Manifest(3590, 68);
        Check("first game: the demo is not taken for the GOTY", LastWorldMod.KindOf(kindPak) == LastWorldMod.FirstGameKind.Demo, "kind");
        Manifest(3590, 4);
        Check("first game: the whole game", LastWorldMod.KindOf(kindPak) == LastWorldMod.FirstGameKind.Full, "kind");
        Directory.Delete(Path.GetDirectoryName(steamApps)!, true);
        var kept = new LauncherState();
        kept.EngineRuntimes = [new EngineRuntime { Id = "m0846g-2b05ed43", SupportedBuildIds = ["good"] }, new EngineRuntime { Id = "new" }];
        kept.Builds.Add(new GameBuild { Id = "good" });
        kept.Profiles.Add(new PlayerProfile { Name = "Prueba M0.8.46g", PreferredBuildId = "good", PreferredEngineRuntimeId = "new" });
        RecoveryInstaller.TryInstall(new LauncherStore(Path.Combine(Path.GetTempPath(), "pvz2pc-recovery-test")), kept, AppContext.BaseDirectory);
        Check("the old recovery does not come back at every start", kept.Builds.Count == 1 && kept.Profiles.All(p => p.PreferredEngineRuntimeId == "new"), "recovery");
        Check("the infinite world needs engine M0.9.0 and is off by default", InfiniteWorldMod.SupportsEngine("M0.9.0 (build m0900)") && !InfiniteWorldMod.SupportsEngine("M0.8.99") &&
              InfiniteWorldMod.SupportsBuild(game) && !InfiniteWorldMod.SupportsBuild(new GameBuild()) && !new PlayerProfile().InfiniteWorldEnabled, "gate");
        var on = new System.Text.StringBuilder();
        var off = new System.Text.StringBuilder();
        new GameSettings().AppendEngineSettings(on, false, false, null, "/x", true);
        new GameSettings().AppendEngineSettings(off, false, false, null, "/x");
        Check("the switch says whether the infinite world is seen", on.ToString().Contains("infinite_world = 1") && off.ToString().Contains("infinite_world = 0"), "config");
    }
    finally { try { Directory.Delete(root, true); } catch (IOException) { } }
}

/* 24. With a real builder: the whole world, as the button makes it. */
if (Environment.GetEnvironmentVariable("PVZ2_TEST_WORLD_BUILDER") is string worldBuilder &&
    Environment.GetEnvironmentVariable("PVZ2_TEST_WORLD_OBB") is string worldObb &&
    Environment.GetEnvironmentVariable("PVZ2_TEST_WORLD_OUT") is string worldOut)
{
    string? first = LastWorldMod.FindFirstGame(null, LastWorldMod.ShopFolders());
    Check("this PC's first game is found", first != null, first ?? "null");
    var game = new GameBuild { Id = "real", ObbPath = worldObb };
    string folder = LastWorldMod.FolderFor(worldOut, game);
    var made = LastWorldMod.BuildAsync(worldBuilder, game, first!, folder, new Progress<double>(), default).GetAwaiter().GetResult();
    LastWorldMod.SetMummyMemory(folder, worldObb, true);
    bool on = File.Exists(Path.Combine(folder, LastWorldMod.DataFolder, "levels", "egypt7.rton"));
    LastWorldMod.SetMummyMemory(folder, worldObb, false);
    Check("the button makes the whole world", LastWorldMod.Ready(folder, new FileInfo(worldObb).Length) != null && made.Music, folder);
    Check("Mummy Memory goes in and out of the world's data", on && !File.Exists(Path.Combine(folder, LastWorldMod.DataFolder, "levels", "egypt7.rton")), "egypt7");
}

/* 25. An installer that is not a published one: at the player's own risk, never silently, never called official. */
{
    var results = Enum.GetValues<InstallerTrustStatus>().ToDictionary(s => s, s => new InstallerTrustResult(s, null, "motivo"));
    Check("only an unverified or changed installer can be accepted at one's own risk",
          results.Where(r => r.Value.MayInstallAtOwnRisk).Select(r => r.Key).Order()
              .SequenceEqual(new[] { InstallerTrustStatus.HashMismatch, InstallerTrustStatus.Unverified }.Order()), "a file that is not our installer stays refused");
    Check("accepting the risk never makes it official", !results[InstallerTrustStatus.Unverified].Verified && !results[InstallerTrustStatus.HashMismatch].Verified, "Verified is false");
    Check("a changed official version gets its own, stronger reason",
          results[InstallerTrustStatus.HashMismatch].RiskReason.Contains("manipulado") && results[InstallerTrustStatus.HashMismatch].RiskReason != results[InstallerTrustStatus.Unverified].RiskReason, "reasons differ");
}

/* 28. A REAL installer whose version makes no sense: it reaches the warning, never the automatic update. */
if (Environment.GetEnvironmentVariable("PVZ2_TEST_INSTALLER") is string soundInstaller &&
    UpdatePayloadInspector.TryInspect(soundInstaller, out UpdatePayloadInfo? sound, out _) && sound!.VersionText.Length >= 6)
{
    byte[] bytes = File.ReadAllBytes(soundInstaller);
    byte[] good = System.Text.Encoding.Unicode.GetBytes(sound.VersionText), odd = System.Text.Encoding.Unicode.GetBytes("1.324./2036".PadRight(sound.VersionText.Length, '6')[..sound.VersionText.Length]);
    for (int at = bytes.AsSpan().IndexOf(good); at >= 0; at = bytes.AsSpan().IndexOf(good))
        odd.CopyTo(bytes, at);
    string strange = Path.Combine(Path.GetTempPath(), "pvz2 raro " + Guid.NewGuid().ToString("N") + ".exe");
    File.WriteAllBytes(strange, bytes);
    try
    {
        bool read = UpdatePayloadInspector.TryInspect(strange, out UpdatePayloadInfo? info, out string why);
        Check("an installer with a senseless version is still recognised as ours", read && info!.Kind == UpdatePayloadKind.Installer && info.Version == null, read ? info!.VersionText : why);
        var trust = OfficialInstallerVerifier.VerifyAsync(strange).GetAwaiter().GetResult();
        Check("it goes to the warning screen", !trust.Verified && trust.MayInstallAtOwnRisk, trust.Message);
        string sha = LauncherSelfUpdate.ComputeSha256(strange);
        Check("the automatic update refuses it", !GitHubUpdater.VerifyInstallerFile(strange, sha, out string no, 0, sound.Version) &&
              GitHubUpdater.VerifyInstallerFile(strange, sha, out _), no);
    }
    finally { File.Delete(strange); }
}

/* 27. The warning says which file it is, whatever its name, and which version, when it can be known. */
{
    SemanticVersion.TryParse("1.3.0", out SemanticVersion v130);
    string same = InstallerNaming.Version(@"D:\x\instalador del San Jose Antonio 1.3.0 PvZ native.exe", v130, "1.3.0", "1.3.0");
    string other = InstallerNaming.Version(@"D:\x\PvZ native 9.9.9.exe", v130, "1.3.0", "0.3.15");
    string plain = InstallerNaming.Version(@"D:\x\juego.exe", v130, "1.3.0", "0.3.15");
    string unknown = InstallerNaming.Version(@"D:\x\PvZ native 1.324.exe", null, "1.324./2036", "0.3.15");
    Check("a known version is shown", same.Contains("1.3.0") && same.Contains("la misma") && !same.Contains("OJO") && plain == "Versión: 1.3.0", same);
    Check("a name that says another version is pointed out", other.Contains("9.9.9") && other.Contains("por dentro dice 1.3.0"), other);
    Check("a version that is not one is said so", unknown.Contains("NO SE RECONOCE") && unknown.Contains("1.324./2036"), unknown);
    Check("the whole file name is shown, without hidden characters", InstallerNaming.FileName("D:\\x\\a\u202Eexe.b.exe") == "a?exe.b.exe", "U+202E");
}

/* 26. One click for the original game: nothing of ours is used, and the choices come back. */
{
    var p = new PlayerProfile { WorldKeysEnabled = true, MummyMemoryEnabled = true, LastWorldEnabled = true, InfiniteWorldEnabled = true, EnabledModIds = [BuiltInMods.ModMenuId] };
    bool Any(PlayerProfile q) => q.UsesModMenu || q.UsesWorldKeys || q.UsesMummyMemory || q.UsesLastWorld || q.UsesInfiniteWorld || q.UsesExchange;
    bool All(PlayerProfile q) => q.UsesModMenu && q.UsesWorldKeys && q.UsesMummyMemory && q.UsesLastWorld && q.UsesInfiniteWorld && q.UsesExchange;
    Check("a profile from before keeps its extras", All(p) && !p.PlayOriginal, "PlayOriginal is off by default");
    p.PlayOriginal = true;
    string saved = System.Text.Json.JsonSerializer.Serialize(p);
    var back = System.Text.Json.JsonSerializer.Deserialize<PlayerProfile>(saved)!;
    Check("the original game uses nothing of ours", !Any(p) && !Any(back), "after saving and loading too");
    back.PlayOriginal = false;
    Check("the choices come back with the extras", All(back) && !saved.Contains("UsesModMenu"), "one switch");
    Check("every extra can be found in the settings", new[] { "llaves", "origenes", "mummy", "f8", "gemas", "original" }
        .All(w => SettingsCatalog.Search(w).Any(r => r.CategoryId == "extras")), "search");
}

/* 21. A whole download of a REAL installer is accepted and gets its final name (PVZ2_TEST_INSTALLER, needed
 * before every release): 0.3.8 to 0.3.13 refused each one because of the temporary name. */
if (Environment.GetEnvironmentVariable("PVZ2_TEST_INSTALLER") is not { Length: > 0 } realInstaller)
    Console.WriteLine("SKIP real installer download -- set PVZ2_TEST_INSTALLER");
else
{
    string dir = Path.Combine(Path.GetTempPath(), "pvz2pc-download-test-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(dir);
    try
    {
        bool known = UpdatePayloadInspector.TryInspect(realInstaller, out UpdatePayloadInfo? real, out string why);
        Check("the real installer is recognised", known && real?.Version != null, why);
        string name = GitHubUpdater.ExpectedInstallerAssetName(real!.Version!.Value);
        var candidate = new UpdateCandidate("v" + real.VersionText, real.Version!.Value, name, "", true, "", name,
            GitHubUpdater.OfficialRepoUrl + "/releases/download/v" + real.VersionText + "/" + name,
            new FileInfo(realInstaller).Length, LauncherSelfUpdate.ComputeSha256(realInstaller), "test");
        using var client = new HttpClient(new FileDownloadHandler(realInstaller));
        string got = "";
        try { got = await GitHubUpdater.DownloadAndVerifyInstallerAsync(candidate, dir, null, CancellationToken.None, client); }
        catch (InvalidDataException ex) { got = ex.Message; }
        Check("a whole download is accepted and gets its final name",
              got == Path.Combine(dir, name) && Directory.GetFiles(dir).Length == 1, got);
    }
    finally { try { Directory.Delete(dir, true); } catch (IOException) { } }
}

/* Mummy Memory: levels built from a synthetic RSB, no game data. With
 * PVZ2_TEST_OBB + PVZ2_TEST_MUMMY_REFERENCE (output of tools/build_mummy_memory.py)
 * it also compares the real files byte by byte. */
{
    string root = Path.Combine(Path.GetTempPath(), "pvz2pc-mummy-test-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(root);
    try
    {
        string fakeObb = Path.Combine(root, "fake.obb");
        File.WriteAllBytes(fakeObb, MakeLevelsRsb(["EGYPT7", "EGYPT16", "EGYPT23"]));
        byte[] before = File.ReadAllBytes(fakeObb);
        string outDir = Path.Combine(root, "out");
        MummyMemoryMod.Build(fakeObb, outDir);
        var day16 = Rton.Decode(File.ReadAllBytes(Path.Combine(outDir, "levels", "egypt16.rton")));
        var objects = (List<object>)day16["objects"];
        var header = (Dictionary<string, object>)((Dictionary<string, object>)objects[0])["objdata"];
        var camel = (Dictionary<string, object>)((Dictionary<string, object>)objects[1])["objdata"];
        Check("mummy memory builds the three levels and keeps the level header",
              Directory.GetFiles(Path.Combine(outDir, "levels")).Length == 3 && objects.Count == 4 + 7 &&
              (string)header["Description"] == "Día EGYPT16" && (long)header["LevelNumber"] == 7 &&
              !header.ContainsKey("SunDropper") && (long)camel["CardTypesUsed"] == 4 &&
              (double)camel["CardNoMatchTime"] == 1.5, "objects=" + objects.Count);
        /* The game counts 3, 4 and 6 cards per camel (0x9559b8/0x955a28/0x955a4c) and
         * its tutorial adds 7 more. An odd total leaves a card without a partner: the
         * level could never be won (Day 7 shipped like that until 2026-12-22). */
        foreach (string day in new[] { "egypt7", "egypt16", "egypt23" })
        {
            var level = (List<object>)Rton.Decode(File.ReadAllBytes(Path.Combine(outDir, "levels", day + ".rton")))["objects"];
            Dictionary<string, object> Data(int index) => (Dictionary<string, object>)((Dictionary<string, object>)level[index])["objdata"];
            int cards = (bool)Data(1)["ShowTutorial"] ? 7 : 0;
            for (int i = 4; i < level.Count; i++)
                foreach (Dictionary<string, object> zombie in (List<object>)Data(i)["Zombies"])
                    cards += ((string)zombie["Type"]).Contains("onehump") ? 3 : ((string)zombie["Type"]).Contains("twohump") ? 4 : 6;
            Check("mummy memory " + day + " deals an even number of cards", cards % 2 == 0, "cards=" + cards);
            Check("mummy memory " + day + " has no flag zombie", Data(3).GetValueOrDefault("SuppressFlagZombie") is true, "SuppressFlagZombie");
        }
        Check("mummy memory only reads the OBB", before.AsSpan().SequenceEqual(File.ReadAllBytes(fakeObb)), "unchanged");

        string shortObb = Path.Combine(root, "short.obb");
        File.WriteAllBytes(shortObb, MakeLevelsRsb(["EGYPT7", "EGYPT16"]));
        string missing = "";
        try { MummyMemoryMod.Build(shortObb, Path.Combine(root, "none")); }
        catch (InvalidDataException ex) { missing = ex.Message; }
        Check("mummy memory fails clearly when a level is missing",
              missing.Contains("egypt23") && !Directory.Exists(Path.Combine(root, "none")), missing);

        var values = new Dictionary<string, object>
        {
            ["n"] = -300L, ["d"] = 0.33, ["b"] = true, ["s"] = "Día ñ", ["id"] = "RTID(a@b)", ["zero"] = "RTID(0)",
            ["list"] = new List<object> { 1L, "x", new Dictionary<string, object> { ["k"] = false } }
        };
        var again = Rton.Decode(Rton.Encode(values));
        Check("rton round trip keeps every value",
              System.Text.Json.JsonSerializer.Serialize(values) == System.Text.Json.JsonSerializer.Serialize(again), "7 kinds");
    }
    finally
    {
        Directory.Delete(root, true);
    }

    string reportRoot = Path.Combine(Path.GetTempPath(), "pvz2-report-" + Guid.NewGuid().ToString("N"));
    try
    {
        string Run(string build, string name, string log)
        {
            string run = Path.Combine(reportRoot, "Sessions", "p1", build, "runs", name);
            Directory.CreateDirectory(run);
            File.WriteAllText(Path.Combine(run, "runtime.log"), log);
            File.WriteAllText(Path.Combine(run, "session.json"), "{}");
            File.WriteAllText(Path.Combine(run, "pp.dat"), "save");
            return run;
        }
        for (int i = 1; i <= 4; i++)
            Run(i % 2 == 0 ? "a" : "b", $"2026010{i}T000000000Z-x", "partida " + i);
        string big = Path.Combine(reportRoot, "Sessions", "p1", "a", "runs", "20260104T000000000Z-x", "runtime.log");
        File.WriteAllText(big, "PRINCIPIO" + new string('x', 40 * 1024 * 1024) + "FINAL");
        string report;
        using (new FileStream(big, FileMode.Open, FileAccess.ReadWrite, FileShare.ReadWrite))
            report = SupportReport.Create(Path.Combine(reportRoot, "Sessions"), "p1", reportRoot, new DateTime(2026, 1, 5), "un PC");
        using (var zip = System.IO.Compression.ZipFile.OpenRead(report))
        {
            string[] names = zip.Entries.Select(x => x.FullName).ToArray();
            Check("support report has the last three sessions and no saves",
                  names.Length == 7 && names.Contains("PC.txt") && !names.Any(n => n.Contains("20260101") || n.Contains("pp.dat")), string.Join(", ", names));
            using var reader = new StreamReader(zip.GetEntry("20260104T000000000Z-x/runtime.log")!.Open());
            string text = reader.ReadToEnd();
            Check("support report keeps both ends of a huge log",
                  text.StartsWith("PRINCIPIO") && text.EndsWith("FINAL") && text.Length < 34 * 1024 * 1024, text.Length + " characters");
        }
        string none = "";
        try { SupportReport.Create(Path.Combine(reportRoot, "Sessions"), "p2", reportRoot, DateTime.Now, ""); }
        catch (InvalidDataException ex) { none = ex.Message; }
        Check("support report says when nothing has been played", none.Contains("registro") && Directory.GetFiles(reportRoot).Length == 1, none);
        Check("support report names the PC", SupportReport.DescribePc().Contains("Procesador: ") && SupportReport.DescribePc().Contains("Memoria: "), "processor and memory");
    }
    finally
    {
        Directory.Delete(reportRoot, true);
    }

    Check("mummy memory needs engine M0.8.69 or newer",
          MummyMemoryMod.SupportsEngine("M0.8.69 (build m0869)") && MummyMemoryMod.SupportsEngine("0.3.10-alfa | motor M0.8.70") &&
          !MummyMemoryMod.SupportsEngine("M0.8.68") && !MummyMemoryMod.SupportsEngine("0.9.0-launcher | M0.8.64") &&
          !MummyMemoryMod.SupportsEngine("Versión no declarada") && !MummyMemoryMod.SupportsEngine(null), "version gate");
    Check("mummy memory is only offered for 13.5.2 ARM32",
          MummyMemoryMod.SupportsBuild(new GameBuild { Architecture = "ARM32", PackageName = "com.ea.game.pvz2_row", VersionCode = 1064 }) &&
          !MummyMemoryMod.SupportsBuild(new GameBuild { Architecture = "ARM32", PackageName = "com.ea.game.pvz2_row", VersionCode = 563 }) &&
          !MummyMemoryMod.SupportsBuild(null), "build gate");
    var mummyOn = new StringBuilder();
    var mummyOff = new StringBuilder();
    new GameSettings().AppendEngineSettings(mummyOn, false, false, null, "/session/MummyMemory");
    new GameSettings().AppendEngineSettings(mummyOff, false, false);
    Check("mummy memory reaches config.ini only when it is on",
          mummyOn.ToString().Contains("hotpackage_overlay = /session/MummyMemory") &&
          !mummyOff.ToString().Contains("hotpackage_overlay") && !new PlayerProfile().MummyMemoryEnabled, "off by default");

    string? realObb = Environment.GetEnvironmentVariable("PVZ2_TEST_OBB");
    string? reference = Environment.GetEnvironmentVariable("PVZ2_TEST_MUMMY_REFERENCE");
    if (realObb != null && reference != null)
    {
        string realOut = Path.Combine(Path.GetTempPath(), "pvz2pc-mummy-real-" + Guid.NewGuid().ToString("N"));
        try
        {
            MummyMemoryMod.Build(realObb, realOut);
            foreach (string level in new[] { "egypt7", "egypt16", "egypt23" })
                Check("real OBB: " + level + " equals the Python tool output",
                      File.ReadAllBytes(Path.Combine(realOut, "levels", level + ".rton")).AsSpan().SequenceEqual(
                          File.ReadAllBytes(Path.Combine(reference, "levels", level + ".rton"))), "byte by byte");
        }
        finally
        {
            if (Directory.Exists(realOut))
                Directory.Delete(realOut, true);
        }
    }
}

/* Smallest RSB the reader accepts: one packet with a zlib part and a name trie. */
static byte[] MakeLevelsRsb(string[] names)
{
    var part = new MemoryStream();
    var trie = new MemoryStream();
    var tw = new BinaryWriter(trie);
    var ends = new List<(int Offset, int Length)>();
    foreach (string name in names)
    {
        byte[] level = Rton.Encode(new Dictionary<string, object>
        {
            ["objects"] = new List<object>
            {
                new Dictionary<string, object>
                {
                    ["objclass"] = "LevelDefinition",
                    ["objdata"] = new Dictionary<string, object>
                    {
                        ["Description"] = "Día " + name, ["LevelNumber"] = 7L, ["SunDropper"] = "RTID(x@y)"
                    }
                }
            }
        });
        ends.Add(((int)part.Length, level.Length));
        part.Write(level);
    }
    /* Every name spelled in full; the first letter of each links to the next. */
    var starts = new List<long>();
    for (int i = 0; i < names.Length; i++)
    {
        starts.Add(trie.Length);
        foreach (char ch in "PACKAGES\\LEVELS\\" + names[i] + ".RTON")
            tw.Write((uint)ch);
        tw.Write(0u);
        tw.Write(0u);
        tw.Write(ends[i].Offset);
        tw.Write(ends[i].Length);
    }
    byte[] list = trie.ToArray();
    for (int i = 0; i + 1 < starts.Count; i++)
        BitConverter.GetBytes((uint)'P' | (uint)(starts[i + 1] / 4) << 8).CopyTo(list, (int)starts[i]);

    var packed = new MemoryStream();
    using (var z = new System.IO.Compression.ZLibStream(packed, System.IO.Compression.CompressionLevel.Fastest, true))
        z.Write(part.ToArray());
    const int infoAt = 0x40, stride = 0xCC, rsgAt = infoAt + stride;
    var file = new byte[rsgAt + 0x60 + list.Length + (int)packed.Length];
    void Put(int at, int value) => BitConverter.GetBytes(value).CopyTo(file, at);
    Encoding.ASCII.GetBytes("1bsr").CopyTo(file, 0);
    Put(0x28, 1); Put(0x2C, infoAt); Put(0x30, stride);
    Put(infoAt + 0x80, rsgAt);
    Encoding.ASCII.GetBytes("pgsr").CopyTo(file, rsgAt);
    Put(rsgAt + 0x18, 0x60 + list.Length); Put(rsgAt + 0x1C, (int)part.Length); Put(rsgAt + 0x20, (int)packed.Length);
    Put(rsgAt + 0x48, list.Length); Put(rsgAt + 0x4C, 0x60);
    list.CopyTo(file, rsgAt + 0x60);
    packed.ToArray().CopyTo(file, rsgAt + 0x60 + list.Length);
    return file;
}

Console.WriteLine(Environment.ExitCode == 0 ? "ALL PASS" : "FAILURES");

sealed class InterruptedDownloadStream : Stream
{
    private readonly int _failAfter;
    private int _sent;
    public InterruptedDownloadStream(int failAfter) { _failAfter = failAfter; }
    public override bool CanRead => true;
    public override bool CanSeek => false;
    public override bool CanWrite => false;
    public override long Length => throw new NotSupportedException();
    public override long Position { get => throw new NotSupportedException(); set => throw new NotSupportedException(); }
    public override void Flush() { }
    public override int Read(byte[] buffer, int offset, int count) => throw new NotSupportedException();
    public override long Seek(long offset, SeekOrigin origin) => throw new NotSupportedException();
    public override void SetLength(long value) => throw new NotSupportedException();
    public override void Write(byte[] buffer, int offset, int count) => throw new NotSupportedException();
    public override ValueTask<int> ReadAsync(Memory<byte> buffer, CancellationToken cancellationToken = default)
    {
        if (_sent >= _failAfter)
            return ValueTask.FromException<int>(new OperationCanceledException("simulated cancel"));
        int n = Math.Min(buffer.Length, _failAfter - _sent);
        buffer.Span[..n].Clear();
        _sent += n;
        return ValueTask.FromResult(n);
    }
}

sealed class FileDownloadHandler(string path) : HttpMessageHandler
{
    protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancellationToken) =>
        Task.FromResult(new HttpResponseMessage(System.Net.HttpStatusCode.OK) { Content = new StreamContent(File.OpenRead(path)) });
}

sealed class InterruptedDownloadHandler : HttpMessageHandler
{
    private readonly Stream _stream;
    public InterruptedDownloadHandler(Stream stream) { _stream = stream; }
    protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancellationToken)
    {
        var response = new HttpResponseMessage(System.Net.HttpStatusCode.OK)
        {
            Content = new StreamContent(_stream)
        };
        response.Content.Headers.ContentLength = 2_000_000;
        return Task.FromResult(response);
    }
}