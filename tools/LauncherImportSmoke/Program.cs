using System.IO.Compression;
using System.Text;
using Pvz2Pc.Launcher;

static void Require(bool value, string message)
{
    if (!value) throw new InvalidOperationException(message);
}

string root = Path.Combine(Path.GetTempPath(), "Pvz2LauncherSmoke-" + Guid.NewGuid().ToString("N"));
string packageDir = Path.Combine(root, "input");
string versionsDir = Path.Combine(root, "versions");
Directory.CreateDirectory(packageDir);
Directory.CreateDirectory(versionsDir);

try
{
    const string packageName = "com.ea.game.pvz2_row";
    const uint versionCode = 1064;
    string expectedObbName = $"main.{versionCode}.{packageName}.obb";
    string manifest = """
        <?xml version="1.0" encoding="utf-8"?>
        <manifest xmlns:android="http://schemas.android.com/apk/res/android"
                  package="com.ea.game.pvz2_row"
                  android:versionCode="1064"
                  android:versionName="13.5.2">
          <application />
        </manifest>
        """;

    byte[] elf = new byte[64];
    elf[0] = 0x7f; elf[1] = (byte)'E'; elf[2] = (byte)'L'; elf[3] = (byte)'F';
    elf[4] = 1; elf[5] = 1;
    elf[16] = 3; elf[17] = 0; // ET_DYN
    elf[18] = 40; elf[19] = 0; // EM_ARM

    string innerApk = Path.Combine(packageDir, "base.apk");
    using (var apk = ZipFile.Open(innerApk, ZipArchiveMode.Create))
    {
        var manifestEntry = apk.CreateEntry("AndroidManifest.xml");
        await using (var stream = manifestEntry.Open())
        await using (var writer = new StreamWriter(stream, new UTF8Encoding(false)))
            await writer.WriteAsync(manifest);

        var soEntry = apk.CreateEntry("lib/armeabi-v7a/libPVZ2.so");
        await using (var stream = soEntry.Open())
            await stream.WriteAsync(elf);
    }

    string xapk = Path.Combine(packageDir, "fixture.xapk");
    using (var bundle = ZipFile.Open(xapk, ZipArchiveMode.Create))
    {
        bundle.CreateEntryFromFile(innerApk, "base.apk");
        var obb = bundle.CreateEntry("Android/obb/" + expectedObbName);
        await using var stream = obb.Open();
        await stream.WriteAsync(Encoding.ASCII.GetBytes("SYNTHETIC-OBB-FIXTURE"));
    }

    var expected = new CatalogVersion(
        "13.5.2", versionCode, packageName, "fixture", "fixture",
        "https://example.invalid/", "not playable", "Synthetic test only");

    var imported = await PackageArchiveImporter.ImportAsync(xapk, versionsDir, expected);
    Require(imported.PackageName == packageName, "package name was not parsed");
    Require(imported.VersionCode == versionCode, "versionCode was not parsed");
    Require(imported.Architecture == "ARM32", "ARM32 architecture was not detected");
    Require(File.Exists(imported.SoPath) && File.Exists(imported.ObbPath), "imported files are missing");
    Require(imported.SoLength == elf.Length, "library length mismatch");

    var secondImport = await PackageArchiveImporter.ImportAsync(xapk, versionsDir, expected);
    Require(secondImport.BuildKey == imported.BuildKey, "same package was not deduplicated");
    Require(Directory.GetDirectories(versionsDir).Length == 1, "duplicate content created another installation");

    var wrongHashExpected = expected with { ExpectedPackageSha256 = new string('0', 64) };
    bool wrongHashRejected = false;
    try
    {
        await PackageArchiveImporter.ImportAsync(xapk, versionsDir, wrongHashExpected);
    }
    catch (InvalidDataException)
    {
        wrongHashRejected = true;
    }
    Require(wrongHashRejected, "published package SHA-256 mismatch was not rejected");
    Require(Directory.GetDirectories(versionsDir).Length == 1, "failed hash check left a staging directory");

    // Standalone APK + exact-named external OBB should deduplicate to the same build.
    string standaloneObb = Path.Combine(packageDir, expectedObbName);
    File.WriteAllBytes(standaloneObb, Encoding.ASCII.GetBytes("SYNTHETIC-OBB-FIXTURE"));
    var directApkImport = await PackageArchiveImporter.ImportAsync(innerApk, versionsDir, expected, standaloneObb);
    Require(directApkImport.BuildKey == imported.BuildKey, "standalone APK did not reuse the installed content");

    Console.WriteLine("PASS: XAPK manifest/package/versionCode inspection");
    Console.WriteLine("PASS: ARM32 libPVZ2.so extraction and ELF validation");
    Console.WriteLine("PASS: matching OBB extraction");
    Console.WriteLine("PASS: duplicate package deduplication");
    Console.WriteLine("PASS: standalone APK + external OBB import");
    Console.WriteLine("PASS: only one shared build directory created");
    Console.WriteLine("NOTE: all assets were synthetic fixtures; this does not test the real game.");
    return 0;
}
finally
{
    try { Directory.Delete(root, recursive: true); } catch { }
}
