using System.Buffers.Binary;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

/* Mummy Memory (Ancient Egypt Day 7, 16 and 23 until 6.7.1). 13.5.2 still
 * ships the minigame's code, zombies and texts, but no level uses them. This
 * builds the three levels from the header of the user's OWN OBB levels and
 * writes them where the engine option [mods] hotpackage_overlay serves them.
 * The OBB is only read. C# port of tools/build_mummy_memory.py: the output is
 * byte-identical (launcher tests with PVZ2_TEST_OBB, see TEST_REPORT). */
public static class MummyMemoryMod
{
    public const string FolderName = "MummyMemory";
    public const string PackageName = "com.ea.game.pvz2_row";
    public const uint VersionCode = 1064;
    /* First engine with the two touch camel fixes; older ones hang on Day 7. */
    public static readonly Version MinimumEngine = new(0, 8, 69);

    private const string One = "camel_onehump_touch";
    private const string Two = "camel_twohump_touch";
    private const string Many = "camel_manyhump_touch";
    private const int MaxNameList = 16 * 1024 * 1024;
    private const int MaxPart = 64 * 1024 * 1024;

    private sealed record LevelSpec(string Name, bool Tutorial, int CardTypes, string[][] Waves);

    private static readonly LevelSpec[] Levels =
    [
        new("egypt7", true, 3, [[One], [One, One], [Two], [One, One, Two], [Two, Two], [One, Two, Two, One]]),
        new("egypt16", false, 4, [[Two], [One, One, Two], [Many], [Two, Two], [One, Many, One], [Two, Many, Two], [Many, Many, Two, Two]]),
        new("egypt23", false, 5, [[Two, Two], [Many], [One, Many, One], [Two, Two, Two], [Many, Many], [Two, Many, Two], [Many, One, Many, One], [Many, Many, Many, Two, Two]])
    ];

    private static readonly string[] KeepHeader =
    [
        "Description", "FirstRewardParam", "FirstRewardType", "FirstOutroNarrative", "LevelNumber", "Loot",
        "GameFeaturesToUnlock", "NormalPresentTable", "ShinyPresentTable", "StageModule", "Name", "ForceToWorldMap"
    ];

    public static bool SupportsBuild(GameBuild? build) =>
        build is { Architecture: "ARM32", PackageName: PackageName, VersionCode: VersionCode };

    /* Reads the engine number "M0.8.69" (VERSION.txt lines may also carry the
     * launcher number). An unreadable version counts as too old: enabling the
     * levels there would hang the game. */
    public static bool SupportsEngine(string? engineVersion)
    {
        Match m = Regex.Match(engineVersion ?? "", @"\bM(\d+\.\d+\.\d+)");
        return m.Success && Version.TryParse(m.Groups[1].Value, out Version? v) && v >= MinimumEngine;
    }

    /* Writes <outputDirectory>/levels/egypt{7,16,23}.rton. */
    public static void Build(string obbPath, string outputDirectory)
    {
        Dictionary<string, byte[]> originals = ExtractLevels(obbPath, Levels.Select(l => l.Name).ToArray());
        string levels = Path.Combine(outputDirectory, "levels");
        Directory.CreateDirectory(levels);
        foreach (LevelSpec spec in Levels)
        {
            byte[] data = Rton.Encode(BuildLevel(spec, Rton.Decode(originals[spec.Name])));
            string target = Path.Combine(levels, spec.Name + ".rton");
            string temp = target + ".tmp";
            File.WriteAllBytes(temp, data);
            File.Move(temp, target, true);
        }
    }

