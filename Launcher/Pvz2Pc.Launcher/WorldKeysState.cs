using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace Pvz2Pc.Launcher;

/* M0.8.47: the launcher side of World Keys (Keysplosion 5.3.1).
 *
 * The engine (pvz2native/src/runtime/worldkeys.cpp) owns the rules: it grants
 * the 10 keys when it sees the Egypt Gargantuar level (Day 6 in 13.5.2)
 * completed in the game's save,
 * and it writes every opened world into pp.dat before the game starts. The
 * launcher only shows the state and lets the player spend a key on the world
 * they choose, by updating <userdata>/worldkeys_state.json (same format the
 * engine reads and writes, version 2). Opening a world never touches pp.dat
 * here; the engine applies it on the next JUGAR. */
public sealed class WorldKeysState
{
    [JsonPropertyName("version")] public int Version { get; set; } = 2;
    [JsonPropertyName("keysplosion_claimed")] public bool Claimed { get; set; }
    [JsonPropertyName("keys")] public int Keys { get; set; }
    [JsonPropertyName("opened_worlds")] public List<string> OpenedWorlds { get; set; } = [];

    public const string FileName = "worldkeys_state.json";
    public const int MaxKeys = 10;

    /* The ten worlds after Ancient Egypt, in the game's own carousel order,
     * with the Spanish names the game shows. */
    public static readonly (string Id, string Name)[] Worlds =
    [
        ("pirate", "Mares piratas"),
        ("cowboy", "Salvaje Oeste"),
        ("iceage", "Cuevas heladas"),
        ("lostcity", "Ciudad perdida"),
        ("future", "Futuro lejano"),
        ("dark", "Edad oscura"),
        ("eighties", "Neón Mixtape Tour"),
        ("dino", "Pantano del Jurásico"),
        ("beach", "Playa de la gran ola"),
        ("modern", "Tiempos modernos"),
    ];

    public static string PathIn(string userdataDirectory) => Path.Combine(userdataDirectory, FileName);

    /* Missing file = nothing claimed yet. A file the launcher cannot read is
     * reported (null + error) instead of being silently replaced. */
    public static WorldKeysState? Load(string userdataDirectory, out string? error)
    {
        error = null;
        string path = PathIn(userdataDirectory);
        if (!File.Exists(path))
            return new WorldKeysState();
        try
        {
            var state = JsonSerializer.Deserialize<WorldKeysState>(File.ReadAllText(path, Encoding.UTF8));
            if (state == null || state.Version != 2)
            {
                error = "formato desconocido";
                return null;
            }
            state.Keys = Math.Clamp(state.Keys, 0, MaxKeys);
            state.OpenedWorlds = state.OpenedWorlds.Where(w => Worlds.Any(x => x.Id == w)).Distinct().ToList();
            return state;
        }
        catch (Exception ex) when (ex is IOException or JsonException or UnauthorizedAccessException)
        {
            error = ex.Message;
            return null;
        }
    }

    public bool IsOpen(string worldId) => OpenedWorlds.Contains(worldId);

    /* Spends one key on `worldId`. Returns false (and changes nothing) when
     * the world is already open or no key is left. */
    public bool TryOpen(string worldId)
    {
        if (IsOpen(worldId) || Keys <= 0 || Worlds.All(w => w.Id != worldId))
            return false;
        Keys -= 1;
        OpenedWorlds.Add(worldId);
        return true;
    }

    /* Atomic write (temp file + replace) in the exact layout the engine writes. */
    public void Save(string userdataDirectory)
    {
        Directory.CreateDirectory(userdataDirectory);
        string path = PathIn(userdataDirectory);
        string temp = path + ".tmp";
        var options = new JsonSerializerOptions { WriteIndented = true };
        File.WriteAllText(temp, JsonSerializer.Serialize(this, options) + "\n", new UTF8Encoding(false));
        File.Move(temp, path, true);
    }
}
