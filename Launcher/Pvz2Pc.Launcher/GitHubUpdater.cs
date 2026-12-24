using System.Diagnostics;
using System.IO;
using System.Net;
using System.Net.Http;
using System.Net.Http.Headers;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

public enum UpdateChannel
{
    Estable = 0,
    Beta = 1
}

public readonly record struct SemanticVersion(int Major, int Minor, int Patch, string PreRelease) : IComparable<SemanticVersion>
{
    public bool IsPreRelease => !string.IsNullOrEmpty(PreRelease);

    public static bool TryParse(string? raw, out SemanticVersion version)
    {
        version = default;
        if (string.IsNullOrWhiteSpace(raw))
            return false;

        string s = raw.Trim();
        if (s.StartsWith("v", StringComparison.OrdinalIgnoreCase))
            s = s[1..].Trim();

        // Normalize space-separated channels such as "0.3.6 Alfa" -> "0.3.6-alfa".
        Match m = Regex.Match(s, @"^(\d+)\.(\d+)(?:\.(\d+))?(?:[\s\-]+([0-9A-Za-z.\-]+))?$");
        if (!m.Success)
            return false;

        if (!int.TryParse(m.Groups[1].Value, out int major) ||
            !int.TryParse(m.Groups[2].Value, out int minor))
            return false;

        int patch = 0;
        if (m.Groups[3].Success && !int.TryParse(m.Groups[3].Value, out patch))
            return false;

        string pre = m.Groups[4].Success ? m.Groups[4].Value.Trim().ToLowerInvariant() : "";
        version = new SemanticVersion(major, minor, patch, pre);
        return true;
    }

    public int CompareTo(SemanticVersion other)
    {
        int c = Major.CompareTo(other.Major);
        if (c != 0) return c;
        c = Minor.CompareTo(other.Minor);
        if (c != 0) return c;
        c = Patch.CompareTo(other.Patch);
        if (c != 0) return c;

        bool thisPre = IsPreRelease;
        bool otherPre = other.IsPreRelease;
        if (!thisPre && !otherPre) return 0;
        if (!thisPre && otherPre) return 1;  // stable > pre-release
        if (thisPre && !otherPre) return -1; // pre-release < stable

        return ComparePreRelease(PreRelease, other.PreRelease);
    }

    private static int ComparePreRelease(string a, string b)
    {
        static (int rank, int num, string rest) Split(string s)
        {
            Match m = Regex.Match(s, @"^([a-z]+)[.\-]?(\d+)?(.*)$");
            string label = m.Success ? m.Groups[1].Value : s;
            int rank = label switch
            {
                "alfa" or "alpha" => 10,
                "beta" => 20,
                "rc" => 30,
                _ => 15
            };
            int num = m.Success && m.Groups[2].Success && int.TryParse(m.Groups[2].Value, out int n) ? n : 0;
            string rest = m.Success ? m.Groups[3].Value : "";
            return (rank, num, rest);
        }

        var pa = Split(a);
        var pb = Split(b);
        int c = pa.rank.CompareTo(pb.rank);
        if (c != 0) return c;
        if (pa.rank == 15)
        {
            c = string.CompareOrdinal(a, b);
            if (c != 0) return c;
        }
        c = pa.num.CompareTo(pb.num);
        if (c != 0) return c;
        return string.CompareOrdinal(pa.rest, pb.rest);
    }

    public override string ToString() =>
        IsPreRelease ? $"{Major}.{Minor}.{Patch}-{PreRelease}" : $"{Major}.{Minor}.{Patch}";
}

public sealed class GitHubReleaseDto
{
    [JsonPropertyName("tag_name")]
    public string TagName { get; set; } = "";

    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("body")]
    public string Body { get; set; } = "";

    [JsonPropertyName("draft")]
    public bool Draft { get; set; }

    [JsonPropertyName("prerelease")]
    public bool Prerelease { get; set; }

    [JsonPropertyName("published_at")]
    public string PublishedAt { get; set; } = "";

    [JsonPropertyName("html_url")]
    public string HtmlUrl { get; set; } = "";

    [JsonPropertyName("assets")]
    public List<GitHubAssetDto> Assets { get; set; } = [];
}

public sealed class GitHubAssetDto
{
    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("browser_download_url")]
    public string BrowserDownloadUrl { get; set; } = "";

    [JsonPropertyName("size")]
    public long Size { get; set; }

    [JsonPropertyName("digest")]
    public string? Digest { get; set; }
}

public sealed record UpdateCandidate(
    string TagName,
    SemanticVersion Version,
    string DisplayName,
    string ReleaseNotes,
    bool IsPreRelease,
    string HtmlUrl,
    string AssetName,
    string DownloadUrl,
    long ExpectedSize,
    string ExpectedSha256,
    string HashSource);

