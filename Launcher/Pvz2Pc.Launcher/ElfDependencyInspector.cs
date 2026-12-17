using System.Buffers.Binary;
using System.IO;
using System.Security.Cryptography;

namespace Pvz2Pc.Launcher;

public sealed record ElfDependencyFile(string Name, string Sha256, long Length);

public sealed record ElfDependencyReport(
    string Architecture,
    IReadOnlyList<ElfDependencyFile> PackagedLibraries,
    IReadOnlyList<string> SystemLibraries);

public sealed record ElfBinaryInfo(
    string Architecture,
    ushort Machine,
    byte ElfClass,
    IReadOnlyList<string> NeededLibraries);

/// <summary>Reads ELF program headers and the DT_NEEDED closure without loading code.</summary>
public static class ElfDependencyInspector
{
    private const uint PtLoad = 1;
    private const uint PtDynamic = 2;
    private const long DtNull = 0;
    private const long DtNeeded = 1;
    private const long DtStrtab = 5;
    private const long DtStrsz = 10;

    // Android platform libraries which this runtime resolves through host shims.
    // App-private libraries (including libc++_shared.so) must ship beside libPVZ2.so.
    private static readonly HashSet<string> SystemLibraryNames = new(StringComparer.Ordinal)
    {
        "libc.so", "libm.so", "libdl.so", "liblog.so", "libandroid.so",
        "libEGL.so", "libGLESv1_CM.so", "libGLESv2.so", "libOpenSLES.so",
        "libjnigraphics.so", "libz.so", "libmediandk.so", "libnativewindow.so",
        "libsync.so", "libcamera2ndk.so", "libvulkan.so", "libaaudio.so",
        "libstdc++.so"
    };

    public static bool IsSystemLibrary(string name) => SystemLibraryNames.Contains(name);

    public static ElfBinaryInfo Inspect(string path)
    {
        using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read);
        if (stream.Length < 52)
            throw new InvalidDataException("La biblioteca es demasiado pequeña para ser un ELF válido: " + path);

        byte[] header = ReadAt(stream, 0, stream.Length >= 64 ? 64 : 52);
        if (header[0] != 0x7f || header[1] != (byte)'E' || header[2] != (byte)'L' || header[3] != (byte)'F')
            throw new InvalidDataException("El archivo no tiene una cabecera ELF: " + path);
        if (header[5] != 1)
            throw new InvalidDataException("Solo se admiten bibliotecas ELF little-endian: " + path);
        if (U16(header, 16) != 3)
            throw new InvalidDataException("El ELF no es ET_DYN (biblioteca compartida): " + path);

        byte elfClass = header[4];
        if ((elfClass == 1 && header.Length < 52) || (elfClass == 2 && header.Length < 64))
            throw new InvalidDataException("La cabecera ELF está truncada: " + path);
        ushort machine = U16(header, 18);
        string architecture = (elfClass, machine) switch
        {
            (1, 40) => "ARM32",
            (2, 183) => "ARM64",
            _ => throw new InvalidDataException(
                $"Arquitectura ELF no admitida en {path}: class={elfClass}, machine={machine}.")
        };

        ulong phoff = elfClass == 1 ? U32(header, 28) : U64(header, 32);
        ushort phentsize = U16(header, elfClass == 1 ? 42 : 54);
        ushort phnum = U16(header, elfClass == 1 ? 44 : 56);
        int minimumPhSize = elfClass == 1 ? 32 : 56;
        if (phnum == 0 || phnum > 4096 || phentsize < minimumPhSize)
            throw new InvalidDataException("La tabla de segmentos ELF no es válida: " + path);
        EnsureRange(stream, phoff, checked((ulong)phentsize * phnum), path);

        var loads = new List<LoadSegment>();
        (ulong Offset, ulong Size)? dynamic = null;
        for (int i = 0; i < phnum; i++)
        {
            ulong entryOffset = checked(phoff + (ulong)i * phentsize);
            byte[] ph = ReadAt(stream, entryOffset, phentsize);
            uint type = U32(ph, 0);
            ulong offset;
            ulong vaddr;
            ulong fileSize;
            ulong memorySize;
            if (elfClass == 1)
            {
                offset = U32(ph, 4);
                vaddr = U32(ph, 8);
                fileSize = U32(ph, 16);
                memorySize = U32(ph, 20);
            }
            else
            {
                offset = U64(ph, 8);
                vaddr = U64(ph, 16);
                fileSize = U64(ph, 32);
                memorySize = U64(ph, 40);
            }

            EnsureRange(stream, offset, fileSize, path);
            if (type == PtLoad)
                loads.Add(new LoadSegment(offset, vaddr, fileSize, memorySize));
            else if (type == PtDynamic)
                dynamic = (offset, fileSize);
        }

