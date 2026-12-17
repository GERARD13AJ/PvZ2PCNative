using System.Buffers.Binary;
using System.IO;
using System.Security.Cryptography;

namespace Pvz2Pc.Launcher;

public sealed record ElfProbe(string Architecture, ushort Machine, byte ElfClass);
public sealed record GameBuildValidation(
    ElfProbe Probe,
    string SoHash,
    string ObbHash,
    FileInfo SoInfo,
    FileInfo ObbInfo,
    ElfDependencyReport Dependencies);

public static class PackageProbe
{
    public static async Task<(ElfProbe Probe, string SoHash, string ObbHash, FileInfo SoInfo, FileInfo ObbInfo)>
        InspectAndHashAsync(string soPath, string obbPath, CancellationToken cancellationToken = default)
    {
        if (!File.Exists(soPath))
            throw new FileNotFoundException("No se encuentra la biblioteca nativa seleccionada.", soPath);
        if (!File.Exists(obbPath))
            throw new FileNotFoundException("No se encuentra el archivo de datos OBB seleccionado.", obbPath);

        var probe = await Task.Run(() => InspectElf(soPath), cancellationToken);
        string soHash;
        string obbHash;

        await using (var so = new FileStream(soPath, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024, true))
            soHash = Convert.ToHexString(await SHA256.HashDataAsync(so, cancellationToken));

        await using (var obb = new FileStream(obbPath, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024, true))
            obbHash = Convert.ToHexString(await SHA256.HashDataAsync(obb, cancellationToken));

        return (probe, soHash, obbHash, new FileInfo(soPath), new FileInfo(obbPath));
    }

    public static ElfProbe InspectElf(string path)
    {
        ElfBinaryInfo info = ElfDependencyInspector.Inspect(path);
        return new ElfProbe(info.Architecture, info.Machine, info.ElfClass);
    }

    public static async Task<GameBuildValidation> ValidateBuildAsync(
        GameBuild build,
        CancellationToken cancellationToken = default)
    {
        var files = await InspectAndHashAsync(build.SoPath, build.ObbPath, cancellationToken);
        if (!string.Equals(files.SoHash, build.SoSha256, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("El SHA-256 de libPVZ2.so no coincide con la instalación registrada.");
        if (!string.Equals(files.ObbHash, build.ObbSha256, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("El SHA-256 del OBB no coincide con la instalación registrada.");
        if (!string.Equals(files.Probe.Architecture, build.Architecture, StringComparison.Ordinal))
            throw new InvalidDataException("La arquitectura ELF cambió desde que se registró la instalación.");

        var expected = (build.NativeLibraries ?? [])
            .ToDictionary(x => x.Name, x => x.Sha256, StringComparer.Ordinal);
        ElfDependencyReport dependencies = await ElfDependencyInspector.ResolveClosureAsync(
            build.SoPath, expected.Count == 0 ? null : expected, cancellationToken);

        if (dependencies.PackagedLibraries.Count > 0 && expected.Count == 0)
            throw new InvalidDataException(
                "La instalación no tiene un manifiesto de dependencias con hashes. Vuelve a importar el paquete completo.");
        if (dependencies.PackagedLibraries.Count != expected.Count)
            throw new InvalidDataException("El conjunto de bibliotecas ELF no coincide con el manifiesto de la instalación.");

        return new GameBuildValidation(
            files.Probe, files.SoHash, files.ObbHash, files.SoInfo, files.ObbInfo, dependencies);
    }

    public static bool IsUnchanged(GameBuild build)
    {
        if (!File.Exists(build.SoPath) || !File.Exists(build.ObbPath))
            return false;

        var so = new FileInfo(build.SoPath);
        var obb = new FileInfo(build.ObbPath);
        return so.Length == build.SoLength &&
               obb.Length == build.ObbLength &&
               so.LastWriteTimeUtc.Ticks == build.SoLastWriteUtcTicks &&
               obb.LastWriteTimeUtc.Ticks == build.ObbLastWriteUtcTicks;
    }

    public static string SafeConfigValue(string value, string name)
    {
        if (string.IsNullOrWhiteSpace(value))
            throw new InvalidOperationException("La ruta " + name + " está vacía.");
        if (value.Contains('\r') || value.Contains('\n'))
            throw new InvalidOperationException("La ruta " + name + " contiene saltos de línea no válidos.");
        if (value.Length > 480)
            throw new InvalidOperationException("La ruta " + name + " es demasiado larga para la configuración del motor.");
        return Path.GetFullPath(value).Replace('\\', '/');
    }
}
