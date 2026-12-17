using System.IO;
using System.Linq;
using System.Buffers.Binary;
using System.Globalization;
using System.Text;
using System.Xml;
using System.Xml.Linq;

namespace Pvz2Pc.Launcher;

public sealed record AndroidPackageMetadata(
    string PackageName,
    uint VersionCode,
    uint? VersionCodeMajor,
    string? VersionName)
{
    public ulong CombinedVersionCode =>
        ((ulong)(VersionCodeMajor ?? 0) << 32) | VersionCode;
}

public static class AndroidManifestReader
{
    private const ushort ResXmlType = 0x0003;
    private const ushort StringPoolType = 0x0001;
    private const ushort StartElementType = 0x0102;
    private const uint NoIndex = 0xFFFFFFFF;
    private const byte TypeString = 0x03;
    private const byte TypeIntDecimal = 0x10;
    private const byte TypeIntHex = 0x11;
    private const int MaximumManifestBytes = 16 * 1024 * 1024;
    private static readonly XNamespace AndroidNamespace = "http://schemas.android.com/apk/res/android";

    public static AndroidPackageMetadata Parse(byte[] data)
    {
        ArgumentNullException.ThrowIfNull(data);
        if (data.Length == 0 || data.Length > MaximumManifestBytes)
            throw new InvalidDataException("AndroidManifest.xml está vacío o supera 16 MiB.");

        if (data.AsSpan().TrimStartXmlWhitespace().StartsWith("<"u8))
            return ParseText(data);

        return ParseBinary(data);
    }

    private static AndroidPackageMetadata ParseText(byte[] data)
    {
        try
        {
            using var stream = new MemoryStream(data, writable: false);
            using var reader = XmlReader.Create(stream, new XmlReaderSettings
            {
                DtdProcessing = DtdProcessing.Prohibit,
                XmlResolver = null,
                MaxCharactersInDocument = MaximumManifestBytes
            });
            var document = XDocument.Load(reader);
            var root = document.Root;
            if (root == null || root.Name.LocalName != "manifest")
                throw new InvalidDataException("El elemento raíz del manifest no es <manifest>.");

            string? package = (string?)root.Attribute("package");
            string? versionCodeText = (string?)root.Attribute(AndroidNamespace + "versionCode")
                                      ?? (string?)root.Attribute("versionCode");
            string? majorText = (string?)root.Attribute(AndroidNamespace + "versionCodeMajor");
            string? versionName = (string?)root.Attribute(AndroidNamespace + "versionName")
                                  ?? (string?)root.Attribute("versionName");

            uint versionCode = ParseUInt32(versionCodeText, "versionCode", required: true)!.Value;
            uint? major = ParseUInt32(majorText, "versionCodeMajor", required: false);

            return Validate(package, versionCode, major, versionName);
        }
        catch (XmlException ex)
        {
            throw new InvalidDataException("XML de AndroidManifest.xml no válido: " + ex.Message, ex);
        }
    }

    private static AndroidPackageMetadata ParseBinary(byte[] data)
    {
        if (data.Length < 8)
            throw new InvalidDataException("AndroidManifest.xml binario demasiado pequeño.");

        ushort rootType = ReadU16(data, 0);
        ushort rootHeaderSize = ReadU16(data, 2);
        uint rootChunkSize = ReadU32(data, 4);
        if (rootType != ResXmlType || rootHeaderSize < 8 ||
            rootChunkSize < rootHeaderSize || rootChunkSize > data.Length)
        {
            throw new InvalidDataException("Cabecera RES_XML_TYPE no válida.");
        }

        int limit = checked((int)rootChunkSize);
        int offset = rootHeaderSize;
        List<string>? strings = null;
        string? packageName = null;
        string? versionName = null;
        uint? versionCode = null;
        uint? versionCodeMajor = null;
        bool foundManifest = false;

        while (offset < limit)
        {
            var chunk = ReadChunk(data, offset, limit);
            if (chunk.Type == StringPoolType)
            {
                strings = ParseStringPool(data, offset, chunk.Size, chunk.HeaderSize);
            }
            else if (chunk.Type == StartElementType)
            {
                if (strings == null)
                    throw new InvalidDataException("Start-element aparece antes del string pool.");
                if (chunk.HeaderSize < 16 || chunk.Size < 36)
                    throw new InvalidDataException("Start-element Android XML truncado.");

                uint nameIndex = ReadU32(data, offset + 20);
                string? elementName = GetString(strings, nameIndex);
                if (elementName == "manifest")
                {
                    ushort attributeStart = ReadU16(data, offset + 24);
                    ushort attributeSize = ReadU16(data, offset + 26);
                    ushort attributeCount = ReadU16(data, offset + 28);

                    if (attributeSize < 20 || attributeCount > 4096)
                        throw new InvalidDataException("Tabla de atributos del manifest no válida.");

                    int attributeBase = checked(offset + 16 + attributeStart);
                    int attributeEnd = checked(attributeBase + attributeCount * attributeSize);
                    if (attributeBase < offset + chunk.HeaderSize ||
                        attributeEnd > offset + chunk.Size)
                    {
                        throw new InvalidDataException("Atributos del manifest fuera de los límites.");
                    }

                    for (int i = 0; i < attributeCount; i++)
                    {
                        int position = checked(attributeBase + i * attributeSize);
                        string? attributeName = GetString(strings, ReadU32(data, position + 4));
                        uint rawIndex = ReadU32(data, position + 8);
                        ushort valueSize = ReadU16(data, position + 12);
                        byte valueType = data[position + 15];
                        uint valueData = ReadU32(data, position + 16);

                        if (valueSize < 8)
                            throw new InvalidDataException("Valor tipado de atributo demasiado pequeño.");

                        string? rawValue = GetString(strings, rawIndex);

                        switch (attributeName)
                        {
                            case "package":
                                packageName = rawValue ?? (valueType == TypeString
                                    ? GetString(strings, valueData)
                                    : null);
                                break;
                            case "versionName":
                                versionName = rawValue ?? (valueType == TypeString
                                    ? GetString(strings, valueData)
                                    : null);
                                break;
                            case "versionCode":
                                versionCode = ParseTypedUInt32(valueType, valueData, rawValue, "versionCode");
                                break;
                            case "versionCodeMajor":
                                versionCodeMajor = ParseTypedUInt32(valueType, valueData, rawValue, "versionCodeMajor");
                                break;
                        }
                    }

                    foundManifest = true;
                    break;
                }
            }

            offset = checked(offset + chunk.Size);
        }

        if (!foundManifest)
            throw new InvalidDataException("No se ha encontrado el elemento <manifest>.");

        if (versionCode == null)
            throw new InvalidDataException("Falta versionCode o no tiene un valor numérico válido.");

        return Validate(packageName, versionCode.Value, versionCodeMajor, versionName);
    }