    private static Dictionary<string, object> BuildLevel(LevelSpec spec, Dictionary<string, object> original)
    {
        if (original.GetValueOrDefault("objects") is not List<object> { Count: > 0 } objs ||
            objs[0] is not Dictionary<string, object> first ||
            first.GetValueOrDefault("objdata") is not Dictionary<string, object> header)
            throw new InvalidDataException("El nivel " + spec.Name + " del OBB no tiene la cabecera esperada.");

        var level = new Dictionary<string, object>();
        foreach (string key in KeepHeader)
            if (header.TryGetValue(key, out object? value))
                level[key] = value;
        level["MusicType"] = "MiniGame_A";
        level["Modules"] = new List<object>
        {
            "RTID(CamelMinigame@CurrentLevel)", "RTID(ZombiesDeadWinCon@LevelModules)",
            "RTID(DefaultZombieWinCondition@LevelModules)", "RTID(NewWaves@CurrentLevel)"
        };
        var objects = new List<object>
        {
            new Dictionary<string, object> { ["objclass"] = "LevelDefinition", ["objdata"] = level },
            Object("CamelMinigame", "CamelMinigameProperties", new()
            {
                ["ShowTutorial"] = spec.Tutorial,
                ["CardTypesUsed"] = (long)spec.CardTypes,
                ["CardMatchingTime"] = 0.5,
                ["CardMatchTime"] = 0.0,
                ["CardNoMatchTime"] = 1.5,
                ["InitialTutorialZombieRiseDelay"] = 2.0,
                ["CamelSegmentRiseStagger"] = 0.33,
                ["MinSpawnXStart"] = 500.0,
                ["MinSpawnXEnd"] = 200.0,
                ["MaxSpawnX"] = 600.0,
                ["AdditionalXBufferBetweenChains"] = 50.0
            }),
            Object("NewWaves", "WaveManagerModuleProperties", new()
            {
                ["WaveManagerProps"] = "RTID(WaveManagerProps@CurrentLevel)"
            }),
            Object("WaveManagerProps", "WaveManagerProperties", new()
            {
                ["FlagWaveInterval"] = (long)(spec.Waves.Length + 1),
                ["SuppressFlagZombie"] = true,
                ["WaveCount"] = (long)spec.Waves.Length,
                ["Waves"] = Enumerable.Range(1, spec.Waves.Length)
                    .Select(i => (object)new List<object> { "RTID(Wave" + i + "@CurrentLevel)" }).ToList()
            })
        };
        for (int i = 0; i < spec.Waves.Length; i++)
            objects.Add(Object("Wave" + (i + 1), "SpawnZombiesJitteredWaveActionProps", new()
            {
                ["Zombies"] = spec.Waves[i].Select(z => (object)new Dictionary<string, object>
                {
                    ["Type"] = "RTID(" + z + "@ZombieTypes)"
                }).ToList()
            }));
        return new Dictionary<string, object>
        {
            ["#comment"] = "Mummy Memory (" + spec.Name + ") for PvZ2 PC Native",
            ["objects"] = objects,
            ["version"] = 1L
        };
    }

    private static Dictionary<string, object> Object(string alias, string objclass, Dictionary<string, object> data) => new()
    {
        ["aliases"] = new List<object> { alias },
        ["objclass"] = objclass,
        ["objdata"] = data
    };