public sealed record UpdateCheckResult(
    bool Succeeded,
    bool UpdateAvailable,
    UpdateCandidate? Candidate,
    string Message,
    int StatusCode = 0);

public static class GitHubUpdater
{
    public const string OfficialOwner = "GERARD13AJ";
    public const string OfficialRepo = "PvZ2PCNative";
    public const string OfficialRepoUrl = "https://github.com/GERARD13AJ/PvZ2PCNative";
    public const string OfficialReleasesApiUrl = "https://api.github.com/repos/GERARD13AJ/PvZ2PCNative/releases?per_page=100";

    private static readonly Regex InstallerAssetRegex =
        new(@"^Instalar_PvZ2PCNative_[0-9A-Za-z.\-]+\.exe$", RegexOptions.IgnoreCase | RegexOptions.Compiled);

    private static readonly Regex Sha256HexRegex =
        new(@"\b([0-9a-fA-F]{64})\b", RegexOptions.Compiled);

    private static readonly HashSet<string> AllowedApiAndDownloadHosts = new(StringComparer.OrdinalIgnoreCase)
    {
        "api.github.com",
        "github.com",
        "objects.githubusercontent.com",
        "release-assets.githubusercontent.com"
    };

    public static UpdateChannel ParseChannel(string? value) =>
        string.Equals(value, "estable", StringComparison.OrdinalIgnoreCase)
            ? UpdateChannel.Estable
            : UpdateChannel.Beta;

    public static string ChannelToString(UpdateChannel channel) =>
        channel == UpdateChannel.Estable ? "estable" : "beta";

    public static bool IsAllowedOfficialUrl(string? url, out Uri? uri, bool requireOfficialRepoPath = false)
    {
        uri = null;
        if (string.IsNullOrWhiteSpace(url) || !Uri.TryCreate(url, UriKind.Absolute, out Uri? parsed))
            return false;
        if (!string.Equals(parsed.Scheme, Uri.UriSchemeHttps, StringComparison.OrdinalIgnoreCase))
            return false;
        if (!AllowedApiAndDownloadHosts.Contains(parsed.Host))
            return false;
        if (requireOfficialRepoPath && string.Equals(parsed.Host, "github.com", StringComparison.OrdinalIgnoreCase))
        {
            string expectedPrefix = $"/{OfficialOwner}/{OfficialRepo}/releases/download/";
            if (!parsed.AbsolutePath.StartsWith(expectedPrefix, StringComparison.OrdinalIgnoreCase))
                return false;
        }
        uri = parsed;
        return true;
    }

    public static string? ExtractSha256FromDigest(string? digest)
    {
        if (string.IsNullOrWhiteSpace(digest))
            return null;
        string s = digest.Trim();
        if (s.StartsWith("sha256:", StringComparison.OrdinalIgnoreCase))
            s = s[7..].Trim();
        return s.Length == 64 && Sha256HexRegex.IsMatch(s) ? s.ToLowerInvariant() : null;
    }

    public static string? ExtractSha256FromBody(string? body) => ExtractSha256FromBody(body, null);

    /* Release notes often list several SHA-256 values (zip, installer, engine).
     * When the asset name is given, its own hash wins: the hash on the line that
     * names the asset, or on the next non-empty line below it. Without that, a
     * "SHA-256:" line is used only when it points to exactly ONE distinct hash.
     * An ambiguous body returns null instead of a hash that belongs to another
     * file. */
    public static string? ExtractSha256FromBody(string? body, string? assetName)
    {
        if (string.IsNullOrWhiteSpace(body))
            return null;
        string[] lines = body.Replace("\r\n", "\n").Replace('\r', '\n').Split('\n');

        if (!string.IsNullOrWhiteSpace(assetName))
        {
            for (int i = 0; i < lines.Length; i++)
            {
                if (!lines[i].Contains(assetName, StringComparison.OrdinalIgnoreCase))
                    continue;
                Match m = Sha256HexRegex.Match(lines[i]);
                if (m.Success)
                    return m.Groups[1].Value.ToLowerInvariant();
                for (int j = i + 1; j < Math.Min(lines.Length, i + 3); j++)
                {
                    string next = lines[j].Trim();
                    if (next.Length == 0)
                        continue;
                    Match m2 = Sha256HexRegex.Match(next);
                    if (m2.Success)
                        return m2.Groups[1].Value.ToLowerInvariant();
                    break;
                }
            }
        }

        var found = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        for (int i = 0; i < lines.Length; i++)
        {
            string line = lines[i].Trim();
            if (!line.Contains("sha-256", StringComparison.OrdinalIgnoreCase) &&
                !line.Contains("sha256", StringComparison.OrdinalIgnoreCase))
                continue;
            foreach (Match m in Sha256HexRegex.Matches(line))
                found.Add(m.Groups[1].Value.ToLowerInvariant());

            /* "SHA-256:" label with the hash on the next non-empty line. */
            if (Sha256HexRegex.IsMatch(line))
                continue;
            string trimmedEnd = line.TrimEnd('*', '_', '`', ' ');
            if (!trimmedEnd.EndsWith(":", StringComparison.Ordinal) &&
                !trimmedEnd.EndsWith("sha-256", StringComparison.OrdinalIgnoreCase) &&
                !trimmedEnd.EndsWith("sha256", StringComparison.OrdinalIgnoreCase))
                continue;
            for (int j = i + 1; j < Math.Min(lines.Length, i + 3); j++)
            {
                string next = lines[j].Trim();
                if (next.Length == 0)
                    continue;
                Match m = Sha256HexRegex.Match(next);
                if (m.Success)
                    found.Add(m.Groups[1].Value.ToLowerInvariant());
                break;
            }
        }
        return found.Count == 1 ? found.First() : null;
    }

