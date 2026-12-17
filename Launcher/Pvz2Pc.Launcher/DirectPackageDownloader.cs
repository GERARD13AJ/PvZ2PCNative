using System.IO;
using System.Net;
using System.Net.Http;
using System.Security.Cryptography;
using System.Threading;

namespace Pvz2Pc.Launcher;

public sealed record DownloadProgress(long BytesReceived, long? TotalBytes)
{
    public double? Percentage => TotalBytes is > 0
        ? Math.Clamp(BytesReceived * 100.0 / TotalBytes.Value, 0, 100)
        : null;
}

public static class DirectPackageDownloader
{
    private const long MaximumPackageBytes = 4L * 1024 * 1024 * 1024;
    private static readonly HttpClient Client = CreateClient();

    private static HttpClient CreateClient()
    {
        var handler = new SocketsHttpHandler
        {
            AllowAutoRedirect = true,
            AutomaticDecompression = DecompressionMethods.None,
            ConnectTimeout = TimeSpan.FromSeconds(25),
            PooledConnectionLifetime = TimeSpan.FromMinutes(10),
            MaxResponseHeadersLength = 64
        };

        var client = new HttpClient(handler)
        {
            Timeout = Timeout.InfiniteTimeSpan
        };
        client.DefaultRequestHeaders.UserAgent.ParseAdd("PVZ2-PC-Native-Launcher/0.2");
        client.DefaultRequestHeaders.Accept.ParseAdd("application/octet-stream");
        return client;
    }