    /* RSB ("1bsr") -> RSG packets ("pgsr") -> name trie -> zlib part 0. */
    private static Dictionary<string, byte[]> ExtractLevels(string obbPath, string[] names)
    {
        var wanted = names.ToDictionary(n => "LEVELS\\" + n.ToUpperInvariant() + ".RTON", n => n);
        var found = new Dictionary<string, byte[]>();
        using var obb = new FileStream(obbPath, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 16);
        byte[] head = ReadAt(obb, 0, 0x40);
        if (U32(head, 0) != 0x72736231) /* "1bsr" */
            throw new InvalidDataException("El OBB no es un archivo RSB.");
        long count = U32(head, 0x28), infoOffset = U32(head, 0x2C), stride = U32(head, 0x30);
        if (stride < 0x84 || count * stride > MaxPart)
            throw new InvalidDataException("El índice del OBB no es válido.");
        byte[] info = ReadAt(obb, infoOffset, (int)(count * stride));
        for (int i = 0; i < count && found.Count < wanted.Count; i++)
        {
            long rsg = U32(info, (int)(i * stride) + 0x80);
            if (rsg == 0 || rsg + 0x60 > obb.Length)
                continue;
            byte[] packet = ReadAt(obb, rsg, 0x60);
            long listLength = U32(packet, 0x48), listOffset = U32(packet, 0x4C);
            if (U32(packet, 0) != 0x72736770 || listLength is 0 or > MaxNameList ||
                rsg + listOffset + listLength > obb.Length)
                continue;
            byte[]? data = null;
            foreach ((string path, uint flag, long offset, long length) in Names(ReadAt(obb, rsg + listOffset, (int)listLength)))
            {
                string? key = wanted.Keys.FirstOrDefault(k => path.EndsWith(k, StringComparison.OrdinalIgnoreCase));
                if (key == null || flag != 0 || found.ContainsKey(wanted[key]))
                    continue;
                data ??= Part0(obb, rsg, packet);
                if (offset + length > data.Length)
                    throw new InvalidDataException("El nivel " + path + " se sale de su paquete.");
                found[wanted[key]] = data.AsSpan((int)offset, (int)length).ToArray();
            }
        }
        string[] missing = names.Where(n => !found.ContainsKey(n)).ToArray();
        if (missing.Length > 0)
            throw new InvalidDataException("El OBB no contiene los niveles: " + string.Join(", ", missing) + ".");
        return found;
    }

    private static byte[] Part0(FileStream obb, long rsg, byte[] packet)
    {
        long offset = U32(packet, 0x18), size = U32(packet, 0x1C), packed = U32(packet, 0x20);
        long stored = packed != 0 ? packed : size;
        if (stored > MaxPart || size > MaxPart)
            throw new InvalidDataException("Un paquete de niveles del OBB es demasiado grande.");
        byte[] raw = ReadAt(obb, rsg + offset, (int)stored);
        if (raw.Length == 0 || raw[0] != 0x78)
            return raw;
        using var zlib = new ZLibStream(new MemoryStream(raw), CompressionMode.Decompress);
        using var data = new MemoryStream();
        var buffer = new byte[1 << 16];
        for (int n; (n = zlib.Read(buffer)) > 0;)
        {
            if (data.Length + n > MaxPart)
                throw new InvalidDataException("Un paquete de niveles del OBB es demasiado grande.");
            data.Write(buffer, 0, n);
        }
        return data.ToArray();
    }

    private static IEnumerable<(string Path, uint Flag, long Offset, long Length)> Names(byte[] trie)
    {
        var stack = new Stack<(string Name, int Position)>();
        var name = new StringBuilder();
        int pos = 0, steps = 0;
        while (pos >= 0 && pos + 4 <= trie.Length && steps++ < trie.Length)
        {
            byte ch = trie[pos];
            int branch = trie[pos + 1] | trie[pos + 2] << 8 | trie[pos + 3] << 16;
            if (ch != 0)
            {
                if (branch != 0)
                    stack.Push((name.ToString(), branch * 4));
                name.Append((char)ch);
                pos += 4;
                continue;
            }
            if (pos + 16 > trie.Length)
                yield break;
            uint flag = U32(trie, pos + 4);
            if (name.Length > 0)
                yield return (name.ToString().Replace('/', '\\'), flag, U32(trie, pos + 8), U32(trie, pos + 12));
            pos += 16 + (flag == 1 ? 20 : 0);
            if (stack.Count == 0)
            {
                if (name.Length == 0)
                    yield break;
                name.Clear();
                continue;
            }
            (string previous, pos) = stack.Pop();
            name.Clear().Append(previous);
        }
    }

    private static uint U32(byte[] data, int offset) => BinaryPrimitives.ReadUInt32LittleEndian(data.AsSpan(offset, 4));

    private static byte[] ReadAt(FileStream file, long offset, int length)
    {
        if (offset < 0 || length < 0 || offset + length > file.Length)
            throw new InvalidDataException("El OBB está incompleto.");
        var data = new byte[length];
        file.Position = offset;
        file.ReadExactly(data);
        return data;
    }
}