    public static bool IsOlderThanInstalled(SemanticVersion candidate, out string message)
    {
        message = "";
        if (!SemanticVersion.TryParse(AppInfo.DisplayVersion, out SemanticVersion current))
            return false;
        if (candidate.CompareTo(current) >= 0)
            return false;
        message = $"El archivo corresponde a la versión {candidate}, anterior a la instalada ({current}). No se aplica una versión anterior como actualización.";
        return true;
    }

    public static string ExpectedInstallerAssetName(SemanticVersion version) =>
        $"Instalar_PvZ2PCNative_{version}.exe";

    public static bool TrySelectInstallerAsset(GitHubReleaseDto release, out UpdateCandidate? candidate, out string error)
    {
        candidate = null;
        error = "";

        if (!SemanticVersion.TryParse(release.TagName, out SemanticVersion ver))
        {
            error = "La etiqueta de la Release no tiene una versión válida: " + release.TagName;
            return false;
        }

        string expectedName = ExpectedInstallerAssetName(ver);
        GitHubAssetDto? asset = release.Assets.FirstOrDefault(a =>
            !string.IsNullOrWhiteSpace(a.Name) &&
            string.Equals(a.Name.Trim(), expectedName, StringComparison.OrdinalIgnoreCase));

        if (asset == null)
        {
            bool otherInstaller = release.Assets.Any(a =>
                !string.IsNullOrWhiteSpace(a.Name) && InstallerAssetRegex.IsMatch(a.Name.Trim()));
            error = otherInstaller
                ? $"La Release {release.TagName} no contiene el asset oficial esperado ({expectedName})."
                : $"La Release {release.TagName} no contiene un instalador oficial (Instalar_PvZ2PCNative_*.exe).";
            return false;
        }

        if (!IsAllowedOfficialUrl(asset.BrowserDownloadUrl, out _, requireOfficialRepoPath: true))
        {
            error = "La URL de descarga del instalador no pertenece al repositorio oficial.";
            return false;
        }

        string? digestHash = ExtractSha256FromDigest(asset.Digest);
        string? bodyHash = ExtractSha256FromBody(release.Body, asset.Name);

        if (digestHash != null && bodyHash != null && !string.Equals(digestHash, bodyHash, StringComparison.OrdinalIgnoreCase))
        {
            error = "Conflicto de integridad: el SHA-256 del asset (digest) no coincide con el SHA-256 de las notas de la Release.";
            return false;
        }

        string? expectedHash = digestHash ?? bodyHash;
        if (string.IsNullOrEmpty(expectedHash))
        {
            error = $"La Release {release.TagName} no publica un hash SHA-256 verificable para {asset.Name}.";
            return false;
        }

        string hashSource = digestHash != null ? "GitHub API digest" : "Notas de la Release";
        candidate = new UpdateCandidate(
            TagName: release.TagName,
            Version: ver,
            DisplayName: string.IsNullOrWhiteSpace(release.Name) ? release.TagName : release.Name.Trim(),
            ReleaseNotes: release.Body ?? "",
            IsPreRelease: release.Prerelease,
            HtmlUrl: release.HtmlUrl ?? OfficialRepoUrl + "/releases",
            AssetName: asset.Name.Trim(),
            DownloadUrl: asset.BrowserDownloadUrl.Trim(),
            ExpectedSize: asset.Size,
            ExpectedSha256: expectedHash,
            HashSource: hashSource);
        return true;
    }