    private static uint ParseTypedUInt32(byte type, uint value, string? raw, string name)
    {
        if (type == TypeIntDecimal || type == TypeIntHex)
            return value;

        if (raw != null)
            return ParseUInt32(raw, name, required: true)!.Value;

        throw new InvalidDataException(name + " no es un entero Android admitido.");
    }

    private static uint? ParseUInt32(string? value, string name, bool required)
    {
        if (string.IsNullOrWhiteSpace(value))
        {
            if (required)
                throw new InvalidDataException("Falta el atributo " + name + " del manifest.");
            return null;
        }

        NumberStyles style = value.StartsWith("0x", StringComparison.OrdinalIgnoreCase)
            ? NumberStyles.AllowHexSpecifier
            : NumberStyles.None;
        string input = style == NumberStyles.AllowHexSpecifier ? value[2..] : value;

        if (!uint.TryParse(input, style, CultureInfo.InvariantCulture, out uint parsed))
            throw new InvalidDataException(name + " no es un entero de 32 bits válido.");
        return parsed;
    }

    private static AndroidPackageMetadata Validate(
        string? package,
        uint versionCode,
        uint? versionCodeMajor,
        string? versionName)
    {
        if (string.IsNullOrWhiteSpace(package))
            throw new InvalidDataException("Falta el atributo package del manifest.");
        if (package.Length > 255 || package.Any(char.IsWhiteSpace))
            throw new InvalidDataException("El identificador package no tiene un formato admisible.");
        if (versionName?.Length > 128)
            throw new InvalidDataException("versionName supera 128 caracteres.");

        return new AndroidPackageMetadata(package.Trim(), versionCode, versionCodeMajor, versionName);
    }

    private static (ushort Type, ushort HeaderSize, int Size) ReadChunk(byte[] data, int offset, int limit)
    {
        if (offset < 0 || offset + 8 > limit)
            throw new InvalidDataException("Cabecera de chunk Android XML truncada.");

        ushort type = ReadU16(data, offset);
        ushort headerSize = ReadU16(data, offset + 2);
        uint rawSize = ReadU32(data, offset + 4);
        if (headerSize < 8 || rawSize < headerSize || rawSize > int.MaxValue ||
            (long)offset + rawSize > limit)
        {
            throw new InvalidDataException("Tamaño de chunk Android XML no válido.");
        }

        return (type, headerSize, (int)rawSize);
    }

