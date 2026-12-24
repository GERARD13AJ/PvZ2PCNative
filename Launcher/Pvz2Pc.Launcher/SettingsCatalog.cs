using System.Globalization;
using System.Text;

namespace Pvz2Pc.Launcher;

/* Catalogue of the settings shown on the Ajustes page. The page uses it for
 * the search box and the tests use it to prove that every GameSettings
 * property is still reachable from the interface. Property names are the
 * GameSettings members each entry edits (empty when the entry does not store
 * its value in GameSettings, e.g. the registered engine or the data folder). */
public sealed record SettingsCategory(string Id, string Title, string Subtitle);

public sealed record SettingsEntry(
    string Id,
    string CategoryId,
    string Title,
    string Description,
    string[] Properties,
    string Keywords);

public static class SettingsCatalog
{
    public static readonly SettingsCategory[] Categories =
    [
        new("extras", "Extras de PC Native", "Lo que hemos añadido nosotros al juego."),
        new("graficos", "Gráficos", "Perfil de resolución, ventana y VSync."),
        new("pantalla", "Pantalla", "Cómo se abre la ventana del juego."),
        new("rendimiento", "Rendimiento", "Límite de FPS y velocidad del traductor."),
        new("juego", "Juego", "Idioma y economía local."),
        new("controles", "Controles", "Cursor y entrada."),
        new("registro", "Registro y diagnóstico", "Datos para informar de un fallo."),
        new("actualizaciones", "Actualizaciones", "Canal de GitHub Releases."),
        new("avanzado", "Avanzado", "Motor registrado y carpeta de datos.")
    ];