    public static UpdateCheckResult SelectBestUpdateFromJson(string json, SemanticVersion currentVersion, UpdateChannel channel)
    {
        List<GitHubReleaseDto>? releases;
        try
        {
            releases = JsonSerializer.Deserialize<List<GitHubReleaseDto>>(json);
        }
        catch (JsonException ex)
        {
            return new UpdateCheckResult(false, false, null, "Respuesta JSON de GitHub no válida: " + ex.Message);
        }

        if (releases == null || releases.Count == 0)
            return new UpdateCheckResult(true, false, null, "Todavía no hay publicaciones en GitHub para el canal seleccionado.");

        UpdateCandidate? best = null;
        string? lastAssetError = null;
        bool anyMatchingChannel = false;

        foreach (GitHubReleaseDto rel in releases)
        {
            if (rel.Draft)
                continue;
            if (channel == UpdateChannel.Estable && rel.Prerelease)
                continue;
            anyMatchingChannel = true;

            if (!TrySelectInstallerAsset(rel, out UpdateCandidate? cand, out string assetErr))
            {
                lastAssetError = assetErr;
                continue;
            }
            if (cand == null)
                continue;

            if (best == null || cand.Version.CompareTo(best.Version) > 0)
                best = cand;
        }

        if (!anyMatchingChannel)
        {
            string label = channel == UpdateChannel.Estable ? "ESTABLE" : "BETA";
            return new UpdateCheckResult(true, false, null, $"No hay versiones publicadas en el canal {label}.");
        }

        if (best == null)
        {
            return new UpdateCheckResult(false, false, null,
                lastAssetError ?? "No se encontró ninguna Release con instalador oficial válido.");
        }

        if (best.Version.CompareTo(currentVersion) > 0)
        {
            return new UpdateCheckResult(true, true, best,
                $"Nueva versión disponible: {best.DisplayName} ({best.Version}).");
        }

        return new UpdateCheckResult(true, false, best,
            $"Ya tienes la última versión disponible para este canal ({currentVersion}).");
    }

    public static string GetEffectiveApiUrl()
    {
        string? configured = PublicPackage.Current?.UpdateManifestUrl;
        if (!string.IsNullOrWhiteSpace(configured) && IsAllowedOfficialUrl(configured, out _))
            return configured.Trim();
        return OfficialReleasesApiUrl;
    }

    public static HttpClient CreateHttpClient(TimeSpan timeout)
    {
        var handler = new HttpClientHandler
        {
            AllowAutoRedirect = false,
            AutomaticDecompression = DecompressionMethods.GZip | DecompressionMethods.Deflate
        };
        var client = new HttpClient(handler)
        {
            Timeout = timeout
        };
        client.DefaultRequestHeaders.UserAgent.Add(new ProductInfoHeaderValue("PvZ2PCNative-Launcher", AppInfo.Version));
        client.DefaultRequestHeaders.Accept.Add(new MediaTypeWithQualityHeaderValue("application/vnd.github+json"));
        client.DefaultRequestHeaders.TryAddWithoutValidation("X-GitHub-Api-Version", "2022-11-28");
        return client;
    }

    public static async Task<UpdateCheckResult> CheckForUpdatesAsync(
        UpdateChannel channel,
        CancellationToken ct = default,
        HttpClient? httpClient = null,
        string? apiUrlOverride = null)
    {
        string apiUrl = apiUrlOverride ?? GetEffectiveApiUrl();
        if (!IsAllowedOfficialUrl(apiUrl, out Uri? uri) || uri == null)
            return new UpdateCheckResult(false, false, null, "La URL de actualización no es HTTPS o no pertenece al repositorio oficial.");

        if (!SemanticVersion.TryParse(AppInfo.DisplayVersion, out SemanticVersion current))
            return new UpdateCheckResult(false, false, null, "Versión local no válida: " + AppInfo.DisplayVersion);

        bool ownsClient = httpClient == null;
        HttpClient client = httpClient ?? CreateHttpClient(TimeSpan.FromSeconds(15));
        try
        {
            using HttpResponseMessage response = await GetFollowingAllowedRedirectsAsync(client, uri, ct);
            int code = (int)response.StatusCode;
            if (response.StatusCode == HttpStatusCode.Forbidden || response.StatusCode == (HttpStatusCode)429)
            {
                return new UpdateCheckResult(false, false, null,
                    "GitHub ha limitado temporalmente las consultas (rate limit). Inténtalo de nuevo en unos minutos.", code);
            }
            if (!response.IsSuccessStatusCode)
            {
                return new UpdateCheckResult(false, false, null,
                    $"GitHub respondió con un error HTTP {code} ({response.ReasonPhrase}).", code);
            }

            string json = await response.Content.ReadAsStringAsync(ct);
            return SelectBestUpdateFromJson(json, current, channel);
        }
        catch (OperationCanceledException) when (!ct.IsCancellationRequested)
        {
            return new UpdateCheckResult(false, false, null, "Tiempo de espera agotado al consultar GitHub.");
        }
        catch (HttpRequestException ex)
        {
            return new UpdateCheckResult(false, false, null, "No se pudo conectar con GitHub: " + ex.Message);
        }
        catch (Exception ex) when (ex is IOException or InvalidOperationException)
        {
            return new UpdateCheckResult(false, false, null, "Error al consultar actualizaciones: " + ex.Message);
        }
        finally
        {
            if (ownsClient)
                client.Dispose();
        }
    }