        if (dynamic is null)
            throw new InvalidDataException("El ELF no contiene PT_DYNAMIC: " + path);

        var neededOffsets = new List<ulong>();
        ulong stringTableAddress = 0;
        ulong stringTableSize = 0;
        int dynamicEntrySize = elfClass == 1 ? 8 : 16;
        var dyn = dynamic.Value;
        if (dyn.Size < (ulong)dynamicEntrySize || dyn.Size / (ulong)dynamicEntrySize > 1_000_000)
            throw new InvalidDataException("La tabla dinámica ELF tiene un tamaño no válido: " + path);

        for (ulong cursor = 0; cursor + (ulong)dynamicEntrySize <= dyn.Size; cursor += (ulong)dynamicEntrySize)
        {
            byte[] entry = ReadAt(stream, checked(dyn.Offset + cursor), dynamicEntrySize);
            long tag = elfClass == 1 ? unchecked((int)U32(entry, 0)) : unchecked((long)U64(entry, 0));
            ulong value = elfClass == 1 ? U32(entry, 4) : U64(entry, 8);
            if (tag == DtNull)
                break;
            if (tag == DtNeeded)
                neededOffsets.Add(value);
            else if (tag == DtStrtab)
                stringTableAddress = value;
            else if (tag == DtStrsz)
                stringTableSize = value;
        }

        if (neededOffsets.Count == 0)
            return new ElfBinaryInfo(architecture, machine, elfClass, []);
        if (stringTableAddress == 0 || stringTableSize == 0 || stringTableSize > 64 * 1024 * 1024)
            throw new InvalidDataException("No se pudo localizar la tabla de nombres DT_NEEDED: " + path);

        ulong stringTableOffset = 0;
        bool mappedStringTable = false;
        foreach (var load in loads)
        {
            if (stringTableAddress >= load.VirtualAddress &&
                stringTableAddress - load.VirtualAddress < load.FileSize)
            {
                stringTableOffset = checked(load.FileOffset + stringTableAddress - load.VirtualAddress);
                mappedStringTable = true;
                break;
            }
        }
        if (!mappedStringTable)
            throw new InvalidDataException("La tabla de nombres ELF no está dentro de un segmento PT_LOAD: " + path);
        EnsureRange(stream, stringTableOffset, stringTableSize, path);

        var names = new List<string>(neededOffsets.Count);
        foreach (ulong nameOffset in neededOffsets)
        {
            if (nameOffset >= stringTableSize)
                throw new InvalidDataException("Un DT_NEEDED apunta fuera de la tabla de nombres: " + path);
            string name = ReadCString(stream, checked(stringTableOffset + nameOffset), stringTableSize - nameOffset, path);
            if (name.Length == 0 || name != Path.GetFileName(name) || name.Contains('/') || name.Contains('\\'))
                throw new InvalidDataException("El ELF declara un nombre de biblioteca no seguro: " + name);
            if (!names.Contains(name, StringComparer.Ordinal))
                names.Add(name);
        }

