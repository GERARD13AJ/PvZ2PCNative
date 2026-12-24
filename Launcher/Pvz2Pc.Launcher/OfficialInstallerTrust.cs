using System.IO;
using System.Net.Http;
using System.Text.Json;

namespace Pvz2Pc.Launcher;

public enum InstallerTrustStatus
{
    Verified,
    RejectedInvalid,
    HashMismatch,
    Unverified
}

public sealed record TrustedInstallerRelease(
    string VersionText,
    string AssetName,
    long Size,
    string Sha256,
    string Source);

public sealed record InstallerTrustResult(
    InstallerTrustStatus Status,
    TrustedInstallerRelease? Trust,
    string Message)
{
    public bool Verified => Status == InstallerTrustStatus.Verified;

    /* An installer of this program that is not a published one: the player decides, after the
     * warning screen (RiskyInstallerWindow). Any other file is still refused: it cannot update anything. */
    public bool MayInstallAtOwnRisk => Status is InstallerTrustStatus.Unverified or InstallerTrustStatus.HashMismatch;

    public string RiskReason => Status == InstallerTrustStatus.HashMismatch
        ? "NO ES el archivo que se publicó: dice ser una versión oficial, pero su contenido es distinto. Puede estar manipulado.\n" + Message
        : "Nadie puede confirmar de dónde sale este instalador. Dice ser PvZ2 PC Native, pero no se ha podido comprobar que sea una versión publicada.\n" + Message;
}

/* What the player is about to install, in words: always the whole file name, then the version the file
 * says it is. The name can be anything, so a number in it that does not match is pointed out. */
public static class InstallerNaming
{
    public static string FileName(string path) => string.Concat(Path.GetFileName(path).Select(c =>
        char.IsControl(c) || char.GetUnicodeCategory(c) == System.Globalization.UnicodeCategory.Format ? '?' : c));

    public static string Version(string path, SemanticVersion? version, string versionText, string installed)
    {
        if (version is not SemanticVersion known)
            return "Versión: NO SE RECONOCE. " + (versionText.Length == 0
                ? "El archivo no dice cuál es."
                : "El archivo dice «" + versionText + "», que no es una versión válida.");
        string text = "Versión: " + known;
        if (SemanticVersion.TryParse(installed, out SemanticVersion current) && current.CompareTo(known) == 0)
            text += " (la misma que ya tienes)";
        string number = known.Major + "." + known.Minor + "." + known.Patch;
        var named = System.Text.RegularExpressions.Regex.Matches(Path.GetFileNameWithoutExtension(path), @"\d+(?:\.\d+)+")
            .Select(m => m.Value).ToList();
        if (named.Count > 0 && !named.Any(n => n == number || n + ".0" == number))
            text += "\nOJO: el nombre del archivo dice " + named[0] + ", pero por dentro dice " + number + ".";
        return text;
    }
}

/* Hashes fijados en el propio Launcher para instaladores oficiales ya
 * generados en D:\PVZ2PC\PUBLICAR (0.3.7, 0.3.8 y 0.3.9). Las versiones
 * posteriores se verifican contra el digest/hash SHA-256 publicado en la
 * Release oficial de GitHub. Un instalador elegido a mano que no coincida con
 * ninguna solo se instala si el jugador acepta el riesgo en la pantalla de aviso;
 * la descarga automática sigue exigiendo que coincida. */
public static class OfficialInstallerTrustCatalog
{
    public const string BuiltInSource = "Catálogo oficial incluido en el Launcher";

    public static readonly IReadOnlyList<TrustedInstallerRelease> BuiltIn =
    [
        new("0.3.7-alfa", "Instalar_PvZ2PCNative_0.3.7-alfa.exe", 203_744_392,
            "5ac0e26bfb9faecd159769020e4a9bf9f504629cd94b405c8376e3284e508c3c", BuiltInSource),
        new("0.3.8-alfa", "Instalar_PvZ2PCNative_0.3.8-alfa.exe", 201_737_352,
            "8600df5f3f5f76ae5a988c5780b9a4a9c7468cdacbeed463cd2e2d0f091f28d2", BuiltInSource),
        new("0.3.9-alfa", "Instalar_PvZ2PCNative_0.3.9-alfa.exe", 201_548_936,
            "20191df231c1b84ddc05d36e2c0dbbf3bb218717aa8337177196e9ef14c71563", BuiltInSource)
    ];

