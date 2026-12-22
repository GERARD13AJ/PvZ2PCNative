using System.Buffers.Binary;
using System.Security.Cryptography;

namespace Pvz2Pc.Launcher;

public sealed record LocalEngineImportResult(
    EngineRuntime Runtime,
    bool AlreadyRegistered);

/// <summary>
/// Registers any local Windows x64 engine executable without a manifest.
/// The executable and the DLLs next to it are copied into the runtime store and
/// pinned by SHA-256; compatibility with a game build is NOT verified here.
/// </summary>
public static class LocalEngineRuntime
{
    private const int MaxDisplayNameLength = 96;
    private const string VersionFileName = "VERSION.txt";

    public static LocalEngineImportResult Import(
        string executablePath,
        string? displayName,
        LauncherStore store,
        LauncherState state)
    {
        ArgumentNullException.ThrowIfNull(store);
        ArgumentNullException.ThrowIfNull(state);
        state.EngineRuntimes ??= [];

        if (state.Builds == null || state.Builds.Count == 0)
            throw new InvalidDataException(
                "Instala primero una versión del juego: un motor necesita una instalación con la que probarse.");

        if (string.IsNullOrWhiteSpace(executablePath))
            throw new ArgumentException("Selecciona el ejecutable del motor.", nameof(executablePath));

        string fullExecutablePath = Path.GetFullPath(executablePath);
        if (!File.Exists(fullExecutablePath))
            throw new FileNotFoundException("No se encontró el ejecutable seleccionado.", fullExecutablePath);
        string sourceDirectory = Path.GetDirectoryName(fullExecutablePath)
            ?? throw new InvalidDataException("No se pudo determinar la carpeta del ejecutable.");
        RejectReparsePoint(fullExecutablePath, "El ejecutable no puede ser un enlace.");
        ValidateWindowsX64Executable(fullExecutablePath);

        string name = NormalizeDisplayName(displayName, fullExecutablePath);
        string executableHash = HashFile(fullExecutablePath);
        string runtimeId = "local-" + executableHash[..16].ToLowerInvariant();

        /* The same executable must not be registered twice under another name. */
        EngineRuntime? sameExecutable = state.EngineRuntimes.FirstOrDefault(x =>
            string.Equals(x.ExecutableSha256, executableHash, StringComparison.OrdinalIgnoreCase));
        if (sameExecutable != null)
        {
            ValidateInstalledRuntime(sameExecutable);
            if (!string.IsNullOrWhiteSpace(displayName))
                sameExecutable.DisplayName = name;
            return new(sameExecutable, true);
        }

        var files = new List<SourceFile>
        {
            new(Path.GetFileName(fullExecutablePath), executableHash,
                new FileInfo(fullExecutablePath).Length, fullExecutablePath)
        };

        foreach (string dll in Directory.EnumerateFiles(sourceDirectory, "*.dll", SearchOption.TopDirectoryOnly)
                     .OrderBy(x => x, StringComparer.OrdinalIgnoreCase))
        {
            RejectReparsePoint(dll, "Las DLL del motor no pueden ser enlaces: " + Path.GetFileName(dll));
            files.Add(new(Path.GetFileName(dll), HashFile(dll), new FileInfo(dll).Length, dll));
        }

        string version = "Versión no declarada";
        string versionPath = Path.Combine(sourceDirectory, VersionFileName);
        if (File.Exists(versionPath))
        {
            RejectReparsePoint(versionPath, "VERSION.txt no puede ser un enlace.");
            files.Add(new(VersionFileName, HashFile(versionPath), new FileInfo(versionPath).Length, versionPath));
            /* Packages from 0.3.6 on start with a title; the engine number is in "Motor: M0.8.69 (...)". */
            string[] lines = File.ReadLines(versionPath).Take(20).Select(l => l.Trim()).ToArray();
            string? firstLine = lines.FirstOrDefault(l => l.StartsWith("Motor:", StringComparison.OrdinalIgnoreCase))
                ?["Motor:".Length..].Trim() ?? lines.FirstOrDefault();
            if (!string.IsNullOrWhiteSpace(firstLine) && firstLine.Length <= 96)
                version = firstLine;
        }

        string runtimeDirectory = Path.Combine(store.EngineRuntimesDirectory, runtimeId);
        EngineRuntime? existing = state.EngineRuntimes.FirstOrDefault(x =>
            string.Equals(x.Id, runtimeId, StringComparison.Ordinal));
        if (existing != null)
        {
            ValidateInstalledRuntime(existing);
            return new(existing, true);
        }

        InstallWithoutOverwrite(runtimeDirectory, store.EngineRuntimesDirectory, files);

        var runtime = new EngineRuntime
        {
            Id = runtimeId,
            DisplayName = name,
            Version = version,
            ExecutablePath = Path.Combine(runtimeDirectory, files[0].Name),
            ExecutableSha256 = executableHash,
            Status = "Experimental",
            SourceLabel = "Motor local registrado a mano desde «" + fullExecutablePath +
                          "»; EXE y DLL copiados y verificados por SHA-256. " +
                          "La compatibilidad con el juego no está probada.",
            RequiredFiles = files
                .Skip(1)
                .Select(x => new EngineRuntimeFile { Name = x.Name, Sha256 = x.Sha256, Length = x.Length })
                .ToList(),
            SupportedBuildIds = state.Builds
                .Select(x => x.Id)
                .Where(x => !string.IsNullOrWhiteSpace(x))
                .Distinct(StringComparer.Ordinal)
                .ToList(),
            RegisteredUtc = DateTime.UtcNow
        };
        state.EngineRuntimes.Add(runtime);
        return new(runtime, false);
    }

