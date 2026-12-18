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

/* 1. A saved value that matches no preset must not borrow a preset name. */
var custom = new GameSettings { FpsLimit = 144, PerformanceProfile = "Alto" };
custom.Normalize();
Check("custom values are labelled Personalizado",
      custom.MatchingProfile() == GameSettings.CustomProfile, "MatchingProfile=" + custom.MatchingProfile());

/* 2. That label must survive a reload, or the UI shows a preset that does nothing. */
custom.PerformanceProfile = custom.MatchingProfile();
custom.Normalize();
Check("Personalizado survives Normalize",
      custom.PerformanceProfile == GameSettings.CustomProfile, "PerformanceProfile=" + custom.PerformanceProfile);

/* 3. Choosing a preset afterwards restores its values. */
custom.ApplyPerformanceProfile("Alto");
Check("Alto restores 60 FPS",
      custom.FpsLimit == 60 && custom.MatchingProfile() == "Alto",
      "fps=" + custom.FpsLimit + " matching=" + custom.MatchingProfile());

/* 4. Ultra and Alto must not be the same values again. */
var ultra = new GameSettings(); ultra.ApplyPerformanceProfile("Ultra");
var alto = new GameSettings(); alto.ApplyPerformanceProfile("Alto");
Check("Ultra differs from Alto", ultra.FpsLimit != alto.FpsLimit,
      "ultra fps=" + ultra.FpsLimit + " alto fps=" + alto.FpsLimit);

/* 5. Every preset round-trips through its own label. */
foreach (string p in GameSettings.AllowedProfiles)
{
    var probe = new GameSettings();
    probe.ApplyPerformanceProfile(p);
    probe.Normalize();
    Check("preset " + p, probe.MatchingProfile() == p, "matching=" + probe.MatchingProfile());
}

/* 6. An unsupported fps falls back to 60 instead of an invalid cap. */
var bad = new GameSettings { FpsLimit = 999 };
bad.Normalize();
Check("invalid fps falls back to 60", bad.FpsLimit == 60, "fps=" + bad.FpsLimit);

/* 7. Half a window size is rejected as a pair. */
var half = new GameSettings { WindowWidth = 1280, WindowHeight = 0 };
half.Normalize();
Check("half a window size is dropped", half.WindowWidth == 0 && half.WindowHeight == 0,
      half.WindowWidth + "x" + half.WindowHeight);

/* 8. The saved shape of the live launcher must stay readable. */
var live = new GameSettings
{
    FpsLimit = 120, VSync = true, Maximized = true, Fullscreen = false,
    WindowWidth = 0, WindowHeight = 0, MaximizeAfterBoot = false, PerformanceProfile = "Alto"
};
live.Normalize();
Check("live state maps to Ultra", live.MatchingProfile() == "Ultra", "matching=" + live.MatchingProfile());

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
Check("profitable round trip is reset to defaults",
      profitable.ExchangeCoinCost == 1000 && profitable.ExchangeGemGain == 10 &&
      profitable.ExchangeGemCost == 10 && profitable.ExchangeCoinGain == 800, "rates reset");
var zeroRate = new GameSettings { ExchangeGemCost = 0 };
zeroRate.Normalize();
Check("zero exchange rate is reset", zeroRate.ExchangeGemCost == 10, "gemCost=" + zeroRate.ExchangeGemCost);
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

/* M0.8.56: the play recorder copies each rewritten save and archives log.log. */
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
    string? archived = PlaySessionRecorder.ArchiveEventLog(runtimeDir, session, start);
    string[] copies = Directory.GetFiles(Path.Combine(session, "guardados"), "*_pp.dat");
    bool hasStart = copies.Any(c => File.ReadAllText(c) == "v1");
    bool hasChange = copies.Any(c => File.ReadAllText(c) == "v2-longer");
    Check("recorder snapshots the start and each rewrite of pp.dat", hasStart && hasChange, "copies=" + copies.Length);
    Check("recorder archives log.log into the session", archived != null && File.Exists(Path.Combine(session, "log.log")), archived ?? "null");
    File.WriteAllText(Path.Combine(session, "log.log"),
        "# identity: x\n" +
        "2026-12-18T08:47:26.752431400Z +184.714320000s f=9140 t=1 GAME object_sound : seq=1 name=\"Play_Plant\" object=Plant\n" +
        "2026-12-18T08:47:26.752431400Z +184.714320000s f=9140 t=1 JAVA call : seq=2 noise\n" +
        "2026-12-18T08:47:26.752431400Z +184.714320000s f=9140 t=1 INPUT deliver : seq=3 x=1 y=2\n");
    string? diary = PlaySessionRecorder.WriteGameDiary(session);
    string diaryText = diary != null ? File.ReadAllText(diary) : "";
    Check("game diary keeps GAME and INPUT and drops engine noise",
          diaryText.Contains("Play_Plant") && diaryText.Contains("INPUT deliver") && !diaryText.Contains("noise"),
          diary ?? "null");
    try { Directory.Delete(root, true); } catch (IOException) { }
}

Console.WriteLine(Environment.ExitCode == 0 ? "ALL PASS" : "FAILURES");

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