    public static bool TryFind(string versionText, out TrustedInstallerRelease? entry)
    {
        entry = null;
        if (!SemanticVersion.TryParse(versionText, out SemanticVersion version))
            return false;
        foreach (TrustedInstallerRelease candidate in BuiltIn)
        {
            if (SemanticVersion.TryParse(candidate.VersionText, out SemanticVersion candidateVersion) &&
                candidateVersion.CompareTo(version) == 0)
            {
                entry = candidate;
                return true;
            }
        }
        return false;
    }
}

public static class OfficialInstallerVerifier
{
    public static InstallerTrustResult VerifyAgainstTrust(UpdatePayloadInfo info, string actualSha256, TrustedInstallerRelease trust)
    {
        if (!string.Equals(actualSha256, trust.Sha256, StringComparison.OrdinalIgnoreCase))
        {
            return new InstallerTrustResult(
                InstallerTrustStatus.HashMismatch,
                null,
                $"El SHA-256 no coincide con el hash de confianza para la versión {trust.VersionText}. El archivo pudo haber sido modificado.");
        }
        if (info.Size != trust.Size)
        {
            return new InstallerTrustResult(
                InstallerTrustStatus.HashMismatch,
                null,
                $"El tamaño del archivo ({info.Size} bytes) no coincide con el tamaño oficial ({trust.Size} bytes).");
        }
        return new InstallerTrustResult(
            InstallerTrustStatus.Verified,
            trust,
            $"Instalador oficial verificado: versión {trust.VersionText}, archivo {trust.AssetName}, SHA-256 OK ({trust.Source}).");
    }

    public static InstallerTrustResult MatchOfficialReleasesJson(string json, UpdatePayloadInfo info, string actualSha256)
    {
        if (info.Kind != UpdatePayloadKind.Installer || info.Version == null)
        {
            return new InstallerTrustResult(
                InstallerTrustStatus.RejectedInvalid,
                null,
                "El archivo no es un instalador oficial de PvZ2 PC Native.");
        }

        List<GitHubReleaseDto>? releases;
        try
        {
            releases = JsonSerializer.Deserialize<List<GitHubReleaseDto>>(json);
        }
        catch (JsonException ex)
        {
            return new InstallerTrustResult(
                InstallerTrustStatus.Unverified,
                null,
                "La respuesta de GitHub Releases no es válida: " + ex.Message);
        }
        if (releases == null || releases.Count == 0)
        {
            return new InstallerTrustResult(
                InstallerTrustStatus.Unverified,
                null,
                $"No se pudo verificar la procedencia: no hay Releases oficiales para la versión {info.VersionText}.");
        }

        SemanticVersion localVersion = info.Version.Value;
        string? lastAssetError = null;
        bool versionFound = false;
        foreach (GitHubReleaseDto release in releases)
        {
            if (release.Draft)
                continue;
            if (!SemanticVersion.TryParse(release.TagName, out SemanticVersion releaseVersion))
                continue;
            if (releaseVersion.CompareTo(localVersion) != 0)
                continue;

            versionFound = true;
            if (!GitHubUpdater.TrySelectInstallerAsset(release, out UpdateCandidate? candidate, out string assetError) ||
                candidate == null)
            {
                lastAssetError = assetError;
                continue;
            }

            if (!string.Equals(actualSha256, candidate.ExpectedSha256, StringComparison.OrdinalIgnoreCase))
            {
                return new InstallerTrustResult(
                    InstallerTrustStatus.HashMismatch,
                    null,
                    $"El SHA-256 no coincide con el hash publicado en la Release oficial {release.TagName}. El archivo pudo haber sido modificado.");
            }
            if (candidate.ExpectedSize > 0 && info.Size != candidate.ExpectedSize)
            {
                return new InstallerTrustResult(
                    InstallerTrustStatus.HashMismatch,
                    null,
                    $"El tamaño del archivo ({info.Size} bytes) no coincide con el publicado en la Release oficial {release.TagName} ({candidate.ExpectedSize} bytes).");
            }

            var trust = new TrustedInstallerRelease(
                info.VersionText,
                candidate.AssetName,
                candidate.ExpectedSize,
                candidate.ExpectedSha256,
                $"GitHub Release {release.TagName} · {candidate.HashSource}");
            return new InstallerTrustResult(
                InstallerTrustStatus.Verified,
                trust,
                $"Instalador oficial verificado contra la Release {release.TagName} ({candidate.HashSource}, SHA-256 OK).");
        }

        if (versionFound)
        {
            return new InstallerTrustResult(
                InstallerTrustStatus.Unverified,
                null,
                "No se pudo verificar la procedencia: " +
                (lastAssetError ?? $"la Release oficial de la versión {info.VersionText} no contiene un instalador oficial verificable."));
        }
        return new InstallerTrustResult(
            InstallerTrustStatus.Unverified,
            null,
            $"No se pudo verificar la procedencia: no hay ninguna Release oficial en GitHub para la versión {info.VersionText} y no coincide con el catálogo de confianza del Launcher.");
    }