    private static async Task<HttpResponseMessage> GetFollowingAllowedRedirectsAsync(
        HttpClient client,
        Uri initialUri,
        CancellationToken ct,
        HttpCompletionOption completion = HttpCompletionOption.ResponseContentRead)
    {
        Uri current = initialUri;
        for (int hop = 0; hop < 5; hop++)
        {
            if (!IsAllowedOfficialUrl(current.AbsoluteUri, out _))
                throw new InvalidOperationException("Redirección bloqueada hacia un host no autorizado: " + current.Host);

            var req = new HttpRequestMessage(HttpMethod.Get, current);
            HttpResponseMessage resp = await client.SendAsync(req, completion, ct);
            if (resp.StatusCode is HttpStatusCode.MovedPermanently or HttpStatusCode.Found
                or HttpStatusCode.SeeOther or HttpStatusCode.TemporaryRedirect or HttpStatusCode.PermanentRedirect)
            {
                Uri? location = resp.Headers.Location;
                resp.Dispose();
                if (location == null)
                    throw new InvalidOperationException("Redirección sin destino.");
                current = location.IsAbsoluteUri ? location : new Uri(current, location);
                continue;
            }
            return resp;
        }
        throw new InvalidOperationException("Demasiadas redirecciones al conectar con GitHub.");
    }

