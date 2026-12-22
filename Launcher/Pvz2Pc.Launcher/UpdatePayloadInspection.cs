using System.Diagnostics;
using System.IO;

namespace Pvz2Pc.Launcher;

public enum UpdatePayloadKind
{
    Unknown,
    Launcher,
    Installer
}

public sealed record UpdatePayloadInfo(
    UpdatePayloadKind Kind,
    long Size,
    string ProductName,
    string FileDescription,
    string OriginalFilename,
    string FileVersion,
    string ProductVersion,
    Version? NumericVersion,
    SemanticVersion? Version,
    string VersionText);

/* Shared inspection for the update dialog: it decides whether a selected EXE
 * is the official Launcher, the official product installer, or an unknown
 * file. It never decides by file name alone: identity, PE architecture and
 * version come from the executable itself. */
public static class UpdatePayloadInspector
{
    public const long MinLauncherSize = 100_000;
    public const long MinInstallerSize = 1_000_000;
    public const string InstallerProductName = "PvZ2 PC Native";
    public const string InstallerFileDescription = "Instalar PvZ2 PC Native";
    public const string InstallerOriginalFilename = "Instalar PvZ2 PC Native.dll";

    public static bool TryValidatePeX64(string path, out string reason)
    {
        reason = "";
        try
        {
            using var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read);
            if (fs.Length < 0x40)
            {
                reason = "El archivo no es un ejecutable Windows válido (cabecera PE incompleta).";
                return false;
            }

            var dos = new byte[2];
            if (fs.Read(dos, 0, 2) != 2 || dos[0] != (byte)'M' || dos[1] != (byte)'Z')
            {
                reason = "El archivo no es un ejecutable válido (cabecera MZ ausente).";
                return false;
            }

            fs.Position = 0x3C;
            var offsetBytes = new byte[4];
            if (fs.Read(offsetBytes, 0, 4) != 4)
            {
                reason = "El archivo no es un ejecutable Windows válido (cabecera PE incompleta).";
                return false;
            }
            int peOffset = BitConverter.ToInt32(offsetBytes, 0);
            if (peOffset < 0x40 || (long)peOffset + 26 > fs.Length)
            {
                reason = "El archivo no es un ejecutable Windows válido (cabecera PE ausente o dañada).";
                return false;
            }

            fs.Position = peOffset;
            var pe = new byte[26];
            int read = 0;
            while (read < pe.Length)
            {
                int n = fs.Read(pe, read, pe.Length - read);
                if (n <= 0)
                    break;
                read += n;
            }
            if (read < pe.Length || pe[0] != (byte)'P' || pe[1] != (byte)'E' || pe[2] != 0 || pe[3] != 0)
            {
                reason = "El archivo no es un ejecutable Windows válido (firma PE ausente).";
                return false;
            }

            ushort machine = BitConverter.ToUInt16(pe, 4);
            if (machine != 0x8664)
            {
                reason = $"El ejecutable no es x86-64 (arquitectura PE 0x{machine:X4}).";
                return false;
            }

            ushort magic = BitConverter.ToUInt16(pe, 24);
            if (magic != 0x20B)
            {
                reason = $"El ejecutable no es PE32+ de 64 bits (magic 0x{magic:X4}).";
                return false;
            }
            return true;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException or NotSupportedException)
        {
            reason = "No se pudo leer la cabecera del ejecutable: " + ex.Message;
            return false;
        }
    }

    public static bool TryInspect(string path, out UpdatePayloadInfo? info, out string reason)
    {
        info = null;
        reason = "";
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
        {
            reason = "El archivo no existe.";
            return false;
        }
        if (!path.EndsWith(".exe", StringComparison.OrdinalIgnoreCase))
        {
            reason = "El archivo no es un ejecutable (.exe).";
            return false;
        }

        long size;
        try
        {
            size = new FileInfo(path).Length;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            reason = "No se pudo leer el archivo: " + ex.Message;
            return false;
        }

        if (!TryValidatePeX64(path, out reason))
            return false;

        FileVersionInfo versionInfo;
        try
        {
            versionInfo = FileVersionInfo.GetVersionInfo(path);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or FileNotFoundException)
        {
            reason = "No se pudo leer la identidad del ejecutable: " + ex.Message;
            return false;
        }

        string product = (versionInfo.ProductName ?? "").Trim();
        string description = (versionInfo.FileDescription ?? "").Trim();
        string original = (versionInfo.OriginalFilename ?? "").Trim();

        bool isInstaller =
            string.Equals(product, InstallerProductName, StringComparison.OrdinalIgnoreCase) &&
            string.Equals(description, InstallerFileDescription, StringComparison.OrdinalIgnoreCase) &&
            string.Equals(original, InstallerOriginalFilename, StringComparison.OrdinalIgnoreCase);

        string launcherIdentity = (product + " " + description).ToLowerInvariant();
        bool isLauncher = launcherIdentity.Contains("pvz2") && launcherIdentity.Contains("launcher");

        UpdatePayloadKind kind = isInstaller
            ? UpdatePayloadKind.Installer
            : isLauncher ? UpdatePayloadKind.Launcher : UpdatePayloadKind.Unknown;
        if (kind == UpdatePayloadKind.Unknown)
        {
            reason = "El ejecutable no es un Launcher ni un instalador oficial de PvZ2 PC Native (identidad no reconocida).";
            return false;
        }

        Version? numeric = null;
        if (Version.TryParse((versionInfo.FileVersion ?? "").Trim(), out Version? parsedFileVersion))
            numeric = new Version(
                Math.Max(0, parsedFileVersion.Major),
                Math.Max(0, parsedFileVersion.Minor),
                Math.Max(0, parsedFileVersion.Build));

        string productVersionFull = (versionInfo.ProductVersion ?? "").Trim();
        string productVersionNormalized = productVersionFull;
        int plus = productVersionNormalized.IndexOf('+');
        if (plus >= 0)
            productVersionNormalized = productVersionNormalized[..plus].Trim();
        SemanticVersion? semantic = SemanticVersion.TryParse(productVersionNormalized, out SemanticVersion parsedSemantic)
            ? parsedSemantic
            : null;
        string versionText = semantic?.ToString() ?? productVersionNormalized;

        if (kind == UpdatePayloadKind.Installer)
        {
            if (numeric == null)
            {
                reason = "El instalador no declara una versión FileVersion válida.";
                return false;
            }
            if (semantic == null)
            {
                reason = "El instalador no declara una versión ProductVersion válida.";
                return false;
            }
            if (parsedSemantic.Major != numeric.Major ||
                parsedSemantic.Minor != numeric.Minor ||
                parsedSemantic.Patch != numeric.Build)
            {
                reason = "Las versiones FileVersion y ProductVersion del instalador no coinciden.";
                return false;
            }
            if (size < MinInstallerSize)
            {
                reason = "El archivo es demasiado pequeño para ser el instalador oficial.";
                return false;
            }
        }
        else if (size < MinLauncherSize)
        {
            reason = "El archivo es demasiado pequeño para ser el launcher.";
            return false;
        }

        info = new UpdatePayloadInfo(
            kind,
            size,
            product,
            description,
            original,
            versionInfo.FileVersion ?? "",
            productVersionFull,
            numeric,
            semantic,
            versionText);
        return true;
    }
}