/* Plain RTON, same subset and same output as tools/rton_dump.py and
 * tools/rton_write.py: long, double, bool, string, list and ordered object. */
public static class Rton
{
    private static readonly Regex RtidPattern = new(@"^RTID\(([^@()]*)@([^@()]*)\)$", RegexOptions.CultureInvariant);

    public static Dictionary<string, object> Decode(byte[] data)
    {
        if (data.Length < 8 || Encoding.ASCII.GetString(data, 0, 4) != "RTON")
            throw new InvalidDataException("El archivo no es RTON.");
        return new Reader(data) { Position = 8 }.ReadObject(0);
    }

    public static byte[] Encode(Dictionary<string, object> root)
    {
        using var output = new MemoryStream();
        output.Write("RTON\u0001\0\0\0"u8);
        WriteBody(output, root);
        output.Write("DONE"u8);
        return output.ToArray();
    }

    private static void Varint(Stream output, ulong n)
    {
        while (n > 0x7F)
        {
            output.WriteByte((byte)(n & 0x7F | 0x80));
            n >>= 7;
        }
        output.WriteByte((byte)n);
    }

    private static void Counted(Stream output, string text)
    {
        byte[] raw = Encoding.UTF8.GetBytes(text);
        Varint(output, (ulong)text.EnumerateRunes().Count());
        Varint(output, (ulong)raw.Length);
        output.Write(raw);
    }

    private static void WriteText(Stream output, string text)
    {
        if (text == "RTID(0)")
        {
            output.WriteByte(0x84);
            return;
        }
        Match rtid = RtidPattern.Match(text);
        if (rtid.Success)
        {
            output.Write([0x83, 0x03]);
            Counted(output, rtid.Groups[2].Value);
            Counted(output, rtid.Groups[1].Value);
        }
        else if (Ascii.IsValid(text))
        {
            output.WriteByte(0x81);
            Varint(output, (ulong)text.Length);
            output.Write(Encoding.ASCII.GetBytes(text));
        }
        else
        {
            output.WriteByte(0x82);
            Counted(output, text);
        }
    }

    private static void WriteBody(Stream output, Dictionary<string, object> map)
    {
        foreach ((string key, object value) in map)
        {
            WriteText(output, key);
            WriteValue(output, value);
        }
        output.WriteByte(0xFF);
    }

    private static void WriteValue(Stream output, object value)
    {
        switch (value)
        {
            case bool b:
                output.WriteByte(b ? (byte)1 : (byte)0);
                break;
            case long n:
                output.WriteByte(n >= 0 ? (byte)0x24 : (byte)0x25);
                Varint(output, n >= 0 ? (ulong)n : ((ulong)-n << 1) - 1);
                break;
            case double d:
                output.WriteByte(0x42);
                Span<byte> raw = stackalloc byte[8];
                BinaryPrimitives.WriteDoubleLittleEndian(raw, d);
                output.Write(raw);
                break;
            case string s:
                WriteText(output, s);
                break;
            case List<object> list:
                output.Write([0x86, 0xFD]);
                Varint(output, (ulong)list.Count);
                foreach (object item in list)
                    WriteValue(output, item);
                output.WriteByte(0xFE);
                break;
            case Dictionary<string, object> map:
                output.WriteByte(0x85);
                WriteBody(output, map);
                break;
            default:
                throw new InvalidDataException("Valor RTON no admitido: " + value.GetType().Name);
        }
    }

    private sealed class Reader(byte[] data)
    {
        public int Position;
        private readonly List<string> _ascii = [];
        private readonly List<string> _unicode = [];

        private ReadOnlySpan<byte> Take(int size)
        {
            if (size < 0 || size > data.Length - Position)
                throw new InvalidDataException("RTON incompleto.");
            Position += size;
            return data.AsSpan(Position - size, size);
        }

        private byte Byte() => Take(1)[0];