    public static async Task<string> DownloadAndVerifyInstallerAsync(
        UpdateCandidate candidate,
        string stagingDir,
        IProgress<(long downloaded, long total)>? progress,
        CancellationToken ct,
        HttpClient? httpClient = null)
    {
        if (!IsAllowedOfficialUrl(candidate.DownloadUrl, out Uri? uri, requireOfficialRepoPath: true) || uri == null)
            throw new InvalidOperationException("URL de descarga no autorizada.");

        if (string.IsNullOrWhiteSpace(candidate.ExpectedSha256) || candidate.ExpectedSha256.Length != 64)
            throw new InvalidDataException("Falta el hash SHA-256 esperado para verificar la descarga.");

        string safeName = Path.GetFileName(candidate.AssetName);
        if (!InstallerAssetRegex.IsMatch(safeName))
            throw new InvalidDataException("Nombre de instalador no válido: " + candidate.AssetName);
        if (!string.Equals(safeName, ExpectedInstallerAssetName(candidate.Version), StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("El asset no corresponde al instalador oficial esperado: " + candidate.AssetName);

        Directory.CreateDirectory(stagingDir);
        /* It has to end in .exe: the identity check refuses any other name. With ".part", 0.3.8 to 0.3.13
         * downloaded every update whole and then refused it. */
        string partPath = Path.Combine(stagingDir, Path.GetFileNameWithoutExtension(safeName) + ".part.exe");
        string finalPath = Path.Combine(stagingDir, safeName);

        try { if (File.Exists(partPath)) File.Delete(partPath); } catch (IOException) { }

        bool ownsClient = httpClient == null;
        HttpClient client = httpClient ?? CreateHttpClient(TimeSpan.FromMinutes(10));
        try
        {
            using HttpResponseMessage response = await GetFollowingAllowedRedirectsAsync(
                client, uri, ct, HttpCompletionOption.ResponseHeadersRead);

            if (!response.IsSuccessStatusCode)
                throw new HttpRequestException($"Error HTTP {(int)response.StatusCode} al descargar el instalador.");

            long total = response.Content.Headers.ContentLength ?? candidate.ExpectedSize;
            /* Refuse an obviously wrong file before downloading it. Skip the
             * check when a content encoding is present: then the header is the
             * compressed length, not the file length. */
            if (candidate.ExpectedSize > 0 &&
                response.Content.Headers.ContentLength is long headerLength &&
                response.Content.Headers.ContentEncoding.Count == 0 &&
                headerLength != candidate.ExpectedSize)
            {
                throw new InvalidDataException(
                    $"El tamaño anunciado ({headerLength} bytes) no coincide con el publicado en la Release ({candidate.ExpectedSize} bytes).");
            }
            long downloaded = 0;

            using (Stream netStream = await response.Content.ReadAsStreamAsync(ct))
            using (var fileStream = new FileStream(partPath, FileMode.Create, FileAccess.Write, FileShare.None, 81920, true))
            {
                byte[] buffer = new byte[81920];
                int read;
                while ((read = await netStream.ReadAsync(buffer, ct)) > 0)
                {
                    await fileStream.WriteAsync(buffer.AsMemory(0, read), ct);
                    downloaded += read;
                    progress?.Report((downloaded, total));
                }
            }

            if (candidate.ExpectedSize > 0 && downloaded != candidate.ExpectedSize)
                throw new InvalidDataException($"Descarga incompleta ({downloaded} de {candidate.ExpectedSize} bytes).");

            if (!VerifyInstallerFile(partPath, candidate.ExpectedSha256, out string reason, candidate.ExpectedSize, candidate.Version))
                throw new InvalidDataException(reason);

            if (File.Exists(finalPath))
                File.Delete(finalPath);
            File.Move(partPath, finalPath);
            return finalPath;
        }
        catch
        {
            try { if (File.Exists(partPath)) File.Delete(partPath); } catch (IOException) { }
            throw;
        }
        finally
        {
            if (ownsClient)
                client.Dispose();
        }
    }

    public static bool VerifyInstallerFile(
        string path,
        string expectedSha256,
        out string reason,
        long expectedSize = 0,
        SemanticVersion? expectedVersion = null)
    {
        reason = "";
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
        {
            reason = "El instalador descargado no existe.";
            return false;
        }

        FileInfo info = new(path);
        if (info.Length < 1_000_000)
        {
            reason = "El archivo es demasiado pequeño para ser el instalador oficial.";
            return false;
        }
        if (expectedSize > 0 && info.Length != expectedSize)
        {
            reason = $"El tamaño del instalador no coincide con el esperado (esperado {expectedSize} bytes, obtenido {info.Length} bytes).";
            return false;
        }

        try
        {
            using var fs = File.OpenRead(path);
            byte[] header = new byte[2];
            if (fs.Read(header, 0, 2) != 2 || header[0] != (byte)'M' || header[1] != (byte)'Z')
            {
                reason = "El instalador no es un ejecutable Windows válido (cabecera MZ ausente).";
                return false;
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            reason = "No se pudo leer el instalador: " + ex.Message;
            return false;
        }

        string actualHex = LauncherSelfUpdate.ComputeSha256(path);
        string expectedHex = (expectedSha256 ?? "").Trim().ToLowerInvariant();
        if (expectedHex.Length != 64 || !Sha256HexRegex.IsMatch(expectedHex))
        {
            reason = "El hash SHA-256 esperado no tiene un formato válido.";
            return false;
        }

        byte[] actualBytes = Encoding.ASCII.GetBytes(actualHex);
        byte[] expectedBytes = Encoding.ASCII.GetBytes(expectedHex);
        if (!CryptographicOperations.FixedTimeEquals(actualBytes, expectedBytes))
        {
            reason = $"El SHA-256 no coincide (esperado {expectedHex[..12]}…, obtenido {actualHex[..12]}…).";
            return false;
        }

        if (!UpdatePayloadInspector.TryInspect(path, out UpdatePayloadInfo? payload, out string identityReason) || payload == null)
        {
            reason = identityReason;
            return false;
        }
        if (payload.Kind != UpdatePayloadKind.Installer)
        {
            reason = "El archivo no parece ser un instalador oficial de PvZ2 PC Native (identidad no reconocida).";
            return false;
        }
        if (expectedVersion != null && payload.Version == null)
        {
            reason = "El instalador no dice una versión válida.";
            return false;
        }
        if (expectedVersion is SemanticVersion wanted && payload.Version is SemanticVersion actual &&
            actual.CompareTo(wanted) != 0)
        {
            reason = $"La versión del instalador ({actual}) no coincide con la esperada ({wanted}).";
            return false;
        }

        return true;
    }

    public static async Task<string> FetchReleasesJsonAsync(HttpClient client, Uri uri, CancellationToken ct)
    {
        using HttpResponseMessage response = await GetFollowingAllowedRedirectsAsync(client, uri, ct);
        int code = (int)response.StatusCode;
        if (response.StatusCode == HttpStatusCode.Forbidden || response.StatusCode == (HttpStatusCode)429)
            throw new HttpRequestException("GitHub ha limitado temporalmente las consultas (rate limit).");
        if (!response.IsSuccessStatusCode)
            throw new HttpRequestException($"GitHub respondió con HTTP {code} ({response.ReasonPhrase}).");
        return await response.Content.ReadAsStringAsync(ct);
    }

    /* A path is written inside "set \"VAR=...\"". A percent sign would be expanded
     * when the script runs, so double it to keep it literal. */
    private static string EscapeBatchValue(string value) => value.Replace("%", "%%");

    /* Staged application of a verified installer (full product update: Launcher +
     * engine + tools). The script waits for this exact launcher process, backs up
     * the COMPLETE Launcher and JUGAR folders, runs the installer again (it
     * re-verifies size, hash and identity), retries on a locked file, and only
     * reports OK when the new Launcher exists. On any failure it restores both
     * folders from the complete backups, writes FAIL and reopens the launcher.
     * Datos\ (profiles, saves, mods, settings, logs) is never touched. The result
     * is written to update_result.txt and shown on the next launcher start; the
     * in-progress marker is removed only when the attempt ends. */
    public static string BuildInstallerUpdateScript(string packageRoot, string installerExePath, int processId)
    {
        string launcherExe = EscapeBatchValue(Path.Combine(packageRoot, "Launcher", LauncherSelfUpdate.LauncherFileName));
        string bkLauncher = EscapeBatchValue(Path.Combine(packageRoot, "Launcher.bak"));
        string bkEngine = EscapeBatchValue(Path.Combine(packageRoot, "JUGAR.bak"));
        string resultFile = EscapeBatchValue(Path.Combine(packageRoot, UpdateRecovery.ResultFileName));
        string markerFile = EscapeBatchValue(Path.Combine(packageRoot, UpdateRecovery.InProgressFileName));
        string pkg = EscapeBatchValue(packageRoot);
        string inst = EscapeBatchValue(installerExePath);
        var sb = new StringBuilder();
        sb.AppendLine("@echo off");
        sb.AppendLine("setlocal");
        sb.AppendLine("set \"PID=" + processId + "\"");
        sb.AppendLine("set \"PKG=" + pkg + "\"");
        sb.AppendLine("set \"INST=" + inst + "\"");
        sb.AppendLine("set \"LAUNCHER=" + launcherExe + "\"");
        sb.AppendLine("set \"BK_LAUNCHER=" + bkLauncher + "\"");
        sb.AppendLine("set \"BK_JUGAR=" + bkEngine + "\"");
        sb.AppendLine("set \"RESULT=" + resultFile + "\"");
        sb.AppendLine("set \"MARKER=" + markerFile + "\"");
        sb.AppendLine(":wait");
        sb.AppendLine("\"%SystemRoot%\\System32\\tasklist.exe\" /FI \"PID eq %PID%\" /NH 2>nul | \"%SystemRoot%\\System32\\find.exe\" \" %PID% \" >nul");
        sb.AppendLine("if not errorlevel 1 ( \"%SystemRoot%\\System32\\ping.exe\" -n 2 127.0.0.1 >nul & goto wait )");
        sb.AppendLine("if exist \"%RESULT%\" del /F /Q \"%RESULT%\" >nul 2>nul");
        sb.AppendLine("if exist \"%BK_LAUNCHER%\" rmdir /S /Q \"%BK_LAUNCHER%\" >nul 2>nul");
        sb.AppendLine("if exist \"%BK_JUGAR%\" rmdir /S /Q \"%BK_JUGAR%\" >nul 2>nul");
        sb.AppendLine("if not exist \"%PKG%\\Launcher\" goto rollback");
        /* Complete backups first (.tmp, then renamed): a half copy never becomes a backup. */
        sb.AppendLine("if exist \"%BK_LAUNCHER%.tmp\" rmdir /S /Q \"%BK_LAUNCHER%.tmp\" >nul 2>nul");
        sb.AppendLine("xcopy /E /I /Y /Q \"%PKG%\\Launcher\" \"%BK_LAUNCHER%.tmp\" >nul");
        sb.AppendLine("if errorlevel 1 goto rollback");
        sb.AppendLine("move /Y \"%BK_LAUNCHER%.tmp\" \"%BK_LAUNCHER%\" >nul");
        sb.AppendLine("if errorlevel 1 goto rollback");
        sb.AppendLine("if not exist \"%PKG%\\JUGAR\" goto backup_done");
        sb.AppendLine("if exist \"%BK_JUGAR%.tmp\" rmdir /S /Q \"%BK_JUGAR%.tmp\" >nul 2>nul");
        sb.AppendLine("xcopy /E /I /Y /Q \"%PKG%\\JUGAR\" \"%BK_JUGAR%.tmp\" >nul");
        sb.AppendLine("if errorlevel 1 goto rollback");
        sb.AppendLine("move /Y \"%BK_JUGAR%.tmp\" \"%BK_JUGAR%\" >nul");
        sb.AppendLine("if errorlevel 1 goto rollback");
        sb.AppendLine(":backup_done");
        sb.AppendLine("set /a install_tries=0");
        sb.AppendLine(":try_install");
        sb.AppendLine("\"%INST%\" --instalar-en \"%PKG%\"");
        sb.AppendLine("if not errorlevel 1 goto verify_installed");
        sb.AppendLine("set /a install_tries+=1");
        sb.AppendLine("if %install_tries% lss 4 ( \"%SystemRoot%\\System32\\ping.exe\" -n 3 127.0.0.1 >nul & goto try_install )");
        sb.AppendLine("goto rollback");
        sb.AppendLine(":verify_installed");
        sb.AppendLine("if not exist \"%LAUNCHER%\" goto rollback");
        sb.AppendLine("echo OK> \"%RESULT%\"");
        sb.AppendLine("if exist \"%MARKER%\" del /F /Q \"%MARKER%\" >nul 2>nul");
        sb.AppendLine("if exist \"%BK_LAUNCHER%\" rmdir /S /Q \"%BK_LAUNCHER%\" >nul 2>nul");
        sb.AppendLine("if exist \"%BK_JUGAR%\" rmdir /S /Q \"%BK_JUGAR%\" >nul 2>nul");
        sb.AppendLine("if exist \"%~dp0Instalar_*.exe\" del /F /Q \"%~dp0Instalar_*.exe\" >nul 2>nul");
        sb.AppendLine("(goto) 2>nul & del /F /Q \"%~f0\" >nul 2>nul & start \"\" \"%LAUNCHER%\" & exit /b 0");
        sb.AppendLine("exit /b 0");
        sb.AppendLine(":rollback");
        sb.AppendLine("if exist \"%BK_LAUNCHER%\" (");
        sb.AppendLine("  if exist \"%PKG%\\Launcher\" rmdir /S /Q \"%PKG%\\Launcher\" >nul 2>nul");
        sb.AppendLine("  xcopy /E /I /Y /Q \"%BK_LAUNCHER%\" \"%PKG%\\Launcher\" >nul");
        sb.AppendLine(")");
        sb.AppendLine("if exist \"%BK_JUGAR%\" (");
        sb.AppendLine("  if exist \"%PKG%\\JUGAR\" rmdir /S /Q \"%PKG%\\JUGAR\" >nul 2>nul");
        sb.AppendLine("  xcopy /E /I /Y /Q \"%BK_JUGAR%\" \"%PKG%\\JUGAR\" >nul");
        sb.AppendLine(")");
        sb.AppendLine("if exist \"%BK_LAUNCHER%\" rmdir /S /Q \"%BK_LAUNCHER%\" >nul 2>nul");
        sb.AppendLine("if exist \"%BK_JUGAR%\" rmdir /S /Q \"%BK_JUGAR%\" >nul 2>nul");
        sb.AppendLine("if exist \"%BK_LAUNCHER%.tmp\" rmdir /S /Q \"%BK_LAUNCHER%.tmp\" >nul 2>nul");
        sb.AppendLine("if exist \"%BK_JUGAR%.tmp\" rmdir /S /Q \"%BK_JUGAR%.tmp\" >nul 2>nul");
        sb.AppendLine("if exist \"%MARKER%\" del /F /Q \"%MARKER%\" >nul 2>nul");
        sb.AppendLine("echo FAIL> \"%RESULT%\"");
        sb.AppendLine("(goto) 2>nul & del /F /Q \"%~f0\" >nul 2>nul & if exist \"%LAUNCHER%\" start \"\" \"%LAUNCHER%\" & exit /b 1");
        sb.AppendLine("exit /b 1");
        return sb.ToString();
    }

    private static bool RunsFromPackageLauncher(string packageRoot)
    {
        try
        {
            string? exe = Environment.ProcessPath;
            if (string.IsNullOrWhiteSpace(exe))
                return false;
            string expected = Path.GetFullPath(Path.Combine(packageRoot, "Launcher", LauncherSelfUpdate.LauncherFileName));
            return string.Equals(Path.GetFullPath(exe), expected, StringComparison.OrdinalIgnoreCase);
        }
        catch (Exception ex) when (ex is ArgumentException or NotSupportedException or PathTooLongException or IOException)
        {
            return false;
        }
    }

    public static void StageInstallerAndApply(
        string verifiedInstallerPath,
        string expectedSha256,
        string stagingDir,
        long expectedSize = 0,
        SemanticVersion? expectedVersion = null)
    {
        if (!VerifyInstallerFile(verifiedInstallerPath, expectedSha256, out string reason, expectedSize, expectedVersion))
            throw new InvalidDataException(reason);
        if (expectedVersion is SemanticVersion wanted && IsOlderThanInstalled(wanted, out string downgradeReason))
            throw new InvalidDataException(downgradeReason);

        string? packageRoot = PublicPackage.Current?.RootDirectory;
        if (string.IsNullOrWhiteSpace(packageRoot) || !Directory.Exists(packageRoot) || !RunsFromPackageLauncher(packageRoot))
        {
            // Running outside an installed package: open the verified installer GUI directly.
            Process.Start(new ProcessStartInfo
            {
                FileName = verifiedInstallerPath,
                UseShellExecute = true,
                WorkingDirectory = Path.GetDirectoryName(verifiedInstallerPath)!
            });
            return;
        }

        Directory.CreateDirectory(stagingDir);
        string scriptPath = Path.Combine(stagingDir, "apply_installer_update.cmd");
        string script = BuildInstallerUpdateScript(packageRoot, verifiedInstallerPath, Environment.ProcessId);
        File.WriteAllText(scriptPath, script, Encoding.ASCII);
        try
        {
            File.WriteAllText(Path.Combine(packageRoot, UpdateRecovery.InProgressFileName),
                DateTime.UtcNow.ToString("O"));
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            // The update still works without the marker; only the interrupted-update notice is lost.
        }

        Process.Start(new ProcessStartInfo
        {
            FileName = "cmd.exe",
            Arguments = "/c \"" + scriptPath + "\"",
            CreateNoWindow = true,
            UseShellExecute = false
        });
    }
}