    public static async Task<string> DownloadVerifiedAsync(
        CatalogVersion version,
        string downloadsDirectory,
        IProgress<DownloadProgress>? progress = null,
        CancellationToken cancellationToken = default)
    {
        ArgumentNullException.ThrowIfNull(version);
        if (!version.SupportsDirectDownload)
            throw new InvalidOperationException(
                "Esta versión todavía no tiene una URL directa, tamaño y SHA-256 verificados en el catálogo.");

        if (!Uri.TryCreate(version.DirectDownloadUrl, UriKind.Absolute, out Uri? source) ||
            source.Scheme != Uri.UriSchemeHttps ||
            !string.Equals(source.Host, "d.apkpure.net", StringComparison.OrdinalIgnoreCase))
        {
            throw new InvalidDataException("El catálogo contiene un host de descarga no autorizado.");
        }

        if (version.ExpectedArchiveBytes <= 0 || version.ExpectedArchiveBytes > MaximumPackageBytes)
            throw new InvalidDataException("El tamaño esperado del paquete está fuera de los límites admitidos.");

        ArgumentException.ThrowIfNullOrWhiteSpace(downloadsDirectory);
        static bool IsSha256(string value) =>
            value.Length == 64 && value.All(char.IsAsciiHexDigit);
        string expectedHash = version.ExpectedPackageSha256.Trim();
        /* Content-pinned entries (M0.8.52): no container hash is published, so
         * only the size is checked here and the importer must then find the
         * catalogue's libPVZ2.so and OBB SHA-256 inside, or it rejects the file. */
        bool contentPinned = expectedHash.Length == 0 && version.PinsContent;
        if (contentPinned)
        {
            if (!IsSha256(version.ExpectedSoSha256.Trim()) || !IsSha256(version.ExpectedObbSha256.Trim()))
                throw new InvalidDataException("El catálogo no contiene SHA-256 válidos de libPVZ2.so y del OBB.");
        }
        else if (!IsSha256(expectedHash))
        {
            throw new InvalidDataException("El catálogo no contiene un SHA-256 de paquete válido.");
        }

        string fullDownloadsDirectory = Path.GetFullPath(downloadsDirectory);
        Directory.CreateDirectory(fullDownloadsDirectory);
        string safeVersion = string.Concat(version.Version.Select(ch =>
            char.IsAsciiLetterOrDigit(ch) || ch is '.' or '-' ? ch : '_'));
        string pin = contentPinned ? version.ExpectedObbSha256.Trim() : expectedHash;
        string fileStem = $"PvZ2-{safeVersion}-{pin[..12].ToLowerInvariant()}";
        string finalPath = Path.Combine(fullDownloadsDirectory, fileStem + ".xapk");

        for (int copy = 0; File.Exists(finalPath); copy++)
        {
            var existing = new FileInfo(finalPath);
            if (existing.Length == version.ExpectedArchiveBytes)
            {
                if (contentPinned)
                    return finalPath; /* the importer re-verifies its content */
                string existingHash = await HashFileAsync(finalPath, cancellationToken);
                if (string.Equals(existingHash, expectedHash, StringComparison.OrdinalIgnoreCase))
                    return finalPath;
            }

            finalPath = Path.Combine(fullDownloadsDirectory,
                $"{fileStem}-copy-{copy + 1}.xapk");
        }

        string partialPath = string.Empty;

        try
        {
            using var request = new HttpRequestMessage(HttpMethod.Get, source);
            using var response = await Client.SendAsync(
                request, HttpCompletionOption.ResponseHeadersRead, cancellationToken);
            response.EnsureSuccessStatusCode();

            Uri? finalUri = response.RequestMessage?.RequestUri;
            if (finalUri == null ||
                finalUri.Scheme != Uri.UriSchemeHttps ||
                !(finalUri.Host.Equals("data.winudf.com", StringComparison.OrdinalIgnoreCase) ||
                  finalUri.Host.EndsWith(".winudf.com", StringComparison.OrdinalIgnoreCase)))
            {
                throw new InvalidDataException(
                    "La descarga redirigió a un host inesperado. Se ha bloqueado por seguridad.");
            }

            long? contentLength = response.Content.Headers.ContentLength;
            if (contentLength.HasValue &&
                (contentLength.Value <= 0 || contentLength.Value > MaximumPackageBytes ||
                 contentLength.Value != version.ExpectedArchiveBytes))
            {
                throw new InvalidDataException(
                    $"El servidor anuncia un tamaño inesperado ({contentLength.Value} bytes).");
            }

            await using var input = await response.Content.ReadAsStreamAsync(cancellationToken);
            await using var output = CreatePartialDownloadFile(fullDownloadsDirectory, out partialPath);

            byte[] buffer = new byte[1024 * 1024];
            long received = 0;
            int read;
            while ((read = await input.ReadAsync(buffer.AsMemory(0, buffer.Length), cancellationToken)) != 0)
            {
                received = checked(received + read);
                if (received > MaximumPackageBytes || received > version.ExpectedArchiveBytes)
                    throw new InvalidDataException("La descarga supera el tamaño máximo o el tamaño fijado en el catálogo.");

                await output.WriteAsync(buffer.AsMemory(0, read), cancellationToken);
                progress?.Report(new DownloadProgress(received, contentLength ?? version.ExpectedArchiveBytes));
            }

            await output.FlushAsync(cancellationToken);
            if (received != version.ExpectedArchiveBytes)
            {
                throw new InvalidDataException(
                    $"Descarga incompleta: se recibieron {received} bytes y se esperaban {version.ExpectedArchiveBytes}.");
            }

            output.Close();
            if (!contentPinned &&
                !string.Equals(await HashFileAsync(partialPath, cancellationToken), expectedHash,
                               StringComparison.OrdinalIgnoreCase))
            {
                throw new InvalidDataException(
                    "El SHA-256 del XAPK descargado no coincide con el catálogo. Se rechazó el intento y solo se descartó el archivo temporal incompleto; los paquetes existentes no se han modificado.");
            }

            File.Move(partialPath, finalPath, overwrite: false);
            progress?.Report(new DownloadProgress(received, received));
            return finalPath;
        }
        catch
        {
            try
            {
                if (File.Exists(partialPath))
                    File.Delete(partialPath);
            }
            catch { }
            throw;
        }
    }

    private static FileStream CreatePartialDownloadFile(string directory, out string path)
    {
        for (int attempt = 0; attempt < 8; attempt++)
        {
            string candidate = Path.Combine(directory, $".pvz2-download-{Guid.NewGuid():N}.partial");
            try
            {
                var stream = new FileStream(
                    candidate,
                    FileMode.CreateNew,
                    FileAccess.Write,
                    FileShare.None,
                    1024 * 1024,
                    FileOptions.Asynchronous | FileOptions.SequentialScan);
                path = candidate;
                return stream;
            }
            catch (IOException) when (File.Exists(candidate))
            {
                // A collision belongs to another file or concurrent download; never reuse it.
            }
        }

        throw new IOException("No se pudo reservar un archivo temporal exclusivo para la descarga.");
    }

    private static async Task<string> HashFileAsync(string path, CancellationToken cancellationToken)
    {
        await using var stream = new FileStream(
            path, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024,
            FileOptions.Asynchronous | FileOptions.SequentialScan);
        return Convert.ToHexString(await SHA256.HashDataAsync(stream, cancellationToken));
    }
}