        private ulong Varint()
        {
            ulong n = 0;
            for (int shift = 0; shift < 64; shift += 7)
            {
                byte b = Byte();
                n |= (ulong)(b & 0x7F) << shift;
                if (b < 0x80)
                    return n;
            }
            throw new InvalidDataException("Número RTON demasiado largo.");
        }

        private long Zigzag()
        {
            ulong n = Varint();
            return (long)(n >> 1) ^ -(long)(n & 1);
        }

        private string Text() => Encoding.UTF8.GetString(Take(checked((int)Varint())));
        private string Unicode() { Varint(); return Text(); }
        private string Remember(List<string> table, string text) { table.Add(text); return text; }

        private string Recall(List<string> table)
        {
            ulong index = Varint();
            return index < (ulong)table.Count ? table[(int)index]
                : throw new InvalidDataException("Referencia de texto RTON no válida.");
        }

        private string Rtid()
        {
            byte kind = Byte();
            if (kind == 0)
                return "RTID(0)";
            if (kind != 3)
                throw new InvalidDataException("Tipo RTID no admitido: " + kind);
            string alias = Unicode();
            return "RTID(" + Unicode() + "@" + alias + ")";
        }

        private string? TextOf(byte kind) => kind switch
        {
            0x81 => Text(),
            0x82 => Unicode(),
            0x83 => Rtid(),
            0x84 => "RTID(0)",
            0x90 => Remember(_ascii, Text()),
            0x91 => Recall(_ascii),
            0x92 => Remember(_unicode, Unicode()),
            0x93 => Recall(_unicode),
            _ => null
        };

        public Dictionary<string, object> ReadObject(int depth)
        {
            if (depth > 64)
                throw new InvalidDataException("RTON con demasiados niveles.");
            var map = new Dictionary<string, object>();
            for (byte kind; (kind = Byte()) != 0xFF;)
            {
                string key = TextOf(kind) ?? throw new InvalidDataException("Clave RTON no admitida: 0x" + kind.ToString("x2"));
                map[key] = ReadValue(depth + 1);
            }
            return map;
        }

        private List<object> ReadList(int depth)
        {
            if (Byte() != 0xFD)
                throw new InvalidDataException("Lista RTON no válida.");
            ulong count = Varint();
            if (count > (ulong)(data.Length - Position))
                throw new InvalidDataException("Lista RTON no válida.");
            var list = new List<object>((int)count);
            for (ulong i = 0; i < count; i++)
                list.Add(ReadValue(depth + 1));
            return Byte() == 0xFE ? list : throw new InvalidDataException("Lista RTON sin cierre.");
        }

        private object ReadValue(int depth)
        {
            byte kind = Byte();
            return kind switch
            {
                0x00 => false,
                0x01 => true,
                0x08 => (long)(sbyte)Byte(),
                0x0A => (long)Byte(),
                0x09 or 0x0B or 0x11 or 0x13 or 0x21 or 0x27 or 0x41 or 0x47 => 0L,
                0x10 => (long)BinaryPrimitives.ReadInt16LittleEndian(Take(2)),
                0x12 => (long)BinaryPrimitives.ReadUInt16LittleEndian(Take(2)),
                0x20 => (long)BinaryPrimitives.ReadInt32LittleEndian(Take(4)),
                0x26 => (long)BinaryPrimitives.ReadUInt32LittleEndian(Take(4)),
                0x40 => BinaryPrimitives.ReadInt64LittleEndian(Take(8)),
                0x24 or 0x28 or 0x44 or 0x48 => checked((long)Varint()),
                0x25 or 0x45 => Zigzag(),
                0x22 => (double)BinaryPrimitives.ReadSingleLittleEndian(Take(4)),
                0x42 => BinaryPrimitives.ReadDoubleLittleEndian(Take(8)),
                0x23 or 0x43 => 0.0,
                0x85 => ReadObject(depth),
                0x86 => ReadList(depth),
                _ => (object?)TextOf(kind) ?? throw new InvalidDataException("Valor RTON no admitido: 0x" + kind.ToString("x2"))
            };
        }
    }
}
