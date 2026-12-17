namespace Pvz2Pc.Launcher;

public sealed record CatalogVersion(
    string Version,
    uint VersionCode,
    string PackageName,
    string ReleaseDate,
    string PackageSize,
    string SourceUrl,
    string Compatibility,
    string CompatibilityDetails)
{
    public string ExpectedPackageSha256 { get; init; } = "";
    public string DirectDownloadUrl { get; init; } = "";
    public long ExpectedArchiveBytes { get; init; }
    /* M0.8.48c: historical World Keys stage of this version. Empty = not a
     * World Keys milestone entry. Shown in the details panel; never implies
     * engine compatibility. */
    public string WorldKeysStage { get; init; } = "";
    /* True for the four historical targets of the master plan. They are listed
     * so the player can import his own APK/OBB, but no engine fingerprint or
     * hook exists for them yet and they are never marked compatible. */
    public bool PriorityVersion { get; init; }
    /* M0.8.52: SHA-256 of the game files inside the package (libPVZ2.so of the
     * imported architecture and the main OBB). When the container hash is not
     * known, these pin the content instead: the importer rejects any package
     * whose files differ. */
    public string ExpectedSoSha256 { get; init; } = "";
    public string ExpectedObbSha256 { get; init; } = "";

    public bool PinsContent =>
        !string.IsNullOrWhiteSpace(ExpectedSoSha256) && !string.IsNullOrWhiteSpace(ExpectedObbSha256);

    public bool SupportsDirectDownload =>
        !string.IsNullOrWhiteSpace(DirectDownloadUrl) &&
        (!string.IsNullOrWhiteSpace(ExpectedPackageSha256) || PinsContent) &&
        ExpectedArchiveBytes > 0;

    /* M0.8.46: the catalogue list shows two lines per entry. */
    public string CardTitle => SupportsDirectDownload ? $"PvZ 2 {Version}  ⬇" : $"PvZ 2 {Version}";
    public string CardSubtitle => Compatibility;

    public override string ToString() => $"{Version} · {Compatibility}";
}

public static class VersionCatalog
{
    public const string ApkPureLatestRowPage =
        "https://apkpure.com/plants-vs-zombies-2/com.ea.game.pvz2_row";
    public const string ApkPureRow1352Direct =
        "https://d.apkpure.net/b/XAPK/com.ea.game.pvz2_row?versionCode=1064";
    /* Checked 2026-12-17 with a HEAD request: serves
     * "Plants vs Zombies™ 2_8.8.1_APKPure.xapk", 698643944 bytes. */
    public const string ApkPureRow881Direct =
        "https://d.apkpure.net/b/XAPK/com.ea.game.pvz2_row?versionCode=563";
    public const string ApkMirrorInternationalReleases =
        "https://www.apkmirror.com/apk/electronic-arts/plants-vs-zombies-2-2/";
    public const string ApkMirrorNorthAmericaReleases =
        "https://www.apkmirror.com/apk/electronic-arts/plants-vs-zombies-2/";
    public const string UptodownInternationalHistory =
        "https://plants-vs-zombies-2.uptodown.com/android/versions";

