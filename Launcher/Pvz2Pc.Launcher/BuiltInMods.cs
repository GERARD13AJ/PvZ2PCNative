using System.IO;
using System.Reflection;

namespace Pvz2Pc.Launcher;

/* Built-in mods shipped inside the Launcher executable. The canonical files
 * live in the repository under mods/mod-menu/ and are embedded at build time;
 * Ensure copies any missing file to the user's Mods folder without overwriting
 * an existing manifest or icon. */
internal static class BuiltInMods
{
    public const string ModMenuId = "mod-menu";
    public const string ModMenuBuiltin = "mod_menu";
    private const string ResourcePrefix = "Pvz2Pc.Launcher.BuiltInMods.";

    public static void Ensure(string modsDirectory)
    {
        string folder = Path.Combine(modsDirectory, ModMenuId);
        Directory.CreateDirectory(folder);
        WriteIfMissing(folder, "mod.json", ResourcePrefix + "mod-menu.mod.json");
        WriteIfMissing(folder, "icon.png", ResourcePrefix + "mod-menu.icon.png");
    }

    private static void WriteIfMissing(string folder, string fileName, string resourceName)
    {
        string target = Path.Combine(folder, fileName);
        if (File.Exists(target))
            return;
        using Stream source = Assembly.GetExecutingAssembly().GetManifestResourceStream(resourceName)
            ?? throw new InvalidDataException("Falta el recurso embebido del mod integrado: " + resourceName);
        string temp = target + ".tmp-" + Guid.NewGuid().ToString("N");
        try
        {
            using (var file = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                source.CopyTo(file);
            File.Move(temp, target, false);
        }
        finally
        {
            if (File.Exists(temp))
                File.Delete(temp);
        }
    }
}