    public static readonly SettingsEntry[] Entries =
    [
        new("extrasmaster", "extras", "Jugar con nuestros extras",
            "Un clic para pasar del juego original al modificado. Lo que tengas elegido debajo se recuerda.",
            [], "extras original modificado normal mods quitar poner todo"),
        new("extraskeys", "extras", "Llaves de mundo (World Keys)",
            "Las llaves para abrir mundos, reconstruidas para la 13.5.2. La 8.8.1 trae las suyas.",
            [], "llaves mundo world keys keysplosion abrir"),
        new("extrasworld", "extras", "Los orígenes",
            "Un mundo más para la 13.5.2, creado en tu ordenador con el primer Plants vs. Zombies de PC o su demo gratis.",
            [], "origenes mundo nuevo goty demo steam crear"),
        new("extrasinfinite", "extras", "El mundo infinito",
            "Un mundo más para la 13.5.2, que se abre al terminar los once del juego.",
            [], "infinito mundo nuevo llaves candado endless"),
        new("extrasmummy", "extras", "Mummy Memory",
            "El minijuego clásico de Antiguo Egipto, Días 7, 16 y 23.",
            [], "mummy memory memoria momia minijuego egipto camello"),
        new("extrasmenu", "extras", "Menú de mods (F8)",
            "El menú con los trucos, dentro del juego.",
            [], "menu mods f8 trucos hacks sandbox"),
        new("extrasexchange", "extras", "Botones de cambiar monedas y gemas",
            "Los dos botones de la pantalla de inicio.",
            [], "botones cambiar monedas gemas inicio intercambio"),
        new("profile", "graficos", "Perfil gráfico",
            "Elige la resolución de render y el modo de ventana. El límite de FPS es independiente y se conserva al cambiar de perfil.",
            ["PerformanceProfile", "WindowWidth", "WindowHeight", "MaximizeAfterBoot"],
            "perfil grafico resolucion render ventana ultra alto medio bajo muy bajo preset"),
        new("vsync", "graficos", "Sincronización vertical (VSync)",
            "Evita el desgarro de imagen. Con VSync activo, la pantalla manda: el ritmo real es el menor entre el límite de FPS y la frecuencia del monitor.",
            ["VSync"],
            "vsync sincronizacion vertical desgarro tearing imagen"),
        new("maximized", "pantalla", "Abrir la ventana maximizada",
            "La ventana se abre maximizada, así que la imagen del juego se fija al tamaño de la pantalla al arrancar.",
            ["Maximized"],
            "ventana maximizada abrir pantalla tamano"),
        new("fullscreen", "pantalla", "Pantalla completa",
            "Arranca en pantalla completa sin bordes. También se cambia dentro del juego con F11.",
            ["Fullscreen"],
            "pantalla completa fullscreen f11"),
        new("fps", "rendimiento", "Límite de FPS",
            "30, 60, 120 o 144 FPS. El motor admite cualquier entero positivo; con VSync activo no se supera la frecuencia del monitor. 144 FPS exige un monitor de 144 Hz y un PC que los alcance.",
            ["FpsLimit"],
            "fps fotogramas limite 30 60 120 144 vsync monitor hz"),
        new("fastmem", "rendimiento", "Modo rápido (fastmem)",
            "El traductor lee la memoria del juego directamente. Es exacto y más rápido; apágalo solo si se pide para buscar un fallo.",
            ["FastMode"],
            "rapido fastmem cpu memoria traductor rendimiento"),
        new("cursor", "controles", "Cursor propio grande",
            "Una flecha blanca grande que se ve sobre el césped. Apagado usa el cursor normal de Windows.",
            ["OwnCursor"],
            "cursor raton flecha controles puntero"),
        new("language", "juego", "Idioma del juego",
            "Idioma que se comunica al motor. Si el juego no tiene ese idioma, usa inglés.",
            ["Language"],
            "idioma lenguaje locale espanol english es_ES en_US"),
        new("exchange", "juego", "Intercambio local de monedas y gemas",
            "Tasas de los botones de intercambio, guardadas por perfil. Cada campo admite un entero entre 1 y 2.147.483.647.",
            ["ExchangeCoinCost", "ExchangeGemGain", "ExchangeGemCost", "ExchangeCoinGain"],
            "intercambio monedas gemas tasas comprar vender cambio ciclo"),
        new("detailedlog", "registro", "Registro detallado",
            "Apunta cada toque y el pulso de cada frame en el registro. Útil para informar de un fallo; el registro crece mucho.",
            ["DetailedLog"],
            "registro log detallado diagnostico depurar fallo"),
        new("updatechannel", "actualizaciones", "Canal de actualizaciones (GitHub)",
            "Beta incluye alfa y pre-releases; Estable solo versiones finales. Se consulta al abrir el launcher sin bloquear si no hay conexión.",
            ["UpdateChannel"],
            "actualizaciones canal beta estable github release"),
        new("engine", "avanzado", "Motor registrado",
            "JUGAR solo usa motores registrados con hash verificado. Puedes registrar un EXE o un paquete de desarrollo.",
            [],
            "motor registrado runtime ejecutable avanzado registrar"),
        new("datapath", "avanzado", "Datos del launcher",
            "Carpeta donde se guardan perfiles, partidas, mods y registros. Los archivos del juego nunca van dentro del proyecto.",
            [],
            "datos carpeta ruta launcher avanzado abrir mods")
    ];

    public static string? CategoryTitle(string categoryId) =>
        Categories.FirstOrDefault(c => c.Id == categoryId)?.Title;

    public static SettingsEntry? Find(string id) =>
        Entries.FirstOrDefault(e => e.Id == id);

    /* Accent- and case-insensitive token search: every word typed must appear
     * in the title, description, keywords, category or GameSettings property
     * names of the entry. */
    public static IReadOnlyList<SettingsEntry> Search(string? query)
    {
        if (string.IsNullOrWhiteSpace(query))
            return [];
        string[] tokens = Fold(query)
            .Split(' ', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        if (tokens.Length == 0)
            return [];
        return Entries.Where(e =>
        {
            string haystack = Fold(e.Title + " " + e.Description + " " + e.Keywords + " " +
                (CategoryTitle(e.CategoryId) ?? "") + " " + string.Join(" ", e.Properties));
            return tokens.All(t => haystack.Contains(t, StringComparison.Ordinal));
        }).ToArray();
    }

    private static string Fold(string text)
    {
        string lower = text.ToLowerInvariant();
        var sb = new StringBuilder(lower.Length);
        foreach (char ch in lower.Normalize(NormalizationForm.FormD))
        {
            if (CharUnicodeInfo.GetUnicodeCategory(ch) != UnicodeCategory.NonSpacingMark)
                sb.Append(ch);
        }
        return sb.ToString().Normalize(NormalizationForm.FormC);
    }
}
