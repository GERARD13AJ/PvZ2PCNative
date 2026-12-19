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
        Check("self-update script waits for the exact process id", script.Contains("PID=12345") && script.Contains("find \" %PID% \""), "pid");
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
    Check("installer update script backs up Launcher, waits exact PID, installs with --abrir and rolls back on error",
        instScript.Contains("PID=4242") && instScript.Contains("find \" %PID% \"") &&
        instScript.Contains("Launcher.bak") && instScript.Contains("--instalar-en \"%PKG%\" --abrir") &&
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
              state.Profiles[0].PreferredEngineRuntimeId == rt.Id,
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

Console.WriteLine(Environment.ExitCode == 0 ? "ALL PASS" : "FAILURES");