    public static IReadOnlyList<CatalogVersion> Versions { get; } =
    [
        new(
            "13.5.2", 1064, "com.ea.game.pvz2_row", "26/10/2026", "XAPK · 955,5 MiB",
            ApkPureLatestRowPage,
            "Motor experimental disponible · prueba completa pendiente",
            "Edición internacional ROW. El paquete de APKPure contiene base APK + OBB. El Launcher comprueba el SHA-256 publicado, package, versionCode, dependencias ELF y nombre del OBB. El registro histórico de M0.8.46g alcanza el menú y StartLevel intro1; la plantación manual y la estabilidad prolongada todavía no están verificadas por el Launcher. La compatibilidad con servicios en línea tampoco se considera probada.")
        {
            ExpectedPackageSha256 = "8568150f8530ad2b2b44112eea43d261f7a20ac38b4dfdf8b0290f8469b6f099",
            DirectDownloadUrl = ApkPureRow1352Direct,
            ExpectedArchiveBytes = 1001609032
        },
        /* --- M0.8.48c: objetivos históricos prioritarios del plan maestro.
         * Solo importación local: no hay paquete verificado ni motor adaptado,
         * así que no se activa descarga directa ni se marcan compatibles. --- */
        new(
            "8.8.1", 563, "com.ea.game.pvz2_row", "Histórica", "XAPK · 666,3 MiB",
            ApkPureLatestRowPage,
            "Jugable con motor M0.8.51+ · World Keys originales (etapa C)",
            "Edición internacional ROW, ARM32, versionCode 563. Requiere el motor M0.8.51 o posterior (huella 8.8.1 y avisos de Nimble tras la pantalla de edad). Probado el 17-12-2026: pantalla de edad, guía, menú, Casa de Dave días 1-5, Antiguo Egipto días 2-6 y, en el Día 6, el llavero y el premio original «Llaves de mundo». La descarga directa fija el tamaño del XAPK de APKPure y el SHA-256 de libPVZ2.so y del OBB (los de la copia probada); si el contenido no coincide, la importación se rechaza. Servicios en línea no disponibles.")
        {
            WorldKeysStage = "Etapa C · Keysplosion con Egipto reorganizado · hito Día 6",
            PriorityVersion = true,
            DirectDownloadUrl = ApkPureRow881Direct,
            ExpectedArchiveBytes = 698643944,
            ExpectedSoSha256 = "390997e3f5a1dd834b280401a666427ffc9e06fdd6a42d49819aed6cdafc16d1",
            ExpectedObbSha256 = "52cb39e50eb9d08da58ddef37da864abe1de0a1169a0ac897642e559ff82c69f"
        },
        new(
            "7.1.1", 0, "com.ea.game.pvz2_row", "Histórica", "APK/OBB propios del usuario",
            ApkMirrorInternationalReleases,
            "Sin motor adaptado · importación local · Keysplosion Día 6 (etapa C)",
            "Actualización que reorganizó Antiguo Egipto: el antiguo hito de Día 8 pasó a Día 6 y la recompensa de diez llaves continuó. El modelo de datos de World Keys (`tools/worldkeys.py`) ya clasifica esta versión con hito `egypt6`, pero el motor nativo aún no tiene huella ni hooks para ella. Solo importación local; no se marca compatible.")
        {
            WorldKeysStage = "Etapa C · Keysplosion con Egipto reorganizado · hito Día 6",
            PriorityVersion = true
        },
        new(
            "5.3.1", 0, "com.ea.game.pvz2_row", "Histórica", "APK/OBB propios del usuario",
            ApkMirrorInternationalReleases,
            "Sin motor adaptado · importación local · Keysplosion inicial Día 8 (etapa B)",
            "Introducción de Keysplosion: completar Antiguo Egipto Día 8, vencer al Gargantuar y recibir diez World Keys para abrir los diez mundos restantes en el orden que se elija. El modelo de datos de World Keys la clasifica con hito `egypt8` (anterior a 7.1.1), pero el motor nativo aún no tiene huella ni hooks para ella. Solo importación local; no se marca compatible.")
        {
            WorldKeysStage = "Etapa B · Keysplosion inicial · hito Día 8",
            PriorityVersion = true
        },
        new(
            "5.2.1", 0, "com.ea.game.pvz2_row", "Histórica", "APK/OBB propios del usuario",
            ApkMirrorInternationalReleases,
            "Sin motor adaptado · importación local · World Keys clásicas (etapa A)",
            "Última versión de World Keys clásicas: derrotar al Gargantuar de un mundo daba una llave genérica que abría cualquier mundo elegido, sin cadena lineal. No es Keysplosion. El motor actual no tiene huella ni hooks para esta versión; solo importación local y no se marca compatible.")
        {
            WorldKeysStage = "Etapa A · World Keys clásicas · una llave por Gargantuar",
            PriorityVersion = true
        },
        new(
            "13.5.1", 1063, "com.ea.game.pvz2_row", "08/10/2026", "APK / BUNDLE",
            ApkMirrorInternationalReleases,
            "Sin enlace directo verificado",
            "Versión internacional archivada. No se activa la descarga automática hasta verificar una URL directa, tamaño y hash para este paquete."),
        new(
            "13.4.1", 1055, "com.ea.game.pvz2_row", "27/08/2026", "APK / XAPK",
            UptodownInternationalHistory,
            "Sin enlace directo verificado",
            "Versión internacional archivada. La ficha de Uptodown requiere completar su flujo de descarga; no se automatiza ni se elude su reto antiabuso."),
        new(
            "13.3.1", 1051, "com.ea.game.pvz2_row", "16/07/2026", "XAPK",
            UptodownInternationalHistory,
            "Sin enlace directo verificado",
            "Versión internacional archivada. El motor no contiene una huella nativa para esta compilación."),
        new(
            "12.9.1", 1038, "com.ea.game.pvz2_row", "06/02/2026", "APK / XAPK",
            ApkMirrorInternationalReleases,
            "Sin enlace directo verificado",
            "Versión internacional archivada. El motor no contiene una huella nativa para esta compilación."),
        new(
            "9.6.1 Reflourished", 675, "com.ea.game.pvz2_rfl", "2022", "APK ARM32",
            ApkMirrorInternationalReleases,
            "Huella declarada para Reflourished; paquete no descargado",
            "La tabla del motor dice expresamente Reflourished 1.3.1 y package com.ea.game.pvz2_rfl. No es el PvZ2 internacional ROW original."),
        new(
            "4.5.2 ROW", 147, "com.ea.game.pvz2_row", "2016", "APK ARM32 + OBB",
            ApkMirrorInternationalReleases,
            "Símbolos declarados · APK ROW exacto pendiente",
            "El README nativo declara main.147.com.ea.game.pvz2_row.obb. La ficha 4.5.2 encontrada en APKMirror es NA (com.ea.game.pvz2_na), por lo que no debe usarse como sustituto de ROW."),
        new(
            "1.6.10 NA", 7, "com.ea.game.pvz2_na", "2013", "APK ARM32 + OBB",
            ApkMirrorNorthAmericaReleases,
            "Símbolos declarados · APK/OBB exactos pendientes",
            "El README nativo declara main.7.com.ea.game.pvz2_na.obb. El historial público de ROW muestra números de versión/code diferentes; hace falta identificar el binario NA exacto."),
        new(
            "1.4.244592 ROW", 6, "com.ea.game.pvz2_row", "03/10/2013", "APK ARM32",
            ApkMirrorInternationalReleases,
            "Primera entrada encontrada en el archivo · Motor sin huella",
            "Es la primera publicación ROW que hemos encontrado listada en el archivo de APKMirror, no una prueba de que fuera la primera distribución global. No hay una tabla de símbolos para este binario.")
    ];
}