    private static List<string> ParseStringPool(byte[] data, int offset, int chunkSize, int headerSize)
    {
        int end = checked(offset + chunkSize);
        if (headerSize < 28 || offset + headerSize > end)
            throw new InvalidDataException("Cabecera del string pool demasiado pequeña.");

        uint stringCountRaw = ReadU32(data, offset + 8);
        uint styleCountRaw = ReadU32(data, offset + 12);
        uint flags = ReadU32(data, offset + 16);
        uint stringsStartRaw = ReadU32(data, offset + 20);

        if (stringCountRaw > 1_000_000 || styleCountRaw > 1_000_000 ||
            stringCountRaw > int.MaxValue || styleCountRaw > int.MaxValue ||
            stringsStartRaw > int.MaxValue)
        {
            throw new InvalidDataException("El string pool contiene demasiadas entradas.");
        }

        int stringCount = (int)stringCountRaw;
        int styleCount = (int)styleCountRaw;
        int stringsStart = (int)stringsStartRaw;
        long offsetsEnd = (long)offset + headerSize + (long)stringCount * 4 + (long)styleCount * 4;

        if (offsetsEnd > end || stringsStart < headerSize || (long)offset + stringsStart > end)
            throw new InvalidDataException("Offsets del string pool fuera de los límites.");

        int offsetsStart = checked(offset + headerSize);
        int stringsBase = checked(offset + stringsStart);
        bool utf8 = (flags & 0x100) != 0;
        var result = new List<string>(stringCount);

        for (int i = 0; i < stringCount; i++)
        {
            uint relativeRaw = ReadU32(data, offsetsStart + i * 4);
            if (relativeRaw > int.MaxValue)
                throw new InvalidDataException("Offset de cadena fuera del rango admitido.");

            int position = checked(stringsBase + (int)relativeRaw);
            if (position < stringsBase || position >= end)
                throw new InvalidDataException("Offset de cadena fuera del string pool.");

            if (utf8)
            {
                (_, position) = ReadLength8(data, position, end);
                (int byteLength, position) = ReadLength8(data, position, end);
                if (position + byteLength >= end || data[position + byteLength] != 0)
                    throw new InvalidDataException("Cadena UTF-8 incompleta en el string pool.");

                try
                {
                    result.Add(new UTF8Encoding(false, true).GetString(data, position, byteLength));
                }
                catch (DecoderFallbackException ex)
                {
                    throw new InvalidDataException("Cadena UTF-8 inválida en AndroidManifest.xml.", ex);
                }
            }
            else
            {
                (int charLength, position) = ReadLength16(data, position, end);
                int byteLength = checked(charLength * 2);
                if ((long)position + byteLength + 2 > end ||
                    data[position + byteLength] != 0 || data[position + byteLength + 1] != 0)
                {
                    throw new InvalidDataException("Cadena UTF-16 incompleta en el string pool.");
                }

                try
                {
                    result.Add(new UnicodeEncoding(false, false, true).GetString(data, position, byteLength));
                }
                catch (DecoderFallbackException ex)
                {
                    throw new InvalidDataException("Cadena UTF-16 inválida en AndroidManifest.xml.", ex);
                }
            }
        }

        return result;
    }

    private static (int Length, int Next) ReadLength8(byte[] data, int offset, int limit)
    {
        if (offset >= limit)
            throw new InvalidDataException("Longitud UTF-8 truncada en el string pool.");

        byte first = data[offset];
        if ((first & 0x80) != 0)
        {
            if (offset + 2 > limit)
                throw new InvalidDataException("Longitud UTF-8 extendida truncada.");
            return (((first & 0x7F) << 8) | data[offset + 1], offset + 2);
        }

        return (first, offset + 1);
    }

    private static (int Length, int Next) ReadLength16(byte[] data, int offset, int limit)
    {
        if (offset + 2 > limit)
            throw new InvalidDataException("Longitud UTF-16 truncada en el string pool.");

        ushort first = ReadU16(data, offset);
        if ((first & 0x8000) != 0)
        {
            if (offset + 4 > limit)
                throw new InvalidDataException("Longitud UTF-16 extendida truncada.");
            ushort second = ReadU16(data, offset + 2);
            return (((first & 0x7FFF) << 16) | second, offset + 4);
        }

        return (first, offset + 2);
    }

    private static string? GetString(List<string> strings, uint index)
    {
        if (index == NoIndex)
            return null;
        if (index >= strings.Count)
            throw new InvalidDataException("Índice de cadena fuera del string pool.");
        return strings[(int)index];
    }

    private static ushort ReadU16(byte[] data, int offset)
    {
        if (offset < 0 || offset + 2 > data.Length)
            throw new InvalidDataException("Manifest truncado al leer un entero de 16 bits.");
        return BinaryPrimitives.ReadUInt16LittleEndian(data.AsSpan(offset, 2));
    }

    private static uint ReadU32(byte[] data, int offset)
    {
        if (offset < 0 || offset + 4 > data.Length)
            throw new InvalidDataException("Manifest truncado al leer un entero de 32 bits.");
        return BinaryPrimitives.ReadUInt32LittleEndian(data.AsSpan(offset, 4));
    }

    private static ReadOnlySpan<byte> TrimStartXmlWhitespace(this ReadOnlySpan<byte> data)
    {
        int index = 0;
        while (index < data.Length &&
               (data[index] == 0x20 || data[index] == 0x09 || data[index] == 0x0A || data[index] == 0x0D))
        {
            index++;
        }
        return data[index..];
    }
}