    private static string NormalizeDisplayName(string? displayName, string executablePath)
    {
        string name = (displayName ?? "").Trim();
        if (name.Length == 0)
            name = Path.GetFileNameWithoutExtension(executablePath);
        if (name.Length > MaxDisplayNameLength)
            throw new InvalidDataException(
                "El nombre del motor es demasiado largo (máximo " + MaxDisplayNameLength + " caracteres).");
        if (name.Any(char.IsControl))
            throw new InvalidDataException("El nombre del motor contiene caracteres no válidos.");
        return name;
    }

    private static void ValidateWindowsX64Executable(string path)
    {
        using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read);
        if (stream.Length < 512)
            throw new InvalidDataException("El archivo seleccionado no es un ejecutable de Windows.");

        Span<byte> dosHeader = stackalloc byte[64];
        stream.ReadExactly(dosHeader);
        if (dosHeader[0] != (byte)'M' || dosHeader[1] != (byte)'Z')
            throw new InvalidDataException("El archivo seleccionado no es un ejecutable de Windows (falta la cabecera MZ).");

        int peOffset = BinaryPrimitives.ReadInt32LittleEndian(dosHeader[0x3C..]);
        if (peOffset < 0x40 || peOffset > stream.Length - 6)
            throw new InvalidDataException("El ejecutable tiene una cabecera PE no válida.");

        stream.Position = peOffset;
        Span<byte> peHeader = stackalloc byte[6];
        stream.ReadExactly(peHeader);
        if (peHeader[0] != (byte)'P' || peHeader[1] != (byte)'E' || peHeader[2] != 0 || peHeader[3] != 0)
            throw new InvalidDataException("El ejecutable tiene una firma PE no válida.");

        ushort machine = BinaryPrimitives.ReadUInt16LittleEndian(peHeader[4..]);
        if (machine != 0x8664)
            throw new InvalidDataException(
                "El motor debe ser x86-64 (PE machine 0x8664); el archivo seleccionado es 0x" +
                machine.ToString("X4") + ".");
    }

    private static void ValidateInstalledRuntime(EngineRuntime runtime)
    {
        if (string.IsNullOrWhiteSpace(runtime.ExecutablePath) || !File.Exists(runtime.ExecutablePath))
            throw new InvalidDataException("El motor ya registrado no está en su carpeta del almacén. No se ha cambiado el registro.");
        if (!string.Equals(HashFile(runtime.ExecutablePath), runtime.ExecutableSha256, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("El motor ya registrado no coincide con su SHA-256. No se ha cambiado el registro.");
        string directory = Path.GetDirectoryName(runtime.ExecutablePath)!;
        foreach (EngineRuntimeFile required in runtime.RequiredFiles ?? [])
        {
            string path = Path.Combine(directory, required.Name);
            if (!File.Exists(path) || !string.Equals(HashFile(path), required.Sha256, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("El motor ya registrado tiene un archivo distinto o ausente: " + required.Name);
        }
    }

    private static void InstallWithoutOverwrite(string destinationDirectory, string runtimesRoot, List<SourceFile> files)
    {
        Directory.CreateDirectory(runtimesRoot);
        if (Directory.Exists(destinationDirectory))
            throw new InvalidDataException("Ya existe una carpeta de motor con el mismo hash; no se ha sobrescrito.");

        string staging = Path.Combine(runtimesRoot, ".install-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(staging);
        try
        {
            foreach (SourceFile file in files)
            {
                string target = Path.Combine(staging, file.Name);
                using (var input = new FileStream(file.Path, FileMode.Open, FileAccess.Read, FileShare.Read))
                using (var output = new FileStream(target, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                    input.CopyTo(output);
                if (!string.Equals(HashFile(target), file.Sha256, StringComparison.OrdinalIgnoreCase))
                    throw new IOException("Falló la verificación de la copia del motor: " + file.Name);
            }
            Directory.Move(staging, destinationDirectory);
        }
        catch
        {
            try { if (Directory.Exists(staging)) Directory.Delete(staging, recursive: true); } catch { }
            throw;
        }
    }

    private static void RejectReparsePoint(string path, string message)
    {
        if ((File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0)
            throw new InvalidDataException(message);
    }

    private static string HashFile(string path)
    {
        using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024);
        return Convert.ToHexString(SHA256.HashData(stream));
    }

    private sealed record SourceFile(string Name, string Sha256, long Length, string Path);
}
