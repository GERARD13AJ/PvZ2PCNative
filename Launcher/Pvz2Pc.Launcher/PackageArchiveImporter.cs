using System.IO.Compression;
using System.IO;
using System.Security.Cryptography;
using System.Text;

namespace Pvz2Pc.Launcher;

public sealed record PackageImportResult(
    string PackageName,
    string VersionName,
    uint VersionCode,
    uint? VersionCodeMajor,
    string Architecture,
    string SoPath,
    string ObbPath,
    string SoSha256,
    string ObbSha256,
    string ArchiveSha256,
    long SoLength,
    long ObbLength,
    string BuildKey,
    IReadOnlyList<ElfDependencyFile> NativeLibraries)
{
    public ulong CombinedVersionCode =>
        ((ulong)(VersionCodeMajor ?? 0) << 32) | VersionCode;
}

public static class PackageArchiveImporter
{
    private const long MaximumArchiveBytes = 4L * 1024 * 1024 * 1024;
    private const long MaximumApkBytes = 768L * 1024 * 1024;
    private const long MaximumObbBytes = 3L * 1024 * 1024 * 1024;
    private const long MaximumNativeLibrariesBytes = 1024L * 1024 * 1024;
    private const long MaximumSingleNativeLibraryBytes = 512L * 1024 * 1024;
    private const int MaximumManifestBytes = 16 * 1024 * 1024;

    public static async Task<PackageImportResult> ImportAsync(
        string packagePath,
        string versionsDirectory,
        CatalogVersion? expected = null,
        string? externalObbPath = null,
        CancellationToken cancellationToken = default)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(packagePath);
        ArgumentException.ThrowIfNullOrWhiteSpace(versionsDirectory);

        string fullPackagePath = Path.GetFullPath(packagePath);
        if (!File.Exists(fullPackagePath))
            throw new FileNotFoundException("No se encuentra el paquete seleccionado.", fullPackagePath);

        var packageInfo = new FileInfo(fullPackagePath);
        if (packageInfo.Length <= 0 || packageInfo.Length > MaximumArchiveBytes)
            throw new InvalidDataException("El paquete está vacío o supera el límite de 4 GiB.");

        string extension = Path.GetExtension(fullPackagePath).ToLowerInvariant();
        if (extension is not ".apk" and not ".xapk" and not ".apkm" and not ".zip")
            throw new InvalidDataException("Formato no admitido. Selecciona un APK, XAPK o APKM.");

        Directory.CreateDirectory(versionsDirectory);
        string staging = Path.Combine(versionsDirectory, ".import-" + Guid.NewGuid().ToString("N"));
        string candidates = Path.Combine(staging, "native-candidates");
        string stagedNative = Path.Combine(staging, "native");
        string stagedObb = Path.Combine(staging, "main.obb");
        Directory.CreateDirectory(candidates);
        Directory.CreateDirectory(stagedNative);