    public static async Task<InstallerTrustResult> VerifyAsync(
        string path,
        CancellationToken ct = default,
        HttpClient? httpClient = null,
        string? apiUrlOverride = null)
    {
        if (!UpdatePayloadInspector.TryInspect(path, out UpdatePayloadInfo? info, out string inspectReason) || info == null)
            return new InstallerTrustResult(InstallerTrustStatus.RejectedInvalid, null, inspectReason);
        if (info.Kind != UpdatePayloadKind.Installer)
        {
            string message = info.Kind == UpdatePayloadKind.Launcher
                ? "El archivo seleccionado es un Launcher, no un instalador oficial de PvZ2 PC Native."
                : "El archivo no es un instalador oficial de PvZ2 PC Native (identidad no reconocida).";
            return new InstallerTrustResult(InstallerTrustStatus.RejectedInvalid, null, message);
        }

        if (info.Version == null)
            return new InstallerTrustResult(InstallerTrustStatus.Unverified, null, "No se reconoce qué versión es, así que no se puede comparar con las publicadas.");

        string actualSha256 = LauncherSelfUpdate.ComputeSha256(path);
        if (OfficialInstallerTrustCatalog.TryFind(info.VersionText, out TrustedInstallerRelease? catalog) && catalog != null)
            return VerifyAgainstTrust(info, actualSha256, catalog);

        try
        {
            string apiUrl = apiUrlOverride ?? GitHubUpdater.GetEffectiveApiUrl();
            if (!GitHubUpdater.IsAllowedOfficialUrl(apiUrl, out Uri? uri) || uri == null)
            {
                return new InstallerTrustResult(
                    InstallerTrustStatus.Unverified,
                    null,
                    "No se pudo verificar la procedencia: la URL de consulta de Releases no es oficial.");
            }

            bool ownsClient = httpClient == null;
            HttpClient client = httpClient ?? GitHubUpdater.CreateHttpClient(TimeSpan.FromSeconds(15));
            try
            {
                string json = await GitHubUpdater.FetchReleasesJsonAsync(client, uri, ct);
                return MatchOfficialReleasesJson(json, info, actualSha256);
            }
            finally
            {
                if (ownsClient)
                    client.Dispose();
            }
        }
        catch (OperationCanceledException) when (!ct.IsCancellationRequested)
        {
            return new InstallerTrustResult(
                InstallerTrustStatus.Unverified,
                null,
                "No se pudo verificar la procedencia: tiempo de espera agotado al consultar GitHub Releases.");
        }
        catch (HttpRequestException ex)
        {
            return new InstallerTrustResult(
                InstallerTrustStatus.Unverified,
                null,
                "No se pudo verificar la procedencia contra GitHub Releases: " + ex.Message);
        }
        catch (Exception ex) when (ex is IOException or InvalidOperationException)
        {
            return new InstallerTrustResult(
                InstallerTrustStatus.Unverified,
                null,
                "No se pudo verificar la procedencia del instalador: " + ex.Message);
        }
    }
}