        return new ElfBinaryInfo(architecture, machine, elfClass, names);
    }

    public static async Task<ElfDependencyReport> ResolveClosureAsync(
        string mainLibraryPath,
        IReadOnlyDictionary<string, string>? expectedHashes = null,
        CancellationToken cancellationToken = default)
    {
        if (!File.Exists(mainLibraryPath))
            throw new FileNotFoundException("No se encuentra libPVZ2.so.", mainLibraryPath);

        var main = Inspect(mainLibraryPath);
        string directory = Path.GetDirectoryName(Path.GetFullPath(mainLibraryPath))!;
        var pending = new Queue<string>(main.NeededLibraries);
        var visited = new HashSet<string>(StringComparer.Ordinal);
        var packaged = new Dictionary<string, ElfDependencyFile>(StringComparer.Ordinal);
        var system = new HashSet<string>(StringComparer.Ordinal);

        while (pending.TryDequeue(out string? name))
        {
            cancellationToken.ThrowIfCancellationRequested();
            if (!visited.Add(name))
                continue;

            string dependencyPath = Path.Combine(directory, name);
            if (!File.Exists(dependencyPath))
            {
                if (IsSystemLibrary(name))
                {
                    system.Add(name);
                    continue;
                }
                throw new InvalidDataException(
                    $"Falta la dependencia ELF obligatoria «{name}», necesaria directa o transitivamente desde «{Path.GetFileName(mainLibraryPath)}». " +
                    "Importa el paquete completo con las bibliotecas nativas de la misma arquitectura.");
            }

            ElfBinaryInfo dependency = Inspect(dependencyPath);
            if (!string.Equals(dependency.Architecture, main.Architecture, StringComparison.Ordinal))
                throw new InvalidDataException(
                    $"La dependencia «{name}» es {dependency.Architecture}, pero el juego principal es {main.Architecture}.");

            string hash = await HashFileAsync(dependencyPath, cancellationToken);
            if (expectedHashes != null && expectedHashes.TryGetValue(name, out string? expectedHash) &&
                !string.Equals(hash, expectedHash, StringComparison.OrdinalIgnoreCase))
            {
                throw new InvalidDataException($"El SHA-256 de la dependencia «{name}» no coincide con su manifiesto.");
            }

            var info = new FileInfo(dependencyPath);
            packaged[name] = new ElfDependencyFile(name, hash, info.Length);
            foreach (string transitive in dependency.NeededLibraries)
                pending.Enqueue(transitive);
        }

        if (expectedHashes != null)
        {
            foreach (var expected in expectedHashes)
            {
                if (!packaged.ContainsKey(expected.Key))
                    throw new InvalidDataException($"El manifiesto declara «{expected.Key}», pero esa biblioteca no pertenece al DT_NEEDED transitivo.");
            }
        }

        return new ElfDependencyReport(
            main.Architecture,
            packaged.Values.OrderBy(x => x.Name, StringComparer.Ordinal).ToArray(),
            system.OrderBy(x => x, StringComparer.Ordinal).ToArray());
    }

    private static byte[] ReadAt(Stream stream, ulong offset, int count)
    {
        EnsureRange(stream, offset, (ulong)count, "ELF");
        stream.Seek(checked((long)offset), SeekOrigin.Begin);
        byte[] bytes = new byte[count];
        stream.ReadExactly(bytes);
        return bytes;
    }

    private static string ReadCString(Stream stream, ulong offset, ulong maximumLength, string path)
    {
        int limit = (int)Math.Min(maximumLength, 4096);
        if (limit <= 0)
            throw new InvalidDataException("Nombre DT_NEEDED vacío: " + path);
        byte[] bytes = ReadAt(stream, offset, limit);
        int end = Array.IndexOf(bytes, (byte)0);
        if (end < 0)
            throw new InvalidDataException("Nombre DT_NEEDED sin terminador NUL: " + path);
        return System.Text.Encoding.UTF8.GetString(bytes, 0, end);
    }

    private static void EnsureRange(Stream stream, ulong offset, ulong size, string path)
    {
        if (offset > (ulong)stream.Length || size > (ulong)stream.Length - offset)
            throw new InvalidDataException("El ELF contiene una referencia fuera del archivo: " + path);
    }

    private static ushort U16(byte[] data, int offset) => BinaryPrimitives.ReadUInt16LittleEndian(data.AsSpan(offset, 2));
    private static uint U32(byte[] data, int offset) => BinaryPrimitives.ReadUInt32LittleEndian(data.AsSpan(offset, 4));
    private static ulong U64(byte[] data, int offset) => BinaryPrimitives.ReadUInt64LittleEndian(data.AsSpan(offset, 8));

    private static async Task<string> HashFileAsync(string path, CancellationToken cancellationToken)
    {
        await using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read,
            1024 * 1024, FileOptions.Asynchronous | FileOptions.SequentialScan);
        return Convert.ToHexString(await SHA256.HashDataAsync(stream, cancellationToken));
    }

    private readonly record struct LoadSegment(ulong FileOffset, ulong VirtualAddress, ulong FileSize, ulong MemorySize);
}