        try
        {
            cancellationToken.ThrowIfCancellationRequested();
            AndroidPackageMetadata? metadata = null;
            long nativeBytes = 0;
            string? obbEntryName = null;

            using (var outer = ZipFile.OpenRead(fullPackagePath))
            {
                if (extension == ".apk")
                {
                    metadata = await ReadMetadataAsync(outer, cancellationToken);
                    ValidateExpectedPackage(metadata, expected);
                    nativeBytes = await CollectNativeLibrariesAsync(outer, candidates, nativeBytes, cancellationToken);
                }
                else
                {
                    var apkEntries = outer.Entries
                        .Where(e => e.FullName.EndsWith(".apk", StringComparison.OrdinalIgnoreCase))
                        .OrderBy(e => e.FullName.Contains("base.apk", StringComparison.OrdinalIgnoreCase) ? 0 : 1)
                        .ToList();

                    foreach (var apkEntry in apkEntries)
                    {
                        cancellationToken.ThrowIfCancellationRequested();
                        if (apkEntry.Length <= 0 || apkEntry.Length > MaximumApkBytes)
                            continue;

                        string stagedApk = Path.Combine(staging, "candidate-" + Guid.NewGuid().ToString("N") + ".apk");
                        try
                        {
                            await CopyEntryToFileAsync(apkEntry, stagedApk, MaximumApkBytes, cancellationToken);
                            using var apk = ZipFile.OpenRead(stagedApk);
                            AndroidPackageMetadata candidateMetadata;
                            try
                            {
                                candidateMetadata = await ReadMetadataAsync(apk, cancellationToken);
                            }
                            catch (InvalidDataException) when (metadata != null)
                            {
                                // Ignore a non-base/config split with no readable package manifest.
                                continue;
                            }
                            ValidateExpectedPackage(candidateMetadata, expected);

                            if (metadata != null && !SamePackageVersion(metadata, candidateMetadata))
                                continue;
                            metadata ??= candidateMetadata;

                            // Do not swallow malformed ELF files or conflicting libraries in a matching split.
                            nativeBytes = await CollectNativeLibrariesAsync(apk, candidates, nativeBytes, cancellationToken);
                        }
                        finally
                        {
                            try { File.Delete(stagedApk); } catch { }
                        }
                    }
                }

                if (metadata == null)
                    throw new InvalidDataException("No se ha encontrado un APK base con AndroidManifest.xml válido.");

                List<ZipArchiveEntry> obbEntries = extension == ".apk"
                    ? []
                    : outer.Entries.Where(e => e.FullName.EndsWith(".obb", StringComparison.OrdinalIgnoreCase)).ToList();
                string expectedObbName = $"main.{metadata.CombinedVersionCode}.{metadata.PackageName}.obb";
                var matchingObb = obbEntries.FirstOrDefault(e =>
                    string.Equals(Path.GetFileName(e.FullName), expectedObbName, StringComparison.OrdinalIgnoreCase));

                if (matchingObb != null)
                {
                    if (matchingObb.Length <= 0 || matchingObb.Length > MaximumObbBytes)
                        throw new InvalidDataException("El OBB está vacío o supera el límite de 3 GiB.");
                    await CopyEntryToFileAsync(matchingObb, stagedObb, MaximumObbBytes, cancellationToken);
                    obbEntryName = Path.GetFileName(matchingObb.FullName);
                }
                else if (obbEntries.Count > 0)
                {
                    throw new InvalidDataException(
                        "El paquete incluye un OBB, pero su nombre no coincide con el manifest: " + expectedObbName);
                }
            }

            if (metadata == null)
                throw new InvalidDataException("No se ha podido leer el manifest del paquete.");
            ValidateExpectedPackage(metadata, expected);

            if (!File.Exists(stagedObb))
            {
                if (string.IsNullOrWhiteSpace(externalObbPath) || !File.Exists(externalObbPath))
                    throw new InvalidDataException(
                        "Este APK no incluye el archivo de datos OBB. Selecciona el OBB correspondiente o usa el paquete completo.");

                string expectedObbName = $"main.{metadata.CombinedVersionCode}.{metadata.PackageName}.obb";
                string actualObbName = Path.GetFileName(externalObbPath);
                if (!string.Equals(actualObbName, expectedObbName, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("El OBB seleccionado no corresponde al package/versionCode. Se esperaba: " + expectedObbName);

                var externalInfo = new FileInfo(externalObbPath);
                if (externalInfo.Length <= 0 || externalInfo.Length > MaximumObbBytes)
                    throw new InvalidDataException("El OBB seleccionado está vacío o supera el límite de 3 GiB.");
                File.Copy(externalObbPath, stagedObb, false);
                obbEntryName = actualObbName;
            }

            string architecture;
            string candidateArm32 = Path.Combine(candidates, "ARM32");
            string candidateArm64 = Path.Combine(candidates, "ARM64");
            if (File.Exists(Path.Combine(candidateArm32, "libPVZ2.so")))
                architecture = "ARM32";
            else if (File.Exists(Path.Combine(candidateArm64, "libPVZ2.so")))
                architecture = "ARM64";
            else
                throw new InvalidDataException("No se ha encontrado libPVZ2.so ARM32 ni ARM64 en los APK del paquete.");

            string selectedCandidates = architecture == "ARM32" ? candidateArm32 : candidateArm64;
            foreach (string library in Directory.GetFiles(selectedCandidates, "*.so", SearchOption.TopDirectoryOnly))
            {
                cancellationToken.ThrowIfCancellationRequested();
                string name = Path.GetFileName(library);
                ElfBinaryInfo info = ElfDependencyInspector.Inspect(library);
                if (!string.Equals(info.Architecture, architecture, StringComparison.Ordinal))
                    throw new InvalidDataException($"La biblioteca «{name}» tiene arquitectura {info.Architecture}; se esperaba {architecture}.");
                File.Copy(library, Path.Combine(stagedNative, name), false);
            }

            string stagedSo = Path.Combine(stagedNative, "libPVZ2.so");
            var dependencyReport = await ElfDependencyInspector.ResolveClosureAsync(stagedSo, null, cancellationToken);
            var requiredNames = dependencyReport.PackagedLibraries.Select(x => x.Name)
                .Append("libPVZ2.so").ToHashSet(StringComparer.Ordinal);
            foreach (string file in Directory.GetFiles(stagedNative, "*.so", SearchOption.TopDirectoryOnly))
            {
                if (!requiredNames.Contains(Path.GetFileName(file)))
                    File.Delete(file);
            }

            string soHash = await HashFileAsync(stagedSo, cancellationToken);
            string obbHash = await HashFileAsync(stagedObb, cancellationToken);
            string archiveHash = await HashFileAsync(fullPackagePath, cancellationToken);

            if (expected != null && !string.IsNullOrWhiteSpace(expected.ExpectedPackageSha256) &&
                !string.Equals(archiveHash, expected.ExpectedPackageSha256, StringComparison.OrdinalIgnoreCase))
            {
                throw new InvalidDataException(
                    "El SHA-256 del archivo contenedor (APK/XAPK/APKM) no coincide con el publicado en el catálogo. Este hash es distinto del de libPVZ2.so y del OBB. No se instalará esta descarga del catálogo; si has elegido un archivo local, impórtalo manualmente para validar su package, versión y hashes de contenido.");
            }

            if (expected != null && expected.PinsContent &&
                (!string.Equals(soHash, expected.ExpectedSoSha256.Trim(), StringComparison.OrdinalIgnoreCase) ||
                 !string.Equals(obbHash, expected.ExpectedObbSha256.Trim(), StringComparison.OrdinalIgnoreCase)))
            {
                throw new InvalidDataException(
                    "libPVZ2.so u OBB distintos de la copia probada de PvZ 2 " + expected.Version +
                    " (catálogo: so " + expected.ExpectedSoSha256[..12] + "…, obb " + expected.ExpectedObbSha256[..12] +
                    "…; archivo: so " + soHash[..12] + "…, obb " + obbHash[..12] + "…). No se instala.");
            }

            string dependencyIdentity = string.Join("\n", dependencyReport.PackagedLibraries
                .OrderBy(x => x.Name, StringComparer.Ordinal)
                .Select(x => x.Name + ":" + x.Sha256));
            string identity = string.Join("\n", metadata.PackageName, metadata.CombinedVersionCode,
                architecture, soHash, obbHash, dependencyIdentity);
            string buildKey = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(identity))).ToLowerInvariant();

            string finalDirectory = Path.Combine(versionsDirectory, buildKey);
            string finalNative = Path.Combine(finalDirectory, "native");
            string finalSo = Path.Combine(finalNative, "libPVZ2.so");
            string finalObb = Path.Combine(finalDirectory, Path.GetFileName(obbEntryName ?? "main.obb"));

            if (Directory.Exists(finalDirectory))
            {
                await VerifyExistingInstallAsync(finalSo, finalObb, stagedSo, stagedObb,
                    dependencyReport.PackagedLibraries, cancellationToken);
                var existing = CreateResult(metadata, architecture, finalSo, finalObb, soHash, obbHash,
                    archiveHash, buildKey, dependencyReport.PackagedLibraries);
                Directory.Delete(staging, recursive: true);
                return existing;
            }

            Directory.Delete(candidates, recursive: true);
            string canonicalObb = Path.Combine(staging, Path.GetFileName(finalObb));
            if (!string.Equals(stagedObb, canonicalObb, StringComparison.OrdinalIgnoreCase))
                File.Move(stagedObb, canonicalObb);

            Directory.Move(staging, finalDirectory);
            return new PackageImportResult(
                metadata.PackageName,
                metadata.VersionName ?? metadata.VersionCode.ToString(),
                metadata.VersionCode,
                metadata.VersionCodeMajor,
                architecture,
                finalSo,
                finalObb,
                soHash,
                obbHash,
                archiveHash,
                new FileInfo(finalSo).Length,
                new FileInfo(finalObb).Length, /* staging was moved: read the installed copy */
                buildKey,
                dependencyReport.PackagedLibraries);
        }
        catch
        {
            try
            {
                if (Directory.Exists(staging))
                    Directory.Delete(staging, recursive: true);
            }
            catch { }
            throw;
        }
    }

    private static async Task<long> CollectNativeLibrariesAsync(
        ZipArchive apk,
        string candidatesDirectory,
        long totalBytes,
        CancellationToken cancellationToken)
    {
        foreach (ZipArchiveEntry entry in apk.Entries)
        {
            string normalized = entry.FullName.Replace('\\', '/');
            string? architecture = normalized.StartsWith("lib/armeabi-v7a/", StringComparison.Ordinal)
                ? "ARM32"
                : normalized.StartsWith("lib/arm64-v8a/", StringComparison.Ordinal) ? "ARM64" : null;
            if (architecture == null || !normalized.EndsWith(".so", StringComparison.OrdinalIgnoreCase))
                continue;

            cancellationToken.ThrowIfCancellationRequested();
            string name = Path.GetFileName(normalized);
            if (name.Length == 0 || name != Path.GetFileName(name))
                throw new InvalidDataException("El paquete contiene un nombre de biblioteca nativa no válido.");
            if (entry.Length <= 0 || entry.Length > MaximumSingleNativeLibraryBytes)
                throw new InvalidDataException($"La biblioteca nativa «{name}» está vacía o supera 512 MiB.");

            string architectureDirectory = Path.Combine(candidatesDirectory, architecture);
            Directory.CreateDirectory(architectureDirectory);
            string destination = Path.Combine(architectureDirectory, name);
            if (File.Exists(destination))
            {
                string duplicate = destination + ".duplicate-" + Guid.NewGuid().ToString("N");
                try
                {
                    await CopyEntryToFileAsync(entry, duplicate, MaximumSingleNativeLibraryBytes, cancellationToken);
                    string firstHash = await HashFileAsync(destination, cancellationToken);
                    string duplicateHash = await HashFileAsync(duplicate, cancellationToken);
                    if (!string.Equals(firstHash, duplicateHash, StringComparison.OrdinalIgnoreCase))
                        throw new InvalidDataException($"El paquete contiene dos bibliotecas «{name}» diferentes para {architecture}.");
                }
                finally
                {
                    try { File.Delete(duplicate); } catch { }
                }
                continue;
            }

            totalBytes = checked(totalBytes + entry.Length);
            if (totalBytes > MaximumNativeLibrariesBytes)
                throw new InvalidDataException("Las bibliotecas nativas del paquete superan 1 GiB.");
            await CopyEntryToFileAsync(entry, destination, MaximumSingleNativeLibraryBytes, cancellationToken);
        }
        return totalBytes;
    }

    private static async Task VerifyExistingInstallAsync(
        string finalSo,
        string finalObb,
        string stagedSo,
        string stagedObb,
        IReadOnlyList<ElfDependencyFile> dependencies,
        CancellationToken cancellationToken)
    {
        if (!File.Exists(finalSo) || !File.Exists(finalObb) ||
            !string.Equals(await HashFileAsync(finalSo, cancellationToken), await HashFileAsync(stagedSo, cancellationToken), StringComparison.OrdinalIgnoreCase) ||
            !string.Equals(await HashFileAsync(finalObb, cancellationToken), await HashFileAsync(stagedObb, cancellationToken), StringComparison.OrdinalIgnoreCase))
            throw new IOException("Ya existe una carpeta con este identificador, pero sus archivos principales no coinciden. No se ha sobrescrito.");

        string finalNative = Path.GetDirectoryName(finalSo)!;
        foreach (ElfDependencyFile dependency in dependencies)
        {
            string path = Path.Combine(finalNative, dependency.Name);
            if (!File.Exists(path) || !string.Equals(await HashFileAsync(path, cancellationToken), dependency.Sha256, StringComparison.OrdinalIgnoreCase))
                throw new IOException($"La instalación existente no contiene la dependencia verificada «{dependency.Name}». No se ha sobrescrito.");
        }
    }

    private static PackageImportResult CreateResult(
        AndroidPackageMetadata metadata,
        string architecture,
        string soPath,
        string obbPath,
        string soHash,
        string obbHash,
        string archiveHash,
        string buildKey,
        IReadOnlyList<ElfDependencyFile> dependencies)
    {
        var soInfo = new FileInfo(soPath);
        var obbInfo = new FileInfo(obbPath);
        return new PackageImportResult(
            metadata.PackageName,
            metadata.VersionName ?? metadata.VersionCode.ToString(),
            metadata.VersionCode,
            metadata.VersionCodeMajor,
            architecture,
            soPath,
            obbPath,
            soHash,
            obbHash,
            archiveHash,
            soInfo.Length,
            obbInfo.Length,
            buildKey,
            dependencies);
    }

    private static void ValidateExpectedPackage(AndroidPackageMetadata metadata, CatalogVersion? expected)
    {
        if (expected != null && !string.Equals(metadata.PackageName, expected.PackageName, StringComparison.Ordinal))
            throw new InvalidDataException("El identificador package del APK no coincide con la versión seleccionada.");
        if (expected != null && metadata.VersionCode != expected.VersionCode)
            throw new InvalidDataException($"VersionCode inesperado: se esperaba {expected.VersionCode} y el archivo contiene {metadata.VersionCode}.");
    }

    private static bool SamePackageVersion(AndroidPackageMetadata left, AndroidPackageMetadata right) =>
        string.Equals(left.PackageName, right.PackageName, StringComparison.Ordinal) &&
        left.CombinedVersionCode == right.CombinedVersionCode;

    private static async Task<AndroidPackageMetadata> ReadMetadataAsync(
        ZipArchive apk,
        CancellationToken cancellationToken)
    {
        var manifest = apk.GetEntry("AndroidManifest.xml")
            ?? throw new InvalidDataException("El APK no contiene AndroidManifest.xml.");
        if (manifest.Length <= 0 || manifest.Length > MaximumManifestBytes)
            throw new InvalidDataException("AndroidManifest.xml está vacío o supera 16 MiB.");

        await using var stream = manifest.Open();
        using var memory = new MemoryStream((int)manifest.Length);
        await stream.CopyToAsync(memory, cancellationToken);
        return AndroidManifestReader.Parse(memory.ToArray());
    }

    private static async Task CopyEntryToFileAsync(
        ZipArchiveEntry entry,
        string destination,
        long maximumBytes,
        CancellationToken cancellationToken)
    {
        if (entry.Length < 0 || entry.Length > maximumBytes)
            throw new InvalidDataException("Una entrada del paquete supera el tamaño máximo admitido.");

        await using var input = entry.Open();
        await using var output = new FileStream(
            destination, FileMode.CreateNew, FileAccess.Write, FileShare.None, 1024 * 1024,
            FileOptions.Asynchronous | FileOptions.SequentialScan);

        byte[] buffer = new byte[1024 * 1024];
        long total = 0;
        while (true)
        {
            int read = await input.ReadAsync(buffer, cancellationToken);
            if (read == 0)
                break;
            total = checked(total + read);
            if (total > maximumBytes)
                throw new InvalidDataException("Una entrada descomprimida supera el límite de tamaño.");
            await output.WriteAsync(buffer.AsMemory(0, read), cancellationToken);
        }

        if (total != entry.Length)
            throw new InvalidDataException("La longitud descomprimida no coincide con los metadatos del ZIP.");
    }

    private static async Task<string> HashFileAsync(string path, CancellationToken cancellationToken)
    {
        await using var stream = new FileStream(
            path, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024,
            FileOptions.Asynchronous | FileOptions.SequentialScan);
        return Convert.ToHexString(await SHA256.HashDataAsync(stream, cancellationToken));
    }
}
