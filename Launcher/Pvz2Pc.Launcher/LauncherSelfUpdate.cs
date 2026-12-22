using System.Diagnostics;
using System.IO;
using System.Security.Cryptography;
using System.Text;

namespace Pvz2Pc.Launcher;

public static class LauncherSelfUpdate
{
    public const string LauncherFileName = "PVZ2 PC Native Launcher.exe";

    public static string ComputeSha256(string path)
    {
        using var sha = SHA256.Create();
        using var fs = File.OpenRead(path);
        return Convert.ToHexString(sha.ComputeHash(fs)).ToLowerInvariant();
    }

    public static bool IsCompatibleCandidate(string candidatePath, string currentExePath, out string reason, string? expectedHash = null)
    {
        reason = "";
        if (string.IsNullOrWhiteSpace(candidatePath) || !File.Exists(candidatePath))
        {
            reason = "El archivo no existe.";
            return false;
        }
        if (!candidatePath.EndsWith(".exe", StringComparison.OrdinalIgnoreCase))
        {
            reason = "El archivo no es un ejecutable (.exe).";
            return false;
        }
        try
        {
            var info = new FileInfo(candidatePath);
            if (info.Length < 100_000)
            {
                reason = "El archivo es demasiado pequeño para ser el launcher.";
                return false;
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            reason = "No se pudo leer el archivo: " + ex.Message;
            return false;
        }

        try
        {
            using var fs = File.OpenRead(candidatePath);
            var header = new byte[2];
            if (fs.Read(header, 0, 2) != 2 || header[0] != (byte)'M' || header[1] != (byte)'Z')
            {
                reason = "El archivo no es un ejecutable válido (cabecera MZ ausente).";
                return false;
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            reason = "No se pudo leer la cabecera del ejecutable: " + ex.Message;
            return false;
        }

        if (!UpdatePayloadInspector.TryValidatePeX64(candidatePath, out reason))
            return false;

        SemanticVersion candidateVersion = default;
        try
        {
            var versionInfo = FileVersionInfo.GetVersionInfo(candidatePath);
            string identity = ((versionInfo.ProductName ?? "") + " " + (versionInfo.FileDescription ?? "")).ToLowerInvariant();
            if (!identity.Contains("pvz2") || !identity.Contains("launcher"))
            {
                reason = "El ejecutable no es un Launcher compatible (identidad no reconocida).";
                return false;
            }
            string productVersion = (versionInfo.ProductVersion ?? "").Trim();
            int plus = productVersion.IndexOf('+');
            if (plus >= 0)
                productVersion = productVersion[..plus].Trim();
            if (!SemanticVersion.TryParse(productVersion, out candidateVersion))
            {
                reason = "El Launcher no declara una versión ProductVersion válida.";
                return false;
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or FileNotFoundException)
        {
            reason = "No se pudo leer la identidad del ejecutable: " + ex.Message;
            return false;
        }

        if (GitHubUpdater.IsOlderThanInstalled(candidateVersion, out string downgradeReason))
        {
            reason = downgradeReason;
            return false;
        }

        if (!string.IsNullOrWhiteSpace(expectedHash))
        {
            string actual = ComputeSha256(candidatePath);
            if (!string.Equals(actual, expectedHash, StringComparison.OrdinalIgnoreCase))
            {
                reason = "El SHA-256 no coincide con el esperado.";
                return false;
            }
        }

        // Avoid replacing the running executable with an identical or empty no-op? Not required.
        return true;
    }

    private static string EscapeBatchValue(string value) => value.Replace("%", "%%");

    /* Launcher-only self-update: wait for this process, back up the current
     * exe, copy the staged file over it, VERIFY the copy byte by byte with
     * fc /b (a truncated or corrupted copy is retried), and restart. If all
     * retries fail, the backup is restored AND the launcher is reopened, so a
     * failed update never leaves the player without a launcher. */
    public static string BuildUpdaterScript(string currentExePath, string targetPath, int processId, string updaterPath)
    {
        string current = EscapeBatchValue(currentExePath);
        string target = EscapeBatchValue(targetPath);
        var sb = new StringBuilder();
        sb.AppendLine("@echo off");
        sb.AppendLine("setlocal");
        sb.AppendLine("set \"PID=" + processId + "\"");
        sb.AppendLine("set \"CURRENT=" + current + "\"");
        sb.AppendLine("set \"TARGET=" + target + "\"");
        sb.AppendLine("set \"BACKUP=" + current + ".bak\"");
        sb.AppendLine(":wait");
        sb.AppendLine("\"%SystemRoot%\\System32\\tasklist.exe\" /FI \"PID eq %PID%\" /NH 2>nul | \"%SystemRoot%\\System32\\find.exe\" \" %PID% \" >nul");
        sb.AppendLine("if not errorlevel 1 ( \"%SystemRoot%\\System32\\ping.exe\" -n 2 127.0.0.1 >nul & goto wait )");
        sb.AppendLine("if exist \"%BACKUP%\" del /F /Q \"%BACKUP%\" >nul 2>nul");
        sb.AppendLine("copy /Y \"%CURRENT%\" \"%BACKUP%\" >nul");
        sb.AppendLine("if errorlevel 1 ( echo backup_failed & start \"\" \"%CURRENT%\" & exit /b 1 )");
        sb.AppendLine("set /a tries=0");
        sb.AppendLine(":copyloop");
        sb.AppendLine("copy /Y \"%TARGET%\" \"%CURRENT%\" >nul");
        sb.AppendLine("if errorlevel 1 goto retry");
        sb.AppendLine("\"%SystemRoot%\\System32\\fc.exe\" /b \"%TARGET%\" \"%CURRENT%\" >nul 2>nul");
        sb.AppendLine("if not errorlevel 1 goto start");
        sb.AppendLine(":retry");
        sb.AppendLine("set /a tries+=1");
        sb.AppendLine("if %tries% lss 10 ( \"%SystemRoot%\\System32\\ping.exe\" -n 2 127.0.0.1 >nul & goto copyloop )");
        sb.AppendLine("echo copy_failed; restoring");
        sb.AppendLine("copy /Y \"%BACKUP%\" \"%CURRENT%\" >nul");
        sb.AppendLine("(goto) 2>nul & del /F /Q \"%~f0\" >nul 2>nul & start \"\" \"%CURRENT%\" & exit /b 1");
        sb.AppendLine("exit /b 1");
        sb.AppendLine(":start");
        sb.AppendLine("if exist \"%TARGET%\" del /F /Q \"%TARGET%\" >nul 2>nul");
        sb.AppendLine("if exist \"%BACKUP%\" del /F /Q \"%BACKUP%\" >nul 2>nul");
        sb.AppendLine("(goto) 2>nul & del /F /Q \"%~f0\" >nul 2>nul & start \"\" \"%CURRENT%\" & exit /b 0");
        sb.AppendLine("exit /b 0");
        return sb.ToString();
    }

    public static void StageAndRestart(string sourcePath, string currentExePath, string stagingDir, out string updaterPath)
    {
        if (!IsCompatibleCandidate(sourcePath, currentExePath, out string reason))
            throw new InvalidDataException(reason);

        Directory.CreateDirectory(stagingDir);
        string target = Path.Combine(stagingDir, LauncherFileName);
        File.Copy(sourcePath, target, overwrite: true);

        if (ComputeSha256(target) != ComputeSha256(sourcePath))
            throw new IOException("La copia de preparación no coincide con el origen.");

        string updater = Path.Combine(stagingDir, "apply_update.cmd");
        string script = BuildUpdaterScript(currentExePath, target, Environment.ProcessId, updater);
        File.WriteAllText(updater, script, Encoding.ASCII);

        Process.Start(new ProcessStartInfo
        {
            FileName = "cmd.exe",
            Arguments = "/c \"" + updater + "\"",
            CreateNoWindow = true,
            UseShellExecute = false
        });

        updaterPath = updater;
    }
}
