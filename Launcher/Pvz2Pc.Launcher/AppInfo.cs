namespace Pvz2Pc.Launcher;

/* M0.8.59: the public version of the launcher package (engine + launcher).
 *
 * Channels, from least to most finished:
 *   "Alfa"  -- playable for some versions, with known bugs and missing parts;
 *   "Beta"  -- everything basic works, polishing;
 *   ""      -- 1.0 and later, complete.
 * Bump Version for every package placed in D:\PVZ2PC\PUBLICAR. The update
 * check compares Version (System.Version rules), never the channel. */
public static class AppInfo
{
    public const string Version = "0.3.13";
    public const string Channel = "Alfa";

    public static string DisplayVersion => Channel.Length > 0 ? Version + " " + Channel : Version;
}
